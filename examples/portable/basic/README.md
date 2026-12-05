# Two PHYs on one simulated MDIO controller

This C++17 application links the build-tree `DP8382x` target. It runs two
declared DP83826I bindings at addresses 1 and 2. The controller, clock, register
values and lost acknowledgement are simulated. Run these commands from the
source root with CMake, Ninja and a C++17 compiler. The CTest command requires
version 3.26 or newer.

```sh
cmake -S examples/portable/basic -B build/portable-basic -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=OFF
cmake --build build/portable-basic
ctest --test-dir build/portable-basic -V --output-on-failure --no-tests=error
```

The project registers one application run. A successful demonstration exits zero. It reports a cancelled verification and a deliberate `MDIO_TIMEOUT` before restoring the original advertisement. Unexpected outcomes exit nonzero. The development checkout also includes a separate [public link check](../../../test/consumer/CMakeLists.txt).

### Reading the output

| Output | What the application did |
| --- | --- |
| `peer raw PHYIDR1=2000 strap=0124` | Read a word directly and a strap latch through MMD on the peer between primary initialization polls. |
| `primary health=READY trust=verified`, `link=down resolved=0` | Initialized without reset, configured 100/full advertisement and explicitly sampled link. It then rendered the cached observations. |
| `peer health=UNINIT` | The peer has its own driver and context. Its raw reads did not initialize it. |
| `verification token=3 status=CANCELLED` | Cancelled before the first verification poll and took the retained result. |
| `failed token=4 status=MDIO_TIMEOUT detail=-37` | The script applied an advertisement write and lost the acknowledgement. The owner sees a possible effect, successful controller release and a restoration obligation. |
| `restoration token=5 status=OK persistentRestored=1 primary=MDIO_TIMEOUT` | The owner admitted a new configuration with a new deadline to restore the 100/full policy. It kept the failed result for reporting. |

### Using the owner pattern

Start with `bind` and a `Config` containing the board-declared variant,
address and MAC interface, a terminal batch callback and a monotonic clock.
The example uses a simulated controller and addresses 1 and 2. On hardware,
supply your board's bus pins, controller settings, PHY address, clock wiring
and measured backend allowances. The [firmware guide](../../../docs/firmware-integration.md)
describes the application responsibilities. In a separate CMake application,
link the [installed target](../../../docs/packaging.md#portable-cmake) to use
the same public headers and portable implementation.

`startInitialize` and `startConfigure` return `IN_PROGRESS` on admission.
Schedule a finite `pollOperation` turn and take the terminal result with
`takeResult`. Check the delivered result's `status` separately. Use
`readLinkStatus` for a live sample and copy `linkSnapshot`,
`settingsSnapshot` and `healthSnapshot` for display without controller I/O.
On a physical board, a valid down sample can coexist with verified settings
and healthy MDIO.

### Ownership and bounds

One application thread serializes both drivers, including their cached views. Each binding borrows a different endpoint. Each endpoint refers to the same controller. One try-lock covers every frame of a batch, including the read prerequisite and dependent write. The callback completes or reports failure before it returns. Formatting and scheduler waits happen after release. [Scripted controller](SimulatedMdio.cpp)

Each operation gets 128 physical frames and an exclusive deadline 100,000 simulated microseconds after admission. Each scheduler turn calls `pollOperation` at most once and allows up to `MAX_BATCH_FRAMES`. The finite host scheduler advances the caller-owned clock to the next due observation. In firmware, schedule that turn on the application's monotonic clock. The example uses `ResetKind::NONE`; a hard reset would also require the controller owner to enforce its quiet interval across peers.

The controller and endpoints are constructed before the drivers and live through cancellation, result delivery, restoration and detach. If a peer read interrupts initialization, the owner cancels the running operation and takes its result before detaching. If the primary operation already failed, the owner takes its original result. An outstanding restoration obligation still blocks detach. A real device with failed restoration needs an owner decision about continued isolation or external recovery. Exiting this host process disposes only its simulated devices. [Firmware integration guide](../../../docs/firmware-integration.md)
