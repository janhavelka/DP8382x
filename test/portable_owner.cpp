#include "support/Check.h"
#include "../examples/portable/DirectRead.h"
#include "../examples/portable/MmdAccess.h"
#include "../examples/portable/basic/SimulatedMdio.h"
#include <thread>

namespace {
using namespace DP8382x;
using Driver = ::DP8382x::DP8382x;

void endpoints() {
  example::Controller bus;
  example::Endpoint a(bus, 1, 0x0123), b(bus, 2, 0x0124);
  Driver first, second;
  CHECK(first.bind(a.config()).ok());
  CHECK(second.bind(b.config()).ok());
  uint16_t word = 0xCAFE;
  CHECK(readStrapWord(first, {1000, 3}, word).is(Err::OPERATION_TIMEOUT));
  CHECK(word == 0xCAFE && bus.nowUs == 0 && first.transportSnapshot().totalBatches == 0);

  // Another controller participant holds the bus. The only caller of either
  // driver during this interval is the worker. Join before inspecting the copies.
  {
    std::lock_guard<std::mutex> held(bus.transaction);
    std::thread caller([&] {
      CHECK(readIdentityWord(first, {1000, 1}, word).is(Err::BUSY));
      CHECK(readStrapWord(second, {1000, 4}, word).is(Err::BUSY));
    });
    caller.join();
  }
  CHECK(word == 0xCAFE && bus.nowUs == 0);
  CHECK(first.transportSnapshot().attemptedFrames == 0 && second.transportSnapshot().attemptedFrames == 0);
  CHECK(readStrapWord(first, {1000, 4}, word).ok() && word == 0x0123);
  CHECK(readStrapWord(second, {1000, 4}, word).ok() && word == 0x0124);

  OperationToken left, right;
  const OperationBudget allowance{{100000, 128}, 1000, 32};
  CHECK(first.startInitialize({ResetKind::NONE}, allowance, left).inProgress());
  CHECK(second.startInitialize({ResetKind::NONE}, allowance, right).inProgress());
  CHECK(left.value != 0 && left.value == right.value);
  CHECK(first.cancel(left).ok());
  CHECK(first.operationSnapshot().state == OperationState::RESULT_PENDING);
  CHECK(second.operationSnapshot().state == OperationState::RUNNING);
  OperationResult result;
  result.token.value = 0xCAFE;
  CHECK(second.takeResult(right, result).is(Err::RESULT_NOT_AVAILABLE));
  CHECK(result.token.value == 0xCAFE);
  CHECK(first.takeResult(left, result).ok() && result.status.is(Err::CANCELLED));
  const auto before = bus.nowUs;
  CHECK(second.pollOperation(right, 0).inProgress() && bus.nowUs == before);
  CHECK(second.cancel(right).ok());
  CHECK(second.takeResult(right, result).ok() && result.status.is(Err::CANCELLED));
  CHECK(first.end().ok() && second.end().ok());
}
} // namespace

int main(int argc, char** argv) {
  const test::Suite suites[] = {{"endpoints", endpoints}};
  return test::runSuites(argc, argv, suites);
}
