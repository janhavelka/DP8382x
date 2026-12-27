#include "support/PartSelection.h"
#include <DP8382x/DP8382x.h>
#include "../examples/portable/LinkStatus.h"

#include <array>
#include <cstdint>
#include <limits>

namespace {
using namespace DP8382x;
using Driver = ::DP8382x::DP8382x;

// SNLS647I table 8-34, SNLS783A table 8-35, SNLS638C table 7-19 and
// SNLS505H table 8-16 put fault evidence in PHYSTS before BMSR clears it.
MacInterface p22Interface = MacInterface::MII;
bool p22() { return isDp83822(test::declaredVariant); }
constexpr uint8_t faultMirrorTrace[] = {16, 1, 1, 0, 4, 5, 6, 25, 11, 16, 1};

// Script positions are physical reads, including destructive reads. No device
// masks or implementation decode helpers are used to construct expected values.
struct Controller {
  std::array<uint16_t, 32> words{};
  std::array<uint8_t, 2048> trace{};
  std::array<uint16_t, 2048> written{}; // Wire value of each write, read words stay zero.
  std::array<bool, 2048> writing{};
  std::array<uint8_t, 512> sizes{};
  uint16_t selector{0}, address{0}, vod{0x8400};
  uint16_t finalStatusXor{0}, finalBasicXor{0};
  uint64_t now{100}, frameTime{2};
  unsigned frames{0}, calls{0}, clocks{0}, sampleIndex{0}, exclusions{0}, writes{0};
  unsigned delayedClock{0};
  int failFrame{-1}, lateCall{-1}, regressCall{-1}, releaseFailCall{-1}, malformedCall{-1};
  int changeAt{-1};
  bool effectFree{false}; // The failing frame never reaches the wire.
  bool sampling{false}, firstLow{false}, down{false}, locked{false}, stamps{false};
  PortMirror portMirror{PortMirror::UNSPECIFIED};
  bool clockLossApproved{false};
  uint16_t cr3ReadXor{0}; // Readback fault that starts with the first CR3 write.
  bool cr3Written{false};
  Driver* competitor{nullptr};
  Controller() { words[0] = 0x3100; words[4] = 0x0101; words[5] = 0x0101; words[6] = 1; }
  Config config(uint32_t phy = 1) noexcept {
    Config result;
    result.variant = test::declaredVariant;
    result.interface = p22() ? p22Interface : MacInterface::RMII;
    if (p22()) result.dp83822Led1Mode = 1;
    if (test::p25()) result.rmiiClock = RmiiClock::LEADER_25MHZ;
    result.phyAddress = phy;
    result.portMirror = portMirror;
    result.clockLossApproved = clockLossApproved;
    result.transport = {this, execute, clock, {8, 4, 1}};
    return result;
  }
  static uint64_t clock(void* context) noexcept {
    auto& bus = *static_cast<Controller*>(context);
    ++bus.clocks;
    if (bus.clocks == bus.delayedClock) bus.now += 15;
    return bus.now;
  }
  uint16_t read(uint8_t reg) noexcept {
    if (reg == 2) return 0x2000;
    if (reg == 3) return p22() ? 0xA240 : test::p25() ? 0xA140 : test::enhancedId2();
    if (reg == 0 && !sampling) words[0] = static_cast<uint16_t>(words[0] & 0x7DFFU);
    if (reg == 31) words[31] = 0;
    if (reg == 14 && selector == 0x4003) return 0; // MMD3 control after its reset completed.
    if (reg == 23 && test::p25()) return 0x0061; // RMII leader, no pending FIFO events.
    if (reg == 14 && selector == 0x401F) {
      if (p22() && address == 0x0467) {
        return p22Interface == MacInterface::MII ? 0x0FC3 : p22Interface == MacInterface::RMII ? 0x0FE3 : 0x0DC3;
      }
      if (p22() && address == 0x0468) return 0;
      if (address == 0x030E) return vod;
      if (address == 0x0467) return 0x1234;
      if (address == 0x0468) return 0x5678;
      if (address < words.size()) return words[address];
    }
    if (sampling) {
      const auto position = sampleIndex++;
      if (static_cast<int>(position) == changeAt) down = !down;
      if (reg == 1) {
        const auto word = words[1];
        words[1] &= 0xFFEFU; // BMSR[4] and its PHYSTS[6] indication clear on BMSR read.
        words[16] &= 0xFFBFU;
        const bool latchedLow = firstLow && position == 1U;
        return static_cast<uint16_t>((word & ((down || latchedLow) ? 0xFFFBU : 0xFFFFU)) ^
            (position == 10U ? finalBasicXor : 0));
      }
      if (reg == 16) return static_cast<uint16_t>((words[16] & (down ? 0xFFFEU : 0xFFFFU)) ^
          (position == 9U ? finalStatusXor : 0));
    }
    if (reg == 11 && cr3Written) return static_cast<uint16_t>(words[11] ^ cr3ReadXor);
    const auto value = words[reg];
    if (reg == 6) words[6] = static_cast<uint16_t>(value & 0xFFFDU);
    return value;
  }
  void write(uint8_t reg, uint16_t value) noexcept {
    ++writes;
    if (reg == 13) selector = value;
    else if (reg == 14 && selector == 0x001F) address = value;
    else if (reg == 14 && selector == 0x401F && address == 0x030E) vod = value;
    else {
      words[reg] = value;
      if (reg == 11) cr3Written = true;
      if (reg == 31 && (value & 0x8000U) != 0) {
        // Only this reset reloads CR3. The PCS reset and the restart keep it.
        words[0] = 0x3100; words[4] = 0x01E1; words[9] = words[10] = words[11] = 0; words[25] = 0x8001;
        vod = 0x8400;
      }
    }
  }
  static BatchResult execute(void* context, const MdioBatch& batch, const IoBudget& budget) noexcept {
    auto& bus = *static_cast<Controller*>(context);
    BatchResult result;
    result.releaseStatus = Status::Ok();
    result.controllerReusable = true;
    if (bus.locked) {
      result.status = {Err::BUSY, static_cast<int32_t>(BusyDetail::OWNER_ADMISSION), "Owned"};
      return result;
    }
    bus.locked = true;
    result.status = Status::Ok();
    const auto call = bus.calls++;
    CHECK(call < bus.sizes.size());
    bus.sizes[call] = batch.frameCount;
    CHECK(batch.frameCount <= budget.maxFrames);
    for (uint8_t i = 0; i < batch.frameCount; ++i) {
      const auto& frame = batch.frames[i];
      auto value = frame.value;
      if (frame.readIndex != 0xFF) {
        CHECK(frame.readIndex < i && result.frames[frame.readIndex].valueValid);
        if (!frame.acceptsRead(result.frames[frame.readIndex].value)) {
          result.status = Status::Error(Err::CONFIG_MISMATCH, "Dependent write guard");
          break;
        }
        value = static_cast<uint16_t>((result.frames[frame.readIndex].value & frame.preserveMask) | value);
      }
      CHECK(bus.frames < bus.trace.size());
      bus.trace[bus.frames] = frame.registerAddress;
      bus.writing[bus.frames] = frame.kind == FrameKind::WRITE;
      bus.written[bus.frames] = frame.kind == FrameKind::WRITE ? value : uint16_t{0};
      const bool fail = static_cast<int>(bus.frames++) == bus.failFrame;
      auto& receipt = result.frames[i];
      receipt.attempted = true;
      if (fail && bus.effectFree) {
        result.status = {Err::MDIO_TIMEOUT, -19019, "Injected link timeout"};
        break;
      }
      if (frame.kind == FrameKind::WRITE) bus.write(frame.registerAddress, value);
      else receipt.value = bus.read(frame.registerAddress);
      bus.now += bus.frameTime;
      if (bus.competitor) {
        uint16_t sentinel = 0xDEAD;
        CHECK(bus.competitor->readClause22(2, sentinel, budget).is(Err::BUSY));
        CHECK(sentinel == 0xDEAD);
        ++bus.exclusions;
      }
      if (fail) {
        receipt.effectPossible = true;
        result.status = {Err::MDIO_TIMEOUT, -19019, "Injected link timeout"};
        break;
      }
      receipt.completed = true;
      receipt.valueValid = frame.kind == FrameKind::READ;
      receipt.timeValid = bus.stamps;
      receipt.completedAtUs = bus.stamps ? bus.now : 0;
    }
    if (static_cast<int>(call) == bus.malformedCall) result.frames[0].attempted = false;
    if (static_cast<int>(call) == bus.lateCall) bus.now = budget.deadlineUs;
    if (static_cast<int>(call) == bus.regressCall) bus.now = 0;
    if (static_cast<int>(call) == bus.releaseFailCall) {
      result.releaseStatus = {Err::MDIO_ERROR, -19020, "Release failed"};
      result.controllerReusable = false;
    }
    bus.locked = false;
    return result;
  }
  void sample() noexcept {
    sampling = true; sampleIndex = 0;
  }
};

OperationBudget operationBudget() { return {{1000000, 512}, 10, 8}; }
Status drain(Driver& driver, Controller& bus, OperationToken token) {
  Status result{Err::IN_PROGRESS, 0, "Pending"};
  for (unsigned i = 0; i < 256 && result.inProgress(); ++i) {
    const auto snapshot = driver.operationSnapshot();
    if (snapshot.nextPollValid && bus.now < snapshot.nextPollAtUs) bus.now = snapshot.nextPollAtUs;
    result = driver.pollOperation(token);
    CHECK(!bus.locked);
  }
  CHECK(!result.inProgress());
  return result;
}
void initialize(Driver& driver, Controller& bus) {
  CHECK(driver.bind(bus.config()).ok());
  OperationToken token;
  CHECK(driver.startInitialize({ResetKind::NONE}, operationBudget(), token).inProgress());
  CHECK(drain(driver, bus, token).ok());
  OperationResult result;
  CHECK(driver.takeResult(token, result).ok());
}
void configure(Driver& driver, Controller& bus, const LinkSettings& settings) {
  bus.sampling = false;
  OperationToken token;
  CHECK(driver.startConfigure(settings, operationBudget(), token).inProgress());
  CHECK(drain(driver, bus, token).ok());
  OperationResult result;
  CHECK(driver.takeResult(token, result).ok());
  CHECK(driver.settingsSnapshot().trust == ConfigurationTrust::VERIFIED);
}
void up(Controller& bus, uint16_t physts = 0x0015) {
  bus.words[1] = static_cast<uint16_t>(0x0004U | ((physts & 0x0010U) ? 0x0020U : 0U));
  bus.words[16] = physts;
  bus.words[6] = 1;
  bus.down = false;
}
Status refresh(Driver& driver, Controller& bus, LinkSnapshot& output,
               IoBudget budget = {1000000, 11}) {
  bus.sample();
  return driver.readLinkStatus(output, budget);
}
const EvidenceSample& evidence(const EvidenceSnapshot& value, EvidenceSource source) {
  return value.samples[static_cast<uint8_t>(source)];
}

void readPlan() {
  Controller bus; Driver driver; initialize(driver, bus); up(bus);
  bus.firstLow = true;
  bus.words[6] = 3;
  bus.words[1] |= 0x10U;
  bus.words[16] |= 0x40U;
  bus.words[5] |= 0x2000U; // Partner RF advertises independently of latched fault evidence.
  const auto first = bus.frames;
  const auto call = bus.calls;
  const auto started = bus.now;
  const auto before = driver.evidenceSnapshot();
  LinkSnapshot result;
  CHECK(refresh(driver, bus, result).ok());
  CHECK(bus.frames == first + 11 && bus.calls == call + 2);
  CHECK(bus.sizes[call] == 8 && bus.sizes[call + 1] == 3);
  for (unsigned i = 0; i < 11; ++i) CHECK(bus.trace[first + i] == faultMirrorTrace[i]);
  CHECK(result.valid && !result.stale && result.linkUp);
  CHECK(result.rawBmsrFirst == 0x0030 && result.rawBmsrCurrent == 0x0024);
  CHECK(result.rawPhystsFirst == 0x0055 && result.rawPhystsFinal == 0x0015);
  CHECK(result.rawBmsrFinal == 0x0024 && result.rawAner == 3);
  CHECK(result.rawAnlpar == 0x2101);
  CHECK(result.resolvedModeValid && result.speed == LinkSpeed::MBPS_100 && result.duplex == Duplex::FULL);
  CHECK(result.pauseValid && !result.pauseRx && !result.pauseTx);
  CHECK(result.negotiation == NegotiationState::COMPLETE);
  CHECK(result.timeValid && result.observedAtUs >= bus.now);
  CHECK(result.observedSinceUs == started && result.observedSinceUs <= result.observedAtUs);
  CHECK(result.change == LinkChange::FIRST_VALID && result.observations == 1 && result.changes == 1);
  const auto retained = driver.evidenceSnapshot();
  CHECK(evidence(retained, EvidenceSource::BMSR).samples == evidence(before, EvidenceSource::BMSR).samples + 3);
  CHECK((evidence(retained, EvidenceSource::BMSR).observedZeros & 4U) != 0);
  CHECK(evidence(retained, EvidenceSource::PHYSTS).samples == evidence(before, EvidenceSource::PHYSTS).samples + 2);
  CHECK(evidence(retained, EvidenceSource::ANER).samples == evidence(before, EvidenceSource::ANER).samples + 1);
  CHECK(bus.words[6] == 1); // Exactly one event consumption.
  const auto frames = bus.frames, clocks = bus.clocks;
  for (unsigned i = 0; i < 20; ++i) {
    CHECK(driver.linkSnapshot().observations == 1);
    CHECK(driver.evidenceSnapshot().lastStatus.ok());
  }
  CHECK(bus.frames == frames && bus.clocks == clocks);
}

void transitions() {
  Controller bus; Driver driver; initialize(driver, bus); up(bus);
  LinkSnapshot result;
  CHECK(refresh(driver, bus, result).ok());
  const auto initial = result;
  CHECK(refresh(driver, bus, result).ok());
  CHECK(result.change == LinkChange::REPEATED && result.changes == 1 && result.observations == 2);
  CHECK(result.observedAtUs > initial.observedAtUs);
  bus.down = true;
  const auto batches = driver.transportSnapshot().totalBatches;
  CHECK(refresh(driver, bus, result).ok());
  CHECK(result.valid && !result.stale && !result.linkUp && !result.resolvedModeValid);
  CHECK(result.speed == LinkSpeed::UNKNOWN && result.duplex == Duplex::UNKNOWN && !result.pauseValid);
  CHECK(result.change == LinkChange::CHANGED && result.changes == 2);
  CHECK(driver.transportSnapshot().totalBatches == batches + 2);
  CHECK(driver.transportSnapshot().lastBatch.status.ok());
  up(bus, 0x0001); bus.words[1] = 4;
  CHECK(refresh(driver, bus, result).ok());
  CHECK(result.linkUp && result.negotiation == NegotiationState::IN_PROGRESS && !result.resolvedModeValid);
  up(bus, 0x0013); // 10/half remains transport success, fails a 100/full application policy.
  CHECK(refresh(driver, bus, result).ok());
  CHECK(result.speed == LinkSpeed::MBPS_10 && result.duplex == Duplex::HALF && !result.pauseValid);
  CHECK(!cached100FullUsable(result, result.observedAtUs, 100));
  const auto timestamp = result.observedAtUs;
  bus.failFrame = static_cast<int>(bus.frames);
  CHECK(refresh(driver, bus, result).is(Err::MDIO_TIMEOUT));
  auto stale = driver.linkSnapshot();
  CHECK(stale.valid && stale.stale && stale.change == LinkChange::STALE && stale.observedAtUs == timestamp);
  const auto changes = stale.changes;
  bus.failFrame = static_cast<int>(bus.frames);
  CHECK(refresh(driver, bus, result).is(Err::MDIO_TIMEOUT));
  CHECK(driver.linkSnapshot().changes == changes);
  bus.failFrame = -1;
  CHECK(refresh(driver, bus, result).ok());
  CHECK(result.change == LinkChange::REGAINED && result.changes == changes + 1);
  const auto frames = bus.frames, clocks = bus.clocks;
  driver.invalidateDeviceState(InvalidationReason::EXTERNAL_RESET);
  CHECK(bus.frames == frames && bus.clocks == clocks);
  CHECK(driver.linkSnapshot().stale && driver.linkSnapshot().observedAtUs == result.observedAtUs);
  CHECK(driver.readLinkStatus(result, {1000000, 11}).is(Err::NOT_INITIALIZED));
  CHECK(bus.frames == frames);
}

void coherence() {
  // A permanent transition before either initial current sample is a valid new
  // observation. Every later detectable transition rejects without retry.
  for (bool initialDown : {false, true}) for (int position = 0; position < 11; ++position) {
    Controller bus; Driver driver; initialize(driver, bus); up(bus);
    bus.down = initialDown;
    LinkSnapshot result;
    CHECK(refresh(driver, bus, result).ok());
    const auto old = result;
    const auto frames = bus.frames;
    bus.changeAt = position;
    const auto status = refresh(driver, bus, result);
    if (position == 0) {
      CHECK(status.ok() && result.linkUp == initialDown);
      CHECK(result.resolvedModeValid == initialDown);
    } else {
      CHECK(status.is(Err::BUSY));
      CHECK(status.detail == static_cast<int32_t>(BusyDetail::OBSERVATION_CHANGED));
      CHECK(result.observedAtUs == old.observedAtUs && result.observations == old.observations);
      CHECK(driver.linkSnapshot().stale);
    }
    CHECK(bus.frames == frames + 11); // Fixed observation, no retry-until-stable.
  }
  for (uint16_t physts : {uint16_t{0x0011}, uint16_t{0x0015}, uint16_t{0x0013}, uint16_t{0x0017}}) {
    Controller bus; Driver driver; initialize(driver, bus); up(bus, physts);
    LinkSnapshot result;
    CHECK(refresh(driver, bus, result).ok() && result.resolvedModeValid);
    CHECK(result.speed == ((physts & 2U) ? LinkSpeed::MBPS_10 : LinkSpeed::MBPS_100));
    CHECK(result.duplex == ((physts & 4U) ? Duplex::FULL : Duplex::HALF));
  }
  // Cross-register disagreement is uncertainty even when both bookends agree.
  Controller bus; Driver driver; initialize(driver, bus); up(bus, 0x0014);
  LinkSnapshot result;
  CHECK(refresh(driver, bus, result).is(Err::BUSY));
  CHECK(!driver.linkSnapshot().valid);
  for (uint16_t modeChange : {uint16_t{2}, uint16_t{4}, uint16_t{6}, uint16_t{16}}) {
    Controller changed; Driver unstable; initialize(unstable, changed); up(changed);
    changed.finalStatusXor = modeChange;
    CHECK(refresh(unstable, changed, result).is(Err::BUSY));
    CHECK(!unstable.linkSnapshot().valid && changed.sampleIndex == 11);
  }
  Controller changed; Driver unstable; initialize(unstable, changed); up(changed);
  changed.finalStatusXor = 16; changed.finalBasicXor = 32;
  CHECK(refresh(unstable, changed, result).is(Err::BUSY)); // AN completion changed coherently between bookends.
}

void pause() {
  // IEEE Table 28B-3 literal 4x4 table. Index bits: 1=Pause, 2=Asym_Pause;
  // expected bits: 1=local RX, 2=local TX. No copied production formula.
  constexpr uint8_t expected[4][4] = {{0,0,0,0}, {0,3,0,3}, {0,0,0,2}, {0,3,1,3}};
  for (unsigned local = 0; local < 4; ++local) for (unsigned partner = 0; partner < 4; ++partner) {
    Controller bus; Driver driver; initialize(driver, bus); up(bus);
    bus.words[4] = static_cast<uint16_t>(0x0101U | (local << 10));
    bus.words[5] = static_cast<uint16_t>(0x0101U | (partner << 10));
    const auto bits = expected[local][partner];
    bus.words[25] = static_cast<uint16_t>(((bits & 1U) ? 0x2000U : 0U) | ((bits & 2U) ? 0x1000U : 0U));
    LinkSnapshot result;
    CHECK(refresh(driver, bus, result).ok());
    CHECK(result.pauseValid && result.pauseRx == ((bits & 1U) != 0) && result.pauseTx == ((bits & 2U) != 0));
    bus.words[25] ^= 0x2000U;
    CHECK(refresh(driver, bus, result).ok());
    CHECK(!result.pauseValid && result.resolvedModeValid);
    CHECK(result.rawPhycr == bus.words[25] && result.rawAnar == bus.words[4] && result.rawAnlpar == bus.words[5]);
  }
  Controller bus; Driver driver; initialize(driver, bus); up(bus);
  bus.words[4] = 0x0500; bus.words[5] = 0x0501; bus.words[25] = 0x3000;
  LinkSnapshot result;
  CHECK(refresh(driver, bus, result).ok() && !result.pauseValid); // Non-IEEE selector.
  struct CommonMode { uint16_t local, partner, status; bool pause; };
  // Matching PHYCR does not qualify pause unless the base pages' highest common
  // technology is the observed full-duplex mode. Literal priority cases.
  constexpr CommonMode modes[] = {
    {0x0141, 0x0141, 0x0015, true}, {0x0141, 0x0141, 0x0017, false},
    {0x0041, 0x0041, 0x0017, true}, {0x0041, 0x0041, 0x0015, false},
    {0x00C1, 0x00C1, 0x0017, false}, {0x0101, 0x0041, 0x0015, false},
    {0x0081, 0x0081, 0x0015, false}
  };
  for (const auto& mode : modes) {
    up(bus, mode.status);
    bus.words[4] = static_cast<uint16_t>(mode.local | 0x0400U);
    bus.words[5] = static_cast<uint16_t>(mode.partner | 0x0400U);
    bus.words[25] = 0x3000;
    CHECK(refresh(driver, bus, result).ok());
    CHECK(result.resolvedModeValid && result.pauseValid == mode.pause);
  }
}

void forced() {
  for (auto speed : {LinkSpeed::MBPS_10, LinkSpeed::MBPS_100}) for (auto duplex : {Duplex::HALF, Duplex::FULL}) {
    Controller bus; Driver driver; initialize(driver, bus);
    LinkSettings profile;
    profile.mode = LinkMode::FORCED; profile.forced = {speed, duplex};
    configure(driver, bus, profile);
    // DP83825I reports the live forced mode. DP83826 uses the BMCR tuple.
    up(bus, 0x0007);
    LinkSnapshot result;
    CHECK(refresh(driver, bus, result).ok());
    CHECK(result.linkUp && result.resolvedModeValid);
    CHECK(result.speed == (test::p25() ? LinkSpeed::MBPS_10 : speed));
    CHECK(result.duplex == (test::p25() ? Duplex::FULL : duplex));
    CHECK(result.negotiation == NegotiationState::DISABLED && !result.pauseValid);
    CHECK(result.rawPhystsFirst == 7);
  }
  for (bool extension : {false, true}) {
    Controller bus; Driver driver; initialize(driver, bus);
    if (extension) {
      LinkSettings profile;
      profile.mode = LinkMode::FORCED; profile.forced = {LinkSpeed::MBPS_100, Duplex::HALF};
      profile.extendedFullDuplex = true;
      configure(driver, bus, profile);
    } else bus.words[0] = 0x2000; // Trust not verified: CR2 extension is unknown.
    up(bus, 0x0005); // Local forced 100/half, observed 100/full.
    LinkSnapshot result;
    CHECK(refresh(driver, bus, result).ok());
    CHECK(result.resolvedModeValid == test::p25() && !result.pauseValid);
    CHECK(result.duplex == (test::p25() ? Duplex::FULL : Duplex::UNKNOWN));
    if (test::p25()) {
      CHECK(result.speed == LinkSpeed::MBPS_100);
      bus.finalStatusXor = 4;
      CHECK(refresh(driver, bus, result).is(Err::BUSY) && driver.linkSnapshot().stale);
    }
  }
  Controller bus; Driver driver; initialize(driver, bus);
  LinkSettings profile; profile.extendedFullDuplex = true;
  profile.advertisement.technologyMask = LINK_100_FULL;
  configure(driver, bus, profile);
  up(bus); bus.words[6] = 0; // Qualified extended full duplex without AN partner.
  LinkSnapshot result;
  CHECK(refresh(driver, bus, result).ok());
  CHECK(result.resolvedModeValid && result.speed == LinkSpeed::MBPS_100 && result.duplex == Duplex::FULL && !result.pauseValid);
  up(bus, 0x0017); bus.words[6] = 0;
  CHECK(refresh(driver, bus, result).ok());
  CHECK(!result.resolvedModeValid && result.duplex == Duplex::UNKNOWN && !result.pauseValid);
  profile.extendedFullDuplex = false;
  configure(driver, bus, profile);
  up(bus); bus.words[6] = 0;
  CHECK(refresh(driver, bus, result).ok());
  CHECK(!result.resolvedModeValid && result.duplex == Duplex::UNKNOWN && !result.pauseValid);
  bus.words[6] = 0x0011; // Parallel-detection fault does not resolve a mode.
  CHECK(refresh(driver, bus, result).ok() && !result.resolvedModeValid && !result.pauseValid);
}

void failures() {
  {
    Controller bus; Driver driver; initialize(driver,bus); up(bus);
    LinkSnapshot out; CHECK(refresh(driver,bus,out).ok());
    const auto saved = out;
    bus.words[0] = 0x8000;
    const auto first = bus.frames;
    const auto status = refresh(driver,bus,out);
    CHECK(status.is(Err::INVALID_CONFIG) && status.detail == static_cast<int32_t>(ConfigDetail::DEVICE_INVALIDATED));
    CHECK(bus.frames-first == 8 && !driver.isInitialized() && driver.linkSnapshot().stale);
    CHECK(out.observations == saved.observations && out.observedAtUs == saved.observedAtUs);
  }
  {
    Controller bus; Driver driver; initialize(driver,bus); up(bus);
    LinkSnapshot output; CHECK(refresh(driver,bus,output).ok());
    const auto saved=driver.linkSnapshot();
    bus.malformedCall=static_cast<int>(bus.calls);
    uint16_t id=0xCAFE; CHECK(!driver.readClause22(2,id,{1000000,1}).ok());
    CHECK(driver.transportSnapshot().stopped && id==0xCAFE);
    const auto frames=bus.frames,calls=bus.calls,clocks=bus.clocks;
    const auto health=driver.healthSnapshot();
    for (unsigned attempt=0;attempt<2;++attempt) {
      output.rawBmcr=0xCAFE;
      const auto status=driver.readLinkStatus(output,{1000000,11});
      CHECK(status.is(Err::BUSY) && status.detail==static_cast<int32_t>(BusyDetail::CONTROLLER_QUARANTINED));
      const auto cached=driver.linkSnapshot();
      CHECK(output.rawBmcr==0xCAFE && cached.valid && cached.stale && cached.change==LinkChange::STALE);
      CHECK(cached.rawBmcr==saved.rawBmcr && cached.observedAtUs==saved.observedAtUs && cached.timeValid==saved.timeValid);
      CHECK(cached.observations==saved.observations && cached.changes==saved.changes+1U);
      CHECK(cached.lastRefreshStatus.code==status.code && cached.lastRefreshStatus.detail==status.detail);
      CHECK(bus.frames==frames && bus.calls==calls && bus.clocks==clocks);
      CHECK(driver.healthSnapshot().totalFailures==health.totalFailures && driver.healthSnapshot().totalSuccess==health.totalSuccess);
    }
  }
  for (unsigned failure = 0; failure < 11; ++failure) {
    Controller bus; Driver driver; initialize(driver, bus); up(bus);
    LinkSnapshot result;
    CHECK(refresh(driver, bus, result).ok());
    const auto old = result;
    const auto before = driver.evidenceSnapshot();
    const auto first = bus.frames;
    bus.words[16] |= 0x40; // Set after baseline. First BMSR read may fail after consuming the mirror.
    bus.failFrame = static_cast<int>(first + failure);
    CHECK(refresh(driver, bus, result).is(Err::MDIO_TIMEOUT));
    CHECK(bus.frames == first + failure + 1);
    CHECK(result.observedAtUs == old.observedAtUs && result.observations == old.observations && !result.stale);
    const auto cached = driver.linkSnapshot();
    CHECK(cached.valid && cached.stale && cached.observedAtUs == old.observedAtUs && cached.linkUp == old.linkUp);
    CHECK(cached.observedSinceUs == old.observedSinceUs);
    CHECK(cached.lastRefreshStatus.is(Err::MDIO_TIMEOUT) && cached.lastRefreshStatus.detail == -19019);
    const auto retained = driver.evidenceSnapshot();
    if (failure == 1U) {
      CHECK(evidence(retained, EvidenceSource::PHYSTS).raw == 0x0055U);
      CHECK((evidence(retained, EvidenceSource::PHYSTS).observedOnes & 0x40U) != 0U);
      CHECK((bus.words[16] & 0x40U) == 0U);
    }
    for (auto source : {EvidenceSource::BMSR, EvidenceSource::PHYSTS, EvidenceSource::ANER}) {
      const uint8_t reg = source == EvidenceSource::BMSR ? 1 : source == EvidenceSource::PHYSTS ? 16 : 6;
      unsigned consumed = 0;
      for (unsigned i = 0; i < failure; ++i) if (faultMirrorTrace[i] == reg) ++consumed;
      CHECK(evidence(retained, source).samples == evidence(before, source).samples + consumed);
      if (faultMirrorTrace[failure] == reg) CHECK(evidence(retained, source).historyLost);
    }
  }
  // Failed release after complete words preserves consumed evidence but never
  // publishes a successful aggregate or loses the controller failure detail.
  for (unsigned phase = 0; phase < 2; ++phase) {
    Controller bus; Driver driver; initialize(driver, bus); up(bus);
    const auto before = driver.evidenceSnapshot();
    bus.words[1] |= 0x0010U;
    bus.words[16] |= 0x0040U;
    bus.releaseFailCall = static_cast<int>(bus.calls + phase);
    LinkSnapshot result; result.rawBmcr = 0xBEEF;
    CHECK(!refresh(driver, bus, result).ok());
    CHECK(result.rawBmcr == 0xBEEF && !driver.linkSnapshot().valid);
    CHECK(driver.transportSnapshot().lastBatch.releaseStatus.detail == -19020);
    const auto retained = driver.evidenceSnapshot();
    const auto& basic = evidence(retained, EvidenceSource::BMSR);
    const auto& status = evidence(retained, EvidenceSource::PHYSTS);
    CHECK(basic.samples == evidence(before, EvidenceSource::BMSR).samples + 2U + phase);
    CHECK(status.samples == evidence(before, EvidenceSource::PHYSTS).samples + 1U + phase);
    CHECK(basic.raw == 0x0024 && (basic.observedOnes & 0x0010U) != 0U);
    CHECK(status.raw == (phase == 0 ? 0x0055 : 0x0015) && (status.observedOnes & 0x0040U) != 0U);
    CHECK(!basic.historyLost && !status.historyLost);
  }
}

void budgets() {
  for (uint32_t allowance = 0; allowance < 11; ++allowance) {
    Controller bus; Driver driver; initialize(driver, bus); up(bus);
    const auto calls = bus.calls;
    LinkSnapshot result; result.rawBmcr = 0xBEEF;
    CHECK(!refresh(driver, bus, result, {1000000, allowance}).ok());
    CHECK(bus.calls == calls && result.rawBmcr == 0xBEEF);
  }
  Controller bus; Driver driver; initialize(driver, bus); up(bus);
  const auto calls = bus.calls;
  LinkSnapshot result;
  // Bounds: two callbacks each acquire/release=8, eleven frames=4, clock lag=1.
  CHECK(!refresh(driver, bus, result, {bus.now + 58, 11}).ok());
  CHECK(bus.calls == calls); // Entire eleven-read plan is reserved before any I/O.
  bus.delayedClock = bus.clocks + 2;
  CHECK(refresh(driver, bus, result, {bus.now + 62, 11}).is(Err::OPERATION_TIMEOUT));
  CHECK(bus.calls == calls && !driver.linkSnapshot().valid);
  CHECK(refresh(driver, bus, result, {bus.now + 62, 11}).ok()); // Strict bound+lag+1 admission.
  CHECK(refresh(driver, bus, result, {1000000, 11}).ok());
  // Every failed admitted refresh withdraws freshness, even when its entire
  // reservation is denied before the first destructive read.
  for (unsigned denial = 0; denial < 3; ++denial) {
    CHECK(refresh(driver, bus, result).ok());
    const auto previous = result;
    const auto before = bus.calls;
    IoBudget insufficient{1000000, 10};
    if (denial == 1) insufficient = {bus.now, 11};
    if (denial == 2) insufficient = {bus.now + 61, 11};
    CHECK(refresh(driver, bus, result, insufficient).is(Err::OPERATION_TIMEOUT));
    const auto cached = driver.linkSnapshot();
    CHECK(bus.calls == before && !result.stale && result.observedAtUs == previous.observedAtUs);
    CHECK(cached.valid && cached.stale && cached.change == LinkChange::STALE);
    CHECK(cached.observedSinceUs == previous.observedSinceUs && cached.observedAtUs == previous.observedAtUs);
    CHECK(cached.observations == previous.observations && cached.lastRefreshStatus.is(Err::OPERATION_TIMEOUT));
  }
  for (unsigned phase = 0; phase < 2; ++phase) {
    Controller late; Driver timed; initialize(timed, late); up(late);
    late.lateCall = static_cast<int>(late.calls + phase);
    CHECK(refresh(timed, late, result).is(Err::OPERATION_TIMEOUT));
    CHECK(!timed.linkSnapshot().valid);
    CHECK(late.sampleIndex == (phase == 0 ? 8U : 11U));
  }
}

void clocks() {
  // Zero is a valid frame timestamp; optional frame stamps may be absent. The
  // aggregate includes the positive clock lag. The owner computes conservative
  // age without a hidden core clock read or unsigned underflow.
  for (bool stamps : {false, true}) {
    Controller bus; Driver driver;
    bus.now = 0; bus.frameTime = 0; bus.stamps = stamps;
    auto config = bus.config();
    CHECK(driver.bind(config).ok());
    OperationToken token;
    CHECK(driver.startInitialize({ResetKind::NONE}, operationBudget(), token).inProgress());
    CHECK(drain(driver, bus, token).ok());
    OperationResult operation; CHECK(driver.takeResult(token, operation).ok());
    up(bus); LinkSnapshot result;
    CHECK(refresh(driver, bus, result).ok());
    CHECK(result.timeValid && result.observedAtUs == 1);
    if (stamps) CHECK(driver.transportSnapshot().lastBatch.frames[1].completedAtUs == 0);
    CHECK(result.observedSinceUs == 0);
    CHECK(!cached100FullUsable(result, result.observedAtUs, 0)); // Lag consumes age allowance.
    CHECK(cached100FullUsable(result, result.observedSinceUs + 100, 100));
    CHECK(!cached100FullUsable(result, result.observedSinceUs + 101, 100));
    result.observedAtUs = 0;
    CHECK(cached100FullUsable(result, 0, 0));
    result.observedAtUs = 2;
    CHECK(!cached100FullUsable(result, 1, 100));
    result.timeValid = false;
    CHECK(!cached100FullUsable(result, 2, 100));
  }
  for (unsigned phase = 0; phase < 2; ++phase) {
    Controller bus; Driver driver; initialize(driver, bus); up(bus);
    LinkSnapshot result; CHECK(refresh(driver, bus, result).ok());
    const auto old = result;
    bus.regressCall = static_cast<int>(bus.calls + phase);
    CHECK(refresh(driver, bus, result).is(Err::INVALID_CONFIG));
    CHECK(driver.transportSnapshot().clockInvalid && driver.linkSnapshot().stale);
    CHECK(driver.linkSnapshot().observedAtUs == old.observedAtUs);
    const auto calls = bus.calls;
    CHECK(!refresh(driver, bus, result).ok() && bus.calls == calls);
  }
  Controller bus; Driver driver; initialize(driver, bus); up(bus);
  bus.now = std::numeric_limits<uint64_t>::max();
  const auto calls = bus.calls;
  LinkSnapshot result;
  CHECK(!refresh(driver, bus, result, {std::numeric_limits<uint64_t>::max(), 11}).ok());
  CHECK(bus.calls == calls && driver.transportSnapshot().clockInvalid);
  // A clock fault discovered by another timed API invalidates the cached link
  // immediately, without requiring the owner to attempt a new link refresh.
  Controller unrelated; Driver other; initialize(other, unrelated); up(unrelated);
  CHECK(refresh(other, unrelated, result).ok());
  const auto previous = result;
  const auto rawCalls = unrelated.calls;
  unrelated.now = 0;
  uint16_t sentinel = 0xBEEF;
  CHECK(other.readClause22(2, sentinel, {1000000, 1}).is(Err::INVALID_CONFIG));
  const auto stale = other.linkSnapshot();
  CHECK(unrelated.calls == rawCalls && sentinel == 0xBEEF);
  CHECK(stale.valid && stale.stale && stale.change == LinkChange::STALE);
  CHECK(stale.observedSinceUs == previous.observedSinceUs && stale.observedAtUs == previous.observedAtUs);
  CHECK(stale.lastRefreshStatus.is(Err::INVALID_CONFIG));
  CHECK(stale.lastRefreshStatus.detail == static_cast<int32_t>(ConfigDetail::CLOCK_CONTRACT));
}

void ownership() {
  Controller bus; Driver driver;
  LinkSnapshot result; result.rawBmcr = 0xBEEF;
  CHECK(driver.readLinkStatus(result, {1000000, 11}).is(Err::NOT_BOUND));
  CHECK(driver.bind(bus.config()).ok());
  CHECK(driver.readLinkStatus(result, {1000000, 11}).is(Err::NOT_INITIALIZED));
  CHECK(bus.calls == 0 && result.rawBmcr == 0xBEEF);
  CHECK(driver.end().ok()); initialize(driver, bus); up(bus);
  Driver other; CHECK(other.bind(bus.config(2)).ok()); bus.competitor = &other;
  CHECK(refresh(driver, bus, result).ok() && bus.exclusions == 11);
  bus.competitor = nullptr;
  OperationToken token;
  LinkSettings profile;
  profile.advertisement.technologyMask = LINK_100_FULL;
  CHECK(driver.startConfigure(profile, operationBudget(), token).inProgress());
  CHECK(refresh(driver, bus, result).ok() && result.resolvedModeValid); // Before a write.
  const auto writes = bus.writes;
  for (unsigned i = 0; i < 20 && bus.writes == writes; ++i)
    CHECK(driver.pollOperation(token).inProgress());
  CHECK(bus.writes > writes);
  CHECK(refresh(driver, bus, result).ok() && result.linkUp && !result.resolvedModeValid && !result.pauseValid);
  CHECK(driver.cancel(token).ok());
  CHECK(refresh(driver, bus, result).ok()); // Result pending admits reads.
  OperationResult operation; CHECK(driver.takeResult(token, operation).ok());
  // Active next-page owner is the only ANER consumer.
  Controller pages; Driver pageDriver; initialize(pageDriver, pages); up(pages);
  ConfigureOptions options;
  options.nextPages.pageCount = 1; options.nextPages.pages[0] = {1, true, false};
  CHECK(pageDriver.startConfigure(profile, options, operationBudget(), token).inProgress());
  const auto calls = pages.calls;
  CHECK(refresh(pageDriver, pages, result).is(Err::BUSY) && pages.calls == calls);
  // Reset WAIT denies reads while the controller lock is released. A hard-reset
  // quiet floor persists after cancellation and result delivery.
  for (auto reset : {ResetKind::PCS, ResetKind::HARD, ResetKind::RESTART}) {
    Controller resetBus; Driver resetDriver; initialize(resetDriver, resetBus); up(resetBus);
    CHECK(refresh(resetDriver, resetBus, result).ok());
    CHECK(resetDriver.startInitialize({reset}, operationBudget(), token).inProgress());
    for (unsigned i = 0; i < 20 && resetDriver.operationSnapshot().phase != OperationPhase::WAIT; ++i)
      CHECK(resetDriver.pollOperation(token).inProgress());
    CHECK(resetDriver.operationSnapshot().phase == OperationPhase::WAIT && !resetBus.locked);
    CHECK(resetDriver.linkSnapshot().stale && resetDriver.linkSnapshot().observedAtUs == result.observedAtUs);
    const auto resetCalls = resetBus.calls;
    CHECK(refresh(resetDriver, resetBus, result).is(Err::BUSY));
    CHECK(resetBus.calls == resetCalls);
    CHECK(resetDriver.cancel(token).ok());
    CHECK(resetDriver.takeResult(token, operation).ok());
    if (reset == ResetKind::HARD) {
      CHECK(resetDriver.operationSnapshot().busQuietValid);
      CHECK(refresh(resetDriver, resetBus, result).is(Err::BUSY));
      CHECK(resetBus.calls == resetCalls);
    }
  }
}
void p22Link() {
  for (const auto variant : {Variant::DP83822I, Variant::DP83822H, Variant::DP83822IF, Variant::DP83822HF}) {
    test::declaredVariant = variant;
    for (const auto interface : {MacInterface::MII, MacInterface::RMII, MacInterface::RGMII}) {
      p22Interface = interface;
      readPlan();
      coherence();
      pause();
      budgets();
      failures();
      Controller bus; Driver driver; initialize(driver, bus);
      LinkSnapshot result;
      // SNLS505H table 8-16: in forced mode the live mode still comes from PHYSTS[2:0].
      struct Mode { uint16_t physts, bmcr; LinkSpeed speed; Duplex duplex; };
      const Mode modes[] = {{1, 0x0100, LinkSpeed::MBPS_100, Duplex::HALF},
          {5, 0, LinkSpeed::MBPS_100, Duplex::FULL}, {3, 0x2100, LinkSpeed::MBPS_10, Duplex::HALF},
          {7, 0x2000, LinkSpeed::MBPS_10, Duplex::FULL}};
      for (const auto& mode : modes) {
        bus.words[0] = mode.bmcr;
        up(bus, mode.physts);
        CHECK(refresh(driver, bus, result).ok() && result.linkUp && result.resolvedModeValid);
        CHECK(result.speed == mode.speed && result.duplex == mode.duplex);
        CHECK(!result.pauseValid && result.negotiation == NegotiationState::DISABLED);
      }
      bus.finalStatusXor = 2;
      CHECK(refresh(driver, bus, result).is(Err::BUSY));
      CHECK(driver.linkSnapshot().stale);
      bus.finalStatusXor = 0; bus.down = true;
      const auto healthy = driver.healthSnapshot();
      CHECK(refresh(driver, bus, result).ok() && !result.linkUp && !result.resolvedModeValid);
      CHECK(driver.healthSnapshot().totalSuccess == healthy.totalSuccess + 2);
      CHECK(driver.healthSnapshot().totalFailures == healthy.totalFailures);
      bus.failFrame = static_cast<int>(bus.frames + 7);
      CHECK(refresh(driver, bus, result).is(Err::MDIO_TIMEOUT) && driver.linkSnapshot().stale);
      CHECK(driver.healthSnapshot().totalFailures == healthy.totalFailures + 1);
      CHECK(driver.healthSnapshot().lastError.detail == -19019);
      for (const auto source : {EvidenceSource::PHYSTS, EvidenceSource::BMSR}) {
        for (bool releaseFails : {false, true}) {
          Controller independent;
          Driver observer;
          initialize(observer, independent);
          up(independent);
          CHECK(refresh(observer, independent, result).ok() && result.linkUp);
          independent.down = true;
          if (releaseFails) independent.releaseFailCall = static_cast<int>(independent.calls);
          EvidenceSnapshot acquired;
          CHECK(observer.acquireEvidence(evidenceBit(source), acquired, {1000000, 1}).ok() == !releaseFails);
          const auto calls = independent.calls, clocks = independent.clocks;
          const auto cached = observer.linkSnapshot();
          CHECK(cached.stale && cached.linkUp && cached.observedAtUs == result.observedAtUs);
          CHECK(calls == independent.calls && clocks == independent.clocks);
          if (!releaseFails) {
            CHECK(refresh(observer, independent, result).ok() && !result.linkUp);
            up(independent);
            CHECK(observer.acquireEvidence(evidenceBit(source), acquired, {1000000, 1}).ok());
            CHECK(observer.linkSnapshot().stale && !observer.linkSnapshot().linkUp);
          }
        }
      }
    }
  }
}

// Port mirror. CR3[6:5] are the polarity and pair swap, SNLS647I table 8-30,
// SNLS783A table 8-31, SNLS638C table 7-14 and SNLS505H table 8-12. Expected words are literal.
constexpr Variant EVERY_PART[] = {Variant::DP83826I, Variant::DP83826E, Variant::DP83826AI, Variant::DP83826AE,
    Variant::DP83825I, Variant::DP83822I, Variant::DP83822H, Variant::DP83822IF, Variant::DP83822HF};
constexpr uint16_t CR3_OTHER_BITS = 0xC59F;

LinkSettings mirrorProfile(bool forcedMode, bool pair, bool polarity) {
  LinkSettings result;
  if (forcedMode) { result.mode = LinkMode::FORCED; result.forced = {LinkSpeed::MBPS_100, Duplex::FULL}; }
  else result.advertisement.technologyMask = 0x0F;
  result.crossover.swapPair = pair;
  result.crossover.swapPolarity = polarity;
  return result;
}
bool invalidated(Status status) {
  return status.is(Err::INVALID_CONFIG) && status.detail == static_cast<int32_t>(ConfigDetail::DEVICE_INVALIDATED);
}
void verifiedMirror(Driver& driver, Controller& bus, PortMirror declared, const LinkSettings& settings) {
  bus.portMirror = declared;
  bus.words[11] = CR3_OTHER_BITS;
  initialize(driver, bus);
  configure(driver, bus, settings);
  up(bus);
}
void refusedUntilInitialized(Driver& driver, Controller& bus, const LinkSettings& settings) {
  const auto calls = bus.calls, clocks = bus.clocks;
  OperationToken token{0xBAD};
  CHECK(!driver.isInitialized());
  CHECK(!driver.startConfigure(settings, operationBudget(), token).inProgress());
  CHECK(!driver.startVerify(operationBudget(), token).inProgress());
  LinkSnapshot output; output.rawBmcr = 0xBEEF;
  CHECK(!refresh(driver, bus, output).ok() && output.rawBmcr == 0xBEEF);
  CHECK(token.value == 0xBAD && bus.calls == calls && bus.clocks == clocks);
}
void reinitialize(Driver& driver, Controller& bus) {
  bus.sampling = false;
  OperationToken token;
  CHECK(driver.startInitialize({ResetKind::NONE}, operationBudget(), token).inProgress());
  CHECK(drain(driver, bus, token).ok());
  OperationResult result; CHECK(driver.takeResult(token, result).ok());
  CHECK(result.persistentRestored && driver.isInitialized());
  CHECK(driver.settingsSnapshot().trust == ConfigurationTrust::VERIFIED);
  up(bus);
}

void independentSettings() {
  // CR1/CR2 fields from SNLS647I tables 8-28/29, SNLS783A tables 8-29/30,
  // SNLS638C tables 7-12/13 and SNLS505H tables 8-10/11.
  struct Field { uint8_t reg; uint16_t bit; };
  constexpr Field fields[] = {{9, 0x0020}, {10, 0x0020}, {9, 0x0040}, {9, 0x0010},
                              {9, 0x0008}, {9, 0x0004}, {10, 0x0040}};
  LinkSettings settings;
  settings.mode = LinkMode::FORCED;
  settings.forced = {LinkSpeed::MBPS_100, Duplex::HALF};
  for (const auto variant : EVERY_PART) {
    test::declaredVariant = variant;
    for (const auto field : fields) for (const bool alias : {false, true}) {
      if (field.bit != 0x0020 && !p22()) continue;
      Controller bus; Driver driver; initialize(driver, bus); configure(driver, bus, settings);
      up(bus, 0x0005);
      LinkSnapshot link;
      CHECK(refresh(driver, bus, link).ok() && link.resolvedModeValid);
      uint16_t word = 0;
      const auto read = [&]() {
        return alias ? driver.readMmd(31, field.reg, word, {1000000, 4}) :
                       driver.readClause22(field.reg, word, {1000000, 1});
      };
      // The interface owner has bit 1. It is outside both link masks.
      bus.words[field.reg] ^= 2U;
      CHECK(read().ok() && word == bus.words[field.reg]);
      CHECK(driver.settingsSnapshot().trust == ConfigurationTrust::VERIFIED && !driver.linkSnapshot().stale);
      bus.words[field.reg] ^= field.bit;
      CHECK(read().ok() && word == bus.words[field.reg]);
      const auto snapshot = driver.settingsSnapshot();
      CHECK(snapshot.trust == ConfigurationTrust::DIRTY && snapshot.observedStale);
      CHECK((field.reg == 9 ? snapshot.rawCr1 : snapshot.rawCr2) == word);
      CHECK(snapshot.desiredValid && !snapshot.desired.extendedFullDuplex && snapshot.desired.crossover.robust);
      CHECK(driver.isInitialized() && driver.linkSnapshot().stale);
      CHECK(refresh(driver, bus, link).ok());
      if (p22() || test::p25()) CHECK(link.resolvedModeValid && link.duplex == Duplex::FULL);
      else CHECK(!link.resolvedModeValid && link.duplex == Duplex::UNKNOWN);
    }

    // A second observation after a field's successful readback must also
    // invalidate this pass before its last poll can certify the stale value.
    constexpr uint8_t checkedRegisters[] = {4, 9, 10, 11, 25};
    for (const bool verifying : {false, true}) for (const auto reg : checkedRegisters) {
      const auto profile = reg == 4 ? mirrorProfile(false, false, false) : settings;
      Controller bus; Driver driver; initialize(driver, bus); configure(driver, bus, profile);
      OperationToken token;
      CHECK((verifying ? driver.startVerify(operationBudget(), token) :
             driver.startConfigure(profile, operationBudget(), token)).inProgress());
      bool checked = false;
      for (unsigned poll = 0; poll < 64 && !checked; ++poll) {
        const auto first = bus.frames;
        const auto phase = driver.operationSnapshot().phase;
        if (!driver.pollOperation(token).inProgress()) break;
        checked = phase == OperationPhase::VERIFY && bus.frames == first + 1U && bus.trace[first] == reg;
      }
      CHECK(checked);
      const auto expected = bus.words[reg];
      bus.words[reg] ^= reg == 25 ? 0x8000U : 0x0020U;
      uint16_t word = 0;
      CHECK(driver.readClause22(reg, word, {1000000, 1}).ok() && word == bus.words[reg]);
      OperationResult result;
      CHECK(driver.takeResult(token, result).ok());
      if (reg == 11) {
        CHECK(invalidated(result.status) && !driver.isInitialized());
      } else {
        CHECK(result.status.is(Err::CONFIG_MISMATCH) && result.mismatch.valid && result.mismatch.registerAddress == reg);
        CHECK(result.mismatch.expected == (expected & result.mismatch.mask) && result.mismatch.observed == word);
      }
      CHECK(!result.persistentRestored && result.cleanupOwed == !verifying);
      CHECK(driver.settingsSnapshot().trust == ConfigurationTrust::DIRTY);
    }

    if (p22()) {
      // The initialization preflight reads CR2 for the medium. It must
      // still allow explicit restoration of a changed copper extension.
      Controller bus; Driver driver; initialize(driver, bus); configure(driver, bus, settings);
      bus.words[10] ^= 0x0020U;
      reinitialize(driver, bus);
      CHECK((bus.words[10] & 0x0060U) == 0x0040U);
    }
    if (p22() || test::p25()) continue;
    // VOD_CFG3[15:6] from SNLS647I table 8-81 and SNLS783A table 8-82.
    // A missing read cannot contradict a verified word. A late or unreleased
    // completed read can, even though its caller receives no ordinary output.
    enum Fault { NONE, LOST, LATE, RELEASE };
    for (const bool vod : {false, true}) for (const auto fault : {NONE, LOST, LATE, RELEASE}) {
      Controller bus; Driver driver; initialize(driver, bus); configure(driver, bus, settings);
      up(bus, 0x0005);
      LinkSnapshot link;
      CHECK(refresh(driver, bus, link).ok() && link.resolvedModeValid);
      uint16_t word = 0;
      bus.vod = 0x4A7F;
      CHECK(driver.readMmd(31, 0x030E, word, {1000000, 4}).ok() && word == 0x4A7F);
      CHECK(driver.settingsSnapshot().rawVod == word && driver.isInitialized() && !driver.linkSnapshot().stale);
      bus.vod = 0x8400;
      bus.words[10] = 0x0020;
      const auto calls = bus.calls, frames = bus.frames;
      if (fault == LOST) bus.failFrame = static_cast<int>(frames + 3U);
      if (fault == LATE) bus.lateCall = static_cast<int>(calls);
      if (fault == RELEASE) bus.releaseFailCall = static_cast<int>(calls);
      word = 0xBEEF;
      const auto status = driver.readMmd(31, vod ? 0x030E : 10, word, {1000000, 4});
      CHECK(bus.calls == calls + 1U && bus.frames == frames + 4U && !bus.writing[frames + 3U]);
      CHECK(status.is(fault == LOST ? Err::MDIO_TIMEOUT : fault == LATE ? Err::OPERATION_TIMEOUT :
                      fault == RELEASE ? Err::MDIO_ERROR : Err::OK));
      CHECK(word == (fault == NONE ? (vod ? 0x8400 : 0x0020) : 0xBEEF));
      const auto snapshot = driver.settingsSnapshot();
      CHECK(snapshot.vodValid && snapshot.rawVod == (vod && fault != LOST ? 0x8400 : 0x4A7F));
      CHECK(snapshot.rawCr2 == (!vod && fault != LOST ? 0x0020 : 0));
      CHECK(snapshot.trust == (fault == LOST ? ConfigurationTrust::VERIFIED : ConfigurationTrust::DIRTY));
      CHECK(driver.isInitialized() == (!vod || fault == LOST));
      CHECK(driver.linkSnapshot().stale == (fault != LOST));
      if (vod && fault == NONE) {
        refusedUntilInitialized(driver, bus, settings);
        reinitialize(driver, bus);
        CHECK(bus.vod == 0x4A40);
      }
    }
    // A pending override still starts from the applied word. The new word
    // replaces that proof only after its own write and readback.
    Controller bus; Driver driver; initialize(driver, bus); configure(driver, bus, settings);
    AnalogSettings analog;
    analog.maintenanceAdmitted = analog.macStopped = analog.fixtureAdmitted = true;
    analog.terminationOwned = analog.terminationOverrideAdmitted = true;
    analog.mdiTermination = 5;
    OperationToken token;
    CHECK(driver.startConfigureAnalog(analog, operationBudget(), token).inProgress());
    uint16_t word = 0;
    CHECK(driver.readMmd(31, 0x030E, word, {1000000, 4}).ok() && word == 0x4A40);
    CHECK(drain(driver, bus, token).ok());
    OperationResult result;
    CHECK(driver.takeResult(token, result).ok());
    CHECK(driver.readMmd(31, 0x030E, word, {1000000, 4}).ok() && word == 0x5A40);
    CHECK(driver.isInitialized() && driver.settingsSnapshot().trust == ConfigurationTrust::VERIFIED);
    CHECK(driver.startVerify(operationBudget(), token).inProgress());
    bus.vod = 0x4A40;
    CHECK(driver.readMmd(31, 0x030E, word, {1000000, 4}).ok() && word == 0x4A40);
    CHECK(!driver.isInitialized() && driver.operationSnapshot().state == OperationState::RESULT_PENDING);
    bus.vod = 0x5A40;
    CHECK(driver.readMmd(31, 0x030E, word, {1000000, 4}).ok() && !driver.isInitialized());
    CHECK(driver.takeResult(token, result).ok() && result.status.is(Err::CONFIG_MISMATCH));
    CHECK(result.mismatch.valid && result.mismatch.mmd && result.mismatch.devad == 31);
    CHECK(result.mismatch.registerAddress == 0x030E && result.mismatch.mask == 0xFFC0);
    CHECK(result.mismatch.expected == 0x5A40 && result.mismatch.observed == 0x4A40);
    reinitialize(driver, bus);
    CHECK(bus.vod == 0x5A40);
    // The configuration tail verifies the applied override without rewriting
    // it. Its failed verification must not become the next trusted baseline.
    bus.vod = 0x8400;
    CHECK(driver.startConfigure(settings, operationBudget(), token).inProgress());
    CHECK(drain(driver, bus, token).is(Err::CONFIG_MISMATCH));
    CHECK(driver.takeResult(token, result).ok() && result.cleanupOwed && !result.persistentRestored);
    CHECK(result.mismatch.valid && result.mismatch.expected == 0x5A40 && result.mismatch.observed == 0x8400);
    CHECK(!driver.isInitialized() && driver.settingsSnapshot().trust == ConfigurationTrust::DIRTY);
    CHECK(driver.readMmd(31, 0x030E, word, {1000000, 4}).ok() && word == 0x8400 && !driver.isInitialized());
  }
}

// SNLS647I table 8-81 and SNLS783A table 8-82. Only bits 15:6 are termination.
enum class VodWrite { ACK_LOST, READ_LOST, CANCELLED, NO_EFFECT, VERIFIED };

OperationToken changeTermination(Driver& driver, Controller& bus, VodWrite cut) {
  initialize(driver, bus);
  configure(driver, bus, mirrorProfile(false, false, false));
  up(bus);
  LinkSnapshot link;
  CHECK(refresh(driver, bus, link).ok() && link.valid && !link.stale && link.linkUp);
  bus.sampling = false;
  AnalogSettings analog;
  analog.maintenanceAdmitted = analog.macStopped = analog.fixtureAdmitted = true;
  analog.terminationOwned = analog.terminationOverrideAdmitted = true;
  analog.mdiTermination = 5;
  OperationToken token;
  CHECK(driver.startConfigureAnalog(analog, operationBudget(), token).inProgress());
  CHECK(driver.pollOperation(token).inProgress()); // BMCR and PHYSCR
  CHECK(driver.pollOperation(token).inProgress()); // VOD snapshot
  CHECK(bus.vod == 0x4A40 && !driver.linkSnapshot().stale);
  const auto start = bus.frames;
  if (cut == VodWrite::NO_EFFECT || cut == VodWrite::ACK_LOST) {
    bus.failFrame = static_cast<int>(start + 3);
    bus.effectFree = cut == VodWrite::NO_EFFECT;
  }
  const auto status = driver.pollOperation(token);
  CHECK(bus.frames == start + 4 && bus.trace[start + 3] == 14 && bus.writing[start + 3]);
  CHECK(bus.selector == 0x401F && bus.address == 0x030E && bus.written[start + 3] == 0x5A40);
  CHECK(bus.vod == (bus.effectFree ? 0x4A40 : 0x5A40));
  CHECK(driver.linkSnapshot().stale);
  if (cut == VodWrite::CANCELLED) {
    CHECK(status.inProgress() && driver.cancel(token).ok() && bus.frames == start + 4);
  } else if (cut == VodWrite::READ_LOST || cut == VodWrite::VERIFIED) {
    if (cut == VodWrite::READ_LOST) bus.failFrame = static_cast<int>(start + 7);
    CHECK(status.inProgress() && drain(driver, bus, token).is(cut == VodWrite::VERIFIED ? Err::OK : Err::MDIO_TIMEOUT));
    CHECK(bus.frames == start + 8 && bus.trace[start + 7] == 14 && !bus.writing[start + 7]);
    CHECK(bus.selector == 0x401F && bus.address == 0x030E);
  } else {
    CHECK(status.is(Err::MDIO_TIMEOUT));
  }
  CHECK(driver.operationSnapshot().state == OperationState::RESULT_PENDING);
  return token;
}

void interruptedVod() {
  enum Observation { RAW, LATE, RELEASE, LOST, OLD, REQUESTED, PENDING, VERIFY_BAD, VERIFY_GOOD };
  for (const auto cut : {VodWrite::ACK_LOST, VodWrite::READ_LOST, VodWrite::CANCELLED}) {
    for (const auto observation : {RAW, LATE, RELEASE, LOST, OLD, REQUESTED, PENDING, VERIFY_BAD, VERIFY_GOOD}) {
      Controller bus; Driver driver;
      const auto token = changeTermination(driver, bus, cut);
      const auto failure = cut == VodWrite::CANCELLED ? Err::CANCELLED : Err::MDIO_TIMEOUT;
      OperationResult original;
      AnalogSnapshot frozen;
      OperationResultOutputs outputs;
      outputs.analog = &frozen;
      LinkSnapshot link;
      if (observation != PENDING) CHECK(driver.takeResult(token, original, outputs).ok());
      CHECK(driver.operationSnapshot().cleanupOwed && !driver.operationSnapshot().temporaryMayBeActive);
      CHECK(driver.analogSnapshot().trust == ConfigurationTrust::DIRTY);
      CHECK(driver.isInitialized() && driver.settingsSnapshot().trust == ConfigurationTrust::VERIFIED);
      CHECK(refresh(driver, bus, link).ok() && !link.stale && link.linkUp);
      bus.sampling = false;
      OperationToken next;
      bus.vod = 0x8400;
      if (observation == VERIFY_BAD || observation == VERIFY_GOOD) {
        const bool match = observation == VERIFY_GOOD;
        if (match) bus.vod = 0x5A7F;
        CHECK(driver.startVerify(operationBudget(), next).inProgress());
        CHECK(drain(driver, bus, next).is(match ? Err::OK : Err::CONFIG_MISMATCH));
        OperationResult verified;
        CHECK(driver.takeResult(next, verified).ok() && verified.cleanupOwed && !verified.mutationAttempted);
        CHECK(driver.operationSnapshot().cleanupOwed && driver.isInitialized() == match);
        const auto& m = verified.mismatch;
        CHECK(m.valid == !match);
        if (!match) {
          CHECK(m.mmd && m.devad == 31 && m.registerAddress == 0x030E);
          CHECK(m.mask == 0xFFC0 && m.expected == 0x5A40 && m.observed == 0x8400);
        }
        continue;
      }

      if (observation == OLD) bus.vod = 0x4A7F;
      if (observation == REQUESTED) bus.vod = 0x5A7F;
      if (observation == LOST) bus.failFrame = static_cast<int>(bus.frames + 3);
      if (observation == RELEASE) bus.releaseFailCall = static_cast<int>(bus.calls);
      if (observation == LATE) bus.lateCall = static_cast<int>(bus.calls);
      const auto before = driver.settingsSnapshot();
      uint16_t word = 0xBEEF;
      const auto status = driver.readMmd(31, 0x030E, word, {500000, 4});
      CHECK(status.is(observation == LATE ? Err::OPERATION_TIMEOUT : observation == RELEASE ? Err::MDIO_ERROR :
                      observation == LOST ? Err::MDIO_TIMEOUT : Err::OK));
      CHECK(word == (status.ok() ? bus.vod : 0xBEEF));
      if (observation == PENDING) CHECK(driver.takeResult(token, original, outputs).ok());
      CHECK(original.status.is(failure) && original.cleanupOwed && !original.persistentRestored);
      CHECK(original.mutationAttempted && original.mutationPossible && !original.mismatch.valid);
      CHECK(original.mutationCompleted == (cut != VodWrite::ACK_LOST));
      CHECK(frozen.lastStatus.is(failure) && frozen.raw[2] == 0x4A40 && frozen.trust == ConfigurationTrust::DIRTY);
      const auto s = driver.settingsSnapshot();
      const auto a = driver.analogSnapshot();
      CHECK(s.desiredValid && s.desired.mode == LinkMode::AUTONEGOTIATED && s.desired.advertisement.technologyMask == 15);
      CHECK(a.desiredValid && a.desired.terminationOwned && a.desired.mdiTermination == 5);
      CHECK(a.trust == ConfigurationTrust::DIRTY && a.observedStale && a.lastStatus.is(failure));
      CHECK(driver.operationSnapshot().cleanupOwed);
      if (observation == LOST) CHECK(s.vodValid == before.vodValid && s.rawVod == before.rawVod);
      else CHECK(s.vodValid && s.rawVod == bus.vod && (a.validMask & 4U) && a.raw[2] == bus.vod);
      if (observation == LOST || observation == OLD || observation == REQUESTED) {
        CHECK(driver.isInitialized() && s.trust == ConfigurationTrust::VERIFIED && !driver.linkSnapshot().stale);
        CHECK(driver.startConfigure(s.desired, operationBudget(), next).is(Err::BUSY));
        continue;
      }
      CHECK(!driver.isInitialized() && s.trust == ConfigurationTrust::DIRTY && s.observedStale && driver.linkSnapshot().stale);
      if (observation != RAW || driver.isInitialized()) continue;
      const auto start = bus.frames;
      CHECK(driver.startVerify(operationBudget(), next).is(Err::NOT_INITIALIZED));
      CHECK(refresh(driver, bus, link).is(Err::NOT_INITIALIZED) && bus.frames == start);
      reinitialize(driver, bus);
      unsigned count = 0;
      for (auto i = start; i + 3 < bus.frames; ++i) {
        if (bus.trace[i] == 13 && bus.written[i] == 31 && bus.written[i+1] == 0x030E &&
            bus.written[i+2] == 0x401F && bus.trace[i+3] == 14 && bus.writing[i+3]) {
          CHECK(bus.written[i+3] == (count == 0 ? 0x4A40 : 0x5A40));
          ++count;
        }
      }
      CHECK(count == 2 && bus.vod == 0x5A40 && driver.analogSnapshot().trust == ConfigurationTrust::VERIFIED);
      CHECK(!driver.operationSnapshot().cleanupOwed && refresh(driver, bus, link).ok() && !link.stale);
      CHECK(original.status.is(failure) && original.cleanupOwed && !original.persistentRestored);
    }
  }
  // Only the proved value is plausible if the target never took effect or
  // the complete pass succeeded. Changing reserved bits does not disprove it.
  for (const auto cut : {VodWrite::NO_EFFECT, VodWrite::VERIFIED}) {
    Controller bus; Driver driver;
    const auto token = changeTermination(driver, bus, cut);
    OperationResult result;
    CHECK(driver.takeResult(token, result).ok() && !result.cleanupOwed);
    CHECK(result.mutationPossible == (cut == VodWrite::VERIFIED));
    uint16_t word = 0;
    bus.vod |= 0x003FU;
    CHECK(driver.readMmd(31, 0x030E, word, {1000000, 4}).ok() && driver.isInitialized());
    bus.vod ^= 0x1000U;
    CHECK(driver.readMmd(31, 0x030E, word, {1000000, 4}).ok() && !driver.isInitialized());
  }
}

void mirrorAdmission() {
  enum : uint8_t { ACCEPTED, COMBINATION, MIRROR };
  // Columns: no swap, pair only, polarity only, both. DP83822 alone has independent swaps.
  constexpr uint8_t coupled[3][4] = {{ACCEPTED, COMBINATION, COMBINATION, ACCEPTED},
      {ACCEPTED, COMBINATION, COMBINATION, MIRROR}, {MIRROR, COMBINATION, COMBINATION, ACCEPTED}};
  constexpr uint8_t independent[3][4] = {{ACCEPTED, ACCEPTED, ACCEPTED, ACCEPTED},
      {ACCEPTED, MIRROR, MIRROR, MIRROR}, {MIRROR, MIRROR, MIRROR, ACCEPTED}};
  constexpr PortMirror declarations[] = {PortMirror::UNSPECIFIED, PortMirror::NORMAL, PortMirror::MIRRORED};
  for (const auto variant : EVERY_PART) for (unsigned row = 0; row < 3; ++row) for (const bool forcedMode : {false, true}) {
    test::declaredVariant = variant;
    const auto declared = declarations[row];
    const bool mirrored = declared == PortMirror::MIRRORED;
    Controller bus; Driver driver;
    const auto active = mirrorProfile(!forcedMode, mirrored, mirrored);
    verifiedMirror(driver, bus, declared, active);
    for (unsigned column = 0; column < 4; ++column) {
      const auto settings = mirrorProfile(forcedMode, (column & 1U) != 0, (column & 2U) != 0);
      const auto expected = p22() ? independent[row][column] : coupled[row][column];
      const auto detail = static_cast<int32_t>(expected == MIRROR ? ConfigDetail::PORT_MIRROR : ConfigDetail::LINK_COMBINATION);
      const auto agrees = [&](Status status) {
        return expected == ACCEPTED ? status.ok() : status.is(Err::INVALID_CONFIG) && status.detail == detail;
      };
      CHECK(agrees(validateLinkSettings(variant, Medium::COPPER, declared, settings)));
      CHECK(agrees(validateConfiguration(variant, Medium::COPPER, declared, settings, {})));
      // The overloads without a declaration keep their previous answer.
      CHECK(validateLinkSettings(variant, Medium::COPPER, settings).ok() == (p22() || column == 0 || column == 3));
      const auto calls = bus.calls, clocks = bus.clocks;
      OperationToken token{0xBAD};
      if (expected != ACCEPTED) {
        CHECK(agrees(driver.startConfigure(settings, operationBudget(), token)));
        CHECK(token.value == 0xBAD && bus.calls == calls && bus.clocks == clocks);
        const auto kept = driver.settingsSnapshot();
        CHECK(kept.trust == ConfigurationTrust::VERIFIED && kept.desired.mode == active.mode);
        CHECK(kept.desired.crossover.swapPair == mirrored && kept.desired.crossover.swapPolarity == mirrored);
        CHECK(driver.operationSnapshot().state == OperationState::IDLE);
      }
      // An older rule wins when the same profile also contradicts the declaration.
      auto broken = settings;
      if (forcedMode) broken.advertisement.technologyMask = LINK_100_FULL; else broken.advertisement.technologyMask = 0;
      auto refused = driver.startConfigure(broken, operationBudget(), token);
      CHECK(refused.is(Err::INVALID_CONFIG) && refused.detail == static_cast<int32_t>(ConfigDetail::LINK_COMBINATION));
      ConfigureOptions options;
      options.nextPages.maxPartnerPages = 0;
      refused = driver.startConfigure(settings, options, operationBudget(), token);
      CHECK(refused.is(expected == COMBINATION ? Err::INVALID_CONFIG : Err::INVALID_PARAM));
      CHECK(token.value == 0xBAD && bus.calls == calls && bus.clocks == clocks);
    }
  }
  // Pure validation of the declaration itself.
  const auto plain = mirrorProfile(false, false, false);
  const auto unknown = validateLinkSettings(Variant::DP83826I, Medium::COPPER, static_cast<PortMirror>(3), plain);
  CHECK(unknown.is(Err::INVALID_CONFIG) && unknown.detail == static_cast<int32_t>(ConfigDetail::ENUM_VALUE));
  const auto optical = forcedFiberSettings(Duplex::FULL);
  CHECK(validateLinkSettings(Variant::DP83822IF, Medium::FIBER, PortMirror::UNSPECIFIED, optical).ok());
  for (const auto declared : {PortMirror::NORMAL, PortMirror::MIRRORED}) {
    const auto fiber = validateLinkSettings(Variant::DP83822IF, Medium::FIBER, declared, optical);
    CHECK(fiber.is(Err::INVALID_CONFIG) && fiber.detail == static_cast<int32_t>(ConfigDetail::PORT_MIRROR));
  }
}

void mirrorOrder() {
  for (const auto variant : EVERY_PART) for (const bool forcedMode : {false, true})
  for (const auto kind : {ResetKind::NONE, ResetKind::PCS, ResetKind::HARD, ResetKind::RESTART, ResetKind::EEE_PCS}) {
    test::declaredVariant = variant;
    if (kind == ResetKind::EEE_PCS && !p22() && !test::p25()) continue;
    // Pass 0 succeeds. Later passes return a CR3 word with one or both swaps missing.
    for (const uint16_t fault : {uint16_t{0}, uint16_t{0x0060}, uint16_t{0x0040}, uint16_t{0x0020}}) {
      Controller bus; Driver driver;
      bus.clockLossApproved = kind == ResetKind::EEE_PCS && test::p25(); // The leader clock stops during this reset.
      verifiedMirror(driver, bus, PortMirror::MIRRORED, mirrorProfile(forcedMode, true, true));
      CHECK(bus.words[11] == 0xC5FF);
      bus.cr3Written = false; bus.cr3ReadXor = fault;
      const auto first = bus.frames;
      OperationToken token;
      CHECK(driver.startInitialize({kind}, operationBudget(), token).inProgress());
      const auto status = drain(driver, bus, token);
      OperationResult result; CHECK(driver.takeResult(token, result).ok());
      // PCS reset: BMCR 8000. Hard reset and restart: PHYRCR 8000 and 4000.
      // The EEE reset is MMD3 register 0, bit 15, through registers 13 and 14.
      unsigned commands[5]{}, command = 0, swap = 0, mode = 0, readback = 0;
      uint16_t selected = 0, indirect = 0xFFFF;
      for (unsigned i = first; i < bus.frames; ++i) {
        if (bus.writing[i]) {
          const auto word = bus.written[i];
          if (bus.trace[i] == 13) selected = word;
          if (bus.trace[i] == 14 && selected == 0x0003) indirect = word;
          const bool requested = kind == ResetKind::PCS ? bus.trace[i] == 0 && (word & 0x8000U) != 0 :
              kind == ResetKind::HARD ? bus.trace[i] == 31 && word == 0x8000 :
              kind == ResetKind::RESTART ? bus.trace[i] == 31 && word == 0x4000 :
              bus.trace[i] == 14 && selected == 0x4003 && indirect == 0 && (word & 0x8000U) != 0;
          if (kind != ResetKind::NONE && requested) { command = i; ++commands[static_cast<unsigned>(kind)]; }
          if (kind == ResetKind::NONE) {
            CHECK(bus.trace[i] != 31 && !(bus.trace[i] == 0 && (word & 0x8000U)) && !(bus.trace[i] == 14 && selected == 0x4003));
          }
        }
        if (bus.writing[i] && bus.trace[i] == 11) {
          CHECK(swap == 0 && bus.written[i] == (kind == ResetKind::HARD ? 0x0060 : 0xC5FF));
          swap = i;
        }
        // Negotiation restarts with 1200. Forced mode starts with the 2100 mode bits.
        if (bus.writing[i] && bus.trace[i] == 0 && (bus.written[i] & 0x8000U) == 0 &&
            (bus.written[i] & 0x3300U) == (forcedMode ? 0x2100U : 0x1200U)) mode = i;
        if (!bus.writing[i] && bus.trace[i] == 11) readback = i;
      }
      CHECK(kind == ResetKind::NONE ? command == 0 : command >= first && commands[static_cast<unsigned>(kind)] == 1);
      CHECK(command < swap && first < swap && swap < mode && mode < readback);
      CHECK(driver.settingsSnapshot().rawCr3 == static_cast<uint16_t>((kind == ResetKind::HARD ? 0x0060 : 0xC5FF) ^ fault));
      if (fault == 0) {
        CHECK(status.ok() && driver.isInitialized() && result.persistentRestored);
        continue;
      }
      CHECK(status.is(Err::CONFIG_MISMATCH) && !result.persistentRestored);
      CHECK(result.mismatch.valid && result.mismatch.registerAddress == 11 && result.mismatch.mask == 0x0060);
      CHECK(driver.settingsSnapshot().trust == ConfigurationTrust::DIRTY);
    }
  }
}

void mirrorLoss() {
  struct Case { PortMirror declared; bool pair, polarity; uint16_t verified; uint16_t lost[3]; bool independent; };
  constexpr Case cases[] = {
    {PortMirror::MIRRORED, true, true, 0xC5FF, {0xC59F, 0xC5BF, 0xC5DF}, false},
    {PortMirror::UNSPECIFIED, true, true, 0xC5FF, {0xC59F, 0xC5BF, 0xC5DF}, false},
    {PortMirror::NORMAL, false, false, 0xC59F, {0xC5FF, 0xC5BF, 0xC5DF}, false},
    {PortMirror::UNSPECIFIED, false, false, 0xC59F, {0xC5FF, 0xC5BF, 0xC5DF}, false},
    {PortMirror::UNSPECIFIED, true, false, 0xC5BF, {0xC59F, 0xC5DF, 0xC5FF}, true},
    {PortMirror::UNSPECIFIED, false, true, 0xC5DF, {0xC59F, 0xC5BF, 0xC5FF}, true},
  };
  for (const auto variant : EVERY_PART) for (const auto& test : cases) for (const bool forcedMode : {false, true}) {
    test::declaredVariant = variant;
    if (test.independent && !p22()) continue;
    for (const auto lost : test.lost) {
      Controller bus; Driver driver;
      const auto settings = mirrorProfile(forcedMode, test.pair, test.polarity);
      verifiedMirror(driver, bus, test.declared, settings);
      LinkSnapshot output;
      CHECK(refresh(driver, bus, output).ok() && output.linkUp);
      CHECK(bus.words[11] == test.verified && output.rawCr3 == test.verified);
      const auto before = output;
      bus.words[11] = lost; // Every other observed register keeps its value.
      const auto first = bus.frames;
      CHECK(invalidated(refresh(driver, bus, output)));
      CHECK(bus.frames == first + 11);
      CHECK(output.rawCr3 == before.rawCr3 && output.observations == before.observations && !output.stale);
      const auto cached = driver.linkSnapshot();
      CHECK(cached.valid && cached.stale && cached.observedAtUs == before.observedAtUs && invalidated(cached.lastRefreshStatus));
      const auto kept = driver.settingsSnapshot();
      CHECK(kept.trust == ConfigurationTrust::DIRTY && kept.observedStale && kept.rawCr3 == test.verified);
      CHECK(kept.desiredValid && kept.desired.crossover.swapPair == test.pair && kept.desired.crossover.swapPolarity == test.polarity);
      CHECK(!driver.operationSnapshot().cleanupOwed);
      refusedUntilInitialized(driver, bus, settings);
      reinitialize(driver, bus);
      CHECK(bus.words[11] == test.verified);
      CHECK(refresh(driver, bus, output).ok() && output.linkUp && output.rawCr3 == test.verified);
    }
    // Other CR3 fields have their own owners and prove no reset.
    Controller bus; Driver driver;
    verifiedMirror(driver, bus, test.declared, mirrorProfile(forcedMode, test.pair, test.polarity));
    bus.words[11] = static_cast<uint16_t>(test.verified ^ 0xFF9F);
    LinkSnapshot output;
    CHECK(refresh(driver, bus, output).ok() && output.rawCr3 == static_cast<uint16_t>(test.verified ^ 0xFF9F));
    CHECK(driver.isInitialized() && driver.settingsSnapshot().trust == ConfigurationTrust::VERIFIED);
  }
}

void mirrorBatches() {
  for (const auto variant : EVERY_PART) {
    test::declaredVariant = variant;
    const auto settings = mirrorProfile(false, true, true);
    LinkSnapshot output;
    {
      // The reset changed ANAR as well. The first batch must not hide the CR3 loss.
      Controller bus; Driver driver;
      verifiedMirror(driver, bus, PortMirror::MIRRORED, settings);
      bus.words[4] = 0x0101; bus.words[11] = 0x0000;
      CHECK(invalidated(refresh(driver, bus, output)));
      refusedUntilInitialized(driver, bus, settings);
      reinitialize(driver, bus);
      CHECK(bus.words[4] == 0x01E1 && bus.words[11] == 0x0060);
    }
    {
      // ANAR alone only withdraws trust, and a new configuration recovers.
      Controller bus; Driver driver;
      verifiedMirror(driver, bus, PortMirror::MIRRORED, settings);
      bus.words[4] = 0x0101;
      CHECK(refresh(driver, bus, output).ok() && driver.isInitialized());
      CHECK(driver.settingsSnapshot().trust == ConfigurationTrust::DIRTY);
      configure(driver, bus, settings);
      up(bus);
      CHECK(refresh(driver, bus, output).ok() && output.rawCr3 == 0xC5FF);
    }
    // Something else sees the reset first and makes the settings dirty: 0 a failed
    // first batch, 1 a raw ANAR read, 2 a verification. The loss must still be found.
    for (unsigned finder = 0; finder < 3; ++finder) for (const bool configureNext : {false, true}) {
      Controller bus; Driver driver;
      verifiedMirror(driver, bus, PortMirror::MIRRORED, settings);
      bus.words[4] = 0x0101; bus.words[11] = 0x0000;
      if (finder == 0) {
        bus.failFrame = static_cast<int>(bus.frames + 6U);
        CHECK(refresh(driver, bus, output).is(Err::MDIO_TIMEOUT));
        bus.failFrame = -1;
      } else if (finder == 1) {
        uint16_t word = 0;
        CHECK(driver.readClause22(4, word, {1000000, 1}).ok() && word == 0x0101);
      } else {
        bus.sampling = false;
        OperationToken token;
        CHECK(driver.startVerify(operationBudget(), token).inProgress());
        CHECK(drain(driver, bus, token).is(Err::CONFIG_MISMATCH));
        OperationResult result; CHECK(driver.takeResult(token, result).ok() && result.mismatch.valid);
        bus.sampling = true;
      }
      CHECK(driver.isInitialized() && driver.settingsSnapshot().trust == ConfigurationTrust::DIRTY);
      if (configureNext) {
        // Configuration reads CR3 before its first write, so it repairs nothing.
        bus.sampling = false;
        const auto first = bus.frames;
        OperationToken token;
        CHECK(driver.startConfigure(settings, operationBudget(), token).inProgress());
        CHECK(invalidated(drain(driver, bus, token)));
        OperationResult result; CHECK(driver.takeResult(token, result).ok());
        CHECK(!result.persistentRestored && !result.mutationAttempted && !driver.operationSnapshot().cleanupOwed);
        for (unsigned i = first; i < bus.frames; ++i) CHECK(!bus.writing[i]);
        CHECK(bus.words[11] == 0x0000);
      } else {
        CHECK(invalidated(refresh(driver, bus, output)));
      }
      refusedUntilInitialized(driver, bus, settings);
      reinitialize(driver, bus);
      CHECK(bus.words[4] == 0x01E1 && bus.words[11] == 0x0060);
      CHECK(refresh(driver, bus, output).ok() && output.rawCr3 == 0x0060);
    }
    {
      // An unspecified board may change the swaps. The proof moves with the write.
      Controller bus; Driver driver;
      verifiedMirror(driver, bus, PortMirror::UNSPECIFIED, settings);
      configure(driver, bus, mirrorProfile(false, false, false));
      up(bus);
      CHECK(refresh(driver, bus, output).ok() && output.rawCr3 == CR3_OTHER_BITS);
      configure(driver, bus, settings);
      up(bus);
      CHECK(refresh(driver, bus, output).ok() && output.rawCr3 == 0xC5FF);
      // A configuration that stops between the CR3 write and its verification owns
      // the bits, so an observation of the old word proves nothing.
      bus.sampling = false;
      OperationToken token;
      CHECK(driver.startConfigure(mirrorProfile(false, false, false), operationBudget(), token).inProgress());
      for (unsigned i = 0; i < 100 && bus.words[11] != CR3_OTHER_BITS; ++i) CHECK(driver.pollOperation(token).inProgress());
      CHECK(bus.words[11] == CR3_OTHER_BITS && driver.cancel(token).ok());
      OperationResult result; CHECK(driver.takeResult(token, result).ok());
      bus.words[11] = 0xC5FF;
      bus.sampling = true;
      CHECK(refresh(driver, bus, output).ok() && driver.isInitialized() && driver.operationSnapshot().cleanupOwed);
    }
    // Fault 0 loses the CR3 read itself. Faults 1 and 2 fail the two later reads,
    // fault 3 the release and fault 4 returns exactly at the deadline.
    for (unsigned fault = 0; fault < 5; ++fault) {
      Controller bus; Driver driver;
      verifiedMirror(driver, bus, PortMirror::MIRRORED, settings);
      bus.words[11] = 0x0000;
      if (fault < 3) bus.failFrame = static_cast<int>(bus.frames + 8U + fault);
      if (fault == 3) bus.releaseFailCall = static_cast<int>(bus.calls + 1U);
      if (fault == 4) bus.lateCall = static_cast<int>(bus.calls + 1U);
      output = {}; output.rawBmcr = 0xBEEF;
      const auto status = refresh(driver, bus, output);
      CHECK(status.is(fault < 3 ? Err::MDIO_TIMEOUT : fault == 3 ? Err::MDIO_ERROR : Err::OPERATION_TIMEOUT));
      CHECK(output.rawBmcr == 0xBEEF && driver.linkSnapshot().stale && driver.linkSnapshot().lastRefreshStatus.code == status.code);
      const bool proved = fault != 0;
      CHECK(driver.isInitialized() != proved);
      CHECK(driver.settingsSnapshot().trust == (proved ? ConfigurationTrust::DIRTY : ConfigurationTrust::VERIFIED));
      bus.failFrame = -1;
      if (!proved) CHECK(invalidated(refresh(driver, bus, output)));
      if (fault < 3) refusedUntilInitialized(driver, bus, settings);
    }
    {
      // A maintenance write that never reached the PHY keeps the driver initialized.
      // The proof stays as well, so a reset after it is still found.
      Controller bus; Driver driver;
      verifiedMirror(driver, bus, PortMirror::MIRRORED, settings);
      bus.failFrame = static_cast<int>(bus.frames); bus.effectFree = true;
      const auto status = driver.writeClause22(0x18, 0x0692, {1000000, 1});
      const bool admitted = status.is(Err::MDIO_TIMEOUT);
      CHECK(admitted || !status.ok());
      CHECK(admitted || variant != Variant::DP83826I);
      if (admitted) {
        bus.failFrame = -1; bus.effectFree = false;
        CHECK(driver.isInitialized() && driver.settingsSnapshot().trust == ConfigurationTrust::DIRTY);
        DeviceIdentity identity; CHECK(driver.readIdentity(identity, {1000000, 16}).ok());
        CHECK(refresh(driver, bus, output).ok() && output.rawCr3 == 0xC5FF);
        bus.words[11] = CR3_OTHER_BITS;
        CHECK(invalidated(refresh(driver, bus, output)));
        refusedUntilInitialized(driver, bus, settings);
      }
    }
    // An independent raw read is the same evidence. It still returns its word.
    Controller bus; Driver driver;
    verifiedMirror(driver, bus, PortMirror::MIRRORED, settings);
    uint16_t word = 0xBEEF;
    CHECK(driver.readClause22(11, word, {1000000, 1}).ok() && word == 0x0060 + CR3_OTHER_BITS && driver.isInitialized());
    bus.words[11] = CR3_OTHER_BITS;
    CHECK(driver.readClause22(11, word, {1000000, 1}).ok() && word == CR3_OTHER_BITS);
    refusedUntilInitialized(driver, bus, settings);
  }
}

// Another operation keeps the link profile verified while it runs. A loss that
// an observation finds in between must end it, not let it report success.
void mirrorDuringOperation() {
  for (const auto variant : EVERY_PART) for (const bool quality : {false, true}) for (unsigned polls = 0; polls < 3; ++polls) {
    test::declaredVariant = variant;
    const auto settings = mirrorProfile(false, true, true);
    Controller bus; Driver driver;
    verifiedMirror(driver, bus, PortMirror::MIRRORED, settings);
    OperationToken token;
    QualitySettings signal; signal.tx100.owned = signal.maintenanceAdmitted = signal.macStopped = true;
    PowerSettings power; power.maintenanceAdmitted = power.managementClockAvailable = true;
    CHECK((quality ? driver.startConfigureQuality(signal, operationBudget(), token) :
                     driver.startConfigurePower(power, operationBudget(), token)).inProgress());
    bus.sampling = false;
    for (unsigned i = 0; i < polls; ++i) CHECK(driver.pollOperation(token).inProgress());
    CHECK(driver.settingsSnapshot().trust == ConfigurationTrust::VERIFIED);
    bus.sampling = true;
    bus.words[11] = CR3_OTHER_BITS;
    LinkSnapshot output; output.rawBmcr = 0xBEEF;
    CHECK(invalidated(refresh(driver, bus, output)) && output.rawBmcr == 0xBEEF);
    const auto calls = bus.calls;
    CHECK(driver.operationSnapshot().state == OperationState::RESULT_PENDING);
    CHECK(invalidated(driver.pollOperation(token)) && bus.calls == calls);
    OperationResult result; CHECK(driver.takeResult(token, result).ok());
    CHECK(invalidated(result.status) && !result.persistentRestored && result.identity.stale);
    CHECK(!driver.isInitialized() && driver.settingsSnapshot().trust == ConfigurationTrust::DIRTY);
    bus.sampling = false;
    reinitialize(driver, bus);
    CHECK((bus.words[11] & 0x0060) == 0x0060);
  }
  // Link operations withdraw the profile when they start. The proof remains until
  // they write CR3, and a completed result stays as it was reported.
  enum : unsigned { CONFIGURE, VERIFY, INITIALIZE, PENDING, KINDS };
  for (const auto variant : EVERY_PART) for (unsigned kind = 0; kind < KINDS; ++kind) for (const bool laterFailure : {false, true}) {
    test::declaredVariant = variant;
    const auto settings = mirrorProfile(false, true, true);
    Controller bus; Driver driver;
    verifiedMirror(driver, bus, PortMirror::MIRRORED, settings);
    OperationToken token;
    CHECK((kind == CONFIGURE ? driver.startConfigure(settings, operationBudget(), token) :
           kind == INITIALIZE ? driver.startInitialize({ResetKind::NONE}, operationBudget(), token) :
                                driver.startVerify(operationBudget(), token)).inProgress());
    if (kind == PENDING) { bus.sampling = false; CHECK(drain(driver, bus, token).ok()); bus.sampling = true; }
    bus.words[11] = CR3_OTHER_BITS;
    // The read after CR3 may fail. The observation then returns that error, while
    // the operation still ends because of the loss.
    if (laterFailure) bus.failFrame = static_cast<int>(bus.frames + 9U);
    LinkSnapshot output; output.rawBmcr = 0xBEEF;
    const auto observed = refresh(driver, bus, output);
    bus.failFrame = -1;
    CHECK(laterFailure ? observed.is(Err::MDIO_TIMEOUT) : invalidated(observed));
    CHECK(output.rawBmcr == 0xBEEF && driver.linkSnapshot().lastRefreshStatus.code == observed.code);
    CHECK(driver.operationSnapshot().state == OperationState::RESULT_PENDING);
    OperationResult result; CHECK(driver.takeResult(token, result).ok());
    CHECK(kind == PENDING ? result.status.ok() : invalidated(result.status) && !result.persistentRestored);
    CHECK(!driver.isInitialized() && driver.settingsSnapshot().trust == ConfigurationTrust::DIRTY);
    refusedUntilInitialized(driver, bus, settings);
    reinitialize(driver, bus);
    CHECK((bus.words[11] & 0x0060) == 0x0060);
  }
}

void mirrorRecovery() {
  for (const auto variant : EVERY_PART) {
    test::declaredVariant = variant;
    const auto settings = mirrorProfile(false, true, true);
    LinkSnapshot output;
    // Only a completed initialization restores the device. Stop it at every
    // frame, then at every poll boundary.
    for (const bool cancelled : {false, true}) for (unsigned position = 0;; ++position) {
      Controller bus; Driver driver;
      verifiedMirror(driver, bus, PortMirror::MIRRORED, settings);
      bus.words[11] = 0x0000;
      CHECK(invalidated(refresh(driver, bus, output)));
      bus.sampling = false;
      OperationToken token;
      CHECK(driver.startInitialize({ResetKind::HARD}, operationBudget(), token).inProgress());
      Status status{Err::IN_PROGRESS, 0, "Pending"};
      if (cancelled) {
        for (unsigned i = 0; i < position && status.inProgress(); ++i) {
          const auto snapshot = driver.operationSnapshot();
          if (snapshot.nextPollValid && bus.now < snapshot.nextPollAtUs) bus.now = snapshot.nextPollAtUs;
          status = driver.pollOperation(token);
        }
        if (status.inProgress()) CHECK(driver.cancel(token).ok());
      } else {
        bus.failFrame = static_cast<int>(bus.frames + position);
        status = drain(driver, bus, token);
      }
      OperationResult result; CHECK(driver.takeResult(token, result).ok());
      if (result.status.ok()) {
        CHECK(position > 20 && driver.isInitialized() && bus.words[11] == 0x0060);
        break;
      }
      CHECK(position < 100 && !driver.isInitialized());
      OperationToken refused{0xBAD};
      CHECK(!driver.startConfigure(settings, operationBudget(), refused).inProgress());
      CHECK(!driver.startVerify(operationBudget(), refused).inProgress() && refused.value == 0xBAD);
    }
  }
}
} // namespace

int main(int argc, char** argv) {
  const test::Suite suites[] = {
    {"read_plan", readPlan}, {"transitions", transitions}, {"coherence", coherence},
    {"pause", pause}, {"forced", forced}, {"failures", failures},
    {"budgets", budgets}, {"clocks", clocks}, {"ownership", ownership}, {"p22_link", p22Link},
    {"mirror_admission", mirrorAdmission}, {"mirror_order", mirrorOrder}, {"mirror_loss", mirrorLoss},
    {"mirror_batches", mirrorBatches}, {"mirror_recovery", mirrorRecovery},
    {"mirror_operation", mirrorDuringOperation}, {"independent_settings", independentSettings},
    {"interrupted_vod", interruptedVod}
  };
  return test::runVariantSuites(argc, argv, suites);
}
