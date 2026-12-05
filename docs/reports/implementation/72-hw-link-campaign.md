# Prompt 72 — Boot, link and recovery qualification

## Fixture decision, 5 December 2026

**BLOCKED. Physical cases executed: 0.** The proposed first assembly pairs
ESP32-P4NRW32X with DP83826IRHBR. No serial-numbered assembly, as-built
revision, measured rails/straps/clocks/reset, qualified serial path, named
peer/cable or grant for attachment, power, flashing, resets, faults or
traffic was identified. The expected address 0 and ENHANCED revision 1
come from the board profile and part source. Neither is a live observation.
No other grade or medium has an admitted fixture. The lead retained fixture
admission and interpretation on clean entry `main` at
`944df8eacc39d36574f080ebe3ddc0dce13e2030`, tracking `origin/main`.

The [first-run procedure and case inventory](../../hardware-validation.md#first-physical-run)
extend the existing campaign contract, including Q5/Q10/Q11/Q13/Q14/Q15,
bounded flaps, management faults, raw frames and a finite local IP trial.
The next physical case is a single instrumented basic-image cold boot after
the fixture owner closes the gates. First match the flashed image to the
assembled wiring and record the earlier boot cookie. Capture power through
the first valid MDIO read and reserve request 1 for the new session.
Unexpected ID, failed timing, missing peer observations and unproved
restoration remain attached to the affected case.

## Board, parts and SDK evidence

- The board sibling `EasyEDA/ESP32P4X-EasyEDA-PCB` had a clean worktree
  at `d2b19f6722ae3a1e9674b69b083766db884926da`, 46 commits behind its
  locally recorded `origin/main` at `dfd37301c39bc69a58be155048b843f150c6cdf4`.
  The latter ref contains `current/2026-11-16f-mcu-gnd-dsi-usb/final/erc-and-netlist.json`.
  Its embedded component pin map places U1.93 on RX_CLK, U1.98 on MDC,
  U1.104 on MDIO and U1.80 on RST_N. These are GPIO50/54/0/39 in the
  same ref's `docs/ethernet-mcu.md`. Only L1.2 and L3.1 connect to net
  `3V3`. U5.4–7 connect to ETH_TD_P/M and ETH_RD_P/M in that order.
  `docs/open-questions.md` items 1 and 64 retain the supply and mirrored
  pair questions. Pin 21 reaches the R19 pull-up/test point without a P4
  GPIO. These are saved design records. Recheck the as-built board.
- The two P4 examples use `examples/esp_idf/basic/main/BoardConfig.h` with
  44/40/39/54 and closed Kconfig defaults. `BuildIdentity.cmake` and both
  application entry points supply Git, SDK and board identity to the shared
  console. Direct SDK PHY register writes suggested by the board note would
  bypass the owner. Require the admitted typed mirror configuration and
  verified replay. A profile applying flags 0 cannot verify mirrored wiring.
- The pinned SDK checkout at `C:\esp\v6.1\esp-idf` was clean for tracked
  superproject files at `fff9895c82d744c7237be8847347bdd1b07c6643`.
  `components/esp_hal_emac/esp32p4/emac_periph.c` admits both clock inputs.
  `components/esp_eth/src/esp_eth.c::esp_eth_stop` can change FSM/link state
  before STOP posting. Check actual event delivery separately and retain
  installed resources. Q13 reusable RX teardown remains software-blocked.
  A new target build uses `scripts\idf.cmd` and requires the matched board
  configuration. The existing links have their own [prompt 71 receipt](71-ci-checkpoint.md#phase-d-final-verification).
- Part-specific acceptance uses the [identity records](../../identity.md),
  [reset intervals](../../initialization.md#board-readiness-and-ownership)
  and [pinned-source comparisons](../../reference/library-evidence.md).
  Preserve the 826 hard-reset release/strap uncertainty, raw forced PHYSTS,
  untracked FX status and 825 A140/A150 discrepancy until measured. No
  ledger procedure has implementation stage 72. No part policy changed.

## Runner evidence and conventions

Prompts 48–52 supply the protocol decoder, exclusive TXT/JSON reservation
and replay, qualified bounded serial attachment, case selectors, typed
fixture grants and bounded soak/interruption handling. The checked paths
were `tools/dp8382x_hil_{runner,protocol,artifacts,serial,campaign,soak}.py`,
`examples/common/Dp8382xCli.cpp` and `test/cli/CMakeLists.txt` with its
compiled fixture registrations. The existing [runner guide](../../hil-runner.md#files-and-exit-status)
owns the schema. Preserve failures and interrupted prefixes. Require length,
SHA-256, identity, boot/request/nonce and terminal correlation, worst-case
verdict and durable publication. Stale, duplicate, truncated or skipped-only
evidence cannot qualify a case. Keep external measurement or authorization
references in the existing fixture record.

Both sibling I2C worktrees were clean on `main`. Reopened their `AGENTS.md`,
`include/<library>/<library>.h`, `src/<library>.cpp` and
`examples/01_basic_bringup_cli/main.cpp` for cached health and CLI identity.

| Sibling and revision | Evidence rule used here |
| --- | --- |
| TCA9548A `63b356afd6cb90642628e407548cacea3851aa96` | `tools/test_hil_artifacts.py::ArtifactTests` and `tools/tca9548a_hil.py` retain host provenance, distinguish a dry run and detect incomplete evidence. Preserve those distinctions with the PHY runner's two-file protocol. |
| MB85RC `a9a83cafd6cd84cd41e7233332e854d9c32cde47` | `tools/hil_runner.py::payload_failure_reason/strict_failure_reasons` and `tools/test_hil_runner.py` require complete operation payloads and explicit restore evidence. Use fresh verified PHY readback and independent peer/owner restoration. Memory scratch writes have no role in this campaign. |

## Focused checks on Windows, Python 3.12.10

The clean-entry runner executed one simulated cold boot using the wrapper's
existing Release fixture. From the repository root:

```powershell
$fixture = 'C:/esp/build/dp8382x-loop/local-verification/host/test/cli/dp8382x_cli_fixture.exe'
$case = @('--suite','campaign','--case','cold-boot','--target','host','--backend','sim-mdio',
  '--variant','DP83826I','--interface','RMII','--address','1','--clock','simulated',
  '--console','host-stdio','--baud','0','--firmware-prefix','abcdef0','--operating-mode','enhanced',
  '--polling','concurrent','--board','compiled-fixture','--authorization','offline-simulation',
  '--power-record','simulated-power','--previous-boot','1')
python -B -S tools/dp8382x_hil_runner.py run-fixture $fixture @case --fixture-identity abcdef0 --out-dir build/p72-b --run simulated-cold-boot
python -B -S tools/dp8382x_hil_runner.py verify-artifacts build/p72-b/simulated-cold-boot.json
python -B -S -m unittest discover -s test -p test_hil_artifacts.py -q
python -B -S -m unittest discover -s test -p test_hil_protocol.py -q
```

Use a fresh run name for repetition. The saved pair reports PASS in
`host_protocol` scope, 13 commands, boot 128291859, first request 1,
simulated firmware prefix `abcdef0`, tree unknown, and no required
restoration. Replay confirmed 4,490 transcript bytes, SHA-256
`9fef6d6286c04a1a57f1a6fa6093c82fcbcacb79e04da96037148668e14b248c`.
All 12 artifact and 15 protocol tests passed. No serial port was opened.
The basic-image `run-serial --dry-run` also accepted the first-case
arguments with synthetic declarations, `--clock rmii-ext-50MHz` and the
30 s session, 20 s active, 3 s cleanup and 2 s finalization defaults.
It returned `executed: false` and produced no run files.

Two fresh read-only reviewers used the current model for independent board
admission and campaign/measurement review. The lead checked the basic clock
label against `main.cpp`, CR1[5] against the forced-mode decision, and RX
classification against the raw owner. The guide now specifies all three.

| Layer | Phase b evidence |
| --- | --- |
| Host | **PASS** for the focused offline checks above. The wrapper owns native acceptance. |
| Portable/package consumers | **NOT RUN** on this documentation checkpoint. Both passed on the prompt 71 CI revision. |
| SDK link | **NOT RUN** on this checkpoint. The three hosted P4 BIN/ELF pairs in artifact 15843706151 were verified for the prompt 71 revision. |
| Remote CI | **NOT RUN** here. All six jobs passed on `9dbea9972dc41058bcfbad81177cd6cb1544c27b`, run 47338367682 attempt 1. |
| Physical | **BLOCKED / NOT RUN**. No fixture operations, packet captures, electrical measurements or physical result bundles. |

The README, changelog, hardware and runner guides, both P4 example guides
and progress row carry the qualification decision. Doxygen, firmware, tests
and CI definitions retain their existing behavior. The wrapper owns this
checkpoint's commit, push and synchronization receipt.

## Phase c independent review, 5 December 2026

Two fresh read-only reviewers inspected the phase b diff from `944df8e` to
the synchronized `main` checkpoint `7eb7537e099bb81b26c3cf22f1a51cb2dc8cec83`.
The fixture reviewer confirmed the saved netlist and the observations for
Q5/Q10/Q11/Q13/Q14/Q15. The shared `BoardConfig.h` now names the November 4
netlist used for its constants. The runner reviewer traced the stock raw
frame path through `FramePort.cpp` and the owner application's EtherType
counts. The guide now requires matching payload bytes or full-payload
digests across wire and application handoff for an exact-payload claim.
The finite local IP trial still needs a peer capture during a running interval.

The lead checked both findings, the basic application's initialization and
stop/start sequence, the CLI crossover flags and the runner's profile checks.
First-boot authorization must cover the image's automatic reset, MDIO
configuration, Ethernet lifecycle and DHCP traffic. Compare the returned
mirror settings with the as-built profile. Stock copper mode and fault
targets clear both swaps. The first proposed case remains **BLOCKED**.

On Windows, `verify-artifacts build/p72-b/simulated-cold-boot.json` again
returned **PASS (host protocol)**. The serial dry-run rejected an abbreviated
revision supplied to `--firmware`. The same cold-boot plan with a full synthetic
Git ID returned `executed: false`. A comparison with `git show HEAD` confirmed
that only Doxygen comments changed in the header. `python -B tools/check_doxygen.py`
passed with 326 HTML pages and two rejected negative fixtures.
Physical runs: **0**. Phase d requires the wrapper acceptance receipt for
the corrected revision. SDK link, portable/package consumers and remote CI
were **NOT RUN** in this review.
