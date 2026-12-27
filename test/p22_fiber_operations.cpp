#include "support/Check.h"
#include <DP8382x/DP8382x.h>

#include <array>
#include <cstddef>
#include <vector>

namespace {
using namespace DP8382x;
using Driver = ::DP8382x::DP8382x;
struct Wire { FrameKind kind; uint8_t reg; uint16_t value; uint16_t target; };

// The optical inputs, all owned words and all expected masks are literal
// vectors from SNLS505H. The fake controls latch history and failures itself.
struct Bus {
  std::array<uint16_t, 32> c22{};
  std::array<uint16_t, 0x500> vendor{};
  std::vector<Wire> trace;
  uint16_t mode{}, selected{}, sor1{0x0BC3}, rcsr{};
  uint16_t bmsr[2]{0, 4};
  unsigned bmsrReads{}, clocks{}, calls{}, restarts{};
  uint64_t now{100};
  int failFrame{-1}, deniedCall{-1}, releaseCall{-1}, corruptFrame{-1};
  bool ambiguous{}, invalidReceipt{}, bootFiber{true};
  uint16_t corruptMask{0x2041};
  std::vector<std::size_t> callStarts;
  void reset() {
    c22.fill(0); vendor.fill(0);
    c22[0] = 0x2100;
    c22[2] = 0x2000; c22[3] = 0xA240;
    c22[10] = bootFiber ? 0x4082 : 0x0082;
    c22[23] = rcsr;
    vendor[0x0467] = sor1;
    vendor[0x0465] = 0x3548;
    vendor[0x0456] = 0x82A8;
    vendor[0x0403] = 0x9FCF;
    vendor[0x0040] = 0x958F;
  }
  Config board(Variant variant, unsigned role) {
    Config c;
    c.phyAddress = 1; c.variant = variant; c.medium = Medium::FIBER;
    c.dp83822Led1Mode = 1; c.dp83822SignalDetectWired = true;
    c.interface = role ? MacInterface::RMII : MacInterface::MII;
    if (role) { c.rmiiClock = role == 1 ? RmiiClock::LEADER_25MHZ : RmiiClock::FOLLOWER_50MHZ; }
    rcsr = role == 2 ? 0x00A0 : role == 1 ? 0x0020 : 0;
    sor1 = role == 2 ? 0x0BF3 : role == 1 ? 0x0BE3 : 0x0BC3;
    c.transport = {this, execute, clock, {8, 4, 1}};
    reset();
    return c;
  }
  static uint64_t clock(void* ctx) noexcept {
    auto& b = *static_cast<Bus*>(ctx); ++b.clocks; return b.now;
  }
  static BatchResult execute(void* ctx, const MdioBatch& batch, const IoBudget& budget) noexcept {
    auto& b = *static_cast<Bus*>(ctx);
    const auto call = b.calls++;
    b.callStarts.push_back(b.trace.size());
    CHECK(batch.frameCount <= budget.maxFrames && batch.phyAddress == 1);
    BatchResult r; r.status = r.releaseStatus = Status::Ok(); r.controllerReusable = true;
    if (static_cast<int>(call) == b.deniedCall) {
      r.status = Status::Error(Err::OPERATION_TIMEOUT, "No frames admitted", static_cast<int32_t>(TimeoutDetail::BOUND_ADMISSION));
      return r;
    }
    for (uint8_t i = 0; i < batch.frameCount; ++i) {
      const auto& q = batch.frames[i];
      auto& f = r.frames[i];
      const uint8_t reg = q.registerAddress;
      const bool indirect = reg == 14 && (b.mode & 0x4000U);
      const auto target = indirect ? b.selected : uint16_t{reg};
      uint16_t word = q.value;
      if (q.readIndex != NO_READ_INDEX) {
        CHECK(q.readIndex < i && r.frames[q.readIndex].valueValid);
        const auto sample = r.frames[q.readIndex].value;
        if (!q.acceptsRead(sample)) { r.status = Status::Error(Err::CONFIG_MISMATCH, "Guard"); break; }
        word = static_cast<uint16_t>((sample & q.preserveMask) | q.value);
      }
      const int frame = static_cast<int>(b.trace.size());
      f.attempted = true;
      if (frame != b.failFrame || b.ambiguous) {
        if (q.kind == FrameKind::WRITE) {
          if (reg == 13) { b.mode = word; }
          else if (reg == 14 && !indirect) { b.selected = word; }
          else if (indirect && b.mode == 0x401F) {
            (target < 32 ? b.c22[target] : b.vendor[target]) = word;
          }
          else if (reg == 31 && word == 0x8000) { b.reset(); }
          else if (reg == 31 && word == 0x4000) { ++b.restarts; b.bmsrReads = 0; }
          else if (reg != 14) { b.c22[reg] = word & (reg == 0 ? 0x7DFFU : 0xFFFFU); }
        } else {
          word = indirect ? (b.mode == 0x401F ? (target < 32 ? b.c22[target] : b.vendor[target]) : uint16_t{0}) :
                 reg == 1 ? b.bmsr[b.bmsrReads++ == 0 ? 0 : 1] : b.c22[reg];
          if (frame == b.corruptFrame) { word ^= b.corruptMask; }
        }
      }
      b.trace.push_back({q.kind, reg, word, target});
      b.now += 2;
      if (frame == b.failFrame) {
        f.effectPossible = b.ambiguous;
        f.valueValid = b.invalidReceipt;
        r.status = {Err::MDIO_TIMEOUT, -65, "Injected frame timeout"}; break;
      }
      f.completed = true;
      if (q.kind == FrameKind::READ) { f.valueValid = true; f.value = word; }
    }
    if (static_cast<int>(call) == b.releaseCall) {
      r.releaseStatus = {Err::MDIO_ERROR, -66, "Injected release failure"}; r.controllerReusable = false;
    }
    return r;
  }
};
OperationBudget budget() { return {{1000000, 1024}, 11, 4}; }
void pollToResult(Driver& d, Bus& b, OperationToken t) {
  for (unsigned i = 0; i < 200 && d.operationSnapshot().state == OperationState::RUNNING; ++i) {
    const auto op = d.operationSnapshot();
    if (op.nextPollValid && b.now < op.nextPollAtUs) { b.now = op.nextPollAtUs; }
    if (op.busQuietValid && b.now < op.busQuietUntilUs) { b.now = op.busQuietUntilUs; }
    d.pollOperation(t);
  }
  CHECK(d.operationSnapshot().state == OperationState::RESULT_PENDING);
}
OperationResult finish(Driver& d, Bus& b, OperationToken t) {
  pollToResult(d, b, t);
  OperationResult result; CHECK(d.takeResult(t, result).ok()); return result;
}
bool initialize(Driver& d, Bus& b, ResetKind reset = ResetKind::NONE) {
  OperationToken t; CHECK(d.startInitialize({reset}, budget(), t).inProgress());
  return finish(d, b, t).status.ok();
}
LinkSettings profile(unsigned code, unsigned faults, Duplex duplex) {
  auto p = forcedFiberSettings(duplex);
  p.fiber.driveOwned = p.fiber.faultOwned = p.fiber.sdPolarityOwned = true;
  p.fiber.driveCode = static_cast<uint8_t>(code); p.fiber.sdActiveLow = (code & 1U) != 0;
  p.fiber.forceLink = (faults & 4U) != 0; p.fiber.disableFefGeneration = (faults & 2U) != 0;
  p.fiber.disableFefDetection = (faults & 1U) != 0;
  return p;
}
OperationResult configure(Driver& d, Bus& b, const LinkSettings& p) {
  OperationToken t; const auto calls = b.calls, clocks = b.clocks;
  CHECK(d.startConfigure(p, budget(), t).inProgress()); CHECK(calls == b.calls && clocks == b.clocks);
  return finish(d, b, t);
}
void expectProfile(const Bus& b, unsigned code, unsigned faults, Duplex duplex) {
  constexpr uint16_t faultWords[] = {0x958F, 0x95AF, 0x95CF, 0x95EF, 0xB58F, 0xB5AF, 0xB5CF, 0xB5EF};
  CHECK(b.vendor[0x0040] == faultWords[faults]);
  CHECK(b.vendor[0x0403] == (0x90CF | (code << 8)));
  CHECK(b.vendor[0x0465] == (0x3548 | (code & 1U)));
  CHECK(b.vendor[0x0456] == 0x82A8);
  CHECK((b.c22[0] & 0xB300) == (duplex == Duplex::FULL ? 0x2100 : 0x2000));
}
void vectors() {
  constexpr uint16_t mv[] = {533,567,600,633,667,700,733,767,800,833,867,900,933,976,1000,1033};
  for (unsigned i = 0; i < 256; ++i) { CHECK(fiberDriveMvpp(static_cast<uint8_t>(i)) == (i < 16 ? mv[i] : 0)); }
  for (const auto grade : {Variant::DP83822IF, Variant::DP83822HF}) {
    for (unsigned role = 0; role < 3; ++role) {
      Bus b; Driver d; CHECK(d.bind(b.board(grade, role)).ok());
      if (!initialize(d, b)) { CHECK(false); return; }
      for (unsigned code = 0; code < 16; ++code) {
        const auto duplex = (code & 1U) ? Duplex::FULL : Duplex::HALF;
        CHECK(configure(d, b, profile(code, code % 8, duplex)).status.ok());
        expectProfile(b, code, code % 8, duplex);
        CHECK(d.settingsSnapshot().fiberValidMask == 7);
      }
      for (const auto reset : {ResetKind::HARD, ResetKind::PCS, ResetKind::EEE_PCS, ResetKind::RESTART, ResetKind::NONE}) {
        CHECK(initialize(d, b, reset));
        expectProfile(b, 15, 7, Duplex::FULL);
      }
      for (const auto& f : b.trace) {
        if (f.kind == FrameKind::WRITE) {
          CHECK(f.reg != 4 && f.reg != 7 && f.reg != 9 && f.reg != 11 && f.reg != 25);
        }
      }
      OperationToken t;
      const auto first = b.trace.size();
      CHECK(d.startVerify(budget(), t).inProgress());
      const auto verified = finish(d, b, t);
      CHECK(verified.status.ok() && !verified.mutationAttempted);
      for (std::size_t i = first; i < b.trace.size(); ++i) {
        CHECK(b.trace[i].kind == FrameKind::READ || b.trace[i].reg == 13 ||
              (b.trace[i].reg == 14 && b.trace[i].target == 14));
      }
    }
  }
}
void refresh() {
  for (const unsigned first : {0U,4U}) for (const unsigned second : {0U,4U}) for (const bool force : {false,true}) {
    Bus b; Driver d; CHECK(d.bind(b.board(Variant::DP83822IF, 0)).ok());
    if (!initialize(d, b)) { CHECK(false); return; }
    b.vendor[0x0040] = force ? 0xB58F : 0x958F;
    b.bmsr[0] = static_cast<uint16_t>(0x7811U | first);
    b.bmsr[1] = static_cast<uint16_t>(0x7809U | second);
    OperationToken token{999}; const auto base = b.trace.size(); const auto oldClocks = b.clocks;
    CHECK(!d.startFiberRefresh(false, 37, budget(), token).ok());
    CHECK(!d.startFiberRefresh(true, 0, budget(), token).ok());
    auto shortBudget = budget(); shortBudget.io.maxFrames = 7;
    CHECK(!d.startFiberRefresh(true, 37, shortBudget, token).ok());
    CHECK(token.value == 999 && b.clocks == oldClocks && b.trace.size() == base);
    CHECK(d.startFiberRefresh(true, 37, budget(), token).inProgress());
    CHECK(d.pollOperation(token).inProgress()); CHECK(d.pollOperation(token).inProgress());
    const auto when = d.operationSnapshot().nextPollAtUs;
    CHECK(when == b.now + 38 && b.restarts == 1);
    b.now = when - 1;
    CHECK(d.pollOperation(token).inProgress() && b.trace.size() == base + 6);
    b.now = when;
    const auto result = finish(d, b, token);
    CHECK(result.status.ok() && !result.cleanupOwed && result.commandAccepted);
    CHECK(b.trace.size() == base + 8);
    constexpr uint8_t regs[] = {13,14,13,14,10,31,1,1};
    for (unsigned i = 0; i < 8; ++i) { CHECK(b.trace[base + i].reg == regs[i]); }
    CHECK(b.trace[base + 5].value == 0x4000 && b.trace[base + 5].kind == FrameKind::WRITE);
    const auto clocks = b.clocks, calls = b.calls;
    const auto s = d.fiberRefreshSnapshot();
    CHECK(s.tokenValue == token.value && s.forceLinkKnown && s.forceLink == force);
    CHECK(s.firstValid && s.firstBmsr == b.bmsr[0] && s.secondValid && s.secondBmsr == b.bmsr[1]);
    CHECK(s.linkUp == (second != 0) && s.timeValid && s.observedAtUs == b.now + 1);
    CHECK(b.clocks == clocks && b.calls == calls);
    const auto sample = d.evidenceSnapshot().samples[static_cast<unsigned>(EvidenceSource::BMSR)];
    CHECK(sample.raw == b.bmsr[1]);
  }
}

void opticalLinkHistory() {
  Bus b; Driver d; CHECK(d.bind(b.board(Variant::DP83822IF, 0)).ok());
  CHECK(!d.linkSnapshot().valid && !d.linkSnapshot().changeTracked);
  if (!initialize(d, b)) { CHECK(false); return; }
  LinkSnapshot link;
  b.c22[0x10] = 1;
  b.bmsr[0] = b.bmsr[1] = 4;
  for (unsigned i = 0; i < 3; ++i) {
    if (i == 2) {
      CHECK(d.readLinkStatus(link, {1000000, 3}).is(Err::OPERATION_TIMEOUT));
      CHECK(d.linkSnapshot().stale && d.linkSnapshot().changes == 2);
    }
    const auto start = b.now;
    CHECK(d.readLinkStatus(link, budget().io).ok());
    CHECK(link.valid && !link.stale && !link.changeTracked && !link.linkUp && !link.resolvedModeValid);
    CHECK(link.timeValid && link.observedSinceUs == start && link.observedAtUs == start + 9);
    CHECK(link.change == (i == 2 ? LinkChange::REGAINED : i == 1 ? LinkChange::REPEATED : LinkChange::FIRST_VALID));
    CHECK(link.changes == (i == 2 ? 3U : 1U) && link.observations == i + 1);
  }
  CHECK(b.restarts == 0);
}

void opticalInterfaceOwnership() {
  InterfaceSettings settings;
  settings.interface = MacInterface::MII;
  settings.referenceClockMHz = 25;
  settings.maintenanceAdmitted = settings.macStopped = settings.pinsAvailable = true;
  settings.referenceClockStable = settings.managementClockAvailable = settings.clockChangeApproved = true;
  InterfaceResult result;

  for (const bool sdFirst : {false, true}) {
    Bus b; Driver d; auto c = b.board(Variant::DP83822HF, 0);
    c.dp83822SignalDetectWired = sdFirst;
    if (!sdFirst) { b.sor1 = b.vendor[0x0467] = 0x08C3; }
    CHECK(d.bind(c).ok() && initialize(d, b));
    auto clock = settings;
    clock.clockPinGrants = 1;
    clock.gpioClock[0] = Dp83822ClockSource::XI;
    if (sdFirst) {
      CHECK(configure(d, b, profile(0, 0, Duplex::FULL)).status.ok());
      const auto calls = b.calls, clocks = b.clocks;
      CHECK(d.configureInterface(clock, result, budget().io).is(Err::INVALID_CONFIG));
      CHECK(b.calls == calls && b.clocks == clocks);
    } else {
      CHECK(d.configureInterface(clock, result, budget().io).ok() && (b.vendor[0x0462] & 0x77) == 0x13);
      b.sor1 = 0x0BC3; // HARD enables SD on the formerly available pin.
      const auto first = b.trace.size();
      CHECK(!initialize(d, b, ResetKind::HARD) && !d.isInitialized());
      CHECK(b.vendor[0x0462] == 0);
      for (std::size_t i = first; i < b.trace.size(); ++i) {
        CHECK(b.trace[i].kind != FrameKind::WRITE || b.trace[i].target != 0x0462);
      }
    }
  }

  Bus b; Driver d; auto c = b.board(Variant::DP83822IF, 0);
  c.dp83822Ioctrl1OwnedMask = 7;
  c.dp83822Ioctrl1OwnedValue = 3;
  CHECK(d.bind(c).is(Err::INVALID_CONFIG) && b.calls == 0 && b.clocks == 0);
  c.dp83822Ioctrl1OwnedValue = 0;
  CHECK(d.bind(c).ok() && initialize(d, b));
  b.c22[0x10] = 1; // An optical status bit can stay high after path loss.
  const auto calls = b.calls, clocks = b.clocks;
  auto recovered = settings;
  recovered.clockPinGrants = 2;
  recovered.gpioClock[1] = Dp83822ClockSource::RECOVERED_125MHZ;
  CHECK(d.configureInterface(recovered, result, budget().io).is(Err::INVALID_CONFIG));
  settings.dp83822CompatibilityOwned = settings.isolateMiiWhenLinked = true;
  CHECK(d.configureInterface(settings, result, budget().io).is(Err::INVALID_CONFIG));
  CHECK(b.calls == calls && b.clocks == clocks);
  b.c22[10] |= 8; // Table 8-11 limits bit 3 to a copper link.
  settings.isolateMiiWhenLinked = false;
  settings.idleRxError = true;
  CHECK(d.configureInterface(settings, result, budget().io).ok());
  CHECK((b.c22[10] & 0x400C) == 0x400C);
}

void interruptedRefresh() {
  for (int cut = 0; cut < 12; ++cut) for (const bool ambiguous : {false,true}) {
    Bus b; Driver d; CHECK(d.bind(b.board(Variant::DP83822HF, 0)).ok());
    if (!initialize(d, b)) { CHECK(false); return; }
    CHECK(d.clearEvidence().ok());
    b.c22[0x12] = 0x0400;
    b.c22[0x14] = 3;
    b.c22[0x15] = 7;
    LinkSnapshot link;
    CounterSnapshot counters;
    CHECK(d.readLinkStatus(link, budget().io).ok() && link.valid && !link.stale);
    CHECK(d.collectEvents(counters, budget().io).ok() && counters.valid && !counters.stale);
    CHECK(counters.falseCarrierTotal == 3 && counters.rawRecr == 7 && counters.misr1Events == 0x0400);
    CHECK(!d.linkSnapshot().stale);
    OperationToken t;
    b.ambiguous = ambiguous;
    if (cut < 8) { b.failFrame = static_cast<int>(b.trace.size()) + cut; }
    else if (cut < 11) { b.releaseCall = static_cast<int>(b.calls) + cut - 8; }
    else { b.deniedCall = static_cast<int>(b.calls) + 1; }
    CHECK(d.startFiberRefresh(true, 37, budget(), t).inProgress());
    const auto result = finish(d, b, t);
    CHECK(result.status.is(cut < 8 ? Err::MDIO_TIMEOUT : cut < 11 ? Err::MDIO_ERROR : Err::OPERATION_TIMEOUT));
    const auto s = d.fiberRefreshSnapshot();
    CHECK(s.firstValid == (cut == 7 || cut == 10));
    CHECK(s.secondValid == (cut == 10));
    CHECK(s.forceLinkKnown == (cut >= 4));
    CHECK(result.commandAccepted == (cut == 6 || cut == 7 || cut == 9 || cut == 10));
    const bool restartPossible = result.commandAccepted || (cut == 5 && ambiguous);
    CHECK(result.cleanupOwed == restartPossible && result.mutationPossible == restartPossible);
    CHECK(result.mutationAttempted == (cut == 5 || result.commandAccepted));
    const auto evidence = d.evidenceSnapshot();
    const auto& irq = evidence.samples[static_cast<unsigned>(EvidenceSource::MISR1)];
    const auto& errors = evidence.samples[static_cast<unsigned>(EvidenceSource::RECR)];
    CHECK(irq.valid && irq.raw == 0x0400 && irq.discontinuous == restartPossible);
    CHECK(errors.valid && errors.sampledSum == 7 && errors.counterLowerBound == restartPossible);
    CHECK(irq.stale == restartPossible && errors.stale == restartPossible);
    CHECK(d.counterSnapshot().stale == restartPossible);
    // A failed CR2 observation also withdraws board proof. A denied batch
    // or a valid FX guard followed by an effect-free rejection preserves it.
    CHECK(d.linkSnapshot().stale == (restartPossible || cut == 4));
    CHECK(d.linkSnapshot().observedAtUs == link.observedAtUs);
    if ((cut == 5 && !ambiguous) || cut == 11) {
      CHECK(d.isInitialized() && d.settingsSnapshot().trust == ConfigurationTrust::VERIFIED);
      CHECK(d.startFiberRefresh(true, 37, budget(), t).inProgress());
      CHECK(finish(d, b, t).status.ok());
    }
    if ((cut == 5 && ambiguous) || cut == 7) {
      const auto failedToken = t.value;
      const auto calls = b.calls, clocks = b.clocks;
      CHECK(d.startFiberRefresh(true, 37, budget(), t).is(Err::BUSY));
      CHECK(t.value == failedToken && b.calls == calls && b.clocks == clocks);
      CHECK(initialize(d, b, ResetKind::NONE) && !d.operationSnapshot().cleanupOwed);
      CHECK(d.fiberRefreshSnapshot().tokenValue == failedToken && result.cleanupOwed);
    }
  }
  {
    Bus b; Driver d; CHECK(d.bind(b.board(Variant::DP83822HF, 0)).ok());
    CHECK(initialize(d, b) && d.clearEvidence().ok());
    CounterSnapshot counters;
    CHECK(d.collectEvents(counters, budget().io).ok());
    b.failFrame = static_cast<int>(b.trace.size()) + 5;
    b.invalidReceipt = true; // A failed write cannot return a valid read value.
    OperationToken token;
    CHECK(d.startFiberRefresh(true, 37, budget(), token).inProgress());
    const auto failed = finish(d, b, token);
    CHECK(failed.status.is(Err::MDIO_ERROR) && !failed.commandAccepted && failed.mutationPossible && failed.cleanupOwed);
    CHECK(failed.failingBatch.effectPossible && failed.failingBatch.violation == TransportViolation::FRAME_REPORT);
    CHECK(d.counterSnapshot().stale && d.evidenceSnapshot().samples[static_cast<unsigned>(EvidenceSource::MISR1)].discontinuous);
  }
  for (unsigned pass = 0; pass < 4; ++pass) {
    Bus b; Driver d; CHECK(d.bind(b.board(Variant::DP83822HF, 0)).ok());
    if (!initialize(d, b)) { CHECK(false); return; }
    OperationToken t; auto allowance = budget();
    if (pass == 0) { allowance.io.deadlineUs = b.now + 1 + 32 + 24 + 37 + 5; }
    CHECK(d.startFiberRefresh(true, 37, allowance, t).inProgress());
    if (pass == 0) {
      const auto calls = b.calls;
      CHECK(finish(d, b, t).status.is(Err::OPERATION_TIMEOUT) && b.calls == calls);
    } else {
      CHECK(d.pollOperation(t).inProgress());
      if (pass == 1) { b.c22[10] &= 0xBFFF; CHECK(!finish(d, b, t).status.ok() && b.restarts == 0); continue; }
      CHECK(d.pollOperation(t).inProgress());
      if (pass == 2) { CHECK(d.cancel(t).ok()); }
      else { for (unsigned i=0; i<8 && d.operationSnapshot().state==OperationState::RUNNING; ++i) { d.pollOperation(t); } }
      const auto result = finish(d, b, t);
      CHECK(result.cleanupOwed && result.status.is(pass == 2 ? Err::CANCELLED : Err::OPERATION_TIMEOUT));
      CHECK(b.restarts == 1 && !d.fiberRefreshSnapshot().firstValid);
      CHECK(d.operationSnapshot().busQuietValid);
    }
  }
}

void invalidIntent() {
  Bus b; Driver d; CHECK(d.bind(b.board(Variant::DP83822IF, 0)).ok());
  if (!initialize(d, b)) { CHECK(false); return; }
  const auto calls = b.calls, clocks = b.clocks;
  const auto original = d.settingsSnapshot();
  OperationToken t{6587};
  for (unsigned field = 0; field < 15; ++field) {
    auto p = forcedFiberSettings(Duplex::FULL);
    ConfigureOptions options;
    switch (field) {
      case 0: p.fiber.driveCode = 1; break;
      case 1: p.fiber.driveOwned = true; p.fiber.driveCode = 16; break;
      case 2: p.fiber.forceLink = true; break;
      case 3: p.fiber.disableFefGeneration = true; break;
      case 4: p.fiber.disableFefDetection = true; break;
      case 5: p.fiber.sdActiveLow = true; break;
      case 6: p.crossover.robust = true; break;
      case 7: p.crossover.swapPair = true; break;
      case 8: p.crossover.swapPolarity = true; break;
      case 9: p.mode = LinkMode::AUTONEGOTIATED; break;
      case 10: p.advertisement.technologyMask = 4; break;
      case 11: p.forced.speed = LinkSpeed::MBPS_10; break;
      case 12: p.forced.duplex = static_cast<Duplex>(255); break;
      case 13: options.waitForCompletion = true; break;
      case 14: options.nextPages.pageCount = 1; break;
    }
    CHECK(!d.startConfigure(p, options, budget(), t).inProgress() && t.value == 6587);
    CHECK(b.calls == calls && b.clocks == clocks);
  }
  CHECK(d.settingsSnapshot().trust == original.trust && d.settingsSnapshot().desiredValid == original.desiredValid);
  FiberSettings owned; owned.driveOwned = true;
  CHECK(!validateFiberSettings(owned, Medium::COPPER).ok());
  CHECK(!validateFiberSettings({}, static_cast<Medium>(90)).ok());

  for (const bool wired : {false,true}) {
    Bus absent; Driver scope; auto c = absent.board(Variant::DP83822HF, 0);
    c.dp83822SignalDetectWired = wired;
    if (wired) { absent.sor1 = absent.vendor[0x0467] = 0x08C3; } // FX, SD_EN strap off
    CHECK(scope.bind(c).ok());
    if (!initialize(scope, absent)) { CHECK(false); continue; }
    const auto oldCalls = absent.calls, oldClocks = absent.clocks;
    auto p = forcedFiberSettings(Duplex::HALF); p.fiber.sdPolarityOwned = true;
    CHECK(!scope.startConfigure(p, budget(), t).inProgress());
    CHECK(absent.calls == oldCalls && absent.clocks == oldClocks);
  }
}

void interruptedControls() {
  constexpr uint16_t addresses[] = {0x0465, 0x0040, 0x0403};
  constexpr uint16_t masks[] = {1, 0x2060, 0x0F00};
  constexpr uint16_t before[] = {0x3548, 0x958F, 0x9FCF};
  constexpr uint16_t after[] = {0x3549, 0xB5EF, 0x9DCF};
  const auto desired = profile(13, 7, Duplex::FULL);
  Bus baseline; Driver good; CHECK(good.bind(baseline.board(Variant::DP83822IF, 0)).ok());
  if (!initialize(good, baseline)) { CHECK(false); return; }
  const auto firstFrame = baseline.trace.size();
  const auto firstCall = baseline.calls;
  if (!configure(good, baseline, desired).status.ok()) { CHECK(false); return; }
  // Find each independent wire target. Check selectors, addresses and locked
  // RMW/readback call boundaries before using the positions to inject faults.
  for (unsigned row = 0; row < 3; ++row) {
    for (const bool verify : {false,true}) {
      const uint8_t count = verify ? 4 : 5;
      unsigned call = firstCall;
      for (; call < baseline.calls; ++call) {
        const auto start = baseline.callStarts[call];
        const auto end = call + 1 < baseline.calls ? baseline.callStarts[call + 1] : baseline.trace.size();
        if (end - start == count && baseline.trace[start + 1].value == addresses[row]) { break; }
      }
      if (call == baseline.calls) { CHECK(false); return; }
      const auto start = baseline.callStarts[call];
      CHECK(baseline.trace[start].reg == 13 && baseline.trace[start].value == 31);
      CHECK(baseline.trace[start + 1].reg == 14);
      CHECK(baseline.trace[start + 2].reg == 13 && baseline.trace[start + 2].value == 0x401F);
      CHECK(baseline.trace[start + 3].kind == FrameKind::READ && baseline.trace[start + 3].reg == 14);
      if (!verify) {
        CHECK(baseline.trace[start + 4].kind == FrameKind::WRITE && baseline.trace[start + 4].value == after[row]);
      }
      for (uint8_t cut = 0; cut <= count; ++cut) for (const bool effect : {false,true}) {
        Bus b; Driver d; CHECK(d.bind(b.board(Variant::DP83822HF, 0)).ok());
        if (!initialize(d, b)) { CHECK(false); return; }
        const bool release = cut == count;
        const auto offset = b.trace.size() + start - firstFrame;
        const auto expected = b.calls + call - firstCall;
        b.ambiguous = effect;
        if (release) { b.releaseCall = static_cast<int>(expected); }
        else { b.failFrame = static_cast<int>(offset + cut); }
        if (verify && release && effect) {
          b.corruptFrame = static_cast<int>(offset + 3);
          b.corruptMask = masks[row];
        }
        const auto result = configure(d, b, desired);
        CHECK(result.status.is(release ? Err::MDIO_ERROR : Err::MDIO_TIMEOUT));
        CHECK(b.calls == expected + 1 && b.trace.size() == offset + (release ? count : cut + 1));
        CHECK(result.failingBatch.completedFrames == cut);
        CHECK(result.cleanupOwed == (verify || row != 0 || release || (cut == 4 && effect)));
        CHECK(result.failingBatch.release.ok() != release);
        const auto s = d.settingsSnapshot();
        CHECK(s.trust == ConfigurationTrust::DIRTY && s.desired.fiber.driveCode == 13);
        const unsigned valid = verify ? (1U << (row + (release ? 1U : 0U))) - 1U : 0U;
        CHECK(s.fiberValidMask == valid);
        if (verify && release) {
          CHECK(s.rawFiber[row] == static_cast<uint16_t>(after[row] ^ (effect ? masks[row] : 0)));
          CHECK(result.mismatch.valid == effect);
          if (effect) { CHECK(result.mismatch.registerAddress == addresses[row] && result.mismatch.mask == masks[row]); }
        }
        for (unsigned k = 0; k < 3; ++k) {
          const bool applied = verify || k < row || (k == row && (release || (cut == 4 && effect)));
          CHECK(b.vendor[addresses[k]] == (applied ? after[k] : before[k]));
        }
        if (!release) {
          b.failFrame = -1;
          CHECK(configure(d, b, desired).status.ok());
          expectProfile(b, 13, 7, Duplex::FULL);
        }
      }
      if (verify) {
        Bus b; Driver d; CHECK(d.bind(b.board(Variant::DP83822IF, 2)).ok());
        if (!initialize(d, b)) { CHECK(false); return; }
        CHECK(configure(d, b, desired).status.ok());
        b.vendor[addresses[row]] ^= masks[row];
        OperationToken t; CHECK(d.startVerify(budget(), t).inProgress());
        const auto result = finish(d, b, t);
        CHECK(result.status.is(Err::CONFIG_MISMATCH) && result.mismatch.valid);
        CHECK(result.mismatch.registerAddress == addresses[row] && !result.mutationAttempted && !result.cleanupOwed);
      }
    }
  }
  // An externally changed force-link override is an observation contradicting
  // owned intent even if the same completed read has a failed release.
  for (const bool failRelease : {false,true}) {
    Bus b; Driver d; CHECK(d.bind(b.board(Variant::DP83822IF, 0)).ok());
    if (!initialize(d, b)) { CHECK(false); return; }
    CHECK(configure(d, b, desired).status.ok());
    b.vendor[0x0040] ^= 0x2000;
    if (failRelease) { b.releaseCall = static_cast<int>(b.calls); }
    OperationToken t; CHECK(d.startFiberRefresh(true, 21, budget(), t).inProgress());
    const auto result = finish(d, b, t);
    CHECK(result.status.is(failRelease ? Err::MDIO_ERROR : Err::CONFIG_MISMATCH));
    CHECK(result.mismatch.valid && result.mismatch.registerAddress == 0x0040 && b.restarts == 0);
    CHECK(d.fiberRefreshSnapshot().forceLinkKnown && !d.fiberRefreshSnapshot().forceLink);
    CHECK(d.settingsSnapshot().trust == ConfigurationTrust::DIRTY);
  }
}
void profileBounds() {
  // With three owned MMD fields this path uses two direct preflight reads,
  // three five-frame RMWs, BMCR RMW, then CR2, three MMD words and BMCR.
  const auto desired = profile(13, 7, Duplex::HALF);
  for (unsigned scenario = 0; scenario < 4; ++scenario) {
    Bus b; Driver d; CHECK(d.bind(b.board(Variant::DP83822IF, 0)).ok());
    if (!initialize(d, b)) { CHECK(false); return; }
    auto limit = budget();
    if (scenario == 0) { limit.io.maxFrames = 32; }
    if (scenario == 1) { limit.io.deadlineUs = b.now + 1 + 33 * 4 + 11 * 8; }
    if (scenario == 3) { limit.io.maxFrames = 33; }
    const auto start = b.trace.size();
    const auto calls = b.calls;
    OperationToken t; CHECK(d.startConfigure(desired, limit, t).inProgress());
    if (scenario == 2) {
      CHECK(d.pollOperation(t).inProgress() && d.pollOperation(t).inProgress());
      CHECK(b.trace.size() == start + 2);
      // Scheduler returned with exactly the advertised suffix cost remaining.
      b.now = limit.io.deadlineUs - 1 - (31 * 4 + 9 * 8);
    }
    const auto r = finish(d, b, t);
    if (scenario == 3) {
      CHECK(r.status.ok() && b.trace.size() == start + 33 && b.calls == calls + 11);
    } else {
      CHECK(r.status.is(Err::OPERATION_TIMEOUT) && !r.cleanupOwed && !r.mutationPossible);
      CHECK(r.status.detail == static_cast<int32_t>(scenario == 0 ? TimeoutDetail::FRAME_BUDGET :
                                                                  TimeoutDetail::BOUND_ADMISSION));
      CHECK(b.trace.size() == start + (scenario == 2 ? 2U : 0U));
      CHECK(b.calls == calls + (scenario == 2 ? 2U : 0U));
    }
  }
  for (unsigned prefix = 0; prefix < 11; ++prefix) {
    Bus b; Driver d; CHECK(d.bind(b.board(Variant::DP83822HF, 0)).ok());
    if (!initialize(d, b)) { CHECK(false); return; }
    OperationToken t;
    CHECK(d.startConfigure(desired, budget(), t).inProgress());
    for (unsigned n = 0; n < prefix; ++n) { CHECK(d.pollOperation(t).inProgress()); }
    const auto calls = b.calls, clocks = b.clocks;
    CHECK(d.cancel(t).ok());
    const auto r = finish(d, b, t);
    CHECK(r.status.is(Err::CANCELLED) && r.cleanupOwed == (prefix >= 3));
    CHECK(calls == b.calls && clocks == b.clocks);
    CHECK(configure(d, b, desired).status.ok());
    expectProfile(b, 13, 7, Duplex::HALF);
  }
}
#include "p22_fiber_medium.inc"

void retainedOpticalConfiguration() {
  for (const auto grade : {Variant::DP83822IF, Variant::DP83822HF}) {
    Bus bus;
    Driver driver;
    CHECK(driver.bind(bus.board(grade, 0)).ok() && initialize(driver, bus));
    OperationToken token;
    CHECK(driver.startConfigure(profile(0, 0, Duplex::FULL), budget(), token).inProgress());
    pollToResult(driver, bus, token);
    CHECK(driver.operationSnapshot().status.ok());
    CHECK(driver.settingsSnapshot().trust == ConfigurationTrust::VERIFIED);

    bus.c22[0] = 0x2000; // Independent observation after successful full-duplex configuration.
    const auto first = bus.trace.size();
    const auto calls = bus.calls;
    LinkSnapshot sample;
    CHECK(driver.readLinkStatus(sample, budget().io).ok() && sample.rawBmcr == 0x2000);
    CHECK(bus.calls == calls + 1 && bus.trace.size() == first + 4);
    const auto live = driver.settingsSnapshot();
    CHECK(live.trust == ConfigurationTrust::DIRTY && live.observedStale && live.rawBmcr == 0x2000);
    CHECK(live.desiredValid && live.desired.forced.duplex == Duplex::FULL);

    const auto clocks = bus.clocks;
    OperationResult result;
    CHECK(driver.takeResult(token, result).ok());
    CHECK(result.token.value == token.value && result.kind == OperationKind::CONFIGURE && result.status.ok());
    CHECK(!result.mismatch.valid && !result.cleanupOwed);
    CHECK(bus.calls == calls + 1 && bus.clocks == clocks);

    // The same observation between admission and the first configuration poll
    // belongs to the link reader. The new operation still owns its readbacks.
    CHECK(driver.startConfigure(profile(0, 0, Duplex::FULL), budget(), token).inProgress());
    CHECK(driver.readLinkStatus(sample, budget().io).ok() && sample.rawBmcr == 0x2000);
    result = finish(driver, bus, token);
    CHECK(result.status.ok() && !result.mismatch.valid && !result.cleanupOwed);
    CHECK(driver.settingsSnapshot().trust == ConfigurationTrust::VERIFIED);
  }
}

void fiberOperations() {
  vectors(); invalidIntent(); interruptedControls(); profileBounds(); refresh(); interruptedRefresh();
  opticalLinkHistory(); retainedOpticalConfiguration(); opticalInterfaceOwnership(); mediumTransitions(); combinedTransitions();
}
}

int main(int argc, char** argv) {
  const test::Suite suites[] = {{"fiber", fiberOperations}, {"--verify-empty-suite", [] {}}};
  return test::runSuites(argc, argv, suites, "fiber");
}
