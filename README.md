# DP8382x

DP8382x is a C++17 library for selected Texas Instruments 10/100 Ethernet PHYs.
The portable core uses an application-supplied MDIO controller. The native
adapter integrates that same core with the ESP32-P4 Ethernet MAC on ESP-IDF.

The portable core admits board-declared DP83826I/E, DP83826AI/AE, DP83825I
and DP83822I/H/IF/HF at specific revisions and interfaces. The P4 adapter
accepts the admitted MII and RMII profiles. Select the exact part, interface,
medium and address from the board design. Shared ID words cannot resolve an
ordering suffix. Check the [device admission table](docs/variants.md#software-admission)
and [feature matrix](docs/feature-coverage.md) for the applicable profiles,
typed procedures and open source gates.

Copper profiles include supported 10 and 100 Mbit/s half and full duplex
modes. The starting DP83826I board examples advertise only 100 Mbit/s full
duplex as application policy. Physical qualification is blocked pending an
identified, electrically verified assembly, matched firmware and an
authorized fixture. The first measurement is an instrumented DP83826IRHBR
cold boot. See [fixture gates](docs/hardware-validation.md#first-physical-run).

## Portable C++ quick start

From the checkout or extracted source archive, build the ordinary C++ owner
with CMake, Ninja and a C++17 compiler. The library requires CMake 3.16
or newer. The test command below uses CTest 3.26 or newer.

```sh
cmake -S examples/portable/basic -B build/portable-basic -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=OFF
cmake --build build/portable-basic
ctest --test-dir build/portable-basic -V --output-on-failure --no-tests=error
```

The same [application source](examples/portable/basic/main.cpp) binds two
simulated PHYs with one controller, initializes and samples link, then restores
a profile after a deliberately unacknowledged write. The
[example guide](examples/portable/basic/README.md) explains the finite
scheduler and how to read the result. For your own application, link
`DP8382x::DP8382x` from a source subdirectory or an installed CMake package.
See [packaging and consumption](docs/packaging.md#portable-cmake).

## Native ESP-IDF quick start

From the checkout or extracted source archive on Windows, use the
[side-by-side SDK setup](scripts/README.md#esp-idf-builds). The wrapper requires
`C:\esp\idf.ps1` and the pinned v6.1 Git checkout at `C:\esp\v6.1\esp-idf`.
Start with an empty build directory so the example uses the shipped board-disabled configuration.

```bat
scripts\idf.cmd -C examples/esp_idf/basic -B C:\esp\build\dp8382x-basic -D IDF_TARGET=esp32p4 -D SDKCONFIG=C:/esp/build/dp8382x-basic/sdkconfig build
```

The [native examples](examples/esp_idf/README.md) link the actual P4 MAC and
PHY component. On an enabled board, the basic application requests an IP
address via DHCP and reports the outcome separately from PHY link. The owner
application demonstrates admission and bounded raw frame handoff for an
EtherCAT application. An application supplies its protocol stack, cycle and
servo timing policy, and any power delivery. A fresh build with shipped settings leaves
the board gate closed and requires no hardware. Follow the
[board requirements](examples/esp_idf/basic/README.md#board-gate-and-wiring)
before enabling either application on a fixture.

## Integration and verification

- [Firmware integration](docs/firmware-integration.md) maps configuration intent,
  verified settings, transport health, resolved link and application readiness.
  Give each PHY one owner and serialize complete MDIO batches across controller
  users. After a possible HARD reset, retain the controller-wide quiet deadline
  across cancellation and teardown. The application supplies pins, clocks,
  timing, scheduling and recovery.
- [API contracts](docs/api-contracts.md) and [architecture](docs/architecture.md)
  describe callback lifetimes, live and cached results, and finite operations.
  A terminal take copies the common result. Supply `OperationResultOutputs`
  to keep selected feature evidence, including partial reads on failure.
  The [native guide](docs/esp-idf.md) covers SDK timing and retained RX resources.
  On ESP-IDF, `cached observation` reports the last native link query and whether
  the owner must stop, without reading the PHY. A copper link query that
  observes reset keeps the previous sample stale until reinitialization and
  a successful [link observation](docs/link-observation.md).
  A live mode that contradicts the verified configuration, or an observed
  BMCR isolation bit, withdraws SDK agreement and requires the owner to stop.
- [Shared CLI](docs/cli.md) and [runner](docs/hil-runner.md) document firmware
  identity, read-only views, explicit maintenance and offline replay. Run optional
  diagnostics only under the exact-part and fixture grants described there.
- In the development checkout, [contributor checks](CONTRIBUTING.md#local-verification)
  give the verification commands for each type of change. The [test guide](test/README.md)
  and [implementation progress](docs/implementation-progress.md) record checks and
  evidence limits. The [reference archive](docs/reference/README.md) records
  provenance and the [implementation plan](docs/prompts/README.md) lists
  remaining engineering work.

## Licensing

Original project material uses the [MIT license](LICENSE). Downloaded TI
documents and linked source retain their own licenses and notices.
See [third-party notices](docs/reference/THIRD_PARTY_NOTICES.md).
