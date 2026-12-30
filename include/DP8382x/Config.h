/// @file Config.h
/// @brief Pure link settings and borrowed terminal MDIO transport values.
#pragma once

#include <array>
#include <cstdint>

#include <DP8382x/Status.h>
#include <DP8382x/Fiber.h>

/// @brief Portable DP8382x configuration and transport values.
namespace DP8382x {

/// @brief Exact declared ordering part; an unknown part is never admitted.
enum class Variant : uint8_t {
  UNKNOWN,  ///< No ordering part has been declared.
  DP83826I, ///< Original industrial grade, declared by the application.
  DP83826E, ///< Original extended temperature grade, shares I identity words.
  DP83826AI, ///< A industrial grade, declared independently of the revision-4 ID.
  DP83826AE, ///< A extended grade, sharing both mode-dependent IDs with AI.
  DP83825I, ///< RMII-only industrial part, SNLS638C table 7-6.
  DP83822I, ///< Industrial copper grade, declared by the board.
  DP83822H, ///< High-temperature copper grade, declared by the board.
  DP83822IF, ///< Industrial copper/fiber grade, sharing the revision-0 ID.
  DP83822HF ///< High-temperature copper/fiber grade, sharing the revision-0 ID.
};

/// @brief Observed PHY identity mode; it is never a software selector.
enum class OperatingMode : uint8_t {
  UNKNOWN, ///< Either valid mode may be accepted when used as a requirement.
  BASIC,   ///< DP83826 basic identity model.
  ENHANCED ///< DP83826 enhanced identity model.
};

/// @brief Application-declared MAC wiring, not an observed strap value.
enum class MacInterface : uint8_t {
  UNKNOWN, ///< Board interface has not been declared.
  MII,     ///< Supported DP83826I/E MAC interface.
  RMII,    ///< Supported DP83826I/E MAC interface.
  RGMII    ///< Representable for validation, absent on DP83826I/E.
};

/// @brief Requested physical medium for this binding.
enum class Medium : uint8_t {
  COPPER, ///< Twisted-pair 10/100 operation.
  FIBER   ///< Forced 100BASE-FX on a board-declared DP83822IF/HF.
};

/// @brief Expected DP83822 medium after strap latch-in. An explicit different row authorizes software selection.
enum class Dp83822BootMedium : uint8_t {
  AS_WIRED, ///< Boot medium must match the requested operating medium.
  COPPER,   ///< Expect copper straps before applying the requested medium.
  FIBER     ///< Expect FX straps before applying the requested medium.
};

/// @brief How the two copper pairs of this board reach the connector.
/// @note This is a layout fact, not an observation. A working link does not prove it.
enum class PortMirror : uint8_t {
  UNSPECIFIED, ///< No fact declared. The CR3 swap controls follow the link profile alone.
  NORMAL,      ///< Pairs are not mirrored. A copper profile must leave both swap controls off.
  MIRRORED     ///< Pairs are mirrored. A copper profile must turn both swap controls on.
};

/// @brief API technology bits, distinct from ANAR wire positions.
constexpr uint8_t LINK_10_HALF = 0x01; ///< API bit for 10 Mbit/s half duplex.
constexpr uint8_t LINK_10_FULL = 0x02; ///< API bit for 10 Mbit/s full duplex.
constexpr uint8_t LINK_100_HALF = 0x04; ///< API bit for 100 Mbit/s half duplex.
constexpr uint8_t LINK_100_FULL = 0x08; ///< API bit for 100 Mbit/s full duplex.
/// @brief Union of all currently defined API technology bits.
constexpr uint8_t LINK_TECHNOLOGY_MASK =
    LINK_10_HALF | LINK_10_FULL | LINK_100_HALF | LINK_100_FULL;

/// @brief API interface bits for a future accepted capability observation.
constexpr uint8_t INTERFACE_MII = 0x01; ///< API bit for MII.
constexpr uint8_t INTERFACE_RMII = 0x02; ///< API bit for RMII.
constexpr uint8_t INTERFACE_RGMII = 0x04; ///< API bit for RGMII, absent on DP83826I/E.

/// @brief RMII reference direction; actual board wiring must agree.
enum class RmiiClock : uint8_t {
  LEADER_25MHZ, ///< 25MHz reference; PHY supplies 50MHz to MAC/peer.
  FOLLOWER_50MHZ, ///< External shared 50MHz reference; no second clock driver.
  UNSPECIFIED ///< No board role declared. Invalid for DP83825I.
};

/// @brief Expected DP83822 power-up or hard-reset interface, SNLS505H table 7-13.
enum class Dp83822BootInterface : uint8_t {
  AS_WIRED, ///< Compare the straps with Config::interface and any declared RMII role.
  MII_25MHZ, ///< MII with a 25 MHz reference at XI.
  RMII_LEADER_25MHZ, ///< RMII with a 25 MHz XI reference and 50 MHz PHY clock output.
  RMII_FOLLOWER_50MHZ, ///< RMII with an external 50 MHz CMOS reference at XI.
  RGMII_25MHZ ///< RGMII with a 25 MHz reference at XI.
};
/// @brief Requested link speed; UNKNOWN is not a valid active forced speed.
enum class LinkSpeed : uint8_t {
  UNKNOWN, ///< Not selected.
  MBPS_10, ///< 10 Mbit/s.
  MBPS_100 ///< 100 Mbit/s.
};

/// @brief Requested duplex; UNKNOWN is not a valid active forced duplex.
enum class Duplex : uint8_t {
  UNKNOWN, ///< Not selected.
  HALF,    ///< Half duplex.
  FULL     ///< Full duplex.
};

/// @brief Persistent link policy, separate from current link observation.
enum class LinkMode : uint8_t {
  AUTONEGOTIATED, ///< Advertise capabilities to the partner.
  FORCED          ///< Apply one explicit 10/100 and half/full setting.
};

/// @brief Requested pair routing, distinct from observed cable routing.
enum class PairSelection : uint8_t {
  AUTOMATIC, ///< Automatic crossover.
  MDI,       ///< Manual MDI routing.
  MDIX       ///< Manual MDIX routing.
};

/// @brief Local AN intent; no transport action occurs when this value is made.
struct Advertisement {
  uint8_t technologyMask{0}; ///< Nonempty LINK_* subset for active AN.
  bool symmetricPause{false}; ///< ANAR symmetric pause request.
  bool asymmetricPause{false}; ///< ANAR asymmetric pause request.
  bool remoteFault{false}; ///< Advertise a local fault on DP83822 ANAR[13].
};

/// @brief Forced link intent; both fields must be known when active.
struct ForcedLinkSettings {
  LinkSpeed speed{LinkSpeed::UNKNOWN}; ///< Requested Mbit/s mode.
  Duplex duplex{Duplex::UNKNOWN};      ///< Requested half/full duplex.
};

/// @brief Pair and crossover intent; never an observation of cable wiring.
struct CrossoverSettings {
  PairSelection pairSelection{PairSelection::AUTOMATIC}; ///< Routing policy.
  bool robust{true};       ///< Required for forced mode on original DP83826I/E.
  bool swapPair{false};    ///< CR3 pair swap. Coupled to polarity on DP83825/26.
  bool swapPolarity{false};///< CR3 polarity swap. Independent on DP83822.
  bool fast{false}; ///< DP83822 fast Auto-MDIX for matched forced 100 Mbit/s peers.
};

/// @brief Persistent desired link settings, not verified hardware state.
struct LinkSettings {
  LinkMode mode{LinkMode::AUTONEGOTIATED}; ///< AN or forced request.
  Advertisement advertisement{};        ///< Active only for AN.
  ForcedLinkSettings forced{};           ///< Active only for forced mode.
  CrossoverSettings crossover{};         ///< Coupled routing intent.
  bool extendedFullDuplex{false};        ///< CR2[5] opt-in; incompatible with forced 10, no partner preflight.
  bool fastAutoNegotiation{false}; ///< Enable DP83822 fast AN with a matched peer.
  uint8_t fastAutoNegotiationCode{0}; ///< DP83822 CR1[3:2] timer code 0..2.
  bool fastParallelDetect{false}; ///< DP83822 CR2[6]. Robust or fast Auto-MDIX can also set this bit.
  bool peerFastModeConfirmed{false}; ///< Application confirms compatible peer settings for requested fast operation.
  FiberSettings fiber{}; ///< Optional owned optical controls, valid only on IF/HF in FX mode.
};

/// @brief Construct the forced 100BASE-FX profile without copper crossover controls.
/// @param[in] duplex Requested HALF or FULL duplex.
/// @return Pure intent for validation and application by the owner.
inline constexpr LinkSettings forcedFiberSettings(Duplex duplex) noexcept {
  LinkSettings settings;
  settings.mode = LinkMode::FORCED;
  settings.forced = {LinkSpeed::MBPS_100, duplex};
  settings.crossover.robust = false;
  return settings;
}

/// @brief Identify an A-generation declaration without probing the PHY.
/// @param[in] variant Application-declared ordering part.
/// @return True for either grade sharing the SNLS783A map.
inline constexpr bool isA(Variant variant) noexcept {
  return variant == Variant::DP83826AI || variant == Variant::DP83826AE;
}

/// @brief Check whether the declared ordering part uses the SNLS505H map.
/// @param[in] variant Application declaration, independent of the observed shared ID.
/// @return True for DP83822I, H, IF or HF.
inline constexpr bool isDp83822(Variant variant) noexcept {
  return variant == Variant::DP83822I || variant == Variant::DP83822H ||
         variant == Variant::DP83822IF || variant == Variant::DP83822HF;
}

/// @brief Check exact supported part membership without I/O or a clock.
/// @param[in] variant Declared ordering part, including possible invalid casts.
/// @return True for an ordering part selectable for portable identity observation.
inline constexpr bool isValidVariant(Variant variant) noexcept {
  return variant == Variant::DP83826I || variant == Variant::DP83826E || isA(variant) ||
         variant == Variant::DP83825I || isDp83822(variant);
}

/// @brief Check Clause 22 PHY-address width without narrowing the input.
/// @param[in] phyAddress Caller value; only 0 through 31 is legal.
/// @return True for a protocol-valid address, not proof of a strapped device.
inline constexpr bool isValidPhyAddress(uint32_t phyAddress) noexcept {
  return phyAddress <= 31U;
}

/// @cond INTERNAL
namespace detail {
/// @brief Check typed link intent without I/O, clock access or mutation.
/// @param[in] settings Desired settings; every enum is checked, including inactive fields.
/// @param[in] dp83822 Allow independent CR3 swap controls.
/// @return OK for pure legal intent, INVALID_PARAM/ENUM_VALUE for invalid enum
/// storage, or INVALID_CONFIG/LINK_COMBINATION for inconsistent fields.
/// @note OK does not establish silicon state or clear later source/board gates.
inline constexpr Status validateLinkIntent(const LinkSettings& settings, bool dp83822) noexcept {
  if ((settings.mode != LinkMode::AUTONEGOTIATED && settings.mode != LinkMode::FORCED) ||
      (settings.forced.speed != LinkSpeed::UNKNOWN &&
       settings.forced.speed != LinkSpeed::MBPS_10 &&
       settings.forced.speed != LinkSpeed::MBPS_100) ||
      (settings.forced.duplex != Duplex::UNKNOWN &&
       settings.forced.duplex != Duplex::HALF &&
       settings.forced.duplex != Duplex::FULL) ||
      (settings.crossover.pairSelection != PairSelection::AUTOMATIC &&
       settings.crossover.pairSelection != PairSelection::MDI &&
       settings.crossover.pairSelection != PairSelection::MDIX)) {
    return Status::Error(Err::INVALID_PARAM, "Invalid link enum",
                         static_cast<int32_t>(ParamDetail::ENUM_VALUE));
  }

  if ((settings.advertisement.technologyMask &
       static_cast<uint8_t>(~LINK_TECHNOLOGY_MASK)) != 0U) {
    return Status::Error(Err::INVALID_CONFIG, "Invalid technology mask",
                         static_cast<int32_t>(ConfigDetail::LINK_COMBINATION));
  }
  if (!dp83822 && (settings.advertisement.remoteFault || settings.crossover.fast ||
      settings.fastAutoNegotiation || settings.fastAutoNegotiationCode || settings.fastParallelDetect ||
      settings.peerFastModeConfirmed)) {
    return Status::Error(Err::INVALID_CONFIG, "Fast options or fault advertisement require DP83822",
                         static_cast<int32_t>(ConfigDetail::LINK_COMBINATION));
  }
  if (!dp83822 && settings.crossover.swapPair != settings.crossover.swapPolarity) {
    return Status::Error(Err::INVALID_CONFIG, "Port mirror requires both CR3 controls",
                         static_cast<int32_t>(ConfigDetail::LINK_COMBINATION));
  }
  if (settings.mode == LinkMode::AUTONEGOTIATED) {
    if (settings.advertisement.technologyMask == 0U || settings.forced.speed != LinkSpeed::UNKNOWN ||
        settings.forced.duplex != Duplex::UNKNOWN) {
      return Status::Error(Err::INVALID_CONFIG, "Invalid AN intent",
                           static_cast<int32_t>(ConfigDetail::LINK_COMBINATION));
    }
    return Status::Ok();
  }
  if (settings.forced.speed == LinkSpeed::UNKNOWN ||
      settings.forced.duplex == Duplex::UNKNOWN ||
      (settings.extendedFullDuplex && settings.forced.speed == LinkSpeed::MBPS_10) ||
      settings.advertisement.technologyMask != 0U ||
      settings.advertisement.symmetricPause ||
      settings.advertisement.asymmetricPause || settings.advertisement.remoteFault) {
    return Status::Error(Err::INVALID_CONFIG, "Invalid forced link combination",
                         static_cast<int32_t>(ConfigDetail::LINK_COMBINATION));
  }
  return Status::Ok();
}

} // namespace detail
/// @endcond

/// @brief Validate common link settings under original-map rules.
/// @param[in] settings Application link intent.
/// @return Local validation status, without I/O.
inline constexpr Status validateLinkSettings(const LinkSettings& settings) noexcept {
  if (settings.fiber.sdPolarityOwned || settings.fiber.sdActiveLow || settings.fiber.faultOwned ||
      settings.fiber.forceLink || settings.fiber.disableFefGeneration || settings.fiber.disableFefDetection ||
      settings.fiber.driveOwned || settings.fiber.driveCode) {
    return Status::Error(Err::INVALID_CONFIG, "Optical fields need a declared FX medium",
                         static_cast<int32_t>(ConfigDetail::LINK_COMBINATION));
  }
  return detail::validateLinkIntent(settings, false);
}

/// @brief Validate link intent including the declared part's forced-mode requirements.
/// @param[in] variant Exact supported ordering part.
/// @param[in] settings Requested settings, evaluated without I/O or mutation.
/// @return Pure validation error, INVALID_CONFIG for unknown part or unsupported combination, or OK.
Status validateLinkSettings(Variant variant, const LinkSettings& settings) noexcept;

/// @brief Validate all fields against the declared medium without calling the transport.
/// @param[in] variant Exact board-declared ordering part.
/// @param[in] medium Intended physical medium.
/// @param[in] settings Complete link intent.
/// @return OK for a legal combination, otherwise a local admission error.
Status validateLinkSettings(Variant variant, Medium medium, const LinkSettings& settings) noexcept;

/// @brief Validate all fields against the declared medium and port mirror without calling the transport.
/// @param[in] variant Exact board-declared ordering part.
/// @param[in] medium Intended physical medium.
/// @param[in] portMirror Board declaration from Config::portMirror.
/// @param[in] settings Complete link intent.
/// @return The error of the overload without a declaration, then INVALID_CONFIG/ENUM_VALUE
/// for an unknown declaration, or INVALID_CONFIG/PORT_MIRROR for a declaration on fiber
/// or swap controls that contradict it.
Status validateLinkSettings(Variant variant, Medium medium, PortMirror portMirror, const LinkSettings& settings) noexcept;

/// @brief Look up the largest strap-selectable address without probing.
/// @param[in] variant Application-declared ordering part.
/// @param[out] maximum Updated on success only. Explicit Clause 22 addresses still span 0..31.
/// @return True for a supported declaration.
bool strapAddressMax(Variant variant, uint8_t& maximum) noexcept;

/// @brief Maximum physical frames in one indivisible terminal batch.
constexpr uint8_t MAX_BATCH_FRAMES = 8;
/// @brief Literal-write sentinel for MdioFrame::readIndex.
constexpr uint8_t NO_READ_INDEX = 0xFF;

/// @brief Clause 22 frame direction; invalid numeric casts are not admitted.
enum class FrameKind : uint8_t {
  READ, ///< One complete 16-bit read.
  WRITE ///< One complete 16-bit write.
};

/// @brief Absolute owner budget in the Transport::nowUs clock domain.
struct IoBudget {
  uint64_t deadlineUs{0}; ///< Exclusive microsecond deadline.
  uint32_t maxFrames{0};  ///< Total allowed physical frames, excluding retries.
};

/// @brief One backend frame description; only the driver may construct a batch.
/// @note READ keeps value/preserveMask at zero and readIndex at NO_READ_INDEX.
/// A literal WRITE keeps preserveMask zero and readIndex at NO_READ_INDEX.
/// A dependent WRITE refers to an
/// earlier successful READ in this batch and writes
/// (readValue & preserveMask) | value; value and preserveMask must not overlap.
struct MdioFrame {
  FrameKind kind{FrameKind::READ}; ///< Read or write.
  uint8_t registerAddress{0};     ///< Clause 22 address 0 through 31.
  uint16_t value{0};              ///< Literal write bits; ignored on read.
  uint16_t preserveMask{0};       ///< Earlier read bits retained by dependent write.
  uint8_t readIndex{NO_READ_INDEX}; ///< Earlier READ index or literal sentinel.
  uint16_t requiredMask{0}; ///< Mask of prerequisite bits in that READ for a dependent WRITE.
  uint16_t requiredValue{0}; ///< Required masked value. Zero mask accepts every word.
  /// @brief Check the prerequisite while holding the same controller lock as the read.
  /// @param[in] sampled Completed word from readIndex.
  /// @return False requires stopping before the write with CONFIG_MISMATCH, detail zero.
  constexpr bool acceptsRead(uint16_t sampled) const noexcept {
    return (sampled & requiredMask) == requiredValue;
  }
};

/// @brief One PHY's complete terminal operation under a controller-wide lock.
struct MdioBatch {
  uint8_t phyAddress{0}; ///< One protocol-valid PHY address.
  uint8_t frameCount{0}; ///< Used frames, 1 through MAX_BATCH_FRAMES.
  std::array<MdioFrame, MAX_BATCH_FRAMES> frames{}; ///< Unused entries stay default.
};

/// @brief Retained evidence for a physical frame, including partial effects.
/// @note A supplied completion timestamp requires completed=true; it is a
/// conservative upper bound in the same clock domain as IoBudget.
struct FrameResult {
  bool attempted{false};      ///< Backend launched or invoked this frame.
  bool completed{false};      ///< Terminal controller success was reported.
  bool valueValid{false};     ///< Complete read word is available.
  uint16_t value{0};         ///< Valid only for a completed read.
  bool effectPossible{false};///< Failed access may still have had hardware effect.
  uint64_t completedAtUs{0}; ///< Conservative completion upper bound if timeValid.
  bool timeValid{false};     ///< Zero timestamp is valid when this is true.
};

/// @brief Terminal primary/release evidence; default is deliberately failure.
struct BatchResult {
  Status status{Err::MDIO_ERROR, 0, "Batch result not supplied"}; ///< Primary result.
  Status releaseStatus{Err::MDIO_ERROR, 0, "Release not established"}; ///< Terminal ownership/idle assurance; a released mutex alone does not prove controller idle.
  bool controllerReusable{false}; ///< False when release or controller idle is unknown.
  std::array<FrameResult, MAX_BATCH_FRAMES> frames{}; ///< Attempted/completed prefix.
};

/// @brief Borrowed synchronous callback for one whole terminal batch.
/// @param[in] context Application-owned callback context; null is legal.
/// @param[in] batch Borrowed descriptor; never retained beyond the call.
/// @param[in] budget Original exclusive deadline and physical-frame allowance.
/// @return Complete terminal primary/release/frame evidence, including failure.
/// @note One controller-wide lock covers admission, every frame and release.
/// Stop on first failure; no reentry, retry, asynchronous completion or retention.
/// Preserve primary/release/effect evidence and quarantine uncertain ownership.
/// Dependent writes require their earlier successful read and acceptsRead(value); validate the terminal
/// report before reopening admission. See docs/direct-access.md for all report,
/// lifetime and budget rules, allowed statuses and physical timing obligations.
/// @warning Host callback success does not prove physical MDC/MDIO timing.
using ExecuteBatch = BatchResult (*)(void* context, const MdioBatch& batch,
                                    const IoBudget& budget) noexcept;

/// @brief Borrowed bounded monotonic microsecond clock callback; no MDIO or reentry.
/// @param[in] context Application-owned callback context; null is legal.
/// @return Nonwrapping time in microseconds for one binding.
using NowUs = uint64_t (*)(void* context) noexcept;

/// @brief Owner-proved conservative bounds for each complete batch segment.
/// @note Admission reserves fixedUs + frameCount*frameUs
/// strictly before deadline, including clockLag. Scheduling after the clock read
/// is excluded from lag. Post-return detection alone
/// cannot bound a blocking backend; these declarations must be truthful.
struct TransportBounds {
  uint32_t fixedUs{0}; ///< Positive acquisition/release/core overhead bound, microseconds.
  uint32_t frameUs{0};   ///< Positive bound per frame including wire gap, microseconds.
  uint32_t clockLagUs{0};///< Positive quantization/source-update lag at read instant, microseconds.
};

/// @brief Borrowed application transport; core never owns controller resources.
struct Transport {
  void* context{nullptr};          ///< Borrowed through all operations and cleanup.
  ExecuteBatch executeBatch{nullptr}; ///< Required terminal batch callback.
  NowUs nowUs{nullptr};            ///< Required bounded clock callback.
  TransportBounds bounds{};        ///< No guessed platform timing defaults.
};

/// @brief Board and transport declaration; construction performs no I/O.
/// @note Binding copies this value but still borrows context/callback lifetime.
/// No pins, SDK objects, network policy or hardware reset are owned here.
struct Config {
  Variant variant{Variant::UNKNOWN}; ///< Exact ordering part, required for binding.
  uint32_t phyAddress{0};            ///< Validate before narrowing to 5-bit wire value.
  MacInterface interface{MacInterface::UNKNOWN}; ///< Required board MAC wiring.
  OperatingMode requiredMode{OperatingMode::UNKNOWN}; ///< UNKNOWN accepts either valid mode.
  Transport transport{};            ///< Borrowed owner callback and bounds.
  uint32_t offlineThreshold{3};     ///< Passive count threshold; legal 1..UINT32_MAX.
  RmiiClock rmiiClock{RmiiClock::UNSPECIFIED}; ///< DP83825I and programmable DP83822 RMII board role. Check against observed wiring.
  /// @brief Board permits clock interruption on a DP83825I or DP83822 RMII leader.
  /// DP83822 uses the declared role or the current straps if the role is omitted.
  /// Leaders need this grant for STOPPABLE PCS RX, active sleep and IEEE power-down.
  /// It also covers DP83822 passive sleep and DP83825I deep power-down,
  /// clock routing, isolation, EEE_PCS reset and HARD for functional mode selection.
  bool clockLossApproved{false};
  Medium medium{Medium::COPPER}; ///< Application-declared medium, validated before callbacks.
  uint32_t mdcHz{0}; ///< Controller rate in Hz. DP83825I accepts up to 20 MHz and DP83822 up to 25 MHz. At zero the board supplies the idle MDC cycle.
  uint8_t dp83822Led1Mode{0}; ///< Board-attested LED_1 strap level 1..4. Zero allows observation only.
  /// @brief Expected DP83822 strap row. An explicit row requires compatible fixed XI wiring
  /// and an explicit role for an RMII target. Changing the observed boot interface
  /// requires the board's separate transition grant below.
  Dp83822BootInterface dp83822BootInterface{Dp83822BootInterface::AS_WIRED};
  bool dp83822TransitionAdmitted{false}; ///< Board grants stopped MAC, stable XI/SMI and exclusive pins across restart, including transient leader output and LED outage.
  uint16_t dp83822Ioctrl1OwnedMask{0}; ///< Board-owned fields in IOCTRL1 across an admitted transition.
  uint16_t dp83822Ioctrl1OwnedValue{0}; ///< Required values under the owned mask.
  Dp83822BootMedium dp83822BootMedium{Dp83822BootMedium::AS_WIRED}; ///< Declare a different boot medium to permit the CR2 transition.
  bool dp83822SignalDetectWired{false}; ///< Board declares module SD wired to pin 24. Strap selection is observed independently.
  /// @brief Copper pair routing of the board. UNSPECIFIED accepts every otherwise valid profile.
  /// Any other value requires matching swap controls and copper as the operating medium.
  PortMirror portMirror{PortMirror::UNSPECIFIED};
  /// @brief Get the minimum SMI silence after a pin-equivalent reset.
  /// @return Microseconds from observed release; includes a declared DP83825I or DP83822 MDC period.
  /// @note With an undeclared rate the board supplies the idle MDC cycle itself.
  constexpr uint32_t hardResetQuietUs() const noexcept {
    if ((variant == Variant::DP83825I || isDp83822(variant)) && mdcHz > 0 && mdcHz < 500) {
      return (1000000U + mdcHz - 1U) / mdcHz;
    }
    return 2000U;
  }
};

} // namespace DP8382x
