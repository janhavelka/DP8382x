/// @file Dp83822Cable.h
/// @brief DP83822 copper cable measurements and SNLA253 peak interpretation.
#pragma once

#include <array>
#include <cstdint>
#include <DP8382x/Status.h>

namespace DP8382x {
/// @brief SNLA253 capture on a quiesced copper port.
struct Dp83822TdrOptions {
  bool maintenanceAdmitted{false}; ///< Owner quiesced traffic and accepts HARD reset during separate stop.
  bool peerQuiet{false}; ///< Peer is silent/disconnected during measurement, including after the selected drop.
  bool autorun{false}; ///< Arm on an initially active link and wait for the observed link drop.
  bool crossDisable{false}; ///< Disable cross-pair reflection checks in 0170[14].
  bool bypassTd{false}; ///< Skip the transmit pair in 0170[13].
  bool bypassRd{false}; ///< Skip the receive pair in 0170[12].
  uint8_t averaging{0}; ///< Raw 0170[10:8] code 0..6 represents 1..64 cycles.
};

/// @brief Driver-owned historical results from one exact-part command.
struct Dp83822CableSnapshot {
  uint64_t sessionToken{0}; ///< Token of the original start operation.
  bool alcd{false}; ///< True for active-link acquisition, false for SNLA253.
  bool autorun{false}; ///< Hardware auto-run on a witnessed drop was selected.
  bool crossDisable{false}; ///< Cross-pair detection was disabled for this capture.
  bool bypassTd{false}; ///< TD reflections were excluded from this request.
  bool bypassRd{false}; ///< RD reflections were excluded from this request.
  bool linkUpObserved{false}; ///< Initial active copper link was observed.
  bool linkDropObserved{false}; ///< Observed link down following verified arming.
  bool linkLossObserved{false}; ///< After the ALCD baseline, BMSR reported latched link loss or PHYSTS reported link down.
  bool commandPossible{false}; ///< A command or auto-run arm may have taken effect.
  bool commandAccepted{false}; ///< The command or arm data frame completed.
  uint64_t commandAtUs{0}; ///< Upper bound on command completion in controller microseconds.
  bool commandTimeValid{false}; ///< The callback supplied a valid clock sample.
  bool busyObserved{false}; ///< Read busy or a pending TDR after the trigger/drop.
  bool statusValid{false}; ///< Latest CDCR or ALCDRR1 read returned a full word.
  uint16_t statusWord{0}; ///< Latest full CDCR or ALCDRR1 observation.
  uint64_t statusAtUs{0}; ///< Upper completion timestamp for the latest delivered status word.
  bool statusTimeValid{false}; ///< Timestamp uses the same controller clock as commandAtUs.
  std::array<uint16_t,11> words{}; ///< TDR 0180..018A in address order.
  uint16_t validMask{0}; ///< Bit i marks retained words[i], including partial transfers.
  uint16_t pgaWord{0}; ///< ALCD 0215, PGA code in bits 3:0.
  uint16_t fagcWord{0}; ///< ALCD 021D, accumulator in bits 11:0.
  bool pgaValid{false}; ///< PGA word was delivered.
  bool fagcValid{false}; ///< Accumulator word was delivered.
  bool fresh{false}; ///< Successful correlated measurement in the current device epoch.
  bool linkHistoryLost{false}; ///< After the ALCD baseline, a BMSR read may have cleared link-low without returning its value.
};

/// @brief One signed-reflection observation with raw magnitude and SNLA253 location.
struct Dp83822Peak {
  uint8_t location{0}; ///< Raw eight-bit peak location.
  uint8_t amplitude{0}; ///< Seven-bit magnitude with unknown physical scale.
  bool negative{false}; ///< Peak polarity from 018A.
  bool crossValid{false}; ///< Cross-pair detection was enabled during measurement.
  bool crossed{false}; ///< Reflection on the other pair when crossValid is true.
  bool excess{false}; ///< More than five peaks detected on this pair.
  bool estimateValid{false}; ///< Location and magnitude pass the guide's invalid-sample check.
  double metres{0}; ///< Estimated distance to reflection if estimateValid.
};
/// @brief Interpret one peak from a complete, fresh SNLA253 capture.
/// @param[in] capture Snapshot obtained from the exact copper device.
/// @param[in] receivePair True selects RD, false selects TD.
/// @param[in] peak Peak number 1..5 on the selected pair.
/// @param[out] result Assigned on success, including raw peaks with invalid distance.
/// @return INVALID_PARAM for invalid peak, RESULT_NOT_AVAILABLE for unusable capture, otherwise OK.
Status decodeDp83822Peak(const Dp83822CableSnapshot& capture, bool receivePair, uint8_t peak,
                        Dp83822Peak& result) noexcept;
} // namespace DP8382x
