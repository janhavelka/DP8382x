# DP8382x

[![CI](https://github.com/janhavelka/DP8382x/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/janhavelka/DP8382x/actions/workflows/ci.yml)

DP8382x is a C++17 driver for Texas Instruments DP83826, DP83825I and
DP83822 10/100 Ethernet PHYs. Use the [portable core](#portable-c-quick-start)
with your own MDIO and clock callbacks, or the [native ESP-IDF adapter](#native-esp-idf-quick-start)
on ESP32-P4 and ESP32-S31.

**Unreleased.** Host tests exercise the driver with simulated hardware.
Firmware builds check that the examples link. Physical qualification has
not started. [Changelog](CHANGELOG.md) · [Qualification status](docs/qualification.md)

## Supported devices

| Board-declared part | PHY revision | Portable MAC interface and medium |
| --- | --- | --- |
| DP83826I, DP83826E | 1 | MII or RMII, copper, BASIC or ENHANCED |
| DP83826AI, DP83826AE | 4 | MII or RMII, copper, BASIC or ENHANCED |
| DP83825I | 0 | RMII copper, declared 25 MHz leader or 50 MHz follower |
| DP83822I, DP83822H | 0 | MII, RMII or RGMII, copper |
| DP83822IF, DP83822HF | 0 | MII, RMII or RGMII on copper. Forced 100BASE-FX half/full duplex on MII or RMII. |

The board declares the exact ordering suffix, PHY address, interface, medium
and clock wiring. Several parts share the same PHY ID. The native adapter
accepts MII and RMII on both targets. RGMII is portable only. S31 firmware
link checks cover RMII only, and S31 MII remains untested.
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
profile after a deliberately unacknowledged write. To use the library in
your own CMake project, add the source directory and link the exported target.

```cmake
add_subdirectory(path/to/DP8382x)
target_link_libraries(my_app PRIVATE DP8382x::DP8382x)
```

For an installed package, replace `add_subdirectory` with
`find_package(DP8382x CONFIG REQUIRED)`. Library tests are off by default.
[Example guide](examples/portable/basic/README.md) · [CMake consumption](docs/packaging.md#portable-cmake)

## Native ESP-IDF quick start

Use **ESP-IDF v6.1.1** at `051e4c4e`. On Windows, build with the
[side-by-side SDK wrapper](scripts/README.md#esp-idf-builds) and an empty
build directory. The shipped defaults leave board operation disabled.

```bat
scripts\idf.cmd -C examples/esp_idf/basic -B C:\esp\build\dp8382x-basic -D IDF_TARGET=esp32p4 -D SDKCONFIG=C:/esp/build/dp8382x-basic/sdkconfig build
```

For S31 use `IDF_TARGET=esp32s31` with its own empty build directory
and `SDKCONFIG`. The [examples](examples/esp_idf/README.md) select the
[P4X or S31 profile](docs/board-profiles.md) with mirrored DP83826I
copper and primary USB Serial/JTAG. Keep both board gates closed until
the assembly, supplies, clocks, reset, straps and chip revision are verified.

`dp8382x_basic` demonstrates Ethernet and DHCP. `dp8382x_owner` hands raw
frames to an application with its own protocol stack, including EtherCAT.
After installation, **retain the driver, MAC, PHY and callback resources until
system restart**. The SDK cannot prove the RX task has released them.
[RX lifetime](docs/esp-idf.md#rx-lifetime-gate) · [Board bring-up](docs/hardware-validation.md#first-physical-run)

For your own application, use the [component file list](docs/packaging.md#copying-the-native-component)
and [consumer checklist](docs/esp-idf.md#consumer-checklist). Declare copper
routing in `Config::portMirror` and allow 11 MDIO frames per copper link
observation. A lost mirror requires initialization before restarting traffic.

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
