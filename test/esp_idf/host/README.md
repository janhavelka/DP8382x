# Pinned ESP-IDF host tests

These tests compile the unmodified `esp_eth.c` and `esp_eth_netif_glue.c` from
ESP-IDF v6.1.1 at `051e4c4eb20346e043cdd47bc388fde75ff8af63`, along with the native
adapter, portable core, and selected code from the ESP32-P4 and ESP32-S31 examples. Use GNU or
Clang with C17 and C++17 support, Git, Python, CMake, and Ninja. From the repository
root, supply the path to the exact SDK checkout:

```powershell
cmake -S . -B build/pinned-idf -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_PINNED_IDF_TESTS=ON -DDP8382X_PINNED_IDF_PATH=C:/esp/v6.1.1/esp-idf
cmake --build build/pinned-idf
ctest --test-dir build/pinned-idf --output-on-failure --no-tests=error
```

`-S test/esp_idf` also configures a standalone pinned build. To combine portable
and pinned tests as in CI, add `-DDP8382X_BUILD_TESTS=ON` to the root configuration
and use a separate build directory. Use `ctest --test-dir build/pinned-idf -N` to
list the registrations. All fixture assertions stay active in Release.

| CTest selection | What runs on the host |
| --- | --- |
| `^pinned_driver_` | SDK installation, raw ioctl entry, start/stop events, timer behavior, and raw and netif/glue RX lifetime. |
| `^(native_|[a-z0-9]+_native_)` | Adapter admission and reconciliation, failure and deadline handling, owned MAC publication, concurrency boundaries, variant routes, and shared CLI commands. Timing cases include 100, 333 and 1,000 Hz host configurations. |
| `^(example_|owner_cli(_s31)?_integration$)` | Basic example resource acquisition, partial netif attach, lifecycle cleanup, output and argument contracts, and the raw owner CLI. |

For the installed-resource lifetime gate, run both dispatcher paths:

```sh
ctest --test-dir build/pinned-idf -R '^pinned_driver_.*_rx_lifetime$' --output-on-failure --no-tests=error
```

The MAC instrument can pause after loading the mediator and before entering the
application RX callback. Both paths retain the driver, MAC, PHY, callback context,
and any glue or netif that is still in use through stop and resumed RX. This
models the window described by the [native RX lifetime gate](../../../docs/esp-idf.md#rx-lifetime-gate).

## SDK dependency verification

[verify_sdk.py](verify_sdk.py) checks the SDK revision and the compiler-selected
files against their pinned Git blobs, allowing Windows CRLF expansion. CMake
verifies [the driver and adapter dependency manifest](sdk-files.json) at 100,
333 and 1,000 Hz during configuration and builds. The
[P4 manifest](example-sdk-files.json) and [S31 manifest](example_s31-sdk-files.json)
record the target-specific dependencies of `host/example.cpp`. Each scan
includes system paths. The shared driver and fake boundary still use P4
headers. The example translation units and owner CLI use the selected
SoC and GPIO headers. Run `example_sdk_header_drift` and
`example_s31_sdk_header_drift` for clean copies, undeclared dependencies,
a modified `driver/gpio.h` and invalid console configurations. The
`board_config` and `first_mirror` cases
on each target verify literal pin assignments, reject conflicting fields
and trace CR3 through the first configuration and its verified readback.
The basic and owner CLI tests check the session target, backend, board
profile, USB console and mirrored port together for each target.
The owner CLI and each console backend have separate executables.
`ctest --test-dir build/pinned-idf -R "^native_(uart|usb)_" --output-on-failure --no-tests=error`
runs the shared pump with simulated task, logging and driver calls. Both
transports cover startup rollback, input loss, strict parsing, stalled TX,
log drops and identity. USB also covers absent host frames and reconnection
during a command. These tests use SDK headers and fake I/O.

## Evidence boundary

The host platform supplies the scheduling and semaphore boundary and instruments
the timer, event, netif, allocator and MAC functions. Fakes advance time explicitly.
The real netif glue attaches its input callback to the real SDK driver, and the
instrumented receiver traces handoff and lifetime. `Host::reset` models a system
restart. These tests cover callback order, state, and fault handling under the
modeled inputs. Use the [P4 and S31 RMII link fixture](../adapter_link/README.md) for
real target link evidence and the [hardware validation guide](../../../docs/hardware-validation.md)
for physical timing and network tests.
