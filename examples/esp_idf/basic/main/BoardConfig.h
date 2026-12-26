/// @file BoardConfig.h
/// @brief Application wiring from the P4X and S31 schematic exports in the board guide.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <DP8382x/Config.h>
#include "sdkconfig.h"
#include "esp_eth_mac_esp.h"

// Boot logging uses the selected console even while the PHY gate is closed.
#if !CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG || !CONFIG_ESP_CONSOLE_SECONDARY_NONE || \
    CONFIG_ESP_CONSOLE_UART || CONFIG_ESP_CONSOLE_UART_DEFAULT || CONFIG_ESP_CONSOLE_UART_CUSTOM || \
    CONFIG_ESP_CONSOLE_USB_CDC || CONFIG_ESP_CONSOLE_NONE || CONFIG_ESP_CONSOLE_SECONDARY_USB_SERIAL_JTAG
#error "Board profiles require primary USB Serial/JTAG and no secondary console"
#endif

namespace Board {
#if CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG
constexpr char CONSOLE[] = "usb-serial-jtag";
#endif
// PHY_INT_N is PWRDN at reset. Reserve it for input only and leave it untouched.
#if CONFIG_IDF_TARGET_ESP32P4
constexpr char NAME[] = "p4x";
constexpr bool FITTED_REVISION_CONFIRMED = false; // Verify U1 v3.x before opening the gate.
constexpr int MDC = 54, MDIO = 0, REF_CLK = 50, TX_EN = 49;
constexpr int TXD0 = 41, TXD1 = 42, CRS_DV = 51, RXD0 = 52, RXD1 = 53;
constexpr int RESET_N = 39, PHY_INT_N = 48;
#elif CONFIG_IDF_TARGET_ESP32S31
constexpr char NAME[] = "s31";
constexpr int MDC = 4, MDIO = 10, REF_CLK = 13, TX_EN = 12;
constexpr int TXD0 = 8, TXD1 = 9, CRS_DV = 15, RXD0 = 19, RXD1 = 18;
constexpr int RESET_N = 5, PHY_INT_N = 1;
#else
#error "Unsupported RMII board target"
#endif

// Both schematics pull ModeSelect high through R38 and leave PHY_ADD[2:0]
// at their low defaults. Check actual sampled straps on the fitted DP83826IRHBR.
constexpr auto PHY_VARIANT = DP8382x::Variant::DP83826I;
constexpr auto PHY_MODE = DP8382x::OperatingMode::ENHANCED;
constexpr auto INTERFACE = DP8382x::MacInterface::RMII;
constexpr auto MIRROR = DP8382x::PortMirror::MIRRORED;
constexpr uint32_t PHY_ADDRESS = 0;
constexpr uint32_t LINK_POLL_MS = 1000; // Application policy.

/// @brief Replace both SDK unions, including S31's default RGMII output on GPIO13.
/// @param[in,out] config Target SDK defaults. Preserve DMA, interrupt and MDC rate policy.
constexpr void apply(eth_esp32_emac_config_t& config) {
  config.smi_gpio = {MDC, MDIO};
  config.interface = EMAC_DATA_INTERFACE_RMII;
  config.clock_config = {.rmii = {EMAC_CLK_EXT_IN, REF_CLK}};
  config.emac_dataif_gpio = {.rmii = {TX_EN, TXD0, TXD1, CRS_DV, RXD0, RXD1}};
}

/// @brief Set the board-owned fields before creating the native PHY.
/// @param[in,out] config Core declaration. No bus or GPIO access.
inline void apply(DP8382x::Config& config) {
  config.variant = PHY_VARIANT;
  config.requiredMode = PHY_MODE;
  config.interface = INTERFACE;
  config.medium = DP8382x::Medium::COPPER;
  config.phyAddress = PHY_ADDRESS;
  config.portMirror = MIRROR;
}

/// @brief Apply the coupled board swap to a negotiated or forced copper profile.
/// @param[in,out] settings Copper settings before validation and submission.
constexpr void applyMirror(DP8382x::LinkSettings& settings) {
  settings.crossover.swapPair = settings.crossover.swapPolarity = MIRROR == DP8382x::PortMirror::MIRRORED;
}

/// @brief Check MAC wiring and dedicated GPIO assignments before any pin use.
/// @return True only for this board, including unique pads and S31 RMII set 1.
constexpr bool valid(const eth_esp32_emac_config_t& config, int reset = RESET_N, int interrupt = PHY_INT_N) {
  if (config.interface != EMAC_DATA_INTERFACE_RMII ||
      config.clock_config.rmii.clock_mode != EMAC_CLK_EXT_IN) return false;
  const auto& data = config.emac_dataif_gpio.rmii;
  const std::array<int, 11> pins{config.smi_gpio.mdc_num, config.smi_gpio.mdio_num,
      config.clock_config.rmii.clock_gpio, data.tx_en_num, data.txd0_num, data.txd1_num,
      data.crs_dv_num, data.rxd0_num, data.rxd1_num, reset, interrupt};
  constexpr std::array<int, 11> expected{MDC, MDIO, REF_CLK, TX_EN, TXD0, TXD1,
                                         CRS_DV, RXD0, RXD1, RESET_N, PHY_INT_N};
  for (std::size_t i = 0; i < pins.size(); ++i) {
    if (pins[i] != expected[i]) return false;
#if CONFIG_IDF_TARGET_ESP32S31
    // Do not mix in SDK set 2 even if individual pads pass the SDK checks.
    if (i >= 2 && i <= 8 && (pins[i] < 8 || pins[i] > 19)) return false;
#endif
    for (std::size_t j = 0; j < i; ++j) {
      if (pins[i] == pins[j]) return false;
    }
  }
  return true;
}

/// @brief Check the declaration for the fitted part, independent of MAC defaults.
/// @return True for the board's copper interface, straps, address and routing.
inline bool valid(const DP8382x::Config& config) {
  return config.variant == PHY_VARIANT && config.requiredMode == PHY_MODE &&
         config.interface == INTERFACE && config.medium == DP8382x::Medium::COPPER &&
         config.phyAddress == PHY_ADDRESS && config.portMirror == MIRROR;
}
} // namespace Board
