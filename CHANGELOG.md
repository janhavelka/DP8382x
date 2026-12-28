# Changelog

All notable changes are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses
[Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

Initial development of the DP8382x driver. The `0.1.0` version in
`library.json` is the current development identifier. No release has been
published.

**Known limits**

- Physical qualification is pending for every device and interface, including
  first-board boot, link, traffic, and recovery. [Hardware validation](docs/hardware-validation.md)
- Full feature closure still needs exact-part evidence for specific deep-power,
  pin, electrical, interrupt, and calibration procedures. Reusable ESP-IDF
  teardown requires an SDK guarantee that the receive task has stopped using the
  driver and callback resources. [Qualification status](docs/qualification.md)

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
- Port mirror declaration in `Config::portMirror`. A copper profile that contradicts
  the declared routing is refused before any access. Every copper link observation
  reads CR3 as well, now 11 frames, and requires initialization after the mirror was
  lost. Raise `IoBudget::maxFrames` to 11 and check that `callbackBudgetUs` exceeds
  `B(8)+B(3)+clockLagUs+5*notificationUs`.
  [Port mirror declaration](docs/forced-settings.md#port-mirror-declaration)
- Native ESP-IDF 6.1.1 adapter for ESP32-P4 and ESP32-S31 with RMII fixture
  links on both. Use `PhyConfig::pinnedEspMac` to attest the SDK EMAC's link
  and MDIO guarantees. RGMII stays disabled. Physical checks remain open.
  Both targets use [P4X and S31 profiles](docs/board-profiles.md) in
  the basic DHCP and raw frame examples and the link fixture. USB Serial/JTAG
  is the only board console. P4 builds accept v3.0. Project and backend
  names are `dp8382x_basic` and `dp8382x_owner`.
- The [runner](docs/hil-runner.md) requires declared routing for live copper,
  checks fresh mirror evidence after resets and records authorized recovery
  separately from the original failure. This includes mirror loss first
  detected during peer recovery or saved-profile restoration. Both targets
  have example host tests and isolated archive builds.
- Portable CMake source and installed-package consumption through
  `DP8382x::DP8382x`, a two-PHY portable example, deterministic version metadata,
  and clean source archive checks. [Packaging](docs/packaging.md)
- A [native component copy list](docs/packaging.md#copying-the-native-component)
  and isolated ESP-IDF link check for each target, with checks for missing,
  changed and external sources. The [consumer checklist](docs/esp-idf.md#consumer-checklist)
  covers startup, mirror recovery and retained resources. New
  [hardware cases](docs/hardware-validation.md#p4x-and-s31-fixtures) remain NOT RUN.
- Host tests with simulated MDIO, pinned SDK host tests, sanitizer builds,
  strict API documentation checks, and offline fixture replay. [Verification](CONTRIBUTING.md#local-verification)

### Fixed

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
- The design guide now uses the current P4X and S31 wiring records.

[Unreleased]: https://github.com/janhavelka/DP8382x/tree/main
