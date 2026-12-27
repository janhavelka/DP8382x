# Qualification status

The portable C++17 core has host and clean package-consumer tests. The
native adapter has host tests and firmware links on ESP32-P4 and ESP32-S31
with ESP-IDF v6.1.1 at `051e4c4eb20346e043cdd47bc388fde75ff8af63`.
S31 evidence covers RMII link fixtures only. S31 MII is untested.
Check the [device table](variants.md#software-admission) for exact revisions,
interfaces, and media. The [coverage matrix](feature-coverage.md) identifies
implemented procedures, executing tests, and their source or fixture gates.

## Open software decisions

| Scope | Evidence needed |
| --- | --- |
| DP83826I/E, revision 1 | Verify reversible deep power-down, including the shared `0x0428` composition, SMI and clock readiness, and restoration. Resolve gated pin activation and clock mux encodings, the IOCTRL example, legal RX gain, and 100 Mbit/s COUNT100 composition and stop. Confirm the original SFD detection reference to reserved `RXFCFG1[13]` with TI. [Coverage and source gates](feature-coverage.md#dp83826ie-source-gates) |
| DP83826AI/AE, revision 4 | Resolve reversible deep power, COUNT100, pin 31 mux, and the Strap11 Fast Link Drop discrepancy for the A-generation. [Device limits](variants.md#a-generation-software-scope) |
| DP83825I, revision 0 | Resolve the `0x000C`/MISR1 interrupt-enable relationship, `CDCR[14]` calibration completion and recovery, and independent DSP control ranges and encodings. [DP83825I evidence gaps](feature-coverage.md#dp83825i-standalone-dsp-controls-and-evidence-gaps) |
| DP83822I/H/IF/HF, revision 0 | Resolve deep-power recovery and restoration of opaque recipe settings. Confirm FX/RGMII applicability for IF/HF. [DP83822 procedures](feature-coverage.md#dp83822-procedures) |
| ESP32-P4 and ESP32-S31 with ESP-IDF v6.1.1 | Reusable native teardown needs a public fence that proves the MAC RX task has released the mediator and callback context before freeing them. The current route retains installed resources until restart. A numeric runtime bound also needs a measured workload with bounded scheduling, logging, and controller service. [RX lifetime](esp-idf.md#rx-lifetime-gate) · [Timing](esp-idf.md#timing-declarations) |

## Hardware validation

**Physical qualification has not started.** The [RMII link fixtures](esp-idf.md#pinned-emac-decisions-by-target)
for P4 and S31 leave timing and levels, clock margin, sustained traffic and
MAC behavior while PHY reset stops the 50 MHz reference unmeasured.
Keep the hardware gates closed until wiring, mirror, straps, power, console
and chip revision match the identified assembly. For USB Serial/JTAG, verify
reset-silent attachment, stalled output and input recovery across physical
reconnection on the actual host and board. [Console limits](cli.md#console-service)

The [P4X and S31 wiring records](board-profiles.md) support address 0,
ENHANCED mode and both swaps by design. The P4X fitted stepping is still
unconfirmed. Record it before enabling Ethernet, even with minimum v3.0
selected. Verify the as-built R21/C24 reset pulse, both supplies, 25/50 MHz
clocks, strap levels and CR3 after reset. Leave PHY_INT_N undriven.
Check the locally administered Ethernet MAC address on S31.

The [P4X and S31 fixture table](hardware-validation.md#p4x-and-s31-fixtures)
tracks first boot and identity, RMII levels and clock margin, bidirectional
100/full traffic, PHY reset with the MAC stopped, link flaps and DHCP.
Both boards need [CR3 readback after every reset](hardware-validation.md#cr3-after-reset).
All are NOT RUN. The [wrong-mirror experiment](hardware-validation.md#wrong-mirror-experiment)
is also NOT RUN and requires separate approval, isolation and image restoration.

The first identified fixture must match the as-built ESP32-P4 and
DP83826IRHBR assembly to the intended
firmware, pin map, clocks, straps, reset, console, peer, and exact authorized
operations. Start with one instrumented cold boot. Boot, link, traffic,
recovery, and feature and timing decisions remain pending for their respective
fixtures. [First physical run](hardware-validation.md#first-physical-run)

The hardware guide records the first bring-up sequence, all 19 decisions,
and the evidence required for each. Optical, alternate RMII roles, and
interrupt qualification require the appropriate part and wired fixture. The
application owns its networking, EtherCAT timing, and power delivery.
[Hardware case inventory](hardware-validation.md#boot-link-and-recovery-case-inventory) ·
[Feature and timing cases](hardware-validation.md#feature-medium-and-timing-qualification)

## Verification records

Windows offline fixture reliability remains open. The December 27 simulated
run covered the previously failing serial, campaign, feature, soak and
interruption cases without reproducing the failures. The earlier runs lack
the timing evidence needed to distinguish a device reply from a delayed
worker, file publication, close or process timeout.

For a [copied component](packaging.md#copying-the-native-component), check
the exact archive against the intended driver commit. Require both the
extracted example and the independent `dp8382x_copy` link for each target.
These checks cover the files, dependencies and linked images. The consumer
still owns [network setup, stop and recovery](esp-idf.md#consumer-checklist)
and must retain installed resources until restart.

See [GitHub Actions](https://github.com/janhavelka/DP8382x/actions/workflows/ci.yml)
for the hosted result on a particular revision. Use the [contributor workflow](../CONTRIBUTING.md)
for local verification. Record host, portable/package, firmware link, CI and
physical results separately and identify the tested revision and environment.

The initial implementation began at `5e148fffde074b85fadc15d8ff66fe2c77111036`.
Its last acceptance on `2b5dcdfa7e8040cfe96ebf763b4f9bedf6092eea` passed
656 Release host tests and both clean archive consumers. Pinned ESP-IDF v6.1
checkout and extracted firmware links are recorded for the unchanged build
inputs at `3c1291d491eee7d2451d64d5c4c8d4c5d0805b73`. That evidence is tied to
those revisions. The archived reports preserve exact toolchains, artifacts,
earlier CI outcomes, and fixture decisions.
[Initial acceptance](https://github.com/janhavelka/DP8382x/blob/fdf78f97948c3e97c116de21b2c7e84c44b68810/docs/reports/implementation/80-final-integration.md#phase-d-acceptance) ·
[Implementation ledger](https://github.com/janhavelka/DP8382x/blob/fdf78f97948c3e97c116de21b2c7e84c44b68810/docs/implementation-progress.md) ·
[Original implementation prompts](https://github.com/janhavelka/DP8382x/tree/fdf78f97948c3e97c116de21b2c7e84c44b68810/docs/prompts)
