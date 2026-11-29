/// @file Fiber.h
/// @brief Optical controls and explicit 100BASE-FX observations on DP83822IF/HF.
#pragma once

#include <DP8382x/Status.h>

namespace DP8382x {
/// @cond INTERNAL
enum class Medium : uint8_t;
/// @endcond

/// @brief Persistent fields owned by the forced 100BASE-FX link profile.
struct FiberSettings {
  bool faultOwned{false}; ///< Own all three FEF controls in vendor 0040h.
  bool forceLink{false}; ///< Force 100M link indication independent of optical input.
  bool disableFefGeneration{false}; ///< Suppress far-end fault transmission after local RX loss.
  bool disableFefDetection{false}; ///< Ignore received far-end fault indications.
  bool driveOwned{false}; ///< Own only the optical swing nibble in LDCTRL.
  uint8_t driveCode{0}; ///< SNLS505H table 8-68 FX swing code, 0 through 15.
  bool sdPolarityOwned{false}; ///< Own FIBER_GENCFG[0] for a strapped and wired signal-detect input.
  bool sdActiveLow{false}; ///< Select active-low module signal detect. Clear selects active high.
};

/// @brief Historical samples from the most recent maintenance-admitted optical restart.
/// @note Words survive a later error or cancellation. A completed second word
/// describes only the sampling instant. A forced indication cannot establish an optical path.
struct FiberRefreshSnapshot {
  uint64_t tokenValue{0}; ///< Owning operation token value. Zero means no refresh admitted.
  uint16_t firstBmsr{0}; ///< First, potentially latch-low, BMSR sample.
  uint16_t secondBmsr{0}; ///< Second BMSR sample after the owner's settling interval.
  bool firstValid{false}; ///< The complete first sample was received.
  bool secondValid{false}; ///< Both samples completed, even if controller release failed.
  bool forceLinkKnown{false}; ///< A complete preflight read captured the forced indication control.
  bool forceLink{false}; ///< Observed FEFCR[13], meaningful when forceLinkKnown.
  bool linkUp{false}; ///< Second BMSR[2] at this instant, meaningful only when secondValid.
  uint64_t observedAtUs{0}; ///< Conservative upper sampling time in the owner's clock domain.
  bool timeValid{false}; ///< Clock evidence is usable for observedAtUs.
};

/// @brief Convert the optical LDCTRL[11:8] code to nominal differential swing.
/// @param[in] code Raw four-bit code from SNLS505H table 8-68.
/// @return Nominal millivolts peak-to-peak, or zero for an invalid code.
uint16_t fiberDriveMvpp(uint8_t code) noexcept;

/// @brief Validate optical field ownership without clock or MDIO access.
/// @param[in] settings Requested persistent optical fields.
/// @param[in] medium Medium declared for this profile.
/// @return OK for legal fields, INVALID_PARAM for invalid width or medium,
/// INVALID_CONFIG for an unowned value or an optical request on copper.
Status validateFiberSettings(const FiberSettings& settings, Medium medium) noexcept;

/// @cond INTERNAL
namespace detail {
struct FiberRow {
  uint16_t address;
  uint16_t mask;
  uint16_t value;
};
FiberRow fiberRow(const FiberSettings& settings, uint8_t row) noexcept;
}
/// @endcond
} // namespace DP8382x
