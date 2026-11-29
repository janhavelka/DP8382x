/// @file DP83822Fiber.cpp
/// @brief DP83822IF/HF optical controls and maintenance observation.
#include <DP8382x/DP8382x.h>

#include <limits>

namespace DP8382x {
namespace {
// Vendor MMD 31, table 8-83. GENCFG at 0456h controls different fields.
constexpr uint16_t FIBER_GENCFG = 0x0465;
Status incompatible(const char* message) noexcept {
  return Status::Error(Err::INVALID_CONFIG, message, static_cast<int32_t>(ConfigDetail::LINK_COMBINATION));
}
Status fiberTimeout(TimeoutDetail detail) noexcept {
  return Status::Error(Err::OPERATION_TIMEOUT, "Optical observation allowance exhausted", static_cast<int32_t>(detail));
}
}

uint16_t fiberDriveMvpp(uint8_t code) noexcept {
  // Table 8-68 gives 976 mVpp for index 13. A linear interpolation is inaccurate.
  constexpr uint16_t millivolts[] = {533, 567, 600, 633, 667, 700, 733, 767,
                                     800, 833, 867, 900, 933, 976, 1000, 1033};
  return code < 16U ? millivolts[code] : 0U;
}

Status validateFiberSettings(const FiberSettings& s, Medium medium) noexcept {
  if (medium != Medium::COPPER && medium != Medium::FIBER) {
    return Status::Error(Err::INVALID_PARAM, "Unknown optical profile medium", static_cast<int32_t>(ParamDetail::ENUM_VALUE));
  }
  if (s.driveCode > 15U) {
    return Status::Error(Err::INVALID_PARAM, "FX swing needs a four-bit code", static_cast<int32_t>(ParamDetail::VALUE_WIDTH));
  }
  if ((!s.sdPolarityOwned && s.sdActiveLow) || (!s.driveOwned && s.driveCode != 0U) ||
      (!s.faultOwned && (s.forceLink || s.disableFefGeneration || s.disableFefDetection))) {
    return incompatible("Optical settings require explicit field ownership");
  }
  if (medium != Medium::FIBER && (s.sdPolarityOwned || s.faultOwned || s.driveOwned)) {
    return incompatible("Optical controls require a fiber profile");
  }
  return Status::Ok();
}

detail::FiberRow detail::fiberRow(const FiberSettings& s, uint8_t row) noexcept {
  // SNLS505H tables 8-83, 8-35, 8-68. Zero mask means skip this row entirely.
  if (row == 0U && s.sdPolarityOwned) {
    return {FIBER_GENCFG, 0x0001, static_cast<uint16_t>(s.sdActiveLow ? 1U : 0U)};
  }
  if (row == 1U && s.faultOwned) {
    return {0x0040, 0x2060, static_cast<uint16_t>((s.forceLink ? 0x2000U : 0U) |
        (s.disableFefGeneration ? 0x0040U : 0U) | (s.disableFefDetection ? 0x0020U : 0U))};
  }
  if (row == 2U && s.driveOwned) {
    return {0x0403, 0x0F00, static_cast<uint16_t>(s.driveCode << 8U)};
  }
  return {};
}

MdioBatch DP8382x::_fiberSettingsBatch(uint8_t index, bool write) const noexcept {
  const auto row = detail::fiberRow(_configurationTarget().fiber, index);
  auto batch = _mmdBatch(row.address, FrameKind::READ, 0);
  if (write) {
    batch.frames[batch.frameCount++] = {FrameKind::WRITE, 0x0E, row.value,
        static_cast<uint16_t>(~row.mask), 3};
  }
  return batch;
}

Status DP8382x::startFiberRefresh(bool maintenanceAdmitted, uint32_t waitUs, const OperationBudget& budget,
                                  OperationToken& token) noexcept {
  if (waitUs == 0U || budget.pollIntervalUs == 0U || budget.maxStalledPolls == 0U) {
    return Status::Error(Err::INVALID_PARAM, "Optical refresh needs a finite positive wait and polling policy",
                         static_cast<int32_t>(ParamDetail::BUDGET_RANGE));
  }
  if (!maintenanceAdmitted) { return incompatible("Optical restart requires foreground maintenance admission"); }
  if (!_bound) { return Status::Error(Err::NOT_BOUND, "No transport binding"); }
  if ((_config.variant != Variant::DP83822IF && _config.variant != Variant::DP83822HF) ||
      _config.medium != Medium::FIBER) { return _unsupportedFeature(); }
  const auto idle = _admitDp83822Observation();
  if (!idle.ok()) { return idle; }
  if (_transport.clockInvalid) {
    return Status::Error(Err::INVALID_CONFIG, "Repair clock before optical refresh", static_cast<int32_t>(ConfigDetail::CLOCK_CONTRACT));
  }
  if (_stopped) {
    return Status::Error(Err::BUSY, "Controller quarantined", static_cast<int32_t>(BusyDetail::CONTROLLER_QUARANTINED));
  }
  const auto board = _dp83822BoardStatus();
  if (!board.ok()) { return board; }
  if (!_initialized || !_otherControlsVerified(OperationKind::NONE)) {
    return Status::Error(Err::NOT_INITIALIZED, "Establish the optical profile before refreshing link");
  }
  if (budget.io.deadlineUs == 0U) { return fiberTimeout(TimeoutDetail::DEADLINE); }
  if (budget.io.maxFrames < 8U) { return fiberTimeout(TimeoutDetail::FRAME_BUDGET); }
  _beginOperation(OperationKind::FIBER_REFRESH, budget);
  _fiberWaitUs = waitUs;
  _fiberRefresh = {};
  _fiberRefresh.tokenValue = _operation.token.value;
  _operation.phase = OperationPhase::PREFLIGHT;
  _result.commandRequired = true;
  _result.reset = ResetKind::RESTART;
  token = _operation.token;
  return _operation.status;
}

Status DP8382x::_admitFiberRefresh(const IoBudget& budget, uint64_t upper) const noexcept {
  const auto board = _dp83822BoardStatus();
  if (!board.ok()) { return board; }
  if (!_initialized || !_otherControlsVerified(OperationKind::NONE)) {
    return incompatible("Optical configuration changed during refresh");
  }
  const bool preflight = _operation.phase == OperationPhase::PREFLIGHT;
  const bool waiting = _operation.phase == OperationPhase::WAIT;
  const unsigned frames = preflight ? 8U : waiting ? 2U : 4U;
  const unsigned callbacks = preflight ? 3U : waiting ? 1U : 2U;
  const auto& bounds = _config.transport.bounds;
  // Recheck at submission. Reserve the write, settling time and both reads
  // before issuing the restart. Each later callback has two clock samples.
  const uint64_t reserve = uint64_t{frames} * bounds.frameUs + uint64_t{callbacks} * bounds.fixedUs +
      (waiting ? 0U : _fiberWaitUs) + uint64_t{2U * callbacks - 1U} * bounds.clockLagUs;
  if (frames > budget.maxFrames) { return fiberTimeout(TimeoutDetail::FRAME_BUDGET); }
  if (upper >= budget.deadlineUs || reserve >= budget.deadlineUs - upper) {
    return fiberTimeout(TimeoutDetail::BOUND_ADMISSION);
  }
  return Status::Ok();
}

MdioBatch DP8382x::_fiberRefreshBatch() const noexcept {
  if (_operation.phase == OperationPhase::PREFLIGHT) { return _mmdBatch(0x0040, FrameKind::READ, 0); }
  MdioBatch batch;
  batch.frameCount = 2;
  if (_operation.phase == OperationPhase::COMMAND) {
    // Confirm FX under the same controller lock. CR2 contributes no bits to
    // the command word, which is exactly PHYRCR=4000h (table 8-30).
    batch.frames[0] = {FrameKind::READ, 0x0A, 0, 0, NO_READ_INDEX};
    batch.frames[1] = {FrameKind::WRITE, 0x1F, 0x4000, 0, 0, 0x4000, 0x4000};
  } else {
    batch.frames[0] = {FrameKind::READ, 1, 0, 0, NO_READ_INDEX};
    batch.frames[1] = batch.frames[0];
  }
  return batch;
}

Status DP8382x::_advanceFiberRefresh(Status status, bool called) noexcept {
  const auto completed = called ? _result.failingBatch.completedFrames : 0U;
  const auto& receipt = _transport.lastBatch;
  if (_operation.phase == OperationPhase::PREFLIGHT) {
    if (completed == 4U) {
      const auto word = receipt.frames[3].value;
      _fiberRefresh.forceLinkKnown = true;
      _fiberRefresh.forceLink = (word & 0x2000U) != 0;
      const auto owned = detail::fiberRow(_settings.desired.fiber, 1);
      if (owned.mask && (word & owned.mask) != owned.value) {
        _result.mismatch = {true, true, 31, owned.address, owned.mask, owned.value, word};
        _settings.trust = ConfigurationTrust::DIRTY;
        _settings.observedStale = true;
        if (status.ok()) { status = Status::Error(Err::CONFIG_MISMATCH, "Optical fault controls changed"); }
      }
    }
    if (!status.ok()) { return _finishOperation(status); }
    _operation.phase = OperationPhase::COMMAND;
    return _operation.status;
  }
  if (_operation.phase == OperationPhase::COMMAND) {
    const auto& command = receipt.frames[1];
    _result.commandAccepted = completed == 2U;
    _result.mutationAttempted = called && command.attempted;
    _result.mutationCompleted = _result.commandAccepted;
    _result.mutationPossible = called && (command.completed || command.effectPossible || command.valueValid ||
                                          _transport.violation != TransportViolation::NONE);
    if (called && _transport.violation != TransportViolation::NONE) { _result.failingBatch.effectPossible = true; }
    if (_result.mutationPossible) {
      _invalidateLink();
      _markEvidenceDiscontinuous();
      // The latest post-callback clock upper bound also covers a failed write
      // with possible effects. Preserve the interval across cancel/takeResult.
      _quietPending = true;
      _operation.busQuietValid = false;
      if (!_transport.clockInvalid) {
        const uint64_t upper = _lastTimeUs + _config.transport.bounds.clockLagUs;
        if (_fiberWaitUs <= std::numeric_limits<uint64_t>::max() - upper) {
          _operation.busQuietUntilUs = upper + _fiberWaitUs;
          _operation.busQuietValid = true;
        } else {
          _transport.clockInvalid = true;
          if (status.ok()) { status = fiberTimeout(TimeoutDetail::BOUND_ADMISSION); }
        }
      }
    }
    if (!status.ok()) { return _finishOperation(status); }
    _operation.phase = OperationPhase::WAIT;
    _operation.nextPollAtUs = _operation.busQuietUntilUs;
    _operation.nextPollValid = true;
    return _operation.status;
  }
  // The shared collector receives the same batch once. Keep independent
  // raw words even if a later read, deadline or controller release fails.
  if (completed >= 1U) {
    _fiberRefresh.firstValid = true;
    _fiberRefresh.firstBmsr = receipt.frames[0].value;
  }
  if (completed == 2U) {
    _fiberRefresh.secondValid = true;
    _fiberRefresh.secondBmsr = receipt.frames[1].value;
    _fiberRefresh.linkUp = (_fiberRefresh.secondBmsr & 4U) != 0U;
    if (!_transport.clockInvalid) {
      _fiberRefresh.timeValid = true;
      _fiberRefresh.observedAtUs = _lastTimeUs + _config.transport.bounds.clockLagUs;
    }
  }
  return _finishOperation(status);
}
} // namespace DP8382x
