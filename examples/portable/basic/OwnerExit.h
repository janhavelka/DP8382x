/// @file OwnerExit.h
/// @brief Shutdown of the portable example's serialized PHY owner.
#pragma once

#include <DP8382x/DP8382x.h>

namespace example {

/// @brief Collect an interrupted operation and detach when the binding permits it.
/// @param[in] driver Driver under exclusive ownership after the last scheduler turn.
/// @param[out] outstanding Frozen result when taken, including when detach then
/// fails. Unchanged when the slot was idle or delivery failed.
/// @return Cancel, delivery or detach status. A cleanup obligation blocks detach.
/// @note All three calls are local. Cancel preserves an already pending result.
inline DP8382x::Status endBinding(DP8382x::DP8382x& driver,
                                  DP8382x::OperationResult& outstanding) noexcept {
  const auto slot = driver.operationSnapshot();
  if (slot.state != DP8382x::OperationState::IDLE) {
    auto status = driver.cancel(slot.token);
    if (!status.ok()) return status;
    status = driver.takeResult(slot.token, outstanding);
    if (!status.ok()) return status;
  }
  return driver.end();
}

} // namespace example
