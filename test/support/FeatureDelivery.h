#pragma once
#include "Check.h"
#include <DP8382x/DP8382x.h>

namespace test {
template <class Snapshot>
struct FeatureDelivery : ::DP8382x::OperationResult {
  Snapshot evidence{};
};

// Collect one feature together with its common terminal outcome.
template <class Driver, class Snapshot>
FeatureDelivery<Snapshot> takeFeature(Driver& driver, ::DP8382x::OperationToken token,
                                      Snapshot* ::DP8382x::OperationResultOutputs::* member) {
  FeatureDelivery<Snapshot> result;
  ::DP8382x::OperationResultOutputs outputs;
  outputs.*member = &result.evidence;
  CHECK(driver.takeResult(token, result, outputs).ok());
  return result;
}
}
