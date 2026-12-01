#include "support/Check.h"
#include "../examples/portable/DirectRead.h"
#include "../examples/portable/MmdAccess.h"
#include "../examples/portable/basic/OwnerExit.h"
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

void callbackBudget() {
  example::Controller bus;
  example::Endpoint endpoint(bus, 1, 0x0123);
  const auto transport = endpoint.config().transport;
  MdioBatch read;
  read.phyAddress = 1;
  read.frameCount = 1;
  read.frames[0].registerAddress = 2; // PHYIDR1
  const auto denied = [&](IoBudget budget, TimeoutDetail reason) {
    const auto receipt = transport.executeBatch(transport.context, read, budget);
    CHECK(receipt.status.is(Err::OPERATION_TIMEOUT));
    CHECK(receipt.status.detail == static_cast<int32_t>(reason));
    CHECK(!receipt.frames[0].attempted && bus.nowUs == 0);
    CHECK(receipt.releaseStatus.ok() && receipt.controllerReusable);
  };
  denied({0, 1}, TimeoutDetail::DEADLINE);
  denied({100, 0}, TimeoutDetail::FRAME_BUDGET);
  denied({1, 1}, TimeoutDetail::BOUND_ADMISSION);
  const auto done = transport.executeBatch(transport.context, read, {2, 1});
  CHECK(done.status.ok() && done.frames[0].valueValid && done.frames[0].value == 0x2000);
  CHECK(bus.nowUs == 1 && done.frames[0].completedAtUs == 1);
}

void interruptedExit() {
  example::Controller bus;
  example::Endpoint first(bus, 1, 0x0123), second(bus, 2, 0x0124);
  Driver primary, peer;
  CHECK(primary.bind(first.config()).ok() && peer.bind(second.config()).ok());
  const OperationBudget allowance{{100000, 128}, 1000, 32};
  OperationToken token;
  OperationResult result;
  CHECK(primary.startInitialize({ResetKind::NONE}, allowance, token).inProgress());
  CHECK(primary.pollOperation(token, MAX_BATCH_FRAMES).inProgress());
  {
    std::lock_guard<std::mutex> held(bus.transaction);
    std::thread caller([&] {
      uint16_t identity = 0xCAFE;
      CHECK(readIdentityWord(peer, {100, 1}, identity).is(Err::BUSY));
      CHECK(identity == 0xCAFE);
    });
    caller.join();
  }
  const auto beforeExit = bus.nowUs;
  CHECK(example::endBinding(primary, result).ok());
  CHECK(result.token.value == token.value && result.status.is(Err::CANCELLED));
  CHECK(bus.nowUs == beforeExit && !primary.isBound() && peer.isBound());

  // An error on the first poll is already pending. Exit must preserve its cause.
  CHECK(primary.bind(first.config()).ok());
  CHECK(primary.startInitialize({ResetKind::NONE}, allowance, token).inProgress());
  bus.nowUs = allowance.io.deadlineUs;
  CHECK(primary.pollOperation(token, MAX_BATCH_FRAMES).is(Err::OPERATION_TIMEOUT));
  CHECK(example::endBinding(primary, result).ok());
  CHECK(result.token.value == token.value && result.status.is(Err::OPERATION_TIMEOUT));
  CHECK(result.status.detail == static_cast<int32_t>(TimeoutDetail::DEADLINE));
  CHECK(!primary.isBound());

  // Interrupt after the persistent VOD write, before its verification read.
  CHECK(primary.bind(first.config()).ok());
  const OperationBudget next{{bus.nowUs + 100000, 128}, 1000, 32};
  CHECK(primary.startInitialize({ResetKind::NONE}, next, token).inProgress());
  for (unsigned turn = 0; turn < 32 && primary.operationSnapshot().phase != OperationPhase::VERIFY; ++turn) {
    if (!primary.pollOperation(token, MAX_BATCH_FRAMES).inProgress()) break;
  }
  CHECK(primary.operationSnapshot().phase == OperationPhase::VERIFY);
  const auto ended = example::endBinding(primary, result);
  CHECK(ended.is(Err::BUSY) && ended.detail == static_cast<int32_t>(BusyDetail::CLEANUP_REQUIRED));
  CHECK(result.token.value == token.value && result.status.is(Err::CANCELLED));
  CHECK(result.mutationCompleted && result.cleanupOwed);
  CHECK(primary.isBound() && primary.operationSnapshot().cleanupOwed);
  CHECK(peer.end().ok());
}
} // namespace

int main(int argc, char** argv) {
  const test::Suite suites[] = {
    {"endpoints", endpoints}, {"callback_budget", callbackBudget}, {"interrupted_exit", interruptedExit}
  };
  return test::runSuites(argc, argv, suites);
}
