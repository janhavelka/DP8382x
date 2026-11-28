/// @file DP83822InterfaceMode.cpp
/// @brief Cooperative boot-interface transition and retained RMII restart evidence.
#include <DP8382x/DP8382x.h>

namespace DP8382x {
namespace {
constexpr uint16_t MODE_BITS = 0x0220;
constexpr uint16_t CLOCK_ROLE = 0x0080;
constexpr uint16_t LOWER_MUX = 0x0077;
constexpr uint16_t UPPER_MUX = 0x7700;
constexpr uint16_t RMII_LITERAL = 0x4300;

MacInterface modeOf(uint16_t word) noexcept {
  if (word & 0x0200U) { return MacInterface::RGMII; }
  return (word & 0x0020U) ? MacInterface::RMII : MacInterface::MII;
}

uint16_t modeMask(MacInterface target) noexcept {
  // RGMII takes precedence over RMII_EN, whose dormant strap value is retained.
  if (target == MacInterface::RGMII) { return 0x0200; }
  return target == MacInterface::RMII ? MODE_BITS | CLOCK_ROLE : MODE_BITS;
}

uint16_t requestedMode(const Config& config) noexcept {
  if (config.interface == MacInterface::RGMII) { return 0x0200; }
  if (config.interface == MacInterface::MII) { return 0; }
  return config.rmiiClock == RmiiClock::FOLLOWER_50MHZ ? 0x00A0 : 0x0020;
}

MdioBatch direct(uint8_t address, FrameKind kind, uint16_t value = 0) noexcept {
  MdioBatch batch;
  batch.frameCount = 1;
  batch.frames[0] = {kind, address, value, 0, NO_READ_INDEX};
  return batch;
}
} // namespace

void DP8382x::_beginP22Mode() noexcept {
  _initStep = InitStep::P22_INTERFACE_MODE;
  _operation.phase = _operation.kind == OperationKind::VERIFY ? OperationPhase::VERIFY : OperationPhase::RESTORE;
  _operation.nextPollValid = false;
  _p22ModeStep = P22ModeStep::READ_MODE;
}

Status DP8382x::_admitP22Mode(const IoBudget& budget, uint64_t upper) const noexcept {
  // Reserve a full possible edge before the consuming RCSR read, and again
  // before its first target write. Hardware may need more than one status poll.
  uint32_t frames = 0, callbacks = 0, wait = 0;
  switch (_p22ModeStep) {
    case P22ModeStep::READ_MODE:
      if (_operation.kind == OperationKind::VERIFY) {
        frames = _p22MuxValid ? 5U : 1U;
        callbacks = _p22MuxValid ? 2U : 1U;
      } else {
        frames = 26; callbacks = 9; wait = _operationBudget.pollIntervalUs;
      }
      break;
    case P22ModeStep::WRITE_MODE:
      frames = 21; callbacks = 7; wait = _operationBudget.pollIntervalUs;
      break;
    case P22ModeStep::RESTART:
      frames = _p22Entering ? 12U : 7U;
      callbacks = _p22Entering ? 5U : 4U;
      wait = _operationBudget.pollIntervalUs;
      break;
    default: return Status::Ok();
  }
  const auto& bounds = _config.transport.bounds;
  const uint64_t cost = uint64_t{frames} * bounds.frameUs + uint64_t{callbacks} * bounds.fixedUs +
                        wait + (wait ? uint64_t{2} * bounds.clockLagUs : 0U);
  if (budget.maxFrames < frames) {
    return Status::Error(Err::OPERATION_TIMEOUT, "Insufficient DP83822 mode frames",
                         static_cast<int32_t>(TimeoutDetail::FRAME_BUDGET));
  }
  if (upper >= budget.deadlineUs || cost >= budget.deadlineUs - upper) {
    return Status::Error(Err::OPERATION_TIMEOUT, "Insufficient DP83822 mode deadline",
                         static_cast<int32_t>(TimeoutDetail::BOUND_ADMISSION));
  }
  return Status::Ok();
}

MdioBatch DP8382x::_p22ModeBatch() const noexcept {
  switch (_p22ModeStep) {
    case P22ModeStep::READ_MODE: case P22ModeStep::VERIFY_MODE:
      return direct(0x17, FrameKind::READ);
    case P22ModeStep::READ_MUX: case P22ModeStep::VERIFY_MUX:
      return _mmdBatch(0x0462, FrameKind::READ, 0);
    case P22ModeStep::WRITE_MODE: {
      // Collect both destructive RCSR reads and guard the edge observed before
      // preflight. No status, read-only or reserved bit enters the wire word.
      auto batch = _mmdBatch(0x17, FrameKind::READ, 0);
      const auto mask = modeMask(_config.interface);
      batch.frames[4] = {FrameKind::WRITE, 0x0E, requestedMode(_config),
                         static_cast<uint16_t>(0x1FF3U & ~mask), 3, MODE_BITS | CLOCK_ROLE,
                         static_cast<uint16_t>(_p22PriorMode & (MODE_BITS | CLOCK_ROLE))};
      batch.frameCount = 5;
      return batch;
    }
    case P22ModeStep::WRITE_MUX:
      if (_p22Entering) { return _mmdBatch(0x0462, FrameKind::WRITE, RMII_LITERAL); }
      [[fallthrough]];
    case P22ModeStep::RESTORE_MUX: {
      // Inferred exit restores RX_D3 data. Inferred entry restoration replaces
      // only the two lower fields temporarily destroyed by TI's literal word.
      const bool restore = _p22ModeStep == P22ModeStep::RESTORE_MUX;
      auto batch = _mmdBatch(0x0462, FrameKind::READ, 0);
      const uint16_t mask = restore ? LOWER_MUX : 0x0700U;
      const auto bits = static_cast<uint16_t>(restore ? _p22SavedMux & LOWER_MUX : 0U);
      batch.frames[4] = {FrameKind::WRITE, 0x0E, bits, static_cast<uint16_t>(~mask), 3};
      batch.frameCount = 5;
      return batch;
    }
    case P22ModeStep::RESTART: return direct(0x1F, FrameKind::WRITE, 0x4000);
    case P22ModeStep::WAIT_RESTART: return direct(0x1F, FrameKind::READ);
  }
  return {};
}

Status DP8382x::_advanceP22Mode(Status status, bool called, const MdioBatch& batch) noexcept {
  const uint8_t last = static_cast<uint8_t>(batch.frameCount - 1U);
  const auto& receipt = _transport.lastBatch;
  const auto& target = receipt.frames[last];
  const bool write = batch.frames[last].kind == FrameKind::WRITE;
  if (called && write) {
    const bool complete = _result.failingBatch.completedFrames == batch.frameCount;
    const bool possible = complete || target.effectPossible || target.valueValid ||
                          _transport.violation != TransportViolation::NONE;
    _result.mutationAttempted |= target.attempted;
    _result.mutationCompleted |= complete;
    _result.mutationPossible |= possible;
    _result.failingBatch.effectPossible |= possible;
    if (possible) {
      _initialized = false;
      _p22ModeVerified = false;
      if (_p22ModeStep == P22ModeStep::WRITE_MODE) {
        const bool leaving = modeOf(_p22PriorMode) == MacInterface::RMII && _config.interface != MacInterface::RMII;
        _p22RecipePending |= _p22Entering || leaving;
        _p22MuxValid |= _p22RecipePending;
        _interface.modeValid = false;
      }
      if (_p22ModeStep == P22ModeStep::RESTART) {
        _p22RestartAccepted = complete && _transport.violation == TransportViolation::NONE;
        _p22RestartUncertain = !_p22RestartAccepted;
        _invalidateLink();
        _markEvidenceDiscontinuous();
      }
    }
  }
  if (called && _p22ModeStep == P22ModeStep::WRITE_MODE &&
      _result.failingBatch.completedFrames >= 4 && !batch.frames[4].acceptsRead(receipt.frames[3].value)) {
    _result.mismatch = {true, true, 31, 0x0017, batch.frames[4].requiredMask,
                        batch.frames[4].requiredValue, receipt.frames[3].value};
  }
  _interface.modeRecipePending = _p22RecipePending;
  _interface.modeRestartAccepted = _p22RestartAccepted;
  _interface.modeRestartUncertain = _p22RestartUncertain;
  if (!status.ok()) { return _finishOperation(status); }
  const uint16_t word = target.value;
  const uint16_t desired = requestedMode(_config);
  const uint16_t mask = modeMask(_config.interface);
  const auto mismatch = [&](uint16_t address, uint16_t field, uint16_t expected) {
    _p22ModeVerified = false;
    _initialized = false;
    _result.mismatch = {true, address > 31, static_cast<uint8_t>(address > 31 ? 31 : 0),
                        address, field, expected, word};
    return _finishOperation(Status::Error(Err::CONFIG_MISMATCH, "DP83822 interface readback mismatch"));
  };
  const auto finish = [&]() {
    _p22ModeVerified = true;
    _p22RecipePending = _p22RestartAccepted = false;
    _interface.modeRecipePending = _interface.modeRestartAccepted = false;
    // Subsequent profile tails use their own dispatcher and admission.
    _initStep = InitStep::VERIFY;
    return _finishInitSettings();
  };
  switch (_p22ModeStep) {
    case P22ModeStep::READ_MODE:
      if (_operation.kind == OperationKind::VERIFY && _p22RecipePending) {
        return _finishOperation(Status::Error(Err::BUSY, "An unfinished interface transition requires restoration",
                                              static_cast<int32_t>(BusyDetail::CLEANUP_REQUIRED)));
      }
      _p22PriorMode = word;
      if ((word & mask) == desired) {
        if (!_p22RecipePending) {
          if (!_p22MuxValid) { return finish(); }
          _p22ModeStep = P22ModeStep::VERIFY_MUX;
        } else if (_p22RestartAccepted) {
          _p22ModeStep = P22ModeStep::WAIT_RESTART;
        } else {
          _p22ModeStep = P22ModeStep::READ_MUX;
        }
      } else {
        if (_operation.kind == OperationKind::VERIFY) { return mismatch(0x17, mask, desired); }
        _p22Entering = _config.interface == MacInterface::RMII && !(word & 0x0020U);
        _p22ModeStep = P22ModeStep::READ_MUX;
      }
      break;
    case P22ModeStep::READ_MUX: {
      const bool exiting = modeOf(_p22PriorMode) == MacInterface::RMII && _config.interface != MacInterface::RMII;
      uint16_t clockMask = 0, clockValue = 0;
      if (_interface.desiredValid) { _dp83822ClockRow(0x0462, clockMask, clockValue); }
      const uint16_t ownerMask = _config.dp83822Ioctrl1OwnedMask | clockMask;
      const uint16_t ownerValue = _config.dp83822Ioctrl1OwnedValue | clockValue;
      if ((_p22Entering && ((ownerValue ^ RMII_LITERAL) & ownerMask & UPPER_MUX)) ||
          (_config.interface != MacInterface::RMII && (ownerValue & ownerMask & 0x0700U))) {
        return _finishOperation(Status::Error(Err::INVALID_CONFIG, "DP83822 transition conflicts with GPIO3 owner"));
      }
      if (!exiting && !_p22RecipePending && _config.interface != MacInterface::RMII && (word & 0x0700U)) {
        return mismatch(0x0462, 0x0700, 0);
      }
      // Guard against a live incompatible mux with an unknown external owner.
      // Normal RX_D3 and the exact required upper route are safe to take over.
      if (exiting && (word & 0x0700U) != 0U && (word & 0x0700U) != 0x0300U) {
        return mismatch(0x0462, 0x0700U, 0x0300U);
      }
      if (_p22Entering && (word & 0x0700U) && (word & UPPER_MUX) != RMII_LITERAL) {
        return mismatch(0x0462, UPPER_MUX, RMII_LITERAL);
      }
      if (!_p22MuxValid || (!_p22RecipePending && _p22ModeVerified)) {
        _interface.savedIoctrl1 = word;
        _p22SavedMux = _p22Entering ? static_cast<uint16_t>((word & ~ownerMask) | (ownerValue & ownerMask)) : word;
      }
      _p22ModeStep = (_p22PriorMode & mask) == desired ? P22ModeStep::WRITE_MUX : P22ModeStep::WRITE_MODE;
      break;
    }
    case P22ModeStep::WRITE_MODE:
      _p22ModeStep = _p22RecipePending ? P22ModeStep::WRITE_MUX : P22ModeStep::VERIFY_MODE;
      break;
    case P22ModeStep::WRITE_MUX:
      _p22ModeStep = P22ModeStep::RESTART;
      break;
    case P22ModeStep::RESTART:
      _p22ModeStep = P22ModeStep::WAIT_RESTART;
      _operation.phase = OperationPhase::WAIT;
      return _waitOperation();
    case P22ModeStep::WAIT_RESTART:
      if (word & 0xC000U) { return _waitOperation(); }
      _operation.nextPollValid = false;
      _operation.phase = OperationPhase::RESTORE;
      // Table 8-81 marks the lower LED_1 function RH; zero is also a latched selection.
      _p22ModeStep = _p22Entering ? P22ModeStep::RESTORE_MUX : P22ModeStep::VERIFY_MUX;
      break;
    case P22ModeStep::RESTORE_MUX:
      _p22ModeStep = P22ModeStep::VERIFY_MUX;
      break;
    case P22ModeStep::VERIFY_MUX: {
      // The literal temporarily owns the whole mux. After a completed replay
      // ordinary GPIO configuration can legitimately change the lower fields.
      const uint16_t muxMask = _p22RecipePending ? 0x7777U :
          static_cast<uint16_t>((_p22Entering ? UPPER_MUX : 0x0700U) | _config.dp83822Ioctrl1OwnedMask);
      const uint16_t expected = _p22Entering ? static_cast<uint16_t>(RMII_LITERAL | (_p22SavedMux & LOWER_MUX)) :
                                               static_cast<uint16_t>(_p22SavedMux & 0x7077U);
      if ((word & muxMask) != (expected & muxMask)) { return mismatch(0x0462, muxMask, expected & muxMask); }
      if (!_p22RecipePending) { return finish(); }
      _p22ModeStep = P22ModeStep::VERIFY_MODE;
      break;
    }
    case P22ModeStep::VERIFY_MODE:
      if ((word & mask) != desired) { return mismatch(0x17, mask, desired); }
      return finish();
  }
  return _operation.status;
}
} // namespace DP8382x
