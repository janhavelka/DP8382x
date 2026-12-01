/// @file DP8382xPins.cpp
/// @brief Exact-part LED/GPIO profiles and the shared bounded restoration pass.
#include <DP8382x/DP8382x.h>

namespace DP8382x {
namespace {
constexpr uint8_t PIN_ROWS=12;
Status pinConfig(const char* message) noexcept {
  return Status::Error(Err::INVALID_CONFIG,message,static_cast<int32_t>(ConfigDetail::SOURCE_GATE));
}
Status pinBusy(BusyDetail detail) noexcept {
  return Status::Error(Err::BUSY,"Pin owner unavailable",static_cast<int32_t>(detail));
}
Status pinTimeout(TimeoutDetail detail) noexcept {
  return Status::Error(Err::OPERATION_TIMEOUT,"Pin allowance exhausted",static_cast<int32_t>(detail));
}
Status pinSyntax(const PinSettings& settings) noexcept {
  if (settings.blinkCode>3U || (settings.availableMask&0xF0U)!=0U) {
    return Status::Error(Err::INVALID_PARAM,"Invalid pin/global encoding",static_cast<int32_t>(ParamDetail::ENUM_VALUE));
  }
  for (const auto& pin:settings.pins) {
    if (pin.function>PinFunction::DEFAULT_MUX || pin.source>LedSource::PRBS_ERROR ||
        pin.polarity>LedPolarity::ACTIVE_HIGH || pin.drive>LedDrive::HIGH) {
      return Status::Error(Err::INVALID_PARAM,"Invalid LED encoding",static_cast<int32_t>(ParamDetail::ENUM_VALUE));
    }
  }
  return Status::Ok();
}
bool collision(PinFunction function) noexcept {
  return function==PinFunction::COLLISION3 || function==PinFunction::COLLISION5 || function==PinFunction::COLLISION6;
}
bool carrier(PinFunction function) noexcept {
  return function==PinFunction::CARRIER_SENSE3 || function==PinFunction::CARRIER_SENSE5 || function==PinFunction::CARRIER_SENSE6;
}
bool constantLow(PinFunction function) noexcept {
  return function==PinFunction::LOW3 || function==PinFunction::LOW5 || function==PinFunction::LOW6;
}
uint16_t muxValue(PinFunction function) noexcept {
  switch (function) {
    case PinFunction::WAKE: return 2;
    case PinFunction::INTERRUPT: return 4;
    case PinFunction::LOW3: case PinFunction::CARRIER_SENSE3: case PinFunction::COLLISION3: return 3;
    case PinFunction::LOW5: case PinFunction::CARRIER_SENSE5: case PinFunction::COLLISION5: return 5;
    case PinFunction::LOW6: case PinFunction::CARRIER_SENSE6: case PinFunction::COLLISION6: return 6;
    case PinFunction::HIGH: return 7;
    default: return 0;
  }
}
int pinWord(uint16_t address, bool p22) noexcept {
  if (p22) {
    // First five indices are common. The last three observed registers are DP83822 specific.
    if (address == 0x0462) { return 5; }
    if (address == 0x0463) { return 6; }
    if (address == 0x000A) { return 7; }
    if (address >= 0x0302 && address <= 0x0306) { return -1; }
  }
  constexpr uint16_t addresses[]={0x0018,0x0019,0x0025,0x0460,0x0469,0x0302,0x0303,0x0304,0x0305,0x0306};
  for (unsigned i=0;i<10U;++i) { if (addresses[i]==address) { return static_cast<int>(i); } }
  return -1;
}
bool prefixComplete(const MdioBatch& batch,const BatchResult& receipt,uint8_t last) noexcept {
  for (uint8_t i=0;i<=last;++i) {
    const auto& frame=receipt.frames[i];
    if (!frame.attempted || !frame.completed || frame.valueValid!=(batch.frames[i].kind==FrameKind::READ)) { return false; }
  }
  return true;
}
}

Status DP8382x::_validatePins(const PinSettings& settings) const noexcept {
  const auto syntax=pinSyntax(settings); if (!syntax.ok()) { return syntax; }
  if (!settings.maintenanceAdmitted || !settings.macStopped || !settings.outputsQuiesced) {
    return pinConfig("Pin changes require stopped MAC and quiesced output admission");
  }
  if (isDp83822(_config.variant)) { return _validateDp83822Pins(settings); }
  if (settings.enhancedLinkOwned || settings.led0ActivityOwned) { return _unsupportedFeature(); }
  for (const auto& pin : settings.pins) {
    if (pin.function == PinFunction::DEFAULT_MUX) { return _unsupportedFeature(); }
  }
  const bool a=isA(_config.variant);
  const bool basic=_identity.mode==OperatingMode::BASIC;
  const bool p25 = _config.variant == Variant::DP83825I;
  if (p25) {
    if (settings.led1ClockOverride || settings.pins[1].function != PinFunction::UNOWNED ||
        settings.pins[3].function != PinFunction::UNOWNED) {
      return Status::Error(Err::UNSUPPORTED,"DP83825I provides LED0 and pin 2");
    }
    if (settings.pins[2].function != PinFunction::UNOWNED) {
      const auto admission = _admitPin2Output();
      if (!admission.ok()) { return admission; }
    }
  }
  if (a && settings.led1ClockOverride) { return pinConfig("IO_CFG1 bit 6 is reserved on DP83826A"); }
  if (_interface.desiredValid) {
    if (a && _interface.desired.clockOutput!=ClockOutput::UNOWNED &&
        settings.pins[0].function!=PinFunction::UNOWNED && settings.pins[0].function!=PinFunction::CLOCK) {
      return pinConfig("LED0 is owned by the interface clock output");
    }
    if (settings.led1ClockOverride && _interface.desired.clockOutput!=ClockOutput::UNOWNED) {
      return pinConfig("Interface owner already owns the LED1 clock override");
    }
    if (settings.pins[1].function!=PinFunction::UNOWNED && _interface.desired.clockOutput==ClockOutput::CLKOUT25) {
      return pinConfig("LED1 is owned as a clock output");
    }
    const auto role=settings.pins[2].function;
    if (_interface.desired.collisionFullDuplex && role!=PinFunction::UNOWNED && !collision(role)) {
      return pinConfig("Interface owner requires the MII COL output");
    }
  }
  if (basic && (settings.led0SwapOwned || settings.led1ClockOverride)) {
    return pinConfig("BASIC polarity override and clock selection remain source-gated");
  }
  if (settings.led0SwapOwned && settings.pins[0].function!=PinFunction::LED) {
    return pinConfig("LED0 swap requires ownership of LED0");
  }
  if (settings.led1ClockOverride && settings.pins[1].function==PinFunction::UNOWNED) {
    return pinConfig("Clock override requires ownership of LED1");
  }
  for (uint8_t i=0;i<4U;++i) {
    const auto& pin=settings.pins[i];
    if (pin.function!=PinFunction::LED && (pin.source!=LedSource::LINK ||
        pin.polarity!=LedPolarity::PRESERVE || pin.drive!=LedDrive::NORMAL)) {
      return pinConfig("LED-only controls require the LED function");
    }
    if (pin.function==PinFunction::UNOWNED) { continue; }
    if ((settings.availableMask&(1U<<i))==0U) { return pinConfig("Selected pin still has a board consumer"); }
    if ((basic && i>=2U) || (!a && !basic && _config.interface==MacInterface::MII && i==3U)) {
      return Status::Error(Err::UNSUPPORTED,"Pin is unavailable in the declared mode/interface");
    }
    if (pin.function==PinFunction::CLOCK && a && i==0U) {
      if (!_interface.desiredValid ||
          (_interface.desired.clockOutput!=ClockOutput::PLL && _interface.desired.clockOutput!=ClockOutput::RECOVERED) ||
          ((!_pinsWorking || _pinsDirect) && _interface.trust!=ConfigurationTrust::VERIFIED)) {
        return pinConfig("LED0 clock requires a verified interface clock owner");
      }
    } else if (pin.function==PinFunction::TX_ERROR || pin.function==PinFunction::CLOCK) {
      return Status::Error(Err::UNSUPPORTED,"Pin clock/TX_ER interpretation remains source-gated",static_cast<int32_t>(ConfigDetail::SOURCE_GATE));
    }
    if (!a && (i==0U || i==3U) && pin.function!=PinFunction::LED) {
      return Status::Error(Err::UNSUPPORTED,"Read-only pin mux cannot be reassigned",static_cast<int32_t>(ConfigDetail::SOURCE_GATE));
    }
    if ((basic && pin.polarity!=LedPolarity::PRESERVE) ||
        (!a && i==3U && (pin.polarity!=LedPolarity::PRESERVE || pin.drive!=LedDrive::NORMAL))) {
      return pinConfig("Polarity/drive is not programmable for this pin/mode");
    }
    if (collision(pin.function) && (i!=2U || _config.interface!=MacInterface::MII)) {
      return pinConfig("COL mux codes apply only to MII LED2");
    }
    if (pin.function==PinFunction::HIGH && !(i==2U || (a && (i==0U || i==3U)))) { return pinConfig("Constant-high mux unavailable on this pin"); }
    if (pin.function == PinFunction::LOW7 && !(p25 && i == 2U)) { return pinConfig("Mux 7 low requires DP83825I pin 2"); }
    if (constantLow(pin.function) && !(p25 && i==2U && pin.function!=PinFunction::LOW6) && (!a || i!=0U)) { return pinConfig("Constant-low encodings apply only to A LED0"); }
    if (carrier(pin.function) && (!a || i!=3U || _config.interface!=MacInterface::MII)) {
      return pinConfig("CRS mux codes apply only to A MII LED3");
    }
    if (a && i==3U && _config.interface==MacInterface::MII && !carrier(pin.function) && !settings.crsUnused) {
      return pinConfig("LED3 alternate output requires the MII CRS consumer stopped");
    }
    if (i==1U && ((!basic && !settings.led1ClockUnused) || (_eee.desiredValid && _eee.desired.enabled))) {
      return pinConfig("LED1 conflicts with a clock consumer or the owned EEE recipe");
    }
    if (i==2U && _config.interface==MacInterface::MII && !collision(pin.function) && !settings.colUnused) {
      return pinConfig("LED2 non-COL routing requires the MII COL consumer stopped");
    }
    const bool irqPin=_interrupts.desiredValid &&
        i==ledIndex(_interrupts.desired.pin);
    const bool wakePin=_wake.desiredValid &&
        i==ledIndex(_wake.desired.route);
    if ((irqPin && pin.function!=PinFunction::INTERRUPT) || (wakePin && pin.function!=PinFunction::WAKE)) {
      return pinConfig("Pin profile conflicts with an existing IRQ/WoL owner");
    }
    const bool direct=!_pinsWorking || _pinsDirect;
    if (pin.function==PinFunction::WAKE && (!wakePin || (direct && _wake.trust!=ConfigurationTrust::VERIFIED))) {
      return pinConfig("Configure the matching WoL source before its pin profile");
    }
    if (pin.function==PinFunction::INTERRUPT && (!irqPin || (direct && _interrupts.trust!=ConfigurationTrust::VERIFIED))) {
      return pinConfig("Configure the matching IRQ source before its pin profile");
    }
  }
  return Status::Ok();
}

// SNLS505H tables 5-1, 7-10 and 8-24/25/31/79/81/82/86. The four
// LED indices refer to LED_0, LED_1, COL and RX_D3. Only one pad can use MLED.
Status DP8382x::_validateDp83822Pins(const PinSettings& s) const noexcept {
  const auto board = _dp83822BoardStatus();
  if (!board.ok()) { return board; }
  const bool led0 = s.pins[0].function == PinFunction::LED;
  const bool mledCol = s.pins[2].function == PinFunction::LED;
  if ((led0 && mledCol) || (s.led0SwapOwned && !led0 && !mledCol) || s.led1ClockOverride) {
    return pinConfig("Incompatible DP83822 MLED or clock ownership");
  }
  Dp83822Straps straps{};
  decodeDp83822Straps(_straps,straps);
  for (unsigned pin = 0; pin < 4; ++pin) {
    const auto& setting = s.pins[pin];
    const auto role = setting.function;
    if (role != PinFunction::LED && (setting.source != LedSource::LINK ||
        setting.drive != LedDrive::NORMAL || setting.polarity != LedPolarity::PRESERVE)) {
      return pinConfig("Source, polarity and drive require an LED");
    }
    if (role == PinFunction::UNOWNED) { continue; }
    if (!(s.availableMask & (1U << pin))) { return pinConfig("Board owns the requested pad"); }
    if ((pin == 0 && _sfdUses(Dp83822SfdPin::LED0)) || (pin == 1 && _sfdUses(Dp83822SfdPin::GPIO1)) ||
        (pin == 2 && _sfdUses(Dp83822SfdPin::COL))) { return pinConfig("SFD owns the requested pad"); }
    if (pin == 0 && !led0) { return pinConfig("LED0 only admits MLED here"); }
    if (role != PinFunction::LED && role != PinFunction::LOW6 &&
        role != PinFunction::HIGH && role != PinFunction::DEFAULT_MUX) {
      return pinConfig("Use the owning DP83822 feature for this mux function");
    }
    if (pin == 1 && (!s.led1ClockUnused || straps.signalDetect || _config.dp83822SignalDetectWired)) {
      return pinConfig("GPIO1 is required for clock or signal detect");
    }
    if (pin == 2 && (_config.interface == MacInterface::MII && !s.colUnused)) {
      return pinConfig("MII collision pad requires a release grant");
    }
    if (pin == 2 && ((mledCol && (setting.polarity != LedPolarity::PRESERVE || setting.drive != LedDrive::NORMAL)) ||
        (_interface.desiredValid && _interface.desired.collisionFullDuplex) ||
        (_eee.desiredValid && _eee.desired.txErPinOwned && _eee.desired.txErPin == Dp83822TxErPin::COL))) {
      return pinConfig("GPIO2 MLED polarity uses MLEDCR and the pad must be free");
    }
    if (pin == 3 && (_config.interface != MacInterface::RMII || _p22MuxValid)) {
      return pinConfig("RX_D3 remains with the data or RMII transition owner");
    }
    if ((pin && _interface.desiredValid && _interface.desired.gpioClock[pin-1] != Dp83822ClockSource::UNOWNED) ||
        (_wake.desiredValid && ledIndex(_wake.desired.route) == pin)) {
      return pinConfig("GPIO conflicts with a clock or wake route");
    }
    if (pin == 1 || pin == 3) {
      const auto shift = pin == 1 ? 0U : 8U;
      const unsigned mux = role == PinFunction::LED ? 1U : role == PinFunction::HIGH ? 7U : role == PinFunction::LOW6 ? 6U : 0U;
      if (((_config.dp83822Ioctrl1OwnedValue ^ (mux << shift)) & _config.dp83822Ioctrl1OwnedMask & (7U << shift)) != 0U) {
        return pinConfig("Board-owned IOCTRL1 conflicts with the requested mux");
      }
    }
  }
  return Status::Ok();
}

bool DP8382x::_dp83822PinRow(uint8_t row,uint16_t& address,uint16_t& mask,uint16_t& value,bool verifyOnly) const noexcept {
  const auto& s = _pins.desired;
  const auto led = [&](unsigned i) { return s.pins[i].function == PinFunction::LED; };
  mask = value = 0;
  switch (row) {
    case 0:
      address = 0x25;
      if (led(0) || led(2)) {
        const auto pin = led(0) ? 0U : 2U;
        mask = 0x007B;
        value = static_cast<uint16_t>((static_cast<unsigned>(s.pins[pin].source) << 3U) | (led(0) ? 3U : 0U));
      }
      if (s.led0SwapOwned) { mask |= 0x0200; if (s.led0Swap) { value |= 0x0200; } }
      break;
    case 1:
      address = 0x0460;
      if (led(1)) { mask = 0x0F00; value = static_cast<uint16_t>(static_cast<unsigned>(s.pins[1].source) << 8U); }
      if (led(3)) { mask |= 0x00F0; value |= static_cast<uint16_t>(static_cast<unsigned>(s.pins[3].source) << 4U); }
      break;
    case 2:
      address = 0x19;
      if (s.stretchOwned) { mask = 0x80; value = s.stretchBypass ? 0x80 : 0; }
      if (s.led0ActivityOwned) { mask |= 0x20; if (!s.led0Activity) { value |= 0x20; } }
      break;
    case 3: case 4:
      address = row == 3 ? 0x18 : 0x0469;
      if (row == 3 && s.blinkOwned) { mask = 0x0600; value = static_cast<uint16_t>(s.blinkCode << 9U); }
      for (unsigned i : {0U,1U,3U}) {
        if (!led(i) || (row == 3) != (i == 0)) { continue; }
        const unsigned shift = i == 1 ? 8U : 4U;
        const uint16_t enable = static_cast<uint16_t>(1U << shift);
        const uint16_t level = static_cast<uint16_t>(i == 0 ? 2U : 2U << shift);
        const uint16_t polarity = static_cast<uint16_t>(i == 0 ? 0x80U : 4U << shift);
        mask |= enable | level;
        if (s.pins[i].drive == LedDrive::HIGH) { value |= level; }
        if (verifyOnly && s.pins[i].drive != LedDrive::NORMAL) { value |= enable; }
        if (s.pins[i].polarity != LedPolarity::PRESERVE) {
          mask |= polarity;
          if (s.pins[i].polarity == LedPolarity::ACTIVE_HIGH) { value |= polarity; }
        }
      }
      break;
    case 5:
      address = 0x0A;
      if (s.enhancedLinkOwned) { mask = 0x10; value = s.enhancedLink ? 0x10 : 0; }
      break;
    case 6: case 7: case 8: {
      const unsigned i = row - 5U;
      const auto role = s.pins[i].function;
      if (role == PinFunction::UNOWNED) { return false; }
      const unsigned shift = i == 3 ? 8U : 0U;
      address = i == 2 ? 0x0463 : 0x0462;
      mask = static_cast<uint16_t>(7U << shift);
      const unsigned mux = role == PinFunction::LED ? 1U : role == PinFunction::HIGH ? 7U : role == PinFunction::LOW6 ? 6U : 0U;
      value = static_cast<uint16_t>(mux << shift);
      break;
    }
    case 10: case 11:
      address = row == 10 ? 0x18 : 0x0469;
      if (!verifyOnly) {
        if (row == 10 && led(0) && s.pins[0].drive != LedDrive::NORMAL) { mask = 0x10; }
        if (row == 11 && led(1) && s.pins[1].drive != LedDrive::NORMAL) { mask |= 0x100; }
        if (row == 11 && led(3) && s.pins[3].drive != LedDrive::NORMAL) { mask |= 0x10; }
        value = mask;
      }
      break;
    default: break;
  }
  return mask != 0;
}

bool DP8382x::_pinRowValue(uint8_t row,uint16_t& address,uint16_t& mask,uint16_t& value,bool verifyOnly) const noexcept {
  // SNLS647I tables 8-42/49/85/89 define the LED fields; tables 8-73..77
  // define clock and per-pin mux access. Prepare source/value before enabling
  // the output function; all RMW masks exclude reserved and unrelated fields.
  if (isDp83822(_config.variant)) { return _dp83822PinRow(row,address,mask,value,verifyOnly); }
  const auto& s=_pins.desired; mask=value=0;
  const bool a=isA(_config.variant);
  const bool led0=s.pins[0].function==PinFunction::LED;
  const bool led1=s.pins[1].function==PinFunction::LED;
  const bool led2=s.pins[2].function==PinFunction::LED;
  switch (row) {
    case 0:
      address=0x0025;
      if (led0) { mask=0x0079; value=static_cast<uint16_t>((static_cast<uint16_t>(s.pins[0].source)<<3U)|1U); }
      if (s.led0SwapOwned) { mask|=0x0200; if (s.led0Swap) { value|=0x0200; } }
      break;
    case 1:
      address=0x0460;
      for (uint8_t i=1;i<4U;++i) {
        if (s.pins[i].function==PinFunction::LED) {
          const auto shift=(a || _config.variant==Variant::DP83825I ? i-1U : i)*4U;
          mask|=static_cast<uint16_t>(0xFU<<shift); value|=static_cast<uint16_t>(static_cast<uint16_t>(s.pins[i].source)<<shift);
        }
      }
      break;
    case 2: address=0x0019; if (s.stretchOwned) { mask=0x0080; value=s.stretchBypass?0x0080:0; } break;
    case 3:
      address=0x0018;
      if (s.blinkOwned) { mask=0x0600; value=static_cast<uint16_t>(uint16_t{s.blinkCode}<<9U); }
      if (led0) {
        mask|=0x0012;
        if (s.pins[0].drive==LedDrive::HIGH) { value|=0x0002; }
        if (verifyOnly && s.pins[0].drive!=LedDrive::NORMAL) { value|=0x0010; }
        if (s.pins[0].polarity!=LedPolarity::PRESERVE) {
          mask|=0x0080; if (s.pins[0].polarity==LedPolarity::ACTIVE_HIGH) { value|=0x0080; }
        }
      }
      break;
    case 4:
      address=0x0469;
      for (uint8_t i=1;i<(a?4U:3U);++i) {
        if (s.pins[i].function!=PinFunction::LED) { continue; }
        const auto shift=static_cast<uint8_t>((i-1U)*4U);
        mask|=static_cast<uint16_t>(3U<<shift);
        if (s.pins[i].drive==LedDrive::HIGH) { value|=static_cast<uint16_t>(2U<<shift); }
        if (verifyOnly && s.pins[i].drive!=LedDrive::NORMAL) { value|=static_cast<uint16_t>(1U<<shift); }
        if (s.pins[i].polarity!=LedPolarity::PRESERVE) {
          mask|=static_cast<uint16_t>(4U<<shift);
          if (s.pins[i].polarity==LedPolarity::ACTIVE_HIGH) { value|=static_cast<uint16_t>(4U<<shift); }
        }
      }
      break;
    case 5: address=0x0302; if (s.led1ClockOverride) { mask=value=0x0040; } break;
    case 6: address=0x0304; if (s.pins[1].function==PinFunction::LED) { mask=7; } break;
    case 7:
      address=0x0305;
      if (_config.variant==Variant::DP83825I) {
        switch (s.pins[2].function) {
          case PinFunction::LED: mask=7; value=1; break;
          case PinFunction::LOW3: mask=7; value=3; break;
          case PinFunction::LOW5: mask=7; value=5; break;
          case PinFunction::HIGH: mask=7; value=6; break;
          case PinFunction::LOW7: mask=7; value=7; break;
          default: break; // IRQ and wake own their respective mux values.
        }
      } else if (s.pins[2].function==PinFunction::LED || collision(s.pins[2].function) || s.pins[2].function==PinFunction::HIGH) {
        mask=7; value=muxValue(s.pins[2].function);
      }
      break;
    case 8: case 9: {
      // Tables 8-75/78. IRQ, wake and clock owners program their own mux.
      const auto role=s.pins[row==8U?0U:3U].function;
      address=row==8U?0x0303:0x0306;
      if (a && (role==PinFunction::LED || role==PinFunction::HIGH || constantLow(role) || carrier(role))) {
        mask=7; value=muxValue(role);
      }
      break;
    }
    case 10: address=0x0018; if (!verifyOnly && led0 && s.pins[0].drive!=LedDrive::NORMAL) { mask=value=0x0010; } break;
    case 11:
      address=0x0469;
      if (!verifyOnly) {
        if (led1 && s.pins[1].drive!=LedDrive::NORMAL) { mask|=1; }
        if (led2 && s.pins[2].drive!=LedDrive::NORMAL) { mask|=0x10; }
        if (a && s.pins[3].function==PinFunction::LED && s.pins[3].drive!=LedDrive::NORMAL) { mask|=0x100; }
        value=mask;
      }
      break;
    default: return false;
  }
  return mask!=0U;
}

void DP8382x::_pinPassCost(bool verifyOnly,uint32_t& frames,uint32_t& callbacks) const noexcept {
  frames=callbacks=0;
  if (!_pins.desiredValid) return;
  const auto& settings=_pins.desired;
  if (settings.pins[2].function!=PinFunction::UNOWNED || settings.pins[3].function!=PinFunction::UNOWNED) {
    ++frames; ++callbacks; // RCSR
  }
  for (uint8_t row=0;row<PIN_ROWS;++row) {
    uint16_t address=0,mask=0,value=0;
    if (_pinRowValue(row,address,mask,value,verifyOnly)) {
      const uint32_t readFrames=address<=0x1FU?1U:4U;
      frames+=verifyOnly?readFrames:2U*readFrames+1U;
      callbacks+=verifyOnly?1U:2U;
    }
  }
  if (!isDp83822(_config.variant) && !isA(_config.variant) && _config.variant!=Variant::DP83825I && settings.pins[0].function==PinFunction::LED) { frames+=4; ++callbacks; }
  if (!isDp83822(_config.variant) && !isA(_config.variant) && _config.variant!=Variant::DP83825I && settings.pins[3].function==PinFunction::LED) { frames+=4; ++callbacks; }
  if (settings.pins[1].function!=PinFunction::UNOWNED && _identity.mode==OperatingMode::ENHANCED) { frames+=4; ++callbacks; }
}

void DP8382x::_nextPinRow() noexcept {
  uint16_t address=0,mask=0,value=0;
  while (_pinRow<PIN_ROWS && !_pinRowValue(_pinRow,address,mask,value,_pinsVerifyOnly)) { ++_pinRow; }
  _pinStep=_pinRow<PIN_ROWS?(_pinsVerifyOnly?PinStep::VERIFY:PinStep::APPLY):PinStep::COMPLETE;
}
void DP8382x::_beginPins(bool verifyOnly) noexcept {
  _interfaceWorking=false; _qualityWorking=false;
  _pinsWorking=true; _pinsVerifyOnly=verifyOnly; _pinResult={}; _pinRow=0;
  _pins.observedStale=true;
  const auto valid=_validatePins(_pins.desired);
  if (!valid.ok()) { _pinStep=PinStep::COMPLETE; _finishPins(valid); return; }
  if (_pins.desired.pins[2].function!=PinFunction::UNOWNED || _pins.desired.pins[3].function!=PinFunction::UNOWNED) {
    _pinStep=PinStep::INTERFACE;
  } else if (_pins.desired.pins[1].function!=PinFunction::UNOWNED && _identity.mode==OperatingMode::ENHANCED && !_pins.desired.led1ClockOverride) {
    _pinStep=PinStep::CLOCK_STATUS;
  } else if (!isDp83822(_config.variant) && !isA(_config.variant) && _config.variant!=Variant::DP83825I && _pins.desired.pins[0].function==PinFunction::LED) { _pinStep=PinStep::MUX0; }
  else if (!isDp83822(_config.variant) && !isA(_config.variant) && _config.variant!=Variant::DP83825I && _pins.desired.pins[3].function==PinFunction::LED) { _pinStep=PinStep::MUX3; }
  else { _nextPinRow(); }
  if (_pinStep==PinStep::COMPLETE) { _finishPins(Status::Ok()); }
}

MdioBatch DP8382x::_pinsBatch() const noexcept {
  if (_pinStep==PinStep::INTERFACE) {
    MdioBatch batch; batch.frameCount=1;
    batch.frames[0]={FrameKind::READ,0x17,0,0,NO_READ_INDEX}; return batch;
  }
  if (_pinStep==PinStep::CLOCK_STATUS) { return _mmdBatch(0x0308,FrameKind::READ,0); }
  if (_pinStep==PinStep::MUX0 || _pinStep==PinStep::MUX3) { return _mmdBatch(_pinStep==PinStep::MUX0?0x0303:0x0306,FrameKind::READ,0); }
  uint16_t address=0,mask=0,value=0; _pinRowValue(_pinRow,address,mask,value,_pinsVerifyOnly);
  MdioBatch batch;
  if (address<=0x1FU) { batch.frameCount=1; batch.frames[0]={FrameKind::READ,static_cast<uint8_t>(address),0,0,NO_READ_INDEX}; }
  else { batch=_mmdBatch(address,FrameKind::READ,0); }
  if (_pinStep==PinStep::APPLY) {
    const auto read=static_cast<uint8_t>(batch.frameCount-1U);
    batch.frames[batch.frameCount++]={FrameKind::WRITE,address<=0x1FU?static_cast<uint8_t>(address):uint8_t{0x0E},value,static_cast<uint16_t>(~mask),read};
  }
  return batch;
}

void DP8382x::_retainPinWord(uint16_t address,uint16_t value) noexcept {
  const int index=pinWord(address,isDp83822(_config.variant));
  if (index>=0) { _pins.raw[index]=value; _pins.validMask|=static_cast<uint16_t>(1U<<index); }
  // Raw and owner-routed reads arrive at this same boundary. Contradictory
  // mux/strap evidence withdraws IRQ/WoL proof even without a pin profile.
  if (isA(_config.variant) || _config.variant==Variant::DP83825I) {
    const auto irq=ledIndex(_interrupts.desired.pin);
    const bool clockLost=address==0x0308U && _identity.mode==OperatingMode::ENHANCED && (value&1U)==0U;
    if (_interrupts.desiredValid && irq<4U &&
        ((address==0x0303U+irq && (value&7U)!=4U) || (clockLost && irq==1U))) {
      _interrupts.trust=ConfigurationTrust::DIRTY; _interrupts.observedStale=true;
      // A live read in the setup pass can legitimately precede PIN_APPLY.
      // Once preflight proves the route, a later independent contradiction
      // must survive the remaining mask writes and terminal verification.
      const bool clockChecked=_interruptStep!=InterruptStep::IDENTIFY && _interruptStep!=InterruptStep::PIN_CLOCK;
      const bool muxChecked=clockChecked && _interruptStep!=InterruptStep::PIN_MUX && !_interruptPinRestore;
      if (_interruptWorking && (clockLost?clockChecked:muxChecked) && !_result.mismatch.valid) {
        const uint16_t mask=clockLost?1U:7U, expected=clockLost?1U:4U;
        _result.mismatch={true,true,31,address,mask,expected,value};
      }
    }
    if (_wake.desiredValid && clockLost && _wakePin()==1U) {
      _wake.trust=ConfigurationTrust::DIRTY; _wake.observedStale=true;
      if (_wakeWorking && _wakeStep!=WakeStep::IDENTIFY && _wakeStep!=WakeStep::PIN_CLOCK && !_result.mismatch.valid) {
        _result.mismatch={true,true,31,address,1,1,value};
      }
    }
  }
  if (!_pins.desiredValid) { return; }
  // Read-only mux/clock prerequisites also withdraw profile proof when a later
  // observation contradicts them. They are not writable profile rows.
  uint16_t prerequisiteMask=0,prerequisiteValue=0;
  bool prerequisiteProved=!_pinsWorking;
  if (address==0x0017U && (_pins.desired.pins[2].function!=PinFunction::UNOWNED ||
      _pins.desired.pins[3].function!=PinFunction::UNOWNED)) {
    if (_config.variant==Variant::DP83825I) {
      prerequisiteMask=0x0080; prerequisiteValue=_config.rmiiClock==RmiiClock::FOLLOWER_50MHZ?0x0080:0;
    } else {
      prerequisiteMask=0x0020; prerequisiteValue=_config.interface==MacInterface::RMII?0x0020:0;
    }
    prerequisiteProved|=_pinStep!=PinStep::INTERFACE;
  } else if (!isDp83822(_config.variant) && !isA(_config.variant) && _config.variant!=Variant::DP83825I && address==0x0303U && _pins.desired.pins[0].function==PinFunction::LED) {
    prerequisiteMask=7;
    prerequisiteProved|=_pinStep==PinStep::MUX3 || _pinStep==PinStep::APPLY ||
        _pinStep==PinStep::VERIFY || _pinStep==PinStep::COMPLETE || (_pinStep==PinStep::CLOCK_STATUS && _pinRow==6U);
  } else if (!isDp83822(_config.variant) && !isA(_config.variant) && _config.variant!=Variant::DP83825I && address==0x0306U && _pins.desired.pins[3].function==PinFunction::LED) {
    prerequisiteMask=7;
    prerequisiteProved|=_pinStep==PinStep::APPLY || _pinStep==PinStep::VERIFY ||
        _pinStep==PinStep::COMPLETE || (_pinStep==PinStep::CLOCK_STATUS && _pinRow==6U);
  } else if (address==0x0308U && _pins.desired.pins[1].function!=PinFunction::UNOWNED &&
             _identity.mode==OperatingMode::ENHANCED) {
    prerequisiteMask=prerequisiteValue=1;
    prerequisiteProved|=_pins.desired.led1ClockOverride ?
        (_pinRow>=6U && _pinStep!=PinStep::CLOCK_STATUS) : _pinStep!=PinStep::CLOCK_STATUS;
  }
  if (prerequisiteMask!=0U && (value&prerequisiteMask)!=prerequisiteValue) {
    _pins.trust=ConfigurationTrust::DIRTY; _pins.observedStale=true;
    if (_pinsWorking && prerequisiteProved && !_pinResult.mismatch.valid) {
      _pinResult.mismatch={true,address>0x1FU,static_cast<uint8_t>(address>0x1FU?31:0),address,prerequisiteMask,prerequisiteValue,value};
    }
  }
  if (index<0) { return; }
  uint16_t owned=0,expected=0,proved=0;
  for (uint8_t row=0;row<PIN_ROWS;++row) {
    uint16_t target=0,mask=0,word=0;
    if (_pinRowValue(row,target,mask,word,_pinsVerifyOnly) && target==address) {
      owned|=mask; expected=static_cast<uint16_t>((expected&~mask)|word);
      if (_pinsVerifyOnly || row<_pinRow || (row==_pinRow && _pinStep==PinStep::VERIFY)) { proved|=mask; }
      else { proved&=static_cast<uint16_t>(~mask); }
    }
  }
  if (owned==0U || (value&owned)==expected) { return; }
  _pins.trust=ConfigurationTrust::DIRTY; _pins.observedStale=true;
  if (_pinsWorking && !_pinResult.mismatch.valid && ((value^expected)&proved)!=0U) {
    _pinResult.mismatch={true,address>0x1FU,static_cast<uint8_t>(address>0x1FU?31:0),address,proved,static_cast<uint16_t>(expected&proved),value};
  }
}

Status DP8382x::_finishPins(Status status) noexcept {
  _pinStep=PinStep::COMPLETE;
  _pinResult.status=status; _pins.lastStatus=status;
  _pinResult.verified=status.ok();
  _pins.trust=status.ok()?ConfigurationTrust::VERIFIED:ConfigurationTrust::DIRTY;
  _pins.observedStale=!status.ok();
  if (status.ok()) {
    _pins.timeValid=_pinResult.transactions!=0U;
    _pins.observedAtUs=_pins.timeValid?_lastTimeUs+_config.transport.bounds.clockLagUs:0U;
  }
  _pinResult.pins=pinsSnapshot();
  return status;
}

Status DP8382x::_advancePins(Status status,bool called,const MdioBatch& batch) noexcept {
  const auto& receipt=_transport.lastBatch;
  const auto last=static_cast<uint8_t>(batch.frameCount-1U);
  const auto readIndex=static_cast<uint8_t>(batch.frameCount>=4U?3U:0U);
  const bool readValid=called && prefixComplete(batch,receipt,readIndex);
  const auto address=batch.frameCount>=4U?batch.frames[1].value:uint16_t{batch.frames[0].registerAddress};
  const int index=pinWord(address,isDp83822(_config.variant));
  if (index>=0 && !readValid) { _pins.validMask&=static_cast<uint16_t>(~(1U<<index)); }
  if (called) {
    ++_pinResult.transactions; _pinResult.primary=receipt.status; _pinResult.release=receipt.releaseStatus;
    bool prefix=true;
    for (uint8_t i=0;i<batch.frameCount;++i) {
      const auto& frame=receipt.frames[i];
      const bool attempted=prefix && frame.attempted;
      if (attempted) { ++_pinResult.attemptedFrames; }
      prefix=attempted && frame.completed && frame.valueValid==(batch.frames[i].kind==FrameKind::READ);
      if (prefix) { ++_pinResult.completedFrames; }
    }
    if (batch.frames[last].kind==FrameKind::WRITE) {
      const auto& target=receipt.frames[last];
      _pinResult.mutationAttempted|=target.attempted;
      _pinResult.mutationPossible|=target.completed || target.effectPossible || target.valueValid || _transport.violation!=TransportViolation::NONE;
    }
  }
  // _execute has already retained every valid prefix through the single
  // evidence boundary, including a successful read before a later write error.
  uint16_t target=0,mask=0,expected=0;
  if (_pinStep==PinStep::VERIFY && readValid) {
    _pinRowValue(_pinRow,target,mask,expected,_pinsVerifyOnly);
    const auto value=receipt.frames[readIndex].value;
    if ((value&mask)!=expected && !_pinResult.mismatch.valid) {
      _pinResult.mismatch={true,target>0x1FU,static_cast<uint8_t>(target>0x1FU?31:0),target,mask,expected,value};
    }
  }
  if (!status.ok()) { return _finishPins(status); }
  if (_pinResult.mismatch.valid) { return _finishPins(Status::Error(Err::CONFIG_MISMATCH,"Pin readback mismatch")); }
  const auto prerequisiteNext=[&]() noexcept {
    if (!isDp83822(_config.variant) && !isA(_config.variant) && _config.variant!=Variant::DP83825I && _pins.desired.pins[0].function==PinFunction::LED) { _pinStep=PinStep::MUX0; }
    else if (!isDp83822(_config.variant) && !isA(_config.variant) && _config.variant!=Variant::DP83825I && _pins.desired.pins[3].function==PinFunction::LED) { _pinStep=PinStep::MUX3; }
    else { _nextPinRow(); }
  };
  switch (_pinStep) {
    case PinStep::INTERFACE:
      // Tables 5-1/8-41: a board declaration or read-only mux default cannot
      // prove current LED2/3 availability. RC status enters the sole collector.
      if (_config.variant==Variant::DP83825I && _clockRoleMismatch().valid) { return _finishPins(pinConfig("RMII clock role changed")); }
      if (isDp83822(_config.variant) && _interface.observedInterface != _config.interface) {
        return _finishPins(pinConfig("Observed DP83822 interface differs from pin wiring"));
      }
      if (!isDp83822(_config.variant) && _config.variant!=Variant::DP83825I && (receipt.frames[readIndex].value&0x0020U)!=(_config.interface==MacInterface::RMII?0x0020U:0U)) {
        return _finishPins(pinConfig("Observed interface differs from pin-profile wiring"));
      }
      if (_pins.desired.pins[1].function!=PinFunction::UNOWNED && _identity.mode==OperatingMode::ENHANCED && !_pins.desired.led1ClockOverride) {
        _pinStep=PinStep::CLOCK_STATUS;
      } else { prerequisiteNext(); }
      break;
    case PinStep::CLOCK_STATUS:
      if ((receipt.frames[readIndex].value&1U)==0U) { return _finishPins(pinConfig("LED1 clock output remains selected")); }
      if (_pinRow==6U) { _nextPinRow(); } else { prerequisiteNext(); }
      break;
    case PinStep::MUX0: case PinStep::MUX3:
      if ((receipt.frames[readIndex].value&7U)!=0U) { return _finishPins(pinConfig("Read-only mux does not select the LED")); }
      if (_pinStep==PinStep::MUX0 && _pins.desired.pins[3].function==PinFunction::LED) { _pinStep=PinStep::MUX3; }
      else { _nextPinRow(); }
      break;
    case PinStep::APPLY: _pinStep=PinStep::VERIFY; break;
    case PinStep::VERIFY:
      ++_pinRow;
      if (target==0x0302U) { _pinStep=PinStep::CLOCK_STATUS; } else { _nextPinRow(); }
      break;
    case PinStep::COMPLETE: break;
  }
  return _pinStep==PinStep::COMPLETE?_finishPins(Status::Ok()):Status::Error(Err::IN_PROGRESS,"Pin pass in progress");
}

Status DP8382x::configurePins(const PinSettings& settings,PinResult& result,const IoBudget& budget) noexcept {
  const auto syntax=pinSyntax(settings); if (!syntax.ok()) { return syntax; }
  if (!_bound) { return Status::Error(Err::NOT_BOUND,"No transport binding"); }
  if (_active || _polling || _operation.state==OperationState::RUNNING) { return pinBusy(BusyDetail::OPERATION_ACTIVE); }
  if (_operation.state==OperationState::RESULT_PENDING) { return pinBusy(BusyDetail::RESULT_PENDING); }
  if (_transport.clockInvalid) { return Status::Error(Err::INVALID_CONFIG,"Clock contract failed",static_cast<int32_t>(ConfigDetail::CLOCK_CONTRACT)); }
  if (_operation.cleanupOwed || _operation.temporaryMayBeActive) { return pinBusy(BusyDetail::CLEANUP_REQUIRED); }
  if (!_initialized || !capabilities().valid) { return Status::Error(Err::NOT_INITIALIZED,"Initialize before pin configuration"); }
  const auto valid=_validatePins(settings); if (!valid.ok()) { return valid; }
  if (!_otherControlsVerified(OperationKind::PIN_CONFIGURE)) { return pinConfig("Verify other owned controls before pin changes"); }
  if (_stopped) { return pinBusy(BusyDetail::CONTROLLER_QUARANTINED); }
  const auto quiet=_checkQuiet(); if (!quiet.ok()) { return quiet; }
  // Count the complete fixed pass before changing desired state or invoking MDIO.
  // Temporarily evaluating the value-only plan does not publish new intent.
  const auto old=_pins;
  _pins.desired=settings; _pins.desiredValid=true;
  uint32_t frames=0,callbacks=0;
  _pinPassCost(false,frames,callbacks);
  _pins=old;
  if (budget.maxFrames==0U || budget.maxFrames<frames) { return pinTimeout(TimeoutDetail::FRAME_BUDGET); }
  uint64_t raw=0,upper=0;
  _active=true; const auto clock=_sampleTime(raw,upper); _active=false;
  if (!clock.ok()) { return clock; }
  if (raw>=budget.deadlineUs) { return pinTimeout(TimeoutDetail::DEADLINE); }
  const auto& bounds=_config.transport.bounds;
  const uint64_t bound=uint64_t{callbacks}*bounds.fixedUs+uint64_t{frames}*bounds.frameUs;
  if (upper>=budget.deadlineUs || bound>=budget.deadlineUs-upper) { return pinTimeout(TimeoutDetail::BOUND_ADMISSION); }
  _pins.desired=settings; _pins.desiredValid=true; _pins.trust=ConfigurationTrust::DIRTY;
  _pinsDirect=true; _beginPins(false);
  IoBudget remaining=budget;
  while (_pinStep!=PinStep::COMPLETE) {
    const auto batch=_pinsBatch(); const auto before=_pinResult.attemptedFrames;
    const auto reserve=(isDp83822(_config.variant) || isA(_config.variant) || _config.variant==Variant::DP83825I) &&
        _pinResult.transactions==0U ? bound : 0U;
    bool called=false; const auto status=_execute(batch,remaining,&called,false,isDp83822(_config.variant)?Traffic::DP83822_MANAGED:Traffic::MANAGED,32,reserve);
    _advancePins(status,called,batch);
    remaining.maxFrames-=_pinResult.attemptedFrames-before;
  }
  _pinsWorking=_pinsDirect=false;
  if (_pinResult.transactions==0U && _pinResult.status.is(Err::OPERATION_TIMEOUT)) { _pins=old; }
  if (!_pinResult.status.ok() && _pinResult.mutationPossible) {
    _operation.cleanupOwed=true; _cleanupOwner=OperationKind::PIN_CONFIGURE;
  }
  if (_pinResult.transactions!=0U || _pinResult.status.ok()) { result=_pinResult; }
  return _pinResult.status;
}

PinSnapshot DP8382x::pinsSnapshot() const noexcept {
  auto snapshot=_pins;
  snapshot.variant=_config.variant;
  if (!snapshot.desiredValid) { return snapshot; }
  if (!isDp83822(_config.variant) && snapshot.desired.pins[1].function!=PinFunction::UNOWNED && !_led1RouteVerified()) {
    snapshot.trust=ConfigurationTrust::DIRTY; snapshot.observedStale=true;
  }
  if (snapshot.desired.pins[0].function==PinFunction::CLOCK && _interface.trust!=ConfigurationTrust::VERIFIED) {
    snapshot.trust=ConfigurationTrust::DIRTY; snapshot.observedStale=true;
  }
  for (uint8_t i=0;i<4U;++i) {
    const auto function=snapshot.desired.pins[i].function;
    const bool wake=function==PinFunction::WAKE;
    const bool interrupt=function==PinFunction::INTERRUPT;
    const bool sourceVerified=wake ? _wake.desiredValid && _wake.trust==ConfigurationTrust::VERIFIED &&
        ledIndex(_wake.desired.route)==i :
        interrupt ? _interrupts.desiredValid && _interrupts.trust==ConfigurationTrust::VERIFIED &&
        ledIndex(_interrupts.desired.pin)==i : true;
    if (!sourceVerified) { snapshot.trust=ConfigurationTrust::DIRTY; snapshot.observedStale=true; }
  }
  return snapshot;
}
} // namespace DP8382x
