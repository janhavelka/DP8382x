/// @file DP8382xWake.cpp
/// @brief Quiesced exact-part Magic Packet configuration and retained wake evidence.
#include <DP8382x/DP8382x.h>

namespace DP8382x {
namespace {
Status wakeConfig(const char* message) noexcept {
  return Status::Error(Err::INVALID_CONFIG,message,static_cast<int32_t>(ConfigDetail::SOURCE_GATE));
}
Status wakeBusy(BusyDetail detail) noexcept {
  return Status::Error(Err::BUSY,"Wake owner unavailable",static_cast<int32_t>(detail));
}
Status wakeSyntax(const WakeSettings& settings) noexcept {
  if (settings.route>WakeRoute::LED3 || settings.pulseWidth>3U) {
    return Status::Error(Err::INVALID_PARAM,"Invalid wake route or pulse encoding",static_cast<int32_t>(ParamDetail::ENUM_VALUE));
  }
  return Status::Ok();
}
// All three maps pack transmitted octet zero in the low lane. The DP83822
// pattern, four ignore masks and offset follow its six credential words.
uint16_t credentialWord(const WakeSettings& settings,const Dp83822WakeFilter& filter,uint8_t index) noexcept {
  if (index >= 38U) { return index == 42U ? filter.patternOffset : filter.ignoreMask[index - 38U]; }
  if (index >= 6U) {
    const unsigned offset = (index - 6U) * 2U;
    return static_cast<uint16_t>(filter.pattern[offset] | (uint16_t{filter.pattern[offset + 1U]} << 8U));
  }
  const auto* octets=index<3U?settings.mac:settings.password;
  const auto offset=static_cast<uint8_t>((index%3U)*2U);
  // SNLS647I tables 8-92..97 and SNLS783A tables 8-93..98: API octet 0 is transmitted first (datasheet MAC byte 5).
  return static_cast<uint16_t>(uint16_t{octets[offset]}|(uint16_t{octets[offset+1U]}<<8U));
}
// Masks exclude the clear action, reserved lanes and the unexplained Bit Mask Flag.
uint16_t controlMask(Variant variant) noexcept { return isDp83822(variant) ? 0xF7A3 : 0x17A1; }
uint16_t enableMask(Variant variant) noexcept { return isDp83822(variant) ? 0x00A3 : 0x00A1; }
uint16_t pinAddress(Variant variant,uint8_t pin) noexcept {
  return isDp83822(variant) ? (pin == 2U ? 0x0463 : 0x0462) : static_cast<uint16_t>(0x0303U + pin);
}
uint16_t pinMask(Variant variant,uint8_t pin) noexcept {
  return isDp83822(variant) && pin == 3U ? 0x0700 : 7;
}

void invalidateMatch(WakeSnapshot& wake,Dp83822WakeSnapshot& extended,unsigned index) noexcept {
  if (index < 6U) { wake.credentialValidMask &= static_cast<uint8_t>(~(1U << index)); }
  else if (index < 38U) { extended.patternValidMask &= ~(uint32_t{1} << (index - 6U)); }
  else if (index < 42U) { extended.ignoreValidMask &= static_cast<uint8_t>(~(1U << (index - 38U))); }
  else { extended.offsetValid = false; }
}

MdioBatch wakeRead(uint8_t address) noexcept {
  MdioBatch batch; batch.frameCount=1;
  batch.frames[0]={FrameKind::READ,address,0,0,NO_READ_INDEX}; return batch;
}
bool completePrefix(const MdioBatch& batch,const BatchResult& result,uint8_t last) noexcept {
  for (uint8_t i=0;i<=last;++i) {
    const auto& frame=result.frames[i];
    if (!frame.attempted || !frame.completed || frame.valueValid!=(batch.frames[i].kind==FrameKind::READ)) { return false; }
  }
  return true;
}
}

Status DP8382x::_validateWake(const WakeSettings& settings) const noexcept {
  const bool p22 = isDp83822(_config.variant);
  if (p22) {
    const auto board = _dp83822BoardStatus();
    if (!board.ok()) { return board; }
    if (_sfdOwnsWake || (_sfd.desiredValid && _sfd.desired.accuracyAid && !settings.enabled)) {
      return wakeConfig("Release the SFD accuracy aid before changing its wake enable");
    }
    if ((settings.route==WakeRoute::LED1 && _sfdUses(Dp83822SfdPin::GPIO1)) ||
        (settings.route==WakeRoute::LED2 && _sfdUses(Dp83822SfdPin::COL)) ||
        (settings.route==WakeRoute::INTERRUPT && _sfdUses(Dp83822SfdPin::INT_PWRDN))) {
      return wakeConfig("The SFD owner uses the requested wake pad");
    }
  }
  const auto syntax=wakeSyntax(settings); if (!syntax.ok()) { return syntax; }
  if (!settings.maintenanceAdmitted || !settings.receiveTrafficQuiesced) {
    return wakeConfig("Wake settings require quiesced receive traffic and maintenance admission");
  }
  if (_config.variant==Variant::DP83825I) {
    if (settings.route==WakeRoute::LED1) { return Status::Error(Err::UNSUPPORTED,"DP83825I has no LED1 wake route"); }
    if (settings.route==WakeRoute::LED2) { const auto admission=_admitPin2Output(); if (!admission.ok()) { return admission; } }
  }
  if (!isA(_config.variant) && (settings.route==WakeRoute::LED0 || (!p22 && settings.route==WakeRoute::LED3))) {
    return Status::Error(Err::UNSUPPORTED,"Wake pin route lacks admitted GPIO capability",static_cast<int32_t>(ConfigDetail::SOURCE_GATE));
  }
  if (settings.enabled && _interrupts.desiredValid && _interrupts.desired.sharedSource!=InterruptSharedSource::WAKE) {
    return wakeConfig("Enabled WoL conflicts with the owned polarity interrupt source");
  }
  if (_pins.desiredValid) {
    for (uint8_t i=0;i<4U;++i) {
      if (_pins.desired.pins[i].function==PinFunction::WAKE &&
          ledIndex(settings.route)!=i) {
        return wakeConfig("Release the dependent pin profile before moving the wake route");
      }
    }
  }
  if (settings.route==WakeRoute::STATUS_ONLY) { return Status::Ok(); }
  const uint8_t directPin=ledIndex(settings.route);
  if (p22 && _eee.desiredValid &&
      ((directPin==2U && _eee.desired.txErPin==Dp83822TxErPin::COL) ||
       (settings.route==WakeRoute::INTERRUPT && _eee.desired.txErPin==Dp83822TxErPin::INT_PWRDN))) {
    return wakeConfig("TX_ER already owns the requested wake pad");
  }
  if (p22 && directPin < 4U) {
    const bool gpio3 = directPin == 3U;
    const auto mask = pinMask(_config.variant,directPin);
    Dp83822Straps straps;
    if ((directPin == 1U && (!settings.led1ClockUnused || _config.dp83822SignalDetectWired ||
        (decodeDp83822Straps(_straps,straps) && straps.signalDetect))) ||
        (directPin == 2U && _config.interface == MacInterface::MII && !settings.colUnused) ||
        (gpio3 && (_config.interface != MacInterface::RMII || _p22MuxValid)) ||
        (_interface.desiredValid && _interface.desired.gpioClock[directPin - 1U] != Dp83822ClockSource::UNOWNED)) {
      return wakeConfig("DP83822 wake output conflicts with data, signal detect, clock or COL ownership");
    }
    const uint16_t wakeMux = gpio3 ? 0x0200 : 2;
    if (directPin != 2U && ((wakeMux ^ _config.dp83822Ioctrl1OwnedValue) & mask & _config.dp83822Ioctrl1OwnedMask)) {
      return wakeConfig("DP83822 wake output conflicts with board IOCTRL1 ownership");
    }
  }
  if (_interface.desiredValid &&
      ((isA(_config.variant) && directPin==0U && _interface.desired.clockOutput!=ClockOutput::UNOWNED) ||
       (directPin==1U && _interface.desired.clockOutput==ClockOutput::CLKOUT25) ||
       (directPin==2U && _interface.desired.collisionFullDuplex))) {
    return wakeConfig("Wake route conflicts with the interface clock/COL owner");
  }
  if (directPin<4U && _pins.desiredValid &&
      _pins.desired.pins[directPin].function!=PinFunction::UNOWNED &&
      _pins.desired.pins[directPin].function!=PinFunction::WAKE) {
    return wakeConfig("Wake route conflicts with the owned pin profile");
  }
  if (!settings.pinAvailable) { return wakeConfig("Wake output requires explicit pin ownership"); }
  if (settings.route==WakeRoute::INTERRUPT) {
    if (!_interrupts.desiredValid || !_interrupts.desired.globalEnable || (_interrupts.desired.misr2Mask&2U)==0U ||
        ((_identity.mode==OperatingMode::ENHANCED || _config.variant==Variant::DP83825I || p22) && !_interrupts.desired.outputEnable) ||
        _interrupts.desired.sharedSource!=InterruptSharedSource::WAKE ||
        ((_operation.kind==OperationKind::WOL_CONFIGURE || !_wakeWorking) && _interrupts.trust!=ConfigurationTrust::VERIFIED)) {
      return wakeConfig("Wake IRQ requires an owned enabled and verified task27 wake route");
    }
    return _validateInterruptSettings(_interrupts.desired);
  }
  if (!p22 && _eee.desiredValid && _eee.desired.enabled && settings.route==WakeRoute::LED1) {
    return wakeConfig("Disable EEE before conflicting LED1 clock/wake routing");
  }
  if (_identity.mode==OperatingMode::BASIC && (directPin==2U || directPin==3U)) {
    return Status::Error(Err::UNSUPPORTED,"BASIC exposes only LED0 and LED1");
  }
  if (_identity.mode==OperatingMode::ENHANCED && settings.route==WakeRoute::LED1 && !settings.led1ClockUnused) {
    return wakeConfig("LED1 clock consumer conflicts with wake output");
  }
  if (_identity.mode==OperatingMode::ENHANCED && settings.route==WakeRoute::LED2 &&
      _config.interface==MacInterface::MII && !settings.colUnused) {
    return wakeConfig("MII COL consumer conflicts with LED2 wake output");
  }
  if (directPin==3U && _config.interface==MacInterface::MII && !settings.crsUnused) {
    return wakeConfig("MII CRS consumer conflicts with LED3 wake output");
  }
  if (_interrupts.desiredValid && directPin==ledIndex(_interrupts.desired.pin)) {
    return wakeConfig("Wake GPIO and interrupt owner require different pin functions");
  }
  return Status::Ok();
}

Status DP8382x::startConfigureWake(const WakeSettings& settings,const OperationBudget& budget,OperationToken& token) noexcept {
  return _startConfigureWake(settings,{},budget,token);
}

Status DP8382x::startConfigureDp83822Wake(const Dp83822WakeSettings& settings,const OperationBudget& budget,OperationToken& token) noexcept {
  if (!_bound) { return Status::Error(Err::NOT_BOUND,"No transport binding"); }
  if (!isDp83822(_config.variant)) { return _unsupportedFeature(); }
  if (settings.filter.patternOffset > 63U || settings.filter.bitNibbleSwap > 3U) {
    return Status::Error(Err::INVALID_PARAM,"Invalid wake offset or octet encoding",static_cast<int32_t>(ParamDetail::VALUE_WIDTH));
  }
  if (settings.wake.enabled && settings.wake.secureOn && !settings.filter.magicMatch) {
    return wakeConfig("Secure-ON requires an enabled Magic packet comparator");
  }
  return _startConfigureWake(settings.wake,settings.filter,budget,token);
}

Status DP8382x::_startConfigureWake(const WakeSettings& settings,const Dp83822WakeFilter& filter,
                                    const OperationBudget& budget,OperationToken& token) noexcept {
  auto status=wakeSyntax(settings); if (!status.ok()) { return status; }
  if (budget.pollIntervalUs==0U || budget.maxStalledPolls==0U) {
    return Status::Error(Err::INVALID_PARAM,"Invalid wake budget",static_cast<int32_t>(ParamDetail::BUDGET_RANGE));
  }
  if (!_bound) { return Status::Error(Err::NOT_BOUND,"No transport binding"); }
  if (_active || _polling || _operation.state==OperationState::RUNNING) { return wakeBusy(BusyDetail::OPERATION_ACTIVE); }
  if (_operation.state==OperationState::RESULT_PENDING) { return wakeBusy(BusyDetail::RESULT_PENDING); }
  if (_transport.clockInvalid) { return Status::Error(Err::INVALID_CONFIG,"Clock contract failed",static_cast<int32_t>(ConfigDetail::CLOCK_CONTRACT)); }
  if (_operation.cleanupOwed || _operation.temporaryMayBeActive) { return wakeBusy(BusyDetail::CLEANUP_REQUIRED); }
  if (!_initialized || !capabilities().valid) { return Status::Error(Err::NOT_INITIALIZED,"Initialize before wake configuration"); }
  status=_validateWake(settings); if (!status.ok()) { return status; }
  if (!_otherControlsVerified(OperationKind::WOL_CONFIGURE)) { return wakeConfig("Verify other owned controls first"); }
  if (budget.io.maxFrames==0U || budget.io.deadlineUs==0U) {
    return Status::Error(Err::OPERATION_TIMEOUT,"Empty wake allowance",static_cast<int32_t>(budget.io.maxFrames==0U?TimeoutDetail::FRAME_BUDGET:TimeoutDetail::DEADLINE));
  }
  _beginOperation(OperationKind::WOL_CONFIGURE,budget);
  _p22Wake.desired=filter;
  _wake.desired=settings; _wake.desiredValid=true;
  if (_wakeCredentialWords()==3U) { _wake.credentialValidMask&=7U; }
  _wake.trust=ConfigurationTrust::DIRTY; _wake.observedStale=true;
  _wakeTailPending=false; _wakeVerifyOnly=false;
  _setWakeStep(WakeStep::IDENTIFY);
  token=_operation.token; return _operation.status;
}

Status DP8382x::acknowledgeWake(const OperationBudget& budget,OperationToken& token) noexcept {
  if (budget.pollIntervalUs==0U || budget.maxStalledPolls==0U) {
    return Status::Error(Err::INVALID_PARAM,"Invalid wake acknowledgement budget",static_cast<int32_t>(ParamDetail::BUDGET_RANGE));
  }
  if (!_bound) { return Status::Error(Err::NOT_BOUND,"No transport binding"); }
  if (_active || _polling || _operation.state==OperationState::RUNNING) { return wakeBusy(BusyDetail::OPERATION_ACTIVE); }
  if (_operation.state==OperationState::RESULT_PENDING) { return wakeBusy(BusyDetail::RESULT_PENDING); }
  if (_transport.clockInvalid) { return Status::Error(Err::INVALID_CONFIG,"Clock contract failed",static_cast<int32_t>(ConfigDetail::CLOCK_CONTRACT)); }
  if (_operation.cleanupOwed || _operation.temporaryMayBeActive) { return wakeBusy(BusyDetail::CLEANUP_REQUIRED); }
  if (!_initialized || !capabilities().valid) { return Status::Error(Err::NOT_INITIALIZED,"Initialize before wake acknowledgement"); }
  if (!_wake.desiredValid || !_wake.desired.levelMode || _wake.trust!=ConfigurationTrust::VERIFIED ||
      !_otherControlsVerified(OperationKind::NONE)) { return wakeConfig("Acknowledgement requires known owned level mode and verified controls"); }
  if (budget.io.maxFrames==0U || budget.io.deadlineUs==0U) {
    return Status::Error(Err::OPERATION_TIMEOUT,"Empty wake allowance",static_cast<int32_t>(budget.io.maxFrames==0U?TimeoutDetail::FRAME_BUDGET:TimeoutDetail::DEADLINE));
  }
  _beginOperation(OperationKind::WOL_ACKNOWLEDGE,budget);
  _wakeTailPending=false; _wakeVerifyOnly=false;
  _setWakeStep(WakeStep::IDENTIFY);
  token=_operation.token; return _operation.status;
}

uint16_t DP8382x::_wakeControl() const noexcept {
  const auto& settings=_wake.desired;
  const bool p22=isDp83822(_config.variant);
  const auto& filter=_p22Wake.desired;
  const uint16_t enabled=settings.enabled ? static_cast<uint16_t>(0x0080U |
      ((!p22 || filter.magicMatch) ? 1U : 0U) | ((p22 && filter.patternMatch) ? 2U : 0U)) : 0U;
  const uint16_t order=p22 ? static_cast<uint16_t>((uint32_t{filter.bitNibbleSwap} << 14U) |
      (filter.alternateSfd ? 0x2000U : 0U)) : uint16_t{0};
  return static_cast<uint16_t>((settings.crcGate?0x1000U:0U)|(uint32_t{settings.pulseWidth}<<9U)|
      (settings.levelMode?0x0100U:0U)|enabled|order|
      (settings.enabled && settings.secureOn?0x0020U:0U));
}
uint8_t DP8382x::_wakeCredentialWords() const noexcept {
  if (isDp83822(_config.variant)) { return 43U; } // 04A2..04CC in wire order.
  // SNLA261A authorizes 04A5..04A7 on DP83825I for the Secure-ON procedure.
  return _config.variant!=Variant::DP83825I || (_wake.desiredValid && _wake.desired.secureOn) ? 6U : 3U;
}
uint8_t DP8382x::_wakePin() const noexcept {
  if (_wake.desired.route==WakeRoute::INTERRUPT && _interrupts.desiredValid) {
    return ledIndex(_interrupts.desired.pin);
  }
  return ledIndex(_wake.desired.route);
}
uint16_t DP8382x::_wakePinFunction() const noexcept {
  return isDp83822(_config.variant) && _wakePin()==3U ? 0x0200 : _wake.desired.route==WakeRoute::INTERRUPT ? 4 : 2;
}
void DP8382x::_retainWakeControl(uint16_t value) noexcept {
  _wake.rawControl=value; _wake.controlValid=true;
  _wake.enabled=(value&0x0080U)!=0U; _wake.secureOn=(value&0x0020U)!=0U;
  _wake.magicMatch=(value&0x0001U)!=0U; _wake.crcGate=(value&0x1000U)!=0U;
  _wake.levelMode=(value&0x0100U)!=0U; _wake.pulseWidth=static_cast<uint8_t>((value>>9U)&3U);
}
void DP8382x::_retainWakeWord(uint16_t address,uint16_t value) noexcept {
  const bool pin=_wake.desiredValid && _wakePin()<4U && address==pinAddress(_config.variant,_wakePin());
  if (!pin && (address<0x04A0U || address>=0x04A2U+_wakeCredentialWords())) { return; }
  _wake.observedStale=true;
  uint16_t mask=0,expected=0;
  // A planned mux or credential update is safe only while all matching
  // functions remain disabled. An independent observation can revoke that proof.
  const bool rekeying=_wakeWorking && (_wakeStep==WakeStep::PIN_APPLY || _wakeStep==WakeStep::PIN_VERIFY ||
      _wakeStep==WakeStep::WRITE_CREDENTIAL || _wakeStep==WakeStep::VERIFY_CREDENTIAL);
  if (pin) { _wake.rawPinControl=value; _wake.pinControlValid=true; mask=pinMask(_config.variant,_wakePin()); expected=_wakePinFunction(); }
  else if (address==0x04A0U) {
    _retainWakeControl(value);
    mask=rekeying?enableMask(_config.variant):controlMask(_config.variant); expected=rekeying?0:_wakeControl();
  } else if (address>=0x04A2U) {
    const auto index=static_cast<uint8_t>(address-0x04A2U);
    if (index < 6U) {
      if (index < 3U) { _wake.rawMac[index]=value; } else { _wake.rawPassword[index-3U]=value; }
      _wake.credentialValidMask|=static_cast<uint8_t>(1U<<index);
    } else if (index < 38U) {
      _p22Wake.rawPattern[index-6U]=value;
      _p22Wake.patternValidMask|=uint32_t{1}<<(index-6U);
    } else if (index < 42U) {
      _p22Wake.rawIgnoreMask[index-38U]=value;
      _p22Wake.ignoreValidMask|=static_cast<uint8_t>(1U<<(index-38U));
    } else { _p22Wake.rawOffset=value; _p22Wake.offsetValid=true; }
    mask=index==42U?0x003F:0xFFFF;
    expected=credentialWord(_wake.desired,_p22Wake.desired,index);
  } else if (address==0x04A1U) {
    _wake.rawRxfs=value; _wake.rxfsValid=true;
    if (_wake.desired.enabled) { mask=0x1000; expected=0x1000; }
  }
  const bool contradiction=_wake.desiredValid && mask!=0U && (value&mask)!=expected;
  if (contradiction) {
    _wake.trust=ConfigurationTrust::DIRTY;
    if (_wakeWorking && _wakeStep==WakeStep::READ_CREDENTIAL && address>=0x04A2U) { _wakeCredentialsChanged=true; }
  }
  // A late external observation cannot erase an earlier verification phase.
  // Transient disable/read-before-write values are intentionally not compared here.
  if (contradiction && _wakeWorking && !_result.mismatch.valid &&
      (_wakeVerifyOnly || _operation.kind==OperationKind::WOL_ACKNOWLEDGE ||
       _wakeStep==WakeStep::READ_SELECTOR || _wakeStep==WakeStep::DRAIN_SELECTOR ||
       (rekeying && address==0x04A0U) ||
       (pin && (_wakeStep==WakeStep::PIN_VERIFY || (!_wakePinNeedsApply &&
          _wakeStep!=WakeStep::IDENTIFY && _wakeStep!=WakeStep::PIN_CLOCK && _wakeStep!=WakeStep::PIN_MUX))) ||
       (address>=0x04A2U && !_wakeCredentialsChanged && (_wakeStep==WakeStep::HARVEST_DISABLE ||
        _wakeStep==WakeStep::DISABLE || _wakeStep==WakeStep::VERIFY_DISABLE || rekeying)) ||
       (address>=0x04A2U && (_wakeStep==WakeStep::VERIFY_CREDENTIAL ||
        _wakeStep==WakeStep::HARVEST_APPLY || _wakeStep==WakeStep::APPLY || _wakeStep==WakeStep::VERIFY_CONTROL)))) {
    _result.mismatch={true,true,31,address,mask,expected,value};
  }
}
void DP8382x::_setWakeStep(WakeStep step) noexcept {
  _pinsWorking=false; _interfaceWorking=false; _qualityWorking=false;
  _wakeWorking=true; _eeeWorking=_powerWorking=_interruptWorking=_cableWorking=_bistWorking=_loopWorking=_configuring=false;
  _wakeStep=step; _operation.nextPollValid=false;
  _operation.phase=step==WakeStep::IDENTIFY?OperationPhase::IDENTIFY:OperationPhase::VERIFY;
  if (step==WakeStep::IDENTIFY) { _wakeExpectedMode=_identity.mode; _wakeWord=0; _wakeCredentialsChanged=false; _wakePinNeedsApply=false; }
}
void DP8382x::_wakePassCost(bool verifyOnly,uint32_t& frames,uint32_t& callbacks) const noexcept {
  frames=callbacks=0;
  if (!_wake.desiredValid) return;
  const auto pin=_wakePin();
  const uint32_t words=_wakeCredentialWords();
  if (_wakeWorking && _operation.kind==OperationKind::WOL_ACKNOWLEDGE && _wakeStep==WakeStep::IDENTIFY) {
    frames=25; callbacks=7; // ID, control, harvest, acknowledge, verify, selector, MISR2
  } else if (!_wakeWorking || _wakeStep==WakeStep::IDENTIFY) {
    frames=11U+4U*words; callbacks=4U+words; // ID, RXFCFG1, credentials, selector and MISR2
    if (pin<4U) { frames+=pin>=2U || isDp83822(_config.variant)?5U:4U; ++callbacks; }
    if (pin==1U && _identity.mode==OperatingMode::ENHANCED) { frames+=4; ++callbacks; }
    if (!_wakeWorking && !verifyOnly) {
      // Before HARD, detector/strap state and credential matches are unknown.
      // Reserve disable and final apply (harvest + RMW + readback each), all
      // owned credential writes/readbacks, and the selected mux when present.
      frames+=28U+8U*words; callbacks+=6U+2U*words;
      if (pin<4U) { frames+=9; callbacks+=2; }
    }
  } else if (_wakeStep==WakeStep::HARVEST_ACK) {
    frames=19; callbacks=5;
  } else if (_wakeStep==WakeStep::HARVEST_DISABLE || _wakeStep==WakeStep::HARVEST_APPLY ||
             _wakeStep==WakeStep::PIN_APPLY || (_wakeStep==WakeStep::WRITE_CREDENTIAL && _wakeWord==0U)) {
    // The preflight now pins the exact remaining sequence. Re-admit at every
    // first mutation category so scheduling lag cannot consume its deadline.
    frames=5; callbacks=2; // READ_SELECTOR and DRAIN_SELECTOR
    const bool disable=_wakeStep==WakeStep::HARVEST_DISABLE;
    const bool applying=_wakeStep==WakeStep::HARVEST_APPLY;
    if (disable) { frames+=14; callbacks+=3; }
    if (!applying && _wakePinNeedsApply) { frames+=9; callbacks+=2; }
    if (!applying && _wakeCredentialsChanged) { frames+=8U*words; callbacks+=2U*words; }
    const uint16_t retain=static_cast<uint16_t>(controlMask(_config.variant) & (disable?~enableMask(_config.variant):0xFFFF));
    const uint16_t control=static_cast<uint16_t>(_wake.rawControl & retain);
    if (applying || control!=_wakeControl()) { frames+=14; callbacks+=3; }
  } else return;
  if (_wakeWorking && (_operation.kind==OperationKind::WOL_CONFIGURE || (isDp83822(_config.variant) && _operation.kind==OperationKind::WOL_ACKNOWLEDGE)) && _interruptTailPending) {
    uint32_t irqFrames=0,irqCallbacks=0;
    _interruptPassCost(!isDp83822(_config.variant),irqFrames,irqCallbacks);
    frames+=irqFrames; callbacks+=irqCallbacks;
  }
}

MdioBatch DP8382x::_wakeBatch() const noexcept {
  switch (_wakeStep) {
    case WakeStep::IDENTIFY: {
      auto batch=wakeRead(2); batch.frameCount=2; batch.frames[1]={FrameKind::READ,3,0,0,NO_READ_INDEX}; return batch;
    }
    case WakeStep::PIN_CLOCK: return _mmdBatch(0x0308,FrameKind::READ,0);
    case WakeStep::PIN_MUX: case WakeStep::PIN_VERIFY: {
      auto batch=_mmdBatch(pinAddress(_config.variant,_wakePin()),FrameKind::READ,0);
      if (_wakeStep==WakeStep::PIN_MUX && (_wakePin()>=2U || isDp83822(_config.variant))) {
        batch.frames[batch.frameCount++]={FrameKind::READ,0x17,0,0,NO_READ_INDEX};
      }
      return batch;
    }
    case WakeStep::PIN_APPLY: {
      auto batch=_mmdBatch(pinAddress(_config.variant,_wakePin()),FrameKind::READ,0); batch.frameCount=5;
      // Only the documented GPIO function field belongs to this narrow owner.
      batch.frames[4]={FrameKind::WRITE,0x0E,_wakePinFunction(),static_cast<uint16_t>(~pinMask(_config.variant,_wakePin())),3}; return batch;
    }
    case WakeStep::READ_CONTROL: case WakeStep::VERIFY_DISABLE: case WakeStep::VERIFY_CONTROL:
      return _mmdBatch(0x04A0,FrameKind::READ,0);
    case WakeStep::READ_CREDENTIAL: case WakeStep::VERIFY_CREDENTIAL:
      return _mmdBatch(static_cast<uint16_t>(0x04A2U+_wakeWord),FrameKind::READ,0);
    case WakeStep::WRITE_CREDENTIAL:
      return _mmdBatch(static_cast<uint16_t>(0x04A2U+_wakeWord),FrameKind::WRITE,credentialWord(_wake.desired,_p22Wake.desired,_wakeWord));
    case WakeStep::HARVEST_DISABLE: case WakeStep::HARVEST_APPLY: case WakeStep::HARVEST_ACK: {
      auto batch=_mmdBatch(0x04A1,FrameKind::READ,0); batch.frameCount=5;
      batch.frames[4]={FrameKind::READ,0x13,0,0,NO_READ_INDEX}; return batch;
    }
    case WakeStep::DISABLE: return _wakeControlBatch(enableMask(_config.variant),0,false);
    case WakeStep::APPLY: return _wakeControlBatch(controlMask(_config.variant),_wakeControl(),false);
    case WakeStep::ACK: {
      if (!isDp83822(_config.variant)) { return _wakeControlBatch(0,0,true); }
      auto batch=_wakeControlBatch(controlMask(_config.variant),_wakeControl(),true);
      batch.frames[4].requiredMask=controlMask(_config.variant);
      batch.frames[4].requiredValue=_wakeControl();
      return batch;
    }
    case WakeStep::READ_SELECTOR: return _mmdBatch(0x04A1,FrameKind::READ,0);
    case WakeStep::DRAIN_SELECTOR: return wakeRead(0x13);
  }
  return {};
}

Status DP8382x::_advanceWake(Status status,bool called,const MdioBatch& batch) noexcept {
  const bool ack=_operation.kind==OperationKind::WOL_ACKNOWLEDGE;
  const uint8_t last=static_cast<uint8_t>(batch.frameCount-1U);
  const bool complete=called && _result.failingBatch.completedFrames==batch.frameCount;
  const uint16_t value=complete?_transport.lastBatch.frames[_wakeStep==WakeStep::PIN_MUX?3U:last].value:0;
  // Keep raw history, but never reuse an older word as the result of this
  // requested acquisition. Valid prefixes survive a later write/release error.
  const bool targetRead=called && batch.frameCount>=4U && batch.frames[3].kind==FrameKind::READ &&
      completePrefix(batch,_transport.lastBatch,3);
  if (batch.frameCount>=4U && batch.frames[3].kind==FrameKind::READ && !targetRead) {
    const auto address=batch.frames[1].value;
    if (address==0x04A0U) { _wake.controlValid=false; }
    else if (address>=0x04A2U && address<0x04A2U+_wakeCredentialWords()) {
      invalidateMatch(_wake,_p22Wake,address-0x04A2U);
    } else if (_wakePin()<4U && address==pinAddress(_config.variant,_wakePin())) { _wake.pinControlValid=false; }
    else if (address==0x04A1U) { _wake.rxfsValid=false; }
  }
  if ((_wakeStep==WakeStep::HARVEST_DISABLE || _wakeStep==WakeStep::HARVEST_APPLY ||
       _wakeStep==WakeStep::HARVEST_ACK || _wakeStep==WakeStep::DRAIN_SELECTOR) && !complete) {
    _wake.misr2Valid=false;
  }
  if (called && batch.frames[last].kind==FrameKind::WRITE) {
    const auto& target=_transport.lastBatch.frames[last];
    _result.mutationAttempted|=target.attempted;
    _result.mutationCompleted|=complete;
    _result.mutationPossible|=target.effectPossible || target.completed || target.valueValid || _transport.violation!=TransportViolation::NONE;
  }
  if (targetRead) {
    const auto raw=_transport.lastBatch.frames[3].value;
    if (_wakeStep==WakeStep::READ_CONTROL || _wakeStep==WakeStep::VERIFY_DISABLE || _wakeStep==WakeStep::VERIFY_CONTROL ||
        _wakeStep==WakeStep::DISABLE || _wakeStep==WakeStep::APPLY || _wakeStep==WakeStep::ACK) {
      _retainWakeControl(raw); _wake.observedStale=true;
    }
    if (_wakeStep==WakeStep::READ_CREDENTIAL || _wakeStep==WakeStep::VERIFY_CREDENTIAL) {
      _retainWakeWord(static_cast<uint16_t>(0x04A2U+_wakeWord),raw);
    }
    if (_wakeStep==WakeStep::HARVEST_DISABLE || _wakeStep==WakeStep::HARVEST_APPLY ||
        _wakeStep==WakeStep::HARVEST_ACK || _wakeStep==WakeStep::READ_SELECTOR) {
      _wake.rawRxfs=raw; _wake.rxfsValid=true;
    }
    uint16_t mask=0,expected=0;
    if (_wakeStep==WakeStep::VERIFY_DISABLE) { mask=enableMask(_config.variant); }
    else if (_wakeStep==WakeStep::VERIFY_CONTROL || (_wakeStep==WakeStep::READ_CONTROL && (_wakeVerifyOnly || ack)) ||
             _wakeStep==WakeStep::ACK) { mask=controlMask(_config.variant); expected=_wakeControl(); }
    if (mask!=0U && (raw&mask)!=expected) {
      _wake.trust=ConfigurationTrust::DIRTY;
      if (!_result.mismatch.valid) { _result.mismatch={true,true,31,0x04A0,mask,expected,raw}; }
    }
  }
  if (complete && (_wakeStep==WakeStep::HARVEST_DISABLE || _wakeStep==WakeStep::HARVEST_APPLY ||
      _wakeStep==WakeStep::HARVEST_ACK || _wakeStep==WakeStep::DRAIN_SELECTOR)) {
    _wake.rawMisr2=value; _wake.misr2Valid=true;
  }
  if (!status.ok()) { return _finishOperation(status); }
  if (_result.mismatch.valid) { return _finishOperation(Status::Error(Err::CONFIG_MISMATCH,"Wake readback mismatch")); }
  const auto afterPins=[&]() noexcept { _setWakeStep(WakeStep::READ_CONTROL); };
  const auto afterDisable=[&]() noexcept {
    _wakeWord=0;
    _setWakeStep(_wakePinNeedsApply?WakeStep::PIN_APPLY:_wakeCredentialsChanged?WakeStep::WRITE_CREDENTIAL:
        (_wake.rawControl&controlMask(_config.variant))==_wakeControl()?WakeStep::READ_SELECTOR:WakeStep::HARVEST_APPLY);
  };
  switch (_wakeStep) {
    case WakeStep::IDENTIFY: {
      if (_wakeExpectedMode!=OperatingMode::UNKNOWN && _wakeExpectedMode!=_identity.mode) {
        return _finishOperation(Status::Error(Err::INVALID_CONFIG,"Identity changed during wake procedure",static_cast<int32_t>(ConfigDetail::DEVICE_INVALIDATED)));
      }
      if (!_initialized && (_operation.kind==OperationKind::WOL_CONFIGURE || ack)) { return _finishOperation(wakeConfig("Initialize before wake mutation")); }
      const auto valid=_validateWake(_wake.desired); if (!valid.ok()) { return _finishOperation(valid); }
      if (ack) { afterPins(); }
      else if (_wakePin()==1U && _identity.mode==OperatingMode::ENHANCED) { _setWakeStep(WakeStep::PIN_CLOCK); }
      else if (_wakePin()<4U) { _setWakeStep(WakeStep::PIN_MUX); }
      else { afterPins(); }
      break;
    }
    case WakeStep::PIN_CLOCK:
      if ((value&1U)==0U) { return _finishOperation(wakeConfig("LED1 clock output remains active")); }
      _setWakeStep(WakeStep::PIN_MUX); break;
    case WakeStep::PIN_MUX: {
      if (_config.variant==Variant::DP83825I && _clockRoleMismatch().valid) {
        return _finishOperation(wakeConfig("RMII clock role changed before wake routing"));
      }
      if (!isDp83822(_config.variant) && _config.variant!=Variant::DP83825I && _wakePin()>=2U &&
          (_transport.lastBatch.frames[4].value&0x0020U)!=(_config.interface==MacInterface::RMII?0x0020U:0U)) {
        return _finishOperation(wakeConfig("Observed interface differs from LED2 wake wiring"));
      }
      if (isDp83822(_config.variant)) {
        const auto rcsr=_transport.lastBatch.frames[4].value;
        const auto mode=(rcsr&0x0200U)?MacInterface::RGMII:(rcsr&0x0020U)?MacInterface::RMII:MacInterface::MII;
        if (mode!=_config.interface || (mode==MacInterface::RMII && _config.rmiiClock!=RmiiClock::UNSPECIFIED &&
            ((rcsr&0x0080U)!=0U)!=(_config.rmiiClock==RmiiClock::FOLLOWER_50MHZ))) {
          return _finishOperation(wakeConfig("Observed RCSR differs from DP83822 wake wiring"));
        }
      }
      _wakePinNeedsApply=(value&pinMask(_config.variant,_wakePin()))!=_wakePinFunction();
      // Restoration reaches this owner ahead of IRQ. It restores the common mux
      // with the detector disabled; the later IRQ pass verifies the same row.
      const bool dependent=_wake.desired.route==WakeRoute::INTERRUPT && _operation.kind==OperationKind::WOL_CONFIGURE;
      if ((_wakeVerifyOnly || dependent) && _wakePinNeedsApply) {
        _result.mismatch={true,true,31,pinAddress(_config.variant,_wakePin()),pinMask(_config.variant,_wakePin()),_wakePinFunction(),value};
        return _finishOperation(Status::Error(Err::CONFIG_MISMATCH,"Wake pin function differs"));
      }
      afterPins(); break;
    }
    case WakeStep::PIN_APPLY: _setWakeStep(WakeStep::PIN_VERIFY); break;
    case WakeStep::PIN_VERIFY:
      if ((value&pinMask(_config.variant,_wakePin()))!=_wakePinFunction()) {
        _result.mismatch={true,true,31,pinAddress(_config.variant,_wakePin()),pinMask(_config.variant,_wakePin()),_wakePinFunction(),value};
        return _finishOperation(Status::Error(Err::CONFIG_MISMATCH,"Wake pin function readback mismatch"));
      }
      _wakePinNeedsApply=false; afterDisable(); break;
    case WakeStep::READ_CONTROL:
      if (ack) { _setWakeStep(WakeStep::HARVEST_ACK); }
      else { _wakeWord=0; _wakeCredentialsChanged=false; _setWakeStep(WakeStep::READ_CREDENTIAL); }
      break;
    case WakeStep::READ_CREDENTIAL:
      if (++_wakeWord<_wakeCredentialWords()) { _setWakeStep(WakeStep::READ_CREDENTIAL); }
      else if (_wakeVerifyOnly || (!_wakePinNeedsApply && !_wakeCredentialsChanged && (_wake.rawControl&controlMask(_config.variant))==_wakeControl())) { _setWakeStep(WakeStep::READ_SELECTOR); }
      else if ((_wake.rawControl&enableMask(_config.variant))!=0U) { _setWakeStep(WakeStep::HARVEST_DISABLE); }
      else { afterDisable(); }
      break;
    case WakeStep::HARVEST_DISABLE: _setWakeStep(WakeStep::DISABLE); break;
    case WakeStep::DISABLE: _setWakeStep(WakeStep::VERIFY_DISABLE); break;
    case WakeStep::VERIFY_DISABLE: afterDisable(); break;
    case WakeStep::WRITE_CREDENTIAL:
      if (++_wakeWord<_wakeCredentialWords()) { _setWakeStep(WakeStep::WRITE_CREDENTIAL); }
      else { _wakeWord=0; _setWakeStep(WakeStep::VERIFY_CREDENTIAL); }
      break;
    case WakeStep::VERIFY_CREDENTIAL:
      if (++_wakeWord<_wakeCredentialWords()) { _setWakeStep(WakeStep::VERIFY_CREDENTIAL); }
      else if ((_wake.rawControl&controlMask(_config.variant))==_wakeControl()) { _setWakeStep(WakeStep::READ_SELECTOR); }
      else { _setWakeStep(WakeStep::HARVEST_APPLY); }
      break;
    case WakeStep::HARVEST_APPLY: _setWakeStep(WakeStep::APPLY); break;
    case WakeStep::APPLY: _setWakeStep(WakeStep::VERIFY_CONTROL); break;
    case WakeStep::HARVEST_ACK: _setWakeStep(WakeStep::ACK); break;
    case WakeStep::ACK: _setWakeStep(WakeStep::VERIFY_CONTROL); break;
    case WakeStep::VERIFY_CONTROL: _setWakeStep(WakeStep::READ_SELECTOR); break;
    case WakeStep::READ_SELECTOR:
      if (_wake.desired.enabled && (_wake.rawRxfs&0x1000U)==0U) {
        _wake.trust=ConfigurationTrust::DIRTY;
        if (!_result.mismatch.valid) { _result.mismatch={true,true,31,0x04A1,0x1000,0x1000,_wake.rawRxfs}; }
        return _finishOperation(Status::Error(Err::CONFIG_MISMATCH,"WoL source selector differs"));
      }
      // Never relabel a pending event with a selector proved only afterward.
      _interrupts.selector=InterruptSharedSource::UNKNOWN;
      _setWakeStep(WakeStep::DRAIN_SELECTOR); break;
    case WakeStep::DRAIN_SELECTOR:
      _interrupts.selector=(_wake.rawRxfs&0x1000U)!=0U?InterruptSharedSource::WAKE:InterruptSharedSource::POLARITY;
      if (!ack) { _wake.trust=ConfigurationTrust::VERIFIED; }
      _wake.observedStale=false; _wake.timeValid=true; _wake.observedAtUs=_lastTimeUs+_config.transport.bounds.clockLagUs;
      _wake.lastStatus=Status::Ok(); _result.persistentRestored=true;
      if (_operation.kind!=OperationKind::VERIFY) { _initialized=true; }
      return _finishOperation(Status::Ok());
  }
  return _operation.status;
}

Status DP8382x::readWakeStatus(WakeSnapshot& snapshot,const IoBudget& budget) noexcept {
  if (isDp83822(_config.variant)) {
    const auto admission=_dp83822Ready();
    if (!admission.ok()) { return admission; }
  }
  if (!_bound) { return Status::Error(Err::NOT_BOUND,"No transport binding"); }
  if (_active || _polling) { return wakeBusy(BusyDetail::OPERATION_ACTIVE); }
  const auto fail=[&](Status status) noexcept {
    _wake.observedStale=true; _wake.lastStatus=status; return status;
  };
  const uint8_t statusPhase=1U+_wakeCredentialWords();
  const uint32_t frames=4U*(statusPhase+1U)+1U;
  if (budget.maxFrames<frames) { return fail(Status::Error(Err::OPERATION_TIMEOUT,"Wake observation exceeds frame budget",static_cast<int32_t>(TimeoutDetail::FRAME_BUDGET))); }
  if (_transport.clockInvalid) { return fail(Status::Error(Err::INVALID_CONFIG,"Clock contract failed",static_cast<int32_t>(ConfigDetail::CLOCK_CONTRACT))); }
  if (_stopped) { return fail(wakeBusy(BusyDetail::CONTROLLER_QUARANTINED)); }
  const auto quiet=_checkQuiet(); if (!quiet.ok()) { return fail(quiet); }
  uint64_t raw=0,upper=0;
  _active=true; const auto clock=_sampleTime(raw,upper); _active=false;
  if (!clock.ok()) { return fail(clock); }
  if (raw>=budget.deadlineUs) {
    return fail(Status::Error(Err::OPERATION_TIMEOUT,"Wake observation deadline expired",static_cast<int32_t>(TimeoutDetail::DEADLINE)));
  }
  const auto& bounds=_config.transport.bounds;
  const uint64_t bound=uint64_t{statusPhase+1U}*bounds.fixedUs+uint64_t{frames}*bounds.frameUs;
  if (upper>=budget.deadlineUs || bound>=budget.deadlineUs-upper) {
    return fail(Status::Error(Err::OPERATION_TIMEOUT,"Wake observation cannot fit",static_cast<int32_t>(TimeoutDetail::BOUND_ADMISSION)));
  }
  IoBudget remaining=budget;
  // This bounded pass samples detector/status words, not the separately owned
  // GPIO mux. Keep its raw historical word without publishing it as refreshed.
  _wake.pinControlValid=false;
  _wake.observedStale=true;
  for (uint8_t phase=0;phase<=statusPhase;++phase) {
    auto batch=_mmdBatch(phase==0U?0x04A0:phase==statusPhase?0x04A1:static_cast<uint16_t>(0x04A1U+phase),FrameKind::READ,0);
    if (phase==statusPhase) { batch.frameCount=5; batch.frames[4]={FrameKind::READ,0x13,0,0,NO_READ_INDEX}; }
    if (phase==0U) { _wake.controlValid=false; }
    else if (phase==statusPhase) { _wake.rxfsValid=false; _wake.misr2Valid=false; }
    else { invalidateMatch(_wake,_p22Wake,phase-1U); }
    bool called=false;
    const auto status=_execute(batch,remaining,&called,false,isDp83822(_config.variant)?Traffic::DP83822_OBSERVATION:Traffic::RAW,32,phase==0U?bound:0U);
    if (called && completePrefix(batch,_transport.lastBatch,3)) {
      const auto word=_transport.lastBatch.frames[3].value;
      if (phase==0U) {
        _retainWakeControl(word);
        if (_wake.desiredValid && (word&controlMask(_config.variant))!=_wakeControl()) { _wake.trust=ConfigurationTrust::DIRTY; }
      } else if (phase==statusPhase) { _wake.rawRxfs=word; _wake.rxfsValid=true; }
      else {
        _retainWakeWord(static_cast<uint16_t>(0x04A1U+phase),word);
      }
    }
    if (phase==statusPhase && called && completePrefix(batch,_transport.lastBatch,4)) {
      _wake.rawMisr2=_transport.lastBatch.frames[4].value; _wake.misr2Valid=true;
    }
    _wake.lastStatus=status;
    if (!status.ok()) { return status; }
    remaining.maxFrames-=batch.frameCount;
  }
  _wake.observedStale=false; _wake.timeValid=true; _wake.observedAtUs=_lastTimeUs+_config.transport.bounds.clockLagUs;
  snapshot=wakeSnapshot(); return Status::Ok();
}
WakeSnapshot DP8382x::wakeSnapshot() const noexcept {
  auto snapshot=_wake;
  if (snapshot.desiredValid && _wakePin()==1U && !_led1RouteVerified()) {
    snapshot.trust=ConfigurationTrust::DIRTY; snapshot.observedStale=true;
  }
  return snapshot;
}
} // namespace DP8382x
