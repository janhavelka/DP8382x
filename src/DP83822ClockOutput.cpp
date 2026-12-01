/// @file DP83822ClockOutput.cpp
/// @brief DP83822 GPIO clock source and function fields, SNLS505H tables 8-81 and 8-82.
#include <DP8382x/DP8382x.h>

namespace DP8382x {
namespace {
using Source = Dp83822ClockSource;

Status invalidClockRoute(const char* message) noexcept {
  return Status::Error(Err::INVALID_CONFIG, message, static_cast<int32_t>(ConfigDetail::SOURCE_GATE));
}

// Compose only fields explicitly granted to this owner. GPIO1 and GPIO3
// share IOCTRL1; combining both requests keeps them in one locked RMW.
bool clockRow(const InterfaceSettings& settings, uint16_t address, uint16_t& mask, uint16_t& value) noexcept {
  mask = value = 0;
  for (unsigned pin = 0; pin < 3; ++pin) {
    const auto source = settings.gpioClock[pin];
    const uint16_t target = pin == 1U ? 0x0463 : 0x0462;
    if (source == Source::UNOWNED || target != address) { continue; }
    const unsigned shift = pin == 2U ? 8U : 0U;
    const auto code = static_cast<unsigned>(source);
    mask |= static_cast<uint16_t>(0x0077U << shift);
    value |= static_cast<uint16_t>(((code << 4U) | 3U) << shift);
  }
  return mask != 0U;
}
}

Status DP8382x::_validateDp83822Clocks(const InterfaceSettings& settings) const noexcept {
  if ((settings.clockPinGrants & ~7U) != 0U) {
    return Status::Error(Err::INVALID_PARAM, "Unknown GPIO clock pin grant", static_cast<int32_t>(ParamDetail::ENUM_VALUE));
  }
  if (settings.clockPinGrants != 0U && !isDp83822(_config.variant)) {
    return invalidClockRoute("GPIO clock pin grants require DP83822");
  }
  if (settings.collisionFullDuplex && (_sfdUses(Dp83822SfdPin::COL) ||
      (_eee.desiredValid && _eee.desired.txErPinOwned && _eee.desired.txErPin==Dp83822TxErPin::COL) ||
      (isDp83822(_config.variant) && ((_pins.desiredValid && _pins.desired.pins[2].function!=PinFunction::UNOWNED) ||
       (_wake.desiredValid && ledIndex(_wake.desired.route)==2U))))) { return invalidClockRoute("COL pad already owned"); }
  if (isDp83822(_config.variant) && _interface.desiredValid && _interface.trust == ConfigurationTrust::VERIFIED &&
      settings.interface == MacInterface::MII &&
      ((settings.collisionFullDuplex && _interface.desired.gpioClock[1] != Source::UNOWNED) ||
       (settings.gpioClock[1] != Source::UNOWNED && !settings.dp83822CompatibilityOwned &&
        _interface.desired.collisionFullDuplex))) {
    return invalidClockRoute("Release the active COL or GPIO2 clock owner before changing the pin");
  }
  for (unsigned pin = 0; pin < 3; ++pin) {
    const auto source = settings.gpioClock[pin];
    switch (source) {
      case Source::UNOWNED: continue;
      case Source::MAC_IF:
      case Source::XI:
      case Source::INTERNAL_25MHZ:
      case Source::RMII_LEADER_50MHZ:
      case Source::FREE_RUNNING_125MHZ:
      case Source::RECOVERED_125MHZ: break;
      default:
        return Status::Error(Err::INVALID_PARAM, "Reserved GPIO clock source", static_cast<int32_t>(ParamDetail::ENUM_VALUE));
    }
    if (!isDp83822(_config.variant)) { return invalidClockRoute("GPIO clock selectors require DP83822"); }
    if ((settings.clockPinGrants & (1U << pin)) == 0U) {
      return invalidClockRoute("Board has not released the selected GPIO clock pin");
    }
    if (source == Source::RMII_LEADER_50MHZ &&
        (settings.interface != MacInterface::RMII || settings.rmiiClock != RmiiClock::LEADER_25MHZ)) {
      return invalidClockRoute("50 MHz leader reference requires RMII leader mode");
    }
    // Table 5-1 and section 7.4.4.2 place optical SD and GPIO1 on pin 24.
    // RX_D3 is required in both four-bit interfaces. COL is needed when
    // that output has been selected even on a full-duplex-only MII board.
    if (pin == 0U) {
      Dp83822Straps straps;
      if (_config.dp83822SignalDetectWired || (decodeDp83822Straps(_straps, straps) && straps.signalDetect)) {
        return invalidClockRoute("GPIO1 clock conflicts with fiber signal detect");
      }
    }
    if ((pin == 0 && _sfdUses(Dp83822SfdPin::GPIO1)) || (pin == 1 && _sfdUses(Dp83822SfdPin::COL))) {
      return invalidClockRoute("SFD owns the requested clock pad");
    }
    if (pin == 1U && _eee.desiredValid && _eee.desired.txErPinOwned &&
        _eee.desired.txErPin == Dp83822TxErPin::COL) { return invalidClockRoute("GPIO2 supplies MAC TX_ER"); }
    if (pin == 1U && settings.collisionFullDuplex) {
      return invalidClockRoute("GPIO2 clock conflicts with full-duplex COL");
    }
    if (pin == 2U && settings.interface != MacInterface::RMII) {
      return invalidClockRoute("RX_D3 carries MAC data in MII and RGMII");
    }
    if (pin == 2U && _p22MuxValid && _config.interface == MacInterface::RMII && source != Source::RMII_LEADER_50MHZ) {
      return invalidClockRoute("Software RMII entry owns the GPIO3 50 MHz clock selection");
    }
    const auto led = pin + 1U;
    if ((_pins.desiredValid && _pins.desired.pins[led].function != PinFunction::UNOWNED) ||
        (_wake.desiredValid && ledIndex(_wake.desired.route) == led) ||
        (_interrupts.desiredValid && ledIndex(_interrupts.desired.pin) == led)) {
      return invalidClockRoute("GPIO clock conflicts with another owned pin route");
    }
  }
  uint16_t mask = 0, value = 0;
  if (clockRow(settings, 0x0462, mask, value) &&
      ((value ^ _config.dp83822Ioctrl1OwnedValue) & mask & _config.dp83822Ioctrl1OwnedMask) != 0U) {
    return invalidClockRoute("GPIO clock conflicts with board-owned IOCTRL1 fields");
  }
  return Status::Ok();
}

bool DP8382x::_dp83822ClockRow(uint16_t address, uint16_t& mask, uint16_t& value) const noexcept {
  return clockRow(_interface.desired, address, mask, value);
}
} // namespace DP8382x
