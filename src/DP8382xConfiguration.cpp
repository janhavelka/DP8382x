/// @file DP8382xConfiguration.cpp
/// @brief Coupled link profiles and finite Clause 28 next-page service.
#include <DP8382x/DP8382x.h>
#include "PartTable.h"
#include <DP8382x/CommandTable.h>

#include <limits>

namespace DP8382x {
namespace {
// SNLS647I tables 8-19/23/26 and SNLS783A tables 8-20/24/27: preserve unrelated fields while neutralizing
// reset/restart and the prohibited ANAR remote-fault advertisement.
constexpr uint16_t ANAR_PRESERVE = 0x5200;
constexpr uint16_t ANAR_VERIFY = 0xADFF;
// Table 8-19: bit 11 reads software request OR the ENHANCED power pin.
// Without owned intent READ_BMCR requires low. With owned intent every write
// supplies that intent explicitly; a pin assertion is never echoed.
constexpr uint16_t BMCR_PRESERVE = 0x44FF;
constexpr uint16_t BMCR_VERIFY = 0x3100;
constexpr uint16_t ANNPTR_PRESERVE = 0x4800;
// Tables 8-28/29/30/43: only these stable owned fields change. PHYCR 14
// is inactive in automatic routing and must be preserved rather than cleared.
constexpr uint16_t MIRROR_MASK = cmd::MASK_CR3_PAIR_SWAP | cmd::MASK_CR3_POLARITY_SWAP;
constexpr uint16_t BASE_CAPABILITIES = cmd::MASK_ANER_LOCAL_NEXT | cmd::MASK_ANER_PARTNER_NEXT |
                                     cmd::MASK_ANER_PARTNER_AN;

Status invalidSettings(const char* message) noexcept {
  return Status::Error(Err::INVALID_CONFIG, message,
                       static_cast<int32_t>(ConfigDetail::LINK_COMBINATION));
}

Status configBusy(BusyDetail detail) noexcept {
  return Status::Error(Err::BUSY, "Configuration owner unavailable", static_cast<int32_t>(detail));
}

Status configTimeout(TimeoutDetail detail) noexcept {
  return Status::Error(Err::OPERATION_TIMEOUT, "Configuration budget exhausted", static_cast<int32_t>(detail));
}

uint16_t advertisementWord(const LinkSettings& settings) noexcept {
  // SNLS647I table 8-23: API abilities occupy bits 0..3; wire abilities 5..8.
  return static_cast<uint16_t>(0x0001U | (uint32_t{settings.advertisement.technologyMask} << 5U) |
      (settings.advertisement.symmetricPause ? cmd::MASK_ANAR_SYMMETRIC_PAUSE : 0U) |
      (settings.advertisement.asymmetricPause ? cmd::MASK_ANAR_ASYM_PAUSE : 0U) |
      (settings.advertisement.remoteFault ? cmd::MASK_ANAR_REMOTE_FAULT : 0U));
}

uint16_t cr1Mask(Variant variant) noexcept {
  return isDp83822(variant) ? uint16_t{0x007C} : cmd::MASK_CR1_ROBUST_MDIX;
}

uint16_t cr1Word(const LinkSettings& settings) noexcept {
  // SNLS505H table 8-10. The timer codes are encodings, not durations in us.
  return static_cast<uint16_t>((settings.crossover.robust ? cmd::MASK_CR1_ROBUST_MDIX : 0U) |
      (settings.crossover.fast ? 0x0040U : 0U) | (settings.fastAutoNegotiation ? 0x0010U : 0U) |
      (uint32_t{settings.fastAutoNegotiationCode} << 2U));
}

uint16_t swapWord(const CrossoverSettings& crossover) noexcept {
  return static_cast<uint16_t>((crossover.swapPair ? cmd::MASK_CR3_PAIR_SWAP : 0U) |
      (crossover.swapPolarity ? cmd::MASK_CR3_POLARITY_SWAP : 0U));
}

// The swap controls follow the profile. A declaration only accepts or refuses them.
Status validatePortMirror(Medium medium, PortMirror portMirror, const LinkSettings& settings) noexcept {
  const auto declared = detail::validatePortMirror(medium, portMirror);
  if (!declared.ok() || portMirror == PortMirror::UNSPECIFIED) { return declared; }
  const bool mirrored = portMirror == PortMirror::MIRRORED;
  if (settings.crossover.swapPair != mirrored || settings.crossover.swapPolarity != mirrored) {
    return Status::Error(Err::INVALID_CONFIG, "Pair and polarity swap contradict the declared port mirror",
                         static_cast<int32_t>(ConfigDetail::PORT_MIRROR));
  }
  return Status::Ok();
}

uint16_t cr2Mask(Variant variant) noexcept {
  return isDp83822(variant) ? uint16_t{0x0060} : cmd::MASK_CR2_EXTENDED_DUPLEX;
}

uint16_t cr2Word(Variant variant, const LinkSettings& settings) noexcept {
  // SNLS505H table 8-11. Fast or robust Auto-MDIX sets the parallel-detect
  // bit in hardware. Verify its effective value separately from owner intent.
  const bool fast = isDp83822(variant) &&
      (settings.fastParallelDetect || settings.crossover.fast || settings.crossover.robust);
  return static_cast<uint16_t>((fast ? 0x0040U : 0U) |
      (settings.extendedFullDuplex ? cmd::MASK_CR2_EXTENDED_DUPLEX : 0U));
}

uint16_t modeWord(const LinkSettings& settings) noexcept {
  if (settings.mode == LinkMode::AUTONEGOTIATED) { return cmd::MASK_BMCR_AN_ENABLE; }
  return static_cast<uint16_t>((settings.forced.speed == LinkSpeed::MBPS_100 ? cmd::MASK_BMCR_SPEED : 0U) |
      (settings.forced.duplex == Duplex::FULL ? cmd::MASK_BMCR_DUPLEX : 0U));
}

uint16_t routingMask(const LinkSettings& settings) noexcept {
  return settings.crossover.pairSelection == PairSelection::AUTOMATIC ? cmd::MASK_PHYCR_AUTO_MDIX :
      static_cast<uint16_t>(cmd::MASK_PHYCR_AUTO_MDIX | cmd::MASK_PHYCR_FORCE_MDIX);
}

uint16_t routingWord(const LinkSettings& settings) noexcept {
  return settings.crossover.pairSelection == PairSelection::AUTOMATIC ? cmd::MASK_PHYCR_AUTO_MDIX :
      (settings.crossover.pairSelection == PairSelection::MDIX ? cmd::MASK_PHYCR_FORCE_MDIX : uint16_t{0});
}

Status validatePages(const NextPageExchange& exchange) noexcept {
  if (exchange.pageCount > MAX_NEXT_PAGES || exchange.maxPartnerPages == 0U ||
      exchange.maxPartnerPages > MAX_NEXT_PAGES) {
    return Status::Error(Err::INVALID_PARAM, "Invalid next-page bound",
                         static_cast<int32_t>(ParamDetail::BUDGET_RANGE));
  }
  // IEEE 802.3-2012 Annex 28C: these messages have defined 16-bit encoding
  // without advertising a technology absent from this exact 10/100 PHY.
  uint8_t remaining = 0;
  bool remoteFault = false;
  for (uint8_t i = 0; i < exchange.pageCount; ++i) {
    const auto& page = exchange.pages[i];
    if (page.data > cmd::MASK_ANNPTR_CODE) {
      return Status::Error(Err::INVALID_PARAM, "Next-page payload exceeds eleven bits",
                           static_cast<int32_t>(ParamDetail::VALUE_WIDTH));
    }
    if (remaining != 0U) {
      if (page.message || (remoteFault && page.data > 3U)) {
        return invalidSettings("Invalid ordered unformatted next page");
      }
      --remaining;
      continue;
    }
    if (!page.message) { return invalidSettings("Unformatted page has no defining message"); }
    remoteFault = false;
    switch (page.data) {
      case 1:
        // Clause 28.2.3.4/Annex 28C.2 defines null as end of information.
        // Infer local admission: a later substantive message would contradict it.
        if (i + 1U < exchange.pageCount) { return invalidSettings("Null message must terminate local information"); }
        break;
      case 4: remaining = 1; remoteFault = true; break;
      case 5: case 6: remaining = 4; break;
      default: return invalidSettings("Message is reserved or outside the admitted page semantics");
    }
  }
  return remaining == 0U ? Status::Ok() : invalidSettings("Message lacks its following unformatted pages");
}

MdioBatch readRegister(uint8_t address) noexcept {
  MdioBatch batch;
  batch.frameCount = 1;
  batch.frames[0] = {FrameKind::READ, address, 0, 0, NO_READ_INDEX};
  return batch;
}

MdioBatch updateRegister(uint8_t address, uint16_t preserve, uint16_t value) noexcept {
  auto batch = readRegister(address);
  batch.frameCount = 2;
  batch.frames[1] = {FrameKind::WRITE, address, value, preserve, 0};
  return batch;
}

MdioBatch activateProfile(const LinkSettings& settings, uint16_t softwarePower) noexcept {
  return updateRegister(cmd::REG_BMCR, BMCR_PRESERVE,
      static_cast<uint16_t>(modeWord(settings) | softwarePower |
          (settings.mode == LinkMode::AUTONEGOTIATED && softwarePower == 0U ? cmd::MASK_BMCR_AN_RESTART : 0U)));
}

Status mismatchStatus() noexcept {
  return Status::Error(Err::CONFIG_MISMATCH, "Link profile verification failed");
}
Status validateOptions(const LinkSettings& settings, const ConfigureOptions& options) noexcept {
  const auto status = validatePages(options.nextPages);
  if (!status.ok()) { return status; }
  if (settings.mode == LinkMode::FORCED &&
      (options.waitForCompletion || options.nextPages.pageCount != 0U)) {
    return invalidSettings("Forced mode has no negotiation wait or next pages");
  }
  return Status::Ok();
}

} // namespace

Status DP8382x::restartAutoNegotiation(const IoBudget& budget) noexcept {
  if (!_bound) { return Status::Error(Err::NOT_BOUND, "No transport binding"); }
  if (_active || _polling || _operation.state == OperationState::RUNNING) { return configBusy(BusyDetail::OPERATION_ACTIVE); }
  if (_operation.state == OperationState::RESULT_PENDING) { return configBusy(BusyDetail::RESULT_PENDING); }
  if (_transport.clockInvalid) {
    return Status::Error(Err::INVALID_CONFIG, "Clock contract failed", static_cast<int32_t>(ConfigDetail::CLOCK_CONTRACT));
  }
  if (_operation.cleanupOwed || _operation.temporaryMayBeActive) { return configBusy(BusyDetail::CLEANUP_REQUIRED); }
  if (!_initialized || !capabilities().valid) { return Status::Error(Err::NOT_INITIALIZED, "Initialize before negotiation restart"); }
  if (isDp83822(_config.variant)) {
    const auto ready = _dp83822CopperReady();
    if (!ready.ok()) { return ready; }
  }
  if (!_settings.desiredValid || _settings.desired.mode != LinkMode::AUTONEGOTIATED ||
      !_otherControlsVerified(OperationKind::NONE) || !_settings.bmcrValid ||
      (_settings.rawBmcr & 0xFD00U) != 0x1000U) {
    return invalidSettings("Restart requires a verified normal autonegotiated profile");
  }
  if (_softwarePowerWord() != 0U || (_power.desiredValid &&
      (_power.desired.request != PowerRequest::NORMAL || _power.desired.disablePll || _power.desired.activeSleep || _power.desired.passiveSleep))) {
    return Status::Error(Err::INVALID_CONFIG, "Restart requires awake software intent", static_cast<int32_t>(ConfigDetail::POWER_STATE));
  }
  // Reuse profile activation without a token or wait. The last frame verifies
  // stable control fields only: success means restart submitted, never AN done.
  // A reset first observed by this indivisible RMW can precede its write; the
  // shared collector invalidates it and the possible effect remains owed below.
  auto batch = activateProfile(_settings.desired, _softwarePowerWord());
  batch.frameCount = 3;
  batch.frames[2] = {FrameKind::READ, cmd::REG_BMCR, 0, 0, NO_READ_INDEX};
  bool called = false;
  const bool observedStale = _settings.observedStale;
  _configuring = true;
  auto status = _execute(batch, budget, &called, false,
                         isDp83822(_config.variant) ? Traffic::DP83822_MANAGED : Traffic::MANAGED);
  _configuring = false;
  if (!called) { return status; }
  const auto& receipt = _transport.lastBatch;
  bool prefix = true;
  bool reset = false;
  bool mismatch = false;
  for (uint8_t i = 0; i < batch.frameCount; ++i) {
    const auto& frame = receipt.frames[i];
    prefix = prefix && frame.attempted && frame.completed && frame.valueValid == (i != 1U);
    if (prefix && i != 1U) {
      _settings.rawBmcr = frame.value;
      _settings.bmcrValid = true;
      reset |= (frame.value & 0x8000U) != 0U;
      mismatch |= (frame.value & 0xFD00U) != 0x1000U;
    }
  }
  if (status.ok() && reset) {
    status = Status::Error(Err::INVALID_CONFIG, "Reset invalidated negotiation restart", static_cast<int32_t>(ConfigDetail::DEVICE_INVALIDATED));
  } else if (status.ok() && mismatch) {
    status = mismatchStatus();
  }
  const auto& write = receipt.frames[1];
  const bool possible = write.completed || write.effectPossible || write.valueValid ||
      _transport.violation != TransportViolation::NONE;
  if (status.ok()) {
    // Other profile fields were already verified and were not changed. Retain
    // their observation time; the command does not refresh negotiated evidence.
    _settings.trust = ConfigurationTrust::VERIFIED;
    _settings.observedStale = observedStale;
  } else if (possible) {
    _settings.trust = ConfigurationTrust::DIRTY;
    _settings.observedStale = true;
    _operation.cleanupOwed = true;
    _cleanupOwner = OperationKind::CONFIGURE;
  }
  _settings.lastVerificationStatus = status;
  return status;
}

Status DP8382x::modifyBasicControl(uint32_t mask, uint32_t value, const IoBudget& budget, bool* invoked) noexcept {
  if (invoked) *invoked = false;
  if (mask > 0xFFFFU || value > 0xFFFFU) {
    return Status::Error(Err::INVALID_PARAM, "BMCR value exceeds wire width", static_cast<int32_t>(ParamDetail::VALUE_WIDTH));
  }
  if (!mask || (mask & ~uint32_t{0x3100}) || (value & ~mask)) {
    return Status::Error(Err::INVALID_PARAM, "BMCR maintenance mask", static_cast<int32_t>(ParamDetail::ACCESS_POLICY));
  }
  const auto admission = _checkMutation();
  if (!admission.ok()) return admission;
  if (!_initialized || !capabilities().valid) return Status::Error(Err::NOT_INITIALIZED, "Initialize before BMCR maintenance");
  if (_softwarePowerWord() || !_settings.bmcrValid || (_settings.rawBmcr & 0xCC00U)) {
    return invalidSettings("BMCR maintenance requires an awake normal profile");
  }
  // CR1[5] is required in forced mode (SNLS647I table 8-28, SNLS783A table 8-29). A preserved AN bit needs
  // current readback, just as a preserved robust crossover setting does.
  const bool current = _settings.trust == ConfigurationTrust::VERIFIED && !_settings.observedStale;
  const bool anEnabled = (mask & cmd::MASK_BMCR_AN_ENABLE) != 0 ? (value & cmd::MASK_BMCR_AN_ENABLE) != 0 :
                         current && (_settings.rawBmcr & cmd::MASK_BMCR_AN_ENABLE) != 0;
  const bool robustEnabled = current && _settings.cr1Valid && (_settings.rawCr1 & cmd::MASK_CR1_ROBUST_MDIX) != 0;
  if (_part->forcedRequiresRobust && !anEnabled && !robustEnabled) {
    return invalidSettings("Forced BMCR maintenance requires verified robust crossover");
  }
  // This is an explicit raw mutation, not configuration. The ordinary collector
  // invalidates on accepted/uncertain writes and keeps persistent desired intent.
  auto batch = updateRegister(cmd::REG_BMCR, static_cast<uint16_t>(BMCR_PRESERVE | (0x3100U & ~mask)),
                              static_cast<uint16_t>(value));
  const bool requiresLiveAn = _part->forcedRequiresRobust && !robustEnabled && !(mask & cmd::MASK_BMCR_AN_ENABLE);
  // An external PCS reset can begin after admission. The controller checks
  // the live reset bit before launching the dependent write under its lock.
  batch.frames[1].requiredMask = cmd::MASK_BMCR_RESET;
  if (requiresLiveAn) {
    batch.frames[1].requiredMask |= cmd::MASK_BMCR_AN_ENABLE;
    batch.frames[1].requiredValue = cmd::MASK_BMCR_AN_ENABLE;
  }
  return _execute(batch, budget, invoked);
}

Status validateLinkSettings(Variant variant, const LinkSettings& settings) noexcept {
  return validateLinkSettings(variant, Medium::COPPER, settings);
}

Status validateLinkSettings(Variant variant, Medium medium, const LinkSettings& settings) noexcept {
  const auto syntax = detail::validateLinkIntent(settings, isDp83822(variant));
  if (!syntax.ok()) { return syntax; }
  const auto* part = detail::findPart(variant);
  if (!part) {
    return Status::Error(Err::INVALID_CONFIG, "Unknown declared part", static_cast<int32_t>(ConfigDetail::ENUM_VALUE));
  }
  const auto optical = validateFiberSettings(settings.fiber, medium);
  if (!optical.ok()) { return optical; }
  if (medium == Medium::FIBER) {
    if (!(part->featureMask & detail::FEATURE_FIBER)) {
      return Status::Error(Err::UNSUPPORTED, "Declared part lacks 100BASE-FX",
                           static_cast<int32_t>(UnsupportedDetail::MEDIUM));
    }
    if (settings.mode != LinkMode::FORCED || settings.forced.speed != LinkSpeed::MBPS_100 ||
        settings.crossover.pairSelection != PairSelection::AUTOMATIC || settings.crossover.robust ||
        settings.crossover.swapPair || settings.crossover.swapPolarity || settings.crossover.fast ||
        settings.extendedFullDuplex || settings.fastAutoNegotiation || settings.fastAutoNegotiationCode ||
        settings.fastParallelDetect || settings.peerFastModeConfirmed) {
      return invalidSettings("100BASE-FX requires forced 100 and no copper controls");
    }
    return Status::Ok();
  }
  if (medium != Medium::COPPER) { return invalidSettings("Unknown medium"); }
  if (part->forcedRequiresRobust && settings.mode == LinkMode::FORCED && !settings.crossover.robust) {
    return invalidSettings("Declared part requires robust crossover in forced mode");
  }
  if (isDp83822(variant)) {
    if (settings.fastAutoNegotiationCode > 2U ||
        (!settings.fastAutoNegotiation && settings.fastAutoNegotiationCode != 0U) ||
        (settings.fastAutoNegotiation && settings.mode != LinkMode::AUTONEGOTIATED)) {
      return invalidSettings("Fast negotiation requires AN and a defined timer selection");
    }
    if (settings.crossover.fast && (settings.mode != LinkMode::FORCED ||
        settings.forced.speed != LinkSpeed::MBPS_100 || settings.crossover.pairSelection != PairSelection::AUTOMATIC)) {
      return invalidSettings("Fast Auto-MDIX requires automatic routing and forced 100BASE-TX");
    }
    if ((settings.fastAutoNegotiation || settings.crossover.fast) != settings.peerFastModeConfirmed) {
      return invalidSettings("Fast mode requires confirmation of matching partner settings");
    }
  }
  return Status::Ok();
}

Status validateLinkSettings(Variant variant, Medium medium, PortMirror portMirror, const LinkSettings& settings) noexcept {
  const auto status = validateLinkSettings(variant, medium, settings);
  return status.ok() ? validatePortMirror(medium, portMirror, settings) : status;
}

Status validateConfiguration(const LinkSettings& settings, const ConfigureOptions& options) noexcept {
  const auto status = validateLinkSettings(settings);
  return status.ok() ? validateOptions(settings, options) : status;
}

Status validateConfiguration(Variant variant, const LinkSettings& settings, const ConfigureOptions& options) noexcept {
  return validateConfiguration(variant, Medium::COPPER, settings, options);
}

Status validateConfiguration(Variant variant, Medium medium, const LinkSettings& settings, const ConfigureOptions& options) noexcept {
  const auto status = validateLinkSettings(variant, medium, settings);
  return status.ok() ? validateOptions(settings, options) : status;
}

Status validateConfiguration(Variant variant, Medium medium, PortMirror portMirror, const LinkSettings& settings,
                             const ConfigureOptions& options) noexcept {
  const auto status = validateConfiguration(variant, medium, settings, options);
  return status.ok() ? validatePortMirror(medium, portMirror, settings) : status;
}

Status DP8382x::startConfigure(const LinkSettings& settings, const ConfigureOptions& options,
                              const OperationBudget& budget, OperationToken& token) noexcept {
  const auto status = _bound ? validateConfiguration(_config.variant, _config.medium, _config.portMirror, settings, options) :
                               validateConfiguration(settings, options);
  if (!status.ok()) return status;
  if (_eee.desiredValid && _eee.desired.enabled && isDp83822(_config.variant) &&
      (settings.mode != LinkMode::AUTONEGOTIATED || (_config.interface==MacInterface::MII &&
       _eee.desired.txErPinOwned && _eee.desired.txErPin==Dp83822TxErPin::COL &&
       (settings.advertisement.technologyMask & (LINK_10_HALF | LINK_100_HALF)) != 0U))) {
    return invalidSettings("Link profile conflicts with the owned EEE policy");
  }
  if (budget.pollIntervalUs == 0U || budget.maxStalledPolls == 0U) {
    return Status::Error(Err::INVALID_PARAM, "Invalid polling budget",
                         static_cast<int32_t>(ParamDetail::BUDGET_RANGE));
  }
  if (!_bound) { return Status::Error(Err::NOT_BOUND, "No transport binding"); }
  if (_active || _polling || _operation.state == OperationState::RUNNING) { return configBusy(BusyDetail::OPERATION_ACTIVE); }
  if (_operation.state == OperationState::RESULT_PENDING) { return configBusy(BusyDetail::RESULT_PENDING); }
  if (_transport.clockInvalid) {
    return Status::Error(Err::INVALID_CONFIG, "Clock contract failed", static_cast<int32_t>(ConfigDetail::CLOCK_CONTRACT));
  }
  if (_operation.temporaryMayBeActive || (_operation.cleanupOwed && _cleanupOwner != OperationKind::CONFIGURE)) { return configBusy(BusyDetail::CLEANUP_REQUIRED); }
  if (!_initialized) { return Status::Error(Err::NOT_INITIALIZED, "Initialize before configuring"); }
  if (!capabilities().valid) {
    return Status::Error(Err::NOT_INITIALIZED, "Fresh accepted identity is required");
  }
  if (isDp83822(_config.variant)) {
    const auto ready = _dp83822Ready();
    if (!ready.ok()) { return ready; }
    if (settings.fiber.sdPolarityOwned) {
      Dp83822Straps pins;
      if (!_config.dp83822SignalDetectWired || !decodeDp83822Straps(_straps, pins) || !pins.signalDetect) {
        return invalidSettings("SD polarity requires a strapped input and declared board wiring");
      }
    }
    if (_quality.desiredValid && _quality.desired.tx100.forceFarEndDrop &&
        (settings.mode != LinkMode::FORCED || settings.forced.speed != LinkSpeed::MBPS_100)) {
      return invalidSettings("Far-end link drop requires forced 100BASE-TX");
    }
  }
  if (_eee.desiredValid && _eee.desired.enabled &&
      (settings.mode != LinkMode::AUTONEGOTIATED || options.nextPages.pageCount != 0U)) {
    return invalidSettings("Disable EEE before forced mode or host next pages");
  }
  if (budget.io.maxFrames == 0U) { return configTimeout(TimeoutDetail::FRAME_BUDGET); }
  if (budget.io.deadlineUs == 0U) { return configTimeout(TimeoutDetail::DEADLINE); }

  if (_softwarePowerWord()!=0U && (options.waitForCompletion || options.nextPages.pageCount!=0U)) {
    return Status::Error(Err::INVALID_CONFIG,"Negotiation wait requires awake software intent",static_cast<int32_t>(ConfigDetail::POWER_STATE));
  }
  _beginOperation(OperationKind::CONFIGURE, budget);
  _settings.desired = settings;
  _settings.desiredValid = true;
  _settings.trust = ConfigurationTrust::DIRTY;
  _settings.observedStale = true;
  _configureOptions = options;
  _beginConfiguration(options.nextPages.pageCount != 0U);
  token = _operation.token;
  return _operation.status;
}

Status DP8382x::startVerify(const OperationBudget& budget, OperationToken& token) noexcept {
  if (budget.pollIntervalUs == 0U || budget.maxStalledPolls == 0U) {
    return Status::Error(Err::INVALID_PARAM, "Invalid polling budget", static_cast<int32_t>(ParamDetail::BUDGET_RANGE));
  }
  if (!_bound) { return Status::Error(Err::NOT_BOUND, "No transport binding"); }
  if (_active || _polling || _operation.state == OperationState::RUNNING) { return configBusy(BusyDetail::OPERATION_ACTIVE); }
  if (_operation.state == OperationState::RESULT_PENDING) { return configBusy(BusyDetail::RESULT_PENDING); }
  if (_transport.clockInvalid) {
    return Status::Error(Err::INVALID_CONFIG, "Clock contract failed", static_cast<int32_t>(ConfigDetail::CLOCK_CONTRACT));
  }
  if (_operation.temporaryMayBeActive) { return configBusy(BusyDetail::CLEANUP_REQUIRED); }
  if (!_initialized || !capabilities().valid) { return Status::Error(Err::NOT_INITIALIZED, "Initialize before verifying"); }
  if (isDp83822(_config.variant)) {
    const auto ready = _dp83822Ready();
    if (!ready.ok()) { return ready; }
  }
  if (_settings.desiredValid) {
    const auto valid = validateLinkSettings(_config.variant, _config.medium, _config.portMirror, _settings.desired);
    if (!valid.ok()) { return valid; }
  }
  if (budget.io.maxFrames == 0U) { return configTimeout(TimeoutDetail::FRAME_BUDGET); }
  if (budget.io.deadlineUs == 0U) { return configTimeout(TimeoutDetail::DEADLINE); }
  _beginOperation(OperationKind::VERIFY, budget);
  // Keep old decoded values/time as history until this entire pass completes.
  if (_settings.desiredValid) { _settings.trust = ConfigurationTrust::DIRTY; }
  _settings.observedStale = true;
  _configureOptions = {};
  _setInitStep(InitStep::IDENTIFY);
  token = _operation.token;
  return _operation.status;
}

void DP8382x::_beginConfiguration(bool exchange) noexcept {
  if (_operation.kind != OperationKind::CONFIGURE) { _configureOptions = {}; }
  _loopWorking = false;
  _configuring = true;
  _pageIndex = 0;
  _partnerToggle = false;
  _localMore = false;
  _partnerMore = false;
  _pageEventPending = false;
  _pageEventRaw = 0;
  _result.nextPage.requested = exchange;
  if (_config.medium == Medium::FIBER) {
    _settings.fiberValidMask = 0;
    _setConfigStep(_operation.kind == OperationKind::VERIFY ? ConfigStep::VERIFY_CR2 : ConfigStep::READ_BMCR);
    return;
  }
  if (_operation.kind == OperationKind::VERIFY) {
    _setConfigStep(_configurationTarget().mode == LinkMode::FORCED ? ConfigStep::VERIFY_CR1 : ConfigStep::VERIFY_ANAR);
    return;
  }
  _setConfigStep(exchange ? ConfigStep::DRAIN :
      (_configurationTarget().mode == LinkMode::FORCED ? ConfigStep::READ_BMCR : ConfigStep::READ_ANAR));
}

// Skip unowned rows without issuing selectors or inventing readback.
void DP8382x::_nextFiberRow(bool write) noexcept {
  while (_fiberRow < 3U && !detail::fiberRow(_configurationTarget().fiber, _fiberRow).mask) { ++_fiberRow; }
  _setConfigStep(_fiberRow == 3U ? (write ? ConfigStep::APPLY_BMCR : ConfigStep::VERIFY_BMCR) :
                                   (write ? ConfigStep::FIBER_APPLY : ConfigStep::FIBER_VERIFY));
}

void DP8382x::_setConfigStep(ConfigStep step) noexcept {
  _configStep = step;
  _operation.nextPollValid = false;
  switch (step) {
    case ConfigStep::DRAIN: case ConfigStep::READ_ANAR: case ConfigStep::READ_BMCR:
    case ConfigStep::READ_CR1: case ConfigStep::READ_PHYCR: case ConfigStep::READ_CR3: case ConfigStep::READ_CR2:
      _operation.phase = OperationPhase::PREFLIGHT; break;
    case ConfigStep::VERIFY_ANAR: case ConfigStep::VERIFY_BMCR: case ConfigStep::VERIFY_CLEAR: case ConfigStep::FIBER_VERIFY:
    case ConfigStep::VERIFY_CR1: case ConfigStep::VERIFY_PHYCR: case ConfigStep::VERIFY_CR3: case ConfigStep::VERIFY_CR2:
      _operation.phase = OperationPhase::VERIFY; break;
    case ConfigStep::WAIT_BASE: case ConfigStep::READ_BASE: case ConfigStep::WAIT_PAGE:
    case ConfigStep::READ_PAGE: case ConfigStep::WAIT_COMPLETE:
      _operation.phase = OperationPhase::WAIT; break;
    case ConfigStep::APPLY_BMCR: _operation.phase = OperationPhase::COMMAND; break;
    case ConfigStep::FIBER_APPLY: case ConfigStep::APPLY_ANAR: case ConfigStep::LOAD_PAGE: case ConfigStep::CLEAR_NP:
    case ConfigStep::APPLY_CR1: case ConfigStep::APPLY_PHYCR: case ConfigStep::APPLY_CR3: case ConfigStep::APPLY_CR2:
      _operation.phase = OperationPhase::RESTORE; break;
  }
}

MdioBatch DP8382x::_configurationBatch() const noexcept {
  // Every RMW is one terminal controller transaction; no selector/read word
  // survives a batch. Table 8-23 reserves 14/12/9 and prohibits local RF13.
  if (isDp83822(_config.variant) && (_configStep == ConfigStep::DRAIN || _configStep == ConfigStep::WAIT_BASE ||
      _configStep == ConfigStep::WAIT_PAGE || _configStep == ConfigStep::WAIT_COMPLETE)) {
    // Tables 8-7/16. ANER clears the PHYSTS page indication and BMSR clears
    // the remote fault indication. Capture the mirror before either source.
    auto batch = readRegister(cmd::REG_PHYSTS);
    batch.frameCount = 2;
    const uint8_t source = _configStep == ConfigStep::WAIT_COMPLETE ? cmd::REG_BMSR : uint8_t{cmd::REG_ANER};
    batch.frames[1] = {FrameKind::READ, source, 0, 0, NO_READ_INDEX};
    return batch;
  }
  switch (_configStep) {
    case ConfigStep::FIBER_APPLY: case ConfigStep::FIBER_VERIFY:
      return _fiberSettingsBatch(_fiberRow, _configStep == ConfigStep::FIBER_APPLY);
    case ConfigStep::DRAIN: case ConfigStep::WAIT_BASE: case ConfigStep::WAIT_PAGE: return readRegister(cmd::REG_ANER);
    case ConfigStep::READ_ANAR: case ConfigStep::VERIFY_ANAR: case ConfigStep::VERIFY_CLEAR: return readRegister(cmd::REG_ANAR);
    case ConfigStep::READ_BMCR: case ConfigStep::VERIFY_BMCR: return readRegister(cmd::REG_BMCR);
    case ConfigStep::READ_CR1: case ConfigStep::VERIFY_CR1: return readRegister(cmd::REG_CR1);
    case ConfigStep::READ_PHYCR: case ConfigStep::VERIFY_PHYCR: return readRegister(cmd::REG_PHYCR);
    case ConfigStep::READ_CR3: case ConfigStep::VERIFY_CR3: return readRegister(cmd::REG_CR3);
    case ConfigStep::READ_CR2: case ConfigStep::VERIFY_CR2: return readRegister(cmd::REG_CR2);
    case ConfigStep::APPLY_CR1:
      return updateRegister(cmd::REG_CR1, static_cast<uint16_t>(~cr1Mask(_config.variant)), cr1Word(_configurationTarget()));
    case ConfigStep::APPLY_PHYCR:
      return updateRegister(cmd::REG_PHYCR, static_cast<uint16_t>(~routingMask(_configurationTarget())), routingWord(_configurationTarget()));
    case ConfigStep::APPLY_CR3:
      return updateRegister(cmd::REG_CR3, static_cast<uint16_t>(~MIRROR_MASK), swapWord(_configurationTarget().crossover));
    case ConfigStep::APPLY_CR2: {
      auto batch = updateRegister(cmd::REG_CR2, static_cast<uint16_t>(~cr2Mask(_config.variant)),
                                  cr2Word(_config.variant, _configurationTarget()));
      if (isDp83822(_config.variant)) { batch.frames[1].requiredMask = 0x4000; }
      return batch;
    }
    case ConfigStep::APPLY_ANAR:
      return updateRegister(cmd::REG_ANAR, ANAR_PRESERVE, static_cast<uint16_t>(advertisementWord(_configurationTarget()) |
          (_result.nextPage.requested ? cmd::MASK_ANAR_NEXT_PAGE : 0U)));
    case ConfigStep::APPLY_BMCR:
      // Activate only after all coupled controls. Forced mode neutralizes both
      // commands; AN alone requests restart. Neither branch touches VOD.
      return activateProfile(_configurationTarget(), _softwarePowerWord());
    case ConfigStep::READ_BASE: return readRegister(cmd::REG_ALNPAR);
    case ConfigStep::READ_PAGE: return readRegister(cmd::REG_ANLNPTR);
    case ConfigStep::WAIT_COMPLETE: return readRegister(cmd::REG_BMSR);
    case ConfigStep::CLEAR_NP: return updateRegister(cmd::REG_ANAR, ANAR_PRESERVE, advertisementWord(_configurationTarget()));
    case ConfigStep::LOAD_PAGE: {
      const auto count = _configureOptions.nextPages.pageCount;
      const NextPage page = _pageIndex < count ? _configureOptions.nextPages.pages[_pageIndex] : NextPage{1, true, false};
      const bool more = _pageIndex + 1U < count;
      // Table 8-26: hardware controls toggle 11; bit 14 is read-only reserved.
      return updateRegister(cmd::REG_ANNPTR, ANNPTR_PRESERVE, static_cast<uint16_t>(page.data |
          (page.message ? cmd::MASK_ANNPTR_MESSAGE : 0U) |
          (page.acknowledge2 ? cmd::MASK_ANNPTR_ACK2 : 0U) | (more ? cmd::MASK_ANNPTR_NEXT_PAGE : 0U)));
    }
  }
  return {};
}

void DP8382x::_retainPageEvidence(const MdioBatch& batch, const BatchResult& receipt,
                                 uint8_t completed, bool clockValid, uint64_t upper) noexcept {
  if (!_configuring || !_result.nextPage.requested || _operation.state != OperationState::RUNNING) { return; }
  auto& next = _result.nextPage;
  for (uint8_t i = 0; i < batch.frameCount; ++i) {
    if (batch.frames[i].kind != FrameKind::READ) { continue; }
    const auto address = batch.frames[i].registerAddress;
    const auto& frame = receipt.frames[i];
    if (i >= completed) {
      if ((address == cmd::REG_ANER || (_pageEventPending &&
          (address == cmd::REG_ALNPAR || address == cmd::REG_ANLNPTR))) &&
          (frame.attempted || frame.effectPossible || frame.completed || frame.valueValid ||
           _transport.violation != TransportViolation::NONE)) {
        next.pagePayloadMissing = true;
      }
      continue;
    }
    if (address == cmd::REG_ANER && (_configStep == ConfigStep::WAIT_BASE || _configStep == ConfigStep::WAIT_PAGE) &&
        (frame.value & cmd::MASK_ANER_PAGE) != 0U && !_pageEventPending) {
      _pageEventPending = true;
      _pageEventRaw = frame.value;
      next.pagePayloadMissing = true;
      if (_configStep == ConfigStep::WAIT_BASE) { next.baseReceived = true; }
      else if (next.receivedPages < MAX_NEXT_PAGES) { next.pages[next.receivedPages++] = {}; }
    }
    if (address == cmd::REG_ALNPAR && _configStep == ConfigStep::READ_BASE && _pageEventPending) {
      next.basePage = frame.value;
      next.basePageValid = true;
      next.pagePayloadMissing = false;
    }
    if (address == cmd::REG_ANLNPTR && _configStep == ConfigStep::READ_PAGE && _pageEventPending && next.receivedPages != 0U) {
      auto& page = next.pages[next.receivedPages - 1U];
      page.raw = frame.value;
      page.valid = true;
      page.observedAtUs = upper;
      page.timeValid = clockValid;
      next.pagePayloadMissing = false;
    }
  }
}

void DP8382x::_observeConfiguration() noexcept {
  if (_startingLoopback() || _operation.kind == OperationKind::COMPLIANCE_START) { return; }
  // Called only after the complete stable readback pass. Decode hardware,
  // never copy intent over a valid mismatch. A forced request did not acquire
  // ANAR, so an unexpectedly enabled AN mode cannot form a complete AN tuple.
  LinkSettings observed;
  observed.mode = (_settings.rawBmcr & cmd::MASK_BMCR_AN_ENABLE) != 0U ? LinkMode::AUTONEGOTIATED : LinkMode::FORCED;
  if (observed.mode == LinkMode::AUTONEGOTIATED) {
    if (_configurationTarget().mode == LinkMode::FORCED || (_settings.rawAnar & cmd::MASK_ANAR_SELECTOR) != 1U) {
      // Without a fresh IEEE-selector advertisement, retain any older tuple
      // and timestamp as history; raw current words still diagnose the mismatch.
      _settings.observedStale = true;
      return;
    }
    observed.advertisement.technologyMask = static_cast<uint8_t>((_settings.rawAnar & cmd::MASK_ANAR_TECHNOLOGY) >> 5U);
    observed.advertisement.symmetricPause = (_settings.rawAnar & cmd::MASK_ANAR_SYMMETRIC_PAUSE) != 0U;
    observed.advertisement.asymmetricPause = (_settings.rawAnar & cmd::MASK_ANAR_ASYM_PAUSE) != 0U;
    observed.advertisement.remoteFault = isDp83822(_config.variant) && (_settings.rawAnar & cmd::MASK_ANAR_REMOTE_FAULT) != 0U;
  } else {
    observed.forced.speed = (_settings.rawBmcr & cmd::MASK_BMCR_SPEED) != 0U ? LinkSpeed::MBPS_100 : LinkSpeed::MBPS_10;
    observed.forced.duplex = (_settings.rawBmcr & cmd::MASK_BMCR_DUPLEX) != 0U ? Duplex::FULL : Duplex::HALF;
  }
  _settings.crossoverApplicable = _config.medium == Medium::COPPER;
  if (!_settings.crossoverApplicable) {
    observed.crossover.robust = false;
    auto& fx = observed.fiber;
    if (_settings.fiberValidMask & 1U) {
      fx.sdPolarityOwned = true;
      fx.sdActiveLow = (_settings.rawFiber[0] & 1U) != 0U;
    }
    if (_settings.fiberValidMask & 2U) {
      fx.faultOwned = true;
      fx.forceLink = (_settings.rawFiber[1] & 0x2000U) != 0U;
      fx.disableFefGeneration = (_settings.rawFiber[1] & 0x0040U) != 0U;
      fx.disableFefDetection = (_settings.rawFiber[1] & 0x0020U) != 0U;
    }
    if (_settings.fiberValidMask & 4U) {
      fx.driveOwned = true;
      fx.driveCode = static_cast<uint8_t>((_settings.rawFiber[2] >> 8U) & 15U);
    }
  } else {
    observed.crossover.robust = (_settings.rawCr1 & cmd::MASK_CR1_ROBUST_MDIX) != 0U;
    if (isDp83822(_config.variant)) {
      observed.crossover.fast = (_settings.rawCr1 & 0x0040U) != 0U;
      observed.fastAutoNegotiation = (_settings.rawCr1 & 0x0010U) != 0U;
      observed.fastAutoNegotiationCode = static_cast<uint8_t>((_settings.rawCr1 >> 2U) & 3U);
      observed.fastParallelDetect = (_settings.rawCr2 & 0x0040U) != 0U;
    }
    observed.crossover.pairSelection = (_settings.rawPhycr & cmd::MASK_PHYCR_AUTO_MDIX) != 0U ? PairSelection::AUTOMATIC :
        ((_settings.rawPhycr & cmd::MASK_PHYCR_FORCE_MDIX) != 0U ? PairSelection::MDIX : PairSelection::MDI);
    observed.crossover.swapPair = (_settings.rawCr3 & cmd::MASK_CR3_PAIR_SWAP) != 0U;
    observed.crossover.swapPolarity = (_settings.rawCr3 & cmd::MASK_CR3_POLARITY_SWAP) != 0U;
    observed.extendedFullDuplex = (_settings.rawCr2 & cmd::MASK_CR2_EXTENDED_DUPLEX) != 0U;
  }
  _settings.observed = observed;
  _settings.observedValid = true;
  _settings.observedStale = false;
  _settings.observedAtUs = _lastTimeUs + _config.transport.bounds.clockLagUs;
  _settings.timeValid = true;
}

// Compare the verified profile at batch entry or the part of a running
// configuration that has already passed its own readback.
void DP8382x::_retainIndependentSettings(uint16_t address, uint16_t value) noexcept {
  const bool checking = _configuring && _operation.state == OperationState::RUNNING;
  const auto& target = checking ? _configurationTarget() : _settings.desired;
  const auto compare = [&](uint16_t& previous, uint16_t mask, ConfigStep readback) {
    // The copper verification steps run in declaration order. Earlier
    // snapshots can legitimately differ from a pending profile or override.
    if (checking && _configStep <= readback) { return; }
    const auto expected = static_cast<uint16_t>(previous & mask);
    const bool changed = (value & mask) != expected;
    if (changed || address != cmd::REG_BMCR) { previous = value; }
    if (!changed) { return; }
    const ConfigurationMismatch mismatch{true, false, 0, address, mask, expected, value};
    if (_operation.state == OperationState::RUNNING && !_result.mismatch.valid) { _result.mismatch = mismatch; }
    if (_pinsWorking && !_pinResult.mismatch.valid) { _pinResult.mismatch = mismatch; }
    _settings.trust = ConfigurationTrust::DIRTY;
    _settings.observedStale = true;
    _invalidateLink();
  };
  if (address == cmd::REG_BMCR && _settings.bmcrValid) {
    compare(_settings.rawBmcr, BMCR_VERIFY, ConfigStep::VERIFY_BMCR);
  } else if (address == cmd::REG_CR1 && _config.medium == Medium::COPPER && _settings.cr1Valid) {
    compare(_settings.rawCr1, cr1Mask(_config.variant), ConfigStep::VERIFY_CR1);
  } else if (address == cmd::REG_CR2 && _config.medium == Medium::COPPER && _settings.cr2Valid) {
    compare(_settings.rawCr2, cr2Mask(_config.variant), ConfigStep::VERIFY_CR2);
  } else if (address == cmd::REG_ANAR && _config.medium == Medium::COPPER && _settings.anarValid &&
             _settings.desiredValid && target.mode == LinkMode::AUTONEGOTIATED) {
    // The owner has just cleared NP and will verify that new image next.
    if (checking && _configStep == ConfigStep::VERIFY_CLEAR) { return; }
    compare(_settings.rawAnar, ANAR_VERIFY, ConfigStep::VERIFY_ANAR);
  } else if (address == cmd::REG_PHYCR && _config.medium == Medium::COPPER &&
             _settings.phycrValid && _settings.desiredValid) {
    compare(_settings.rawPhycr, routingMask(target), ConfigStep::VERIFY_PHYCR);
  }
}

// Only the operation that owns this mode check may attach it to a result.
void DP8382x::_retainOwnedMode(uint16_t value, ConfigurationMismatch* mismatch) noexcept {
  _settings.rawBmcr = value; _settings.bmcrValid = true;
  if (!_settings.desiredValid) { return; }
  const auto expected = modeWord(_settings.desired);
  if ((value & BMCR_VERIFY) == expected) { return; }
  _settings.trust = ConfigurationTrust::DIRTY; _settings.observedStale = true;
  if (mismatch && !mismatch->valid) { *mismatch = {true, false, 0, cmd::REG_BMCR, BMCR_VERIFY, expected, value}; }
}

Status DP8382x::_advanceConfiguration(Status status, bool called, const MdioBatch& batch) noexcept {
  const auto completedStep = _configStep;
  const auto& receipt = _transport.lastBatch;
  const uint8_t sample = batch.frames[0].registerAddress == cmd::REG_PHYSTS ? 1U : 0U;
  const uint16_t value = receipt.frames[sample].value;
  const bool readValid = called && _result.failingBatch.completedFrames > sample;
  // A completed page load remains evidence if release or the deadline fails.
  if (called && _configStep == ConfigStep::LOAD_PAGE && _result.failingBatch.completedFrames == 2U) {
    ++_result.nextPage.transmittedPages;
  }
  if (called && _configStep == ConfigStep::APPLY_ANAR && _result.nextPage.requested &&
      (receipt.frames[1].attempted || receipt.frames[1].effectPossible || receipt.frames[1].completed ||
       receipt.frames[1].valueValid || _transport.violation != TransportViolation::NONE)) {
    _result.nextPage.npMayRemainSet = true;
  }
  // Preserve each independently returned word and the first mismatch even if
  // release, the next read, or the post-callback deadline check subsequently fails.
  if (readValid) {
    if (_configStep == ConfigStep::READ_ANAR) { _result.savedAnar = value; _result.savedAnarValid = true; }
    if (_configStep == ConfigStep::READ_BMCR) { _result.savedBmcr = value; _result.savedBmcrValid = true; }
    if (_configStep == ConfigStep::READ_CR1) { _result.savedCr1 = value; _result.savedCr1Valid = true; }
    if (_configStep == ConfigStep::READ_PHYCR) { _result.savedPhycr = value; _result.savedPhycrValid = true; }
    if (_configStep == ConfigStep::READ_CR3) { _result.savedCr3 = value; _result.savedCr3Valid = true; }
    if (_configStep == ConfigStep::READ_CR2) { _result.savedCr2 = value; _result.savedCr2Valid = true; }
    const auto compare = [&](uint16_t address, uint16_t mask, uint16_t expected,
                             uint16_t& observed, bool& valid) noexcept {
      observed = value;
      valid = true;
      if ((value & mask) != expected && !_result.mismatch.valid) {
        _result.mismatch = {true, false, 0, address, mask, expected, value};
      }
    };
    if (_configStep == ConfigStep::VERIFY_CR1) {
      compare(cmd::REG_CR1, cr1Mask(_config.variant), cr1Word(_configurationTarget()), _settings.rawCr1, _settings.cr1Valid);
    }
    if (_configStep == ConfigStep::VERIFY_PHYCR) {
      compare(cmd::REG_PHYCR, routingMask(_configurationTarget()), routingWord(_configurationTarget()), _settings.rawPhycr, _settings.phycrValid);
    }
    if (_configStep == ConfigStep::VERIFY_CR3) {
      compare(cmd::REG_CR3, MIRROR_MASK, swapWord(_configurationTarget().crossover), _settings.rawCr3, _settings.cr3Valid);
    }
    if (_configStep == ConfigStep::VERIFY_CR2) {
      const bool fiber = _config.medium == Medium::FIBER;
      compare(cmd::REG_CR2, fiber ? 0x4000 : cr2Mask(_config.variant), fiber ? 0x4000 : cr2Word(_config.variant, _configurationTarget()),
              _settings.rawCr2, _settings.cr2Valid);
    }
    if (_configStep == ConfigStep::VERIFY_ANAR || _configStep == ConfigStep::VERIFY_CLEAR) {
      _settings.rawAnar = value;
      _settings.anarValid = true;
      const uint16_t expected = static_cast<uint16_t>(advertisementWord(_configurationTarget()) |
          ((_configStep == ConfigStep::VERIFY_ANAR && _result.nextPage.requested) ? cmd::MASK_ANAR_NEXT_PAGE : 0U));
      if ((value & ANAR_VERIFY) != expected && !_result.mismatch.valid) {
        _result.mismatch = {true, false, 0, cmd::REG_ANAR, ANAR_VERIFY, expected, value};
      }
    }
    if (_configStep == ConfigStep::VERIFY_BMCR) {
      _settings.rawBmcr = value;
      _settings.bmcrValid = true;
      if ((value & cmd::MASK_BMCR_RESET) == 0U &&
          (value & BMCR_VERIFY) != modeWord(_configurationTarget()) && !_result.mismatch.valid) {
        _result.mismatch = {true, false, 0, cmd::REG_BMCR, BMCR_VERIFY, modeWord(_configurationTarget()), value};
      }
    }
  }
  if (_configStep == ConfigStep::FIBER_VERIFY && called && _result.failingBatch.completedFrames >= 4U) {
    const auto row = detail::fiberRow(_configurationTarget().fiber, _fiberRow);
    const auto word = receipt.frames[3].value;
    _settings.rawFiber[_fiberRow] = word;
    _settings.fiberValidMask |= static_cast<uint8_t>(1U << _fiberRow);
    if ((word & row.mask) != row.value && !_result.mismatch.valid) {
      _result.mismatch = {true, true, 31, row.address, row.mask, row.value, word};
    }
  }
  if (!status.ok()) { return _finishOperation(status); }
  if (isDp83822(_config.variant) && readValid && batch.frames[0].registerAddress == cmd::REG_CR2 &&
      ((value & 0x4000U) != 0U) != (_config.medium == Medium::FIBER)) {
    return _finishOperation(invalidSettings("CR2 disagrees with selected medium"));
  }
  // Shared retention already invalidated identity/configuration. Stop before
  // advancing or re-establishing trust, including a reset consumed by the RMW
  // read whose following write may already have taken effect in this batch.
  if (readValid && batch.frames[0].registerAddress == cmd::REG_CR3 &&
      _operation.kind == OperationKind::CONFIGURE && _identity.stale) {
    return _finishOperation(Status::Error(Err::INVALID_CONFIG, "Port mirror lost, the PHY needs a new initialization",
                                          static_cast<int32_t>(ConfigDetail::DEVICE_INVALIDATED)));
  }
  if (readValid && batch.frames[0].registerAddress == cmd::REG_BMCR &&
      (value & cmd::MASK_BMCR_RESET) != 0U) {
    return _finishOperation(_operation.kind == OperationKind::VERIFY ?
        configBusy(BusyDetail::OPERATION_ACTIVE) : Status::Error(Err::INVALID_CONFIG,
            "Reset invalidated configuration", static_cast<int32_t>(ConfigDetail::DEVICE_INVALIDATED)));
  }
  // DP83826 must keep robust crossover while leaving forced mode. On
  // DP83825I the selected robust value may be applied in either link mode.
  const bool deferRobustDisable = _part->forcedRequiresRobust && !_configurationTarget().crossover.robust;
  switch (_configStep) {
    case ConfigStep::DRAIN: _setConfigStep(ConfigStep::READ_ANAR); break;
    case ConfigStep::READ_ANAR: _setConfigStep(ConfigStep::READ_BMCR); break;
    case ConfigStep::READ_BMCR:
      if (_config.variant == Variant::DP83825I && _config.rmiiClock == RmiiClock::LEADER_25MHZ &&
          !_config.clockLossApproved && (value & 0x0400U) != 0U) {
        return _finishOperation(invalidSettings("Leader isolation needs clock-loss approval"));
      }
      if (!_power.desiredValid && (value & cmd::MASK_BMCR_POWER_DOWN) != 0U) {
        return _finishOperation(Status::Error(Err::INVALID_CONFIG,
            "Power-down prevents active profile application", static_cast<int32_t>(ConfigDetail::POWER_STATE)));
      }
      _setConfigStep(_config.medium == Medium::FIBER ? ConfigStep::READ_CR2 : ConfigStep::READ_CR1);
      break;
    case ConfigStep::READ_CR1: _setConfigStep(ConfigStep::READ_PHYCR); break;
    case ConfigStep::READ_PHYCR: _setConfigStep(ConfigStep::READ_CR3); break;
    case ConfigStep::READ_CR3: _setConfigStep(ConfigStep::READ_CR2); break;
    case ConfigStep::READ_CR2:
      if (_config.medium == Medium::FIBER) { _fiberRow = 0; _nextFiberRow(true); break; }
      // A previous forced profile requires robust routing until AN is enabled.
      // Defer disabling it regardless of the saved hardware image's trust.
      _setConfigStep(!deferRobustDisable ? ConfigStep::APPLY_CR1 : ConfigStep::APPLY_PHYCR); break;
    case ConfigStep::APPLY_CR1:
      _setConfigStep(!deferRobustDisable ? ConfigStep::APPLY_PHYCR : ConfigStep::VERIFY_ANAR); break;
    case ConfigStep::APPLY_PHYCR: _setConfigStep(ConfigStep::APPLY_CR3); break;
    case ConfigStep::APPLY_CR3: _setConfigStep(ConfigStep::APPLY_CR2); break;
    case ConfigStep::APPLY_CR2:
      _setConfigStep(_configurationTarget().mode == LinkMode::AUTONEGOTIATED ? ConfigStep::APPLY_ANAR : ConfigStep::APPLY_BMCR); break;
    case ConfigStep::APPLY_ANAR:
      _result.nextPage.npMayRemainSet = _result.nextPage.requested;
      _setConfigStep(ConfigStep::APPLY_BMCR); break;
    case ConfigStep::FIBER_APPLY: case ConfigStep::FIBER_VERIFY: {
      const bool write = _configStep == ConfigStep::FIBER_APPLY;
      ++_fiberRow;
      _nextFiberRow(write);
      break;
    }
    case ConfigStep::APPLY_BMCR:
      if (_config.medium == Medium::FIBER) { _setConfigStep(ConfigStep::VERIFY_CR2); break; }
      _setConfigStep(_configurationTarget().mode == LinkMode::FORCED ? ConfigStep::VERIFY_CR1 :
          (!deferRobustDisable ? ConfigStep::VERIFY_ANAR : ConfigStep::APPLY_CR1)); break;
    case ConfigStep::VERIFY_ANAR: _setConfigStep(ConfigStep::VERIFY_CR1); break;
    case ConfigStep::VERIFY_CR1: _setConfigStep(ConfigStep::VERIFY_PHYCR); break;
    case ConfigStep::VERIFY_PHYCR: _setConfigStep(ConfigStep::VERIFY_CR3); break;
    case ConfigStep::VERIFY_CR3: _setConfigStep(ConfigStep::VERIFY_CR2); break;
    case ConfigStep::VERIFY_CR2:
      if (_config.medium == Medium::FIBER) { _fiberRow = 0; _nextFiberRow(false); }
      else { _setConfigStep(ConfigStep::VERIFY_BMCR); }
      break;
    case ConfigStep::VERIFY_BMCR:
      _observeConfiguration();
      if (_result.mismatch.valid) {
        _settings.lastVerificationStatus = mismatchStatus();
        return _finishOperation(mismatchStatus(), !_settings.observedStale);
      }
      if (_operation.kind == OperationKind::VERIFY) { break; }
      if (_configurationTarget().mode == LinkMode::AUTONEGOTIATED) {
        if (_softwarePowerWord()==0U && (value & cmd::MASK_BMCR_AN_RESTART) != 0U) { return _waitOperation(); }
      }
      if (_result.nextPage.requested) { _setConfigStep(ConfigStep::WAIT_BASE); break; }
      if (_configureOptions.waitForCompletion) { _setConfigStep(ConfigStep::WAIT_COMPLETE); break; }
      break;
    case ConfigStep::WAIT_BASE:
      if (!_pageEventPending) { return _waitOperation(); }
      _setConfigStep(ConfigStep::READ_BASE); break;
    case ConfigStep::READ_BASE:
      _pageEventPending = false;
      _partnerToggle = (value & cmd::MASK_ANNPTR_TOGGLE) != 0U;
      if ((_pageEventRaw & BASE_CAPABILITIES) != BASE_CAPABILITIES || (value & cmd::MASK_ANAR_NEXT_PAGE) == 0U) {
        _result.nextPage.partnerRefused = true;
        _setConfigStep(ConfigStep::WAIT_COMPLETE);
      } else { _setConfigStep(ConfigStep::LOAD_PAGE); }
      break;
    case ConfigStep::LOAD_PAGE:
      _localMore = _pageIndex + 1U < _configureOptions.nextPages.pageCount;
      _setConfigStep(ConfigStep::WAIT_PAGE); break;
    case ConfigStep::WAIT_PAGE:
      if (!_pageEventPending) { return _waitOperation(); }
      _setConfigStep(ConfigStep::READ_PAGE); break;
    case ConfigStep::READ_PAGE: {
      _pageEventPending = false;
      const bool toggle = (value & cmd::MASK_ANNPTR_TOGGLE) != 0U;
      const bool duplicate = toggle == _partnerToggle;
      if (duplicate) {
        if (_result.nextPage.duplicatePages != std::numeric_limits<uint32_t>::max()) { ++_result.nextPage.duplicatePages; }
      } else {
        _partnerToggle = toggle;
        _partnerMore = (value & cmd::MASK_ANAR_NEXT_PAGE) != 0U;
        if (!_localMore && !_partnerMore) {
          _setConfigStep(ConfigStep::WAIT_COMPLETE);
          break;
        }
        if (_localMore) { ++_pageIndex; }
        else { _pageIndex = _configureOptions.nextPages.pageCount; }
      }
      if (_result.nextPage.receivedPages >= _configureOptions.nextPages.maxPartnerPages) {
        return _finishOperation(configTimeout(TimeoutDetail::FRAME_BUDGET));
      }
      _setConfigStep(duplicate ? ConfigStep::WAIT_PAGE : ConfigStep::LOAD_PAGE);
      break;
    }
    case ConfigStep::WAIT_COMPLETE:
      if ((value & cmd::MASK_BMSR_AN_COMPLETE) == 0U) { return _waitOperation(); }
      _result.negotiationComplete = true;
      _result.nextPage.complete = _result.nextPage.requested && !_result.nextPage.partnerRefused;
      if (_result.nextPage.requested) { _setConfigStep(ConfigStep::CLEAR_NP); break; }
      break;
    case ConfigStep::CLEAR_NP: _setConfigStep(ConfigStep::VERIFY_CLEAR); break;
    case ConfigStep::VERIFY_CLEAR:
      _observeConfiguration();
      if (_result.mismatch.valid) {
        _settings.lastVerificationStatus = mismatchStatus();
        return _finishOperation(mismatchStatus(), !_settings.observedStale);
      }
      _result.nextPage.npMayRemainSet = false;
      break;
  }
  const bool finished = (completedStep == ConfigStep::VERIFY_BMCR && !_result.nextPage.requested &&
                         !_configureOptions.waitForCompletion && (_operation.kind == OperationKind::VERIFY || _configurationTarget().mode == LinkMode::FORCED ||
                         (value & cmd::MASK_BMCR_AN_RESTART) == 0U)) ||
      (completedStep == ConfigStep::WAIT_COMPLETE && !_result.nextPage.requested && (value & cmd::MASK_BMSR_AN_COMPLETE) != 0U) ||
      (completedStep == ConfigStep::VERIFY_CLEAR && batch.frames[0].registerAddress == cmd::REG_ANAR &&
       batch.frameCount == 1U && !_result.nextPage.npMayRemainSet);
  if (!finished) { return _operation.status; }
  if (_operation.kind == OperationKind::COMPLIANCE_START) {
    _configuring = false;
    _beginComplianceActivation();
    return _operation.status;
  }
  if (_startingLoopback()) {
    _configuring = false;
    _beginLoopbackActivation();
    return _operation.status;
  }
  _settings.trust = ConfigurationTrust::VERIFIED;
  _profileCheckedThisPass = _config.medium == Medium::COPPER;
  _mirrorProved = _config.medium == Medium::COPPER;
  _provedMirror = swapWord(_settings.desired.crossover);
  _settings.lastVerificationStatus = Status::Ok();
  _result.persistentRestored = true;
  if (_operation.kind != OperationKind::VERIFY) { _initialized = true; }
  _configuring = false;
  return _finishOperation(Status::Ok());
}

} // namespace DP8382x
