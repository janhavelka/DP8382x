#include "SimulatedMdio.h"
#include "OwnerExit.h"
#include "../Configure.h"
#include "../DirectRead.h"
#include "../MmdAccess.h"
#include <cinttypes>
#include <cstdio>

namespace {
using namespace DP8382x;
using Driver = ::DP8382x::DP8382x;

OperationBudget budget(const example::Controller& bus) {
  return {{bus.nowUs + 100000, 128}, 1000, 32};
}

bool expected(const char* action, Status actual, Err wanted = Err::OK) {
  if (actual.is(wanted)) return true;
  std::fprintf(stderr, "%s expected %s, got %s (%ld): %s\n", action, errorName(wanted),
               errorName(actual.code), static_cast<long>(actual.detail), actual.msg);
  return false;
}

// Host scheduler. Only the outer owner advances simulated time between turns.
// Each poll gets one frame slice. A terminal result stays in the driver until
// the owner takes it, including when poll returned a primary error.
bool finish(example::Controller& bus, Driver& driver, OperationToken token,
            OperationResult& result) {
  for (unsigned turn = 0; turn < 128; ++turn) {
    const auto slot = driver.operationSnapshot();
    if (slot.nextPollValid && bus.nowUs < slot.nextPollAtUs) bus.nowUs = slot.nextPollAtUs;
    const auto progress = driver.pollOperation(token, MAX_BATCH_FRAMES);
    if (!progress.inProgress()) {
      return expected("take result", driver.takeResult(token, result));
    }
    ++bus.nowUs;
  }
  std::fputs("Owner turn limit reached\n", stderr);
  return false;
}

void render(const char* name, const Driver& driver) {
  const auto health = driver.healthSnapshot();
  const auto settings = driver.settingsSnapshot();
  const auto link = driver.linkSnapshot();
  const char* trust = "unknown";
  if (settings.trust == ConfigurationTrust::VERIFIED) trust = "verified";
  if (settings.trust == ConfigurationTrust::DIRTY) trust = "dirty";
  const char* state = "unknown";
  if (link.valid && !link.stale) state = link.linkUp ? "up" : "down";
  std::printf("%s health=%s trust=%s desired=%s observed=%s link=%s resolved=%d\n",
              name, driverStateName(health.state), trust, settings.desiredValid ? "set" : "absent",
              settings.observedValid && !settings.observedStale ? "current" : "unavailable",
              state, link.valid && !link.stale && link.resolvedModeValid);
}

bool demonstrate(example::Controller& bus, example::Endpoint& endpoint, Driver& primary, Driver& peer) {
  OperationToken token;
  if (!expected("initialize", primary.startInitialize({ResetKind::NONE}, budget(bus), token),
                Err::IN_PROGRESS)) return false;
  if (!expected("first initialization turn", primary.pollOperation(token, MAX_BATCH_FRAMES),
                Err::IN_PROGRESS)) return false;

  // The example never requests a hard reset. Between primary turns the other
  // binding can use the controller for a direct read and a complete MMD read.
  uint16_t identity{}, strap{};
  if (!expected("peer identity word", readIdentityWord(peer, {bus.nowUs + 100, 1}, identity)) ||
      !expected("peer strap word", readStrapWord(peer, {bus.nowUs + 100, 4}, strap))) return false;
  std::printf("peer raw PHYIDR1=%04X strap=%04X\n", unsigned(identity), unsigned(strap));

  OperationResult initialized, configured;
  if (!finish(bus, primary, token, initialized) || !expected("initialization", initialized.status)) return false;
  const auto normal = application100Full();
  if (!expected("configure", primary.startConfigure(normal, budget(bus), token), Err::IN_PROGRESS) ||
      !finish(bus, primary, token, configured) || !expected("configuration", configured.status)) return false;
  LinkSnapshot sample;
  if (!expected("sample link", primary.readLinkStatus(sample, {bus.nowUs + 100, 10}))) return false;
  render("primary", primary);
  render("peer", peer);

  // Cancel an admitted verification before its first poll. Delivery succeeds
  // even though the retained operation result says CANCELLED.
  OperationResult cancelled;
  if (!expected("verify", primary.startVerify(budget(bus), token), Err::IN_PROGRESS) ||
      !expected("cancel", primary.cancel(token)) ||
      !expected("take cancelled verification", primary.takeResult(token, cancelled)) ||
      !expected("cancelled verification", cancelled.status, Err::CANCELLED)) return false;
  std::printf("verification token=%" PRIu64 " status=%s\n", cancelled.token.value,
              errorName(cancelled.status.code));

  // Simulate loss of the acknowledgement after changing the advertisement.
  endpoint.loseNextAdvertisementAck();
  OperationResult failed;
  if (!expected("change advertisement",
                primary.startConfigure(allNegotiatedTechnologies(), budget(bus), token), Err::IN_PROGRESS) ||
      !finish(bus, primary, token, failed) ||
      !expected("failed write", failed.status, Err::MDIO_TIMEOUT)) return false;
  std::printf("failed token=%" PRIu64 " status=%s detail=%ld mutationPossible=%d cleanupOwed=%d release=%s\n",
              failed.token.value, errorName(failed.status.code),
              static_cast<long>(failed.status.detail), failed.mutationPossible, failed.cleanupOwed,
              errorName(failed.failingBatch.release.code));
  render("after write failure", primary);

  // Owner decision: the fault has been removed in the model. CONFIGURE set
  // the barrier, so a new CONFIGURE may explicitly restore the 100/full policy.
  const auto transport = primary.transportSnapshot();
  const auto slot = primary.operationSnapshot();
  if (!failed.mutationPossible || !failed.failingBatch.effectPossible || !slot.cleanupOwed ||
      slot.temporaryMayBeActive || transport.stopped || transport.clockInvalid ||
      !failed.failingBatch.release.ok() || !transport.controllerReusable) {
    std::fputs("Write or controller evidence does not admit restoration\n", stderr);
    return false;
  }
  OperationResult restored;
  if (!expected("admit restoration", primary.startConfigure(normal, budget(bus), token), Err::IN_PROGRESS) ||
      !finish(bus, primary, token, restored) || !expected("restoration", restored.status)) return false;
  std::printf("restoration token=%" PRIu64 " status=%s persistentRestored=%d primary=%s\n",
              restored.token.value, errorName(restored.status.code),
              restored.persistentRestored, errorName(failed.status.code));
  return restored.persistentRestored && !primary.operationSnapshot().cleanupOwed;
}
} // namespace

int main() {
  example::Controller bus;
  example::Endpoint first(bus, 1, 0x0123), second(bus, 2, 0x0124);
  Driver primary, peer;
  const bool completed = expected("bind primary", primary.bind(first.config())) &&
                         expected("bind peer", peer.bind(second.config())) &&
                         demonstrate(bus, first, primary, peer);
  OperationResult outstanding;
  const bool primaryEnded = expected("end primary", example::endBinding(primary, outstanding));
  if (outstanding.token.value != 0) {
    std::fprintf(stderr, "primary exit token=%" PRIu64 " status=%s detail=%ld cleanupOwed=%d\n",
                 outstanding.token.value, errorName(outstanding.status.code),
                 static_cast<long>(outstanding.status.detail), outstanding.cleanupOwed);
  }
  const bool peerEnded = expected("end peer", peer.end());
  return completed && primaryEnded && peerEnded ? 0 : 1;
}
