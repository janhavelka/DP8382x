/// @file DirectRead.h
/// @brief Application-owned raw identity reads.
#pragma once

#include <DP8382x/DP8382x.h>
#include <DP8382x/CommandTable.h>

/// @brief Read PHYIDR1 on an existing binding without accepting an identity.
/// @param[in] phy Bound driver under exclusive application ownership.
/// @param[in] budget Exclusive microsecond deadline and at least one frame.
/// @param[out] identityWord Raw word on success, unchanged on failure.
/// @return The direct read status, including admission and transport errors.
inline DP8382x::Status readIdentityWord(DP8382x::DP8382x& phy,
                                       const DP8382x::IoBudget& budget,
                                       uint16_t& identityWord) noexcept {
  return phy.readClause22(DP8382x::cmd::REG_PHYIDR1, identityWord, budget);
}

/// @brief Bind a local driver, read PHYIDR1 and detach.
/// @param[in] config Serialized endpoint whose borrowed context outlives detach.
/// @param[in] budget Exclusive microsecond deadline and at least one frame.
/// @param[out] identityWord Raw word after successful read and detach, otherwise unchanged.
/// @return First bind, read or detach failure, or OK.
inline DP8382x::Status readIdentityWord(const DP8382x::Config& config,
                                      const DP8382x::IoBudget& budget,
                                      uint16_t& identityWord) noexcept {
  DP8382x::DP8382x phy;
  auto status = phy.bind(config);
  if (!status.ok()) { return status; }
  uint16_t word = 0;
  status = readIdentityWord(phy, budget, word);
  const auto detach = phy.end(); // Local only; backend faults still belong to owner.
  if (!status.ok()) { return status; }
  if (!detach.ok()) { return detach; }
  identityWord = word; // Never use the output before testing Status.
  return status;
}
