/// @file DP8382xElectrical.cpp
/// @brief Finite source-specific electrical stimuli and calibration contingency.
#include <DP8382x/DP8382x.h>
#include "PartTable.h"
#include <DP8382x/CommandTable.h>

namespace DP8382x {
namespace {
struct RecipeWord { uint16_t address, value; };
// SNLA383 section 3.1. HARD and final RESTART use the shared reset owner.
// Even documented registers take these complete words only inside this recipe.
constexpr RecipeWord cableBreak[] = {
  {0x000B,0x120F},{0x0101,0x2082},{0x0106,0xD4FD},{0x0107,0x0605},{0x0126,0x462B},
  {0x04D4,0x3322},{0x0121,0x0A00},{0x0122,0x0400},{0x0123,0x0200},{0x010F,0x0100},
  {0x0111,0x6009},{0x0129,0x009F},{0x0130,0x470A},{0x0410,0x6000},{0x0416,0x1070},
  {0x0418,0x3F00},{0x0450,0x2141},{0x003F,0xB40F},{0x040D,0x000E},{0x04D1,0x0182}
};
bool cableBreakMode(ComplianceMode mode) noexcept {
  return mode == ComplianceMode::CABLE_BREAK || mode == ComplianceMode::CABLE_BREAK_EEE_OFF;
}
Status electricalConfig(const char* text) noexcept {
  return Status::Error(Err::INVALID_CONFIG,text,static_cast<int32_t>(ConfigDetail::SOURCE_GATE));
}
Status electricalBusy(BusyDetail detail) noexcept {
  return Status::Error(Err::BUSY,"Electrical owner unavailable",static_cast<int32_t>(detail));
}
MdioBatch electricalRead(uint8_t reg) noexcept {
  MdioBatch batch; batch.frameCount=1; batch.frames[0]={FrameKind::READ,reg,0,0,NO_READ_INDEX}; return batch;
}
}

Status DP8382x::_admitElectrical(const OperationBudget& budget,bool stop) const noexcept {
  if (budget.pollIntervalUs==0U || budget.maxStalledPolls==0U) {
    return Status::Error(Err::INVALID_PARAM,"Invalid electrical polling budget",static_cast<int32_t>(ParamDetail::BUDGET_RANGE));
  }
  if (!_bound) { return Status::Error(Err::NOT_BOUND,"No transport binding"); }
  if (_active || _polling || _operation.state==OperationState::RUNNING) { return electricalBusy(BusyDetail::OPERATION_ACTIVE); }
  if (_operation.state==OperationState::RESULT_PENDING) { return electricalBusy(BusyDetail::RESULT_PENDING); }
  if (_transport.clockInvalid) {
    return Status::Error(Err::INVALID_CONFIG,"Repair binding clock before electrical work",static_cast<int32_t>(ConfigDetail::CLOCK_CONTRACT));
  }
  if (_stopped) { return electricalBusy(BusyDetail::CONTROLLER_QUARANTINED); }
  if (isDp83822(_config.variant)) {
    if (_config.medium != Medium::COPPER) { return _unsupportedFeature(); }
    if (!stop) {
      const auto ready = _dp83822CopperReady();
      if (!ready.ok()) { return ready; }
    }
  }
  if (!stop) {
    if (_operation.cleanupOwed || _operation.temporaryMayBeActive) { return electricalBusy(BusyDetail::CLEANUP_REQUIRED); }
    if (!_initialized || !capabilities().valid) { return Status::Error(Err::NOT_INITIALIZED,"Initialize before electrical work"); }
    if (_softwarePowerWord()!=0U || (_power.desiredValid && _power.desired.disablePll) ||
        (_interface.desiredValid && _interface.desired.isolationOwned && _interface.desired.isolate)) {
      return electricalConfig("Release owned power-down/isolation before electrical stimuli");
    }
    if (!_otherControlsVerified(OperationKind::NONE)) { return electricalConfig("Verify owned controls before electrical work"); }
    if (_eee.desiredValid && _eee.desired.enabled) { return electricalConfig("Disable EEE before electrical stimuli"); }
  }
  if (budget.io.maxFrames==0U || budget.io.deadlineUs==0U) {
    return Status::Error(Err::OPERATION_TIMEOUT,"Empty electrical allowance",static_cast<int32_t>(
        budget.io.maxFrames==0U?TimeoutDetail::FRAME_BUDGET:TimeoutDetail::DEADLINE));
  }
  return Status::Ok();
}

Status DP8382x::startCompliance(const ComplianceOptions& options,const OperationBudget& budget,OperationToken& token) noexcept {
  if (options.mode>ComplianceMode::CABLE_BREAK_EEE_OFF ||
      (options.pair!=PairSelection::MDI && options.pair!=PairSelection::MDIX) ||
      (options.mode==ComplianceMode::PATTERN10 && options.pattern>13U) ||
      (options.mode==ComplianceMode::COUNT100 && options.pattern>31U) ||
      (options.mode!=ComplianceMode::PATTERN10 && options.mode!=ComplianceMode::COUNT100 && options.pattern!=0U)) {
    return Status::Error(Err::INVALID_PARAM,"Invalid compliance option",static_cast<int32_t>(ParamDetail::VALUE_WIDTH));
  }
  const bool p22=isDp83822(_config.variant);
  if (cableBreakMode(options.mode) && !p22) { return _unsupportedFeature(); }
  if (cableBreakMode(options.mode) && (options.pair != PairSelection::MDI || options.scramblerBypass)) {
    return electricalConfig("Cable-break script uses reset strap routing");
  }
  if (!p22 && _config.variant!=Variant::DP83825I && options.mode==ComplianceMode::COUNT100) { return electricalConfig("compt_reserved:100M0428 requires exact-part access evidence"); }
  const bool test100=options.mode==ComplianceMode::TX100 || options.mode==ComplianceMode::COUNT100;
  if (options.scramblerBypass && (!test100 || _config.variant!=Variant::DP83825I)) {
    return electricalConfig("Scrambler bypass requires a DP83825I 100BASE-TX compliance session");
  }
  if (!options.maintenanceAdmitted || !options.macStopped || !options.fixtureAdmitted || !options.hardResetAdmitted) {
    return electricalConfig("Compliance requires stopped MAC, fixture and HARD-reset admission");
  }
  const auto admitted=_admitElectrical(budget,false); if (!admitted.ok()) { return admitted; }
  if (cableBreakMode(options.mode) && (!_settings.desiredValid || _settings.trust != ConfigurationTrust::VERIFIED)) {
    return electricalConfig("Cable-break test requires a verified copper link profile");
  }
  _beginOperation(OperationKind::COMPLIANCE_START,budget);
  _p22BreakIndex=0;
  _electrical={}; _electrical.compliance=options; _electrical.complianceSession=true;
  _electricalProfile={}; _electricalProfile.mode=LinkMode::FORCED; _electricalProfile.advertisement.technologyMask=0;
  _electricalProfile.forced={test100?LinkSpeed::MBPS_100:LinkSpeed::MBPS_10,Duplex::FULL};
  _electricalProfile.crossover.pairSelection=options.pair; _electricalProfile.crossover.robust=true;
  detail::applyPortMirror(_electricalProfile,_config.portMirror);
  _result.reset=ResetKind::HARD; _result.commandRequired=true;
  _setElectricalStep(ElectricalStep::PREFLIGHT); token=_operation.token; return _operation.status;
}
Status DP8382x::stopCompliance(const OperationBudget& budget,OperationToken& token) noexcept {
  const auto admitted=_admitElectrical(budget,true); if (!admitted.ok()) { return admitted; }
  if (!_electrical.complianceSession || !_operation.temporaryMayBeActive) { return electricalConfig("No retained compliance stimulus to stop"); }
  _beginOperation(OperationKind::COMPLIANCE_STOP,budget); _electrical.controlsVerified=false;
  _result.reset=ResetKind::HARD; _result.commandRequired=true;
  _setInitStep(InitStep::IDENTIFY); token=_operation.token; return _operation.status;
}
Status DP8382x::startCollisionTest(const CollisionOptions& options,const OperationBudget& budget,OperationToken& token) noexcept {
  if (options.speed!=LinkSpeed::MBPS_10 && options.speed!=LinkSpeed::MBPS_100) {
    return Status::Error(Err::INVALID_PARAM,"Collision requires exact speed",static_cast<int32_t>(ParamDetail::ENUM_VALUE));
  }
  // The MII COL pin mux differs from the older families.
  if (isDp83822(_config.variant) && (_config.interface != MacInterface::MII || options.registerOnly)) { return _unsupportedFeature(); }
  const bool registerOnly = _config.variant==Variant::DP83825I && _config.interface==MacInterface::RMII && options.registerOnly;
  if (!options.maintenanceAdmitted || !options.macStopped || options.registerOnly!=registerOnly ||
      (!registerOnly && (!options.colAvailable || !options.txEnControlled || _config.interface!=MacInterface::MII))) {
    return electricalConfig("Collision requires MII COL/TX_EN fixture and stopped MAC");
  }
  const auto admitted=_admitElectrical(budget,false); if (!admitted.ok()) { return admitted; }
  _beginOperation(OperationKind::COLLISION_START,budget);
  _electrical={}; _electrical.collision=options; _electrical.collisionSession=true;
  _setElectricalStep(ElectricalStep::PREFLIGHT); token=_operation.token; return _operation.status;
}
Status DP8382x::stopCollisionTest(const OperationBudget& budget,OperationToken& token) noexcept {
  const auto admitted=_admitElectrical(budget,true); if (!admitted.ok()) { return admitted; }
  if (!_electrical.collisionSession || !_operation.temporaryMayBeActive) { return electricalConfig("No retained collision stimulus to stop"); }
  _beginOperation(OperationKind::COLLISION_STOP,budget); _electrical.controlsVerified=false;
  _setElectricalStep(ElectricalStep::COLLISION_WRITE); token=_operation.token; return _operation.status;
}
Status DP8382x::startCalibrationRecovery(const CalibrationOptions& options,const OperationBudget& budget,OperationToken& token) noexcept {
  if (_config.variant==Variant::DP83825I || isDp83822(_config.variant)) { return _unsupportedFeature(); }
  if (!options.maintenanceAdmitted || !options.macStopped || !options.hardResetAdmitted) {
    return electricalConfig("Calibration contingency requires stopped MAC and HARD-reset admission");
  }
  const auto admitted=_admitElectrical(budget,false); if (!admitted.ok()) { return admitted; }
  _beginOperation(OperationKind::CALIBRATION_RECOVERY,budget); _electrical={};
  _setElectricalStep(ElectricalStep::CAL_READ); token=_operation.token; return _operation.status;
}
ElectricalSnapshot DP8382x::electricalSnapshot() const noexcept {
  auto snapshot=_electrical; snapshot.temporaryMayBeActive=_operation.temporaryMayBeActive; return snapshot;
}
void DP8382x::_setElectricalStep(ElectricalStep step) noexcept {
  _electricalWorking=true; _electricalStep=step; _configuring=false;
  _operation.nextPollValid=false;
  _operation.phase=step==ElectricalStep::PREFLIGHT?OperationPhase::PREFLIGHT:
      step==ElectricalStep::CAL_PAIR || step==ElectricalStep::COLLISION_WRITE || step==ElectricalStep::STIMULUS_WRITE ||
      step==ElectricalStep::COUNT_CLEAR || step==ElectricalStep::COUNT_SELECT || step==ElectricalStep::COUNT_ENABLE ||
      step==ElectricalStep::SCRAMBLER_WRITE?
      OperationPhase::COMMAND:OperationPhase::VERIFY;
}
void DP8382x::_beginComplianceActivation() noexcept {
  const auto mode=_electrical.compliance.mode;
  if (_electrical.compliance.scramblerBypass && _electricalStep!=ElectricalStep::SCRAMBLER_VERIFY) {
    _setElectricalStep(ElectricalStep::SCRAMBLER_WRITE);
  } else if (mode==ComplianceMode::COUNT100) {
    _setElectricalStep(ElectricalStep::COUNT_CLEAR);
  } else if (mode==ComplianceMode::PRBS10 || mode==ComplianceMode::PATTERN10) { _setElectricalStep(ElectricalStep::STIMULUS_WRITE); }
  else {
    _electricalRestart=true; _result.reset=ResetKind::RESTART; _result.commandRequired=true;
    _setInitStep(InitStep::COMMAND);
  }
}
MdioBatch DP8382x::_electricalBatch() const noexcept {
  MdioBatch batch;
  switch (_electricalStep) {
    case ElectricalStep::P22_BREAK_LINK: return electricalRead(0);
    case ElectricalStep::P22_MODE:
    case ElectricalStep::P22_PAIR:
    case ElectricalStep::P22_BREAK_WORD: {
      const auto mode = _electrical.compliance.mode;
      RecipeWord word{};
      if (_electricalStep==ElectricalStep::P22_MODE) {
        word={0,static_cast<uint16_t>(mode==ComplianceMode::TX100 || mode==ComplianceMode::COUNT100 ? 0x2100 : 0x0100)};
      } else if (_electricalStep==ElectricalStep::P22_PAIR) {
        word={0x19,static_cast<uint16_t>(_electrical.compliance.pair==PairSelection::MDIX ? 0x4021 : 0x0021)};
      } else { word=cableBreak[_p22BreakIndex]; }
      if (word.address>31) { return _mmdBatch(word.address,FrameKind::WRITE,word.value); }
      batch.frameCount=1; batch.frames[0]={FrameKind::WRITE,static_cast<uint8_t>(word.address),word.value,0,NO_READ_INDEX};
      return batch;
    }
    case ElectricalStep::P22_MIRROR:
      batch=electricalRead(cmd::REG_CR3);
      batch.frames[batch.frameCount++]={FrameKind::WRITE,cmd::REG_CR3,0x0060,0xFF9F,0};
      return batch;
    case ElectricalStep::P22_VERIFY_PAIR:
      batch=electricalRead(0);
      batch.frames[batch.frameCount++]={FrameKind::READ,0x19,0,0,NO_READ_INDEX};
      if (_config.portMirror==PortMirror::MIRRORED) {
        batch.frames[batch.frameCount++]={FrameKind::READ,cmd::REG_CR3,0,0,NO_READ_INDEX};
      }
      return batch;
    case ElectricalStep::PREFLIGHT:
      if (_operation.kind==OperationKind::COLLISION_START) {
        if (_electrical.collision.registerOnly) {
          // RMII has no COL output. Collect the actual speed with the shared
          // PHYSTS-before-BMSR order; no pin mux proves this register test.
          batch=electricalRead(0);
          batch.frames[batch.frameCount++]={FrameKind::READ,0x10,0,0,NO_READ_INDEX};
          batch.frames[batch.frameCount++]={FrameKind::READ,1,0,0,NO_READ_INDEX};
          return batch;
        }
        batch=_mmdBatch(isDp83822(_config.variant)?0x0463:0x0305,FrameKind::READ,0);
        constexpr uint8_t addresses[]={0,0x17,0x10,1};
        for (const auto address:addresses) { batch.frames[batch.frameCount++]={FrameKind::READ,address,0,0,NO_READ_INDEX}; }
      } else {
        batch=electricalRead(0); batch.frames[batch.frameCount++]={FrameKind::READ,0x11,0,0,NO_READ_INDEX};
      }
      return batch;
    case ElectricalStep::COLLISION_WRITE:
      batch=electricalRead(0); batch.frameCount=2;
      // BMCR command neutral 8000/0200; do not enable power-down or isolation.
      batch.frames[1]={FrameKind::WRITE,0,static_cast<uint16_t>(_operation.kind==OperationKind::COLLISION_START?0x0080:0),0x717F,0};
      if (_operation.kind==OperationKind::COLLISION_START) {
        // Check the preflight mode under the same controller lock as activation.
        batch.frames[1].requiredMask=_electrical.collision.registerOnly ? 0xFF80U : 0x3100U;
        batch.frames[1].requiredValue=_result.savedBmcr & 0x3100U;
      } else if (_electrical.collision.registerOnly) {
        batch.frames[1].requiredMask=0xCE00U;
      }
      return batch;
    case ElectricalStep::COLLISION_VERIFY: return electricalRead(0);
    case ElectricalStep::SCRAMBLER_WRITE:
      batch=electricalRead(0x11);
      batch.frames[batch.frameCount++]={FrameKind::WRITE,0x11,0x0800,0xF7FB,0};
      return batch;
    case ElectricalStep::SCRAMBLER_VERIFY: return electricalRead(0x11);
    case ElectricalStep::COUNT_CLEAR: case ElectricalStep::COUNT_ENABLE: {
      // SNLS638C table 7-35 permits this DP83825I compliance sequence despite
      // the reserved fields in table 7-75. SNLS505H table 8-76 defines both DP83822 bits.
      // Stage the high count bit with enable clear before the rising edge.
      const uint16_t high=(_electrical.compliance.pattern & 16U)!=0U ? 0x0020U : 0U;
      const bool enable=_electricalStep==ElectricalStep::COUNT_ENABLE;
      batch=_mmdBatch(0x0428,FrameKind::READ,0);
      batch.frames[batch.frameCount++]={FrameKind::WRITE,0x0E,static_cast<uint16_t>(high|(enable?16U:0U)),0xFFCF,3,
          static_cast<uint16_t>(enable?0x0034:0x0004),static_cast<uint16_t>(enable?high:0)};
      return batch;
    }
    case ElectricalStep::COUNT_VERIFY_CLEAR: case ElectricalStep::COUNT_VERIFY_ENABLE:
      return _mmdBatch(0x0428,FrameKind::READ,0);
    case ElectricalStep::COUNT_SELECT:
      batch=_mmdBatch(0x0027,FrameKind::READ,0);
      batch.frames[batch.frameCount++]={FrameKind::WRITE,0x0E,static_cast<uint16_t>(_electrical.compliance.pattern&15U),0xFFE0,3};
      return batch;
    case ElectricalStep::COUNT_VERIFY_SELECT: return _mmdBatch(0x0027,FrameKind::READ,0);
    case ElectricalStep::STIMULUS_WRITE:
      if (_electrical.compliance.mode==ComplianceMode::PRBS10) {
        batch=electricalRead(0x16); batch.frameCount=2;
        // SNLA266B table 5-4 adapted to table 8-40: bit 8 is observed only.
        if (isDp83822(_config.variant)) {
          // SNLA266B table 5-3 whole-word recipe, distinct from table 5-4.
          batch.frames[1]={FrameKind::WRITE,0x16,0x7108,0,NO_READ_INDEX};
          return batch;
        }
        batch.frames[1]={FrameKind::WRITE,0x16,0x7001,static_cast<uint16_t>(_config.variant==Variant::DP83825I?0x0040:(isA(_config.variant)?0x80E0:0x8FE0)),0};
      } else {
        batch=_mmdBatch(0x0027,FrameKind::READ,0);
        batch.frames[batch.frameCount++]={FrameKind::WRITE,0x0E,static_cast<uint16_t>(0x0010U|_electrical.compliance.pattern),0xFFE0,3};
      }
      return batch;
    case ElectricalStep::STIMULUS_VERIFY:
      if (_electrical.compliance.mode==ComplianceMode::PATTERN10) { return _mmdBatch(0x0027,FrameKind::READ,0); }
      batch=electricalRead(0);
      if (_electrical.compliance.mode==ComplianceMode::PRBS10) { batch.frames[batch.frameCount++]={FrameKind::READ,0x16,0,0,NO_READ_INDEX}; }
      return batch;
    case ElectricalStep::CAL_READ: return electricalRead(0x1E);
    case ElectricalStep::CAL_PAIR:
      batch.frameCount=2;
      batch.frames[0]={FrameKind::WRITE,0x1E,static_cast<uint16_t>(_electrical.rawCdcr&(isA(_config.variant)?0x3FFCU:0x3FFFU)),0,NO_READ_INDEX};
      batch.frames[1]={FrameKind::WRITE,0x1F,0x8000,0,NO_READ_INDEX}; return batch;
    case ElectricalStep::COMPLETE: return batch;
  }
  return batch;
}
void DP8382x::_retainElectricalEffects(const MdioBatch& batch,bool called) noexcept {
  if (!called || (_operation.kind!=OperationKind::COMPLIANCE_START && _operation.kind!=OperationKind::COMPLIANCE_STOP &&
      _operation.kind!=OperationKind::COLLISION_START && _operation.kind!=OperationKind::COLLISION_STOP &&
      _operation.kind!=OperationKind::CALIBRATION_RECOVERY)) { return; }
  const bool uncertain=_transport.violation!=TransportViolation::NONE;
  uint16_t selector=0; bool addressMode=false;
  for (uint8_t i=0;i<batch.frameCount;++i) {
    const auto& q=batch.frames[i]; const auto& r=_transport.lastBatch.frames[i];
    if (q.kind!=FrameKind::WRITE) { continue; }
    if (q.registerAddress==0x0D) { selector=q.value; addressMode=(selector&0x4000U)==0U; continue; }
    if (q.registerAddress==0x0E && addressMode) { continue; }
    const bool attempted=r.attempted || r.completed || r.effectPossible || r.valueValid || uncertain;
    _result.mutationAttempted|=r.attempted;
    _result.mutationCompleted|=_result.failingBatch.completedFrames>i;
    _result.mutationPossible|=r.effectPossible || _result.failingBatch.completedFrames>i || uncertain;
    if (_operation.kind==OperationKind::CALIBRATION_RECOVERY && _electricalStep==ElectricalStep::CAL_PAIR && i==0U &&
        (r.completed || r.effectPossible || r.valueValid || uncertain)) {
      _electrical.hardResetOwed=true; _operation.cleanupOwed=true;
    }
    // OP-9 distinguishes pending reset effects from a temporary stimulus.
    // Only a non-reset companion/profile/stimulus write activates the session.
    if (_electricalStep==ElectricalStep::P22_BREAK_WORD && _p22BreakIndex>=1U &&
        (r.completed || r.effectPossible || uncertain)) { _p22BreakOpaque=true; }
    if (attempted && q.registerAddress!=0x1FU && (_electrical.complianceSession || _electrical.collisionSession)) {
      _operation.temporaryMayBeActive=true; _operation.cleanupOwed=true; _cleanupOwner=_operation.kind;
    }
  }
}
Status DP8382x::_finishElectricalReset() noexcept {
  if (_operation.kind==OperationKind::CALIBRATION_RECOVERY) { _cableCalibration=false; }
  _electrical.resetComplete=true; _electrical.stopped=true; _electrical.controlsVerified=false;
  _electrical.complianceSession=_electrical.collisionSession=false;
  _operation.temporaryMayBeActive=false;
  // HARD stopped the stimulus, but destroyed persistent state. Only a later
  // independently admitted initialization may discharge restoration debt.
  _operation.cleanupOwed=true; _initialized=false;
  return _finishOperation(Status::Ok());
}
Status DP8382x::_advanceElectrical(Status status,bool called,const MdioBatch& batch) noexcept {
  (void)batch;
  const auto& receipt=_transport.lastBatch;
  if (called && _electricalStep==ElectricalStep::CAL_READ && _result.failingBatch.completedFrames>0U) {
    _electrical.rawCdcr=receipt.frames[0].value; _electrical.cdcrValid=true;
    // Both DP83826 tables require the pair if this bit was ever read high.
    // Keep the latest raw word for the clear even when its bit is now low.
    _cableCalibration |= (_electrical.rawCdcr & cmd::MASK_CDCR_RESCALENABLE) != 0U;
    _electrical.recoveryNeeded = _cableCalibration;
  }
  if (!status.ok()) { return _finishOperation(status); }
  // The shared collector invalidates reset evidence before this phase runs.
  // Do not let the RMW's neutral write hide that observation on later readback;
  // its accepted/possible effect still owns temporary-state restoration debt.
  if (_electricalStep==ElectricalStep::COLLISION_WRITE && called &&
      _result.failingBatch.completedFrames>0U && (receipt.frames[0].value&0x8000U)!=0U) {
    return _finishOperation(Status::Error(Err::INVALID_CONFIG,"Reset invalidated collision control",
        static_cast<int32_t>(ConfigDetail::DEVICE_INVALIDATED)));
  }
  if (_result.mismatch.valid) { return _finishOperation(Status::Error(Err::CONFIG_MISMATCH,"Owned mode changed during electrical work")); }
  switch (_electricalStep) {
    case ElectricalStep::PREFLIGHT:
      if (_operation.kind==OperationKind::COLLISION_START) {
        const bool registerOnly=_electrical.collision.registerOnly;
        const bool p22=isDp83822(_config.variant);
        const auto mux=receipt.frames[3].value&7U;
        const auto bmcr=receipt.frames[registerOnly?0:4].value,rcsr=receipt.frames[5].value;
        const auto physts=receipt.frames[registerOnly?1:6].value,bmsr=receipt.frames[registerOnly?2:7].value;
        const bool an=(bmcr&0x1000U)!=0U;
        const auto speed=an?((physts&2U)!=0U?LinkSpeed::MBPS_10:LinkSpeed::MBPS_100):
            ((bmcr&0x2000U)!=0U?LinkSpeed::MBPS_100:LinkSpeed::MBPS_10);
        if ((!registerOnly && ((p22 ? mux!=0U : (mux!=3U && mux!=5U && mux!=6U)) || (rcsr&(p22?0x0220U:0x0020U))!=0U)) || (bmcr&0xCC80U)!=0U ||
            (an && ((bmsr&0x0024U)!=0x0024U || (physts&1U)==0U)) || speed!=_electrical.collision.speed) {
          return _finishOperation(electricalConfig("Collision requires live MII COL mux and verified local speed"));
        }
        _result.savedBmcr=bmcr;
        _result.savedBmcrValid=true;
        _setElectricalStep(ElectricalStep::COLLISION_WRITE);
      } else {
        if ((receipt.frames[0].value&0x0C00U)!=0U || (receipt.frames[1].value&0x8000U)!=0U) {
          return _finishOperation(electricalConfig("Release observed power-down/isolation before compliance"));
        }
        _setInitStep(InitStep::IDENTIFY);
      }
      break;
    case ElectricalStep::P22_BREAK_LINK: {
      // HARD reloads the straps. Check the requested link mode before sending
      // any DSP words; the guide contains no additional speed/pair setup.
      const auto& link=_settings.desired;
      const bool forced=link.mode==LinkMode::FORCED;
      const uint16_t mask=forced ? 0xff80 : 0xde80;
      const uint16_t expected=forced ? static_cast<uint16_t>(
          (link.forced.speed==LinkSpeed::MBPS_100 ? 0x2000U : 0U) |
          (link.forced.duplex==Duplex::FULL ? 0x0100U : 0U)) : 0x1000U;
      if ((receipt.frames[0].value & mask)!=expected) {
        _result.mismatch={true,true,31,0,mask,expected,receipt.frames[0].value};
        return _finishOperation(Status::Error(Err::CONFIG_MISMATCH,"Reset strap link mode differs from cable-break profile"));
      }
      _setElectricalStep(ElectricalStep::P22_BREAK_WORD); break;
    }
    case ElectricalStep::P22_MODE: _setElectricalStep(ElectricalStep::P22_PAIR); break;
    case ElectricalStep::P22_PAIR:
      // The HARD reset cleared both swap bits. Only a mirrored board needs a write.
      _setElectricalStep(_config.portMirror==PortMirror::MIRRORED ? ElectricalStep::P22_MIRROR : ElectricalStep::P22_VERIFY_PAIR);
      break;
    case ElectricalStep::P22_MIRROR: _setElectricalStep(ElectricalStep::P22_VERIFY_PAIR); break;
    case ElectricalStep::P22_VERIFY_PAIR: {
      const auto mode=_electrical.compliance.mode;
      const uint16_t bmcr=mode==ComplianceMode::TX100 || mode==ComplianceMode::COUNT100 ? 0x2100 : 0x0100;
      const uint16_t phycr=_electrical.compliance.pair==PairSelection::MDIX ? 0x4021 : 0x0021;
      // SNLS505H table 8-25: compare the writable pair and LED controls.
      // Live pause/link status and the strapped PHY address can differ.
      constexpr uint16_t writable = 0xC0A0;
      const bool mirrorMissing=_config.portMirror==PortMirror::MIRRORED && (receipt.frames[2].value&0x0060U)!=0x0060U;
      if ((receipt.frames[0].value&0xFF80U)!=bmcr || (receipt.frames[1].value&writable)!=(phycr&writable) || mirrorMissing) {
        return _finishOperation(Status::Error(Err::CONFIG_MISMATCH,"DP83822 compliance profile mismatch"));
      }
      _beginComplianceActivation(); break;
    }
    case ElectricalStep::P22_BREAK_WORD:
      ++_p22BreakIndex;
      if (_p22BreakIndex == std::size(cableBreak) ||
          (_p22BreakIndex == std::size(cableBreak)-1 && _electrical.compliance.mode==ComplianceMode::CABLE_BREAK)) {
        _electricalRestart=true; _result.reset=ResetKind::RESTART; _result.commandRequired=true;
        _setInitStep(InitStep::COMMAND);
      }
      break;
    case ElectricalStep::COLLISION_WRITE: _setElectricalStep(ElectricalStep::COLLISION_VERIFY); break;
    case ElectricalStep::COLLISION_VERIFY: {
      const uint16_t expected=_operation.kind==OperationKind::COLLISION_START?0x0080:0;
      if ((receipt.frames[0].value&0x8E80U)!=expected) {
        return _finishOperation(Status::Error(Err::CONFIG_MISMATCH,"Collision command readback mismatch"));
      }
      _electrical.controlsVerified=true;
      if (_operation.kind==OperationKind::COLLISION_STOP) {
        _electrical.collisionSession=false; _electrical.stopped=true; _operation.temporaryMayBeActive=false;
        _result.persistentRestored=_otherControlsVerified(OperationKind::NONE);
      }
      return _finishOperation(Status::Ok());
    }
    case ElectricalStep::SCRAMBLER_WRITE: _setElectricalStep(ElectricalStep::SCRAMBLER_VERIFY); break;
    case ElectricalStep::SCRAMBLER_VERIFY:
      if ((receipt.frames[0].value&0x0800U)==0U) { return _finishOperation(Status::Error(Err::CONFIG_MISMATCH,"Scrambler bypass readback mismatch")); }
      _beginComplianceActivation(); break;
    case ElectricalStep::COUNT_CLEAR: _setElectricalStep(ElectricalStep::COUNT_VERIFY_CLEAR); break;
    case ElectricalStep::COUNT_SELECT: _setElectricalStep(ElectricalStep::COUNT_VERIFY_SELECT); break;
    case ElectricalStep::COUNT_ENABLE: _setElectricalStep(ElectricalStep::COUNT_VERIFY_ENABLE); break;
    case ElectricalStep::COUNT_VERIFY_CLEAR: case ElectricalStep::COUNT_VERIFY_ENABLE: {
      const bool enabled=_electricalStep==ElectricalStep::COUNT_VERIFY_ENABLE;
      const uint16_t expected=static_cast<uint16_t>(((_electrical.compliance.pattern&16U)<<1U)|(enabled?16U:0U));
      if ((receipt.frames[3].value&0x0034U)!=expected) {
        return _finishOperation(Status::Error(Err::CONFIG_MISMATCH,"100BASE-TX test enable or high count mismatch"));
      }
      _setElectricalStep(enabled?ElectricalStep::STIMULUS_VERIFY:ElectricalStep::COUNT_SELECT);
      break;
    }
    case ElectricalStep::COUNT_VERIFY_SELECT:
      if ((receipt.frames[3].value&0x1FU)!=(_electrical.compliance.pattern&15U)) {
        return _finishOperation(Status::Error(Err::CONFIG_MISMATCH,"100BASE-TX test low count mismatch"));
      }
      _setElectricalStep(ElectricalStep::COUNT_ENABLE); break;
    case ElectricalStep::STIMULUS_WRITE:
      if (_electrical.compliance.mode==ComplianceMode::PATTERN10) { _setElectricalStep(ElectricalStep::STIMULUS_VERIFY); }
      else {
        _electricalRestart=true; _result.reset=ResetKind::RESTART; _result.commandRequired=true;
        _setInitStep(InitStep::COMMAND);
      }
      break;
    case ElectricalStep::STIMULUS_VERIFY: {
      if (cableBreakMode(_electrical.compliance.mode)) {
        // Script completed. Readback of named MSE fields cannot verify reserved
        // words or timing. Keep the external qualification and restoration debt.
        return _finishOperation(Status::Ok());
      }
      bool matches=false;
      if (_electrical.compliance.mode==ComplianceMode::PATTERN10) {
        matches=(receipt.frames[3].value&0x001FU)==(0x0010U|_electrical.compliance.pattern);
      } else {
        const uint16_t bmcr=(_electrical.compliance.mode==ComplianceMode::TX100 || _electrical.compliance.mode==ComplianceMode::COUNT100)?0x2100:0x0100;
        matches=(receipt.frames[0].value&0xFF80U)==bmcr;
        if (_electrical.compliance.mode==ComplianceMode::PRBS10) { matches&=(receipt.frames[1].value&0x701FU)==(isDp83822(_config.variant)?0x7008U:0x7001U); }
      }
      if (!matches) { return _finishOperation(Status::Error(Err::CONFIG_MISMATCH,"Compliance stimulus readback mismatch")); }
      _electrical.controlsVerified=true; return _finishOperation(Status::Ok());
    }
    case ElectricalStep::CAL_READ:
      if (!_electrical.recoveryNeeded) { return _finishOperation(Status::Ok()); }
      _result.reset=ResetKind::HARD; _result.commandRequired=true;
      _setElectricalStep(ElectricalStep::CAL_PAIR); break;
    case ElectricalStep::CAL_PAIR: _result.commandAccepted=true; _setInitStep(InitStep::WAIT_COMMAND); return _waitOperation();
    case ElectricalStep::COMPLETE: return _finishOperation(Status::Ok());
  }
  return _operation.status;
}
} // namespace DP8382x
