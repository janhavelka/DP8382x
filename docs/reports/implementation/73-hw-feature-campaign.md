# Prompt 73 — Feature, medium and timing qualification

## Phase b, 5 December 2026

**BLOCKED. Physical cases executed: 0.** No identified fixture meets the
part, wiring, instrument, firmware and exact-operation grant for a physical
row. The execution set remains PARTIAL. The lead retained fixture admission
and interpretation on clean `main` at
`a38b6bba3708ca3fb27625f32b43c7c332ecb668`, verified equal to
`origin/main` by the wrapper. No ledger procedure has implementation stage 73.

The [decision matrix](../../hardware-validation.md#exact-part-decision-cases)
covers Q1/Q2/Q3/Q4/Q6/Q7/Q8/Q9/Q12/Q16/Q17/Q18/Q19. It uses the existing
per-selector diagnostic, control, optical and grade-specific tables. Each
physical trial requires a bounded stimulus, an independently observed
quantity and a restoration verdict. Raw RXFS SFD-error acquisition remains
available. Configuring an SFD detection control still needs exact-part TI
clarification of the reserved RXFCFG1[13] reference.

The first candidate after [prompt 72 board admission](72-hw-link-campaign.md#fixture-decision-5-december-2026)
is Q4 on the original revision-1 DP83826IRHBR in ENHANCED copper RMII mode.
Match the as-built board and flashed image, qualify a reset-silent console
and decode MDC/MDIO at the PHY. Obtain a grant covering the maintenance
write to the common blink rate and restoration on every affected LED route.
Save both direct and MMD entry words. If their documented controls agree,
apply a different legal blink code through MMD, then restore its saved
blink field. Both routes need readbacks after each change. Restore any
managed pin profile and verify its trust.
[Q4 procedure and CLI commands](../../hardware-validation.md#q4-ledcr-comparison-and-restoration)
Before a runner trial, qualify a replayable Q4 plan for the exact route.
The stock runner has no Q4 selector.

## Current sources and fixture decision

- The saved board checkout `EasyEDA/ESP32P4X-EasyEDA-PCB` was clean on
  `main` at `d2b19f6722ae3a1e9674b69b083766db884926da`, 46 behind the
  local `origin/main` at `dfd37301c39bc69a58be155048b843f150c6cdf4`.
  Reopened that ref's `current/2026-11-16f-mcu-gnd-dsi-usb/final/erc-and-netlist.json`
  and `docs/ethernet-mcu.md`. U5.30 is LED0/Strap2 on PHY_GREEN. U5.21
  shares R19.1, with R19.2 on PHY_VDDIO_3V3. U1's REF_CLK/MDC/MDIO/reset
  pins map to GPIO50/54/0/39. The examples' shared `BoardConfig.h` selects
  44/40/39/54. The 3V3 feed, mirror configuration, actual LED/strap
  loading and IRQ access still need independent electrical evidence.
- The [accepted predecessor](72-hw-link-campaign.md#phase-d-acceptance-5-december-2026)
  supplies two board-disabled P4 image pairs built from clean `414a038`
  with ESP-IDF v6.1 at `fff9895c82d744c7237be8847347bdd1b07c6643`.
  Both example entry points use UART0 and CONFIG_ESP_CONSOLE_UART_BAUDRATE,
  115200 in both accepted sdkconfig files. Verify the actual transport and
  baud for every firmware case. The simulated trial below uses host-stdio
  with baud 0. No image was flashed or matched to an as-built assembly.
- Checked the local original SNLS647I §7.6, table 8-39 and the LED and
  wake field descriptions against [the feature source record](../../reference/library-ti-features.md).
  SNLA428 table 2-1 and the datasheet raw tuning are separate Q7 trials.
  SNLA423A's original-part reverse/analog procedures include digital restart.
  SNLA266B requires the selected scope, fixture, loads and template for a
  compliance result. Its 100 Ω informative TP_IDL test does not close Q19.
  No exact-part clarification resolving the reserved SFD reference is recorded.
- Reopened `examples/common/Dp8382xCli.cpp` and the command tables,
  both P4 `main.cpp` entry points, `tools/dp8382x_hil_campaign.py`
  (`feature_gate`), its diagnostics and controls modules, the artifact
  verifier, `test/test_hil_features.py` and `test/cli/CMakeLists.txt`.
  A native feature session stops before stimulus. A stock case ID, host
  fixture grant or operator-supplied label cannot supply the physical route.
  Reviewed the SDK launcher and CI definition. Prompt 71 retains the sole
  remote run for this execution.

Both sibling I2C worktrees were clean on `main`. Reopened each `AGENTS.md`,
`include/<library>/<library>.h`, `src/<library>.cpp` and
`examples/01_basic_bringup_cli/main.cpp` for ownership and cached health.

| Sibling and revision | Runner evidence applied |
| --- | --- |
| TCA9548A `63b356afd6cb90642628e407548cacea3851aa96` | `tools/test_hil_artifacts.py` and `tools/tca9548a_hil.py` retain host provenance, distinguish a dry run and detect incomplete evidence. Use the PHY runner's paired transcript and replay schema. |
| MB85RC `a9a83cafd6cd84cd41e7233332e854d9c32cde47` | `tools/hil_runner.py::payload_failure_reason/strict_failure_reasons` and `tools/test_hil_runner.py` require complete acquisition and explicit restoration. Apply those requirements to the PHY and the independently changed peer/fixture. The memory scratch-write procedure is specific to the FRAM. |

Two fresh read-only reviewers used the current model for independent silicon
and fixture/runner review. The lead checked their findings against SNLS647I
§7.6 and table 8-39, the cable preflight, pin trust contract, CLI grammar
and runner admission. The matrix now distinguishes valid link-down TDR from
inconclusive captures, specifies controlled RXDV/error intervals and MDIO
read delay, and records the Q4 replay and pin trust gates.

## Focused offline checks

On Windows with Python 3.12.10, the wrapper's existing Release fixture
completed `wol-magic` and its required restoration. Fresh TXT/JSON replay
passed in `host_protocol` scope. The pair contains 39 commands and 17,814
transcript bytes, SHA-256
`f5271563c012e234723db2f65600c5c0bbf7400790081f39fc4eec852dedd97b`.
The JSON records runner revision `a38b6bba3708ca3fb27625f32b43c7c332ecb668`
with `tracked_tree=dirty` at execution. The compiled fixture reports
synthetic firmware prefix `abcdef0`, unknown SDK/tree, DP83826I, RMII,
address 1 and boot 1713212956.

```powershell
$fixture = 'C:/esp/build/dp8382x-loop/local-verification/host/test/cli/dp8382x_cli_fixture.exe'
$case = @('--suite','campaign','--case','wol-magic','--target','host','--backend','sim-mdio',
  '--variant','DP83826I','--interface','RMII','--address','1','--clock','simulated',
  '--console','host-stdio','--baud','0','--firmware-prefix','abcdef0','--fixture-identity','abcdef0',
  '--operating-mode','enhanced','--polling','exclusive','--board','compiled-fixture',
  '--authorization','offline-simulation','--reinitialize')
python -B -S tools/dp8382x_hil_runner.py run-fixture $fixture @case --out-dir build/p73-b --run simulated-wol
python -B -S tools/dp8382x_hil_runner.py verify-artifacts build/p73-b/simulated-wol.json
$groups = @('FeaturePlanTests','CompiledFeatureTests.test_primary_partial_capture_and_separate_stop',
  'CompiledFeatureTests.test_retained_irq_prefix_and_failed_stop',
  'CompiledFeatureTests.test_successful_typed_stop_does_not_cover_failed_link_readback',
  'CompiledFeatureTests.test_timeout_with_output_pressure_keeps_primary_and_releases_cable')
python -B -S test/test_hil_features.py --fixture $fixture --work-dir build/p73-b/checks @groups -v
```

Use a fresh run basename when repeating the first command. All eight
focused tests passed. They check selector inventory, dispatch, native
admission, partial acquisition, failed stop, readback and timeout handling.
The inventory check accounted for all 19 decisions in audit section 8,
with six in prompt 72 and thirteen here. `python -B tools/verify_references.py`
passed for 29 payloads, 27 extracts and 2,760 local links in 296 Markdown
files. All 14 newly added heading links resolved in a separate check.
`python -B tools/verify_ledger.py` and `git diff --check` passed.
`python -B -m unittest discover -s test -p test_p22_ledger.py -q` passed
17/17 with original-PDF comparison. The analogous `test_cli_coverage.py`
discovery passed nine tests and skipped the registered CTest comparison
which requires the combined portable and pinned-driver build.

| Evidence layer | Phase b result |
| --- | --- |
| Host | **PASS** for the focused offline tests and artifact replay. Current native acceptance belongs to the wrapper. |
| Portable/package consumers | **NOT RUN** here. Previous accepted results belong to `414a038`. |
| Pinned driver on host and SDK link | **NOT RUN** here. Prompt 72 passed 409/409 driver tests and both P4 links at `414a038`. Repeat both layers on the prompt 73 phase d acceptance revision. |
| Remote CI | **NOT RUN** here. Six jobs passed at `9dbea9972dc41058bcfbad81177cd6cb1544c27b` in run 47338367682, attempt 1. |
| Physical | **BLOCKED / NOT RUN** for every row. No port, power, packet, instrument or firmware operation. No physical artifacts. |

README, CHANGELOG, the feature matrix, hardware/runner guides and progress
row carry this disposition. The example guides, library code, Doxygen,
public API and CI workflow need no edits because their behavior and board
admission are unchanged. Phase c reviews the checked diff. For phase d,
use the wrapper's exact-revision native acceptance receipt, repeat the
offline checks above and the [pinned-driver, consumer and checkout SDK checks](72-hw-link-campaign.md#phase-d-acceptance-5-december-2026)
with new prompt 73 build directories. Use `scripts\idf.cmd` and short
owned directories under `C:\esp\build\dp8382x-loop` for both P4 images.
Keep the physical gate open until an identified fixture yields measurements.

## Phase c independent review, 5 December 2026

Two fresh read-only reviewers examined the seven-file change from
`a38b6bb` to synchronized `main` at
`4cf89be4d7111789df1e247034ec13f88311e9d5`. One checked all thirteen
silicon decisions against audit section 8 and the TI sources. The other
traced fixture admission, the raw LEDCR commands, managed pin trust and
the recorded WoL run through the artifact verifier. Both used the current
model to check evidence across the procedure and its implementation.

The Q4 procedure previously saved only the direct LEDCR word. If the two
routes addressed different state, that word could restore the wrong MMD
blink value. The revised procedure compares the stable fields before any
update, saves the indirect blink bits for restoration, and checks both
routes after the change and after restoring. The lead checked
`DP8382x::modifyMmd`, the shared CLI and SNLS647I table 8-42. Bits
10:9 apply to every LED using the common blink rate. The fixture grant
must cover those outputs. Q3 now requires a captured neutral write because
the WoL owner can skip an unchanged configuration.

The review confirmed the link-down precondition and independent distance
reference for Q7, the RXDV and error-count controls for Q16, and the
separate PHY input and output limits in SNLS647I section 7.6. For the
phase b WoL run, the artifact identifies the runner tree as dirty and the
synthetic firmware tree as unknown.

**Host PASS.** On Windows, the eight focused runner checks above passed
with `--work-dir build/p73-c/checks`. Replaying
`build/p73-b/simulated-wol.json` returned `PASS (host protocol)` and the
transcript matched the recorded digest. The case inventory accounts for
all 19 audit decisions across prompts 72 and 73. The reference checker
passed for 29 payloads, 27 extracts and 2,762 links in 296 Markdown files.
All 18 added heading links resolved. Ledger validation and whitespace
passed. CLI coverage passed nine tests and skipped the combined-build
registration check in standalone discovery. Native acceptance,
portable/package consumers, pinned-driver host tests and both P4 links
await phase d on the corrected revision. Remote CI remains at the prompt 71
SHA. **Physical BLOCKED / NOT RUN, zero cases.**

## Phase d acceptance, 5 December 2026

The feature, medium and timing campaign inventory and software readiness
are accepted at `3e6ccfbb55471338a0f4f4f26145f59c273be6b0`. The wrapper
verified that clean `main` matched `origin/main`. **Prompt 73 remains
BLOCKED. Physical cases executed: 0.** All thirteen decisions still need
measurements, and the execution set remains PARTIAL.

| Layer | Result on the accepted revision |
| --- | --- |
| Native host | **PASS**, 656/656 CTests. The Windows wrapper receipt `local-checks/20261205-023527-acceptance-97332/receipt.json` records clean source and successful whitespace, configure, build and test checks. |
| Pinned driver on host | **PASS**, 409/409 CTests. The standalone Ninja Release build used GCC 15.1.0, the pinned ESP-IDF sources and host fakes. |
| Simulated WoL | **PASS** for the primary and required restoration in `wol-magic`, the fresh two-file replay and all eight focused runner checks. The saved phase b pair also replayed successfully. |
| Portable/package consumers | **PASS**, 2/2 tests-OFF consumer CTests. The archive matched all 174 expected files at the accepted revision. The extracted application and relocated installed consumer both built and ran. |
| SDK link | **PASS** for basic and raw owner on ESP32-P4, ESP-IDF v6.1 at `fff9895c82d744c7237be8847347bdd1b07c6643`, RISC-V GCC 15.2.0. Both images contain the accepted revision. Both identity headers record a clean tree. Both configurations select UART0 at 115200 baud and keep the board gate closed. |
| Remote CI | **NOT RUN** for prompt 73. The six passing jobs belong to `9dbea9972dc41058bcfbad81177cd6cb1544c27b`, run 47338367682, attempt 1. [Prompt 71 receipt](71-ci-checkpoint.md#phase-d-final-verification) |
| Physical | **BLOCKED / NOT RUN** across all parts, media and timing cases. No instrument or bench operations or physical artifacts. |

The [focused offline commands](#focused-offline-checks) used
`build/p73-d`, run name `accepted-wol` and work directory
`build/p73-d/checks`. The JSON records the clean runner revision above,
boot 1701724654, and synthetic host firmware `abcdef0` with unknown SDK
and tree. It reports DP83826I, RMII, address 1, simulated MDIO and
host-stdio with baud 0. The independent replay verified all 39 commands
and the 17,814-byte transcript, SHA-256
`7f53d468eb35f6a4f55c21b7f7bbddc2bd7b23ef81600e876647c3e0a1217d74`.
Ledger validation and all 17 DP83822 ledger checks passed. Standalone CLI
coverage passed nine tests and skipped its combined-build registration check.

The [pinned-driver, consumer and packaging commands](72-hw-link-campaign.md#phase-d-acceptance-5-december-2026)
used fresh `build/p73-d/pinned-host` and `build/p73-d/consumer`
directories and `build/p73-d/DP8382x.tar.gz`. The host toolchain was
CMake 4.0.1, Ninja 1.12.1 and Python 3.12.10. The archive SHA-256 was
`aee486ce7433d217066010dec73d400b741c4b87d409799d21857a5a0b729f6c`.

The initial SDK revision checks stopped at Git's ownership check for the
side-by-side checkout. The retries used process-local `safe.directory`
entries for the pinned SDK and its OpenThread submodule and the
[verified cached clangd archive](../../../scripts/README.md#windows-activation-with-an-unreadable-esp-clangd-installation).
Each link used `scripts\idf.cmd -C examples/esp_idf/<app> -B <dir> --no-ccache -D IDF_TARGET=esp32p4 -D SDKCONFIG=<dir>/sdkconfig reconfigure build`.
The build logs and offline esptool image reports are in `build/p73-d/sdk/`.
Both checksums and image validation hashes passed. Each embedded ELF digest
matched the separately hashed ELF file.

| Application | Build directory | BIN bytes | BIN SHA-256 |
| --- | --- | ---: | --- |
| Basic | `C:/esp/build/dp8382x-loop/73db` | 799280 | `fb803af2c73d88ba68a307a06b13343b7fa039abfcf559d0f48aded5a6372b43` |
| Raw owner | `C:/esp/build/dp8382x-loop/73do` | 677712 | `80a5778401bb2b0fb502c055739719f4a88d6b34de864aa945acc9a43d5dc294` |

Two fresh read-only reviewers checked the campaign artifacts and build
receipts independently. The lead verified the final images and both owner
gates. The first proposed feature trial remains [Q4](../../hardware-validation.md#q4-ledcr-comparison-and-restoration)
after an instrumented cold boot. It requires an identified electrically
verified DP83826IRHBR assembly, matched image and console, released LED
routes, a qualified replayable acquisition plan, decoded MDIO and an exact
grant covering the common blink setting and restoration. Programming an
SFD detection control still needs exact-part TI clarification of the
reserved RXFCFG1[13] reference.
