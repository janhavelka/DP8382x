/// @file MmdAccess.h
/// @brief Application-owned DP83826I indirect accesses.
#pragma once

#include <DP8382x/DP8382x.h>

/// @brief Read the latched strap word without triggering a resample.
/// @param[in] phy Bound driver under exclusive application ownership.
/// @param[in] budget Exclusive microsecond deadline and at least four frames.
/// @param[out] strapWord Raw value on success, unchanged on failure.
/// @return Admission or terminal status for one controller-locked MMD read.
inline DP8382x::Status readStrapWord(DP8382x::DP8382x& phy,
                                   const DP8382x::IoBudget& budget,
                                   uint16_t& strapWord) noexcept {
  return phy.readMmd(31, 0x0467, strapWord, budget);
}

/// @brief Set the DP83826I LED blink period to 100 ms in one locked RMW.
/// @param[in] phy Bound, exclusively owned driver with board-approved LED0 use.
/// @param[in] budget Exclusive microsecond deadline and at least five frames.
/// @return Admission or terminal status. A failed target write can have an effect.
/// @pre Exclude reset and other writers. Physical LED behavior requires observation.
inline DP8382x::Status setLedBlink100ms(DP8382x::DP8382x& phy,
                                      const DP8382x::IoBudget& budget) noexcept {
  return phy.modifyMmd(31, 0x0018, 0x0600, 0x0200, budget);
}
