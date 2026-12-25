# DP8382x

[![CI](https://github.com/janhavelka/DP8382x/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/janhavelka/DP8382x/actions/workflows/ci.yml)

DP8382x is a portable C++17 driver for selected Texas Instruments 10/100
Ethernet PHYs. The core uses application-supplied MDIO and clock callbacks.
The native adapter integrates the same driver with ESP-IDF 6.1.1 on
ESP32-P4 and ESP32-S31. S31 support covers linked RMII fixtures.

The library is **unreleased**. Host tests, CMake consumers, and native
firmware links verify the supported software paths. Physical qualification is
pending for every part. [Changelog](CHANGELOG.md) · [Qualification status](docs/qualification.md)

## Supported devices

| Board-declared part | PHY revision | Portable MAC interface and medium |
| --- | --- | --- |
| DP83826I, DP83826E | 1 | MII or RMII, copper, BASIC or ENHANCED |
| DP83826AI, DP83826AE | 4 | MII or RMII, copper, BASIC or ENHANCED |
| DP83825I | 0 | RMII copper, declared 25 MHz leader or 50 MHz follower |
| DP83822I, DP83822H | 0 | MII, RMII or RGMII, copper |
| DP83822IF, DP83822HF | 0 | MII, RMII or RGMII on copper. Forced 100BASE-FX half/full duplex on MII or RMII. |

The native adapter accepts MII and RMII and rejects RGMII on both targets.
S31 MII has no link or test evidence. The board
declares the exact ordering suffix, PHY address, interface, medium, and clock
wiring. Each profile has its own set of available operations and evidence limits.
[Device guide](docs/variants.md) · [Feature coverage](docs/feature-coverage.md)

## Portable C++ quick start

Run the two-PHY simulation from the checkout or extracted source archive. Use
CMake, Ninja, and a C++17 compiler. The library requires CMake 3.16 or newer.
The test command below requires CTest 3.26 or newer.

```sh
cmake -S examples/portable/basic -B build/portable-basic -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=OFF
cmake --build build/portable-basic
ctest --test-dir build/portable-basic -V --output-on-failure --no-tests=error
```

The example initializes two simulated PHYs on one controller and restores a
profile after a deliberately unacknowledged write. For your own application,
link `DP8382x::DP8382x` from `add_subdirectory` or an installed CMake package.
[Example guide](examples/portable/basic/README.md) · [CMake consumption](docs/packaging.md#portable-cmake)

## Native ESP-IDF quick start

On Windows, use the [pinned side-by-side SDK](scripts/README.md#esp-idf-builds).
Start with an empty build directory to use the shipped board-disabled settings.

```bat
scripts\idf.cmd -C examples/esp_idf/basic -B C:\esp\build\dp8382x-basic -D IDF_TARGET=esp32p4 -D SDKCONFIG=C:/esp/build/dp8382x-basic/sdkconfig build
```

For ESP32-S31, build the [RMII adapter fixture](docs/esp-idf.md#reproducible-build-and-verification-layers)
in the development checkout. Timing, levels, clock margin, sustained traffic
and MAC behavior during loss of the PHY clock remain unmeasured.

The P4 basic example demonstrates ordinary Ethernet and DHCP. The owner example
demonstrates bounded raw frame handoff for applications that supply their own
protocol stack, including EtherCAT. Both examples use an older P4 pin map. Keep
the board gates closed. Keep default UART0 images off P4X even with those
gates closed because the pins carry I2C. Both examples can also build for
[USB Serial/JTAG](examples/esp_idf/README.md#console-selection). For bench use, match the firmware to the verified pin map, straps, reset, and clocks
before enabling the board configuration. Reusable native teardown remains gated
on RX task quiescence. [Native examples](examples/esp_idf/README.md) · [Adapter guide](docs/esp-idf.md) · [Board bring-up](docs/hardware-validation.md#first-physical-run)

## Integration and documentation

Give each PHY one application owner and serialize complete MDIO batches across
controller users. The application supplies the board setup, scheduling,
synchronization, and recovery policy. Use live operations for fresh evidence
and cached snapshots for reporting without bus traffic. [Firmware integration](docs/firmware-integration.md) · [API contracts](docs/api-contracts.md)

- [Documentation index](docs/README.md) links the API, features, tools, and references.
- [Shared console](docs/cli.md) and [fixture runner](docs/hil-runner.md) cover
  owner-routed commands and offline replay.
- [Contributor checks](CONTRIBUTING.md#local-verification) cover host tests,
  Doxygen, packaging, and SDK builds from a development checkout.
- [TI reference archive](docs/reference/README.md) lists vendor datasheets,
  application notes, and provenance kept in the development checkout.

To browse the public C++ API, run `doxygen Doxyfile` and open
`build/doxygen/html/index.html`.

## Licensing

Original project material uses the [MIT license](LICENSE). Vendor documents and
linked third-party code retain their own licenses and notices. [Third-party notices](docs/reference/THIRD_PARTY_NOTICES.md)
