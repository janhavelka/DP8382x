#include "support/Check.h"
#include <DP8382x/DP8382x.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

namespace {
using namespace DP8382x;
using Driver = ::DP8382x::DP8382x;
struct Frame { bool write; unsigned reg, target, value; };
struct Bus {
  std::array<uint16_t,32> words{};
  std::array<uint16_t,0x500> vendor{};
  std::vector<Frame> trace;
  uint16_t sor{}, rcsr{}, selector{}, address{}, errors{}, captured{}, indication{};
  bool fiber{}, link{true};
  PortMirror portMirror{PortMirror::UNSPECIFIED};
  int fail{-1}, failRelease{-1}, changeMode{-1};
  bool uncertain{};
  unsigned clocks{}, calls{}, pulses{};
  uint64_t now{100};
  void reset() {
    words.fill(0);
    words[0] = 0x3100; words[2] = 0x2000; words[3] = 0xA240; words[4] = 0x01E1;
    words[10] = fiber ? 0x4000 : 0; words[17] = 0x0108; words[22] = 0x0100;
    words[23] = rcsr; words[25] = 0x8021; words[27] = 0x007D; words[28] = 0x05EE;
    vendor[0x0467] = sor;
  }
  Config board(Variant grade, unsigned role, bool optical) {
    fiber = optical;
    // Literal SOR and RCSR declarations for MII, both RMII clocks and RGMII.
    constexpr uint16_t straps[]{0x0FC3,0x0FE3,0x0FF3,0x0DC3};
    sor = static_cast<uint16_t>(straps[role] & (optical ? 0xFBFFU : 0xFFFFU));
    constexpr uint16_t interfaces[]{0,0x0020,0x00A0,0x0200};
    rcsr = interfaces[role]; reset();
    Config c; c.variant = grade; c.phyAddress = 1;
    c.medium = optical ? Medium::FIBER : Medium::COPPER;
    c.interface = role == 0 ? MacInterface::MII : role == 3 ? MacInterface::RGMII : MacInterface::RMII;
    if (role == 1 || role == 2) c.rmiiClock = role == 1 ? RmiiClock::LEADER_25MHZ : RmiiClock::FOLLOWER_50MHZ;
    c.dp83822Led1Mode = 1; c.dp83822SignalDetectWired = optical;
    c.portMirror = portMirror;
    c.transport = {this,execute,clock,{8,4,1}}; return c;
  }
  static uint64_t clock(void* ctx) noexcept { auto& b = *static_cast<Bus*>(ctx); ++b.clocks; return b.now; }
  uint16_t read(unsigned target) {
    if (target == 18 || target == 19) {
      const auto retained = words[target];
      words[target] = 0; // Exercise the conservative RC/W interrupt-mask model.
      return retained;
    }
    if (target == 0x4A1) {
      const auto retained = vendor[target];
      vendor[target] &= 0xFF00;
      return retained;
    }
    if (target == 16) return link ? 5 : 0;
    if (target == 22) {
      const auto value = static_cast<uint16_t>(words[22] | indication);
      indication &= 0xFBFF; return value; // Only loss is RC.
    }
    if (target == 27) return static_cast<uint16_t>((captured << 8U) | words[27]);
    return target < 32 ? words[target] : vendor[target];
  }
  void write(unsigned target, uint16_t word) {
    if (target == 31 && word == 0x8000) { reset(); return; }
    if (target == 31) return;
    if (target == 22) { words[22] = static_cast<uint16_t>((word & 0x705FU) | 0x0100U); return; }
    if (target == 27) {
      words[27] = word & 0x00FFU;
      if (word & 0x8000U) { ++pulses; captured = errors; errors = 0; }
      return;
    }
    if (target == 0x4A0 && (word & 0x80U)) vendor[0x4A1] |= 0x1000U;
    if (target == 0) word &= 0x7D80;
    if (target == 25) word = static_cast<uint16_t>((word & 0xC0E0U) | 1U);
    (target < 32 ? words[target] : vendor[target]) = word;
  }
  static BatchResult execute(void* ctx, const MdioBatch& batch, const IoBudget&) noexcept {
    auto& b = *static_cast<Bus*>(ctx);
    const auto call = b.calls++;
    BatchResult result; result.status = result.releaseStatus = Status::Ok(); result.controllerReusable = true;
    for (uint8_t i = 0; i < batch.frameCount; ++i) {
      const auto& f = batch.frames[i]; auto& r = result.frames[i];
      const unsigned reg = f.registerAddress;
      const bool indirect = reg == 14 && (b.selector & 0x4000U) != 0;
      const unsigned target = indirect ? b.address : reg;
      const bool failed = static_cast<int>(b.trace.size()) == b.fail;
      const bool write = f.kind == FrameKind::WRITE;
      uint16_t value = f.value;
      if (f.readIndex != NO_READ_INDEX) {
        const auto prior = result.frames[f.readIndex].value;
        if (!f.acceptsRead(prior)) { result.status = Status::Error(Err::CONFIG_MISMATCH,"RMW guard"); break; }
        value = static_cast<uint16_t>((prior & f.preserveMask) | value);
      }
      if (!failed || b.uncertain) {
        if (write && reg == 13) b.selector = value;
        else if (write && reg == 14 && !indirect) b.address = value;
        else if (indirect && b.selector != 0x401F) value = 0;
        else if (write) b.write(target,value);
        else {
          value = b.read(target);
          if (reg == 0 && static_cast<int>(b.trace.size()) == b.changeMode) value ^= 0x0100U;
        }
      }
      b.trace.push_back({write,reg,target,value}); b.now += 2;
      r.attempted = true;
      if (failed) { r.effectPossible = b.uncertain; result.status = Status::Error(Err::MDIO_TIMEOUT,"frame cut"); break; }
      r.completed = true; r.valueValid = !write; if (!write) r.value = value;
    }
    if (static_cast<int>(call) == b.failRelease) {
      result.releaseStatus = Status::Error(Err::MDIO_ERROR,"release cut"); result.controllerReusable = false;
    }
    return result;
  }
};

OperationBudget budget() { return {{8000000,1024},11,8}; }
void pollOne(Driver& d, Bus& b, OperationToken t) {
  const auto op = d.operationSnapshot();
  if (op.nextPollValid) b.now = std::max(b.now,op.nextPollAtUs);
  if (op.busQuietValid) b.now = std::max(b.now,op.busQuietUntilUs);
  d.pollOperation(t);
}
struct DiagnosticDelivery : OperationResult {
  BistResult bist{};
  LoopbackResult loopback{};
};
DiagnosticDelivery finish(Driver& d, Bus& b, OperationToken t) {
  for (unsigned n = 0; n < 400 && d.operationSnapshot().state == OperationState::RUNNING; ++n) {
    pollOne(d,b,t);
  }
  DiagnosticDelivery result;
  OperationResultOutputs outputs;
  outputs.bist = &result.bist;
  outputs.loopback = &result.loopback;
  CHECK(d.takeResult(t, result, outputs).ok());
  return result;
}
void ready(Driver& d, Bus& b, Variant grade, unsigned role = 0, bool optical = false) {
  CHECK(d.bind(b.board(grade,role,optical)).ok());
  OperationToken t; CHECK(d.startInitialize({},budget(),t).inProgress());
  CHECK(finish(d,b,t).status.ok());
  auto p = optical ? forcedFiberSettings(Duplex::FULL) : LinkSettings{};
  if (!optical) p.advertisement.technologyMask = 15;
  CHECK(d.startConfigure(p,budget(),t).inProgress()); CHECK(finish(d,b,t).status.ok());
  b.trace.clear();
}
constexpr Variant grades[]{Variant::DP83822I,Variant::DP83822H,Variant::DP83822IF,Variant::DP83822HF};
bool effect(const Frame& f, unsigned reg, unsigned word) { return f.write && f.target == reg && f.value == word; }
void loopback() {
  // The final BMCR after FIFO (and copper pair) restoration must still
  // agree with AN or forced FX. Change just that read, leaving the PHY intact.
  for (bool optical : {false,true}) {
    int last = -1;
    for (bool inject : {false,true}) {
      Bus b; Driver d; ready(d,b,Variant::DP83822IF,0,optical);
      LoopbackOptions o; o.mode = LoopbackMode::REVERSE;
      o.maintenanceAdmitted = o.partnerReady = o.termination100Ohm = true;
      OperationToken t;
      CHECK(d.startLoopback(o,budget(),t).inProgress() && finish(d,b,t).status.ok());
      b.trace.clear();
      b.changeMode = last;
      CHECK(d.stopLoopback(budget(),t).inProgress());
      const auto result = finish(d,b,t);
      if (!inject) {
        CHECK(result.status.ok() && result.persistentRestored);
        for (unsigned i=0; i<b.trace.size(); ++i) {
          if (!b.trace[i].write && b.trace[i].reg==0) last=static_cast<int>(i);
        }
        CHECK(last>0);
      } else {
        CHECK(result.status.is(Err::CONFIG_MISMATCH) && result.cleanupOwed && result.temporaryMayBeActive);
        CHECK(!result.persistentRestored && !result.loopback.stopped && b.trace.size()==static_cast<unsigned>(last+1));
        CHECK(result.mismatch.valid && result.mismatch.registerAddress==0 && result.mismatch.mask==0x3100);
        CHECK(result.mismatch.expected==(optical?0x2100:0x1000) && result.mismatch.observed==b.trace.back().value);
      }
    }
  }
  for (const auto grade : grades) for (unsigned role = 0; role < 4; ++role) {
    for (const auto speed : {LinkSpeed::MBPS_10,LinkSpeed::MBPS_100}) {
      for (unsigned mode = 0; mode < 7; ++mode) {
        Bus b; Driver d; ready(d,b,grade,role);
        LoopbackOptions o; o.mode = static_cast<LoopbackMode>(mode); o.speed = speed;
        o.maintenanceAdmitted = o.partnerReady = o.externalFixture = o.termination100Ohm = true;
        o.transmitOnLine = mode == 0 && speed == LinkSpeed::MBPS_100;
        if (mode == 5) {
          // PHYSTS reports the resolved AN speed. Use a forced 10/full profile for the 10M row.
          if (speed == LinkSpeed::MBPS_10) {
            LinkSettings p; p.mode = LinkMode::FORCED; p.advertisement.technologyMask = 0; p.forced = {speed,Duplex::FULL};
            OperationToken t; CHECK(d.startConfigure(p,budget(),t).inProgress()); CHECK(finish(d,b,t).status.ok());
          }
          o.reverseFifoDepth = static_cast<uint8_t>(role);
        }
        b.words[25] |= 0x4000; // Retained manual route while automatic routing is selected.
        const auto pair = b.words[25];
        OperationToken t; const auto clocks = b.clocks, calls = b.calls;
        CHECK(d.startLoopback(o,budget(),t).inProgress()); CHECK(b.clocks == clocks && b.calls == calls);
        const auto r = finish(d,b,t); CHECK(r.status.ok() && r.loopback.controlsVerified && !r.loopback.hardResetExit);
        constexpr unsigned selectors[]{0,1,2,4,8,16,0};
        CHECK((b.words[22] & 0x005F) == (selectors[mode] | (o.transmitOnLine ? 0x40U : 0U)));
        CHECK(((b.words[0] & 0x4000) != 0) == (mode == 0));
        if (mode < 5) CHECK(!(b.words[0] & 0x1000) && !(b.words[25] & 0x8000));
        if (mode == 5) CHECK(((b.words[17] >> 8) & 3U) == role);
        CHECK(d.stopLoopback(budget(),t).inProgress()); CHECK(finish(d,b,t).persistentRestored);
        CHECK(b.words[25] == pair && b.words[22] == 0x0100 && b.words[17] == 0x0108);
        for (const auto& f : b.trace) CHECK(!effect(f,31,0x8000) && !effect(f,31,0x4000));
      }
    }
  }
  for (const auto grade : {Variant::DP83822IF,Variant::DP83822HF}) for (unsigned role = 0; role < 3; ++role) {
    Bus b; Driver d; ready(d,b,grade,role,true);
    LoopbackOptions o; o.maintenanceAdmitted = o.partnerReady = o.termination100Ohm = o.externalFixture = true;
    OperationToken t;
    const auto calls = b.calls, clocks = b.clocks;
    for (unsigned mode = 0; mode < 7; ++mode) if (mode != 5) {
      o.mode = static_cast<LoopbackMode>(mode); CHECK(!d.startLoopback(o,budget(),t).inProgress());
    }
    BistOptions bist; bist.loopback = o; CHECK(!d.startBist(bist,budget(),t).inProgress());
    CHECK(b.calls == calls && b.clocks == clocks);
    o.mode = LoopbackMode::REVERSE;
    CHECK(d.startLoopback(o,budget(),t).inProgress()); CHECK(finish(d,b,t).status.ok());
    CHECK(b.words[22] == 0x0110 && d.stopLoopback(budget(),t).inProgress()); CHECK(finish(d,b,t).persistentRestored);
    for (const auto& f : b.trace) if (f.write) CHECK(f.reg != 4 && f.reg != 9 && f.reg != 11 && f.reg != 25);
  }
}

BistOptions settings(BistProcedure procedure = BistProcedure::CONFIGURED) {
  BistOptions o; o.procedure = procedure; o.observationUs = 77;
  o.loopback.maintenanceAdmitted = true;
  if (procedure != BistProcedure::CONFIGURED) {
    o.loopback.allowHardResetExit = true;
    o.useLoopback = procedure != BistProcedure::PARTNER_GUIDE;
    if (procedure == BistProcedure::ANALOG_GUIDE) {
      o.loopback.mode = LoopbackMode::ANALOG; o.loopback.termination100Ohm = true;
    } else if (procedure == BistProcedure::PARTNER_GUIDE) {
      o.counterMode = BistCounterMode::WRAP;
    } else {
      o.mode = BistMode::OFF; o.loopback.mode = LoopbackMode::REVERSE;
      o.loopback.partnerReady = true; o.loopback.reverseFifoDepth = 1;
    }
  }
  return o;
}
void bist() {
  constexpr BistMode modes[]{BistMode::OFF,BistMode::GENERATOR,BistMode::CHECKER,BistMode::GENERATOR_CHECKER};
  for (const auto grade : grades) for (unsigned mode = 0; mode < 4; ++mode) for (unsigned count = 0; count < 2; ++count) {
    Bus b; Driver d; ready(d,b,grade);
    auto o = settings(); o.mode = modes[mode]; o.counterMode = count ? BistCounterMode::WRAP : BistCounterMode::SATURATE;
    o.ipgCode = count ? 255 : 0; o.packetBytes = count ? 0 : 2047;
    OperationToken t; CHECK(d.startBist(o,budget(),t).inProgress()); CHECK(finish(d,b,t).status.ok());
    CHECK(b.words[22] == (0x0100 | (mode << 12U) | (count << 14U)));
    CHECK(b.words[27] == (count ? 255 : 0) && b.words[28] == o.packetBytes);
    b.indication = 0x0E00; b.errors = 255; const auto pulses = b.pulses;
    CHECK(d.startBistAcquire({false,true},budget(),t).inProgress()); const auto measured = finish(d,b,t);
    CHECK(measured.status.ok() && measured.bist.measurementValid && measured.bist.errorBytes == 255);
    CHECK(b.pulses == pulses + 1 && measured.bist.syncLossObserved && (measured.bist.rawAfter & 0x0400) == 0);
    CHECK(measured.bist.saturated == !count && measured.bist.wrapPossible == bool(count));
    CHECK(measured.bist.outcome == (mode == 0 ? BistOutcome::DISABLED : BistOutcome::INCONCLUSIVE));
    b.indication = 0;
    CHECK(d.stopBist(budget(),t).inProgress()); CHECK(finish(d,b,t).persistentRestored);
    CHECK(b.words[22] == 0x0100 && b.words[27] == 125 && b.words[28] == 1518);
  }
  for (const auto procedure : {BistProcedure::ANALOG_GUIDE,BistProcedure::PARTNER_GUIDE,BistProcedure::PARTNER_REVERSE}) {
    Bus b; Driver d; ready(d,b,Variant::DP83822I);
    auto o = settings(procedure); OperationToken t;
    CHECK(d.startBist(o,budget(),t).inProgress()); const auto setup = finish(d,b,t); CHECK(setup.status.ok());
    const auto after = [&](std::size_t start,unsigned reg,unsigned word) {
      const auto first = b.trace.begin() + static_cast<std::ptrdiff_t>(start);
      const auto found = std::find_if(first,b.trace.end(),[&](const Frame& f) { return effect(f,reg,word); });
      CHECK(found != b.trace.end());
      return found == b.trace.end() ? b.trace.size() : static_cast<std::size_t>(found - b.trace.begin()) + 1U;
    };
    std::size_t index = after(0,31,0x8000); index = after(index,0,0x2100);
    if (procedure == BistProcedure::ANALOG_GUIDE) {
      index = after(index,22,0x0108); index = after(index,0x030B,0x3380); index = after(index,22,0x3108);
    } else index = after(index,22,procedure == BistProcedure::PARTNER_GUIDE ? 0x7100 : 0x0110);
    if (procedure != BistProcedure::PARTNER_REVERSE) {
      b.indication = 0x0A00; b.errors = 3;
      CHECK(d.startBistAcquire({},budget(),t).inProgress());
      const auto r = finish(d,b,t); CHECK(r.status.ok() && r.bist.counterValid);
      CHECK(r.bist.outcome == (procedure == BistProcedure::PARTNER_GUIDE ? BistOutcome::INCONCLUSIVE : BistOutcome::ERRORS_OBSERVED));
      index = after(index,27,0x807D); CHECK(index < b.trace.size() && !b.trace[index].write && b.trace[index].reg == 27);
      if (procedure == BistProcedure::PARTNER_GUIDE) {
        const auto start = b.now; b.errors = 1;
        CHECK(d.startBistAcquire({false,false,true},budget(),t).inProgress());
        const auto peer = finish(d,b,t);
        CHECK(peer.status.ok() && peer.bist.outcome == BistOutcome::ERRORS_OBSERVED && b.now >= start + 1000000U);
      }
    }
    b.indication = 0;
    CHECK(d.stopBist(budget(),t).inProgress()); const auto stop = finish(d,b,t);
    if (procedure == BistProcedure::ANALOG_GUIDE) {
      CHECK(!stop.status.ok() && !stop.persistentRestored && stop.cleanupOwed);
      CHECK(d.startInitialize({ResetKind::HARD},budget(),t).inProgress());
      const auto hard = finish(d,b,t); CHECK(!hard.status.ok() && !hard.persistentRestored && hard.cleanupOwed);
    } else CHECK(stop.persistentRestored);
  }
  for (unsigned packet = 0; packet < 2048; ++packet) {
    Bus b; Driver d; ready(d,b,grades[packet % 4],(packet / 4) % 4);
    OperationToken t; auto o = settings(); o.packetBytes = static_cast<uint16_t>(packet);
    o.ipgCode = static_cast<uint16_t>(packet % 256);
    CHECK(d.startBist(o,budget(),t).inProgress()); CHECK(finish(d,b,t).status.ok());
    CHECK(b.words[28] == packet && b.words[27] == packet % 256);
  }
  for (const bool link : {false,true}) {
    Bus b; Driver d; ready(d,b,Variant::DP83822I);
    OperationToken t; auto o = settings(); o.useLoopback = true; o.loopback.mode = LoopbackMode::DIGITAL;
    b.link = link;
    CHECK(d.startBist(o,budget(),t).inProgress()); CHECK(finish(d,b,t).status.ok());
    b.indication = 0x0A00; b.errors = 1;
    CHECK(d.startBistAcquire({},budget(),t).inProgress()); const auto r = finish(d,b,t);
    CHECK(r.status.ok() && r.bist.measurementValid && r.bist.intervalUncertain == !link);
    CHECK(r.bist.outcome == (link ? BistOutcome::ERRORS_OBSERVED : BistOutcome::INCONCLUSIVE));
  }
}
// SNLS505H table 8-12: CR3 [6:5]. The two swaps are independent on this family.
void mirror() {
  struct Case { PortMirror declared; bool pair, polarity; uint16_t active, restored; };
  constexpr Case cases[]{{PortMirror::MIRRORED,true,true,0x0060,0x0060},{PortMirror::NORMAL,false,false,0,0},
    {PortMirror::UNSPECIFIED,true,true,0,0x0060},{PortMirror::UNSPECIFIED,true,false,0,0x0020},
    {PortMirror::UNSPECIFIED,false,true,0,0x0040}};
  for (const auto grade : grades) for (const auto& test : cases) for (unsigned mode = 0; mode < 7; ++mode) {
    Bus b; Driver d; b.portMirror = test.declared;
    CHECK(d.bind(b.board(grade,0,false)).ok());
    OperationToken t; CHECK(d.startInitialize({},budget(),t).inProgress()); CHECK(finish(d,b,t).status.ok());
    LinkSettings p; p.advertisement.technologyMask = 15; p.crossover.swapPair = test.pair; p.crossover.swapPolarity = test.polarity;
    CHECK(d.startConfigure(p,budget(),t).inProgress()); CHECK(finish(d,b,t).status.ok());
    CHECK(b.words[11] == test.restored);
    LoopbackOptions o; o.mode = static_cast<LoopbackMode>(mode);
    o.maintenanceAdmitted = o.partnerReady = o.externalFixture = o.termination100Ohm = true;
    CHECK(d.startLoopback(o,budget(),t).inProgress()); CHECK(finish(d,b,t).loopback.controlsVerified);
    CHECK(b.words[11] == (mode < 5 ? test.active : test.restored));
    // The session owns the swaps. A complete observation returns them and proves no loss.
    const auto basic = b.words[1]; b.words[1] = 0x0004; // Agrees with PHYSTS 0005: link up.
    const auto first = b.trace.size();
    LinkSnapshot link; CHECK(d.isInitialized() && d.readLinkStatus(link,{8000000,16}).ok());
    CHECK(b.trace.size() == first + 11U && link.rawCr3 == (mode < 5 ? test.active : test.restored));
    CHECK(d.isInitialized() && d.loopbackSnapshot().temporaryMayBeActive);
    b.words[1] = basic;
    CHECK(d.stopLoopback(budget(),t).inProgress()); CHECK(finish(d,b,t).persistentRestored);
    CHECK(b.words[11] == test.restored && d.settingsSnapshot().trust == ConfigurationTrust::VERIFIED);
    // The restored profile is the new comparison value.
    b.words[11] ^= 0x0020; b.words[1] = 0x0004;
    CHECK(d.readLinkStatus(link,{8000000,16}).detail == static_cast<int32_t>(ConfigDetail::DEVICE_INVALIDATED));
    CHECK(!d.isInitialized());
  }
}
void failures() {
  {
    Bus bus; Driver phy; ready(phy,bus,Variant::DP83822I);
    bus.words[27]=0x53; bus.words[28]=0x123;
    OperationToken token;
    CHECK(phy.startBist(settings(BistProcedure::ANALOG_GUIDE),budget(),token).inProgress());
    for (unsigned i=0;i<64 && (bus.trace.empty() || !effect(bus.trace.back(),31,0x8000));++i) {
      pollOne(phy,bus,token);
    }
    CHECK(!bus.trace.empty() && effect(bus.trace.back(),31,0x8000));
    CHECK(phy.cancel(token).ok());
    const auto reset=finish(phy,bus,token);
    CHECK(reset.status.is(Err::CANCELLED) && reset.commandAccepted && reset.cleanupOwed && !reset.temporaryMayBeActive);
    CHECK(phy.startInitialize({ResetKind::NONE},budget(),token).is(Err::BUSY));
    CHECK(phy.startInitialize({ResetKind::HARD},budget(),token).inProgress());
    const auto restored=finish(phy,bus,token);
    CHECK(restored.status.ok() && restored.persistentRestored && !restored.cleanupOwed);
    CHECK(bus.words[27]==0x53 && bus.words[28]==0x123);
  }
  Bus b; Driver d; ready(d,b,Variant::DP83822I);
  auto o = settings(); OperationToken t{900};
  const auto clocks = b.clocks, calls = b.calls;
  for (const auto mode : {BistMode::SINGLE_PACKET,static_cast<BistMode>(99)}) {
    o.mode = mode; CHECK(!d.startBist(o,budget(),t).inProgress());
  }
  o = settings(); o.loopback.maintenanceAdmitted = false; CHECK(!d.startBist(o,budget(),t).inProgress());
  o = settings(); o.interPacketGapBytes = 17; CHECK(!d.startBist(o,budget(),t).inProgress());
  o = settings(); o.ipgCode = 256; CHECK(!d.startBist(o,budget(),t).inProgress());
  o = settings(); o.packetBytes = 2048; CHECK(!d.startBist(o,budget(),t).inProgress());
  o = settings(BistProcedure::ANALOG_GUIDE); o.loopback.allowHardResetExit = false;
  CHECK(!d.startBist(o,budget(),t).inProgress() && b.clocks == clocks && b.calls == calls && t.value == 900);
  o = settings(); CHECK(d.startBist(o,budget(),t).inProgress()); CHECK(finish(d,b,t).status.ok());
  b.errors = 17; b.indication = 0x0E00; const auto pulses = b.pulses;
  // PHYSTS, BISCR, capture command, failing returned count.
  b.fail = int(b.trace.size()) + 3;
  CHECK(d.startBistAcquire({},budget(),t).inProgress()); const auto r = finish(d,b,t);
  CHECK(r.status.is(Err::MDIO_TIMEOUT) && r.bist.historyLost && !r.bist.counterValid && !r.bist.measurementValid);
  CHECK(r.bist.beforeValid && (r.bist.rawBefore & 0x0400) && b.pulses == pulses + 1 && b.errors == 0);
  const auto e = d.evidenceSnapshot().samples[static_cast<unsigned>(EvidenceSource::BISCR)];
  CHECK(e.eventBits & 0x0400);
  b.indication = 0; CHECK(d.stopBist(budget(),t).inProgress()); CHECK(finish(d,b,t).persistentRestored);
  auto zero = budget(); zero.io.maxFrames = 0;
  const auto before = b.clocks, callsBefore = b.calls;
  CHECK(d.startBist(o,zero,t).is(Err::OPERATION_TIMEOUT) && b.clocks == before && b.calls == callsBefore);
  // The first three frames select the opaque register. Only the target
  // write can make separate restoration of 030B necessary.
  Bus base; Driver traced; ready(traced,base,Variant::DP83822IF);
  o = settings(BistProcedure::ANALOG_GUIDE);
  CHECK(traced.startBist(o,budget(),t).inProgress()); CHECK(finish(traced,base,t).status.ok());
  const auto pos = std::find_if(base.trace.begin(),base.trace.end(),[](const Frame& f) { return effect(f,0x030B,0x3380); });
  CHECK(pos != base.trace.end()); if (pos == base.trace.end()) return;
  for (unsigned prefix = 0; prefix < 4; ++prefix) for (const bool possible : {false,true}) {
    Bus cut; Driver x; ready(x,cut,Variant::DP83822IF);
    cut.fail = int(pos-base.trace.begin()) - 3 + int(prefix); cut.uncertain = possible;
    CHECK(x.startBist(o,budget(),t).inProgress()); const auto failed = finish(x,cut,t);
    CHECK(failed.status.is(Err::MDIO_TIMEOUT) && failed.cleanupOwed);
    CHECK(x.stopBist(budget(),t).inProgress()); const auto stopped = finish(x,cut,t);
    CHECK(stopped.status.ok() == (prefix != 3 || !possible));
    CHECK(stopped.persistentRestored == stopped.status.ok() && stopped.cleanupOwed == !stopped.status.ok());
  }
  Bus lost; Driver checker; ready(checker,lost,Variant::DP83822H);
  CHECK(checker.startBist(settings(),budget(),t).inProgress()); CHECK(finish(checker,lost,t).status.ok());
  lost.fail = int(lost.trace.size()); lost.uncertain = true; lost.indication = 0x0400;
  EvidenceSnapshot raw; CHECK(checker.acquireEvidence(evidenceBit(EvidenceSource::BISCR),raw,budget().io).is(Err::MDIO_TIMEOUT));
  CHECK(checker.clearEvidence().ok());
  lost.indication = 0x0A00; lost.errors = 3;
  CHECK(checker.startBistAcquire({},budget(),t).inProgress()); const auto ended = finish(checker,lost,t);
  CHECK(ended.bist.historyLost && ended.bist.intervalUncertain && ended.bist.outcome == BistOutcome::INCONCLUSIVE);
}

enum class Stage { START, CAPTURE, STOP };
struct Scenario {
  bool prbs;
  LoopbackMode loop;
  BistProcedure guide;
  bool fiber{false};
};
void beginStage(Driver& d, Bus& b, const Scenario& s, Stage stage, OperationToken& t) {
  ready(d,b,s.fiber ? Variant::DP83822HF : Variant::DP83822H,0,s.fiber);
  LoopbackOptions loop;
  loop.mode = s.loop;
  loop.maintenanceAdmitted = loop.termination100Ohm = loop.externalFixture = loop.partnerReady = true;
  loop.transmitOnLine = s.loop == LoopbackMode::MII;
  const auto start = s.prbs ? d.startBist(settings(s.guide),budget(),t) : d.startLoopback(loop,budget(),t);
  CHECK(start.inProgress()); if (stage == Stage::START) return;
  CHECK(finish(d,b,t).status.ok());
  b.trace.clear();
  if (stage == Stage::CAPTURE) {
    b.indication = 0x0E00; b.errors = 0xA3;
    CHECK(d.startBistAcquire({false,false,s.guide == BistProcedure::PARTNER_GUIDE},budget(),t).inProgress());
  } else {
    const auto stop = s.prbs ? d.stopBist(budget(),t) : d.stopLoopback(budget(),t);
    CHECK(stop.inProgress());
  }
}
void sweep(const Scenario& s, Stage stage) {
  Bus base; Driver initial; OperationToken t;
  beginStage(initial,base,s,stage,t); const auto firstCall = base.calls;
  const auto normal = finish(initial,base,t);
  CHECK(normal.status.ok() || (s.guide == BistProcedure::ANALOG_GUIDE && stage == Stage::STOP));
  CHECK(!base.trace.empty());
  for (std::size_t cut = 0; cut < base.trace.size(); ++cut) for (const bool possible : {false,true}) {
    Driver d; Bus b; beginStage(d,b,s,stage,t); b.fail = int(cut); b.uncertain = possible;
    const auto r = finish(d,b,t);
    CHECK(r.status.is(Err::MDIO_TIMEOUT) && !r.persistentRestored && b.trace.size() == cut + 1U);
    CHECK(r.failingBatch.effectPossible == possible);
    if (stage != Stage::START) CHECK(r.cleanupOwed && r.temporaryMayBeActive);
    if (stage == Stage::CAPTURE) {
      CHECK(!r.bist.measurementValid);
      const auto& frame = base.trace[cut];
      if (frame.reg == 27 && !frame.write) CHECK(!r.bist.counterValid && r.bist.historyLost);
      if (frame.reg == 27 && frame.write) CHECK(r.bist.historyLost == possible);
    }
    // Each terminal result belongs to its own operation token. Snapshot reads
    // neither retry the failed batch nor consume further destructive evidence.
    const auto calls = b.calls, clocks = b.clocks;
    CHECK(d.operationSnapshot().cleanupOwed == r.cleanupOwed);
    CHECK(d.loopbackSnapshot().temporaryMayBeActive == r.temporaryMayBeActive);
    (void)d.bistSnapshot(); (void)d.evidenceSnapshot();
    CHECK(calls == b.calls && clocks == b.clocks);
  }
  for (unsigned call = 0; call < base.calls-firstCall; ++call) {
    Driver d; Bus b; beginStage(d,b,s,stage,t); b.failRelease = int(b.calls+call);
    const auto r = finish(d,b,t);
    CHECK(!r.status.ok() && !r.persistentRestored && !r.failingBatch.release.ok());
    if (stage != Stage::START) CHECK(r.cleanupOwed && r.temporaryMayBeActive);
    Driver interrupted; Bus timed; beginStage(interrupted,timed,s,stage,t);
    const auto target = timed.calls+call;
    for (unsigned n = 0; n < 400 && timed.calls < target; ++n) pollOne(interrupted,timed,t);
    const auto clocks = timed.clocks;
    CHECK(timed.calls == target && interrupted.cancel(t).ok() && timed.calls == target && timed.clocks == clocks);
    const auto cancelled = finish(interrupted,timed,t);
    CHECK(cancelled.status.is(Err::CANCELLED) && !cancelled.persistentRestored);
    if (stage != Stage::START) CHECK(cancelled.cleanupOwed && cancelled.temporaryMayBeActive);
  }
  for (const unsigned fault : {0U,1U,2U,3U,4U,5U}) {
    Driver d; Bus b; beginStage(d,b,s,stage,t);
    const auto calls = b.calls;
    if (fault < 3U) {
      b.now = budget().io.deadlineUs - 1 + fault;
      d.pollOperation(t);
    } else if (fault == 3) {
      for (unsigned n = 0; n < 20 && d.operationSnapshot().state == OperationState::RUNNING; ++n) d.pollOperation(t,0);
    } else if (fault == 4) {
      b.now = 0; d.pollOperation(t);
    } else {
      CHECK(d.invalidateDeviceState(InvalidationReason::EXTERNAL_RESET).ok());
    }
    const auto r = finish(d,b,t);
    CHECK(!r.status.ok() && !r.persistentRestored && b.calls == calls);
    if (fault == 5) CHECK(!r.temporaryMayBeActive && !d.isInitialized());
  }
}
void boundaries() {
  for (const auto mode : {LoopbackMode::MII,LoopbackMode::PCS_INPUT,LoopbackMode::PCS_OUTPUT,LoopbackMode::DIGITAL,
                          LoopbackMode::ANALOG,LoopbackMode::REVERSE,LoopbackMode::EXTERNAL}) {
    for (const auto stage : {Stage::START,Stage::STOP}) sweep({false,mode,BistProcedure::CONFIGURED},stage);
  }
  for (const auto stage : {Stage::START,Stage::STOP}) sweep({false,LoopbackMode::REVERSE,BistProcedure::CONFIGURED,true},stage);
  for (const auto guide : {BistProcedure::CONFIGURED,BistProcedure::ANALOG_GUIDE,BistProcedure::PARTNER_GUIDE,
                            BistProcedure::PARTNER_REVERSE}) {
    for (const auto stage : {Stage::START,Stage::CAPTURE,Stage::STOP}) {
      if (guide != BistProcedure::PARTNER_REVERSE || stage != Stage::CAPTURE)
        sweep({true,LoopbackMode::EXTERNAL,guide},stage);
    }
  }
}
#include "p22_optional.inc"
}
int main(int argc,char** argv) {
  const test::Suite suites[]{{"optional",optional},{"loopback",loopback},{"bist",bist},{"mirror",mirror},{"failures",[] { failures(); boundaries(); }}};
  return test::runSuites(argc,argv,suites);
}
