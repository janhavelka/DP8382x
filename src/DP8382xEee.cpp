/// @file DP8382xEee.cpp
/// @brief Exact EEE recipe, explicit policy and bounded source-implied observations.
#include <DP8382x/DP8382x.h>
#include <DP8382x/CommandTable.h>

#include <cstddef>

namespace DP8382x {
namespace {
struct RecipeWord { uint16_t address; uint16_t value; };
// SNLS647I 8.3.3.1. Row 1 uses the shared HARD primitive, row 2 MMD 7.60;
// the middle opaque words authorize this sequence only, never generic writes.
constexpr RecipeWord RECIPE[] = {
  {0x001F,0x8000},{0x003C,0x0002},{0x04D1,0x008B},{0x04D3,0x4F12},
  {0x04DF,0x0180},{0x033E,0xA681},{0x033F,0x0003},{0x0123,0x0800},
  {0x031B,0x8848},{0x0466,0xFE00},{0x04CF,0x261D},{0x0416,0x1F30},
  {0x04F5,0x2864},{0x04E0,0xFFF2},{0x031F,0xFE36},{0x0308,0x0000},
  {0x04F4,0x0800},{0x0000,0x3300}
};
// SNLS783A 8.3.3.1, pp. 27-28. The repeated 04F5 and final 0466
// after the direct BMCR restart are ordered silicon requirements.
constexpr RecipeWord A_RECIPE[] = {
  {0x001F,0x8000},{0x003C,0x0002},{0x04D1,0x008B},{0x04DF,0x0180},
  {0x033E,0xA681},{0x033F,0x0003},{0x04F5,0x2864},{0x04E0,0xFFF2},
  {0x031F,0xFE36},{0x0308,0x0000},{0x04F4,0x0800},{0x0123,0x0800},
  {0x0126,0x5D23},{0x0132,0x0183},{0x04D4,0x3322},{0x04CF,0x261D},
  {0x0310,0x76E1},{0x0416,0x1830},{0x0311,0x01FC},{0x0313,0x06E3},
  {0x033A,0x579B},{0x033C,0xEC00},{0x0317,0x1000},{0x031B,0x8848},
  {0x04F5,0x2864},{0x0000,0x3300},{0x0466,0xFD00}
};
// SNLS638C tables 6-5..6-7. The three recipes share the first ten
// addresses and last two indirect writes. Only table 6-5 uses 0404=0.
// The extra offsets are authorized solely by these ordered table rows.
constexpr RecipeWord MODE_PREFIX[] = {
  {0x0416,0x1F30},{0x040D,0x000D},{0x0429,0x0200},{0x030B,0x0BC0},
  {0x030C,0x0011},{0x033C,0x0001},{0x0311,0x0000},{0x0313,0x06E3},
  {0x033A,0x579C},{0x0404,0x0080}
};
constexpr RecipeWord MODE_EEE[] = {
  {0x0130,0x4750},{0x0123,0x0800},{0x030F,0x0400},{0x04D4,0x6633},
  {0x04D5,0x027F},{0x04D6,0x01B0},{0x04D7,0x01B0},{0x031F,0xFC36},
  {0x031C,0x1103},{0x0101,0x0882},{0x010A,0x2010},{0x04CE,0x00FF},
  {0x04CD,0xA5A5},{0x0308,0x0982},{0x04CF,0x231D},{0x04D0,0x0F8F},
  {0x033E,0x861E},{0x04D1,0x00C2},{0x04D2,0x215B}
};
constexpr RecipeWord MODE_END[] = {{0x033D,0x8110},{0x031B,0x0048},{0x001F,0x4000}};

RecipeWord modeRow(FunctionalMode mode, std::size_t index) noexcept {
  if (index < std::size(MODE_PREFIX)) {
    auto row = MODE_PREFIX[index];
    if (row.address == 0x0404 && mode == FunctionalMode::POWER_OPTIMIZED) { row.value = 0; }
    return row;
  }
  index -= std::size(MODE_PREFIX);
  if (mode == FunctionalMode::EXTENDED_REACH_EEE) {
    if (index < std::size(MODE_EEE)) { return MODE_EEE[index]; }
    index -= std::size(MODE_EEE);
  }
  return MODE_END[index];
}
// SNLS505H tables 8-34/132 assign different selector codes to the same pad.
uint16_t p22TxErControl(Dp83822TxErPin pin) noexcept {
  if (pin == Dp83822TxErPin::INT_PWRDN) return 0x4020;
  if (pin == Dp83822TxErPin::COL) return 0x4040;
  if (pin == Dp83822TxErPin::NONE_ALTERNATE) return 0x0060;
  return 0;
}
bool p22TxErConnected(Dp83822TxErPin pin) noexcept {
  return pin == Dp83822TxErPin::COL || pin == Dp83822TxErPin::INT_PWRDN;
}
uint16_t p22TxErPtp(Dp83822TxErPin pin) noexcept {
  if (pin == Dp83822TxErPin::INT_PWRDN) return 0x0200;
  if (pin == Dp83822TxErPin::COL) return 0x0300;
  return 0;
}
Status eeeConfig(const char* message) noexcept {
  return Status::Error(Err::INVALID_CONFIG,message,static_cast<int32_t>(ConfigDetail::SOURCE_GATE));
}
Status eeeBusy(BusyDetail detail) noexcept {
  return Status::Error(Err::BUSY,"EEE owner unavailable",static_cast<int32_t>(detail));
}
Status eeeTimeout(TimeoutDetail detail) noexcept {
  return Status::Error(Err::OPERATION_TIMEOUT,"EEE allowance exhausted",static_cast<int32_t>(detail));
}
// A negotiated session owns only TX LPI. DP83825I force bits must stay
// clear unless this driver has taken them for a bilateral session.
uint16_t lpiPolicyMask(Variant variant, bool forceOwned) noexcept {
  if (variant!=Variant::DP83825I) { return 0x0009; }
  return forceOwned ? 0x000F : 0x600F;
}
MdioBatch directRead(uint8_t address) noexcept {
  MdioBatch batch; batch.frameCount=1;
  batch.frames[0]={FrameKind::READ,address,0,0,NO_READ_INDEX}; return batch;
}
bool readComplete(const MdioBatch& batch,const BatchResult& result) noexcept {
  for (uint8_t i=0;i<batch.frameCount;++i) {
    const auto& f=result.frames[i];
    if (!f.attempted || !f.completed || f.valueValid!=(batch.frames[i].kind==FrameKind::READ)) { return false; }
  }
  return true;
}
} // namespace

Status DP8382x::_validateFunctionalMode(const InitializeOptions& options) const noexcept {
  if (options.functionalMode > FunctionalMode::EXTENDED_REACH_EEE) {
    return Status::Error(Err::INVALID_PARAM,"Invalid functional mode",static_cast<int32_t>(ParamDetail::ENUM_VALUE));
  }
  if (options.rxClock>PcsRxClock::STOPPABLE) {
    return Status::Error(Err::INVALID_PARAM,"Invalid PCS RX clock",static_cast<int32_t>(ParamDetail::ENUM_VALUE));
  }
  if (isDp83822(_config.variant) && options.rxClock!=PcsRxClock::RETAIN && _config.medium!=Medium::COPPER) {
    return _dp83822FeatureGate();
  }
  if (options.rxClock!=PcsRxClock::RETAIN || (options.reset==ResetKind::EEE_PCS && !isDp83822(_config.variant))) {
    if (_config.variant!=Variant::DP83825I && !isDp83822(_config.variant)) { return _unsupportedFeature(); }
    if (!_config.clockLossApproved &&
        ((options.rxClock==PcsRxClock::STOPPABLE && _rmiiClockRole()==RmiiClock::LEADER_25MHZ) ||
         (options.reset==ResetKind::EEE_PCS && _config.rmiiClock==RmiiClock::LEADER_25MHZ))) {
      return eeeConfig("PCS reset or stoppable leader clock needs board clock-loss approval");
    }
  }
  const auto desired = options.functionalMode == FunctionalMode::RETAIN ? _functionalMode.desired : options.functionalMode;
  if (desired == FunctionalMode::RETAIN) { return Status::Ok(); }
  if (_config.variant != Variant::DP83825I) { return _unsupportedFeature(); }
  // Scripts have no documented inverse. Re-establish the reset baseline before
  // selecting another mode or recovering an interrupted pass. On a retained,
  // known mode, NONE verifies without a reset or a table replay.
  if (options.reset != ResetKind::HARD && (options.functionalMode != FunctionalMode::RETAIN ||
      !_functionalMode.established || (options.reset != ResetKind::NONE && options.reset != ResetKind::EEE_PCS))) {
    return eeeConfig("DP83825I mode selection or recovery needs a HARD reset baseline");
  }
  if (options.reset == ResetKind::HARD && _config.rmiiClock == RmiiClock::LEADER_25MHZ && !_config.clockLossApproved) {
    return eeeConfig("DP83825I leader mode reset requires clock-loss approval");
  }
  if (_analog.desiredValid && _dspModeConflict(desired,_analog.desired)) {
    return eeeConfig("Functional mode would overwrite an owned DSP word");
  }
  if (desired != FunctionalMode::DEFAULT && _analog.desiredValid && (_analog.desired.amplitudeOwned || _analog.desired.vodOwned)) {
    return eeeConfig("Functional mode and amplitude policy both own 030B/030C");
  }
  if (desired == FunctionalMode::EXTENDED_REACH_EEE) {
    EeeSettings settings;
    settings.enabled = settings.maintenanceAdmitted = true;
    return _validateEee(settings);
  }
  return Status::Ok();
}

Status DP8382x::_admitFunctionalMode(const IoBudget& budget,uint64_t raw) const noexcept {
  if (isDp83822(_config.variant)) {
    if (!_eeeWorking || _eeeStep!=EeeStep::SET_ADVERTISEMENT) return Status::Ok();
    // Before changing any policy word reserve both masked writes and both
    // readbacks. An explicitly owned MAC route needs two more of each.
    const uint32_t groups=_eee.desired.txErPinOwned ? 4U : 2U;
    const auto& bounds=_config.transport.bounds;
    const uint64_t cost=groups*(uint64_t{9}*bounds.frameUs+uint64_t{2}*bounds.fixedUs)+bounds.clockLagUs;
    if (budget.maxFrames<groups*9U) return eeeTimeout(TimeoutDetail::FRAME_BUDGET);
    if (raw>=budget.deadlineUs || cost>=budget.deadlineUs-raw) return eeeTimeout(TimeoutDetail::BOUND_ADMISSION);
    return Status::Ok();
  }
  if (_featureProcedureActive() || _configuring || _initStep!=InitStep::COMMAND ||
      _result.reset!=ResetKind::HARD || _functionalMode.desired==FunctionalMode::RETAIN) { return Status::Ok(); }
  // Reserve HARD, first clear poll, exact script and both post-command
  // identity/SOR/RCSR passes, then include the required link and feature replay.
  // Additional hardware polls consume the remaining aggregate allowance.
  const bool eee=_functionalMode.desired==FunctionalMode::EXTENDED_REACH_EEE;
  const uint32_t rows=_functionalMode.desired==FunctionalMode::DEFAULT ? 0U : eee ? 32U : 13U;
  uint32_t frames=9, callbacks=5;
  uint64_t wait=_commandWaitUs();
  if (rows) {
    frames+=4*(rows-1)+1+1+7;
    callbacks+=rows+1+3;
    wait+=_operationBudget.pollIntervalUs;
  }
  if (eee && _eeeControl()!=2) { frames+=5; ++callbacks; } // Optional table 7-92 RX controls.
  if (eee) { frames+=12; callbacks+=3; } // Advertisement write/read and 04D1 read.
  if (_settings.desiredValid) {
    const bool an = _settings.desired.mode == LinkMode::AUTONEGOTIATED;
    frames += an ? 24U : 20U;
    callbacks += an ? 18U : 15U;
  }
  if (_eee.rxClock != PcsRxClock::RETAIN) { frames += 9U; callbacks += 2U; }
  if (_eee.desiredValid) {
    frames += _eee.desired.enabled ? 8U : 4U;
    callbacks += _eee.desired.enabled ? 2U : 1U;
  }
  _addOwnedReplayCost(frames, callbacks);
  if (_loopRestoreTail) { frames += 9U; callbacks += 6U; }
  if (_bistRestoreTail && _bistSavedIpgValid) { frames += 2U; callbacks += 2U; }
  if (_bistRestoreTail && _bistSavedPacketValid) { frames += 3U; callbacks += 2U; }
  if (_cableRestoreTail) { frames += 57U; callbacks += 14U; }
  const auto& bounds=_config.transport.bounds;
  const uint64_t floor=uint64_t{frames}*bounds.frameUs+uint64_t{callbacks}*bounds.fixedUs+
                       uint64_t{4}*bounds.clockLagUs+wait;
  if (budget.maxFrames<frames || raw>=budget.deadlineUs || floor>=budget.deadlineUs-raw) {
    return eeeTimeout(TimeoutDetail::BOUND_ADMISSION);
  }
  return Status::Ok();
}

bool DP8382x::_beginPcsPass(InitStep step) noexcept {
  if (_config.variant==Variant::DP83825I && step==InitStep::COMMAND && _result.reset==ResetKind::EEE_PCS && !_pcsResetChecked) {
    _setEeeStep(EeeStep::PCS_CHECK);
    return true;
  }
  if (isDp83822(_config.variant) && step==InitStep::APPLY && _eee.desiredValid && !_modeAppliedThisPass) {
    // Program local advertisement and verify all controls before replaying AN.
    _modeAppliedThisPass = true;
    _eeeResumeInit = true;
    _setEeeStep(_eee.desired.enabled ? EeeStep::CAPABILITY :
                _eee.desired.txErPinOwned ? EeeStep::P22_READ_PTP_ROUTING : EeeStep::SET_ADVERTISEMENT);
    return true;
  }
  if (step==InitStep::APPLY && _result.reset==ResetKind::EEE_PCS && _result.commandAccepted &&
      _eee.desiredValid && _eee.desired.enabled && !_modeAppliedThisPass) {
    // MMD7 advertisement reset independently of vendor 04D1/table state.
    // Reapply advertisement before the common AN profile issues BMCR[9].
    _modeAppliedThisPass=true; _eeeResumeInit=true;
    _setEeeStep(EeeStep::SET_ADVERTISEMENT);
    return true;
  }
  if ((step==InitStep::APPLY || step==InitStep::VERIFY) && _eee.rxClock!=PcsRxClock::RETAIN && !_pcsClockChecked) {
    _setEeeStep(step==InitStep::VERIFY ? EeeStep::PCS_VERIFY : EeeStep::PCS_CLOCK);
    return true;
  }
  return false;
}

bool DP8382x::_beginFunctionalModePass() noexcept {
  if (!_modeAppliedThisPass) {
    _functionalMode = {_functionalMode.desired};
    if (_functionalMode.desired != FunctionalMode::DEFAULT) {
      _eeeRow = 0;
      _setEeeStep(EeeStep::MODE_WRITE);
      return true;
    }
    _modeAppliedThisPass = true;
  }
  if (!_functionalMode.established) {
    // The common initializer has now re-read identity, SOR1 and RCSR after
    // HARD (default mode) or after the final table restart (all other modes).
    _functionalMode.established = true;
    if (_functionalMode.desired == FunctionalMode::EXTENDED_REACH_EEE) {
      _eeeOpaqueValid = _eeeResumeInit = true;
      _setEeeStep(EeeStep::SET_ADVERTISEMENT);
      return true;
    }
  }
  return false;
}

MdioBatch DP8382x::_functionalModeBatch() const noexcept {
  if (_eeeStep == EeeStep::MODE_WAIT) { return directRead(0x1F); }
  const auto row = modeRow(_functionalMode.desired, _eeeRow);
  if (row.address != 0x1F) { return _mmdBatch(row.address, FrameKind::WRITE, row.value); }
  auto batch = directRead(0x1F);
  batch.frames[0] = {FrameKind::WRITE,0x1F,row.value,0,NO_READ_INDEX};
  return batch;
}

Status DP8382x::_advanceFunctionalMode(Status status,bool called,const MdioBatch& batch) noexcept {
  if (_eeeStep == EeeStep::MODE_WAIT) {
    if (!status.ok()) { return _finishOperation(status); }
    const auto control = _transport.lastBatch.frames[0].value;
    if ((control & 0x8000U) != 0) {
      return _finishOperation(eeeConfig("Unexpected HARD reset while waiting for mode restart"));
    }
    if ((control & 0x4000U) != 0) { return _waitOperation(); }
    _functionalMode.restartCleared = true;
    _modeAppliedThisPass = true;
    _setInitStep(InitStep::REIDENTIFY);
    return _operation.status;
  }
  const bool restart = batch.frames[0].registerAddress == 0x1F;
  if (called) {
    const auto& target = _transport.lastBatch.frames[batch.frameCount - 1U];
    const bool complete = _result.failingBatch.completedFrames == batch.frameCount;
    const bool possible = target.effectPossible || target.completed || target.valueValid ||
                          _transport.violation != TransportViolation::NONE;
    if (complete) { ++_functionalMode.completedWrites; }
    _functionalMode.nextWritePossible = !complete && possible;
    _result.mutationAttempted |= target.attempted;
    _result.mutationCompleted |= complete;
    _result.mutationPossible |= possible;
    if (restart && (target.attempted || possible)) {
      _eee.recipeRestartAttempted = target.attempted;
      _eee.recipeRestartAccepted = complete;
      _eee.recipeRestartPossible = possible;
      _invalidateResetEvidence(false);
    }
  }
  if (!status.ok()) { return _finishOperation(status); }
  if (restart) {
    _setEeeStep(EeeStep::MODE_WAIT);
    _operation.phase = OperationPhase::WAIT;
    return _waitOperation();
  }
  ++_eeeRow;
  return _operation.status;
}

Status DP8382x::takeResult(OperationToken token, OperationResult& result, FunctionalModeSnapshot& mode) noexcept {
  OperationResultOutputs outputs;
  outputs.functionalMode = &mode;
  return takeResult(token, result, outputs);
}

Status DP8382x::_validateEee(const EeeSettings& settings) const noexcept {
  const bool p22 = isDp83822(_config.variant);
  if (!p22 && (settings.txErPinOwned || settings.txErPin != Dp83822TxErPin::NONE)) return _unsupportedFeature();
  if (p22) {
    if (_config.medium != Medium::COPPER) return _dp83822FeatureGate();
    if (settings.txErPin > Dp83822TxErPin::NONE_ALTERNATE) {
      return Status::Error(Err::INVALID_PARAM, "Invalid DP83822 TX_ER pin", static_cast<int32_t>(ParamDetail::ENUM_VALUE));
    }
    if (settings.enabled && settings.bypassBit0) return eeeConfig("Enabled EEE requires EEECFG3[0] set");
    if ((settings.txErPin != Dp83822TxErPin::NONE && !settings.txErPinOwned) || (p22TxErConnected(settings.txErPin) && !settings.enabled)) {
      return eeeConfig("TX_ER requires an enabled EEE policy and released MAC pin");
    }
    if (_eee.desiredValid && _eee.desired.txErPinOwned && p22TxErConnected(_eee.desired.txErPin) &&
        !settings.txErPinOwned) return eeeConfig("Explicitly release the active TX_ER route");
    if (settings.txErPin == Dp83822TxErPin::INT_PWRDN &&
        (_sfdUses(Dp83822SfdPin::INT_PWRDN) || _interrupts.desiredValid ||
         (_wake.desiredValid && _wake.desired.route==WakeRoute::INTERRUPT))) {
      return eeeConfig("TX_ER conflicts with the owned INT/PWDN_N route");
    }
    if (settings.txErPin == Dp83822TxErPin::COL &&
        (_sfdUses(Dp83822SfdPin::COL) || (_pins.desiredValid && _pins.desired.pins[2].function!=PinFunction::UNOWNED) ||
         (_interface.desiredValid && (_interface.desired.gpioClock[1]!=Dp83822ClockSource::UNOWNED ||
                                      _interface.desired.collisionFullDuplex)) ||
         (_wake.desiredValid && _wake.desired.route==WakeRoute::LED2) ||
         (_config.interface==MacInterface::MII &&
          (_settings.desired.advertisement.technologyMask & (LINK_10_HALF | LINK_100_HALF))))) {
      return eeeConfig("TX_ER conflicts with an owned COL pad or half-duplex collision indication");
    }
  }
  if (settings.disableNextPageReception || !settings.shutdownRxDuringQuiet) {
    if (_config.variant != Variant::DP83825I && !p22) { return _unsupportedFeature(); }
    if (!p22 && !settings.enabled) { return eeeConfig("EEE RX policy needs the enabled exact-part recipe"); }
  }
  if (settings.enabled && _interface.desiredValid &&
      ((!p22 && _config.variant!=Variant::DP83825I && _interface.desired.clockOutput!=ClockOutput::UNOWNED) ||
       (_interface.desired.isolationOwned && _interface.desired.isolate))) {
    return eeeConfig("EEE conflicts with explicit interface clock or isolation ownership");
  }
  if (settings.advertisement!=0U && settings.advertisement!=2U) {
    return Status::Error(Err::INVALID_PARAM,"EEE advertisement is zero or 100BASE-TX",static_cast<int32_t>(ParamDetail::VALUE_WIDTH));
  }
  if (!p22 && _config.variant!=Variant::DP83825I && settings.enabled && _pins.desiredValid &&
      (_pins.desired.pins[1].function!=PinFunction::UNOWNED || _pins.desired.led1ClockOverride)) {
    return eeeConfig("EEE clock recipe conflicts with owned LED1 pin controls");
  }
  if (!p22 && _config.variant!=Variant::DP83825I && settings.enabled && _wake.desiredValid && _wake.desired.route == WakeRoute::LED1) {
    return eeeConfig("EEE clock recipe conflicts with owned LED1 wake route");
  }
  if (!settings.maintenanceAdmitted) { return eeeConfig("EEE reset maintenance not admitted"); }
  if (!settings.enabled) { return Status::Ok(); }
  if (!_settings.desiredValid || _settings.desired.mode!=LinkMode::AUTONEGOTIATED) {
    return eeeConfig("EEE requires an owned autonegotiated profile");
  }
  const auto link=validateLinkSettings(_config.variant, _config.medium, _config.portMirror, _settings.desired); if (!link.ok()) { return link; }
  if (!p22 && _config.interface!=MacInterface::MII && _config.interface!=MacInterface::RMII) {
    return eeeConfig("EEE interface has not been admitted");
  }
  if (_power.desiredValid && (_power.desired.request!=PowerRequest::NORMAL ||
      _power.desired.disablePll || _power.desired.activeSleep || _power.desired.passiveSleep)) {
    return eeeConfig("EEE and explicit low-power policy cannot share this recipe");
  }
  if (!p22 && _config.variant!=Variant::DP83825I && _interrupts.desiredValid && _interrupts.desired.pin!=InterruptPin::INTR_PWRDN) {
    return eeeConfig("EEE clock recipe conflicts with owned LED interrupt route");
  }
  return Status::Ok();
}

Status DP8382x::startConfigureEee(const EeeSettings& settings,const OperationBudget& budget,OperationToken& token) noexcept {
  if (settings.advertisement!=0U && settings.advertisement!=2U) {
    return Status::Error(Err::INVALID_PARAM,"EEE advertisement is zero or two",static_cast<int32_t>(ParamDetail::VALUE_WIDTH));
  }
  if (budget.pollIntervalUs==0U || budget.maxStalledPolls==0U) {
    return Status::Error(Err::INVALID_PARAM,"Invalid EEE budget",static_cast<int32_t>(ParamDetail::BUDGET_RANGE));
  }
  if (!_bound) { return Status::Error(Err::NOT_BOUND,"No transport binding"); }
  if (_active || _polling || _operation.state==OperationState::RUNNING) { return eeeBusy(BusyDetail::OPERATION_ACTIVE); }
  if (_operation.state==OperationState::RESULT_PENDING) { return eeeBusy(BusyDetail::RESULT_PENDING); }
  if (_transport.clockInvalid) {
    return Status::Error(Err::INVALID_CONFIG,"Clock contract failed",static_cast<int32_t>(ConfigDetail::CLOCK_CONTRACT));
  }
  if (_operation.cleanupOwed || _operation.temporaryMayBeActive) { return eeeBusy(BusyDetail::CLEANUP_REQUIRED); }
  if (!_initialized || !capabilities().valid) { return Status::Error(Err::NOT_INITIALIZED,"Initialize before EEE configuration"); }
  const auto valid=_validateEee(settings); if (!valid.ok()) { return valid; }
  if (!_otherControlsVerified(OperationKind::EEE_CONFIGURE)) { return eeeConfig("Verify other owned controls first"); }
  if (budget.io.maxFrames==0U) { return eeeTimeout(TimeoutDetail::FRAME_BUDGET); }
  if (budget.io.deadlineUs==0U) { return eeeTimeout(TimeoutDetail::DEADLINE); }
  if (isDp83822(_config.variant)) {
    const auto board = _dp83822CopperReady(); if (!board.ok()) return board;
    _beginOperation(OperationKind::EEE_CONFIGURE,budget);
    _eee.desired=settings;
    _eee.desiredValid=_eeeTailPending=true;
    _eee.trust=ConfigurationTrust::DIRTY;
    _eee.stale=true;
    _eee.negotiatedValid=false;
    _setInitStep(InitStep::IDENTIFY);
    token=_operation.token;
    return _operation.status;
  }
  if (_config.variant == Variant::DP83825I) {
    if (settings.enabled && (settings.advertisement != 2 || settings.bypassBit0 || settings.bypassBit3)) {
      return eeeConfig("DP83825I table 6-7 requires advertisement and bypass bits clear");
    }
    const auto mode = settings.enabled ? FunctionalMode::EXTENDED_REACH_EEE : FunctionalMode::DEFAULT;
    const auto admission = startInitialize({ResetKind::HARD,mode}, budget, token);
    if (admission.inProgress()) {
      _operation.kind = _result.kind = OperationKind::EEE_CONFIGURE;
      _eee.desired = settings;
      _eee.desiredValid = _eeeTailPending = true;
    }
    return admission;
  }
  _beginOperation(OperationKind::EEE_CONFIGURE,budget);
  _eee.desired=settings; _eee.desiredValid=true; _eee.trust=ConfigurationTrust::DIRTY;
  _eee.stale=true; _eee.negotiatedValid=false;
  _result.reset=ResetKind::HARD; _result.commandRequired=true;
  _eeeRecipePending=settings.enabled; _eeeCapabilityChecked=false;
  _eeeTailPending=true; _eeeOpaqueValid=false;
  _setInitStep(InitStep::IDENTIFY);
  token=_operation.token; return _operation.status;
}

uint16_t DP8382x::_eeeControl() const noexcept {
  if (isDp83822(_config.variant)) {
    return static_cast<uint16_t>((_eee.desired.bypassBit3 ? 0U : 8U) |
        (_eee.desired.disableNextPageReception ? 4U : 0U) |
        (_eee.desired.shutdownRxDuringQuiet ? 2U : 0U) | (_eee.desired.enabled ? 1U : 0U));
  }
  if (_config.variant == Variant::DP83825I) {
    // Sections 6.3.3.2/6.3.4 govern bits 0/3. Table 7-92 gives
    // independent RX quiet shutdown (1) and next-page reception disable (2).
    return static_cast<uint16_t>((_eee.desired.shutdownRxDuringQuiet?2U:0U) |
                                 (_eee.desired.disableNextPageReception?4U:0U));
  }
  // SNLS647I section 8.3.3.2: one disables bypass. The bounded LPI
  // session owns bit 12, which forces TX LPI.
  return static_cast<uint16_t>((_eee.desired.bypassBit0?0U:1U)|(_eee.desired.bypassBit3?0U:8U));
}
void DP8382x::_setEeeStep(EeeStep step) noexcept {
  _pinsWorking=false; _interfaceWorking=false; _qualityWorking=false;
  _wakeWorking=false;
  _eeeWorking=true; _powerWorking=_interruptWorking=_cableWorking=_bistWorking=_loopWorking=_configuring=false;
  if (step==EeeStep::P22_SET_PTP_PIN || step==EeeStep::P22_VERIFY_PTP_PIN) _eee.txErPtpValid=false;
  if (step==EeeStep::P22_SET_TX_ER || step==EeeStep::P22_VERIFY_TX_ER) _eee.txErControlValid=false;
  _eeeStep=step; _operation.nextPollValid=false;
  _operation.phase=step==EeeStep::P22_SET_PTP_PIN || step==EeeStep::P22_SET_TX_ER || step==EeeStep::PCS_CLOCK || step==EeeStep::MODE_WRITE || step==EeeStep::RECIPE || step==EeeStep::SET_ADVERTISEMENT || step==EeeStep::SET_CONTROL ?
      OperationPhase::RESTORE : OperationPhase::VERIFY;
}
MdioBatch DP8382x::_eeeBatch() const noexcept {
  switch (_eeeStep) {
    case EeeStep::P22_READ_PTP_ROUTING: return _mmdBatch(0x003E,FrameKind::READ,0);
    case EeeStep::P22_READ_COL_CONTROL: return directRead(0x11);
    case EeeStep::P22_READ_MUX:
      return _eee.desired.txErPin==Dp83822TxErPin::INT_PWRDN ?
          directRead(0x11) : _mmdBatch(0x0463,FrameKind::READ,0);
    case EeeStep::P22_VERIFY_PTP_PIN: return _mmdBatch(0x003F,FrameKind::READ,0);
    case EeeStep::P22_VERIFY_TX_ER: return _mmdBatch(0x04D0,FrameKind::READ,0);
    case EeeStep::P22_SET_PTP_PIN: case EeeStep::P22_SET_TX_ER: {
      const bool ptp=_eeeStep==EeeStep::P22_SET_PTP_PIN;
      auto batch=_mmdBatch(ptp ? 0x003F : 0x04D0,FrameKind::READ,0);
      batch.frameCount=5;
      const auto pin=_eee.desired.txErPin;
      const auto value=ptp ? p22TxErPtp(pin) : p22TxErControl(pin);
      batch.frames[4]={FrameKind::WRITE,0x0E,value,static_cast<uint16_t>(ptp ? 0xFCFF : 0xBF9F),3};
      return batch;
    }
    case EeeStep::PCS_CHECK: case EeeStep::PCS_VERIFY: return _mmdBatch(0,FrameKind::READ,0,3);
    case EeeStep::PCS_CLOCK: {
      auto batch=_mmdBatch(0,FrameKind::READ,0,3);
      batch.frameCount=5;
      const uint16_t expected=_eee.rxClock==PcsRxClock::STOPPABLE ? 0x0400 : 0;
      batch.frames[4]={FrameKind::WRITE,0x0E,expected,static_cast<uint16_t>(isDp83822(_config.variant) ? 0x7BFF : 0),3};
      batch.frames[4].requiredMask=0x8000; // Never write a clock control during PCS reset.
      return batch;
    }
    case EeeStep::MODE_WRITE: case EeeStep::MODE_WAIT: return _functionalModeBatch();
    case EeeStep::CAPABILITY: return _mmdBatch(0x0014,FrameKind::READ,0,3);
    case EeeStep::RECIPE: {
      const auto& row=isA(_config.variant)?A_RECIPE[_eeeRow]:RECIPE[_eeeRow];
      if (row.address==0U) {
        auto batch=directRead(0); batch.frames[0]={FrameKind::WRITE,0,row.value,0,NO_READ_INDEX}; return batch;
      }
      return _mmdBatch(row.address,FrameKind::WRITE,row.value,_eeeRow==1U?7:31);
    }
    case EeeStep::ADVERTISEMENT_CHECK: case EeeStep::VERIFY_ADVERTISEMENT:
      return _mmdBatch(0x003C,FrameKind::READ,0,7);
    case EeeStep::SET_ADVERTISEMENT:
      if (isDp83822(_config.variant)) {
        auto batch=_mmdBatch(0x003C,FrameKind::READ,0,7);
        batch.frameCount=5;
        batch.frames[4]={FrameKind::WRITE,0x0E,static_cast<uint16_t>(_eee.desired.enabled ? _eee.desired.advertisement : 0),0xFFFD,3};
        return batch;
      }
      return _mmdBatch(0x003C,FrameKind::WRITE,_eee.desired.advertisement,7);
    case EeeStep::SET_CONTROL: {
      auto batch=_mmdBatch(0x04D1,FrameKind::READ,0);
      batch.frameCount=5;
      if (isDp83822(_config.variant)) {
        batch.frames[4]={FrameKind::WRITE,0x0E,_eeeControl(),0xFFF0,3};
        return batch;
      }
      if (_config.variant == Variant::DP83825I) {
        // Modify only the two named RX policies after the complete table 6-7
        // script and its restart. Under this lock require no foreign TX/force
        // session and both bypass controls in their documented enabled state.
        batch.frames[4]={FrameKind::WRITE,0x0E,_eeeControl(),0xFFF9,3};
        batch.frames[4].requiredMask=0x7009;
        return batch;
      }
      // Only 0/3/12 have exact-part field authority; bit 1 remains opaque.
      batch.frames[4]={FrameKind::WRITE,0x0E,_eeeControl(),0xEFF6,3};
      return batch;
    }
    case EeeStep::VERIFY_CONTROL: return _mmdBatch(0x04D1,FrameKind::READ,0);
  }
  return {};
}
Status DP8382x::_advanceEee(Status status,bool called,const MdioBatch& batch) noexcept {
  if (_eeeStep == EeeStep::MODE_WRITE || _eeeStep == EeeStep::MODE_WAIT) {
    return _advanceFunctionalMode(status,called,batch);
  }
  const auto last=static_cast<uint8_t>(batch.frameCount-1U);
  const bool complete=called && _result.failingBatch.completedFrames==batch.frameCount;
  if (called && batch.frames[last].kind==FrameKind::WRITE) {
    const auto& target=_transport.lastBatch.frames[last];
    if (_eeeStep==EeeStep::RECIPE && batch.frames[last].registerAddress==0U) {
      _eee.recipeRestartAttempted=target.attempted;
      _eee.recipeRestartAccepted=complete;
      _eee.recipeRestartPossible=complete || target.effectPossible || target.valueValid ||
                                 _transport.violation!=TransportViolation::NONE;
    }
    _result.mutationAttempted|=target.attempted;
    _result.mutationCompleted|=complete;
    _result.mutationPossible|=target.completed || target.effectPossible || target.valueValid || _transport.violation!=TransportViolation::NONE;
    if (_eeeStep==EeeStep::PCS_CLOCK && _result.failingBatch.completedFrames>=4U) {
      _eee.pcsControl=_transport.lastBatch.frames[3].value; _eee.pcsControlValid=true;
    }
    if (_eeeStep==EeeStep::SET_CONTROL && _result.failingBatch.completedFrames>=4U) {
      _eee.control=_transport.lastBatch.frames[3].value; _eee.controlValid=true;
    }
  }
  const bool p22=isDp83822(_config.variant);
  if (complete && batch.frames[last].kind==FrameKind::READ) {
    const auto word=_transport.lastBatch.frames[last].value;
    uint16_t mask=0,expected=0,address=0; uint8_t devad=0;
    if (_eeeStep==EeeStep::P22_READ_MUX) {
      // Changing the input while an output owns the pad creates contention.
      const bool intr=_eee.desired.txErPin==Dp83822TxErPin::INT_PWRDN;
      mask=intr ? 1 : 7; address=intr ? 0x11 : 0x0463; devad=intr ? 0 : 31;
    } else if (_eeeStep==EeeStep::P22_READ_COL_CONTROL) {
      mask=0x0010; address=0x11; // Full-duplex COL output competes with the MAC TX_ER driver.
    } else if (_eeeStep==EeeStep::P22_READ_PTP_ROUTING && p22TxErConnected(_eee.desired.txErPin)) {
      const uint16_t code=_eee.desired.txErPin==Dp83822TxErPin::COL ? 5 : 6;
      if ((word&7U)==code || ((word>>4U)&7U)==code) {
        _result.mismatch={true,true,31,0x003E,0x0077,0,word};
        _eee.trust=ConfigurationTrust::DIRTY;
      }
    } else if (_eeeStep==EeeStep::P22_VERIFY_PTP_PIN) {
      _eee.txErPtp=word; _eee.txErPtpValid=true;
      mask=0x0300; expected=p22TxErPtp(_eee.desired.txErPin); address=0x003F; devad=31;
    } else if (_eeeStep==EeeStep::P22_VERIFY_TX_ER) {
      _eee.txErControl=word; _eee.txErControlValid=true;
      mask=0x4060; expected=p22TxErControl(_eee.desired.txErPin); address=0x04D0; devad=31;
    } else if (_eeeStep==EeeStep::PCS_CHECK || _eeeStep==EeeStep::PCS_VERIFY) {
      _eee.pcsControl=word; _eee.pcsControlValid=true;
      mask=_eeeStep==EeeStep::PCS_CHECK ? 0x8000 : 0x8400;
      expected=_eeeStep==EeeStep::PCS_VERIFY && _eee.rxClock==PcsRxClock::STOPPABLE ? 0x0400 : 0;
      address=0; devad=3;
    } else if (_eeeStep==EeeStep::CAPABILITY) {
      _eee.capability=word; _eee.capabilityValid=true;
      mask=0xFFFF; expected=2; address=0x0014; devad=3;
    } else if (_eeeStep==EeeStep::ADVERTISEMENT_CHECK || _eeeStep==EeeStep::VERIFY_ADVERTISEMENT) {
      _eee.advertisement=word; _eee.advertisementValid=true;
      mask=_eeeStep==EeeStep::ADVERTISEMENT_CHECK?0xFFFF:0x0002;
      expected=_eeeStep==EeeStep::ADVERTISEMENT_CHECK?2:(_eee.desired.enabled?_eee.desired.advertisement:0);
      address=0x003C; devad=7;
    } else if (_eeeStep==EeeStep::VERIFY_CONTROL) {
      _eee.control=word; _eee.controlValid=true;
      mask=p22 ? 0x000F : _config.variant == Variant::DP83825I ? 0x700F : 0x1009; expected=_eeeControl(); address=0x04D1; devad=31;
    }
    if (mask!=0U && (word&mask)!=expected && !_result.mismatch.valid) {
      _result.mismatch={true,devad!=0,devad,address,mask,expected,word};
      _eee.trust=ConfigurationTrust::DIRTY;
    }
  }
  if (!status.ok()) { return _finishOperation(status); }
  if (_result.mismatch.valid) { return _finishOperation(Status::Error(Err::CONFIG_MISMATCH,"EEE source check/readback mismatch")); }
  switch (_eeeStep) {
    case EeeStep::PCS_CHECK:
      _pcsResetChecked=true; _eeeWorking=false; _setInitStep(InitStep::COMMAND); break;
    case EeeStep::PCS_CLOCK: _setEeeStep(EeeStep::PCS_VERIFY); break;
    case EeeStep::PCS_VERIFY:
      _pcsClockChecked=true; _eeeWorking=false;
      _setInitStep(_operation.kind==OperationKind::VERIFY ? InitStep::VERIFY : InitStep::APPLY);
      break;
    case EeeStep::MODE_WRITE: case EeeStep::MODE_WAIT: break; // Dispatched before generic EEE evidence.
    case EeeStep::P22_READ_PTP_ROUTING:
      _setEeeStep(p22TxErConnected(_eee.desired.txErPin) ? EeeStep::P22_READ_MUX : EeeStep::SET_ADVERTISEMENT);
      break;
    case EeeStep::P22_READ_MUX:
      _setEeeStep(_eee.desired.txErPin==Dp83822TxErPin::COL ? EeeStep::P22_READ_COL_CONTROL : EeeStep::SET_ADVERTISEMENT);
      break;
    case EeeStep::P22_READ_COL_CONTROL: _setEeeStep(EeeStep::SET_ADVERTISEMENT); break;
    case EeeStep::P22_SET_PTP_PIN: _setEeeStep(EeeStep::P22_SET_TX_ER); break;
    case EeeStep::P22_SET_TX_ER: _setEeeStep(EeeStep::VERIFY_ADVERTISEMENT); break;
    case EeeStep::P22_VERIFY_PTP_PIN: _setEeeStep(EeeStep::P22_VERIFY_TX_ER); break;
    case EeeStep::CAPABILITY:
      if (p22) {
        _setEeeStep(_eee.desired.txErPinOwned ? EeeStep::P22_READ_PTP_ROUTING : EeeStep::SET_ADVERTISEMENT);
        break;
      }
      _eeeCapabilityChecked=true; _eeeWorking=false; _setInitStep(InitStep::COMMAND); break;
    case EeeStep::RECIPE:
      if (_eeeRow==1U) { _setEeeStep(EeeStep::ADVERTISEMENT_CHECK); }
      else if (++_eeeRow<(isA(_config.variant)?std::size(A_RECIPE):std::size(RECIPE))) { _setEeeStep(EeeStep::RECIPE); }
      else {
        _eeeRecipePending=false; _eeeOpaqueValid=true; _eeeResumeInit=true;
        _setEeeStep(EeeStep::SET_ADVERTISEMENT);
      }
      break;
    case EeeStep::ADVERTISEMENT_CHECK:
      _eeeRow=2; _setEeeStep(EeeStep::RECIPE); break;
    case EeeStep::SET_ADVERTISEMENT:
      _setEeeStep(_config.variant == Variant::DP83825I && _eeeControl()==2 ? EeeStep::VERIFY_ADVERTISEMENT : EeeStep::SET_CONTROL);
      break;
    case EeeStep::SET_CONTROL:
      _setEeeStep(p22 && _eee.desired.txErPinOwned ? EeeStep::P22_SET_PTP_PIN : EeeStep::VERIFY_ADVERTISEMENT);
      break;
    case EeeStep::VERIFY_ADVERTISEMENT:
      if (p22 || _eee.desired.enabled) { _setEeeStep(EeeStep::VERIFY_CONTROL); break; }
      _eee.trust=ConfigurationTrust::VERIFIED; _result.persistentRestored=true;
      if (_operation.kind!=OperationKind::VERIFY) { _initialized=true; }
      _eeeWorking=false; _eee.lastStatus=Status::Ok();
      return _finishOperation(Status::Ok());
    case EeeStep::VERIFY_CONTROL:
      if (p22 && _eee.desired.txErPinOwned) { _setEeeStep(EeeStep::P22_VERIFY_PTP_PIN); break; }
      [[fallthrough]];
    case EeeStep::P22_VERIFY_TX_ER:
      if (!p22 && !_eeeOpaqueValid) { return _finishOperation(eeeConfig("Opaque EEE state requires reset/reapply")); }
      if (_eeeResumeInit) {
        _eeeResumeInit=false; _eeeWorking=false;
        _setInitStep(InitStep::APPLY); break;
      }
      _eee.trust=ConfigurationTrust::VERIFIED; _result.persistentRestored=true;
      if (_operation.kind!=OperationKind::VERIFY) { _initialized=true; }
      _eeeWorking=false; _eee.lastStatus=Status::Ok();
      return _finishOperation(Status::Ok());
  }
  return _operation.status;
}

Status DP8382x::readEeeStatus(EeeSnapshot& snapshot,const IoBudget& budget) noexcept {
  const bool p22=isDp83822(_config.variant);
  if (p22) { const auto board=_dp83822CopperReady(); if (!board.ok()) return board; }
  if (!_bound) { return Status::Error(Err::NOT_BOUND,"No transport binding"); }
  if (_active || _polling || (_operation.state==OperationState::RUNNING &&
      (_operation.phase==OperationPhase::WAIT || _result.nextPage.requested))) {
    return eeeBusy(BusyDetail::OPERATION_ACTIVE);
  }
  const auto fail=[&](Status status) noexcept {
    _eee.stale=true; _eee.negotiatedValid=false; _eee.lastStatus=status; return status;
  };
  if (_transport.clockInvalid) {
    return fail(Status::Error(Err::INVALID_CONFIG,"Clock contract failed",static_cast<int32_t>(ConfigDetail::CLOCK_CONTRACT)));
  }
  const auto quiet=_checkQuiet(); if (!quiet.ok()) { return quiet; }
  if (!_initialized || !capabilities().valid) { return Status::Error(Err::NOT_INITIALIZED,"Initialize before EEE observation"); }
  if (_stopped) { return fail(eeeBusy(BusyDetail::CONTROLLER_QUARANTINED)); }
  // Four leading and three trailing C22 reads surround six indivisible MMD
  // transactions. Reserve all eight callback bounds before consuming history.
  const uint32_t frames=p22 ? 39U : 31U, callbacks=p22 ? 10U : 8U;
  if (budget.maxFrames<frames) { return fail(eeeTimeout(TimeoutDetail::FRAME_BUDGET)); }
  uint64_t raw=0,upper=0;
  _active=true; const auto clock=_sampleTime(raw,upper); _active=false;
  if (!clock.ok()) { return fail(clock); }
  if (raw>=budget.deadlineUs) { return fail(eeeTimeout(TimeoutDetail::DEADLINE)); }
  const auto& bounds=_config.transport.bounds;
  const uint64_t bound=uint64_t{callbacks}*bounds.fixedUs+uint64_t{frames}*bounds.frameUs;
  if (upper>=budget.deadlineUs || bound>=budget.deadlineUs-upper) { return fail(eeeTimeout(TimeoutDetail::BOUND_ADMISSION)); }
  uint16_t bookends[7]{};
  // SNLS783A table 8-35: capture the PHYSTS fault mirror before BMSR clears it.
  constexpr uint8_t originalOrder[]={0,1,1,0x10,1,0x10,0};
  constexpr uint8_t aOrder[]={0,0x10,1,1,0x10,1,0};
  const bool aPart=p22 || isA(_config.variant) || _config.variant == Variant::DP83825I;
  const auto* direct=aPart?aOrder:originalOrder;
  constexpr uint8_t devads[]={3,3,7,7,3,31,31,31};
  constexpr uint16_t addresses[]={0x0001,0x0014,0x003C,0x003D,0x0016,0x04D1,0x003F,0x04D0};
  uint16_t* words[]={&_eee.status,&_eee.capability,&_eee.advertisement,&_eee.partner,&_eee.wakeErrors,&_eee.control,&_eee.txErPtp,&_eee.txErControl};
  bool* validity[]={&_eee.statusValid,&_eee.capabilityValid,&_eee.advertisementValid,&_eee.partnerValid,&_eee.wakeErrorsValid,&_eee.controlValid,&_eee.txErPtpValid,&_eee.txErControlValid};
  IoBudget remaining=budget;
  _eee.stale=true; _eee.negotiatedValid=false;
  _evidence.lastRequested=evidenceBit(EvidenceSource::EEE_STATUS)|evidenceBit(EvidenceSource::EEE_ERRORS)|
      evidenceBit(EvidenceSource::BMSR)|evidenceBit(EvidenceSource::PHYSTS);
  for (uint8_t phase=0;phase<callbacks;++phase) {
    MdioBatch batch;
    if (phase==0U || phase+1U==callbacks) {
      const uint8_t offset=phase==0U?0:4; batch.frameCount=phase==0U?4:3;
      for (uint8_t i=0;i<batch.frameCount;++i) { batch.frames[i]={FrameKind::READ,direct[offset+i],0,0,NO_READ_INDEX}; }
    } else {
      batch=_mmdBatch(addresses[phase-1U],FrameKind::READ,0,devads[phase-1U]);
      *validity[phase-1U]=false;
    }
    bool called=false; const auto status=_execute(batch,remaining,&called,false,p22 ? Traffic::DP83822_OBSERVATION : Traffic::RAW,32,phase==0U?bound:0U);
    bool resetObserved=false;
    if (called && (phase==0U || phase+1U==callbacks)) {
      for (uint8_t i=0;i<batch.frameCount;++i) {
        const auto& frame=_transport.lastBatch.frames[i];
        if (!frame.attempted || !frame.completed || !frame.valueValid) { break; }
        if (batch.frames[i].registerAddress==0U && (frame.value&0x8000U)!=0U) {
          resetObserved=true; // The collector already invalidated the observed reset domain.
        }
      }
      if (resetObserved && _operation.state==OperationState::RUNNING) {
        _finishOperation(Status::Error(Err::INVALID_CONFIG,"Reset invalidated running operation",
                                      static_cast<int32_t>(ConfigDetail::DEVICE_INVALIDATED)));
      }
    }
    if (called && readComplete(batch,_transport.lastBatch)) {
      if (phase==0U || phase+1U==callbacks) {
        const uint8_t offset=phase==0U?0:4;
        for (uint8_t i=0;i<batch.frameCount;++i) { bookends[offset+i]=_transport.lastBatch.frames[i].value; }
      } else {
        *words[phase-1U]=_transport.lastBatch.frames[3].value; *validity[phase-1U]=true;
        // A valid contradiction survives a later phase or release failure.
        if (_eee.desiredValid && ((phase==3U && (_eee.advertisement&2U)!=
            (_eee.desired.enabled?_eee.desired.advertisement:0U)) ||
            (phase==6U && (_eee.desired.enabled || p22) && (_eee.control&(p22 ? 0x000FU :
             (lpiPolicyMask(_config.variant,_lpiForceOwned) | (_lpiSession ? 0U:0x1000U))))!=_eeeControl()) ||
            (phase==7U && _eee.desired.txErPinOwned && (_eee.txErPtp&0x0300U)!=p22TxErPtp(_eee.desired.txErPin)) ||
            (phase==8U && _eee.desired.txErPinOwned && (_eee.txErControl&0x4060U)!=p22TxErControl(_eee.desired.txErPin)))) {
          _eee.trust=ConfigurationTrust::DIRTY;
        }
      }
    }
    if (!status.ok()) { return fail(status); }
    if (resetObserved) {
      return fail(Status::Error(Err::INVALID_CONFIG,"Reset observed during EEE acquisition",
                                static_cast<int32_t>(ConfigDetail::DEVICE_INVALIDATED)));
    }
    remaining.maxFrames-=batch.frameCount;
  }
  const auto firstBmsr=bookends[aPart?3:2], finalBmsr=bookends[aPart?5:4];
  const auto firstPhysts=bookends[aPart?1:3], finalPhysts=bookends[aPart?4:5];
  if (((bookends[0]^bookends[6])&0xFF00U)!=0U || ((firstBmsr^finalBmsr)&0x0024U)!=0U ||
      ((firstPhysts^finalPhysts)&0x0017U)!=0U ||
      ((finalBmsr&4U)!=0U)!=((finalPhysts&1U)!=0U) ||
      ((finalBmsr&0x20U)!=0U)!=((finalPhysts&0x10U)!=0U)) {
    return fail(eeeBusy(BusyDetail::OBSERVATION_CHANGED));
  }
  const bool active=_operation.temporaryMayBeActive || (_operation.state==OperationState::RUNNING &&
      (_result.mutationAttempted || _result.mutationPossible));
  const bool owned = _eee.desiredValid && _eee.trust==ConfigurationTrust::VERIFIED;
  // With no DP83822 software policy the strap-loaded registers are the only
  // local advertisement evidence. Derive an outcome only on a stable AN link.
  const bool controlsKnown = p22
      ? (!_eee.desiredValid || (owned && (_eee.control&0xFU)==_eeeControl())) && (_eee.control&5U)==1U
      : owned && _eee.desired.enabled && _eeeOpaqueValid && !_eee.desired.disableNextPageReception &&
        (_eee.control&(_config.variant==Variant::DP83825I ? 0x700FU : 0x1009U))==
        (_config.variant==Variant::DP83825I ? _eeeControl() : 9U);
  _eee.negotiatedValid=!active && controlsKnown && (_eee.capability&0xFFFDU)==0U &&
      (bookends[6]&0xDE00U)==0x1000U &&
      (finalBmsr&0x0024U)==0x0024U && (finalPhysts&0x0017U)==0x0015U;
  const bool local=p22 && (_eee.control&8U) ? (_eee.control&1U)!=0U : (_eee.advertisement&2U)!=0U;
  _eee.negotiated=_eee.negotiatedValid && local && (_eee.capability&_eee.partner&2U)!=0U;
  _eee.valid=true; _eee.stale=false; _eee.timeValid=true;
  _eee.observedAtUs=_lastTimeUs+bounds.clockLagUs; _eee.lastStatus=Status::Ok();
  snapshot=_eee; return Status::Ok();
}
Status DP8382x::startLpi(const LpiOptions& options,LpiResult& result,const IoBudget& budget) noexcept {
  return _setLpi(true,options,result,budget);
}
Status DP8382x::stopLpi(LpiResult& result,const IoBudget& budget) noexcept {
  return _setLpi(false,{},result,budget);
}
Status DP8382x::_setLpi(bool enabled,const LpiOptions& options,LpiResult& result,const IoBudget& budget) noexcept {
  if (isDp83822(_config.variant)) { return _dp83822FeatureGate(); }
  if (!_bound) { return Status::Error(Err::NOT_BOUND,"No transport binding"); }
  if (_active || _polling || _operation.state==OperationState::RUNNING) { return eeeBusy(BusyDetail::OPERATION_ACTIVE); }
  if (_operation.state==OperationState::RESULT_PENDING) { return eeeBusy(BusyDetail::RESULT_PENDING); }
  if (_transport.clockInvalid) {
    return Status::Error(Err::INVALID_CONFIG,"Clock contract failed",static_cast<int32_t>(ConfigDetail::CLOCK_CONTRACT));
  }
  if (_stopped) { return eeeBusy(BusyDetail::CONTROLLER_QUARANTINED); }
  const bool p25=_config.variant==Variant::DP83825I;
  if (enabled && options.forceModeCode!=0 && options.forceModeCode!=3) {
    return Status::Error(Err::INVALID_PARAM,"Reserved force EEE code",static_cast<int32_t>(ParamDetail::ENUM_VALUE));
  }
  if (enabled && options.forceModeCode!=0 && !p25) { return _unsupportedFeature(); }
  const bool bilateral=enabled ? options.forceModeCode==3 : _lpiForceOwned;
  if (enabled && bilateral && !options.partnerForceConfirmed) {
    return eeeConfig("Force EEE requires an independently configured partner");
  }
  if (enabled) {
    if (_operation.cleanupOwed || _operation.temporaryMayBeActive) { return eeeBusy(BusyDetail::CLEANUP_REQUIRED); }
    if (!options.macTxQuiesced || !options.maintenanceAdmitted) { return eeeConfig("MAC drain and LPI maintenance must be admitted"); }
    if (!_initialized || !capabilities().valid) { return Status::Error(Err::NOT_INITIALIZED,"Initialize before LPI entry"); }
    if (!_otherControlsVerified(OperationKind::NONE) || !_eeeOpaqueValid || !_eee.desiredValid || !_eee.desired.enabled ||
        _eee.desired.bypassBit0 || _eee.desired.bypassBit3 || !_eee.valid || _eee.stale || !_eee.timeValid ||
        (!bilateral && (!_eee.negotiatedValid || !_eee.negotiated))) { return eeeConfig("Verified negotiated EEE with both bypass controls disabled is required"); }
    // 100M restriction is library policy: section 7.6 supplies timings only at 100M.
    if (!_link.valid || _link.stale || !_link.timeValid || !_link.linkUp || !_link.resolvedModeValid ||
        _link.speed!=LinkSpeed::MBPS_100) { return eeeConfig("Current resolved 100M link is required"); }
    if (_power.observedStale || !_power.timeValid || !_power.bmcrValid || !_power.physcrValid || !_power.biscrValid ||
        _power.state!=PowerState::NORMAL_INDICATED || (_power.rawPhyscr&0xF000U)!=0U ||
        (_power.rawBmcr&0x0800U)!=0U) { return eeeConfig("Current normal power with sleep and PLL policies disabled is required"); }
  } else if (!_lpiSession) { return eeeConfig("No owned forced LPI session"); }
  const auto quiet=_checkQuiet(); if (!quiet.ok()) { return quiet; }
  const uint32_t frameCount=bilateral ? 18U : 9U;
  const uint8_t phases=bilateral ? 4U : 2U;
  if (budget.maxFrames<frameCount) { return eeeTimeout(TimeoutDetail::FRAME_BUDGET); }
  uint64_t raw=0,upper=0;
  _active=true; const auto clock=_sampleTime(raw,upper); _active=false;
  if (!clock.ok()) { return clock; }
  if (raw>=budget.deadlineUs) { return eeeTimeout(TimeoutDetail::DEADLINE); }
  const auto& bounds=_config.transport.bounds;
  const uint64_t bound=uint64_t{phases}*bounds.fixedUs+uint64_t{frameCount}*bounds.frameUs;
  if (upper>=budget.deadlineUs || bound>=budget.deadlineUs-upper) { return eeeTimeout(TimeoutDetail::BOUND_ADMISSION); }

  LpiResult next;
  IoBudget remaining{budget.deadlineUs,frameCount};
  for (uint8_t phase=0;phase<phases;++phase) {
    // Table 7-92: configure bilateral force first, request TX second. Exit
    // in reverse order. A failed entry/exit keeps the independently owned
    // force bit pair until a later stop verifies both clears.
    const bool force=bilateral && (enabled ? phase<2 : phase>=2);
    const bool write=(phase%2)==0;
    const uint16_t mask=force?uint16_t{0x6000}:uint16_t{0x1000};
    const uint16_t expected=enabled?mask:0;
    auto batch=_mmdBatch(0x04D1,FrameKind::READ,0);
    if (write) {
      batch.frameCount=5;
      batch.frames[4]={FrameKind::WRITE,0x0E,expected,static_cast<uint16_t>(~mask),3};
      if (p25 && enabled) {
        // Refuse to claim a foreign mode/old TX request or a changed bypass.
        batch.frames[4].requiredMask=0x700F;
        batch.frames[4].requiredValue=static_cast<uint16_t>(_eeeControl() | (bilateral && !force?0x6000U:0U));
      } else if (force) {
        batch.frames[4].requiredMask=0x1000; // Clear force only after TX request stopped.
      }
    }
    bool called=false;
    _lpiWorking=true;
    // Recheck the remaining mutations and readbacks at guarded callback entry.
    const uint64_t reserve=uint64_t{static_cast<unsigned>(phases-phase)}*bounds.fixedUs+
        uint64_t{remaining.maxFrames}*bounds.frameUs;
    const auto status=_execute(batch,remaining,&called,false,Traffic::RAW,32,reserve);
    _lpiWorking=false;
    next.status=status;
    if (called) {
      ++next.transactions;
      const auto& receipt=_transport.lastBatch;
      next.primary=receipt.status; next.release=receipt.releaseStatus;
      bool completed=true;
      for (uint8_t i=0;i<batch.frameCount;++i) {
        const auto& frame=receipt.frames[i];
        const bool attempted=completed && frame.attempted;
        completed=completed && attempted && frame.completed && frame.valueValid==(batch.frames[i].kind==FrameKind::READ);
        if (attempted) { ++next.attemptedFrames; }
        if (completed) { ++next.completedFrames; }
        if (i==3U && completed) {
          _eee.control=frame.value; _eee.controlValid=true;
          _eee.stale=true; _eee.negotiatedValid=false;
          // Any acquisition can disprove persistent controls. Clearing the
          // temporary request must not forgive this independent debt.
          if (_eee.desiredValid && _eee.desired.enabled &&
              (frame.value&lpiPolicyMask(_config.variant,_lpiForceOwned))!=_eeeControl()) {
            _eee.trust=ConfigurationTrust::DIRTY;
          }
        }
      }
      if (write) {
        const auto& target=receipt.frames[4];
        next.mutationAttempted|=target.attempted;
        next.mutationCompleted|=completed;
        const bool possible=target.completed || target.effectPossible || target.valueValid || _transport.violation!=TransportViolation::NONE;
        next.mutationPossible|=possible;
        if (enabled && force && (target.attempted || possible)) { _lpiForceOwned=true; }
        if (next.mutationAttempted || next.mutationPossible) {
          _lpiSession=true; _lpi.forcedLpi=ForcedLpi::UNCERTAIN;
          _operation.cleanupOwed=_operation.temporaryMayBeActive=true;
        }
      } else if (completed) {
        const auto word=receipt.frames[3].value;
        const bool final=phase+1U==phases;
        // Keep the intermediate observation in EeeSnapshot. Only the final
        // readback can attest to both controls together on a bilateral exit.
        if (final) { next.control=word; next.readbackValid=true; }
        const uint16_t verifyMask=p25 && enabled ? 0x700F : (bilateral && final ? 0x7000 : mask);
        const uint16_t verifyValue=p25 && enabled ?
            static_cast<uint16_t>(_eeeControl() | (bilateral && !force ? 0x7000U : expected)) : expected;
        if (status.ok() && (word&verifyMask)!=verifyValue) {
          next.status=Status::Error(Err::CONFIG_MISMATCH,"Forced LPI control readback mismatch");
        }
      }
    }
    if (!next.status.ok()) { break; }
    remaining.maxFrames-=batch.frameCount;
  }
  // No callback means preflight/admission failed; preserve the previous diagnostic result.
  if (next.transactions==0U) { return next.status; }
  if (next.status.ok()) {
    _lpi.forcedLpi=enabled?ForcedLpi::REQUESTED:ForcedLpi::OFF;
    if (!enabled) {
      _lpiSession=false; _lpiForceOwned=false; _operation.temporaryMayBeActive=false;
      if (p25) { next.minimumNormalIfgUs=36; }
      // A clear request cannot repair unrelated persistent uncertainty.
      if (_initialized && _otherControlsVerified(OperationKind::NONE)) {
        _operation.cleanupOwed=false; _cleanupOwner=OperationKind::NONE;
      }
    }
  } else if (_lpiSession) { _lpi.forcedLpi=ForcedLpi::UNCERTAIN; }
  next.forcedLpi=_lpi.forcedLpi;
  if (next.forcedLpi==ForcedLpi::UNCERTAIN) {
    next.warning="forced LPI may remain active; frames sent now can be lost";
  }
  _lpi.lastResult=next; result=next;
  return next.status;
}
} // namespace DP8382x
