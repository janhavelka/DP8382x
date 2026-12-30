/// @file DP8382x.cpp
/// @brief Local binding and complete terminal direct/indirect transactions.
#include <DP8382x/DP8382x.h>
#include <DP8382x/CommandTable.h>
#include "DP8382xEvidence.h"
#include "DP8382xHealth.h"
#include "PartTable.h"

#include <limits>

namespace DP8382x {
namespace {

// Keep the caller's common result within the measured storage budget on each ABI.
static_assert(sizeof(void*) != 8 || sizeof(OperationResult) <= 224, "64-bit operation result grew");
static_assert(sizeof(void*) != 4 || sizeof(OperationResult) <= 192, "32-bit operation result grew");

Status configError(ConfigDetail detail) noexcept {
  return Status::Error(Err::INVALID_CONFIG, "Invalid binding or clock contract",
                       static_cast<int32_t>(detail));
}

// Table 7-13. A reserved strap decode (UNKNOWN) cannot match an explicit row.
Dp83822BootInterface bootRow(MacInterface interface, RmiiClock role) noexcept {
  switch (interface) {
    case MacInterface::MII: return Dp83822BootInterface::MII_25MHZ;
    case MacInterface::RGMII: return Dp83822BootInterface::RGMII_25MHZ;
    case MacInterface::RMII:
      if (role == RmiiClock::LEADER_25MHZ) { return Dp83822BootInterface::RMII_LEADER_25MHZ; }
      if (role == RmiiClock::FOLLOWER_50MHZ) { return Dp83822BootInterface::RMII_FOLLOWER_50MHZ; }
      break;
    case MacInterface::UNKNOWN: break;
  }
  return Dp83822BootInterface::AS_WIRED;
}

Status paramError(ParamDetail detail) noexcept {
  return Status::Error(Err::INVALID_PARAM, "Invalid call argument",
                       static_cast<int32_t>(detail));
}

Status timeout(TimeoutDetail detail) noexcept {
  return Status::Error(Err::OPERATION_TIMEOUT, "Aggregate allowance exhausted",
                       static_cast<int32_t>(detail));
}

Status busy(BusyDetail detail) noexcept {
  return Status::Error(Err::BUSY, "Owner admission closed", static_cast<int32_t>(detail));
}

void increment(uint32_t& value) noexcept {
  if (value != std::numeric_limits<uint32_t>::max()) { ++value; }
}

Status assessIdentity(const detail::PartProfile& part, const DeviceIdentity& identity,
                      OperatingMode required) noexcept {
  auto reject = [](Err code, IdentityDetail detail) noexcept {
    return Status::Error(code, "Identity not accepted", static_cast<int32_t>(detail));
  };
  if (identity.id1 == 0U || identity.id2 == 0U) {
    return reject(Err::DEVICE_NOT_FOUND, IdentityDetail::ZERO_ID);
  }
  if (identity.id1 == 0xFFFFU || identity.id2 == 0xFFFFU) {
    return reject(Err::DEVICE_NOT_FOUND, IdentityDetail::ONES_ID);
  }
  if (identity.oui != 0x080028U) { return reject(Err::DEVICE_MISMATCH, IdentityDetail::WRONG_OUI); }
  bool modelAccepted = false;
  for (uint8_t i = 0; i < part.modelCount; ++i) {
    if (identity.model == part.models[i]) { modelAccepted = true; break; }
  }
  if (!modelAccepted) { return reject(Err::DEVICE_MISMATCH, IdentityDetail::WRONG_MODEL); }
  if ((part.revisionMask & (1U << identity.revision)) == 0U) {
    return reject(Err::DEVICE_MISMATCH, IdentityDetail::REVISION_NOT_ACCEPTED);
  }
  if (required != OperatingMode::UNKNOWN && required != identity.mode) {
    return reject(Err::DEVICE_MISMATCH, IdentityDetail::MODE_MISMATCH);
  }
  return Status::Ok();
}

bool isDefault(const FrameResult& frame) noexcept {
  return !frame.attempted && !frame.completed && !frame.valueValid &&
         frame.value == 0U && !frame.effectPossible && frame.completedAtUs == 0U &&
         !frame.timeValid;
}

// SNLS647I detailed tables 8-19..97; policy only. The ledger owns field facts.
enum class Access : uint8_t { SAFE_READ, CONSUMING, SELECTOR, RESERVED_ONLY, FOLLOW_UP, PROCEDURE };
struct RegisterPolicy {
  uint16_t address;
  Access access;
  uint16_t writableMask;
  uint16_t preserveMask;
};
constexpr RegisterPolicy REGISTER_POLICY[] = {
  {0x0411, Access::PROCEDURE, 0, 0}, // TDR_0411
  {0x0000, Access::SAFE_READ, 0, 0}, // BMCR
  {0x0001, Access::CONSUMING, 0, 0}, // BMSR
  {0x0002, Access::SAFE_READ, 0, 0}, // PHYIDR1
  {0x0003, Access::SAFE_READ, 0, 0}, // PHYIDR2
  {0x0004, Access::SAFE_READ, 0, 0}, // ANAR
  {0x0005, Access::SAFE_READ, 0, 0}, // ALNPAR
  {0x0006, Access::CONSUMING, 0, 0}, // ANER
  {0x0007, Access::SAFE_READ, 0, 0}, // ANNPTR
  {0x0008, Access::SAFE_READ, 0, 0}, // ANLNPTR
  {0x0009, Access::SAFE_READ, 0, 0}, // CR1
  {0x000A, Access::SAFE_READ, 0, 0}, // CR2
  {0x000B, Access::SAFE_READ, 0, 0}, // CR3
  {0x000D, Access::SELECTOR, 0, 0}, // REGCR
  {0x000E, Access::SELECTOR, 0, 0}, // ADDAR
  {0x000F, Access::CONSUMING, 0, 0}, // FLDS
  {0x0010, Access::CONSUMING, 0, 0}, // PHYSTS
  {0x0011, Access::SAFE_READ, 0, 0}, // PHYSCR
  {0x0012, Access::CONSUMING, 0, 0}, // MISR1
  {0x0013, Access::CONSUMING, 0, 0}, // MISR2
  {0x0014, Access::CONSUMING, 0, 0}, // FCSCR
  {0x0015, Access::CONSUMING, 0, 0}, // RECR
  {0x0016, Access::SAFE_READ, 0, 0}, // BISCR
  {0x0017, Access::CONSUMING, 0, 0}, // RCSR
  {0x0018, Access::SAFE_READ, 0x0692, 0x0692}, // LEDCR
  {0x0019, Access::SAFE_READ, 0, 0}, // PHYCR
  {0x001A, Access::CONSUMING, 0, 0}, // 10BTSCR
  {0x001B, Access::SAFE_READ, 0, 0}, // BICSR1
  {0x001C, Access::SAFE_READ, 0, 0}, // BICSR2
  {0x001E, Access::FOLLOW_UP, 0, 0}, // CDCR
  {0x001F, Access::SAFE_READ, 0, 0}, // PHYRCR
  {0x0025, Access::SAFE_READ, 0, 0}, // MLEDCR
  {0x0027, Access::SAFE_READ, 0, 0}, // COMPT
  {0x002A, Access::SAFE_READ, 0, 0}, // 10M_CFG
  {0x0117, Access::SAFE_READ, 0, 0}, // FLD_CFG1
  {0x0131, Access::SAFE_READ, 0, 0}, // FLD_CFG2
  {0x0170, Access::SAFE_READ, 0, 0}, // CDSCR
  {0x0171, Access::RESERVED_ONLY, 0, 0}, // CDSCR2
  {0x0173, Access::SAFE_READ, 0, 0}, // CDSCR3
  {0x0175, Access::SAFE_READ, 0, 0}, // TDR_175
  {0x0176, Access::SAFE_READ, 0, 0}, // TDR_176
  {0x0177, Access::SAFE_READ, 0, 0}, // CDSCR4
  {0x0178, Access::SAFE_READ, 0, 0}, // TDR_178
  {0x0180, Access::SAFE_READ, 0, 0}, // CDLRR1
  {0x0181, Access::RESERVED_ONLY, 0, 0}, // CDLRR2
  {0x0182, Access::RESERVED_ONLY, 0, 0}, // CDLRR3
  {0x0183, Access::RESERVED_ONLY, 0, 0}, // CDLRR4
  {0x0184, Access::RESERVED_ONLY, 0, 0}, // CDLRR5
  {0x0185, Access::SAFE_READ, 0, 0}, // CDLAR1
  {0x0186, Access::RESERVED_ONLY, 0, 0}, // CDLAR2
  {0x0187, Access::RESERVED_ONLY, 0, 0}, // CDLAR3
  {0x0188, Access::RESERVED_ONLY, 0, 0}, // CDLAR4
  {0x0189, Access::RESERVED_ONLY, 0, 0}, // CDLAR5
  {0x018A, Access::SAFE_READ, 0, 0}, // CDLAR6
  {0x0218, Access::SAFE_READ, 0, 0}, // MSE_Val
  {0x0302, Access::SAFE_READ, 0, 0}, // IO_CFG1
  {0x0303, Access::SAFE_READ, 0, 0}, // LED0_GPIO_CFG
  {0x0304, Access::SAFE_READ, 0, 0}, // LED1_GPIO_CFG
  {0x0305, Access::SAFE_READ, 0, 0}, // LED2_GPIO_CFG
  {0x0306, Access::SAFE_READ, 0, 0}, // LED3_GPIO_CFG
  {0x0308, Access::SAFE_READ, 0, 0}, // CLK_OUT_LED_STATUS
  {0x030B, Access::SAFE_READ, 0, 0}, // VOD_CFG1
  {0x030C, Access::SAFE_READ, 0, 0}, // VOD_CFG2
  {0x030E, Access::SAFE_READ, 0, 0}, // VOD_CFG3
  {0x0404, Access::RESERVED_ONLY, 0, 0}, // ANA_LD_PROG_SL
  {0x040D, Access::SAFE_READ, 0, 0}, // ANA_RX10BT_CTRL
  {0x0456, Access::SAFE_READ, 0, 0}, // GENCFG
  {0x0460, Access::SAFE_READ, 0, 0}, // LEDCFG
  {0x0461, Access::SAFE_READ, 0, 0}, // IOCTRL
  {0x0467, Access::SAFE_READ, 0, 0}, // SOR1
  {0x0468, Access::SAFE_READ, 0, 0}, // SOR2
  {0x0469, Access::SAFE_READ, 0, 0}, // LEDCFG2
  {0x04A0, Access::SAFE_READ, 0, 0}, // RXFCFG1
  {0x04A1, Access::CONSUMING, 0, 0}, // RXFS
  {0x04A2, Access::SAFE_READ, 0, 0}, // RXFPMD1
  {0x04A3, Access::SAFE_READ, 0, 0}, // RXFPMD2
  {0x04A4, Access::SAFE_READ, 0, 0}, // RXFPMD3
  {0x04A5, Access::SAFE_READ, 0, 0}, // RXFSOP1
  {0x04A6, Access::SAFE_READ, 0, 0}, // RXFSOP2
  {0x04A7, Access::SAFE_READ, 0, 0}, // RXFSOP3
  {0x04D1, Access::PROCEDURE, 0, 0}, // EEECFG3
  {0x04D3, Access::PROCEDURE, 0, 0}, // EEE_04D3
  {0x04DF, Access::PROCEDURE, 0, 0}, // EEE_04DF
  {0x033E, Access::PROCEDURE, 0, 0}, // EEE_033E
  {0x033F, Access::PROCEDURE, 0, 0}, // EEE_033F
  {0x0123, Access::PROCEDURE, 0, 0}, // RECIPE_0123
  {0x031B, Access::PROCEDURE, 0, 0}, // EEE_031B
  {0x0466, Access::PROCEDURE, 0, 0}, // EEE_0466
  {0x04CF, Access::PROCEDURE, 0, 0}, // EEE_04CF
  {0x0416, Access::PROCEDURE, 0, 0}, // EEE_0416
  {0x04F5, Access::PROCEDURE, 0, 0}, // EEE_04F5
  {0x04E0, Access::PROCEDURE, 0, 0}, // EEE_04E0
  {0x031F, Access::PROCEDURE, 0, 0}, // EEE_031F
  {0x04F4, Access::PROCEDURE, 0, 0}, // EEE_04F4
  {0x0428, Access::PROCEDURE, 0, 0}, // RECIPE_0428
  {0x0122, Access::PROCEDURE, 0, 0}, // LOOP_0122
  {0x0130, Access::PROCEDURE, 0, 0}, // LOOP_0130
};
constexpr bool validPolicy() noexcept {
  for (const auto& row : REGISTER_POLICY) {
    if (row.writableMask != 0U && row.access != Access::SAFE_READ) { return false; }
  }
  return true;
}
static_assert(validPolicy(), "Raw RMW must not consume evidence");
// Unbound calls still validate address/access syntax before returning NOT_BOUND.
detail::RegisterMap policyMap(const detail::PartProfile* part) noexcept {
  return part == nullptr ? detail::RegisterMap::DP83826 : part->map;
}
const RegisterPolicy* registerPolicy(detail::RegisterMap map, uint32_t address) noexcept {
  if (map == detail::RegisterMap::DP83822) {
    // SNLS505H tables 8-1..30 and 8-84/85. Destructive and mixed words
    // stay with their collectors. Every configuration write has a typed owner.
    switch (address) {
      case 0x00: case 0x02: case 0x03: case 0x04: case 0x05: case 0x07: case 0x08:
      case 0x09: case 0x0A: case 0x0B: case 0x11: case 0x19: case 0x1F:
      case 0x0467: case 0x0468: {
        static constexpr RegisterPolicy observation{0, Access::SAFE_READ, 0, 0};
        return &observation;
      }
      default: return nullptr;
    }
  }
  if (map == detail::RegisterMap::DP83825) {
    // SNLS638C tables 7-1 through 7-103. Selectors, consuming words,
    // recipe-only addresses and reserved registers have no raw read path.
    switch (address) {
      case 0x00: case 0x02: case 0x03: case 0x04: case 0x05: case 0x07: case 0x08:
      case 0x09: case 0x0A: case 0x0B: case 0x11: case 0x19: case 0x1F:
      case 0x0302: case 0x0456: case 0x0467: break;
      // SNLS638C tables 7-27..34, 7-40..62, 7-78..86. These words
      // have no destructive read. Configuration writes stay with their owners.
      case 0x0018: case 0x001C: case 0x0025: case 0x0027:
      case 0x0170: case 0x0173: case 0x0175: case 0x0176: case 0x0177: case 0x0178:
      case 0x0180: case 0x0185: case 0x018A: case 0x0308: case 0x030B: case 0x030C:
      case 0x0428: case 0x0460: case 0x0468: case 0x0469: case 0x04A0:
      case 0x04A2: case 0x04A3: case 0x04A4: {
        static constexpr RegisterPolicy observation{0, Access::SAFE_READ, 0, 0};
        return &observation;
      }
      case 0x0305: {
        static constexpr RegisterPolicy pin2Mux{0x0305, Access::SAFE_READ, 7, 0xFFFF};
        return &pin2Mux;
      }
      default: return nullptr;
    }
  } else if (map != detail::RegisterMap::DP83826 && map != detail::RegisterMap::DP83826A) { return nullptr; }
  for (const auto& row : REGISTER_POLICY) {
    if (row.address == address) { return &row; }
  }
  return nullptr;
}
bool readable(detail::RegisterMap map, uint32_t address) noexcept {
  const auto* row = registerPolicy(map, address);
  return row != nullptr && row->access == Access::SAFE_READ;
}
uint16_t writableMask(detail::RegisterMap map, uint32_t address) noexcept {
  const auto* row = registerPolicy(map, address);
  // The original LEDCR whole-word maintenance contract does not cover A pin routing.
  return row == nullptr || map == detail::RegisterMap::DP83826A ? uint16_t{0} : row->writableMask;
}
bool readableMmd(detail::RegisterMap map, uint32_t devad, uint32_t address) noexcept {
  if (map == detail::RegisterMap::DP83825 || map == detail::RegisterMap::DP83822) {
    if (devad == cmd::DEVAD_VENDOR) { return readable(map, address); }
    // SNLS638C tables 7-98..103: low wire offsets in the specified MMD.
    // PCS 0001 and 0016 consume evidence and go through acquireEvidence.
    return (devad == 3U && (address == 0U || address == 0x14U)) ||
           (devad == 7U && (address == 0x3CU || address == 0x3DU));
  }
  if (map != detail::RegisterMap::DP83826 && map != detail::RegisterMap::DP83826A) { return false; }
  if (devad == cmd::DEVAD_VENDOR && readable(map, address)) { return true; }
  for (const auto& row : cmd::EEE_REGISTERS) {
    if (row.devad == devad && row.address == address && row.safeRead) { return true; }
  }
  return false;
}
Status checkMmdCall(uint32_t devad, uint32_t address, bool widthOk = true) noexcept {
  if (devad > 31U || address > 0xFFFFU) { return paramError(ParamDetail::ADDRESS_RANGE); }
  if (!widthOk) { return paramError(ParamDetail::VALUE_WIDTH); }
  if (devad != 3U && devad != 7U && devad != cmd::DEVAD_VENDOR) { return paramError(ParamDetail::ACCESS_POLICY); }
  return Status::Ok();
}
MdioBatch directBatch(uint8_t address, FrameKind kind, uint16_t value = 0) noexcept {
  MdioBatch batch;
  batch.frameCount = 1;
  batch.frames[0] = {kind, address, value, 0, NO_READ_INDEX};
  return batch;
}

MdioBatch identityBatch() noexcept {
  auto batch = directBatch(cmd::REG_PHYIDR1, FrameKind::READ);
  batch.frameCount = 2;
  batch.frames[1] = {FrameKind::READ, cmd::REG_PHYIDR2, 0, 0, NO_READ_INDEX};
  return batch;
}

// SNLS647I 8.3.11.1/.4/.5: fresh complete nonincrementing selection per call.
// Whole words construct REGCR, so no reserved/uninitialized SDK bits can leak.
MdioBatch makeMmdBatch(uint16_t address, FrameKind kind, uint16_t value, uint16_t devad = cmd::DEVAD_VENDOR) noexcept {
  MdioBatch batch;
  batch.frameCount = 4;
  batch.frames[0] = {FrameKind::WRITE, cmd::REG_REGCR, devad, 0, NO_READ_INDEX};
  batch.frames[1] = {FrameKind::WRITE, cmd::REG_ADDAR, address, 0, NO_READ_INDEX};
  batch.frames[2] = {FrameKind::WRITE, cmd::REG_REGCR, static_cast<uint16_t>(0x4000U | devad), 0, NO_READ_INDEX};
  batch.frames[3] = {kind, cmd::REG_ADDAR, value, 0, NO_READ_INDEX};
  return batch;
}

// A terminal backend can report only these code-local details. Raw reports
// remain untouched in the snapshot; normalized diagnostics always use static text.
bool validStatus(const Status& status, bool release) noexcept {
  if (status.msg == nullptr) { return false; }
  switch (status.code) {
    case Err::OK: return status.detail == 0;
    case Err::MDIO_ERROR: case Err::MDIO_TIMEOUT: return true;
    case Err::CONFIG_MISMATCH: return !release && status.detail == 0;
    case Err::BUSY:
      return !release &&
             (status.detail == static_cast<int32_t>(BusyDetail::OWNER_ADMISSION) ||
              status.detail == static_cast<int32_t>(BusyDetail::CONTROLLER_QUARANTINED));
    case Err::OPERATION_TIMEOUT:
      return !release && status.detail >= static_cast<int32_t>(TimeoutDetail::DEADLINE) &&
             status.detail <= static_cast<int32_t>(TimeoutDetail::POLL_BUDGET);
    default: return false;
  }
}

Status normalize(const Status& status, bool release) noexcept {
  const Err code = validStatus(status, release) ? status.code : Err::MDIO_ERROR;
  return {code, status.detail, errorName(code)};
}

struct FrameAudit { uint8_t attempted; uint8_t completed; bool valid; };
FrameAudit auditFrames(const MdioBatch& batch, const BatchResult& result,
                       bool clockValid, uint64_t before, uint64_t upper) noexcept {
  bool reportValid = true;
  bool rejectedRead = false;
  bool prefixOpen = true;
  uint8_t attempted = 0;
  uint8_t completed = 0;
  uint64_t previousStamp = before;
  for (uint8_t i = 0; i < MAX_BATCH_FRAMES; ++i) {
    const auto& frame = result.frames[i];
    if (i < batch.frameCount && prefixOpen) {
      const auto& request = batch.frames[i];
      if (request.readIndex < i && !request.acceptsRead(result.frames[request.readIndex].value)) {
        rejectedRead = true;
        prefixOpen = false;
      }
    }
    if (i >= batch.frameCount || !prefixOpen || !frame.attempted) {
      if (!isDefault(frame)) { reportValid = false; }
      prefixOpen = false;
      continue;
    }
    ++attempted;
    const auto kind = batch.frames[i].kind;
    const bool completionValid = frame.completed &&
        (kind == FrameKind::READ ? frame.valueValid : !frame.valueValid);
    // Timing is independent evidence: a bad optional stamp cannot erase a
    // separately valid physical completion, though it prevents publication.
    if (completionValid) { ++completed; }
    const bool frameValid = (!frame.completed || completionValid) &&
                 (!frame.valueValid || (frame.completed && kind == FrameKind::READ)) &&
                 (!frame.timeValid || frame.completed) &&
                 (frame.timeValid || frame.completedAtUs == 0U);
    if (!frameValid) { reportValid = false; }
    if (clockValid && frame.timeValid) {
      if (frame.completedAtUs < previousStamp || frame.completedAtUs > upper) { reportValid = false; }
      else { previousStamp = frame.completedAtUs; }
    }
    // A failed/missing read cannot authorize later dependent writes. Retain the
    // raw remainder for diagnosis, but do not invent a valid physical prefix.
    if (!completionValid) { prefixOpen = false; }
  }
  if (result.status.is(Err::CONFIG_MISMATCH) && !rejectedRead) { reportValid = false; }
  if (result.status.ok() && completed != batch.frameCount) { reportValid = false; }
  if (result.status.code == Err::BUSY && attempted != 0U) { reportValid = false; }
  return {attempted, completed, reportValid};
}
struct ReportAudit { Status primary; Status release; TransportViolation violation; };
ReportAudit classifyReport(const BatchResult& result, const FrameAudit& frames) noexcept {
  ReportAudit out{normalize(result.status, false), normalize(result.releaseStatus, true), TransportViolation::NONE};
  const auto defect = [&](TransportViolation value) { if (out.violation == TransportViolation::NONE) { out.violation = value; } };
  if (!validStatus(result.status, false)) {
    defect(result.status.msg == nullptr ? TransportViolation::NULL_MESSAGE : TransportViolation::STATUS_CODE);
  }
  const bool quarantine = validStatus(result.status, false) && frames.valid &&
      result.status.is(Err::BUSY) && result.status.detail == static_cast<int32_t>(BusyDetail::CONTROLLER_QUARANTINED) && frames.attempted == 0U;
  if (!validStatus(result.releaseStatus, true) ||
      ((!result.releaseStatus.ok() || quarantine) && result.controllerReusable)) {
    defect(TransportViolation::RELEASE_REPORT);
    out.release = Status::Error(Err::MDIO_ERROR, "Invalid release report", result.releaseStatus.detail);
  }
  if (!frames.valid) {
    defect(TransportViolation::FRAME_REPORT);
    out.primary = Status::Error(Err::MDIO_ERROR, "Invalid frame report", result.status.detail);
  }
  if (out.release.ok() && !result.controllerReusable && !quarantine) {
    defect(TransportViolation::CONTROLLER_STATE);
    out.release = Status::Error(Err::MDIO_ERROR, "Controller state uncertain");
  }
  return out;
}
Status admitBudget(const IoBudget& budget, const TransportBounds& bounds,
                   uint8_t frames, uint64_t raw, uint64_t upper) noexcept {
  const uint64_t bound = uint64_t{bounds.fixedUs} + uint64_t{frames} * bounds.frameUs;
  if (raw >= budget.deadlineUs) { return timeout(TimeoutDetail::DEADLINE); }
  if (budget.maxFrames < frames) { return timeout(TimeoutDetail::FRAME_BUDGET); }
  if (upper >= budget.deadlineUs || bound >= budget.deadlineUs - upper) { return timeout(TimeoutDetail::BOUND_ADMISSION); }
  return Status::Ok();
}

// OP-6: reserve both bounded transfers, quantization and one scheduled wait.
Status admitReset(const IoBudget& budget, const TransportBounds& bounds,
                  uint64_t raw, uint32_t interval, uint8_t commandFrames = 1, uint8_t pollFrames = 1) noexcept {
  const uint64_t reserve = uint64_t{4} * bounds.clockLagUs +
      uint64_t{2} * bounds.fixedUs + (uint64_t{commandFrames} + pollFrames) * bounds.frameUs + interval;
  if (budget.maxFrames < uint32_t{commandFrames} + pollFrames || raw >= budget.deadlineUs ||
      reserve >= budget.deadlineUs - raw) { return timeout(TimeoutDetail::BOUND_ADMISSION); }
  return Status::Ok();
}

// Acquisition order captures PHYSTS mirrors before their clearing sources.
constexpr uint16_t EVIDENCE_ADDRESSES[] = {
  0x0010, 0x0001, 0x0006, 0x000F, 0x0012, 0x0013,
  0x0014, 0x0015, 0x0017, 0x001A, 0x04A1, 0x0016, 0x001B, 0x0001, 0x0016, 0x000C
};
uint16_t evidenceDevad(uint8_t index) noexcept {
  return index == static_cast<uint8_t>(EvidenceSource::EEE_STATUS) ||
         index == static_cast<uint8_t>(EvidenceSource::EEE_ERRORS) ? 3U : 31U;
}
int evidenceIndex(uint16_t address, uint16_t devad = 31) noexcept {
  for (uint8_t i = 0; i < static_cast<uint8_t>(EvidenceSource::COUNT); ++i) {
    if (EVIDENCE_ADDRESSES[i] == address && evidenceDevad(i) == devad) { return i; }
  }
  return -1;
}

// Sourced occurrence bits only. Ambiguous current/RC words remain raw evidence.
uint16_t eventMask(Variant variant, uint16_t address) noexcept {
  switch (address) {
    case 0x000C: // DP83825I table 7-15. Latch sharing with MISR1 is unknown.
    case cmd::REG_MISR1: case cmd::REG_MISR2: return 0xFF00; // Tables 8-36/37; exclude enables.
    case cmd::REG_FLDS: return cmd::MASK_FLDS_CAUSES;
    case cmd::REG_ANER: return cmd::MASK_ANER_PAGE;
    case cmd::REG_10BTSCR: return cmd::MASK_10BTSCR_POLARITY; // Table 8-44; clears mirrored history.
    case cmd::REG_BISCR: return isDp83822(variant) ? 0x0400 : 0; // SNLS505H 8-22: sync loss is RC.
    case cmd::REG_RCSR: return variant == Variant::DP83825I || isDp83822(variant) ? 0x000C : 0;
    case cmd::REG_RXFS:
      if (isDp83822(variant)) { return 0x00E3; } // Table 8-88 includes the pattern flag.
      return cmd::MASK_RXFS_SFD_ERROR | cmd::MASK_RXFS_BAD_CRC |
        cmd::MASK_RXFS_SECURE_ON_ERROR | cmd::MASK_RXFS_MAGIC_PACKET;
    default: return 0;
  }
}

// Guards defensive reentry through either callback, including local teardown.
// It is not a mutex: the application must serialize all real concurrent callers.
struct CallGuard {
  bool& active;
  explicit CallGuard(bool& flag) noexcept : active(flag) { active = true; }
  ~CallGuard() noexcept { active = false; }
};

} // namespace

MdioBatch DP8382x::_mmdBatch(uint16_t address, FrameKind kind, uint16_t value, uint16_t devad) noexcept {
  return makeMmdBatch(address, kind, value, devad);
}

bool decodeDp83822Straps(const StrapEvidence& capture, Dp83822Straps& output) noexcept {
  if (capture.stale || !capture.sor1Valid || !capture.sor2Valid) { return false; }

  // Tables 8-84/85 store mode numbers minus one, not the two function bits in table 7-10.
  const auto mode = [](uint16_t word, unsigned shift) {
    return ((static_cast<unsigned>(word) >> shift) & 3U) + 1U;
  };
  const auto middle = [](unsigned pinMode) { return pinMode == 2U || pinMode == 3U; };
  const auto col = mode(capture.sor1, 10);
  const auto rxD0 = mode(capture.sor1, 12);
  const auto rxD1 = mode(capture.sor1, 14);
  const auto rxD2 = mode(capture.sor2, 0);
  const auto rxD3 = mode(capture.sor2, 2);
  const auto rxEr = mode(capture.sor1, 8);
  const auto rxDv = mode(capture.sor1, 4);
  const auto led0 = mode(capture.sor1, 0);

  Dp83822Straps decoded;
  decoded.phyAddress = static_cast<uint8_t>(
      (col >= 3U ? 1U : 0U) | (rxD0 >= 3U ? 2U : 0U) | (rxD1 >= 3U ? 4U : 0U) |
      (rxD2 >= 3U ? 8U : 0U) | (rxD3 >= 3U ? 16U : 0U));
  const bool fiber = middle(col);
  decoded.medium = fiber ? Medium::FIBER : Medium::COPPER;
  decoded.autoMdix = !fiber && rxEr >= 3U;
  decoded.signalDetect = fiber && rxEr >= 3U;
  decoded.eeeEnabled = middle(rxD1);
  decoded.fastLinkDrop = middle(rxD2);
  decoded.crsMode = static_cast<uint8_t>(mode(capture.sor1, 6));

  // Table 7-13 gives RGMII priority over RMII_EN and reserves RGMII with XI_50.
  const bool xi50 = rxDv == 2U || rxDv == 4U;
  if (middle(rxEr)) {
    if (!xi50) { decoded.interface = MacInterface::RGMII; }
  } else if (rxDv >= 3U) {
    decoded.interface = MacInterface::RMII;
    decoded.rmiiClock = xi50 ? RmiiClock::FOLLOWER_50MHZ : RmiiClock::LEADER_25MHZ;
  } else if (!xi50) {
    decoded.interface = MacInterface::MII;
  }

  // LED_0 supplies AN_0 only in functional modes. Retain other strap evidence in test mode.
  decoded.led0TestMode = middle(led0);
  decoded.autonegotiation = !fiber && !middle(rxD3);
  if (!decoded.led0TestMode) {
    const bool hundred = fiber || !middle(rxD0);
    const bool full = led0 == 4U;
    if (decoded.autonegotiation) {
      decoded.technologyMask = LINK_10_HALF;
      if (full) { decoded.technologyMask |= LINK_10_FULL; }
      if (hundred) { decoded.technologyMask |= LINK_100_HALF; }
      if (hundred && full) { decoded.technologyMask |= LINK_100_FULL; }
    } else if (hundred) {
      decoded.technologyMask = full ? LINK_100_FULL : LINK_100_HALF;
    } else {
      decoded.technologyMask = full ? LINK_10_FULL : LINK_10_HALF;
    }
  }
  output = decoded;
  return true;
}

bool strapAddressMax(Variant variant, uint8_t& maximum) noexcept {
  const auto* part = detail::findPart(variant);
  if (!part) { return false; }
  maximum = part->strapAddressMax;
  return true;
}

Status DP8382x::bind(const Config& config) noexcept {
  const auto* part = detail::findPart(config.variant);
  if (part == nullptr ||
      (config.interface != MacInterface::UNKNOWN && config.interface != MacInterface::MII &&
       config.interface != MacInterface::RMII && config.interface != MacInterface::RGMII) ||
      (config.requiredMode != OperatingMode::UNKNOWN && config.requiredMode != OperatingMode::BASIC &&
       config.requiredMode != OperatingMode::ENHANCED)) {
    return configError(ConfigDetail::ENUM_VALUE);
  }
  if (config.dp83822Led1Mode > 4U || (config.dp83822Led1Mode && !isDp83822(config.variant))) {
    return configError(ConfigDetail::ENUM_VALUE);
  }
  if (!isValidPhyAddress(config.phyAddress)) { return configError(ConfigDetail::ADDRESS_RANGE); }
  if ((config.medium != Medium::COPPER && config.medium != Medium::FIBER) ||
      config.dp83822BootMedium > Dp83822BootMedium::FIBER) { return configError(ConfigDetail::ENUM_VALUE); }
  if (config.dp83822BootMedium != Dp83822BootMedium::AS_WIRED && !isDp83822(config.variant)) {
    return configError(ConfigDetail::ENUM_VALUE);
  }
  const bool opticalBoard = config.medium == Medium::FIBER || config.dp83822BootMedium == Dp83822BootMedium::FIBER;
  if (opticalBoard || config.dp83822SignalDetectWired) {
    if (!(part->featureMask & detail::FEATURE_FIBER)) {
      return Status::Error(Err::UNSUPPORTED, "Fiber unavailable on declared part",
                           static_cast<int32_t>(UnsupportedDetail::MEDIUM));
    }
    if (opticalBoard && (config.interface == MacInterface::RGMII || config.dp83822BootInterface == Dp83822BootInterface::RGMII_25MHZ)) {
      return configError(ConfigDetail::SOURCE_GATE);
    }
  }
  const auto mirror = detail::validatePortMirror(config.medium, config.portMirror);
  if (!mirror.ok()) { return mirror; }
  if ((config.variant == Variant::DP83825I && config.mdcHz > 20000000U) ||
      (part->map == detail::RegisterMap::DP83822 && config.mdcHz > 25000000U)) {
    return configError(ConfigDetail::TRANSPORT);
  }
  const auto& transport = config.transport;
  if (transport.executeBatch == nullptr || transport.nowUs == nullptr ||
      transport.bounds.frameUs == 0U || transport.bounds.fixedUs == 0U ||
      transport.bounds.clockLagUs == 0U) { return configError(ConfigDetail::TRANSPORT); }
  if (config.offlineThreshold == 0U) { return configError(ConfigDetail::HEALTH_THRESHOLD); }
  if (config.interface > MacInterface::RGMII) { return configError(ConfigDetail::ENUM_VALUE); }
  if (config.interface == MacInterface::UNKNOWN) { return configError(ConfigDetail::INTERFACE_REQUIRED); }
  if (config.rmiiClock != RmiiClock::UNSPECIFIED && config.rmiiClock != RmiiClock::LEADER_25MHZ &&
      config.rmiiClock != RmiiClock::FOLLOWER_50MHZ) { return configError(ConfigDetail::ENUM_VALUE); }
  if (config.dp83822BootInterface != Dp83822BootInterface::AS_WIRED) {
    if (!isDp83822(config.variant) || config.dp83822BootInterface > Dp83822BootInterface::RGMII_25MHZ) {
      return configError(ConfigDetail::ENUM_VALUE);
    }
    if (config.interface == MacInterface::RMII && config.rmiiClock == RmiiClock::UNSPECIFIED) {
      return Status::Error(Err::INVALID_CONFIG, "Declare the intended DP83822 RMII clock role");
    }
    const bool bootXi50 = config.dp83822BootInterface == Dp83822BootInterface::RMII_FOLLOWER_50MHZ;
    const bool targetXi50 = bootRow(config.interface, config.rmiiClock) == Dp83822BootInterface::RMII_FOLLOWER_50MHZ;
    if (bootXi50 != targetXi50) {
      return Status::Error(Err::INVALID_CONFIG, "DP83822 boot and target require different XI frequencies");
    }
  }
  if (config.dp83822TransitionAdmitted || config.dp83822Ioctrl1OwnedMask || config.dp83822Ioctrl1OwnedValue) {
    if (!isDp83822(config.variant) ||
        (config.dp83822TransitionAdmitted && config.dp83822BootInterface == Dp83822BootInterface::AS_WIRED)) {
      return Status::Error(Err::INVALID_CONFIG, "Declare the DP83822 boot row before admitting mode changes");
    }
    const auto owned = config.dp83822Ioctrl1OwnedMask;
    const auto value = config.dp83822Ioctrl1OwnedValue;
    if ((owned & ~0x7777U) != 0U || (value & ~owned) != 0U) {
      return Status::Error(Err::INVALID_CONFIG, "Invalid GPIO owner mask or value");
    }
    if (config.dp83822SignalDetectWired && (value & 7U)) {
      return Status::Error(Err::INVALID_CONFIG, "GPIO1 output conflicts with signal-detect wiring");
    }
    const bool targetRmii = config.interface == MacInterface::RMII;
    const bool bootRmii = config.dp83822BootInterface == Dp83822BootInterface::RMII_LEADER_25MHZ ||
                          config.dp83822BootInterface == Dp83822BootInterface::RMII_FOLLOWER_50MHZ;
    if (config.dp83822TransitionAdmitted &&
        ((targetRmii && !bootRmii && ((value ^ 0x4300U) & owned & 0x7700U) != 0U) ||
         (!targetRmii && (value & owned & 0x0700U) != 0U))) {
      return Status::Error(Err::INVALID_CONFIG, "DP83822 target conflicts with declared RX_D3 owner");
    }
  }
  if (config.variant == Variant::DP83825I && config.rmiiClock == RmiiClock::UNSPECIFIED) {
    return configError(ConfigDetail::INTERFACE_REQUIRED);
  }
  if (!part->hasOperatingMode && config.requiredMode != OperatingMode::UNKNOWN) {
    return configError(ConfigDetail::ENUM_VALUE);
  }
  const auto interfaceBit = 1U << (static_cast<unsigned>(config.interface) - 1U);
  if ((part->interfaceMask & interfaceBit) == 0U) {
    return Status::Error(Err::UNSUPPORTED, "Declared part does not support this MAC interface",
                         static_cast<int32_t>(UnsupportedDetail::INTERFACE));
  }
  if (_active || _polling || _operation.state == OperationState::RUNNING) { return busy(BusyDetail::OPERATION_ACTIVE); }
  if (_operation.state == OperationState::RESULT_PENDING) { return busy(BusyDetail::RESULT_PENDING); }
  if (_operation.cleanupOwed) { return busy(BusyDetail::CLEANUP_REQUIRED); }
  _part = part;
  _config = config;
  _health = {};
  _transport = {};
  _evidence = {};
  _counters = {};
  _identity = {};
  _identityRejection = {};
  _straps = {};
  _dp83822Medium = {};
  _p22ModeVerified = _p22RecipePending = _p22MuxValid = false;
  _p22RestartUncertain = _p22RestartAccepted = _p22KeepSavedMux = false;
  _p22PriorMode = _p22SavedMux = 0;
  _settings = {};
  _mirrorProved = false;
  _vodProof = VodProof::NONE;
  if (config.medium == Medium::FIBER) {
    _settings.desired = forcedFiberSettings(Duplex::FULL);
    _settings.desiredValid = true;
    _settings.trust = ConfigurationTrust::DIRTY;
  } else if (config.dp83822BootMedium == Dp83822BootMedium::FIBER) {
    _settings.desired.advertisement.technologyMask = LINK_TECHNOLOGY_MASK;
    detail::applyPortMirror(_settings.desired, config.portMirror);
    _settings.desiredValid = true;
    _settings.trust = ConfigurationTrust::DIRTY;
  }
  _fiberRefresh = {};
  _link = {};
  _link.changeTracked = config.medium != Medium::FIBER;
  _configuring = false;
  _cleanupOwner = OperationKind::NONE;
  _identity.declaredVariant = config.variant;
  _loopback = {};
  _bist = {};
  _cable = {};
  _interrupts = {}; _interruptService = {};
  _functionalMode = {};
  _power = {};
  _powerWorking = _powerTailPending = _powerVerifyOnly = _powerPreparingReset = _powerPreparationDone = false;
  _eee = {};
  _stoppablePending = false;
  _priorRxClock = PcsRxClock::RETAIN;
  _sfd = {}; _sfdWorking = _sfdPending = _sfdOwnsWake = false; _sfdMuxOwned = 0;
  _wake = {}; _p22Wake = {}; _wakeWorking = _wakeTailPending = _wakeVerifyOnly = false;
  _pins = {}; _pinResult = {}; _pinsWorking = _pinsDirect = _pinsTailPending = false;
  _quality = {}; _signalQuality = {}; _qualityWorking = _qualityTailPending = false;
  _vodTrimAccepted = false;
  _p22BreakOpaque = _bistOpaqueGainPossible = false;
  _p22Tuning = {}; _analog = {}; _analogWorking = _analogTailPending = false;
  _electrical = {}; _electricalWorking = _electricalRestart = false;
  _interface = {}; _p25TimingApplied = false; _interfaceResult = {}; _interfaceWorking = _interfaceDirect = _interfaceTailPending = false;
  _lpi = {}; _lpiSession = _lpiForceOwned = _lpiWorking = false;
  _eeeWorking = _eeeRecipePending = _eeeCapabilityChecked = _eeeTailPending = _eeeResumeInit = _eeeOpaqueValid = false;
  _interruptWorking = _interruptTailPending = _interruptVerifyOnly = _interruptTestSession = false;
  _autorun = {};
  _autorunTailPending = false;
  _cableCalibration = false;
  _p22Cable = {};
  _cableSession = _cableWorking = _cableRestoreTail = _cableCurrent = false;
  _bistSession = _bistWorking = _bistRestoreTail = _bistCapturePending = false;
  _loopSession = _loopWorking = _loopRestoreTail = false;
  _operation.temporaryMayBeActive = false;
  _timeValid = false;
  _lastTimeUs = 0;
  _stopped = false;
  _bound = true;
  _initialized = false;
  _quietPending = false;
  _operation.busQuietValid = false;
  _operation.busQuietUntilUs = 0;
  return Status::Ok();
}

Status DP8382x::end() noexcept {
  if (_active || _polling || _operation.state == OperationState::RUNNING) { return busy(BusyDetail::OPERATION_ACTIVE); }
  if (_operation.state == OperationState::RESULT_PENDING) { return busy(BusyDetail::RESULT_PENDING); }
  if (_operation.cleanupOwed) { return busy(BusyDetail::CLEANUP_REQUIRED); }
  _part = nullptr;
  _config = {};
  _health = {};
  _transport = {};
  _evidence = {};
  _counters = {};
  _identity = {};
  _identityRejection = {};
  _straps = {};
  _dp83822Medium = {};
  _p22ModeVerified = _p22RecipePending = _p22MuxValid = false;
  _p22RestartUncertain = _p22RestartAccepted = _p22KeepSavedMux = false;
  _p22PriorMode = _p22SavedMux = 0;
  _settings = {};
  _vodProof = VodProof::NONE;
  _fiberRefresh = {};
  _link = {};
  _configuring = false;
  _cleanupOwner = OperationKind::NONE;
  _loopback = {};
  _bist = {};
  _cable = {};
  _interrupts = {}; _interruptService = {};
  _functionalMode = {};
  _power = {};
  _powerWorking = _powerTailPending = _powerVerifyOnly = _powerPreparingReset = _powerPreparationDone = false;
  _eee = {};
  _stoppablePending = false;
  _priorRxClock = PcsRxClock::RETAIN;
  _sfd = {}; _sfdWorking = _sfdPending = _sfdOwnsWake = false; _sfdMuxOwned = 0;
  _wake = {}; _p22Wake = {}; _wakeWorking = _wakeTailPending = _wakeVerifyOnly = false;
  _pins = {}; _pinResult = {}; _pinsWorking = _pinsDirect = _pinsTailPending = false;
  _quality = {}; _signalQuality = {}; _qualityWorking = _qualityTailPending = false;
  _vodTrimAccepted = false;
  _p22BreakOpaque = _bistOpaqueGainPossible = false;
  _p22Tuning = {}; _analog = {}; _analogWorking = _analogTailPending = false;
  _electrical = {}; _electricalWorking = _electricalRestart = false;
  _interface = {}; _p25TimingApplied = false; _interfaceResult = {}; _interfaceWorking = _interfaceDirect = _interfaceTailPending = false;
  // Abandonment authorizes local detach, never a claim that hardware stopped.
  if (_lpiSession) { _lpi.forcedLpi = ForcedLpi::UNCERTAIN; }
  _lpiSession = _lpiForceOwned = _lpiWorking = false;
  _eeeWorking = _eeeRecipePending = _eeeCapabilityChecked = _eeeTailPending = _eeeResumeInit = _eeeOpaqueValid = false;
  _interruptWorking = _interruptTailPending = _interruptVerifyOnly = _interruptTestSession = false;
  _autorun = {};
  _autorunTailPending = false;
  _cableCalibration = false;
  _p22Cable = {};
  _cableSession = _cableWorking = _cableRestoreTail = _cableCurrent = false;
  _bistSession = _bistWorking = _bistRestoreTail = _bistCapturePending = false;
  _loopSession = _loopWorking = _loopRestoreTail = false;
  _operation.temporaryMayBeActive = false;
  _timeValid = false;
  _lastTimeUs = 0;
  _stopped = false;
  _bound = false;
  _initialized = false;
  _quietPending = false;
  _operation.busQuietValid = false;
  _operation.busQuietUntilUs = 0;
  return Status::Ok();
}

Status DP8382x::readClause22(uint32_t registerAddress, uint16_t& value,
                            const IoBudget& budget, bool* invoked) noexcept {
  if (invoked) *invoked = false;
  if (registerAddress > 31U) { return paramError(ParamDetail::ADDRESS_RANGE); }
  if (!readable(policyMap(_part), registerAddress)) { return paramError(ParamDetail::ACCESS_POLICY); }
  const bool p22 = isDp83822(_config.variant);
  if (p22) {
    const auto admission = _dp83822Ready();
    if (!admission.ok()) { return admission; }
  }
  const auto batch = directBatch(static_cast<uint8_t>(registerAddress), FrameKind::READ);
  const Status status = _execute(batch, budget, invoked, false, p22 ? Traffic::DP83822_COPPER : Traffic::RAW);
  if (status.ok()) { value = _transport.lastBatch.frames[0].value; }
  return status;
}

Status DP8382x::readIdentity(DeviceIdentity& identity, const IoBudget& budget, bool* invoked) noexcept {
  if (invoked) *invoked = false;
  return _readIdentity(identity, budget, false, invoked);
}

Status DP8382x::readIdentityAt(uint32_t phyAddress, uint16_t& id1, uint16_t& id2,
                              const IoBudget& budget, bool* invoked) noexcept {
  if (invoked) *invoked = false;
  if (!isValidPhyAddress(phyAddress)) return paramError(ParamDetail::ADDRESS_RANGE);
  if (!_bound) return Status::Error(Err::NOT_BOUND, "No transport binding");
  if (_active || _polling || _operation.state == OperationState::RUNNING) return busy(BusyDetail::OPERATION_ACTIVE);
  if (_operation.state == OperationState::RESULT_PENDING) return busy(BusyDetail::RESULT_PENDING);
  if (_operation.cleanupOwed || _operation.temporaryMayBeActive) return busy(BusyDetail::CLEANUP_REQUIRED);
  const auto status = _execute(identityBatch(), budget, invoked, false, Traffic::RAW, static_cast<uint8_t>(phyAddress));
  if (status.ok()) {
    id1 = _transport.lastBatch.frames[0].value;
    id2 = _transport.lastBatch.frames[1].value;
  }
  return status;
}

Status DP8382x::_readIdentity(DeviceIdentity& identity, const IoBudget& budget, bool operation, bool* invoked) noexcept {
  const auto batch = identityBatch();
  bool called = false;
  Status status = _execute(batch, budget, &called, operation, operation ? _operationTraffic() : Traffic::RAW);
  if (invoked != nullptr) { *invoked = called; }
  if (!called) { return status; } // Local admission never reuses an old receipt.
  const auto& result = _transport.lastBatch;
  if ((status.code == Err::BUSY || status.code == Err::OPERATION_TIMEOUT) &&
      _transport.violation == TransportViolation::NONE &&
      result.releaseStatus.ok() &&
      !result.frames[0].attempted) { return status; }

  DeviceIdentity observed;
  observed.declaredVariant = _config.variant;
  const auto& first = result.frames[0];
  const auto& second = result.frames[1];
  observed.id1Valid = first.attempted && first.completed && first.valueValid;
  observed.id2Valid = observed.id1Valid && second.attempted && second.completed && second.valueValid;
  if (observed.id1Valid) { observed.id1 = first.value; }
  if (observed.id2Valid) { observed.id2 = second.value; }
  if (observed.id2Valid) {
    // Numeric namespaces from SNLS647I tables 8-21/22; suffix is never decoded.
    observed.oui = (uint32_t{observed.id1} << 6U) | ((observed.id2 & 0xFC00U) >> 10U);
    observed.model = static_cast<uint8_t>((observed.id2 & 0x03F0U) >> 4U);
    observed.revision = static_cast<uint8_t>(observed.id2 & 0x000FU);
    if (_part->hasOperatingMode) {
      if (observed.model == 0x11U) { observed.mode = OperatingMode::BASIC; }
      if (observed.model == 0x13U) { observed.mode = OperatingMode::ENHANCED; }
    }
    observed.decodedValid = true;
    if (!_transport.clockInvalid && _transport.violation == TransportViolation::NONE) {
      observed.observedAtUs = _lastTimeUs + _config.transport.bounds.clockLagUs;
      observed.timeValid = true;
    }
  }
  if (status.ok()) {
    status = assessIdentity(*_part, observed, _config.requiredMode);
    _identityRejection = status;
    observed.acceptance = status.ok() ? IdentityAcceptance::ACCEPTED : IdentityAcceptance::REJECTED;
    observed.stale = false;
  }
  if ((_config.variant == Variant::DP83825I || isDp83822(_config.variant)) && !status.ok()) { _identityRejection = status; }
  observed.admissionStatus = status;
  if (!status.ok() || (_identity.decodedValid && observed.decodedValid &&
      (_identity.id1 != observed.id1 || _identity.id2 != observed.id2))) {
    _straps = {};
    _invalidateEvidence(); // Old device-state observations cannot describe a different identity.
  }
  _identity = observed;
  if (!operation && _operation.state == OperationState::RUNNING &&
      (!status.ok() || (_result.identity.decodedValid &&
       (_result.identity.id1 != observed.id1 || _result.identity.id2 != observed.id2)))) {
    _result.identity.stale = true;
    _finishOperation(configError(ConfigDetail::DEVICE_INVALIDATED));
  }
  if (status.ok()) { identity = observed; }
  return status;
}

Capabilities DP8382x::capabilities() const noexcept {
  if (!_bound || _identity.stale || _identity.acceptance != IdentityAcceptance::ACCEPTED) { return {}; }
  // SNLS647I table 4-3 and 8.4.1: both identity modes support MII and RMII.
  // No fixture availability or incomplete typed-feature implementation is inferred.
  const auto copperModes = static_cast<uint8_t>(_part->featureMask & LINK_TECHNOLOGY_MASK);
  const uint8_t fiberModes = (_part->featureMask & detail::FEATURE_FIBER) ? LINK_100_FULL | LINK_100_HALF : 0;
  return {true, _config.medium == Medium::FIBER ? fiberModes : copperModes,
          _part->interfaceMask, (_part->featureMask & detail::FEATURE_COPPER) != 0U,
          (_part->featureMask & detail::FEATURE_FIBER) != 0U, false, _config.variant, copperModes, fiberModes};
}

Status DP8382x::_admitDp83822Observation() const noexcept {
  if (!_bound) { return Status::Error(Err::NOT_BOUND, "No transport binding"); }
  if (!isDp83822(_config.variant)) {
    return Status::Error(Err::UNSUPPORTED, "Observation requires a DP83822", static_cast<int32_t>(UnsupportedDetail::FEATURE));
  }
  if (_active || _polling || _operation.state == OperationState::RUNNING) { return busy(BusyDetail::OPERATION_ACTIVE); }
  if (_operation.state == OperationState::RESULT_PENDING) { return busy(BusyDetail::RESULT_PENDING); }
  if (_operation.cleanupOwed || _operation.temporaryMayBeActive) { return busy(BusyDetail::CLEANUP_REQUIRED); }
  if (!_identity.admissionStatus.ok()) { return _identity.admissionStatus; }
  if (_identity.stale) { return configError(ConfigDetail::DEVICE_INVALIDATED); }

  return Status::Ok();
}

MdioBatch DP8382x::_dp83822StrapBatch() const noexcept {
  // SNLS505H tables 8-84/85. Each latch gets a full nonincrementing selection.
  auto batch = _mmdBatch(0x0467, FrameKind::READ, 0);
  const auto second = _mmdBatch(0x0468, FrameKind::READ, 0);
  for (uint8_t i = 0; i < second.frameCount; ++i) { batch.frames[batch.frameCount++] = second.frames[i]; }
  return batch;
}

Status DP8382x::captureDp83822Straps(const IoBudget& budget, bool* invoked) noexcept {
  if (invoked) { *invoked = false; }
  const auto admission = _admitDp83822Observation();
  if (!admission.ok()) { return admission; }
  const auto batch = _dp83822StrapBatch();
  if (budget.maxFrames < batch.frameCount) { return timeout(TimeoutDetail::FRAME_BUDGET); }
  if (budget.deadlineUs == 0U) { return timeout(TimeoutDetail::DEADLINE); }
  bool called = false;
  const auto status = _execute(batch, budget, &called, false, Traffic::DP83822_OBSERVATION);
  if (invoked) { *invoked = called; }
  if (called) {
    _retainDp83822Straps(batch, status);
    if (!_dp83822BoardStatus().ok()) { _invalidateDp83822Board(); }
  }
  return status;
}

void DP8382x::_retainDp83822Straps(const MdioBatch& batch, Status status) noexcept {
  const auto& receipt = _transport.lastBatch;
  const auto prefix = auditFrames(batch, receipt, false, 0, 0);
  _straps = {};
  if (prefix.completed >= 4U) {
    _straps.sor1 = receipt.frames[3].value;
    _straps.sor1Valid = true;
  }
  if (prefix.completed == 8U) {
    _straps.sor2 = receipt.frames[7].value;
    _straps.sor2Valid = true;
  }
  if (status.ok()) {
    _straps.observedAtUs = _lastTimeUs + _config.transport.bounds.clockLagUs;
    _straps.timeValid = true;
    _straps.stale = false;
  }
}

Status DP8382x::observeDp83822Medium(const IoBudget& budget, bool* invoked) noexcept {
  if (invoked) { *invoked = false; }
  const auto admission = _admitDp83822Observation();
  if (!admission.ok()) { return admission; }
  if (!budget.maxFrames) { return timeout(TimeoutDetail::FRAME_BUDGET); }
  if (!budget.deadlineUs) { return timeout(TimeoutDetail::DEADLINE); }
  return _execute(directBatch(cmd::REG_CR2, FrameKind::READ), budget, invoked, false,
                  Traffic::DP83822_OBSERVATION);
}

Status DP8382x::readDp83822Interface(MacInterface& output, const IoBudget& budget, bool* invoked) noexcept {
  if (invoked) { *invoked = false; }
  const auto admission = _admitDp83822Observation();
  if (!admission.ok()) { return admission; }
  const auto ready = _dp83822Ready();
  if (!ready.ok()) { return ready; }
  if (!budget.maxFrames) { return timeout(TimeoutDetail::FRAME_BUDGET); }
  if (!budget.deadlineUs) { return timeout(TimeoutDetail::DEADLINE); }
  const auto status = _execute(directBatch(cmd::REG_RCSR, FrameKind::READ), budget, invoked, false,
                               Traffic::DP83822_COPPER);
  if (status.ok()) { output = _interface.observedInterface; }
  return status;
}

Medium DP8382x::_dp83822BootMedium() const noexcept {
  if (_config.dp83822BootMedium == Dp83822BootMedium::AS_WIRED) { return _config.medium; }
  return _config.dp83822BootMedium == Dp83822BootMedium::FIBER ? Medium::FIBER : Medium::COPPER;
}

bool DP8382x::_allowDp83822BootMedium() const noexcept {
  // Cable stop uses HARD, which can relatch fiber before copper is reselected.
  return _operation.kind == OperationKind::INITIALIZE || _operation.kind == OperationKind::CABLE_STOP;
}

RmiiClock DP8382x::_rmiiClockRole() const noexcept {
  if (_config.rmiiClock != RmiiClock::UNSPECIFIED) { return _config.rmiiClock; }
  Dp83822Straps pins;
  if (isDp83822(_config.variant) && _config.interface == MacInterface::RMII &&
      decodeDp83822Straps(_straps, pins)) { return pins.rmiiClock; }
  return RmiiClock::UNSPECIFIED;
}

Status DP8382x::_dp83822BoardStatus(bool allowBoot) const noexcept {
  if (!_identity.admissionStatus.ok()) { return _identity.admissionStatus; }
  Dp83822Straps pins;
  if (_identity.stale || !decodeDp83822Straps(_straps, pins) ||
      !_dp83822Medium.valid || _dp83822Medium.stale) {
    return configError(ConfigDetail::DEVICE_INVALIDATED);
  }
  if (_config.dp83822Led1Mode != 1U && _config.dp83822Led1Mode != 4U) {
    return Status::Error(Err::INVALID_CONFIG, "Board must attest functional LED_1 strap mode");
  }
  if (_dp83822Medium.medium() != _config.medium && !(allowBoot && _dp83822Medium.medium() == _dp83822BootMedium())) {
    return Status::Error(Err::CONFIG_MISMATCH, "CR2 disagrees with the requested medium");
  }
  const bool matchesWiring = pins.interface == _config.interface &&
      (_config.interface != MacInterface::RMII || _config.rmiiClock == RmiiClock::UNSPECIFIED ||
       pins.rmiiClock == _config.rmiiClock);
  const bool matchesBoot = _config.dp83822BootInterface == Dp83822BootInterface::AS_WIRED
      ? matchesWiring : bootRow(pins.interface, pins.rmiiClock) == _config.dp83822BootInterface;
  if (pins.led0TestMode || pins.medium != _dp83822BootMedium() || pins.phyAddress != _config.phyAddress || !matchesBoot) {
    return Status::Error(Err::CONFIG_MISMATCH, "DP83822 straps or active medium disagree with board");
  }
  if (_config.medium == Medium::FIBER && pins.interface == MacInterface::RGMII) {
    return configError(ConfigDetail::SOURCE_GATE);
  }
  if (_settings.desiredValid && _settings.desired.fiber.sdPolarityOwned &&
      (!pins.signalDetect || !_config.dp83822SignalDetectWired)) {
    return Status::Error(Err::CONFIG_MISMATCH, "Owned SD polarity lacks its strapped and wired input");
  }
  if (pins.signalDetect && ((_config.dp83822Ioctrl1OwnedValue & 7U) ||
      (_interface.desiredValid && _interface.desired.gpioClock[0] != Dp83822ClockSource::UNOWNED))) {
    return Status::Error(Err::INVALID_CONFIG, "GPIO1 output conflicts with strap-selected SD");
  }
  if (pins.signalDetect && _config.dp83822TransitionAdmitted && pins.interface != MacInterface::RMII &&
      _config.interface == MacInterface::RMII) {
    return Status::Error(Err::INVALID_CONFIG, "RMII entry would overwrite the signal-detect pin mux");
  }
  if (!matchesWiring && !_config.dp83822TransitionAdmitted) {
    return Status::Error(Err::UNSUPPORTED, "DP83822 boot interface requires a software transition",
                         static_cast<int32_t>(UnsupportedDetail::FEATURE));
  }
  return Status::Ok();
}

Status DP8382x::_dp83822CopperReady() const noexcept {
  if (_config.medium != Medium::COPPER) { return _dp83822FeatureGate(); }
  return _dp83822Ready();
}

Status DP8382x::_dp83822Ready() const noexcept {
  const auto board = _dp83822BoardStatus();
  if (!board.ok()) { return board; }
  return _initialized ? Status::Ok() : Status::Error(Err::NOT_INITIALIZED, "Initialize DP83822 first");
}

Status DP8382x::_dp83822FeatureGate() const noexcept {
  if (!_identityRejection.ok()) { return _identityRejection; }
  return Status::Error(Err::UNSUPPORTED, "DP83822 procedure unavailable",
                       static_cast<int32_t>(UnsupportedDetail::FEATURE));
}

Status DP8382x::_checkMutation() noexcept {
  if (isDp83822(_config.variant)) { return _dp83822FeatureGate(); }
  if (!_bound) { return Status::Error(Err::NOT_BOUND, "No transport binding"); }
  if (_active || _polling || _operation.state == OperationState::RUNNING) { return busy(BusyDetail::OPERATION_ACTIVE); }
  const auto quiet = _checkQuiet();
  if (!quiet.ok()) { return quiet; }
  if (_operation.state == OperationState::RESULT_PENDING) { return busy(BusyDetail::RESULT_PENDING); }
  if (_operation.cleanupOwed || _operation.temporaryMayBeActive) { return busy(BusyDetail::CLEANUP_REQUIRED); }
  // Existing maintenance exceptions allow owner-attested use before probing.
  // They must not override a failed/rejected probe. Stale successful identity
  // still permits maintenance, but never supplies usable typed capabilities.
  const auto status = _identity.admissionStatus;
  return status.code == Err::NOT_INITIALIZED ? Status::Ok() : status;
}

Status DP8382x::writeClause22(uint32_t registerAddress, uint32_t value,
                             const IoBudget& budget, bool* invoked) noexcept {
  if (invoked) *invoked = false;
  if (registerAddress > 31U) { return paramError(ParamDetail::ADDRESS_RANGE); }
  if (value > 0xFFFFU) { return paramError(ParamDetail::VALUE_WIDTH); }
  const auto allowed = writableMask(policyMap(_part), registerAddress);
  if (allowed == 0U || (value & ~uint32_t{allowed}) != 0U) {
    return paramError(ParamDetail::ACCESS_POLICY);
  }
  const auto admission = _checkMutation();
  if (!admission.ok()) { return admission; }
  const auto batch = directBatch(static_cast<uint8_t>(registerAddress), FrameKind::WRITE,
                                 static_cast<uint16_t>(value));
  return _execute(batch, budget, invoked);
}

Status DP8382x::readMmd(uint32_t devad, uint32_t registerAddress, uint16_t& value,
                       const IoBudget& budget, bool* invoked) noexcept {
  if (invoked) *invoked = false;
  const Status addressStatus = checkMmdCall(devad, registerAddress);
  if (!addressStatus.ok()) { return addressStatus; }
  const bool admitted = readableMmd(policyMap(_part), devad, registerAddress);
  if (!admitted) { return paramError(ParamDetail::ACCESS_POLICY); }
  const bool p22 = isDp83822(_config.variant);
  if (p22) {
    const auto admission = _dp83822Ready();
    if (!admission.ok()) { return admission; }
  }
  const Status status = _execute(_mmdBatch(static_cast<uint16_t>(registerAddress), FrameKind::READ, 0, static_cast<uint16_t>(devad)), budget, invoked, false, p22 ? Traffic::DP83822_COPPER : Traffic::RAW);
  if (status.ok()) { value = _transport.lastBatch.frames[3].value; }
  return status;
}

Status DP8382x::writeMmd(uint32_t devad, uint32_t registerAddress, uint32_t value,
                        const IoBudget& budget, bool* invoked) noexcept {
  if (invoked) *invoked = false;
  const Status addressStatus = checkMmdCall(devad, registerAddress, value <= 0xFFFFU);
  if (!addressStatus.ok()) { return addressStatus; }
  const auto allowed = devad == cmd::DEVAD_VENDOR ? writableMask(policyMap(_part), registerAddress) : uint16_t{0};
  if (_config.variant == Variant::DP83825I || allowed == 0U || (value & ~uint32_t{allowed}) != 0U) {
    return paramError(ParamDetail::ACCESS_POLICY);
  }
  const auto admission = _checkMutation();
  if (!admission.ok()) { return admission; }
  return _execute(_mmdBatch(static_cast<uint16_t>(registerAddress), FrameKind::WRITE,
                           static_cast<uint16_t>(value)), budget, invoked);
}

Status DP8382x::modifyMmd(uint32_t devad, uint32_t registerAddress, uint32_t mask,
                         uint32_t value, const IoBudget& budget, bool* invoked) noexcept {
  if (invoked) *invoked = false;
  const Status addressStatus = checkMmdCall(devad, registerAddress, mask <= 0xFFFFU && value <= 0xFFFFU);
  if (!addressStatus.ok()) { return addressStatus; }
  const auto allowed = devad == cmd::DEVAD_VENDOR ? writableMask(policyMap(_part), registerAddress) : uint16_t{0};
  if (!readable(policyMap(_part), registerAddress) || mask == 0U || (mask & ~uint32_t{allowed}) != 0U ||
      (value & ~mask) != 0U) { return paramError(ParamDetail::ACCESS_POLICY); }
  if (_config.variant == Variant::DP83825I) {
    if (mask != 7U || !_initialized || _straps.stale || _clockRoleMismatch().valid ||
        (value != 0U && _config.rmiiClock == RmiiClock::LEADER_25MHZ && !_config.clockLossApproved)) {
      return configError(ConfigDetail::SOURCE_GATE);
    }
  }
  const auto admission = _checkMutation();
  if (!admission.ok()) { return admission; }
  MdioBatch batch = _mmdBatch(static_cast<uint16_t>(registerAddress), FrameKind::READ, 0);
  batch.frameCount = 5;
  // Five frames inferred from 8.3.11.1 state retention; physical check pending.
  // LEDCR forces reserved zero; other targets use their per-register preserve policy.
  batch.frames[4] = {FrameKind::WRITE, cmd::REG_ADDAR, static_cast<uint16_t>(value),
                     static_cast<uint16_t>(uint32_t{registerPolicy(policyMap(_part), registerAddress)->preserveMask} & ~mask), 3};
  return _execute(batch, budget, invoked);
}

Status DP8382x::_admitPin2Output() const noexcept {
  if (_config.variant != Variant::DP83825I) { return Status::Ok(); }
  if (_straps.stale || !_straps.sor1Valid || !_straps.rcsrValid || _clockRoleMismatch().valid ||
      (_config.rmiiClock == RmiiClock::LEADER_25MHZ && !_config.clockLossApproved)) {
    return configError(ConfigDetail::SOURCE_GATE);
  }
  return Status::Ok();
}

ConfigurationMismatch DP8382x::_clockRoleMismatch() const noexcept {
  const bool follower = _config.rmiiClock == RmiiClock::FOLLOWER_50MHZ;
  const uint16_t strap = follower ? 8 : 0;
  const uint16_t clock = follower ? 0x80 : 0;
  if (_straps.sor1Valid && (_straps.sor1 & 8U) != strap) {
    return {true, true, 31, 0x0467, 8, strap, _straps.sor1};
  }
  if (_straps.rcsrValid && (_straps.rcsr & 0x80U) != clock) {
    return {true, false, 0, 0x17, 0x80, clock, _straps.rcsr};
  }
  return {};
}

void DP8382x::_invalidateEvidence() noexcept {
  _mirrorProved = false;
  _vodProof = VodProof::NONE;
  if (_sfd.desiredValid) { _sfd.trust = ConfigurationTrust::DIRTY; }
  _sfdRestartVerified = false;
  _p22Cable.fresh=false;
  _dp83822Medium.stale = true;
  _dp83822Medium.softwareSelected = false;
  _functionalMode.established = false; _eee.pcsControlValid = false;
  _vodTrimAccepted = false;
  _p25TimingApplied = false;
  if (_interface.miiPhaseAction == PhaseAction::ACCEPTED) { _interface.miiPhaseAction = PhaseAction::NONE; }
  if (_config.variant == Variant::DP83825I) { _straps.stale = true; _straps.timeValid = false; }
  _analog.observedStale = true;
  if (_analog.desiredValid) { _analog.trust = ConfigurationTrust::DIRTY; }
  _electrical.controlsVerified = false;
  _quality.observedStale = true; _quality.fldMaximumApplicable = false;
  if (_quality.desiredValid) { _quality.trust = ConfigurationTrust::DIRTY; }
  _interface.observedStale = true; _interface.modeValid = false;
  _interface.validMask = 0;
  _quality.validMask = 0;
  if (_interface.desiredValid) { _interface.trust = ConfigurationTrust::DIRTY; }
  _pins.observedStale = true;
  if (_pins.desiredValid) { _pins.trust = ConfigurationTrust::DIRTY; }
  _wake.observedStale = true;
  if (_wake.desiredValid) { _wake.trust = ConfigurationTrust::DIRTY; }
  if (_lpiSession) { _lpi.forcedLpi = ForcedLpi::UNCERTAIN; }
  _eee.trust = ConfigurationTrust::DIRTY; _eee.stale = true; _eee.negotiatedValid = false;
  _eeeOpaqueValid = false;
  _invalidateLink();
  _initialized = false;
  _evidence.configurationDirty = true;
  _identity.stale = true;
  _loopback.controlsVerified = false;
  _bist.active = false;
  _bist.stale = true;
  _cable.result.stale = true;
  _cableCurrent = false;
  _power.observedStale = true; _power.state = PowerState::UNKNOWN;
  if (_power.desiredValid) { _power.trust = ConfigurationTrust::DIRTY; }
  _interrupts.observedStale = true;
  _interrupts.selector = InterruptSharedSource::UNKNOWN;
  if (_interrupts.desiredValid) { _interrupts.trust = ConfigurationTrust::DIRTY; }
  _autorun.observedStale = true;
  if (_autorun.desiredValid) { _autorun.trust = ConfigurationTrust::DIRTY; }
  _settings.trust = ConfigurationTrust::DIRTY;
  _settings.observedStale = true;
  _markEvidenceDiscontinuous();
}

void DP8382x::_markEvidenceDiscontinuous() noexcept {
  _interruptService.stale = true;
  _interruptService.morePossiblyPending = true;
  for (auto& sample : _evidence.samples) {
    sample.stale = true;
    sample.discontinuous = true;
  }
  _evidence.samples[static_cast<uint8_t>(EvidenceSource::FCSCR)].counterLowerBound = true;
  if (isDp83822(_config.variant)) {
    _evidence.samples[static_cast<uint8_t>(EvidenceSource::RECR)].counterLowerBound = true;
    _evidence.samples[static_cast<uint8_t>(EvidenceSource::EEE_ERRORS)].counterLowerBound = true;
    _interrupts.misr1EnablesKnown = false;
    _interrupts.misr2EnablesKnown = false;
  }
  _counters.stale = true;
  _counters.lastStatus = configError(ConfigDetail::DEVICE_INVALIDATED);
}

Status DP8382x::invalidateDeviceState(InvalidationReason reason) noexcept {
  if (reason > InvalidationReason::AMBIGUOUS_MUTATION) { return paramError(ParamDetail::ENUM_VALUE); }
  if (_active || _polling) { return busy(BusyDetail::OPERATION_ACTIVE); }
  _straps = {};
  _invalidateEvidence();
  if (_operation.state == OperationState::RUNNING) {
    _result.identity.stale = true;
    _result.straps.stale = true;
    _result.straps.timeValid = false;
    _finishOperation(configError(ConfigDetail::DEVICE_INVALIDATED));
    if (reason == InvalidationReason::EXTERNAL_RESET || reason == InvalidationReason::EXTERNAL_POWER_ON) {
      _operation.cleanupOwed = false;
      _result.cleanupOwed = false;
      _result.temporaryMayBeActive = false;
    }
  } else if (reason == InvalidationReason::EXTERNAL_RESET || reason == InvalidationReason::EXTERNAL_POWER_ON) {
    _operation.cleanupOwed = false;
  }
  if (reason == InvalidationReason::EXTERNAL_RESET || reason == InvalidationReason::EXTERNAL_POWER_ON) {
    _p22BreakOpaque = _bistOpaqueGainPossible = false;
    _operation.temporaryMayBeActive = false;
    _lpiSession = _lpiForceOwned = false; _lpi.forcedLpi = ForcedLpi::OFF;
    _loopSession = _loopWorking = _loopRestoreTail = false;
    _bistSession = _bistWorking = _bistRestoreTail = _bistCapturePending = false;
    _cableSession = _cableWorking = _cableRestoreTail = _cableCurrent = false;
    _cableCalibration = false;
    _electrical.hardResetOwed = false;
    _electrical.complianceSession = _electrical.collisionSession = false;
    _interruptTestSession = false;
    _interrupts.testMayBeActive = false;
    if (isDp83822(_config.variant)) {
      _interrupts.selector = InterruptSharedSource::POLARITY;
      _interface.miiPhaseAction = PhaseAction::NONE;
      if (!_p22RecipePending) { _p22MuxValid = false; }
      _p22RecipePending = _p22ModeVerified = _p22RestartAccepted = _p22RestartUncertain = false;
      _interface.modeRecipePending = _interface.modeRestartAccepted = _interface.modeRestartUncertain = false;
    }
  }
  return Status::Ok();
}

Status DP8382x::acquireEvidence(uint32_t sourceMask, EvidenceSnapshot& evidence,
                               const IoBudget& budget, bool* invoked) noexcept {
  if (invoked) *invoked = false;
  const bool p25 = _config.variant == Variant::DP83825I;
  const bool p22 = isDp83822(_config.variant);
  if (p22) {
    const auto ready = _dp83822Ready();
    if (!ready.ok()) { return ready; }
  }
  if (p25 && !_identityRejection.ok()) { return _identityRejection; }
  // A BICSR1 read observes the exposed word. Capturing/clearing a fresh PRBS
  // interval requires a separate owned write (SNLS505H table 8-27).
  const auto allowed = ALL_EVIDENCE | (p25 ? evidenceBit(EvidenceSource::REGISTER_12) : 0U);
  if (sourceMask == 0U || (sourceMask & ~allowed) != 0U) { return paramError(ParamDetail::ACCESS_POLICY); }
  if (!_bound) { return Status::Error(Err::NOT_BOUND, "No transport binding"); }
  if (_active || _polling || (_operation.state == OperationState::RUNNING && !_configuring && !_cableWorking && !_interruptWorking && !_powerWorking && !_eeeWorking && !_wakeWorking && !_pinsWorking && !_interfaceWorking && !_qualityWorking && !_analogWorking && !_electricalWorking &&
      _operation.phase == OperationPhase::WAIT)) { return busy(BusyDetail::OPERATION_ACTIVE); }
  if (_operation.state == OperationState::RUNNING && _result.nextPage.requested &&
      (sourceMask & evidenceBit(EvidenceSource::ANER)) != 0U) {
    // One consumer owns page events for this epoch; a second reader could steal
    // the event before its corresponding payload has been retained.
    return busy(BusyDetail::OPERATION_ACTIVE);
  }
  if (_bistSession && _operation.state == OperationState::RUNNING &&
      (sourceMask & (evidenceBit(EvidenceSource::BISCR) | evidenceBit(EvidenceSource::BICSR1))) != 0U) {
    return busy(BusyDetail::OPERATION_ACTIVE);
  }
  const auto indirect = [p22](uint8_t index) noexcept {
    // SNLS505H sections 7.4.2.1/.5: collect the destructive 0017h FIFO
    // latches through its vendor alias in a single non-incrementing hold.
    return EVIDENCE_ADDRESSES[index] > 31U || evidenceDevad(index) != 31U ||
        (p22 && index == static_cast<uint8_t>(EvidenceSource::RCSR));
  };
  uint32_t required = 0;
  uint32_t callbacks = 0, used = 0;
  for (uint8_t i = 0; i < static_cast<uint8_t>(EvidenceSource::COUNT); ++i) {
    if ((sourceMask & (uint32_t{1} << i)) == 0U) { continue; }
    const uint32_t frames = indirect(i) ? 4U : 1U;
    if (used == 0U || used + frames > MAX_BATCH_FRAMES) { ++callbacks; used = 0; }
    required += frames; used += frames;
  }
  if (budget.maxFrames < required) { return timeout(TimeoutDetail::FRAME_BUDGET); }
  // Do not mark cached samples stale when shared hard-reset silence denies I/O.
  const auto quiet = _checkQuiet();
  if (!quiet.ok()) { return quiet; }
  _evidence.lastRequested = sourceMask;
  // Mark selected old samples historical before any partial refresh.
  for (uint8_t i = 0; i < static_cast<uint8_t>(EvidenceSource::COUNT); ++i) {
    if ((sourceMask & (uint32_t{1} << i)) != 0U) { _evidence.samples[i].stale = true; }
  }
  IoBudget remaining = budget;
  MdioBatch batch;
  uint64_t passBound = p22 ? uint64_t{callbacks} * _config.transport.bounds.fixedUs +
      uint64_t{required} * _config.transport.bounds.frameUs : 0;
  auto run = [&]() noexcept {
    const uint32_t count = batch.frameCount;
    bool called = false;
    const Status result = _execute(batch, remaining, &called, false, p22 ? Traffic::DP83822_COPPER : Traffic::RAW, 32, passBound);
    passBound = 0;
    if (invoked && called) *invoked = true;
    if (result.ok()) { remaining.maxFrames -= count; }
    batch = {};
    return result;
  };
  for (uint8_t i = 0; i < static_cast<uint8_t>(EvidenceSource::COUNT); ++i) {
    if ((sourceMask & (uint32_t{1} << i)) == 0U) { continue; }
    const auto address = EVIDENCE_ADDRESSES[i];
    const auto next = indirect(i) ? _mmdBatch(address, FrameKind::READ, 0, evidenceDevad(i)) :
                                   directBatch(static_cast<uint8_t>(address), FrameKind::READ);
    if (batch.frameCount + next.frameCount > MAX_BATCH_FRAMES) {
      const auto status = run();
      if (!status.ok()) { _evidence.lastStatus = status; return status; }
    }
    for (uint8_t n = 0; n < next.frameCount; ++n) { batch.frames[batch.frameCount++] = next.frames[n]; }
  }
  const auto status = run();
  _evidence.lastStatus = status;
  if (status.ok()) { evidence = _evidence; }
  return status;
}

Status DP8382x::collectEvents(CounterSnapshot& snapshot, const IoBudget& budget, bool* invoked) noexcept {
  if (invoked) *invoked = false;
  constexpr uint32_t sources = evidenceBit(EvidenceSource::PHYSTS) | evidenceBit(EvidenceSource::FLDS) |
      evidenceBit(EvidenceSource::MISR1) | evidenceBit(EvidenceSource::MISR2) |
      evidenceBit(EvidenceSource::FCSCR) | evidenceBit(EvidenceSource::RECR);
  // Reuse the only acquisition/retention implementation, including OP14 admission.
  // Keep local owner rejection bus-silent and prevent reentry from changing a live aggregate.
  if (_active || _polling) { return busy(BusyDetail::OPERATION_ACTIVE); }
  EvidenceSnapshot acquired;
  const auto status = acquireEvidence(sources, acquired, budget, invoked);
  if (!status.ok()) {
    _counters.stale = true;
    _counters.lastStatus = status;
    return status;
  }
  const auto raw = [&](EvidenceSource source) noexcept { return acquired.samples[static_cast<uint8_t>(source)].raw; };
  const auto& fcs = acquired.samples[static_cast<uint8_t>(EvidenceSource::FCSCR)];
  CounterSnapshot next;
  next.valid = true;
  next.stale = false;
  next.timeValid = true;
  next.observedAtUs = _lastTimeUs + _config.transport.bounds.clockLagUs;
  next.lastStatus = Status::Ok();
  next.rawPhysts = raw(EvidenceSource::PHYSTS);
  next.rawFlds = raw(EvidenceSource::FLDS);
  next.rawMisr1 = raw(EvidenceSource::MISR1);
  next.rawMisr2 = raw(EvidenceSource::MISR2);
  next.rawFcscr = fcs.raw;
  next.rawRecr = raw(EvidenceSource::RECR);
  next.misr1Events = next.rawMisr1 & 0xFF00U;
  next.misr2Events = next.rawMisr2 & 0xFF00U;
  next.fldCauses = next.rawFlds & cmd::MASK_FLDS_CAUSES;
  next.falseCarrierTotal = fcs.sampledSum;
  next.falseCarrierLowerBound = fcs.counterLowerBound;
  next.falseCarrierOverflow = fcs.sumSaturated;
  _counters = next;
  snapshot = next;
  return Status::Ok();
}

Status DP8382x::clearEvidence() noexcept {
  if (!_bound) { return Status::Error(Err::NOT_BOUND, "No transport binding"); }
  if (_active || _polling || _operation.state == OperationState::RUNNING) { return busy(BusyDetail::OPERATION_ACTIVE); }
  const bool dirty = _evidence.configurationDirty;
  _evidence = {};
  _evidence.configurationDirty = dirty;
  _counters = {};
  _interruptService = {};
  return Status::Ok();
}

Status DP8382x::modifyInterruptEnables(uint32_t address, uint32_t mask, uint32_t value,
                                      const IoBudget& budget) noexcept {
  if (address != 0x12U && address != 0x13U) { return paramError(ParamDetail::ACCESS_POLICY); }
  if (mask > 0xFFFFU || value > 0xFFFFU) { return paramError(ParamDetail::VALUE_WIDTH); }
  if (mask == 0U || (mask & ~uint32_t{0x00FF}) != 0U || (value & ~mask) != 0U) {
    return paramError(ParamDetail::ACCESS_POLICY);
  }
  const auto admission = _checkMutation();
  if (!admission.ok()) { return admission; }
  auto batch = directBatch(static_cast<uint8_t>(address), FrameKind::READ);
  batch.frameCount = 2;
  batch.frames[1] = {FrameKind::WRITE, static_cast<uint8_t>(address), static_cast<uint16_t>(value),
                     static_cast<uint16_t>(0x00FFU & ~mask), 0};
  const auto status = _execute(batch, budget);
  _evidence.lastStatus = status;
  return status;
}

Status DP8382x::modifyWakeControl(uint32_t mask, uint32_t value, bool acknowledge,
                                 const IoBudget& budget) noexcept {
  if (mask > 0xFFFFU || value > 0xFFFFU) { return paramError(ParamDetail::VALUE_WIDTH); }
  if ((mask == 0U && !acknowledge) || (mask & ~uint32_t{0x17A1}) != 0U || (value & ~mask) != 0U ||
      ((mask & 0x0600U) != 0U && (mask & 0x0600U) != 0x0600U)) {
    return paramError(ParamDetail::ACCESS_POLICY);
  }
  // No-change skipping needs a stable comparison; the semantic owner excludes
  // external configuration writers through the whole call. Actual RMW is atomic.
  const auto admission = _checkMutation();
  if (!admission.ok()) { return admission; }
  if (budget.maxFrames < 14U) { return timeout(TimeoutDetail::FRAME_BUDGET); }
  uint16_t sampled = 0;
  auto status = readMmd(31, 0x04A0, sampled, budget);
  if (!status.ok()) { return status; }
  if (!acknowledge && (sampled & mask) == value) { return Status::Ok(); }
  IoBudget remaining{budget.deadlineUs, budget.maxFrames - 4U};
  EvidenceSnapshot captured;
  status = acquireEvidence(evidenceBit(EvidenceSource::MISR2) | evidenceBit(EvidenceSource::RXFS), captured, remaining);
  if (!status.ok()) { return status; }
  remaining.maxFrames -= 5U;
  status = _execute(_wakeControlBatch(static_cast<uint16_t>(mask), static_cast<uint16_t>(value), acknowledge), remaining);
  _evidence.lastStatus = status;
  return status;
}

MdioBatch DP8382x::_wakeControlBatch(uint16_t mask, uint16_t value, bool acknowledge) const noexcept {
  auto batch = _mmdBatch(0x04A0, FrameKind::READ, 0);
  batch.frameCount = 5;
  // SNLS505H 8-87 clears with one. The DP83826/25 command uses the opposite polarity.
  const bool commandBit = isDp83822(_config.variant) ? acknowledge : !acknowledge;
  batch.frames[4] = {FrameKind::WRITE, cmd::REG_ADDAR,
                    static_cast<uint16_t>(value | (commandBit ? 0x0800U : 0U)),
                    static_cast<uint16_t>(~(mask | uint16_t{0x0800})), 3};
  return batch;
}

void DP8382x::_retainEvidence(const MdioBatch& batch, const BatchResult& result,
                              bool clockValid, uint64_t before, uint64_t upper) noexcept {
  uint16_t selected = 0;
  uint16_t control = 0;
  bool prefix = true;
  bool resetObserved = false;
  bool independentMismatch = false;
  // Saved diagnostic fields can still be pending after the link profile
  // has passed its own checks. Keep comparing it throughout that tail.
  const bool verifiedAtEntry = _settings.trust == ConfigurationTrust::VERIFIED ||
      (_profileCheckedThisPass && _operation.state == OperationState::RUNNING);
  const bool checkingProfile = !_polling && _config.medium == Medium::COPPER &&
      _configuring && _operation.state == OperationState::RUNNING;
  // A configuration must not repair a PHY that lost its registers. Other
  // operations leave the comparison to the next observation.
  const bool compareMirror = _mirrorProved &&
      (!_polling || (_configuring && _operation.kind == OperationKind::CONFIGURE));
  // An owning CR3 write retired the earlier whole-profile proof. A successful
  // readback in this pass can already reveal a subsequent reset between polls.
  const bool checkedMirror = checkingProfile && _configStep > ConfigStep::VERIFY_CR3 &&
      _settings.cr3Valid && !_result.mismatch.valid;
  // The second baseline BMSR opens the measurement interval. Independent
  // reads can consume its latch even before the next poll submits the command.
  const bool trackAlcdLink = _cableWorking && _operation.kind == OperationKind::CABLE_START &&
      _p22Cable.alcd && (_cableStep == CableStep::ALCD_START || _p22Cable.commandAccepted);
  uint64_t previous = before;
  for (uint8_t i = 0; i < batch.frameCount; ++i) {
    const auto& frame = batch.frames[i];
    const auto& receipt = result.frames[i];
    // Resolve from the complete requested descriptor, never from cached selectors.
    uint16_t address = frame.registerAddress;
    uint16_t devad = 31;
    bool target = frame.registerAddress != cmd::REG_REGCR && frame.registerAddress != cmd::REG_ADDAR;
    if (frame.registerAddress == cmd::REG_REGCR && frame.kind == FrameKind::WRITE) { control = frame.value; }
    else if (frame.registerAddress == cmd::REG_ADDAR && frame.kind == FrameKind::WRITE && (control & 0xFFE0U) == 0U) { selected = frame.value; }
    else if (frame.registerAddress == cmd::REG_ADDAR && (control & 0xFFE0U) == 0x4000U) { address = selected; devad = control & 31U; target = true; }
    const bool completed = prefix && receipt.attempted && receipt.completed &&
        (frame.kind == FrameKind::READ ? receipt.valueValid : !receipt.valueValid);
    bool stampValid = clockValid;
    uint64_t stamp = upper;
    if (receipt.timeValid) {
      stampValid = stampValid && receipt.completed && receipt.completedAtUs >= previous && receipt.completedAtUs <= upper;
      stamp = receipt.completedAtUs;
      if (stampValid) { previous = stamp; }
    } else if (receipt.completedAtUs != 0U) { stampValid = false; }
    const int index = target ? evidenceIndex(address, devad) : -1;
    if (target && devad != 31U) {
      if ((_config.variant==Variant::DP83825I || isDp83822(_config.variant)) && devad==3U && address==0U && frame.kind==FrameKind::READ && completed) {
        _eee.pcsControl=receipt.value;
        _eee.pcsControlValid=true;
        if ((receipt.value&0x8000U)!=0U) {
          resetObserved = true;
          if (isDp83822(_config.variant)) { _invalidateDp83822Pcs(); }
          _eee.advertisementValid=_eee.partnerValid=_eee.negotiatedValid=false;
          _eee.stale=true;
          if (_eee.desiredValid) { _eee.trust=ConfigurationTrust::DIRTY; }
          _initialized=false;
          _invalidateLink();
        }
      }
      if (frame.kind == FrameKind::READ && completed && devad == 7U) {
        if ((address == 0x3CU && _eee.advertisementValid && receipt.value != _eee.advertisement) ||
            (address == 0x3DU && _eee.partnerValid && receipt.value != _eee.partner)) {
          _eee.stale = true; _eee.negotiatedValid = false;
        }
        if (address == 0x3CU && _eee.desiredValid &&
            (receipt.value & 2U) != (_eee.desired.enabled ? _eee.desired.advertisement : 0U)) {
          _eee.trust = ConfigurationTrust::DIRTY;
        }
      }
      if (frame.kind == FrameKind::READ && index >= 0) {
        auto& sample = _evidence.samples[static_cast<unsigned>(index)];
        if (completed) {
          sample.raw = receipt.value;
          sample.observedOnes |= receipt.value; sample.observedZeros |= static_cast<uint16_t>(~receipt.value);
          detail::retainSampleCount(sample);
          // SNLS505H table 8-138 specifies R for all four LPI indications.
          // Keep their raw value and observed history without inferring a read-clear event.
          if (address == 1U && !isDp83822(_config.variant)) {
            sample.eventBits |= receipt.value & 0x0C00U; sample.coalesced |= sample.eventBits != 0U;
          }
          if (address == 0x16U) {
            if (isDp83822(_config.variant)) { detail::retainCounter(sample, receipt.value, 0xFFFFU); }
            else if (receipt.value == 0xFFFFU) { sample.counterLowerBound = true; }
          }
          sample.valid = true; sample.stale = false; sample.timeValid = stampValid;
          sample.observedAtUs = stampValid ? stamp : 0;
        } else if (receipt.attempted || receipt.completed || receipt.valueValid || receipt.effectPossible ||
                   _transport.violation != TransportViolation::NONE) {
          sample.stale = true;
          if (!(isDp83822(_config.variant) && address == 1U)) {
            sample.historyLost |= receipt.effectPossible || receipt.completed || receipt.valueValid ||
                                  _transport.violation != TransportViolation::NONE;
          }
          if (address == 0x16U && sample.historyLost) { sample.counterLowerBound = true; }
        }
      }
      if (!completed) { prefix = false; }
      continue; // Distinct MMD namespace; never alias BMSR/BISCR or vendor state.
    }
    if (target && frame.kind == FrameKind::READ && completed) {
      if (trackAlcdLink && ((address == cmd::REG_BMSR && !(receipt.value & cmd::MASK_BMSR_LINK)) ||
                           (address == cmd::REG_PHYSTS && !(receipt.value & cmd::MASK_PHYSTS_LINK)))) {
        _p22Cable.linkLossObserved = true;
      }
      if (isDp83822(_config.variant) && !_identity.stale &&
          ((address == cmd::REG_PHYIDR1 && receipt.value != _identity.id1) ||
           (address == cmd::REG_PHYIDR2 && receipt.value != _identity.id2))) {
        // One contradictory ID word withdraws the old binding evidence. Only
        // the typed two-word acquisition can publish a new accepted identity.
        _invalidateResetEvidence(true);
        _identityRejection = _identity.admissionStatus = configError(ConfigDetail::DEVICE_INVALIDATED);
      }
      // Any valid direct or vendor-alias observation can reveal active reset.
      // Retain it before later frame/release failure, regardless of feature owner.
      if (address == cmd::REG_BMCR && (receipt.value & 0x8000U) != 0U) {
        resetObserved = true;
        if (isDp83822(_config.variant)) { _invalidateDp83822Pcs(); }
        else { _invalidateResetEvidence(true); }
      }
      else if (address == cmd::REG_PHYRCR && (receipt.value & 0xC000U) != 0U) {
        resetObserved = true;
        if (isDp83822(_config.variant)) { _initialized = false; }
        _invalidateResetEvidence((receipt.value & 0x8000U) != 0U);
      }
      // Only power-up, RESET_N and a hard reset clear the swap bits. Other CR3 fields have other owners.
      else if (address == cmd::REG_CR3 &&
               ((compareMirror && ((receipt.value ^ _provedMirror) & 0x0060U) != 0U) ||
                (checkedMirror && ((receipt.value ^ _settings.rawCr3) & 0x0060U) != 0U))) {
        resetObserved = true;
        _invalidateResetEvidence(true);
      }
      // Independent reads can disprove a verified configuration, including a
      // delivered prefix followed by an error. Leave any retained operation
      // result and the desired profile intact for the caller.
      // Other features share registers without owning their link fields.
      // Include power and isolation in BMCR and LED stretch in PHYCR.
      // Initialization samples the DP83822 medium before reapplying the
      // profile, so its own CR2 preflight is outside this comparison.
      const bool sharedControl = !_configuring &&
          (((address == cmd::REG_CR1 || address == cmd::REG_CR2) && _featureProcedureActive()) ||
           (address == cmd::REG_BMCR && (_powerWorking || _interfaceWorking)) ||
           (address == cmd::REG_PHYCR && _pinsWorking));
      if (((verifiedAtEntry && (!_polling || sharedControl)) || checkingProfile) && !resetObserved) {
        const bool hadMismatch = _result.mismatch.valid;
        _retainIndependentSettings(address, receipt.value);
        independentMismatch |= !hadMismatch && _result.mismatch.valid;
      }
      if (address == cmd::REG_BMCR && (_qualityWorking || _analogWorking || (_electricalWorking &&
          (_operation.kind == OperationKind::COLLISION_START || _operation.kind == OperationKind::COLLISION_STOP)))) {
        _retainOwnedMode(receipt.value, &_result.mismatch);
      }
      if (address == 0x030EU && (_analogWorking || !_polling) &&
          (_part->map == detail::RegisterMap::DP83826 || _part->map == detail::RegisterMap::DP83826A)) {
        // SNLS647I table 8-81 and SNLS783A table 8-82. The owner's
        // readback requires the target. An independent sample after an
        // interrupted write can disprove both candidates but prove neither.
        const bool verifyOverride = _analogWorking && _analog.desired.terminationOwned &&
            (_analogVerifyOnly || (_analogStep == AnalogStep::VERIFY && _analogRow == 2U));
        const auto bits = receipt.value & 0xFFC0U;
        const bool pending = _vodProof == VodProof::OVERRIDE_PENDING;
        const auto expected = verifyOverride || pending ? _analogVod3() : _provedVod;
        const bool previousPossible = !verifyOverride && pending && bits == _provedVod;
        if ((verifyOverride || _vodProof != VodProof::NONE) && bits != expected && !previousPossible) {
          independentMismatch = true;
          _vodProof = VodProof::NONE;
          _initialized = false;
          _settings.trust = ConfigurationTrust::DIRTY;
          _settings.observedStale = true;
          _invalidateLink();
          if (_operation.state == OperationState::RUNNING && !_result.mismatch.valid) {
            _result.mismatch = {true, true, 31, 0x030E, 0xFFC0, expected, receipt.value};
          }
        }
        _settings.rawVod = receipt.value;
        _settings.vodValid = true;
      }
      if (_config.variant == Variant::DP83825I && (address == 0x0467 || address == 0x17)) {
        if (address == 0x0467) { _straps.sor1 = receipt.value; _straps.sor1Valid = true; }
        else { _straps.rcsr = receipt.value; _straps.rcsrValid = true; }
        if (_clockRoleMismatch().valid) {
          // Both direct wake and IRQ delivery can depend on the pin 2 clock mux.
          if (_interrupts.desiredValid && _interrupts.desired.pin == InterruptPin::LED2) {
            _interrupts.trust = ConfigurationTrust::DIRTY;
            _interrupts.observedStale = true;
          }
          if (_wake.desiredValid && _wakePin() == 2U) {
            _wake.trust = ConfigurationTrust::DIRTY;
            _wake.observedStale = true;
          }
          if (_pins.desiredValid && _pins.desired.pins[2].function != PinFunction::UNOWNED) {
            _pins.trust = ConfigurationTrust::DIRTY;
            _pins.observedStale = true;
          }
          _straps.stale = true;
          _straps.timeValid = false;
          _initialized = false;
          _settings.trust = ConfigurationTrust::DIRTY;
          _settings.observedStale = true;
          _interface.trust = ConfigurationTrust::DIRTY;
          _interface.observedStale = true;
          _invalidateLink();
        }
      }
      if (isDp83822(_config.variant) && !_straps.stale &&
          ((address == 0x0467 && receipt.value != _straps.sor1) ||
           (address == 0x0468 && receipt.value != _straps.sor2))) {
        // A changed latch disproves the saved pair, even on a failed release.
        // Only an atomic capture of both latches can establish a new pair.
        _straps = {};
        if (address == 0x0467) { _straps.sor1 = receipt.value; _straps.sor1Valid = true; }
        else { _straps.sor2 = receipt.value; _straps.sor2Valid = true; }
        if (_operation.state == OperationState::RUNNING) { _result.straps = _straps; }
        _invalidateDp83822Board();
      }
      if (isDp83822(_config.variant) && address == cmd::REG_PHYSCR && !(_interruptWorking && _polling)) {
        _interrupts.rawPhyscr = receipt.value;
        _interrupts.physcrValid = true;
        const uint16_t expected = _interruptControlValue() | (_interruptTestSession ? 4U : 0U);
        if (_interrupts.desiredValid && ((receipt.value ^ expected) & 0x000FU) != 0U) {
          _interrupts.trust = ConfigurationTrust::DIRTY;
          _interrupts.observedStale = true;
        }
      }
      if (_config.variant == Variant::DP83825I && _link.valid && _link.linkUp &&
          ((address == cmd::REG_PHYSTS && (receipt.value & 1U) == 0U) ||
           (address == cmd::REG_BMSR && (receipt.value & 4U) == 0U) ||
           (address == cmd::REG_BMCR && (receipt.value & 0xCC00U) != 0U) ||
           (address == 0x0428 && (receipt.value & 4U) != 0U))) {
        _invalidateLink();
      }
      if (isDp83822(_config.variant) && _link.valid && !_link.stale &&
          ((address == cmd::REG_PHYSTS && ((receipt.value ^ _link.rawPhystsFinal) & 0x0017U)) ||
           (address == cmd::REG_BMSR && ((receipt.value ^ _link.rawBmsrFinal) & 0x0024U)) ||
           (address == cmd::REG_BMCR && _link.linkUp && (receipt.value & 0xCC00U)))) {
        _invalidateLink();
      }
      _retainSfdWord(address, receipt.value);
      _retainPinWord(address, receipt.value);
      _retainInterfaceWord(address, receipt.value);
      const bool modeChanged = address == cmd::REG_RCSR &&
          (_interface.observedInterface != _config.interface ||
           (_config.interface == MacInterface::RMII &&
            ((receipt.value & 0x0080U) != 0U) != (_config.rmiiClock == RmiiClock::FOLLOWER_50MHZ)));
      if (_p22ModeVerified && (modeChanged ||
          (address == 0x0462 && _p22MuxValid && _checkP22Mux(receipt.value, false).valid))) {
        // Later live evidence can disprove the completed boot transition.
        _p22ModeVerified = false;
        _initialized = false;
        _invalidateLink();
        _interface.observedStale = true;
        if (_interface.desiredValid) { _interface.trust = ConfigurationTrust::DIRTY; }
        if (address == 0x0462 && _interfaceWorking && !_interfaceResult.mismatch.valid) {
          _interfaceResult.mismatch = _checkP22Mux(receipt.value, false);
        }
      }
      _retainQualityWord(address, receipt.value);
      _retainAnalogWord(address, receipt.value);
    }
    const bool wakeWord = devad == 31U && (isDp83822(_config.variant)
        ? ((address >= 0x04A0U && address <= 0x04CCU) || address == 0x0462U || address == 0x0463U)
        : ((address >= 0x04A0U && address <= 0x04A7U) || (address >= 0x0303U && address <= 0x0306U)));
    if (target && frame.kind == FrameKind::READ && wakeWord && completed) {
      _retainWakeWord(address, receipt.value);
    }
    if (target && frame.kind == FrameKind::READ && (address == 0x04A1U || address == 0x0013U) &&
        (receipt.attempted || completed || receipt.effectPossible || _transport.violation != TransportViolation::NONE)) {
      _wake.observedStale = true;
      if (address == 0x04A1U) {
        _wake.rxfsValid = completed;
        if (completed) { _wake.rawRxfs = receipt.value; }
      } else {
        _wake.misr2Valid = completed;
        if (completed) { _wake.rawMisr2 = receipt.value; }
      }
    }
    if (frame.kind == FrameKind::READ && index >= 0) {
      if (isDp83822(_config.variant) && (address == cmd::REG_MISR1 || address == cmd::REG_MISR2) &&
          (completed || receipt.effectPossible || receipt.completed || receipt.valueValid || _transport.violation != TransportViolation::NONE)) {
        // Keep the last independently sampled mask. A possible read can clear
        // its installed low byte, even when later data/release was lost.
        if (address == cmd::REG_MISR1) {
          _interrupts.misr1EnablesKnown = false;
          if (completed) { _interrupts.rawMisr1 = receipt.value; _interrupts.misr1Valid = true; }
        } else {
          _interrupts.misr2EnablesKnown = false;
          if (completed) { _interrupts.rawMisr2 = receipt.value; _interrupts.misr2Valid = true; }
        }
        if (_interrupts.desiredValid) { _interrupts.trust = ConfigurationTrust::DIRTY; _interrupts.observedStale = true; }
      }
      if (completed && ((address == 1U && (receipt.value & 0x24U) != 0x24U) ||
          (address == 0x10U && (receipt.value & 0x17U) != 0x15U))) {
        _eee.stale = true; _eee.negotiatedValid = false;
      }
      auto& sample = _evidence.samples[static_cast<unsigned>(index)];
      if (address == 0x0016U || address == 0x001BU) { _bist.stale = true; }
      // Any later collector acquisition makes the previous complete aggregate historical.
      _interruptService.stale = true;
      _counters.stale = true;
      _counters.lastStatus = _transport.clockInvalid ? configError(ConfigDetail::CLOCK_CONTRACT) :
          Status::Error(Err::RESULT_NOT_AVAILABLE, "New partial collector evidence");
      if (completed) {
        if (address == cmd::REG_MISR1) {
          if ((receipt.value & 0x0200U) != 0U) { _evidence.pendingInterruptCounters |= 1U; }
          if ((receipt.value & 0x0100U) != 0U) { _evidence.pendingInterruptCounters |= 2U; }
        } else if (address == cmd::REG_FCSCR) { _evidence.pendingInterruptCounters &= 0xFEU; }
        else if (address == cmd::REG_RECR) { _evidence.pendingInterruptCounters &= 0xFDU; }
        if (address == cmd::REG_RXFS && _interruptWorking &&
            ((_interruptStep >= InterruptStep::VERIFY_SELECT && _interruptStep <= InterruptStep::VERIFY_CONTROL) ||
             _interruptStep == InterruptStep::INSTALL1 || _interruptStep == InterruptStep::INSTALL2) &&
            ((receipt.value & 0x1000U) != 0U) != (_interrupts.desired.sharedSource == InterruptSharedSource::WAKE)) {
          // The verified selector is a proof even during the UNKNOWN crossing
          // window. A new contradictory sample must prevent later attribution.
          _interrupts.rawRxfs = receipt.value; _interrupts.rxfsValid = true;
          _interrupts.selector = InterruptSharedSource::UNKNOWN;
          _interrupts.trust = ConfigurationTrust::DIRTY; _interrupts.observedStale = true;
          if (!_result.mismatch.valid) {
            _result.mismatch = {true,true,31,cmd::REG_RXFS,0x1000,
                static_cast<uint16_t>(_interrupts.desired.sharedSource == InterruptSharedSource::WAKE ? 0x1000 : 0),receipt.value};
          }
        }
        if (address == cmd::REG_RXFS && _interrupts.selector != InterruptSharedSource::UNKNOWN &&
            ((receipt.value & 0x1000U) != 0U) != (_interrupts.selector == InterruptSharedSource::WAKE)) {
          // Independently observed contradiction withdraws future attribution,
          // including a valid read whose callback later fails release/deadline.
          _interrupts.selector = InterruptSharedSource::UNKNOWN;
          _interrupts.trust = ConfigurationTrust::DIRTY;
          _interrupts.observedStale = true;
        }
        // Every admitted collector read contributes to the same live BIST
        // session, including explicit reads between typed acquisitions.
        if (address == 0x0016U && _bistSession &&
            (_bist.active || (_bistWorking && _bistStep == BistStep::VERIFY_ENABLE))) {
          if ((receipt.value & 0x0200U) != 0U) {
            _bistActivity = true;
            // The closing bookend belongs to this observation. Do not lend
            // it to the following interval or to the counter already frozen.
            if (!(_polling && _bistWorking && _bistStep == BistStep::AFTER)) {
              _bistIntervalActivity = true;
            }
          }
          _bistLoss = _bistLoss || (receipt.value & 0x0400U) != 0U;
        }
        if (address == cmd::REG_MISR2) {
          sample.sharedSource = _interrupts.selector;
          if ((receipt.value & 0x0200U) != 0U) {
            sample.polaritySeen = sample.polaritySeen || sample.sharedSource == InterruptSharedSource::POLARITY;
            sample.wakeSeen = sample.wakeSeen || sample.sharedSource == InterruptSharedSource::WAKE;
            sample.sharedAmbiguous = sample.sharedAmbiguous || sample.sharedSource == InterruptSharedSource::UNKNOWN;
          }
        }
        sample.raw = receipt.value;
        sample.observedOnes |= receipt.value;
        sample.observedZeros |= static_cast<uint16_t>(~receipt.value);
        detail::retainSampleCount(sample);
        const uint16_t events = eventMask(_config.variant, address);
        sample.eventBits |= static_cast<uint16_t>(receipt.value & events);
        sample.coalesced = sample.coalesced || sample.eventBits != 0U;
        if (address == cmd::REG_FCSCR) {
          detail::retainFalseCarriers(sample, static_cast<uint8_t>(receipt.value & 0x00FFU));
        } else if (address == cmd::REG_RECR && isDp83822(_config.variant)) {
          detail::retainCounter(sample, receipt.value, 0xFFFFU);
        }
        sample.valid = true;
        sample.stale = false;
        sample.timeValid = stampValid;
        sample.observedAtUs = stampValid ? stamp : 0;
      } else if (receipt.attempted || receipt.completed || receipt.valueValid || receipt.effectPossible ||
                 _transport.violation != TransportViolation::NONE) {
        // An unsound receipt cannot establish that a missing read never ran.
        // A sound no-attempt denial still leaves history intact.
        if (receipt.effectPossible || receipt.completed || receipt.valueValid ||
            _transport.violation != TransportViolation::NONE) {
          if (trackAlcdLink && address == cmd::REG_BMSR) {
            _p22Cable.linkHistoryLost = true;
          }
          if (isDp83822(_config.variant) && address == cmd::REG_BISCR && _bistSession) {
            _bistRcHistoryLost = true;
          }
          // Table 8-27 uses a write to lock and clear the counter. A failed
          // read of its exposed word does not itself consume an interval.
          if (!(isDp83822(_config.variant) && address == cmd::REG_BICSR1)) { sample.historyLost = true; }
          if (address == cmd::REG_FCSCR || (isDp83822(_config.variant) && address == cmd::REG_RECR)) {
            sample.counterLowerBound = true;
          }
        }
        sample.stale = true;
      }
    }
    if (target && address == 0x001BU && frame.kind == FrameKind::WRITE && (frame.value & 0x8000U) != 0U &&
        (receipt.completed || receipt.effectPossible || receipt.valueValid || _transport.violation != TransportViolation::NONE)) {
      _bistCapturePending = true;
      _bistCapturedActivity = _bistIntervalActivity;
      _bistIntervalActivity = false;
    }
    if (target && address == 0x001BU && frame.kind == FrameKind::READ && completed) { _bistCapturePending = false; }
    // The optical refresh owner handles its restart from the audited command
    // receipt. A rejected attempt alone does not interrupt collector history.
    const bool activeLinkCapture = _polling && _cableWorking && _cableStep == CableStep::ALCD_START && address == 0x0155;
    const bool opticalRestart = _polling && _operation.kind == OperationKind::FIBER_REFRESH && address == cmd::REG_PHYRCR;
    if (target && frame.kind == FrameKind::WRITE && !opticalRestart && !activeLinkCapture &&
        (receipt.attempted || receipt.completed || receipt.valueValid || receipt.effectPossible ||
         _transport.violation != TransportViolation::NONE)) {
      _invalidateLink();
      const bool initialized = _initialized, mirrorProved = _mirrorProved;
      const auto vodProof = _vodProof;
      const bool possible = receipt.completed || receipt.valueValid || receipt.effectPossible ||
                            _transport.violation != TransportViolation::NONE;
      if (address == cmd::REG_CR3 && (frame.readIndex == NO_READ_INDEX || (frame.preserveMask & 0x0060U) != 0x0060U) && possible) {
        _mirrorProved = false; // This write owns the swap bits. The next verification proves them again.
      }
      if (address == 0x04A1U || address == 0x04A0U) {
        // A selector/WoL write may change attribution even if its receipt fails.
        _interrupts.selector = InterruptSharedSource::UNKNOWN;
      }
      if (_sfdWorking) {
        _sfd.trust = ConfigurationTrust::DIRTY;
        if (address == cmd::REG_PHYRCR) { _markEvidenceDiscontinuous(); }
      } else if (_analogWorking) {
        _analog.trust = ConfigurationTrust::DIRTY; _analog.observedStale = true;
        if (address == 0x030EU && _analog.desired.terminationOwned && possible) {
          _settings.vodValid = false;
          if (_vodProof == VodProof::VERIFIED) { _vodProof = VodProof::OVERRIDE_PENDING; }
        }
      } else if (_electricalWorking && address != cmd::REG_PHYRCR) {
        _electrical.controlsVerified = false;
      } else if (_qualityWorking) {
        _quality.trust = ConfigurationTrust::DIRTY; _quality.observedStale = true; _quality.fldMaximumApplicable = false;
      } else if (_polling && _initStep == InitStep::P22_INTERFACE_MODE &&
                 (address == cmd::REG_RCSR || address == 0x0462 || address == cmd::REG_PHYRCR)) {
        // Typed interface writes retain the checked identity, straps and medium.
        // The transition owner accounts for uncertain effects and restart epochs.
        _interface.observedStale = true;
        if (_interface.desiredValid) { _interface.trust = ConfigurationTrust::DIRTY; }
      } else if (_interfaceWorking) {
        _interface.trust = ConfigurationTrust::DIRTY; _interface.observedStale = true;
        _invalidateLink();
      } else if (_pinsWorking) {
        _pins.trust = ConfigurationTrust::DIRTY; _pins.observedStale = true;
      } else if (_wakeWorking && wakeWord) {
        if (_interrupts.desiredValid &&
            (ledIndex(_interrupts.desired.pin) < 4U && address == 0x0303U + ledIndex(_interrupts.desired.pin))) {
          _interrupts.trust = ConfigurationTrust::DIRTY; _interrupts.observedStale = true;
        }
        if (_operation.kind != OperationKind::WOL_ACKNOWLEDGE) { _wake.trust = ConfigurationTrust::DIRTY; }
        _wake.observedStale = true;
      } else if (_lpiWorking && address == 0x04D1U) {
        // Exact bit 12 temporary owner preserves persistent EEE/identity proof.
        _lpiSession = true; _lpi.forcedLpi = ForcedLpi::UNCERTAIN;
        _operation.temporaryMayBeActive = _operation.cleanupOwed = true;
      } else if (_eeeWorking) {
        _eee.trust = ConfigurationTrust::DIRTY; _eee.stale = true;
      } else if (_powerWorking) {
        _power.trust = ConfigurationTrust::DIRTY; _power.observedStale = true;
      } else if (_interruptWorking) {
        if (_operation.kind != OperationKind::INTERRUPT_TEST_START && _operation.kind != OperationKind::INTERRUPT_TEST_STOP) {
          _interrupts.trust = ConfigurationTrust::DIRTY;
          _interrupts.observedStale = true;
        }
      } else if (_cableWorking && _cableStep == CableStep::POLICY_WRITE) {
        // Persistent policy owns only CR1[8]; unrelated profile fields are preserved.
        _autorun.trust = ConfigurationTrust::DIRTY;
        _autorun.observedStale = true;
      } else if (isDp83822(_config.variant) && address == cmd::REG_BMCR && (frame.value & 0x8000U)) {
        _invalidateDp83822Pcs();
      } else if (address == 0x001FU && frame.value == 0x4000U) {
        // Table 8-48 circuitry restart keeps registers, identity and initialized state.
        _markEvidenceDiscontinuous();
      } else if (_polling && _initStep == InitStep::SELECT_MEDIUM && address == cmd::REG_CR2) {
        _invalidateDp83822Board();
        _dp83822Medium.stale = true;
      } else if (((_loopWorking || _bistWorking || _cableWorking) && address != cmd::REG_PHYRCR) || (_configuring && (address == cmd::REG_BMCR || address == cmd::REG_ANAR || address == cmd::REG_ANNPTR ||
          address == cmd::REG_CR1 || address == cmd::REG_PHYCR || address == cmd::REG_CR3 || address == cmd::REG_CR2 ||
          (_config.medium == Medium::FIBER && (address == 0x0465 || address == 0x0040 || address == 0x0403))))) {
        // Owned profile changes do not reset the device or undo mandatory VOD setup.
        _evidence.configurationDirty = true;
        _settings.trust = ConfigurationTrust::DIRTY;
        _settings.observedStale = true;
        _markEvidenceDiscontinuous();
      } else {
        const bool recipe = _eeeOpaqueValid;
        _invalidateEvidence();
        // Mandatory VOD replay cannot alter the earlier opaque EEE recipe.
        if (_polling && !_eeeWorking && !_wakeWorking && !_pinsWorking && !_interfaceWorking && !_qualityWorking && !_analogWorking && !_electricalWorking && _initStep == InitStep::APPLY && address == 0x030EU) { _eeeOpaqueValid = recipe; }
      }
      // OP-13 preserves readiness on a proved effect-free non-reset failure.
      if (address != 0U && !possible) {
        _initialized = initialized;
        _vodProof = vodProof;
        _mirrorProved = mirrorProved; // Readiness without this proof would hide a later loss.
      }
    }
    if (!completed) { prefix = false; }
  }
  if (_bistCapturePending) {
    auto& sample = _evidence.samples[static_cast<unsigned>(EvidenceSource::BICSR1)];
    sample.historyLost = true;
    sample.stale = true;
  }
  if (!_polling && _config.variant == Variant::DP83825I && _clockRoleMismatch().valid &&
      _operation.state == OperationState::RUNNING) {
    _result.mismatch = _clockRoleMismatch();
    _finishOperation(Status::Error(Err::CONFIG_MISMATCH, "DP83825I clock role changed"));
  }
  if (!_polling && resetObserved && _operation.state == OperationState::RUNNING) {
    // Retained pre-reset composition cannot authorize the next dependent write.
    // The raw read remains valid; the interrupted operation freezes separately.
    _finishOperation(configError(ConfigDetail::DEVICE_INVALIDATED));
  }
  const bool collisionStarting = _electricalWorking && _operation.kind == OperationKind::COLLISION_START;
  if (!_polling && (independentMismatch || ((_sfdWorking || _interruptWorking || _wakeWorking || collisionStarting ||
      (_qualityWorking && !_qualityVerifyOnly) || (_analogWorking && !_analogVerifyOnly)) && _result.mismatch.valid) ||
      (_pinsWorking && _pinResult.mismatch.valid) ||
      (_interfaceWorking && _interfaceResult.mismatch.valid)) &&
      _operation.state == OperationState::RUNNING) {
    // An independent collector call can withdraw proof between polls. Freeze
    // now, before the next poll can execute another mutation using that proof.
    if (!_result.mismatch.valid && _pinsWorking) { _result.mismatch = _pinResult.mismatch; }
    if (!_result.mismatch.valid && _interfaceWorking) { _result.mismatch = _interfaceResult.mismatch; }
    _finishOperation(Status::Error(Err::CONFIG_MISMATCH,"Owned configuration evidence changed"));
  }
}

Status DP8382x::_sampleTime(uint64_t& raw, uint64_t& upper) noexcept {
  raw = _config.transport.nowUs(_config.transport.context);
  const auto lag = _config.transport.bounds.clockLagUs;
  if ((_timeValid && raw < _lastTimeUs) || raw > std::numeric_limits<uint64_t>::max() - lag) {
    _transport.clockInvalid = true;
    _invalidateLink();
    _link.lastRefreshStatus = configError(ConfigDetail::CLOCK_CONTRACT);
    _interruptService.stale = true;
    _interruptService.morePossiblyPending = true;
    _counters.stale = true;
    _counters.lastStatus = configError(ConfigDetail::CLOCK_CONTRACT);
    return configError(ConfigDetail::CLOCK_CONTRACT);
  }
  _timeValid = true;
  _lastTimeUs = raw;
  upper = raw + lag;
  return Status::Ok();
}

DriverState DP8382x::driverState() const noexcept {
  if (!_initialized) { return DriverState::UNINIT; }
  if (_health.consecutiveFailures == 0U) { return DriverState::READY; }
  return _health.consecutiveFailures >= _config.offlineThreshold ? DriverState::OFFLINE : DriverState::DEGRADED;
}

HealthSnapshot DP8382x::healthSnapshot() const noexcept {
  HealthSnapshot snapshot = _health;
  snapshot.state = driverState();
  snapshot.initialized = _initialized;
  return snapshot;
}

void DP8382x::resetStatistics() noexcept {
  _health.totalSuccess = 0;
  _health.totalFailures = 0;
}

bool DP8382x::_featureProcedureActive() const noexcept {
  // Feature phases can also run as tails of initialization or restoration.
  // Keep this separate from the link-configuration and initialization phases.
  return _sfdWorking || _operation.kind == OperationKind::FIBER_REFRESH || _loopWorking || _bistWorking || _cableWorking || _interruptWorking ||
         _powerWorking || _eeeWorking || _wakeWorking || _pinsWorking ||
         _interfaceWorking || _qualityWorking || _analogWorking || _electricalWorking;
}

Status DP8382x::_execute(MdioBatch batch, const IoBudget& budget, bool* called,
                        bool operation, Traffic traffic, uint8_t identityAddress, uint64_t passBoundUs) noexcept {
  if (called != nullptr) { *called = false; }
  if (!_bound) { return Status::Error(Err::NOT_BOUND, "No transport binding"); }
  if (_active || (!operation && (_polling || (_operation.state == OperationState::RUNNING && !_configuring && !_cableWorking && !_interruptWorking && !_powerWorking && !_eeeWorking && !_wakeWorking && !_pinsWorking && !_interfaceWorking && !_qualityWorking && !_analogWorking && !_electricalWorking &&
      _operation.phase == OperationPhase::WAIT)))) { return busy(BusyDetail::OPERATION_ACTIVE); }
  if (_transport.clockInvalid) { return configError(ConfigDetail::CLOCK_CONTRACT); }
  if (_stopped) { return busy(BusyDetail::CONTROLLER_QUARANTINED); }
  // Only admitted typed procedures can use this map.
  // Raw transactions retain their independent access policy.
  const bool p22Operation = operation && (_operation.kind == OperationKind::SFD_CONFIGURE || _operation.kind == OperationKind::POWER_CONFIGURE ||
      _operation.kind == OperationKind::WOL_CONFIGURE || _operation.kind == OperationKind::WOL_ACKNOWLEDGE ||
      _operation.kind == OperationKind::EEE_CONFIGURE || _operation.kind == OperationKind::INITIALIZE ||
      _operation.kind == OperationKind::FIBER_REFRESH || _operation.kind == OperationKind::VERIFY || _operation.kind == OperationKind::CONFIGURE ||
      _operation.kind == OperationKind::LOOPBACK_START || _operation.kind == OperationKind::LOOPBACK_STOP ||
      _operation.kind == OperationKind::BIST_START || _operation.kind == OperationKind::BIST_ACQUIRE ||
      _operation.kind == OperationKind::BIST_STOP || _operation.kind == OperationKind::CABLE_START ||
      _operation.kind == OperationKind::CABLE_STOP || _operation.kind == OperationKind::COMPLIANCE_START ||
      _operation.kind == OperationKind::COMPLIANCE_STOP || _operation.kind == OperationKind::COLLISION_START ||
      _operation.kind == OperationKind::COLLISION_STOP || _operation.kind == OperationKind::ANALOG_CONFIGURE ||
      _operation.kind == OperationKind::QUALITY_CONFIGURE || _operation.kind == OperationKind::INTERRUPT_CONFIGURE ||
      _operation.kind == OperationKind::INTERRUPT_TEST_START || _operation.kind == OperationKind::INTERRUPT_TEST_STOP);
  if (isDp83822(_config.variant) && operation &&
      (_sfdWorking || _powerWorking || _eeeWorking || _wakeWorking || _pinsWorking || _configuring || _qualityWorking || _analogWorking || _electricalWorking || _loopWorking || _bistWorking ||
       _cableWorking || _interruptWorking || _interfaceWorking || _initStep == InitStep::COMMAND ||
       _initStep == InitStep::SELECT_MEDIUM || _initStep == InitStep::P22_INTERFACE_MODE)) {
    const bool beforeReset = !_configuring && !_featureProcedureActive() && (_operation.kind == OperationKind::INITIALIZE || _result.reset == ResetKind::HARD) &&
        (_initStep == InitStep::COMMAND || _initStep == InitStep::SELECT_MEDIUM);
    const auto board = _dp83822BoardStatus(beforeReset);
    if (!board.ok()) { return board; }
  }
  if (isDp83822(_config.variant) && !p22Operation && traffic != Traffic::DP83822_OBSERVATION &&
      traffic != Traffic::DP83822_COPPER && traffic != Traffic::DP83822_MANAGED &&
      !(batch.frameCount == 2 && batch.frames[0].kind == FrameKind::READ &&
        batch.frames[0].registerAddress == cmd::REG_PHYIDR1 && batch.frames[1].kind == FrameKind::READ &&
        batch.frames[1].registerAddress == cmd::REG_PHYIDR2)) { return _dp83822FeatureGate(); }
  if ((isA(_config.variant) || _config.variant == Variant::DP83825I || isDp83822(_config.variant)) && !_identityRejection.ok()) {
    // A rejected device may be reprobed. Even selector writes for a stable
    // MMD observation must wait for a matching declaration and identity.
    for (uint8_t i = 0; i < batch.frameCount; ++i) {
      const auto& frame = batch.frames[i];
      if (frame.kind != FrameKind::READ ||
          (frame.registerAddress != cmd::REG_PHYIDR1 && frame.registerAddress != cmd::REG_PHYIDR2)) {
        return _identityRejection;
      }
    }
  }
  if (_config.variant == Variant::DP83825I) {
    // Resolve only target writes. The address and mode selectors in an indirect
    // read are transport frames and do not change the PHY configuration.
    uint16_t control = 0;
    uint16_t selected = 0;
    for (uint8_t i = 0; i < batch.frameCount; ++i) {
      auto& frame = batch.frames[i];
      if (frame.kind != FrameKind::WRITE) { continue; }
      if (frame.registerAddress == cmd::REG_REGCR) { control = frame.value; continue; }
      const bool indirect = frame.registerAddress == cmd::REG_ADDAR;
      if (indirect && (control & 0x4000U) == 0U) { selected = frame.value; continue; }
      if (_straps.stale || !_straps.sor1Valid || !_straps.rcsrValid || _clockRoleMismatch().valid) {
        return Status::Error(Err::CONFIG_MISMATCH, "Current DP83825I clock role required");
      }
      if (indirect && (control & 31U) != cmd::DEVAD_VENDOR) { continue; }
      const auto address = indirect ? selected : uint16_t{frame.registerAddress};
      if (_config.rmiiClock == RmiiClock::LEADER_25MHZ && !_config.clockLossApproved) {
        const uint16_t protectedBits = address == 0 ? 0x0400 : address == 0x0305 ? 7 : address == 0x0428 ? 4 : 0;
        if ((frame.value & protectedBits) != 0U) { return configError(ConfigDetail::SOURCE_GATE); }
        frame.requiredMask |= frame.preserveMask & protectedBits;
      }
      if (address == 0x17 && frame.readIndex < i) {
        frame.requiredMask = 0x0080;
        frame.requiredValue = _config.rmiiClock == RmiiClock::FOLLOWER_50MHZ ? 0x0080 : 0;
        // The opaque timing recipe has no documented inverse.
        if (_config.rmiiClock == RmiiClock::FOLLOWER_50MHZ && !_interface.desired.txClockShift) {
          frame.requiredMask |= 0x0100;
        }
      }
    }
  }
  CallGuard guard(_active);
  uint64_t before = 0;
  uint64_t upper = 0;
  Status status = _sampleTime(before, upper);
  if (status.ok() && _quietAt(before)) { return busy(BusyDetail::OPERATION_ACTIVE); }
  if (status.ok()) {
    status = admitBudget(budget, _config.transport.bounds, batch.frameCount, before, upper);
  }
  // Direct multi-batch callers reserve the whole pass at its first submission.
  if (status.ok() && passBoundUs >= budget.deadlineUs - upper) {
    return timeout(TimeoutDetail::BOUND_ADMISSION);
  }
  // Scheduling after poll admission can consume the reserve before the callback.
  if (status.ok() && operation) { status = _admitResetStep(budget, before); }
  if (status.ok() && operation) { status = _admitProfilePass(budget, upper); }
  if (status.ok() && operation) { status = _admitEeeStep(budget, before); }
  if (!status.ok()) {
    return status;
  }

  batch.phyAddress = identityAddress < 32U ? identityAddress : static_cast<uint8_t>(_config.phyAddress);
  increment(_transport.totalBatches);
  if (called != nullptr) { *called = true; }
  const BatchResult result = _config.transport.executeBatch(_config.transport.context, batch, budget);
  _transport.lastBatch = result;
  _transport.violation = TransportViolation::NONE;
  _transport.late = false;
  uint64_t after = 0;
  const Status clockStatus = _sampleTime(after, upper);
  if (clockStatus.ok()) { _transport.late = after >= budget.deadlineUs; }

  const auto frames = auditFrames(batch, result, clockStatus.ok(), before, upper);
  const auto report = classifyReport(result, frames);
  // API managed-health predicate: classify the callback before adding local
  // deadline/clock outcomes. A four-frame MMD callback is one transaction;
  // successful selector frames cannot conceal a failed target frame.
  if (traffic == Traffic::MANAGED || traffic == Traffic::DP83822_MANAGED) {
    const bool excluded = report.violation == TransportViolation::NONE && frames.attempted == 0U &&
        (report.primary.is(Err::BUSY) || report.primary.is(Err::OPERATION_TIMEOUT)) &&
        result.releaseStatus.ok() && (result.controllerReusable ||
        (report.primary.is(Err::BUSY) && report.primary.detail == static_cast<int32_t>(BusyDetail::CONTROLLER_QUARANTINED)));
    if (!excluded && !(report.primary.is(Err::CONFIG_MISMATCH) && report.release.ok())) {
      Status outcome = report.primary;
      if (!outcome.is(Err::MDIO_ERROR) && !outcome.is(Err::MDIO_TIMEOUT)) {
        if (!report.release.ok()) { outcome = report.release; }
        else if (!outcome.ok()) {
          outcome = Status::Error(Err::MDIO_ERROR, "Managed batch incomplete", outcome.detail);
        }
      }
      detail::retainHealth(_health, outcome, after, clockStatus.ok());
    }
  }
  _transport.violation = report.violation;
  _transport.lastReleaseStatus = report.release;
  if (identityAddress == 32U) {
    // Discovery is raw ID evidence, even at the bound address. Never feed a
    // different PHY's receipt into pending semantic collectors or acceptance.
    _retainEvidence(batch, result, clockStatus.ok(), before, upper);
    _retainPageEvidence(batch, result, frames.completed, clockStatus.ok(), upper);
  }
  for (uint8_t i = 0; i < frames.attempted; ++i) { increment(_transport.attemptedFrames); }
  for (uint8_t i = 0; i < frames.completed; ++i) { increment(_transport.completedFrames); }
  if (report.violation != TransportViolation::NONE && report.violation != TransportViolation::CONTROLLER_STATE) { _stopped = true; }
  _transport.stopped = _stopped;
  _transport.controllerReusable = result.controllerReusable && report.release.ok() && !_stopped;
  status = report.primary.ok() ? report.release : report.primary;
  if (status.ok()) { status = clockStatus; }
  if (status.ok()) {
    if (_transport.late) { status = timeout(TimeoutDetail::DEADLINE); }
  }
  // CR2 is direct and non-destructive. Retain its independently returned
  // word, but only publish current evidence after a successful whole batch.
  if (isDp83822(_config.variant)) {
    for (uint8_t i = 0; i < batch.frameCount; ++i) {
      const bool alias = i == 3U && batch.frames[0].registerAddress == cmd::REG_REGCR &&
          batch.frames[0].value == 31U && batch.frames[1].registerAddress == cmd::REG_ADDAR &&
          batch.frames[1].value == cmd::REG_CR2 && batch.frames[2].value == 0x401FU &&
          batch.frames[i].registerAddress == cmd::REG_ADDAR;
      if (batch.frames[i].kind != FrameKind::READ || (batch.frames[i].registerAddress != cmd::REG_CR2 && !alias)) { continue; }
      // A denied restart cannot change the previously proved medium. Keep
      // that proof unless the guard failed to read CR2 or found a different word.
      if (operation && _operation.kind == OperationKind::FIBER_REFRESH && !result.status.ok() &&
          report.violation == TransportViolation::NONE && report.release.ok() && clockStatus.ok() &&
          !result.frames[1].completed && !result.frames[1].effectPossible &&
          (frames.attempted == 0U || (frames.completed == 1U && result.frames[i].value == _dp83822Medium.cr2))) {
        continue;
      }
      const bool selecting = operation && !_configuring && !_featureProcedureActive() && _initStep == InitStep::SELECT_MEDIUM;
      // Preserve the last returned word as stale history when the target or
      // its readback fails. A partial transfer cannot establish a selection.
      if (selecting && ((i == 0U && frames.completed == 3U) || (i == 2U && frames.completed < 3U))) { continue; }
      const bool selected = _dp83822Medium.softwareSelected;
      _dp83822Medium = {};
      if (i < frames.completed) {
        _dp83822Medium = {result.frames[i].value, true, !status.ok(), status.ok() ? upper : 0};
      }
      _dp83822Medium.softwareSelected = !_dp83822Medium.stale && _dp83822Medium.medium() == _config.medium &&
          (selected || (selecting && i == 2U));
      const bool bootCheck = operation && _allowDp83822BootMedium() && !_configuring &&
          !_featureProcedureActive() && (_initStep == InitStep::COPPER_MEDIUM || _initStep == InitStep::RECHECK_MEDIUM ||
          (selecting && i == 0U));
      if (_dp83822Medium.stale || (_dp83822Medium.medium() != _config.medium &&
          !(bootCheck && _dp83822Medium.medium() == _dp83822BootMedium()))) {
        if (_operation.state == OperationState::RUNNING && _dp83822Medium.valid &&
            _dp83822Medium.medium() != _config.medium && !_result.mismatch.valid) {
          _result.mismatch = {true, false, 0, cmd::REG_CR2, 0x4000, static_cast<uint16_t>(_config.medium == Medium::FIBER ? 0x4000 : 0), _dp83822Medium.cr2};
        }
        _invalidateDp83822Board();
      }
    }
  }
  return status;
}

Status DP8382x::startInitialize(const InitializeOptions& options, const OperationBudget& budget,
                                OperationToken& token) noexcept {
  if (isDp83822(_config.variant)) {
    if (!_identityRejection.ok()) { return _identityRejection; }
    if (_config.dp83822Led1Mode != 1U && _config.dp83822Led1Mode != 4U) {
      return Status::Error(Err::INVALID_CONFIG, "Board must attest functional LED_1 strap mode");
    }
  }
  if (_interface.miiPhaseAction == PhaseAction::UNCERTAIN && options.reset != ResetKind::HARD) {
    return Status::Error(Err::BUSY, "Uncertain MII phase action requires an admitted HARD reset",
                         static_cast<int32_t>(BusyDetail::CLEANUP_REQUIRED));
  }
  if (_p22RestartUncertain && options.reset != ResetKind::HARD) {
    return Status::Error(Err::BUSY, "Uncertain interface restart requires an admitted HARD reset",
                         static_cast<int32_t>(BusyDetail::CLEANUP_REQUIRED));
  }
  if (options.reset > ResetKind::EEE_PCS) { return paramError(ParamDetail::ENUM_VALUE); }
  if (budget.pollIntervalUs == 0U || budget.maxStalledPolls == 0U) { return paramError(ParamDetail::BUDGET_RANGE); }
  if (!_bound) { return Status::Error(Err::NOT_BOUND, "No transport binding"); }
  if (_active || _polling || _operation.state == OperationState::RUNNING) { return busy(BusyDetail::OPERATION_ACTIVE); }
  if (_operation.state == OperationState::RESULT_PENDING) { return busy(BusyDetail::RESULT_PENDING); }
  if (_transport.clockInvalid) { return configError(ConfigDetail::CLOCK_CONTRACT); }
  if ((_operation.temporaryMayBeActive || (_bistSession && _operation.cleanupOwed)) && options.reset != ResetKind::HARD) { return busy(BusyDetail::CLEANUP_REQUIRED); }
  if (_electrical.hardResetOwed && options.reset != ResetKind::HARD) { return busy(BusyDetail::CLEANUP_REQUIRED); }
  if (_cableCalibration && !_electrical.hardResetOwed) { return configError(ConfigDetail::SOURCE_GATE); }
  const auto mode = _validateFunctionalMode(options);
  if (!mode.ok()) { return mode; }
  if (_eee.desiredValid && _config.variant != Variant::DP83825I) {
    const auto eee = _validateEee(_eee.desired); if (!eee.ok()) { return eee; }
  }
  if (budget.io.maxFrames == 0U) { return timeout(TimeoutDetail::FRAME_BUDGET); }
  if (budget.io.deadlineUs == 0U) { return timeout(TimeoutDetail::DEADLINE); }
  _beginOperation(OperationKind::INITIALIZE, budget);
  if (options.rxClock != PcsRxClock::RETAIN) {
    // Keep intent across interrupted checks. Only a role refusal while polling rolls it back.
    if (!_stoppablePending) { _priorRxClock = _eee.rxClock; }
    _stoppablePending = options.rxClock == PcsRxClock::STOPPABLE && isDp83822(_config.variant) &&
        _config.interface == MacInterface::RMII && _config.rmiiClock == RmiiClock::UNSPECIFIED;
    _eee.rxClock = options.rxClock;
  }
  if (options.functionalMode != FunctionalMode::RETAIN) {
    _functionalMode.desired = options.functionalMode;
    if (options.functionalMode == FunctionalMode::EXTENDED_REACH_EEE || _eee.desiredValid) {
      _eee.desired = {};
      _eee.desired.enabled = options.functionalMode == FunctionalMode::EXTENDED_REACH_EEE;
      _eee.desired.maintenanceAdmitted = true;
      _eee.desiredValid = true;
      _eee.trust = ConfigurationTrust::DIRTY;
      _eee.stale = true;
      _eee.negotiatedValid = false;
      _eeeTailPending = true;
    }
  }
  if (_functionalMode.desired != FunctionalMode::RETAIN && options.reset == ResetKind::HARD) {
    _functionalMode = {_functionalMode.desired};
  }
  _result.reset = _eee.desiredValid && _config.variant != Variant::DP83825I && !isDp83822(_config.variant) ? ResetKind::HARD : options.reset;
  _result.commandRequired = _result.reset != ResetKind::NONE;
  _eeeRecipePending = !isDp83822(_config.variant) && _config.variant != Variant::DP83825I && _eee.desiredValid && _eee.desired.enabled;
  if (_loopSession) {
    const auto& saved = _loopback.options;
    _result.loopback = {saved.mode, saved.speed, false, false, saved.mode == LoopbackMode::DIGITAL && _config.variant != Variant::DP83825I && !isDp83822(_config.variant), 0, false};
    // A new HARD reloads fields even if an earlier, incomplete stop already
    // verified this tail. Replay all saved session state after every reset.
    if (_result.reset == ResetKind::HARD) { _loopRestoreTail = true; }
  }
  if (_bistSession) {
    _result.bist = _bist.measurement;
    if (_result.reset == ResetKind::HARD) { _bistRestoreTail = true; }
  }
  if (_cableSession && _result.reset == ResetKind::HARD) { _cableRestoreTail = !isDp83822(_config.variant) || !_p22Cable.alcd; }
  _setInitStep(InitStep::IDENTIFY);
  token = _operation.token;
  return _operation.status;
}

// A narrow cross-owner proof check: repairing one policy cannot bless another.
bool DP8382x::_otherControlsVerified(OperationKind owner) const noexcept {
  return (owner == OperationKind::SFD_CONFIGURE || !_sfd.desiredValid || _sfd.trust == ConfigurationTrust::VERIFIED ||
          (owner == OperationKind::POWER_CONFIGURE && _polling && _powerPreparingReset && _sfdPending)) &&
      (owner == OperationKind::ANALOG_CONFIGURE || !_analog.desiredValid || _analog.trust == ConfigurationTrust::VERIFIED) &&
      (owner == OperationKind::QUALITY_CONFIGURE || !_quality.desiredValid || _quality.trust == ConfigurationTrust::VERIFIED) &&
      (owner == OperationKind::INTERFACE_CONFIGURE || !_interface.desiredValid || _interface.trust == ConfigurationTrust::VERIFIED) &&
      (owner == OperationKind::PIN_CONFIGURE || !_pins.desiredValid || _pins.trust == ConfigurationTrust::VERIFIED) &&
      (owner == OperationKind::WOL_CONFIGURE || !_wake.desiredValid || _wake.trust == ConfigurationTrust::VERIFIED) &&
      (owner == OperationKind::EEE_CONFIGURE || !_eee.desiredValid || _eee.trust == ConfigurationTrust::VERIFIED) &&
      (!_settings.desiredValid || _settings.trust == ConfigurationTrust::VERIFIED) &&
      (!_autorun.desiredValid || _autorun.trust == ConfigurationTrust::VERIFIED) &&
      (owner == OperationKind::INTERRUPT_CONFIGURE || !_interrupts.desiredValid ||
       _interrupts.trust == ConfigurationTrust::VERIFIED) &&
      (owner == OperationKind::POWER_CONFIGURE || !_power.desiredValid ||
       _power.trust == ConfigurationTrust::VERIFIED);
}

// Shared slot setup only; each public start completes its own admission first.
void DP8382x::_beginOperation(OperationKind kind, const OperationBudget& budget) noexcept {
  _profileCheckedThisPass = false;
  const bool owed = _operation.cleanupOwed;
  const bool temporary = _operation.temporaryMayBeActive;
  const auto quietUntil = _operation.busQuietUntilUs;
  const bool quietValid = _operation.busQuietValid;
  _operation = {};
  _operation.cleanupOwed = owed;
  _operation.temporaryMayBeActive = temporary;
  _operation.busQuietUntilUs = quietUntil;
  _operation.busQuietValid = quietValid;
  _operation.token = {++_tokenCounter};
  _operation.state = OperationState::RUNNING;
  _operation.kind = kind;
  _operation.status = Status::Error(Err::IN_PROGRESS, "Operation pending");
  _operation.remaining = budget.io;
  _operationBudget = budget;
  _result = {};
  if (kind == OperationKind::EEE_CONFIGURE || (kind == OperationKind::INITIALIZE && _eee.desiredValid)) {
    _eee.recipeRestartAttempted = _eee.recipeRestartAccepted = _eee.recipeRestartPossible = false;
  }
  _result.token = _operation.token;
  _result.kind = _operation.kind;
  _result.identity = _identity; // Every running feature is tied to its admitted identity.
  _configuring = false;
  _eeeWorking = _eeeRecipePending = _eeeCapabilityChecked = _eeeResumeInit = false;
  _eeeTailPending = _eee.desiredValid;
  _sfdWorking = false; _sfdPending = _sfd.desiredValid;
  _wakeWorking = false; _wakeTailPending = _wake.desiredValid; _wakeVerifyOnly = false;
  _pinsWorking = _pinsDirect = false; _pinsTailPending = _pins.desiredValid;
  _interfaceWorking = _interfaceDirect = false; _interfaceTailPending = _interface.desiredValid;
  _qualityWorking = false; _qualityTailPending = _quality.desiredValid;
  _analogWorking = false; _analogTailPending = _analog.desiredValid;
  _electricalWorking = _electricalRestart = false;
  _loopWorking = false;
  _bistWorking = false;
  _cableWorking = false;
  _autorunTailPending = _autorun.desiredValid;
  _interruptWorking = false;
  _interruptTailPending = _interrupts.desiredValid;
  _powerWorking = false; _powerPreparingReset = _powerPreparationDone = false; _powerTailPending = _power.desiredValid;
  _modeAppliedThisPass = _pcsClockChecked = _pcsResetChecked = false;
  _pollTimeValid = false;
}

Status DP8382x::_checkToken(OperationToken token) const noexcept {
  if (token.value == 0U || token.value > _tokenCounter ||
      (_operation.state != OperationState::IDLE && token.value != _operation.token.value)) {
    return Status::Error(Err::TOKEN_MISMATCH, "Wrong operation token");
  }
  if (_operation.state == OperationState::IDLE) { return Status::Error(Err::RESULT_NOT_AVAILABLE, "Empty operation slot"); }
  return Status::Ok();
}

Status DP8382x::_finishOperation(Status status, bool freshObservation) noexcept {
  if (!status.ok() && (_config.variant == Variant::DP83825I || isDp83822(_config.variant)) && _straps.stale) { _initialized = false; }
  if (status.ok() && _operation.kind == OperationKind::BIST_START && !_bistWorking) {
    _loopWorking = false;
    _setBistStep(BistStep::APPLY_IPG);
    return _operation.status;
  }
  // Both owning stop and an explicitly requested HARD use the same restore
  // tail. Initialization/profile proof alone cannot discharge saved overrides.
  if (status.ok() && _result.persistentRestored && _loopSession && _loopRestoreTail &&
      (_operation.kind == OperationKind::LOOPBACK_STOP || _operation.kind == OperationKind::BIST_STOP ||
       (_operation.kind == OperationKind::INITIALIZE && _result.reset == ResetKind::HARD))) {
    _configuring = false;
    _result.persistentRestored = false;
    _settings.trust = ConfigurationTrust::DIRTY;
    if (_result.reset == ResetKind::HARD) { _initialized = false; }
    _setLoopStep(_result.reset == ResetKind::HARD ? LoopStep::RESTORE_BMCR : LoopStep::RESTORE_BISCR);
    return _operation.status;
  }
  if (status.ok() && _result.persistentRestored && _bistSession && _bistRestoreTail &&
      (_bistSavedIpgValid || _bistSavedPacketValid) &&
      (_operation.kind == OperationKind::BIST_STOP ||
       (_operation.kind == OperationKind::INITIALIZE && _result.reset == ResetKind::HARD))) {
    _loopWorking = _configuring = false;
    _result.persistentRestored = false;
    _settings.trust = ConfigurationTrust::DIRTY;
    if (_result.reset == ResetKind::HARD) { _initialized = false; }
    _setBistStep(BistStep::RESTORE_IPG);
    return _operation.status;
  }
  if (status.ok() && _result.persistentRestored && _cableSession && _cableRestoreTail &&
      (_operation.kind == OperationKind::CABLE_STOP ||
       (_operation.kind == OperationKind::INITIALIZE && _result.reset == ResetKind::HARD))) {
    _result.persistentRestored = false;
    _settings.trust = ConfigurationTrust::DIRTY; _initialized = false;
    _setCableStep(CableStep::RESTORE_BMCR);
    return _operation.status;
  }
  if (status.ok() && _result.persistentRestored && _eeeTailPending &&
      (_operation.kind == OperationKind::EEE_CONFIGURE || _operation.kind == OperationKind::INITIALIZE ||
       _operation.kind == OperationKind::CONFIGURE || _operation.kind == OperationKind::VERIFY ||
       _operation.kind == OperationKind::LOOPBACK_STOP || _operation.kind == OperationKind::BIST_STOP ||
       _operation.kind == OperationKind::CABLE_STOP)) {
    _eeeTailPending = false; _result.persistentRestored = false;
    if (_operation.kind != OperationKind::VERIFY && _operation.kind != OperationKind::CONFIGURE) { _initialized = false; }
    _setEeeStep(EeeStep::VERIFY_ADVERTISEMENT);
    return _operation.status;
  }
  // Replay policy last, after every temporary saved-field tail. Verification
  // and ordinary link configuration only read it; no implicit new enable intent.
  if (status.ok() && _result.persistentRestored && _autorunTailPending &&
      (_operation.kind == OperationKind::EEE_CONFIGURE || _operation.kind == OperationKind::INITIALIZE || _operation.kind == OperationKind::VERIFY ||
       _operation.kind == OperationKind::CONFIGURE || _operation.kind == OperationKind::LOOPBACK_STOP ||
       _operation.kind == OperationKind::BIST_STOP || _operation.kind == OperationKind::CABLE_STOP)) {
    _autorunTailPending = false;
    _result.persistentRestored = false;
    _autorun.trust = ConfigurationTrust::DIRTY; _autorun.observedStale = true;
    if (_operation.kind != OperationKind::VERIFY && _operation.kind != OperationKind::CONFIGURE) {
      _initialized = false; // Initialization/restoration is incomplete until owned policy is proved too.
    }
    _setCableStep(_operation.kind == OperationKind::VERIFY || _operation.kind == OperationKind::CONFIGURE ?
        CableStep::POLICY_VERIFY : CableStep::POLICY_WRITE);
    return _operation.status;
  }
  // Restore interface/clock dependencies before pins and source activation.
  if (status.ok() && _result.persistentRestored && _interfaceTailPending &&
      (_operation.kind == OperationKind::EEE_CONFIGURE || _operation.kind == OperationKind::INITIALIZE ||
       _operation.kind == OperationKind::CONFIGURE || _operation.kind == OperationKind::VERIFY ||
       _operation.kind == OperationKind::LOOPBACK_STOP || _operation.kind == OperationKind::BIST_STOP ||
       _operation.kind == OperationKind::CABLE_STOP)) {
    _interfaceTailPending = false; _result.persistentRestored = false; _interfaceDirect = false;
    if (_operation.kind != OperationKind::VERIFY && _operation.kind != OperationKind::CONFIGURE) { _initialized = false; }
    _beginInterface(_operation.kind == OperationKind::VERIFY || _operation.kind == OperationKind::CONFIGURE);
    if (_interfaceStep == InterfaceStep::COMPLETE) {
      _result.persistentRestored = _interfaceResult.status.ok();
      return _finishOperation(_interfaceResult.status);
    }
    return _operation.status;
  }
  // Restore quality detector prerequisites after interface wiring, before outputs/power.
  if (status.ok() && _result.persistentRestored && _qualityTailPending &&
      (_operation.kind == OperationKind::EEE_CONFIGURE || _operation.kind == OperationKind::INITIALIZE ||
       _operation.kind == OperationKind::CONFIGURE || _operation.kind == OperationKind::VERIFY ||
       _operation.kind == OperationKind::LOOPBACK_STOP || _operation.kind == OperationKind::BIST_STOP ||
       _operation.kind == OperationKind::CABLE_STOP)) {
    _qualityTailPending = false; _result.persistentRestored = false;
    if (_operation.kind != OperationKind::VERIFY && _operation.kind != OperationKind::CONFIGURE) { _initialized = false; }
    _beginQuality(_operation.kind == OperationKind::VERIFY || _operation.kind == OperationKind::CONFIGURE);
    if (_qualityStep == QualityStep::COMPLETE) {
      _result.persistentRestored = _quality.lastStatus.ok();
      return _finishOperation(_quality.lastStatus);
    }
    return _operation.status;
  }
  // Analog overrides follow mandatory VOD setup; verification never rewrites them.
  if (status.ok() && _result.persistentRestored && _analogTailPending &&
      (_operation.kind == OperationKind::EEE_CONFIGURE || _operation.kind == OperationKind::INITIALIZE ||
       _operation.kind == OperationKind::CONFIGURE || _operation.kind == OperationKind::VERIFY ||
       _operation.kind == OperationKind::LOOPBACK_STOP || _operation.kind == OperationKind::BIST_STOP ||
       _operation.kind == OperationKind::CABLE_STOP)) {
    _analogTailPending = false; _result.persistentRestored = false;
    if (_operation.kind != OperationKind::VERIFY && _operation.kind != OperationKind::CONFIGURE) { _initialized = false; }
    _beginAnalog(_operation.kind == OperationKind::VERIFY || _operation.kind == OperationKind::CONFIGURE);
    if (_analogStep == AnalogStep::COMPLETE) {
      _result.persistentRestored = _analog.lastStatus.ok();
      return _finishOperation(_analog.lastStatus);
    }
    return _operation.status;
  }
  // Pin source/drive/clock dependencies precede WoL and IRQ source activation.
  if (status.ok() && _result.persistentRestored && _pinsTailPending &&
      (_operation.kind == OperationKind::EEE_CONFIGURE || _operation.kind == OperationKind::INITIALIZE ||
       _operation.kind == OperationKind::CONFIGURE || _operation.kind == OperationKind::VERIFY ||
       _operation.kind == OperationKind::LOOPBACK_STOP || _operation.kind == OperationKind::BIST_STOP ||
       _operation.kind == OperationKind::CABLE_STOP)) {
    _pinsTailPending = false; _result.persistentRestored = false; _pinsDirect = false;
    if (_operation.kind != OperationKind::VERIFY && _operation.kind != OperationKind::CONFIGURE) { _initialized = false; }
    _beginPins(_operation.kind == OperationKind::VERIFY || _operation.kind == OperationKind::CONFIGURE);
    if (_pinStep == PinStep::COMPLETE) {
      _result.persistentRestored = _pinResult.status.ok();
      return _finishOperation(_pinResult.status);
    }
    return _operation.status;
  }
  // WoL enable can change RXFS attribution. Restore it before the IRQ owner
  // and before final power-down/PLL policy. Unowned reset defaults are untouched.
  if (status.ok() && _result.persistentRestored && _wakeTailPending &&
      (_operation.kind == OperationKind::EEE_CONFIGURE || _operation.kind == OperationKind::INITIALIZE ||
       _operation.kind == OperationKind::CONFIGURE || _operation.kind == OperationKind::VERIFY ||
       _operation.kind == OperationKind::LOOPBACK_STOP || _operation.kind == OperationKind::BIST_STOP ||
       _operation.kind == OperationKind::CABLE_STOP)) {
    _wakeTailPending = false; _result.persistentRestored = false;
    _wakeVerifyOnly = _operation.kind == OperationKind::VERIFY || _operation.kind == OperationKind::CONFIGURE;
    if (!_wakeVerifyOnly) { _initialized = false; }
    _setWakeStep(WakeStep::IDENTIFY);
    return _operation.status;
  }
  if (status.ok() && _result.persistentRestored && _sfdPending &&
      (_operation.kind == OperationKind::INITIALIZE || _operation.kind == OperationKind::VERIFY ||
       _operation.kind == OperationKind::CONFIGURE || _operation.kind == OperationKind::EEE_CONFIGURE ||
       _operation.kind == OperationKind::LOOPBACK_STOP || _operation.kind == OperationKind::BIST_STOP ||
       _operation.kind == OperationKind::CABLE_STOP)) {
    _sfdPending = false;
    _result.persistentRestored = false;
    _beginSfd(_operation.kind == OperationKind::VERIFY || _operation.kind == OperationKind::CONFIGURE);
    return _operation.status;
  }
  if (status.ok() && _result.persistentRestored && _interruptTailPending &&
      (_operation.kind == OperationKind::SFD_CONFIGURE || _operation.kind == OperationKind::WOL_CONFIGURE || (_operation.kind == OperationKind::WOL_ACKNOWLEDGE && isDp83822(_config.variant)) || _operation.kind == OperationKind::EEE_CONFIGURE || _operation.kind == OperationKind::INITIALIZE || _operation.kind == OperationKind::VERIFY ||
       _operation.kind == OperationKind::CONFIGURE || _operation.kind == OperationKind::LOOPBACK_STOP ||
       _operation.kind == OperationKind::BIST_STOP || _operation.kind == OperationKind::CABLE_STOP)) {
    _interruptTailPending = false;
    _result.persistentRestored = false;
    _interrupts.trust = ConfigurationTrust::DIRTY; _interrupts.observedStale = true;
    // A DP83822 MISR read may clear installed enables. A mutating profile
    // operation restores its owned masks through the budgeted installation pass.
    _interruptVerifyOnly = _operation.kind == OperationKind::VERIFY ||
        (_operation.kind == OperationKind::CONFIGURE && !isDp83822(_config.variant)) ||
        (_operation.kind == OperationKind::WOL_CONFIGURE && !isDp83822(_config.variant));
    if (!_interruptVerifyOnly) { _initialized = false; }
    _setInterruptStep(InterruptStep::IDENTIFY);
    return _operation.status;
  }
  if (status.ok() && _result.persistentRestored && _powerTailPending &&
      (_operation.kind == OperationKind::EEE_CONFIGURE || _operation.kind == OperationKind::INITIALIZE || _operation.kind == OperationKind::VERIFY ||
       _operation.kind == OperationKind::CONFIGURE || _operation.kind == OperationKind::LOOPBACK_STOP ||
       _operation.kind == OperationKind::BIST_STOP || _operation.kind == OperationKind::CABLE_STOP)) {
    _powerTailPending = false; _result.persistentRestored = false;
    _power.trust = ConfigurationTrust::DIRTY; _power.observedStale = true;
    _powerVerifyOnly = _operation.kind == OperationKind::VERIFY || _operation.kind == OperationKind::CONFIGURE;
    if (!_powerVerifyOnly) { _initialized = false; }
    _setPowerStep(PowerStep::READ_BMCR);
    return _operation.status;
  }
  const bool finishingAlcd = _operation.kind == OperationKind::CABLE_START && _cableWorking && _p22Cable.alcd;
  // Every restoration tail must still agree with all earlier owners.
  if (status.ok() && _result.persistentRestored && !_otherControlsVerified(OperationKind::NONE)) {
    status = configError(ConfigDetail::DEVICE_INVALIDATED);
    _result.persistentRestored = false;
    if (_result.reset == ResetKind::HARD) { _initialized = false; }
  }
  if (_wakeWorking || _operation.kind == OperationKind::WOL_CONFIGURE || _operation.kind == OperationKind::WOL_ACKNOWLEDGE) {
    _wake.lastStatus = status;
    if (!status.ok()) { _wake.trust = ConfigurationTrust::DIRTY; _wake.observedStale = true; }
  }
  if (_pinsWorking && !status.ok()) {
    _pins.lastStatus = status; _pins.trust = ConfigurationTrust::DIRTY; _pins.observedStale = true;
  }
  if (_interfaceWorking && !status.ok()) {
    _interface.lastStatus = status; _interface.trust = ConfigurationTrust::DIRTY; _interface.observedStale = true;
  }
  if (_qualityWorking && !status.ok()) {
    _quality.lastStatus = status; _quality.trust = ConfigurationTrust::DIRTY; _quality.observedStale = true; _quality.fldMaximumApplicable = false;
  }
  if (_analogWorking && !status.ok()) {
    _analog.lastStatus = status; _analog.trust = ConfigurationTrust::DIRTY; _analog.observedStale = true;
  }
  if (_operation.kind == OperationKind::COMPLIANCE_START || _operation.kind == OperationKind::COMPLIANCE_STOP ||
      _operation.kind == OperationKind::COLLISION_START || _operation.kind == OperationKind::COLLISION_STOP ||
      _operation.kind == OperationKind::CALIBRATION_RECOVERY) {
    _electrical.lastStatus = status;
    if (!status.ok()) { _electrical.controlsVerified = false; }
  }
  _result.analog = _analog;
  _result.quality = _quality;
  _result.interfaceState = _interface;
  if (_eeeWorking || _operation.kind == OperationKind::EEE_CONFIGURE) {
    _eee.lastStatus = status;
    if (!status.ok()) { _eee.trust = ConfigurationTrust::DIRTY; _eee.stale = true; _eee.negotiatedValid = false; }
  }
  _result.eee = _eee;
  if (_powerWorking) {
    _power.lastStatus = status;
    if (!status.ok()) { _power.trust = ConfigurationTrust::DIRTY; _power.observedStale = true; }
  }
  _result.power = _power;
  if (_interruptWorking) {
    _interrupts.lastStatus = status;
    if (!status.ok() && _operation.kind != OperationKind::INTERRUPT_TEST_START && _operation.kind != OperationKind::INTERRUPT_TEST_STOP) {
      _interrupts.trust = ConfigurationTrust::DIRTY; _interrupts.observedStale = true;
    }
  }
  // Fold shared route dependencies only after every failed owner is invalidated.
  if (_sfdWorking && !status.ok()) { _sfd.trust = ConfigurationTrust::DIRTY; }
  _sfdWorking = false;
  _result.wake = wakeSnapshot();
  _result.wakeFilter = _p22Wake;
  _result.pins = pinsSnapshot();
  _result.interrupts = interruptSnapshot();
  if (_cableWorking && (_cableStep == CableStep::POLICY_WRITE || _cableStep == CableStep::POLICY_VERIFY ||
      _operation.kind == OperationKind::CABLE_AUTORUN_CONFIGURE)) {
    _autorun.lastStatus = status;
    if (!status.ok()) { _autorun.trust = ConfigurationTrust::DIRTY; _autorun.observedStale = true; }
  }
  _result.cableAutorun = _autorun;
  // A partial verification keeps its mismatch evidence separately. The error
  // that interrupts the pass remains the terminal outcome, including its detail.
  _result.functionalMode = _functionalMode;
  _operation.state = OperationState::RESULT_PENDING;
  _operation.phase = OperationPhase::COMPLETE;
  _operation.nextPollValid = false;
  if (_result.persistentRestored && (_p22BreakOpaque || _bistOpaqueGainPossible)) {
    _result.persistentRestored=false; _operation.cleanupOwed=true; _initialized=false;
    _settings.trust=ConfigurationTrust::DIRTY;
    if (status.ok()) { status=Status::Error(Err::CONFIG_MISMATCH,"Opaque DP83822 recipe requires external restoration evidence"); }
  }
  _operation.status = status;
  if (finishingAlcd && status.ok() && _result.persistentRestored) {
    // Keep the command session available to stopCableTest until every owned
    // control passes the terminal checks above.
    _p22Cable.fresh = true;
    _cable.result.stale = false;
    _cable.result.complete = true;
    _operation.temporaryMayBeActive = false;
  }
  if (_result.persistentRestored && _operation.kind != OperationKind::VERIFY) {
    // Readiness includes every owned restoration tail, not just VOD/link proof.
    if (status.ok()) { _initialized = true; }
    _operation.cleanupOwed = false;
    _cleanupOwner = OperationKind::NONE;
    if (_operation.kind == OperationKind::LOOPBACK_STOP || _operation.kind == OperationKind::BIST_STOP || _operation.kind == OperationKind::CABLE_STOP ||
        (_operation.kind == OperationKind::INITIALIZE && _result.reset == ResetKind::HARD)) {
      _operation.temporaryMayBeActive = false;
      _lpiSession = _lpiForceOwned = false; _lpi.forcedLpi = ForcedLpi::OFF;
      _interruptTestSession = false;
      _electrical.complianceSession = _electrical.collisionSession = false;
      _electrical.temporaryMayBeActive = false; _electrical.controlsVerified = false;
      _loopSession = false;
      _bistSession = _bistCapturePending = false;
      _cableSession = _cableCurrent = false;
      _bist.active = false;
      _bist.stale = true;
      _loopback.controlsVerified = false;
      if (_operation.kind == OperationKind::LOOPBACK_STOP || _result.loopback.speed != LinkSpeed::UNKNOWN) {
        _result.loopback.stopped = true;
      }
    }
    if (_operation.kind == OperationKind::INTERRUPT_TEST_STOP) {
      _operation.temporaryMayBeActive = false;
      _interruptTestSession = false;
    }
  } else if ((!status.ok() || _operation.kind != OperationKind::FIBER_REFRESH) &&
             (_result.mutationCompleted || _result.mutationPossible)) {
    _operation.cleanupOwed = true;
    _cleanupOwner = _loopSession ? OperationKind::LOOPBACK_START : _operation.kind;
  }
  if (_configuring || _operation.kind == OperationKind::CONFIGURE || _operation.kind == OperationKind::VERIFY) {
    _settings.lastVerificationStatus = status;
    if (!status.ok()) {
      _settings.trust = ConfigurationTrust::DIRTY;
      if (!freshObservation) { _settings.observedStale = true; }
    }
  }
  _configuring = false;
  _pinsWorking = false; _interfaceWorking = false; _qualityWorking = false; _analogWorking = false; _electricalWorking = false;
  _wakeWorking = false;
  _loopWorking = false;
  // An effect-free start leaves no saved fields to budget for a later HARD.
  if (_startingLoopback() && !_operation.cleanupOwed && !_operation.temporaryMayBeActive) {
    _loopSession = _loopRestoreTail = false;
    _bistSession = _bistRestoreTail = false;
  }
  if (!_operation.temporaryMayBeActive) {
    if (_operation.kind == OperationKind::COMPLIANCE_START) { _electrical.complianceSession = false; }
    if (_operation.kind == OperationKind::COLLISION_START) { _electrical.collisionSession = false; }
  }
  if (_operation.kind == OperationKind::BIST_ACQUIRE) {
    _bist.measurement = _result.bist;
    _bist.stale = !status.ok();
  }
  if (!status.ok() && _bistSession) { _bist.stale = true; }
  if (_cableSession || _operation.kind == OperationKind::CABLE_START ||
      _operation.kind == OperationKind::CABLE_ACQUIRE || _operation.kind == OperationKind::CABLE_STOP || _cableWorking) {
    if (!status.ok()) {
      _cable.result.stale = true;
      if (_operation.temporaryMayBeActive) { _settings.trust = ConfigurationTrust::DIRTY; _settings.observedStale = true; }
    }
    _result.cable = _cable.result;
  }
  if (_operation.kind == OperationKind::CABLE_START && !_operation.temporaryMayBeActive) {
    _cableSession = _cableRestoreTail = false;
  }
  _eeeWorking = false;
  _powerWorking = false;
  _interruptWorking = false;
  _cableWorking = false;
  _bistWorking = false;
  if (!status.ok() && _loopSession) {
    _loopback.controlsVerified = false;
    _settings.trust = ConfigurationTrust::DIRTY;
    _settings.observedStale = true;
  }
  _result.electrical = electricalSnapshot();
  _result.status = status;
  _result.cleanupOwed = _operation.cleanupOwed;
  _result.temporaryMayBeActive = _operation.temporaryMayBeActive;
  _result.clockInvalid = _transport.clockInvalid;
  return status;
}

void DP8382x::_setInitStep(InitStep step) noexcept {
  if (step == InitStep::APPLY) { _stoppablePending = false; }
  if (step == InitStep::SOR1 || step == InitStep::RESOR1) {
    // Start a fresh live capture. The operation retains each historical word
    // until a completed read replaces it, even if recapture is interrupted.
    _straps = {};
  }
  // Select the wired medium before replaying PCS, EEE or power on a relatched F grade.
  if (step == InitStep::APPLY && isDp83822(_config.variant) && _dp83822Medium.medium() != _config.medium &&
      _dp83822BootMedium() != _config.medium && _dp83822BoardStatus(true).ok()) {
    step = InitStep::SELECT_MEDIUM;
  }
  if (step == InitStep::APPLY && _result.reset == ResetKind::HARD && _result.commandAccepted &&
      _functionalMode.desired != FunctionalMode::RETAIN && _beginFunctionalModePass()) { return; }
  if ((_config.variant == Variant::DP83825I || isDp83822(_config.variant)) && _beginPcsPass(step)) { return; }
  if (step == InitStep::COMMAND && _eeeRecipePending && !_eeeCapabilityChecked) {
    _setEeeStep(EeeStep::CAPABILITY); return;
  }
  if (step == InitStep::APPLY && _eeeRecipePending && _result.commandAccepted) {
    _eeeRow = 1; _setEeeStep(EeeStep::RECIPE); return;
  }
  _eeeWorking = false; _wakeWorking = false; _pinsWorking = false; _interfaceWorking = false; _qualityWorking = false; _analogWorking = false; _electricalWorking = false;
  // PLL may be retained by PCS. Restore its control before that reset (or
  // a no-reset replay), while IEEE down still permits the PHYSCR 15 change.
  // HARD reloads it directly; VERIFY never writes.
  if ((step == InitStep::COMMAND || step == InitStep::APPLY) &&
      !_result.commandAccepted && !_powerPreparingReset && !_powerPreparationDone && _power.desiredValid &&
      _result.reset != ResetKind::HARD && _operation.kind != OperationKind::VERIFY) {
    _powerPreparingReset = true; _powerVerifyOnly = false;
    _setPowerStep(PowerStep::READ_BMCR); return;
  }
  if ((step == InitStep::APPLY || step == InitStep::VERIFY) &&
      _part->map != detail::RegisterMap::DP83826 && _part->map != detail::RegisterMap::DP83826A) {
    if (_config.dp83822TransitionAdmitted) { _beginP22Mode(); }
    else { _finishInitSettings(); }
    return;
  }
  _initStep = step;
  _operation.nextPollValid = false;
  switch (step) {
    case InitStep::IDENTIFY: case InitStep::SOR1: case InitStep::SOR2:
    case InitStep::REIDENTIFY: case InitStep::RESOR1: case InitStep::RESOR2:
    case InitStep::COPPER_MEDIUM: case InitStep::RECHECK_MEDIUM:
      _operation.phase = OperationPhase::IDENTIFY; break;
    case InitStep::CHECK_RESET: case InitStep::CHECK_PHYRCR: case InitStep::CHECK_MMD3: _operation.phase = OperationPhase::QUIESCE; break;
    case InitStep::COMMAND: _operation.phase = OperationPhase::COMMAND; break;
    case InitStep::WAIT_EXISTING: case InitStep::WAIT_PHYRCR: case InitStep::WAIT_COMMAND: case InitStep::WAIT_MMD3:
      _operation.phase = OperationPhase::WAIT; break;
    case InitStep::SELECT_MEDIUM: case InitStep::P22_INTERFACE_MODE: case InitStep::APPLY: _operation.phase = OperationPhase::RESTORE; break;
    case InitStep::VERIFY: _operation.phase = OperationPhase::VERIFY; break;
  }
}

// Continue with the common link and feature restoration after any map-specific VOD work.
Status DP8382x::_finishInitSettings() noexcept {
  if (isDp83822(_config.variant)) {
    const auto board = _dp83822BoardStatus();
    if (!board.ok()) { return _finishOperation(board); }
  }
  if (_result.mismatch.valid && _operation.kind != OperationKind::VERIFY) {
    return _finishOperation(Status::Error(Err::CONFIG_MISMATCH, "VOD_CFG3 verification failed"));
  }
  _identity = _result.identity;
  if (isDp83822(_config.variant) && _operation.kind==OperationKind::COMPLIANCE_START) {
    const auto mode=_electrical.compliance.mode;
    _setElectricalStep(mode==ComplianceMode::CABLE_BREAK || mode==ComplianceMode::CABLE_BREAK_EEE_OFF ?
                       ElectricalStep::P22_BREAK_LINK : ElectricalStep::P22_MODE);
    return _operation.status;
  }
  if (_settings.desiredValid || _operation.kind == OperationKind::COMPLIANCE_START) {
    _beginConfiguration(false);
    return _operation.status;
  }
  if (_result.mismatch.valid) {
    return _finishOperation(Status::Error(Err::CONFIG_MISMATCH, "VOD_CFG3 verification failed"));
  }
  _result.persistentRestored = true;
  if (_operation.kind != OperationKind::VERIFY) { _initialized = true; }
  return _finishOperation(Status::Ok());
}

Status DP8382x::_waitOperation() noexcept {
  // The latest post-callback raw sample plus lag bounds physical completion.
  const uint64_t upper = _lastTimeUs + _config.transport.bounds.clockLagUs;
  if (_operationBudget.pollIntervalUs > std::numeric_limits<uint64_t>::max() - upper) {
    return _finishOperation(timeout(TimeoutDetail::BOUND_ADMISSION));
  }
  _operation.nextPollAtUs = upper + _operationBudget.pollIntervalUs;
  if (_quietPending && _operation.busQuietValid &&
      _operation.nextPollAtUs < _operation.busQuietUntilUs) {
    _operation.nextPollAtUs = _operation.busQuietUntilUs;
  }
  _operation.nextPollValid = true;
  return _operation.status;
}

uint32_t DP8382x::_commandWaitUs() const noexcept {
  const auto interval = _operationBudget.pollIntervalUs;
  const auto silenceUs = _config.hardResetQuietUs();
  return _result.reset == ResetKind::HARD && interval < silenceUs ? silenceUs : interval;
}

// Reserve the selected pass before its first consuming preflight read.
// Re-evaluate at the terminal callback boundary after any scheduling delay.
Status DP8382x::_admitProfilePass(const IoBudget& budget, uint64_t upper) const noexcept {
  if (!isA(_config.variant) && _config.variant != Variant::DP83825I && !isDp83822(_config.variant)) { return Status::Ok(); }
  if (_sfdWorking) { return _admitSfd(budget,upper); }
  if (_operation.kind == OperationKind::FIBER_REFRESH) { return _admitFiberRefresh(budget, upper); }
  uint32_t frames = 0, callbacks = 0;
  if (_initStep == InitStep::P22_INTERFACE_MODE && !_configuring && !_featureProcedureActive()) {
    return _admitP22Mode(_p22ModeStep, budget, upper);
  }
  const bool selecting = !_configuring && !_featureProcedureActive() && _initStep == InitStep::SELECT_MEDIUM;
  if (_config.medium == Medium::FIBER && (selecting || (_configuring &&
      (_configStep == ConfigStep::READ_BMCR || _configStep == ConfigStep::FIBER_APPLY || _configStep == ConfigStep::APPLY_BMCR)))) {
    frames = 4; callbacks = 3; // BMCR RMW, CR2 readback and final BMCR readback.
    if (selecting || _configStep == ConfigStep::READ_BMCR) { frames += 2; callbacks += 2; }
    if (selecting) { frames += 3; ++callbacks; }
    for (uint8_t row = 0; row < 3; ++row) {
      if (!detail::fiberRow(_settings.desired.fiber, row).mask) { continue; }
      frames += 4; ++callbacks;
      if (selecting || _configStep == ConfigStep::READ_BMCR || (_configStep == ConfigStep::FIBER_APPLY && row >= _fiberRow)) {
        frames += 5; ++callbacks;
      }
    }
  } else if (selecting && _config.medium == Medium::COPPER) {
    // CR2 selection and minimum complete copper profile. AN has one more
    // preflight word, one RMW and one verification word than forced mode.
    const bool an = _settings.desired.mode == LinkMode::AUTONEGOTIATED;
    frames = 3U + (an ? 24U : 20U);
    callbacks = 1U + (an ? 18U : 15U);
  } else if (_qualityWorking && _qualityStep == QualityStep::PREFLIGHT) {
    _qualityPassCost(_qualityVerifyOnly, frames, callbacks);
  } else if (_interfaceWorking && _interfaceResult.transactions == 0U) {
    _interfacePassCost(_interfaceVerifyOnly, frames, callbacks);
  } else if (_pinsWorking && _pinResult.transactions == 0U) {
    _pinPassCost(_pinsVerifyOnly, frames, callbacks);
  } else if (_wakeWorking) {
    _wakePassCost(_wakeVerifyOnly, frames, callbacks);
  } else if (_interruptWorking) {
    _interruptPassCost(_interruptVerifyOnly, frames, callbacks);
  }
  if (frames == 0U) { return Status::Ok(); }
  if (selecting) {
    _addOwnedReplayCost(frames, callbacks);
    if (_eee.rxClock != PcsRxClock::RETAIN && !_pcsClockChecked) { frames += 9; callbacks += 2; }
    if (_eee.desiredValid) {
      // Each owned word needs a masked write, readback and final post-link verification.
      const unsigned groups = _eee.desired.txErPinOwned ? 4U : 2U;
      frames += 13U * groups; callbacks += 3U * groups;
      if (_eee.desired.enabled) { frames += 4; ++callbacks; }
      if (_eee.desired.txErPinOwned) {
        frames += 4; ++callbacks; // PTPPSEL preflight.
        if (_eee.desired.txErPin == Dp83822TxErPin::INT_PWRDN) { ++frames; ++callbacks; }
        if (_eee.desired.txErPin == Dp83822TxErPin::COL) { frames += 5; callbacks += 2; }
      }
    }
  }
  if (budget.maxFrames < frames) { return timeout(TimeoutDetail::FRAME_BUDGET); }
  const auto& bounds = _config.transport.bounds;
  const bool replaySfd = selecting && _sfd.desiredValid;
  const uint64_t cost = uint64_t{frames} * bounds.frameUs + uint64_t{callbacks} * bounds.fixedUs +
      (replaySfd ? _commandWaitUs() + uint64_t{2} * callbacks * bounds.clockLagUs : 0U);
  if (upper >= budget.deadlineUs || cost >= budget.deadlineUs - upper) {
    return timeout(TimeoutDetail::BOUND_ADMISSION);
  }
  if (selecting && _config.dp83822TransitionAdmitted) {
    // The interface transition occurs between the CR2 update and link replay.
    // Give it only the allowance left after reserving both.
    return _admitP22Mode(P22ModeStep::READ_MODE, {budget.deadlineUs - cost, budget.maxFrames - frames}, upper);
  }
  return Status::Ok();
}

Status DP8382x::_admitResetStep(const IoBudget& budget, uint64_t raw) const noexcept {
  // Each reset needs its command, the scheduled wait and a first status read.
  // Calibration sends the CDCR clear and HARD command in one callback.
  if (!_configuring && ((!_featureProcedureActive() && _initStep == InitStep::COMMAND) ||
      (_loopWorking && _loopStep == LoopStep::RESTART))) {
    // Feature procedures also enter this shared reset path. Only an attempted
    // calibration clear with retained HARD debt permits a standalone HARD here.
    if (_result.reset == ResetKind::HARD && _config.variant != Variant::DP83825I &&
        _cableCalibration && !_electrical.hardResetOwed) {
      return configError(ConfigDetail::SOURCE_GATE);
    }
    const uint8_t frames = _result.reset == ResetKind::EEE_PCS ? 4 : 1;
    const auto status = admitReset(budget, _config.transport.bounds, raw, _commandWaitUs(), frames, frames);
    if (!status.ok()) { return status; }
  }
  if (_electricalWorking && _electricalStep == ElectricalStep::CAL_PAIR) {
    return admitReset(budget, _config.transport.bounds, raw, _commandWaitUs(), 2);
  }
  return Status::Ok();
}

void DP8382x::_addOwnedReplayCost(uint32_t& frames, uint32_t& callbacks) const noexcept {
  const auto addPass = [&](bool owned, auto cost) {
    if (owned) {
      uint32_t passFrames = 0, passCallbacks = 0;
      (this->*cost)(false, passFrames, passCallbacks);
      frames += passFrames;
      callbacks += passCallbacks;
    }
  };
  addPass(_interface.desiredValid, &DP8382x::_interfacePassCost);
  addPass(_quality.desiredValid, &DP8382x::_qualityPassCost);
  addPass(_pins.desiredValid, &DP8382x::_pinPassCost);
  addPass(_wake.desiredValid, &DP8382x::_wakePassCost);
  if (_sfd.desiredValid) {
    uint32_t sfdFrames, sfdCalls;
    _sfdPassCost(sfdFrames, sfdCalls);
    frames += sfdFrames;
    callbacks += sfdCalls;
  }
  addPass(_interrupts.desiredValid, &DP8382x::_interruptPassCost);
  if (_analog.desiredValid) {
    uint32_t analogFrames = 0, analogCallbacks = 0;
    _analogReplayCost(analogFrames, analogCallbacks);
    frames += analogFrames;
    callbacks += analogCallbacks;
  }
  if (_autorun.desiredValid) { frames += 3U; callbacks += 2U; }
  if (_power.desiredValid) {
    if (isDp83822(_config.variant)) {
      frames += 13U; callbacks += 8U;
      if (_power.desired.deepExit != DeepExitSelection::PRESERVE) { frames += 9U; callbacks += 2U; }
      // An existing disabled PLL may need clearing or a new one may need setting.
      frames += 3U; callbacks += 2U;
    } else if (_config.variant == Variant::DP83825I) {
      frames += 13U; callbacks += 8U;
      if (_power.desired.disablePll) { frames += 3U; callbacks += 2U; }
      if (_power.desired.request == PowerRequest::DEEP_POWER_DOWN) { frames += 9U; callbacks += 2U; }
    } else {
      frames += 9U; callbacks += 7U;
    }
  }
}

Status DP8382x::_admitEeeStep(const IoBudget& budget, uint64_t raw) const noexcept {
  if (_config.variant == Variant::DP83825I || isDp83822(_config.variant)) { return _admitFunctionalMode(budget, raw); }
  if (!_eeeRecipePending) { return Status::Ok(); }
  const bool capability = _eeeWorking && _eeeStep == EeeStep::CAPABILITY;
  const bool command = !_eeeWorking && !_wakeWorking && !_pinsWorking && !_interfaceWorking &&
                       !_qualityWorking && !_analogWorking && !_electricalWorking && _initStep == InitStep::COMMAND;
  if (!capability && !command) { return Status::Ok(); }

  // Include the capability and advertisement reads and the first HARD poll.
  // A uses 25 addressed writes and two direct writes. Original uses 16 and two.
  const bool a = isA(_config.variant);
  uint32_t frames = (a ? 111U : 75U) - (_eeeCapabilityChecked ? 4U : 0U);
  uint32_t callbacks = (a ? 30U : 21U) - (_eeeCapabilityChecked ? 1U : 0U);
  if (a) {
    // HARD re-identification and two SOR reads (10/3), EEE policy write and
    // verification (17/4), VOD (8/2), owned AN (24/18), final EEE proof (8/2).
    // The first successful reset poll is included above. Further hardware
    // polling consumes the remaining aggregate allowance and can time out.
    frames += 67U;
    callbacks += 29U;
    _addOwnedReplayCost(frames, callbacks);
  }
  const auto& bounds = _config.transport.bounds;
  const uint64_t floor = uint64_t{4} * bounds.clockLagUs + uint64_t{frames} * bounds.frameUs +
                         uint64_t{callbacks} * bounds.fixedUs + _commandWaitUs();
  if (budget.maxFrames < frames || raw >= budget.deadlineUs || floor >= budget.deadlineUs - raw) {
    return timeout(TimeoutDetail::BOUND_ADMISSION);
  }
  return Status::Ok();
}

bool DP8382x::_quietAt(uint64_t raw) noexcept {
  if (!_quietPending) { return false; }
  if (!_operation.busQuietValid || raw < _operation.busQuietUntilUs) { return true; }
  _quietPending = false;
  _operation.busQuietValid = false;
  return false;
}

Status DP8382x::_checkQuiet() noexcept {
  if (!_quietPending) { return Status::Ok(); }
  if (_transport.clockInvalid) { return configError(ConfigDetail::CLOCK_CONTRACT); }
  CallGuard guard(_active);
  uint64_t raw = 0, upper = 0;
  const auto status = _sampleTime(raw, upper);
  if (!status.ok()) { return status; }
  return _quietAt(raw) ? busy(BusyDetail::OPERATION_ACTIVE) : Status::Ok();
}

Status DP8382x::_anchorQuiet() noexcept {
  _quietPending = true;
  _operation.busQuietValid = false;
  _operation.busQuietUntilUs = 0;
  if (_transport.clockInvalid) { return configError(ConfigDetail::CLOCK_CONTRACT); }
  const uint64_t upper = _lastTimeUs + _config.transport.bounds.clockLagUs;
  const auto wait = _commandWaitUs();
  if (wait > std::numeric_limits<uint64_t>::max() - upper) {
    // No representable future sample can prove this mandatory interval elapsed.
    _transport.clockInvalid = true;
    return timeout(TimeoutDetail::BOUND_ADMISSION);
  }
  _operation.busQuietUntilUs = upper + wait;
  _operation.busQuietValid = true;
  return Status::Ok();
}

void DP8382x::_invalidateDp83822Board() noexcept {
  _p22Cable.fresh = false;
  if (_sfd.desiredValid) { _sfd.trust = ConfigurationTrust::DIRTY; }
  _initialized = false;
  _invalidateLink();
  _interface.modeValid = false;
  _interface.validMask = 0;
  _interface.observedStale = true;
  if (_interface.desiredValid) { _interface.trust = ConfigurationTrust::DIRTY; }
  _settings.observedStale = true;
  _quality.observedStale = true;
  _interrupts.observedStale = true;
  if (_settings.desiredValid) { _settings.trust = ConfigurationTrust::DIRTY; }
  if (_quality.desiredValid) { _quality.trust = ConfigurationTrust::DIRTY; }
  if (_interrupts.desiredValid) { _interrupts.trust = ConfigurationTrust::DIRTY; }
}

void DP8382x::_invalidateDp83822Pcs() noexcept {
  _p22Cable.fresh = false;
  if (_sfd.desiredValid) { _sfd.trust = ConfigurationTrust::DIRTY; }
  _initialized = false;
  _invalidateLink();
  _markEvidenceDiscontinuous();
  _settings.observedStale = true;
  _settings.bmcrValid = _settings.anarValid = false;
  if (_settings.desiredValid) { _settings.trust = ConfigurationTrust::DIRTY; }
  _evidence.configurationDirty = true;
  _eee.stale = true;
  _eee.negotiatedValid = false;
}

void DP8382x::_invalidateResetEvidence(bool configurationLost) noexcept {
  if (_sfd.desiredValid) { _sfd.trust = ConfigurationTrust::DIRTY; }
  _p22Cable.fresh = false;
  _invalidateLink();
  if (configurationLost || _config.variant == Variant::DP83825I) {
    _straps = {};
    _invalidateEvidence();
    if (_operation.state == OperationState::RUNNING) {
      _result.identity.stale = true;
      _result.straps.stale = true;
      _result.straps.timeValid = false;
    }
  } else {
    _markEvidenceDiscontinuous();
  }
}

Status DP8382x::_yieldOperation(uint64_t raw) noexcept {
  if (_pollTimeValid && raw == _pollTimeUs) { increment(_operation.stalledPolls); }
  else { _operation.stalledPolls = 0; }
  _pollTimeUs = raw;
  _pollTimeValid = true;
  if (_operation.stalledPolls >= _operationBudget.maxStalledPolls) {
    return _finishOperation(timeout(TimeoutDetail::POLL_BUDGET));
  }
  return _operation.status;
}

Status DP8382x::pollOperation(OperationToken token, uint32_t maxFrames) noexcept {
  if (_active || _polling) { return busy(BusyDetail::OPERATION_ACTIVE); }
  const auto valid = _checkToken(token);
  if (!valid.ok()) { return valid; }
  if (_operation.state == OperationState::RESULT_PENDING) { return _operation.status; }
  CallGuard guard(_polling);
  if (_transport.clockInvalid) { return _finishOperation(configError(ConfigDetail::CLOCK_CONTRACT)); }
  uint64_t raw = 0, upper = 0;
  auto status = _sampleTime(raw, upper);
  if (!status.ok()) { return _finishOperation(status); }
  if (raw >= _operation.remaining.deadlineUs) { return _finishOperation(timeout(TimeoutDetail::DEADLINE)); }
  if (_quietAt(raw)) { return _yieldOperation(raw); }
  if (_operation.nextPollValid && raw < _operation.nextPollAtUs) { return _yieldOperation(raw); }
  // A between-poll observation may contradict a verified detector prerequisite.
  if (_qualityWorking && !_qualityVerifyOnly && _result.mismatch.valid) {
    return _finishOperation(_finishQuality(Status::Error(Err::CONFIG_MISMATCH,"Quality evidence mismatch")));
  }
  if (_cableWorking && _cableStep == CableStep::ALCD_START &&
      (_p22Cable.linkLossObserved || _p22Cable.linkHistoryLost)) {
    return _finishOperation(Status::Error(Err::RESULT_NOT_AVAILABLE, "Active link no longer proved before ALCD command"));
  }

  MdioBatch batch;
  if (_sfdWorking) { batch = _sfdBatch(); }
  else if (_operation.kind == OperationKind::FIBER_REFRESH) { batch = _fiberRefreshBatch(); }
  else if (_analogWorking) { batch = _analogBatch(); }
  else if (_electricalWorking) { batch = _electricalBatch(); }
  else if (_qualityWorking) { batch = _qualityBatch(); }
  else if (_interfaceWorking) { batch = _interfaceBatch(); }
  else if (_pinsWorking) { batch = _pinsBatch(); }
  else if (_wakeWorking) { batch = _wakeBatch(); }
  else if (_eeeWorking) { batch = _eeeBatch(); }
  else if (_powerWorking) { batch = _powerBatch(); }
  else if (_interruptWorking) { batch = _interruptBatch(); }
  else if (_cableWorking) { batch = _cableBatch(); }
  else if (_bistWorking) { batch = _bistBatch(); }
  else if (_loopWorking) { batch = _loopbackBatch(); }
  else if (_configuring) { batch = _configurationBatch(); }
  else switch (_initStep) {
    case InitStep::IDENTIFY: case InitStep::REIDENTIFY:
      batch = identityBatch(); break;
    case InitStep::SOR1: case InitStep::RESOR1:
      batch = isDp83822(_config.variant) ? _dp83822StrapBatch() : _mmdBatch(0x0467, FrameKind::READ, 0); break;
    case InitStep::COPPER_MEDIUM: case InitStep::RECHECK_MEDIUM:
      batch = directBatch(cmd::REG_CR2, FrameKind::READ); break;
    case InitStep::SOR2: case InitStep::RESOR2:
      batch = _config.variant == Variant::DP83825I ? directBatch(0x17, FrameKind::READ) :
                                                   _mmdBatch(0x0468, FrameKind::READ, 0);
      break;
    case InitStep::CHECK_RESET: case InitStep::WAIT_EXISTING:
      batch = directBatch(0, FrameKind::READ); break;
    case InitStep::CHECK_PHYRCR: case InitStep::WAIT_PHYRCR:
      batch = directBatch(0x1F, FrameKind::READ); break;
    case InitStep::CHECK_MMD3: case InitStep::WAIT_MMD3:
      batch = _mmdBatch(0, FrameKind::READ, 0, 3); break;
    case InitStep::WAIT_COMMAND:
      batch = _result.reset == ResetKind::EEE_PCS ? _mmdBatch(0,FrameKind::READ,0,3) :
              directBatch(_result.reset == ResetKind::PCS ? 0 : 0x1F, FrameKind::READ); break;
    case InitStep::COMMAND:
      batch = _result.reset == ResetKind::EEE_PCS ? _mmdBatch(0,FrameKind::WRITE,0x8000,3) :
              directBatch(_result.reset == ResetKind::PCS ? 0 : 0x1F, FrameKind::WRITE,
                          _result.reset == ResetKind::RESTART ? 0x4000 : 0x8000); break;
    case InitStep::SELECT_MEDIUM: {
      const uint16_t target = _config.medium == Medium::FIBER ? 0x4000U : 0U;
      batch = directBatch(cmd::REG_CR2, FrameKind::READ);
      batch.frameCount = 3;
      batch.frames[1] = {FrameKind::WRITE, cmd::REG_CR2, target, 0xBFFF, 0, 0x4000,
                         static_cast<uint16_t>(target ^ 0x4000U)};
      batch.frames[2] = batch.frames[0];
      break;
    }
    case InitStep::P22_INTERFACE_MODE: batch = _p22ModeBatch(); break;
    case InitStep::APPLY: batch = _mmdBatch(0x030E, FrameKind::WRITE, 0x4A40); break;
    case InitStep::VERIFY: batch = _mmdBatch(0x030E, FrameKind::READ, 0); break;
  }
  status = admitBudget(_operation.remaining, _config.transport.bounds, batch.frameCount, raw, upper);
  if (!status.ok()) { return _finishOperation(status); }
  if (batch.frameCount > maxFrames) { return _yieldOperation(raw); }
  status = _admitProfilePass(_operation.remaining, upper);
  if (!status.ok()) { return _finishOperation(status); }
  status = _admitResetStep(_operation.remaining, raw);
  if (!status.ok()) { return _finishOperation(status); }
  bool called = false;
  if ((!_configuring && !_featureProcedureActive() && (_initStep == InitStep::IDENTIFY || _initStep == InitStep::REIDENTIFY)) ||
      (_wakeWorking && _wakeStep == WakeStep::IDENTIFY) ||
      (_interruptWorking && _interruptStep == InterruptStep::IDENTIFY) ||
      (_loopWorking && _loopStep == LoopStep::IDENTIFY_STOP) ||
      (_cableWorking && (_cableStep == CableStep::IDENTIFY || _cableStep == CableStep::STOP_IDENTITY))) {
    DeviceIdentity accepted;
    status = _readIdentity(accepted, _operation.remaining, true, &called);
    if (called) { _result.identity = _identity; }
  } else { status = _execute(batch, _operation.remaining, &called, true, _operationTraffic()); }
  _pollTimeUs = _lastTimeUs;
  _pollTimeValid = true;
  if (called) {
    _operation.stalledPolls = 0;
    const auto& receipt = _transport.lastBatch;
    const auto frames = auditFrames(batch, receipt, false, 0, 0);
    _operation.remaining.maxFrames -= frames.attempted;
    bool effect = false;
    for (const auto& frame : receipt.frames) { effect = effect || frame.effectPossible; }
    _result.failingBatch = {_operation.phase, frames.attempted, frames.completed, effect,
                           status, classifyReport(receipt, frames).release, _transport.violation, _transport.late,
                           !_transport.clockInvalid, _transport.clockInvalid ? 0U : _lastTimeUs};
    _result.late = _result.late || _transport.late;
    if (isDp83822(_config.variant) && !_configuring && !_featureProcedureActive() &&
        (_initStep == InitStep::SOR1 || _initStep == InitStep::RESOR1)) {
      _retainDp83822Straps(batch, status);
      _result.straps = _straps;
    } else if (!_configuring && !_featureProcedureActive() && (_initStep == InitStep::SOR1 || _initStep == InitStep::SOR2 ||
         _initStep == InitStep::RESOR1 || _initStep == InitStep::RESOR2) && frames.completed == batch.frameCount) {
      if (_initStep == InitStep::SOR1 || _initStep == InitStep::RESOR1) {
        _result.straps.sor1 = receipt.frames[3].value;
        _result.straps.sor1Valid = true;
        _straps.sor1 = _result.straps.sor1;
        _straps.sor1Valid = true;
      } else if (_config.variant == Variant::DP83825I) {
        _result.straps.rcsr = _straps.rcsr = receipt.frames[0].value;
        _result.straps.rcsrValid = _straps.rcsrValid = true;
      } else {
        _result.straps.sor2 = receipt.frames[3].value;
        _result.straps.sor2Valid = true;
        _straps.sor2 = _result.straps.sor2;
        _straps.sor2Valid = true;
      }
      _result.straps.stale = true;
      _result.straps.timeValid = false;
      if (_config.variant == Variant::DP83825I && !_result.mismatch.valid) {
        // A returned word can disprove the role before the next read or release fails.
        _result.mismatch = _clockRoleMismatch();
      }
    }
    if (!_configuring && !_featureProcedureActive() &&
        (_initStep == InitStep::COPPER_MEDIUM || _initStep == InitStep::RECHECK_MEDIUM) &&
        _dp83822Medium.valid && _dp83822Medium.medium() != _config.medium &&
        (!_allowDp83822BootMedium() || _dp83822Medium.medium() != _dp83822BootMedium())) {
      _result.mismatch = {true, false, 0, cmd::REG_CR2, 0x4000, static_cast<uint16_t>(_config.medium == Medium::FIBER ? 0x4000 : 0), _dp83822Medium.cr2};
    }
    if (_configuring || (!_featureProcedureActive() && _initStep == InitStep::SELECT_MEDIUM)) {
      for (uint8_t i = 0; i < batch.frameCount; ++i) {
        if (batch.frames[i].kind != FrameKind::WRITE ||
            ((_configStep == ConfigStep::FIBER_APPLY || _configStep == ConfigStep::FIBER_VERIFY) &&
             _configuring && i < 4U)) { continue; }
        const auto& target = receipt.frames[i];
        const bool uncertain = _transport.violation != TransportViolation::NONE;
        if (_startingLoopback() &&
            (uncertain || target.attempted || target.effectPossible || target.completed || target.valueValid)) {
          _operation.temporaryMayBeActive = true;
          _operation.cleanupOwed = true;
          _cleanupOwner = OperationKind::LOOPBACK_START;
        }
        _result.mutationAttempted = _result.mutationAttempted || target.attempted;
        _result.mutationCompleted = _result.mutationCompleted || frames.completed > i;
        _result.mutationPossible = _result.mutationPossible || uncertain || target.effectPossible || target.completed || target.valueValid;
        if (uncertain) {
          _settings.trust = ConfigurationTrust::DIRTY;
          _settings.observedStale = true;
        }
        _result.failingBatch.effectPossible = _result.failingBatch.effectPossible || uncertain;
      }
    } else if (!_featureProcedureActive() && (_initStep == InitStep::COMMAND || _initStep == InitStep::APPLY)) {
      const auto index = static_cast<uint8_t>(batch.frameCount - 1U);
      const auto& target = receipt.frames[index];
      // A contradictory callback cannot prove that an omitted target was never
      // attempted. Keep valid zero-attempt denials effect-free, but quarantine
      // alone cannot protect other PHYs from an unreported hard-reset write.
      const bool uncertain = _transport.violation != TransportViolation::NONE;
      _result.mutationAttempted = _result.mutationAttempted || target.attempted;
      _result.mutationCompleted = _result.mutationCompleted || frames.completed > index;
      _result.mutationPossible = _result.mutationPossible || uncertain || target.effectPossible || target.completed || target.valueValid;
      _result.failingBatch.effectPossible = _result.failingBatch.effectPossible || uncertain;
      if (_initStep == InitStep::APPLY && uncertain) { _invalidateEvidence(); }
      if (_initStep == InitStep::COMMAND) {
        _result.commandAccepted = frames.completed > index;
        if (uncertain || target.attempted || target.effectPossible || target.completed || target.valueValid) {
          // 3:0000[15] clears IEEE PCS, MMD3 and MMD7; preserve the
          // independently established vendor table and its opaque EEE prefix.
          if (isDp83822(_config.variant) && (_operation.kind==OperationKind::COMPLIANCE_START ||
              _operation.kind==OperationKind::BIST_START)) {
            // HARD can discard saved settings before the first stimulus write.
            // Keep its restoration debt separate from temporary activity.
            if (_result.mutationPossible) {
              _operation.cleanupOwed = true;
              _cleanupOwner = _operation.kind;
            }
          }
          const auto mode = _functionalMode;
          const bool opaque = _eeeOpaqueValid;
          if (isDp83822(_config.variant) && _result.reset != ResetKind::HARD) {
            if (_result.reset == ResetKind::RESTART) {
              _initialized = false;
              _invalidateLink();
              _markEvidenceDiscontinuous();
            } else { _invalidateDp83822Pcs(); }
          } else { _invalidateResetEvidence(_result.reset != ResetKind::RESTART); }
          if (_result.reset == ResetKind::EEE_PCS) {
            _functionalMode = mode; _eeeOpaqueValid = opaque;
          }
          if (_result.reset == ResetKind::HARD) {
            const auto anchored = _anchorQuiet();
            if (status.ok()) { status = anchored; }
          }
        }
      }
    }
  }
  if (_sfdWorking) { return _advanceSfd(status,called,batch); }
  if (_operation.kind == OperationKind::FIBER_REFRESH) { return _advanceFiberRefresh(status, called); }
  _retainElectricalEffects(batch, called);
  if (_electricalWorking && _electricalStep == ElectricalStep::CAL_PAIR && called) {
    _result.commandAccepted = _result.failingBatch.completedFrames > 1U;
    const auto& target = _transport.lastBatch.frames[1];
    if (_transport.violation != TransportViolation::NONE || target.attempted || target.completed || target.effectPossible || target.valueValid) {
      _invalidateResetEvidence(true);
      const auto anchored = _anchorQuiet();
      if (status.ok()) { status = anchored; }
    }
  }
  if (_electricalWorking) { return _advanceElectrical(status, called); }
  if (_analogWorking) {
    status = _advanceAnalog(status, called, batch);
    if (status.inProgress()) { return _operation.status; }
    // A completed analog pass must not remain the selected dispatcher when
    // shared restoration advances to pins, wake, interrupts or power.
    if (status.ok()) { _analogWorking = false; }
    _result.persistentRestored = status.ok();
    return _finishOperation(status);
  }
  if (_qualityWorking) {
    status = _advanceQuality(status, called, batch);
    if (status.inProgress()) { return _operation.status; }
    _result.persistentRestored = status.ok();
    return _finishOperation(status);
  }
  if (_interfaceWorking) {
    status = _advanceInterface(status, called, batch);
    _result.mutationAttempted |= _interfaceResult.mutationAttempted;
    _result.mutationCompleted |= _interfaceResult.mutationCompleted;
    _result.mutationPossible |= _interfaceResult.mutationPossible;
    if (!_result.mismatch.valid && _interfaceResult.mismatch.valid) { _result.mismatch = _interfaceResult.mismatch; }
    if (status.inProgress()) { return _operation.status; }
    _result.persistentRestored = status.ok();
    return _finishOperation(status);
  }
  if (_pinsWorking) {
    if (called && batch.frames[batch.frameCount - 1U].kind == FrameKind::WRITE &&
        auditFrames(batch, _transport.lastBatch, false, 0, 0).completed == batch.frameCount) {
      _result.mutationCompleted = true;
    }
    status = _advancePins(status, called, batch);
    _result.mutationAttempted = _result.mutationAttempted || _pinResult.mutationAttempted;
    _result.mutationPossible = _result.mutationPossible || _pinResult.mutationPossible;
    if (!_result.mismatch.valid && _pinResult.mismatch.valid) { _result.mismatch = _pinResult.mismatch; }
    if (status.inProgress()) { return _operation.status; }
    _result.persistentRestored = status.ok();
    return _finishOperation(status);
  }
  if (_wakeWorking) { return _advanceWake(status, called, batch); }
  if (_eeeWorking) { return _advanceEee(status, called, batch); }
  if (_powerWorking) { return _advancePower(status, called, batch); }
  if (_interruptWorking) { return _advanceInterrupt(status, called, batch); }
  if (_cableWorking) { return _advanceCable(status, called, batch); }
  if (_bistWorking) { return _advanceBist(status, called, batch); }
  if (_loopWorking) { return _advanceLoopback(status, called, batch); }
  if (_configuring) { return _advanceConfiguration(status, called, batch); }
  // Keep independently returned mandatory-state evidence before a release,
  // deadline or later read can interrupt the verification pass.
  if (_initStep == InitStep::VERIFY && called && _result.failingBatch.completedFrames == 4U) {
    const uint16_t vod = _transport.lastBatch.frames[3].value;
    _settings.rawVod = vod;
    _settings.vodValid = true;
    const uint16_t expected = _operation.kind == OperationKind::VERIFY && _analog.desiredValid &&
        _analog.desired.terminationOwned ? _analogVod3() : uint16_t{0x4A40};
    if ((vod & 0xFFC0U) != expected) {
      if (!_result.mismatch.valid) { _result.mismatch = {true, true, 31, 0x030E, 0xFFC0, expected, vod}; }
      _vodProof = VodProof::NONE;
      _settings.trust = ConfigurationTrust::DIRTY;
      _settings.observedStale = true;
      _initialized = false;
      _invalidateLink();
    } else if (status.ok()) {
      _provedVod = expected;
      _vodProof = VodProof::VERIFIED;
    }
  }
  if (!status.ok() && _initStep != InitStep::P22_INTERFACE_MODE) { return _finishOperation(status); }
  const uint16_t value = _transport.lastBatch.frames[batch.frameCount - 1U].value;
  switch (_initStep) {
    case InitStep::IDENTIFY:
      if (_operation.kind == OperationKind::VERIFY && !_initialized) {
        // A newly accepted mode is real identity evidence, but cannot validate
        // the initialization context of the previously observed mode.
        return _finishOperation(configError(ConfigDetail::DEVICE_INVALIDATED));
      }
      _setInitStep(_operation.kind == OperationKind::VERIFY && _part->hasOperatingMode ?
                   InitStep::VERIFY : InitStep::SOR1);
      break;
    case InitStep::REIDENTIFY:
      if ((_operation.kind == OperationKind::COMPLIANCE_STOP || _operation.kind == OperationKind::CALIBRATION_RECOVERY) &&
          _result.commandAccepted && _result.protocolComplete) {
        return _finishElectricalReset();
      }
      _setInitStep(InitStep::RESOR1); break;
    case InitStep::COPPER_MEDIUM: case InitStep::RECHECK_MEDIUM: {
      const bool initialize = _operation.kind == OperationKind::INITIALIZE ||
          (_result.reset == ResetKind::HARD && _operation.kind != OperationKind::VERIFY);
      if (initialize && _initStep == InitStep::RECHECK_MEDIUM && _result.commandAccepted &&
          _result.reset == ResetKind::HARD && _dp83822Medium.medium() != _dp83822BootMedium()) {
        _invalidateDp83822Board();
        return _finishOperation(Status::Error(Err::CONFIG_MISMATCH, "HARD did not relatch the declared boot medium"));
      }
      const auto board = _dp83822BoardStatus(initialize);
      if (!board.ok()) { _invalidateDp83822Board(); return _finishOperation(board); }
      // VERIFY only compares. Both electrical resets finish before PCS replay.
      if (_stoppablePending && _operation.kind != OperationKind::VERIFY &&
          _operation.kind != OperationKind::COMPLIANCE_STOP && _operation.kind != OperationKind::CALIBRATION_RECOVERY) {
        const auto role = _rmiiClockRole();
        if (role == RmiiClock::UNSPECIFIED || (role == RmiiClock::LEADER_25MHZ && !_config.clockLossApproved)) {
          _eee.rxClock = _priorRxClock;
          _stoppablePending = false;
          return _finishOperation(Status::Error(Err::INVALID_CONFIG,
              "Stoppable RX requires a known RMII role and board approval on a leader",
              static_cast<int32_t>(ConfigDetail::SOURCE_GATE)));
        }
      }
      if (_initStep == InitStep::COPPER_MEDIUM) { _setInitStep(InitStep::CHECK_RESET); }
      else { _setInitStep(_result.commandRequired && !_result.commandAccepted ? InitStep::COMMAND : InitStep::APPLY); }
      break;
    }
    case InitStep::SOR1: case InitStep::RESOR1:
      if (isDp83822(_config.variant)) {
        _setInitStep(_initStep == InitStep::SOR1 ? InitStep::COPPER_MEDIUM : InitStep::RECHECK_MEDIUM); break;
      }
      _setInitStep(_initStep == InitStep::SOR1 ? InitStep::SOR2 : InitStep::RESOR2); break;
    case InitStep::SOR2: case InitStep::RESOR2:
      _result.straps.stale = false;
      _result.straps.timeValid = true;
      _result.straps.observedAtUs = _lastTimeUs + _config.transport.bounds.clockLagUs;
      _straps = _result.straps;
      if (_config.variant == Variant::DP83825I) {
        if (_result.mismatch.valid) {
          _initialized = false;
          return _finishOperation(Status::Error(Err::CONFIG_MISMATCH, "DP83825I clock role disagrees with board"));
        }
        if (_operation.kind == OperationKind::VERIFY) {
          _setInitStep(InitStep::VERIFY);
          break;
        }
      }
      _setInitStep(_initStep == InitStep::SOR2 ? InitStep::CHECK_RESET :
          (_result.commandRequired && !_result.commandAccepted ? InitStep::COMMAND : InitStep::APPLY)); break;
    case InitStep::CHECK_RESET:
      if ((value & 0x8000U) != 0U) {
        if (_operation.kind == OperationKind::VERIFY) { return _finishOperation(configError(ConfigDetail::DEVICE_INVALIDATED)); }
        _setInitStep(InitStep::WAIT_EXISTING);
        return _waitOperation();
      }
      _setInitStep(InitStep::CHECK_PHYRCR); break;
    case InitStep::CHECK_PHYRCR: case InitStep::WAIT_PHYRCR:
      if ((value & 0xC000U) != 0U) {
        if (_operation.kind == OperationKind::VERIFY) { return _finishOperation(configError(ConfigDetail::DEVICE_INVALIDATED)); }
        _setInitStep(InitStep::WAIT_PHYRCR);
        return _waitOperation();
      }
      if (isDp83822(_config.variant)) { _setInitStep(InitStep::CHECK_MMD3); break; }
      [[fallthrough]];
    case InitStep::CHECK_MMD3: case InitStep::WAIT_MMD3:
      if (isDp83822(_config.variant) && (value & 0x8000U)) {
        if (_operation.kind == OperationKind::VERIFY) { return _finishOperation(configError(ConfigDetail::DEVICE_INVALIDATED)); }
        _setInitStep(InitStep::WAIT_MMD3);
        return _waitOperation();
      }
      if (_operation.kind == OperationKind::VERIFY) { _setInitStep(InitStep::VERIFY); break; }
      // An observed reset may change mode/reachability. Accept refreshed identity
      // before issuing even the requested reset; do not write using stale admission.
      _setInitStep(_result.identity.stale ? InitStep::REIDENTIFY :
          (_result.commandRequired ? InitStep::COMMAND : InitStep::APPLY)); break;
    case InitStep::COMMAND:
      _setInitStep(InitStep::WAIT_COMMAND);
      return _waitOperation();
    case InitStep::WAIT_EXISTING:
      if ((value & 0x8000U) != 0U) { return _waitOperation(); }
      _setInitStep(InitStep::CHECK_PHYRCR); break;
    case InitStep::WAIT_COMMAND:
      if (_result.reset == ResetKind::EEE_PCS) { _eee.pcsControl = value; _eee.pcsControlValid = true; }
      if ((value & (_result.reset == ResetKind::PCS || _result.reset == ResetKind::EEE_PCS ? 0x8000U : 0xC000U)) != 0U) {
        return _waitOperation();
      }
      _result.protocolComplete = true;
      if (_result.reset == ResetKind::HARD && _result.commandAccepted) {
        _electrical.hardResetOwed = false; _cableCalibration = false;
        _interface.miiPhaseAction = PhaseAction::NONE;
        if (isDp83822(_config.variant)) {
          _interrupts.selector = InterruptSharedSource::POLARITY;
          _p22RestartUncertain = _p22RestartAccepted = false;
          if (!_p22RecipePending) { _p22MuxValid = false; }
          _p22RecipePending = _p22ModeVerified = false;
          _interface.modeRecipePending = _interface.modeRestartAccepted = _interface.modeRestartUncertain = false;
        }
      }
      if (_electricalRestart) {
        _electricalRestart = false;
        _setElectricalStep(ElectricalStep::STIMULUS_VERIFY);
      } else { _setInitStep(InitStep::REIDENTIFY); }
      break;
    case InitStep::SELECT_MEDIUM: {
      const auto before = _transport.lastBatch.frames[0].value;
      const auto expected = static_cast<uint16_t>((before & 0xBFFFU) | (_config.medium == Medium::FIBER ? 0x4000U : 0U));
      if (value != expected) {
        _dp83822Medium.softwareSelected = false;
        _result.mismatch = {true, false, 0, cmd::REG_CR2, 0xFFFF, expected, value};
        _invalidateDp83822Board();
        return _finishOperation(Status::Error(Err::CONFIG_MISMATCH, "FX selection readback disagrees"));
      }
      _setInitStep(InitStep::APPLY);
      break;
    }
    case InitStep::P22_INTERFACE_MODE: return _advanceP22Mode(status, called, batch);
    case InitStep::APPLY: _setInitStep(InitStep::VERIFY); break;
    case InitStep::VERIFY:
      return _finishInitSettings();
  }
  return _operation.status;
}

Status DP8382x::takeResult(OperationToken token, OperationResult& result, Dp83822WakeSnapshot& filter) noexcept {
  OperationResultOutputs outputs;
  outputs.wakeFilter = &filter;
  return takeResult(token, result, outputs);
}

Status DP8382x::takeResult(OperationToken token, OperationResult& result) noexcept {
  return takeResult(token, result, OperationResultOutputs{});
}

Status DP8382x::takeResult(OperationToken token, OperationResult& result, const OperationResultOutputs& outputs) noexcept {
  if (_active || _polling) { return busy(BusyDetail::OPERATION_ACTIVE); }
  const auto valid = _checkToken(token);
  if (!valid.ok()) { return valid; }
  if (_operation.state != OperationState::RESULT_PENDING) { return Status::Error(Err::RESULT_NOT_AVAILABLE, "Operation running"); }
  result = _result;
  if (outputs.nextPage) { *outputs.nextPage = _result.nextPage; }
  if (outputs.loopback) { *outputs.loopback = _result.loopback; }
  if (outputs.bist) { *outputs.bist = _result.bist; }
  if (outputs.cable) { *outputs.cable = _result.cable; }
  if (outputs.cableAutorun) { *outputs.cableAutorun = _result.cableAutorun; }
  if (outputs.eee) { *outputs.eee = _result.eee; }
  if (outputs.wake) { *outputs.wake = _result.wake; }
  if (outputs.pins) { *outputs.pins = _result.pins; }
  if (outputs.analog) { *outputs.analog = _result.analog; }
  if (outputs.electrical) { *outputs.electrical = _result.electrical; }
  if (outputs.quality) { *outputs.quality = _result.quality; }
  if (outputs.interfaceState) { *outputs.interfaceState = _result.interfaceState; }
  if (outputs.power) { *outputs.power = _result.power; }
  if (outputs.interrupts) { *outputs.interrupts = _result.interrupts; }
  if (outputs.functionalMode) { *outputs.functionalMode = _result.functionalMode; }
  if (outputs.wakeFilter) { *outputs.wakeFilter = _result.wakeFilter; }
  const bool owed = _operation.cleanupOwed;
  const bool temporary = _operation.temporaryMayBeActive;
  const auto quietUntil = _operation.busQuietUntilUs;
  const bool quietValid = _operation.busQuietValid;
  _operation = {};
  _operation.cleanupOwed = owed;
  _operation.temporaryMayBeActive = temporary;
  _operation.busQuietUntilUs = quietUntil;
  _operation.busQuietValid = quietValid;
  return Status::Ok();
}

Status DP8382x::cancel(OperationToken token) noexcept {
  if (_active || _polling) { return busy(BusyDetail::OPERATION_ACTIVE); }
  const auto valid = _checkToken(token);
  if (!valid.ok()) { return valid; }
  if (_operation.state == OperationState::RUNNING) { _finishOperation(Status::Error(Err::CANCELLED, "Owner cancelled")); }
  return Status::Ok();
}

Status DP8382x::abandonCleanup() noexcept {
  if (_active || _polling || _operation.state == OperationState::RUNNING) { return busy(BusyDetail::OPERATION_ACTIVE); }
  if (_operation.cleanupOwed) {
    _operation.cleanupOwed = false;
    _electrical.hardResetOwed = false;
    _invalidateEvidence();
  }
  return Status::Ok();
}

} // namespace DP8382x
