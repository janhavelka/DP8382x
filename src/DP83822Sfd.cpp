/// @file DP83822Sfd.cpp
/// @brief SNLS505H 7.3.3 MII timestamp indication and shared wake accuracy control.
#include <DP8382x/DP8382x.h>

namespace DP8382x {
namespace {
using Pin = Dp83822SfdPin;

bool uses(const Dp83822SfdSettings& s, Pin pin) noexcept {
  return s.tx == pin || s.rx == pin;
}
bool collisionPin(Pin pin) noexcept { return pin == Pin::COL || pin == Pin::GPIO2; }
uint8_t muxes(const Dp83822SfdSettings& s) noexcept {
  return static_cast<uint8_t>((uses(s,Pin::GPIO1) ? 1U : 0U) |
      ((collisionPin(s.tx) || collisionPin(s.rx)) ? 2U : 0U));
}
Status conflict(const char* message) noexcept {
  return Status::Error(Err::INVALID_CONFIG,message,static_cast<int32_t>(ConfigDetail::SOURCE_GATE));
}
}

bool DP8382x::_sfdUses(Pin pin) const noexcept {
  if (!_sfd.desiredValid) { return false; }
  if (collisionPin(pin)) { return collisionPin(_sfd.desired.tx) || collisionPin(_sfd.desired.rx); }
  return uses(_sfd.desired,pin);
}

Status DP8382x::_validateSfd(const Dp83822SfdSettings& s) const noexcept {
  const auto validPin = [](Pin pin) { return pin >= Pin::LED0 && pin <= Pin::GPIO2; };
  if (!validPin(s.tx) || !validPin(s.rx) || s.txPhase > 7 || s.rxPhase > 7) {
    return Status::Error(Err::INVALID_PARAM,"Invalid SFD pad or phase");
  }
  if (_config.interface != MacInterface::MII || !s.minimumIpgAllowed || !s.maintenanceAdmitted || !s.pinsGranted) {
    return conflict("SFD requires released MII pins, maintenance and 120 ns IPG");
  }
  if (_interface.desiredValid && (_interface.desired.isolate ||
      (_interface.desired.dp83822CompatibilityOwned && (!_interface.desired.shortIpg || _interface.desired.isolateMiiWhenLinked)))) {
    return conflict("SFD requires a driven MII interface with 120 ns IPG");
  }
  if ((s.tx != Pin::DISABLED && s.tx == s.rx) || (collisionPin(s.tx) && collisionPin(s.rx))) {
    return conflict("SFD pulses share one pad");
  }
  const auto& iface = _interface.desired;
  const auto owns = [&](unsigned led) {
    return (_pins.desiredValid && _pins.desired.pins[led].function != PinFunction::UNOWNED) ||
        (_wake.desiredValid && ledIndex(_wake.desired.route) == led) ||
        (led && _interface.desiredValid && iface.gpioClock[led-1] != Dp83822ClockSource::UNOWNED);
  };
  Dp83822Straps straps{};
  if (uses(s,Pin::GPIO1) && (owns(1) || _config.dp83822SignalDetectWired ||
      (decodeDp83822Straps(_straps,straps) && straps.signalDetect))) { return conflict("GPIO1 already owned"); }
  const unsigned gpio1 = s.tx == Pin::GPIO1 ? 4U : s.rx == Pin::GPIO1 ? 5U : 0U;
  if (((_sfdMuxOwned | muxes(s)) & 1U) &&
      ((gpio1 ^ _config.dp83822Ioctrl1OwnedValue) & _config.dp83822Ioctrl1OwnedMask & 7U)) {
    return conflict("Board owns the GPIO1 mux");
  }
  if (uses(s,Pin::LED0) && owns(0)) { return conflict("LED0 already owned"); }
  const auto txEr = _eee.desiredValid && _eee.desired.txErPinOwned ? _eee.desired.txErPin : Dp83822TxErPin::NONE;
  if ((collisionPin(s.tx) || collisionPin(s.rx)) &&
      (owns(2) || txEr == Dp83822TxErPin::COL || (_interface.desiredValid && iface.collisionFullDuplex))) {
    return conflict("COL already owned");
  }
  if (uses(s,Pin::INT_PWRDN) && (_interrupts.desiredValid || txEr == Dp83822TxErPin::INT_PWRDN ||
      (_wake.desiredValid && _wake.desired.route == WakeRoute::INTERRUPT))) { return conflict("INT/PWDN_N already owned"); }
  if (s.accuracyAid && ((_wake.desiredValid && !_wake.desired.enabled) ||
      (_interrupts.desiredValid && _interrupts.desired.sharedSource != InterruptSharedSource::WAKE))) {
    return conflict("SFD accuracy aid conflicts with retained wake or IRQ policy");
  }
  return Status::Ok();
}

Status DP8382x::startConfigureDp83822Sfd(const Dp83822SfdSettings& s,const OperationBudget& budget,OperationToken& token) noexcept {
  if (!_bound) { return Status::Error(Err::NOT_BOUND,"No binding"); }
  if (!isDp83822(_config.variant)) { return _unsupportedFeature(); }
  if (_active || _polling || _operation.state != OperationState::IDLE) { return Status::Error(Err::BUSY,"Operation slot occupied"); }
  if (_transport.clockInvalid || _stopped || _operation.cleanupOwed || _operation.temporaryMayBeActive) {
    return conflict("Restore the owner before SFD configuration");
  }
  const auto ready = _dp83822Ready();
  if (!ready.ok()) { return ready; }
  const auto valid = _validateSfd(s);
  if (!valid.ok()) { return valid; }
  if (!_otherControlsVerified(OperationKind::SFD_CONFIGURE)) { return conflict("Verify other control owners"); }
  if (!budget.pollIntervalUs || !budget.maxStalledPolls) { return Status::Error(Err::INVALID_PARAM,"Invalid SFD polling budget"); }
  if (!budget.io.deadlineUs || !budget.io.maxFrames) { return Status::Error(Err::OPERATION_TIMEOUT,"Empty SFD budget"); }
  _beginOperation(OperationKind::SFD_CONFIGURE,budget);
  _result.commandRequired = true;
  _result.reset = ResetKind::RESTART;
  _sfd.desired = s;
  _sfd.desiredValid = true;
  _sfdPending = false;
  _beginSfd(false);
  token = _operation.token;
  return _operation.status;
}

void DP8382x::_beginSfd(bool verifyOnly) noexcept {
  _wakeWorking = _eeeWorking = _pinsWorking = _interfaceWorking = _qualityWorking = _analogWorking = false;
  _cableWorking = _bistWorking = _loopWorking = _configuring = false;
  _sfdWorking = true;
  _sfdVerifyOnly = verifyOnly;
  if (!verifyOnly) { _sfdRestartVerified = false; }
  _sfdRow = 0;
  _sfd.observedMask = 0;
  _sfdStep = SfdStep::MODE;
  _operation.nextPollValid = false;
  _operation.phase = OperationPhase::PREFLIGHT;
  _sfd.trust = ConfigurationTrust::DIRTY;
  _sfdMuxOwned |= muxes(_sfd.desired);
}

bool DP8382x::_sfdRowValue(unsigned row,uint16_t& address,uint16_t& mask,uint16_t& value) const noexcept {
  const auto& s = _sfd.desired;
  const auto route = [](Pin p) { return static_cast<unsigned>(p > Pin::DISABLED ? Pin::DISABLED : p); };
  mask = value = 0;
  switch (row) {
    case 0:
      address=0x003F; mask=0xFC00; value=static_cast<uint16_t>((s.txPhase<<13U) | (s.rxPhase<<10U)); break;
    case 1:
      address=0x003E; mask=0x0077; value=static_cast<uint16_t>((route(s.tx)<<4U) | route(s.rx)); break;
    case 2: case 3: {
      const auto pad=row==2 ? Pin::GPIO1 : Pin::GPIO2;
      address=row==2 ? 0x0462 : 0x0463;
      if (_sfdMuxOwned & (row==2 ? 1U : 2U)) {
        mask=7; value=s.tx==pad ? 4U : s.rx==pad ? 5U : 0U;
      }
      break;
    }
    case 4: address=0x0456; mask=0x000A; value=0x000A; break;
    case 5:
      address=0x04A0;
      if (s.accuracyAid || _sfdOwnsWake) {
        mask=0x0080; value=s.accuracyAid || _sfdPriorEnable ? 0x0080 : 0;
      }
      break;
    case 6:
      address=0x04A1;
      if (s.accuracyAid || _sfdOwnsWake) {
        const bool restoreWake = _interrupts.desiredValid ?
            _interrupts.desired.sharedSource == InterruptSharedSource::WAKE : _sfdPriorSelector;
        mask=0x1000; value=s.accuracyAid || restoreWake ? 0x1000 : 0;
      }
      break;
    default: break;
  }
  return mask != 0;
}

void DP8382x::_retainSfdWord(uint16_t address,uint16_t value) noexcept {
  if (!_sfd.desiredValid || (_sfdWorking && _polling)) { return; }
  for (unsigned row=0; row<7; ++row) {
    uint16_t target=0,mask=0,expected=0;
    if (_sfdRowValue(row,target,mask,expected) && address==target) {
      if (_sfdWorking && !(_sfd.observedMask & (1U<<row))) { return; }
      _sfd.observed[row]=value;
      _sfd.observedMask|=static_cast<uint8_t>(1U<<row);
      if ((value^expected)&mask) {
        _sfd.trust=ConfigurationTrust::DIRTY;
        _sfdRestartVerified=false;
        if (_sfdWorking) { _result.mismatch={true,true,31,address,mask,expected,value}; }
      }
      return;
    }
  }
}

void DP8382x::_nextSfdRow() noexcept {
  uint16_t address=0,mask=0,value=0;
  while (_sfdRow<7 && !_sfdRowValue(_sfdRow,address,mask,value)) { ++_sfdRow; }
  if (_sfdRow==7) { _sfdStep=SfdStep::RESTART; }
  else {
    // Enabling RXFCFG1 sets the selector itself. Read it through the collector.
    if (_sfdVerifyOnly || (_sfdRow==6 && _sfd.desired.accuracyAid)) { _sfdStep=SfdStep::VERIFY; }
    else { _sfdStep=_sfdRow==5 ? SfdStep::HARVEST : SfdStep::APPLY; }
  }
}

MdioBatch DP8382x::_sfdBatch() const noexcept {
  MdioBatch batch;
  if (_sfdStep==SfdStep::HARVEST) {
    batch=_mmdBatch(0x04A1,FrameKind::READ,0);
    batch.frames[batch.frameCount++]={FrameKind::READ,0x13,0,0,NO_READ_INDEX};
    return batch;
  }
  if (_sfdStep==SfdStep::CROSSING) {
    batch.frameCount=1;
    batch.frames[0]={FrameKind::READ,0x13,0,0,NO_READ_INDEX};
    return batch;
  }
  if (_sfdStep==SfdStep::MODE || _sfdStep==SfdStep::RESTART || _sfdStep==SfdStep::WAIT) {
    batch.frameCount=1;
    batch.frames[0]={_sfdStep==SfdStep::RESTART ? FrameKind::WRITE : FrameKind::READ,
        static_cast<uint8_t>(_sfdStep==SfdStep::MODE ? 0x17 : 0x1F),
        static_cast<uint16_t>(_sfdStep==SfdStep::RESTART ? 0x4000 : 0),0,NO_READ_INDEX};
    return batch;
  }
  if (_sfdStep==SfdStep::TX_ER || _sfdStep==SfdStep::PTP_INPUT) {
    return _mmdBatch(_sfdStep==SfdStep::TX_ER ? 0x04D0 : 0x003F,FrameKind::READ,0);
  }
  if (_sfdStep==SfdStep::WAKE || _sfdStep==SfdStep::SELECTOR) {
    return _mmdBatch(_sfdStep==SfdStep::WAKE ? 0x04A0 : 0x04A1,FrameKind::READ,0);
  }
  uint16_t address=0,mask=0,value=0;
  _sfdRowValue(_sfdRow,address,mask,value);
  if (_sfdStep==SfdStep::VERIFY) { return _mmdBatch(address,FrameKind::READ,0); }
  // The documented exceptional whole word has no general raw-write permission.
  if (_sfdRow==4 || _sfdRow==6) { return _mmdBatch(address,FrameKind::WRITE,value); }
  if (_sfdRow==5) {
    batch=_wakeControlBatch(mask,value,false);
    if (!_wake.desiredValid) { batch.frames[4].requiredMask=0x0023; }
    return batch;
  }
  batch=_mmdBatch(address,FrameKind::READ,0);
  batch.frameCount=5;
  batch.frames[4]={FrameKind::WRITE,0x0E,value,static_cast<uint16_t>(~mask),3};
  return batch;
}

void DP8382x::_sfdPassCost(uint32_t& frames,uint32_t& calls) const noexcept {
  const auto step=_sfdWorking ? _sfdStep : SfdStep::MODE;
  const unsigned firstRow=_sfdWorking ? _sfdRow : 0;
  const bool verifyOnly=_sfdWorking && _sfdVerifyOnly;
  frames=calls=0;
  if (step==SfdStep::MODE) { ++frames; ++calls; }
  if (step<=SfdStep::TX_ER) { frames+=4; ++calls; }
  if (step<=SfdStep::PTP_INPUT) { frames+=4; ++calls; }
  const bool acquire=_sfd.desired.accuracyAid && !_sfdOwnsWake && !_wake.desiredValid;
  if (acquire && step<=SfdStep::SELECTOR) {
    if (step<=SfdStep::WAKE) { frames+=4; ++calls; }
    frames+=4; ++calls;
  }
  if (step<=SfdStep::VERIFY) {
    for (unsigned row=firstRow;row<7;++row) {
      if ((row==2 && !(_sfdMuxOwned&1U)) || (row==3 && !(_sfdMuxOwned&2U)) ||
          (row>=5 && !_sfd.desired.accuracyAid && !_sfdOwnsWake)) { continue; }
      frames+=4; ++calls;
      if (!verifyOnly && !(row==firstRow && step==SfdStep::VERIFY) &&
          !(row==6 && _sfd.desired.accuracyAid)) {
        if (row==5 && (firstRow<5 || step<=SfdStep::HARVEST)) { frames+=5; ++calls; }
        frames+=row==4 || row==6 ? 4U : 5U; ++calls;
      }
    }
  }
  if (!verifyOnly) {
    if ((_sfd.desired.accuracyAid || _sfdOwnsWake) && step<=SfdStep::CROSSING) { ++frames; ++calls; }
    ++frames; ++calls;
    if (step!=SfdStep::WAIT) { ++frames; ++calls; }
  }
}

Status DP8382x::_admitSfd(const IoBudget& budget,uint64_t upper) const noexcept {
  const auto valid=_validateSfd(_sfd.desired);
  if (!valid.ok()) { return valid; }
  if (_sfdVerifyOnly && !_sfdRestartVerified) { return conflict("SFD configuration needs a completed restart"); }
  uint32_t frames,calls;
  _sfdPassCost(frames,calls);
  if (_operation.kind==OperationKind::SFD_CONFIGURE && _interruptTailPending) {
    uint32_t irqFrames,irqCalls;
    _interruptPassCost(false,irqFrames,irqCalls);
    frames+=irqFrames; calls+=irqCalls;
  }
  const auto& bounds=_config.transport.bounds;
  const uint64_t cost=uint64_t{frames}*bounds.frameUs+uint64_t{calls}*(bounds.fixedUs+uint64_t{2}*bounds.clockLagUs)+
      (!_sfdVerifyOnly && _sfdStep!=SfdStep::WAIT ? _commandWaitUs() : 0U);
  if (budget.maxFrames<frames || upper>=budget.deadlineUs || cost>=budget.deadlineUs-upper) {
    return Status::Error(Err::OPERATION_TIMEOUT,"Insufficient SFD pass allowance");
  }
  return Status::Ok();
}

Status DP8382x::_advanceSfd(Status status,bool called,const MdioBatch& batch) noexcept {
  const auto last=static_cast<uint8_t>(batch.frameCount-1U);
  const auto& target=_transport.lastBatch.frames[last];
  const bool complete=called && _result.failingBatch.completedFrames==batch.frameCount;
  if (called && batch.frames[last].kind==FrameKind::WRITE) {
    const bool possible=complete || target.effectPossible || target.valueValid || _transport.violation!=TransportViolation::NONE;
    _result.mutationAttempted|=target.attempted;
    _result.mutationCompleted|=complete;
    _result.mutationPossible|=possible;
    if (_sfdStep==SfdStep::RESTART && possible) {
      _result.commandAccepted|=complete;
      _invalidateLink();
      const auto anchored=_anchorQuiet();
      if (status.ok()) { status=anchored; }
    }
  }
  if (_sfdStep == SfdStep::VERIFY && complete && target.valueValid) {
    _sfd.observed[_sfdRow] = target.value;
    _sfd.observedMask |= static_cast<uint8_t>(1U << _sfdRow);
  }
  if (!status.ok()) { return _finishOperation(status); }
  switch (_sfdStep) {
    case SfdStep::MODE:
      if (target.value & 0x0220U) { return _finishOperation(conflict("SFD requires live MII")); }
      _sfdStep=SfdStep::TX_ER;
      break;
    case SfdStep::TX_ER: {
      const auto path=target.value & 0x4060U;
      if ((path==0x4020U && _sfdUses(Pin::INT_PWRDN)) || (path==0x4040U && _sfdUses(Pin::COL))) {
        return _finishOperation(conflict("External MAC TX_ER is active on the selected pad"));
      }
      _sfdStep=SfdStep::PTP_INPUT;
      break;
    }
    case SfdStep::PTP_INPUT:
      if (((target.value & 0x0300U)==0x0200U && _sfdUses(Pin::INT_PWRDN)) ||
          ((target.value & 0x0300U)==0x0300U && _sfdUses(Pin::COL))) {
        return _finishOperation(conflict("PTPCFG assigns this pad to TX_ER"));
      }
      if (_sfd.desired.accuracyAid && !_wake.desiredValid && !_sfdOwnsWake) { _sfdStep=SfdStep::WAKE; }
      else { _nextSfdRow(); }
      break;
    case SfdStep::WAKE:
      if (target.value & 0x0023U) { return _finishOperation(conflict("Active filters require their wake owner")); }
      _sfdPriorEnable=(target.value & 0x0080U)!=0;
      _sfdStep=SfdStep::SELECTOR;
      break;
    case SfdStep::SELECTOR:
      _sfdPriorSelector=(target.value & 0x1000U)!=0;
      _sfdOwnsWake=true;
      _nextSfdRow();
      break;
    case SfdStep::HARVEST: _sfdStep=SfdStep::APPLY; break;
    case SfdStep::CROSSING:
      _interrupts.selector=(_sfd.observed[6]&0x1000U) ? InterruptSharedSource::WAKE : InterruptSharedSource::POLARITY;
      _sfdStep=SfdStep::RESTART;
      break;
    case SfdStep::APPLY: _sfdStep=SfdStep::VERIFY; break;
    case SfdStep::VERIFY: {
      uint16_t address=0,mask=0,value=0;
      _sfdRowValue(_sfdRow,address,mask,value);
      if (((value^target.value)&mask)!=0U) {
        _result.mismatch={true,true,31,address,mask,value,target.value};
        return _finishOperation(Status::Error(Err::CONFIG_MISMATCH,"SFD readback differs"));
      }
      ++_sfdRow;
      _nextSfdRow();
      if (_sfdRow==7 && address==0x04A1 && !_sfdVerifyOnly) {
        // The verified selector applies to future events after the ambiguous crossing is drained.
        _interrupts.selector=InterruptSharedSource::UNKNOWN;
        _sfdStep=SfdStep::CROSSING;
      }
      break;
    }
    case SfdStep::RESTART:
      _sfdStep=SfdStep::WAIT;
      _operation.phase=OperationPhase::WAIT;
      return _waitOperation();
    case SfdStep::WAIT:
      if (target.value&0x8000U) { return _finishOperation(conflict("Unexpected HARD reset during SFD restart")); }
      if (target.value&0x4000U) {
        const auto anchored=_anchorQuiet();
        return anchored.ok() ? _waitOperation() : _finishOperation(anchored);
      }
      _sfdRestartVerified=true;
      break;
  }
  if ((_sfdVerifyOnly && _sfdStep==SfdStep::RESTART) ||
      (_sfdStep==SfdStep::WAIT && batch.frames[0].kind==FrameKind::READ)) {
    _sfdMuxOwned=muxes(_sfd.desired);
    if (!_sfd.desired.accuracyAid) { _sfdOwnsWake=false; }
    if (!_sfdVerifyOnly && _operation.kind == OperationKind::SFD_CONFIGURE) { _result.protocolComplete=true; }
    _sfd.trust=ConfigurationTrust::VERIFIED;
    _sfdWorking=false;
    _result.persistentRestored=true;
    return _finishOperation(Status::Ok());
  }
  if (_sfdStep==SfdStep::RESTART) { _operation.phase=OperationPhase::COMMAND; }
  else if (_sfdStep==SfdStep::APPLY) { _operation.phase=OperationPhase::RESTORE; }
  else if (_sfdStep==SfdStep::VERIFY) { _operation.phase=OperationPhase::VERIFY; }
  return _operation.status;
}
} // namespace DP8382x
