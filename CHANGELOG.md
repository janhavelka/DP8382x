# Changelog

All notable changes are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses
[Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

`0.1.0` in [library.json](library.json) identifies the development build.
No release has been published.

### Known limits

- Physical qualification is pending for every device and interface. The
  [P4X and S31 cases](docs/hardware-validation.md#p4x-and-s31-fixtures)
  include first boot, traffic and recovery. Firmware link checks cover RMII.
- Some power, pin, electrical, interrupt and calibration procedures still
  need exact-part evidence. See [qualification status](docs/qualification.md).
- Installed ESP-IDF resources must survive until restart because the SDK
  cannot establish [RX task quiescence](docs/esp-idf.md#rx-lifetime-gate).
- Earlier Windows simulations had intermittent timeouts and transcript
  failures. The [cause remains open](docs/qualification.md#verification-records).

### Added

- Portable C++17 core with application-owned MDIO, bounded operations,
  cancellation, typed results, and explicit restoration after uncertain writes.
  Verified configuration, transport health, and resolved link have independent
  state and cached snapshots.
- Board-declared DP83826I/E revision 1 and DP83826AI/AE revision 4 on copper MII
  and RMII, DP83825I revision 0 on copper RMII, and DP83822I/H/IF/HF revision 0
  on copper MII, RMII, and RGMII. DP83822IF/HF also admit forced 100BASE-FX
  half and full duplex on MII and RMII. [Device profiles](docs/variants.md)
- Exact-part initialization, reset and configuration replay, negotiated and
  forced link settings, interrupt and counter collection, and typed diagnostics
  and controls. Available loopback, BIST, TDR, EEE, wake, pin, clock, and power
  operations vary by device and interface. [Feature coverage](docs/feature-coverage.md)
- Copper routing declaration in `Config::portMirror`. A conflicting profile
  is rejected before bus access. Each copper link observation now checks CR3
  and needs 11 frames. Loss of the declared mirror requires initialization.
  See [mirror configuration](docs/forced-settings.md#port-mirror-declaration)
  and [native callback budgets](docs/esp-idf.md#timing-declarations).
- Native ESP-IDF v6.1.1 adapter for ESP32-P4 and ESP32-S31. Use
  `PhyConfig::pinnedEspMac` to attest the SDK EMAC's link and MDIO guarantees.
  The [board profiles](docs/board-profiles.md) use USB Serial/JTAG and
  mirrored RMII. The P4 build sets a minimum chip revision of v3.0.
  `dp8382x_basic` demonstrates DHCP and `dp8382x_owner` provides raw frames.
- The [runner](docs/hil-runner.md) requires declared routing for live copper,
  checks fresh mirror evidence after resets and records authorized recovery
  separately from the original failure. This includes mirror loss first
  detected during peer recovery or saved-profile restoration.
- Portable CMake source and installed-package consumption through
  `DP8382x::DP8382x`, a two-PHY portable example, deterministic version metadata,
  and clean source archive checks. [Packaging](docs/packaging.md)
- A [native component copy list](docs/packaging.md#copying-the-native-component)
  and isolated ESP-IDF link check for each target, with checks for missing,
  changed and external sources. The [consumer checklist](docs/esp-idf.md#consumer-checklist)
  covers startup, mirror recovery and retained resources.
- Host tests with simulated MDIO, pinned SDK host tests, sanitizer builds,
  strict API documentation checks, and offline fixture replay. [Verification](CONTRIBUTING.md#local-verification)

### Changed

- Consolidated the integration, reset and recovery guides and retired the
  completed work queue. Historical verification records remain linked from
  [qualification status](docs/qualification.md#verification-records).
- Removed unused private implementation details and redundant includes.
  Public driver interfaces are unchanged.

### Fixed

- On DP83822IF/HF boards that boot in fiber mode, `stopCableTest` now
  reselects copper after HARD and restores the profile and saved TDR fields.
- DP83822 RMII leaders now need board approval even when the straps supply
  the role. No new declaration is required. Set `Config::clockLossApproved`
  if the board permits stoppable PCS RX, sleep or IEEE power-down. Otherwise
  keep RX running with `CONTINUOUS` and use `NORMAL` without sleep.
  Sleep and IEEE power-down still need `PowerSettings::clockLossApproved`.
- CLI help now shows the full receive-clock option for `connection initialize`
  and lists `eee-pcs` for `recovery reinitialize`.
- DP83825I functional mode no longer reserves extra HARD reset budget
  after a loopback, BIST or cable start ends before mutation.
- Loopback and BIST stop check the persistent mode again in their last
  BMCR sample. A contradiction keeps restoration outstanding.
- After an interrupted DP83826 termination write, a raw word inconsistent
  with both possible settings withdraws initialization and link evidence.
- The [budget contract](docs/api-contracts.md#one-cooperative-operation-and-retained-result)
  now covers profile and variant-specific reservations. Host builds check
  all seven portable headers in separate translation units.
- Contradictory register reads now withdraw copper profile trust even during
  verification and restoration. A changed mandatory DP83826 VOD setting
  requires initialization, including when a feature is the only owner.
  Power and LED stretch checks also catch changes to link settings.
- DP83825I bilateral LPI exit checks the transmit request and both force
  bits together. An intermediate read can no longer stand in for the final one.
  Unexpected force bits in negotiated mode invalidate EEE policy trust.
- Both native examples apply the MAC flow-control policy and check the
  negotiated profile's pause advertisement before starting after maintenance.
  The raw frame example also performs this check at boot.
- Campaign records keep the primary operation separate from cleanup and
  simulated application probes. An interrupted optical sample preserves
  a failed restart. The 10BASE-Te case checks for lost initialization after
  VOD drift and requires explicit permission to recover. See the
  [replay notes](docs/hil-runner.md).

[Unreleased]: https://github.com/janhavelka/DP8382x/tree/main
