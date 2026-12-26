# 85 — Fit the examples and tools to the current P4X and S31 boards

**Goal.** Build `basic`, `owner` and `adapter_link` for the current ESP32-P4X and
ESP32-S31 boards with correct pins, console and port mirror.

**Needs** prompts 82, 83 and 84. Follow the [queue and verification rules](README.md#run-the-queue).

Read the [board notes](../board-profiles.md), the
[basic](../../examples/esp_idf/basic/README.md) and
[owner](../../examples/esp_idf/owner/README.md) guides,
[hardware validation](../hardware-validation.md) and the
[runner guide](../hil-runner.md) first.

## Known facts

Read the board repositories under `../EasyEDA/` from the
driver checkout. Check each Git HEAD and compare the committed sources with
local edits. Record the revision used and refresh the table, fixture and
literal expectations together when committed wiring changes. Keep both
repositories read-only. These values come from the commits on 2026-12-25.

| Signal | P4X, `ESP32P4X-EasyEDA-PCB` at `e870da7` | S31, `ESP32S31-EasyEDA-PCB` at `97c00af` |
| --- | --- | --- |
| Source in that repository | `docs/ethernet-mcu.md`, `docs/firmware-pin-rules.md` | `docs/pin-plan.csv`, `docs/pin-plan.md`, `docs/firmware-notes.md` |
| MDC / MDIO | 54 / 0 | 4 / 10 |
| RMII reference clock input | 50 | 13 |
| TX_EN, TXD0, TXD1 | 49, 41, 42 | 12, 8, 9 |
| CRS_DV, RXD0, RXD1 | 51, 52, 53 | 15, 19, 18 |
| PHY reset, active low | 39 | 5 |
| PHY interrupt pin | 48 | 1 |
| Console | USB Serial/JTAG | USB Serial/JTAG |
| PHY and wiring | DP83826IRHBR, mirrored | DP83826IRHBR, mirrored |

S31 revision `458c67a` moved card detect to GPIO11 and PHY_INT_N to GPIO1.
The earlier assignment would drive both pins as MDC and reset. Reject that
assignment in the tests. If local edits disagree with the committed sources,
use one consistent committed revision for link tests, record the conflict
in qualification and keep board operation blocked.

- The `adapter_link` fixture already has both pin maps from prompt 82.
  The examples' `BoardConfig.h` still has the older P4 pins, MDC 40, MDIO 39,
  REF_CLK 44 and reset 54. GPIO39 is now the PHY reset and GPIO54 is MDC, so the
  old image would drive the new board wrongly.
- The board notes say that the P4X PHY interrupt has no GPIO connection. The
  current allocation lists GPIO48.
- At PHY reset the interrupt pin is an active-low power-down input. Firmware must
  never drive it. Link polling does not need it.
- ESP-IDF v6.1.1 builds for P4 revision v3.1 or later by default. A v3.0 chip needs
  `CONFIG_ESP32P4_REV_MIN_300=y`. The fitted revision is not confirmed.
- `check_package.py` and its tests, CI and the runner contain the project name
  `dp8382x_p4_ethernet` or the backend name `p4-netlist-basic`.
- The host test of the examples compiles only for P4, and its SDK file manifest
  lists P4 headers.
- The runner's stock copper profiles clear both mirror bits. Its quality cases
  (`dp8382x_hil_controls.py`) contain CR3 words with both bits set. After a reset it
  expects `link_valid=0`, so the cached link is not a fresh CR3 readback.
- The S31 Ethernet MAC address is locally administered by default.

## Work

1. **Board profiles.** Keep one `BoardConfig.h` interface and select the P4X or
   S31 values by target. Each profile sets the interface, clock direction, all
   pads, MDC, MDIO, reset, PHY variant, address, operating mode and port mirror.
   `Board::valid` must reject a value that disagrees with the board, duplicate
   pads and, on S31, an RMII pad outside set 1. Set each field explicitly even
   where it matches an SDK default, such as P4 REF_CLK 50. A third target fails
   in CMake.
2. **SDK settings.** Set the console and, for P4, the minimum revision v3.0 in the
   target's `sdkconfig.defaults` of all three projects, with no secondary console on
   UART0. A compile-time check in the shared board code rejects any other primary or
   secondary console, because it is active even with the board gate closed. The UART
   images of prompt 84 stay separate test builds. Take the reported console from the
   effective configuration.
3. **Unknown facts.** Confirm the PHY address and the BASIC or ENHANCED strap
   from each board's netlist, and the P4 chip revision from the board record. If
   one cannot be confirmed, mark it as unconfirmed in the profile and list it as a
   condition for opening the board gate.
4. **Mirror.** Both examples and `adapter_link` take the declaration from the board
   profile, pass it in `Config` and set both crossover flags in every copper
   profile they build, negotiated and forced. Fiber builds of the fixture declare
   nothing. From now on the fixture shares the pins and the mirror with the board
   profile. It keeps its own PHY variant, medium, operating mode, strap and clock
   declarations, because it builds parts that the boards do not fit.
5. **Names.** Use target-neutral project and backend names for both examples, for
   example `dp8382x_basic` and `dp8382x_owner`. Report the target and the board
   profile separately. Change CI, the package checker, the runner and their tests
   in the same commit.
6. **Hardware test runner.** Take the mirror from the fixture description.
   Exercise all changes offline, including refusal of live runs.
   - Build one effective target profile from it and use that for the command, the
     expected readback and the cleanup. Keep the saved entry profile unchanged.
   - Derive the two mirror bits in the CR3 words of the quality cases from it.
   - Refuse a live copper run if the description has no mirror or differs from the
     device's declaration, before anything is changed. Recorded runs without the field
     and fiber runs stay valid.
   - After each reset case, take the mirror from the verified readback of that
     operation or from a new link observation, never from the cached link. Compare
     only mask `0x0060`.
   - A detected mirror loss leaves the device uninitialized without cleanup debt, and
     the current cleanup does not cover that. Add this case: reinitialize if the run
     permits it, then restore and verify the saved profile. Otherwise report the
     original failure and that nothing was restored.
7. **Package check and CI.** Build `basic` from the archive for both targets. The
   checker takes target, chip ID and project name as parameters and uses a new build
   folder and `sdkconfig` for each target. Keep all its existing checks. CI builds
   both examples for both targets.
8. **Host tests.** Add an S31 build of the example host test with its own S31
   include list, SDK manifest and drift test.
9. **Board notes.** Replace the older pin table with both current ones. Give this
   page a name that fits two chips, or add a second page, and correct the links.
   Keep the open supply, reset pulse and clock conditions.

The board gate `DP8382X_BOARD_READY` stays off by default. Nothing is flashed.

## Acceptance

- `basic`, `owner` and `adapter_link` link for both targets with their gates closed.
  The archive check passes for both. An image or `sdkconfig` of the wrong target is
  rejected.
- Host tests cover both profiles against literal expected values. Reject each
  wrong field, including conflicting SDK defaults. Confirm that the first
  configuration writes CR3 bits `0x0060`, verifies them and leaves the other
  bits unchanged.
- Runner tests cover a mirrored and a normal fixture, a missing and a contradicting
  description, a lost mirror after a reset with and without permission to
  reinitialize, and cleanup after an interruption.
- A test compares each signal of both profiles with its literal pad. The older P4
  assignment and two swapped signals both fail it.
- All three images of a target have the console from the table in their generated
  configuration.
- All CI jobs pass on the pushed commit.
