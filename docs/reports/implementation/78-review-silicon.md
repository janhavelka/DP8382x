# 78 — Independent silicon and configuration review

## Phase b findings

Five defects reproduced against the clean source at
`ea8430b888d8fbc8bb9f8e4813acb9401c89eea2` on 11 December 2026.
The fixes below have executing host regressions. Phase c reviewed the
integrated patch. Phase d accepted the fixes on clean, synchronized `22010f6`.

The wrapper supplied clean, equal `main` and `origin/main` at entry. The
two-file prompt 77 closeout is `e6dfaa3fba64791a349f314550211b61de26cc2a`.
The next commit changed only release guidance in AGENTS.md. Prompt 77's
656-test acceptance receipt belongs to `7405573`. The original execution
base remains `5e148fffde074b85fadc15d8ff66fe2c77111036`.

The [feature matrix](../../feature-coverage.md) supplies the denominator.
The primary ledger covers 97 registers, 35 features and 52 procedures. The
A comparison covers 79 detailed tables and 52 procedures. DP83825I has 101
detailed tables and 33 procedures, and DP83822 has 142 detailed tables and
31 procedures for four declarations. Ownership and test routes come from
55/56/59/61/67. No procedure has implementation stage 78. This review sampled
the rows below against the PDFs, public headers, implementation and tests.
The 75–77 reports supply the previous claim, API and maintenance audits.

Two fresh read-only reviewers worked in parallel on the entry revision, using
the session model for exact-part interpretation and failure-state reasoning.
One reviewed identity, link and destructive evidence. The other reviewed
cable procedures, timing and restoration. The lead checked their four
findings against the tables and the running code, found the fifth during the
crossover audit, and owns the fixes, documentation and wrapper request.

| Severity and exact scope | Input, observed defect and verified correction |
| --- | --- |
| High · DP83826I/E, BASIC and ENHANCED · SNLS647I table 8-19 | `readLinkStatus` saw BMCR `8000` and still published a fresh sample after the collector withdrew initialization. It now stops after the first eight frames, returns `DEVICE_INVALIDATED`, leaves the output untouched and stales the cache. The native journal still reports agreement loss and requires stop. `test/link.cpp::failures` and `test/esp_idf/host/native.cpp::observationResetTrust` check the old time/value, administrative DOWN and no further I/O. |
| Medium · DP83826I/E copper · SNLS647I tables 8-20/34 | With BMSR `0034` and PHYSTS `0055`, the first BMSR read cleared PHYSTS[6] before the driver captured it. Both copper bookends now read PHYSTS first. `readPlan` and `failures` in `test/link.cpp` verify the literal ten-read order, both BMSR samples and the retained mirror when the first BMSR fails after consumption or controller release fails. All admitted copper parts can use the same order. |
| Medium · DP83825I rev 0, RMII copper · SNLS638C tables 7-13/19 | BMCR `2000`, CR2[5] set and stable PHYSTS `0005` previously yielded unknown duplex. This part defines bits 2 and 1 as live duplex and speed. `src/DP8382xLink.cpp` now publishes local 100/full with pause invalid and rejects changed mode bookends. `p25_link_forced` also exercises 10/full against a contradictory BMCR. The native adapter retains prompt 39's explicit pre-mutation rejection of extended forced half duplex. |
| High · DP83822I/H/IF/HF copper ALCD · SNLS505H tables 8-2/50/66/67 | Between command acceptance and final link checks, a failed BMSR read could consume link-low. A later up/up bookend then marked the gain sample fresh. The collector now retains `linkHistoryLost` for that command. The terminal result is `RESULT_NOT_AVAILABLE`, with raw gains, no invented observed drop and cleanup owed. `test/p22_cable.inc::p22Cable` distinguishes a possibly consumed read from an error with no read effect. The CLI shows the uncertainty and the runner rejects a claimed fresh capture with that flag set. Older schema-1 status records remain replayable. |
| High · DP83826I/E/AI/AE, forced-mode admission · SNLS647I table 8-28 and SNLS783A table 8-29 | With verified AN on and CR1[5] off, a speed-only `modifyBasicControl(2000h,2000h)` could write forced mode after the live BMCR changed to zero. The same locked read now guards the write when admission depends on preserving AN. A mismatch retains the observed BMCR, withdraws profile trust and leaves desired AN intact. The write is unattempted and creates no cleanup debt. `test/native_restart.cpp::basicControl` verifies this case and the accepted explicitly enabled or preserved AN paths. |

### Other sampled rows and source dispositions

- **Identity and interface.** The declared ordering grade selects a profile in
  `src/PartTable.h`. The two returned ID words must independently match it.
  Original and A generations share BASIC/ENHANCED model IDs 11h/13h with
  revision 1/4 respectively. DP83825I admits `2000:A140` from SNLS638C table
  7-6. DP83822 shares `2000:A240` across I/H/IF/HF. Those shared words
  do not distinguish the ordering grade. SNLS505H sections 4 and
  7.4.6 restrict optical operation to IF/HF and forced 100BASE-FX. The
  strap/CR2 checks, IF/HF MII/RMII paths and FX/RGMII source gate remain in
  force. See [variant admission](../../variants.md).
- **Reset, timing and startup.** SNLS647I p. 15 places RESET_N 25 µs in
  MIN, reset-to-SMI 2 ms and power-up-to-SMI 50 ms in MAX, and FLP
  1,500 ms in NOM. These columns set different expectations for the board
  and operation budgets. The init owner submits literal PCS `00=8000`,
  HARD `1F=8000` or RESTART `1F=4000`, refreshes identity/straps and
  restores owned settings. The original and A 10BASE-Te procedures require
  vendor 31:030E=`4A40` (SNLS647I p. 40, SNLS783A p. 41).
  DP83825I skips that write and checks its RMII role. The pinned TI RTOS
  source accepts the original model/revision pair and programs Auto-MDIX,
  but its reset-completion read uses a bit mask as an address. The local
  reset owner polls 1Fh. [Pinned TI source](https://github.com/TexasInstruments/ethernet-rtos-drivers/blob/94bf4343004732983b0b8e1eec123d88ff70453b/rtos_drivers/src/dp83826.c)
- **Negotiation and checks of observed state.** ANAR[13] must stay zero on
  original/A DP83826 and DP83825I (SNLS647I p. 57, SNLS783A p. 58,
  SNLS638C p. 42). SNLS505H table 8-5 admits local fault on DP83822 copper.
  Partner ALNPAR[13] remains independent. `_configurationBatch` uses selector
  1, abilities in bits 8:5 and pause in bits 11:10, and clears local next-page
  after a bounded exchange. The page owner retains the consumed indication
  when payload acquisition fails. `test/negotiation.cpp` exercises the final
  writes and page bounds. The 16 independent pause combinations in
  `test/link.cpp` also require a coherent full-duplex result and matching
  PHYCR RX/TX evidence. The original/A PHYSTS forced-mode ambiguity remains
  open for Q11 because the exact-part tables describe strap-dependent or
  fixed bits when AN is disabled.
- **Access and diagnostics.** SNLS647I table 8-90 gives RXFCFG1[11] W0C.
  For sample `1181`, width mask/value `0600/0400`, the neutral write is
  `1D81` and acknowledgement is `1581`. The W1S reset commands, read-clear
  counters and BMSR link latch have separate owners and literal tests.
  SNLS647I table 8-39 describes both a 16-bit RECR and FFh/7Fh thresholds.
  Keep the raw sample and leave derived width/saturation OPEN pending
  exact-part TI clarification or a controlled counter trace. SNLA428 table
  2-1 gives segment 5 values `0416=1F90`, `0411=0816` and `001E=8102`.
  SNLA253 uses masked fields at 0171/0173/0177. SNLS638C table 7-32 uses
  a distinct `8000` manual trigger. The exact procedure allowlists stay with
  the cable owner. Failure, cancellation, finite budgets and failed restore
  retain their separate primary and cleanup results. Q7 cable measurement
  and DP83825I calibration timing/recovery remain OPEN.

The review retained the one destructive collector, one configuration owner
and one cable state machine. Consolidating the two copper link orders removes
a grade branch. The changes use the existing dependent-write prerequisite
and bounded snapshot, without an additional bus transaction or poll. README,
changelog, public Doxygen, API, CLI, cable, link, direct-access, native and
ledger guidance follow those changes. The architecture, variant scope, SDK
pin, package membership and workflow triggers already describe these paths.

### Live peer audit

| Peer, revision and tree | Files inspected and decision |
| --- | --- |
| TMP1x2 `0d5b1ab0858db48cb7ce5210097498e2b95461ca`, clean | `include/TMP1x2/Config.h`, `src/TMP1x2.cpp`, `test/variants/test_variants.cpp`, `test/jobs/test_jobs.cpp`, `examples/common/Tmp1x2Cli.cpp`, `tools/hil_tmp1x2_runner.py`, `AGENTS.md`. The variant test checks all 128 addresses against independent literal ranges and distinguishes absent ALERT wiring from internal functionality. The jobs test retains cancellation effects. Adopt the independent admissibility vectors and retained evidence. PHY identity also needs live MDIO words. |
| MB85RC `af1aba71d72eb39742d0beac8a0cc5ed73a462d9`, clean | `src/MB85RC.cpp::_selectVariant`, `include/MB85RC/CommandTable.h::VariantInfo`, `test/test_basic.cpp`, `examples/common/DiagnosticCore.h`, `tools/hil_runner.py`, `AGENTS.md`. Selection checks manufacturer, product and implemented capabilities and clears variant-dependent state on change. Adopt explicit capability checks. A shared PHY ID cannot auto-select the BOM grade or board interface. |

### Phase b checks

Windows x64, GCC 15.1.0, CMake 4.0.1, Ninja 1.12.1 and Python 3.12.10.
These are working-tree results based on `ea8430b`. The wrapper owns the
standard suite and the clean acceptance receipt. G1-5, G10-7 and G10-11
use the existing access semantics, contributor checks and finite matrix
sampling recorded in the [audit dispositions](../promptset-audit-dispositions.md).

| Layer | Result |
| --- | --- |
| Host driver | **PASS.** Before the production edits, `link_read_plan`, `link_failures`, `p25_link_forced`, `p22_cable` and `native_restart_basic_control` failed at the new expectations. The focused Debug selection passed 43/43. The Release link/cable/BMCR and CLI selection passed 45/45, the access and operation sample 13/13, and the identity/family/replay selection 16/16. Counts are separate selections with overlap. Three extra Release BMCR runs for E, AI and AE each passed 208 checks. |
| Pinned SDK host | **PASS.** 33/33 named CTests, including observation at three tick rates, plus E/AI/AE `observation_reset_trust`. The original-grade native test previously expected a newly published reset sample. It now checks the preserved prior sample, stable native reason and required DOWN/stop, including when carrier falls. The first expanded selection lacked the two tick-rate executables. Building both targets and rerunning the same selection passed. |
| CLI, Python and documentation | **PASS.** `cli_diagnostic_transcript` and `cli_hil_features_p22_p25` executed in Release. The first runner pass rejected the new status field. Live and replay now both check the field when present and retain legacy schema-1 replay. The altered-record test rejects a fresh cable receipt with lost history. Doxygen 1.13.2 verified 328 pages and rejected five fixtures. All eight checker tests and 121 ledger tests passed. The reference/ledger validators and whitespace checks passed. |
| Portable and package consumers | **PASS.** Two Release tests-OFF checkout executables ran with exceptions disabled. For development export verification, the 174 regular-file names from `git archive HEAD` were populated from the working tree into isolated sources. The portable example and the relocated installed `find_package` consumer built and ran. Clean archive byte verification belongs to phase d. |
| ESP32-P4 SDK link | **PASS, 3/3.** Checkout basic and owner embedded `ea8430b / dirty`. The isolated working-tree export linked the basic image with `unknown / unknown` identity and 20 component units. All three kept the board gate closed. The side-by-side wrapper used v6.1 at `fff9895c82d744c7237be8847347bdd1b07c6643`. Initial activation could not find clangd. The successful child process used the manifest-verified Win64 tool from the installed archive. |
| Remote CI | **NOT RUN** for prompt 78. The six successful prompt 71 jobs cover `9dbea9972dc41058bcfbad81177cd6cb1544c27b`. |
| Physical | **NOT RUN, 0 cases.** Prompt 72 needs the identified electrically verified DP83826IRHBR assembly, matched image/console and cold-boot grant. Prompt 73 Q4 also needs released LED outputs, replayable acquisition, decoded MDIO and restoration authorization. The thirteen physical decisions, original DP83826 SFD clarification, optical Q14, RMII Q15 and native RX quiescence retain their individual gates. |

| Firmware | Integrated BIN SHA-256 |
| --- | --- |
| Checkout basic | `b79ae1384d7abdc4c86f06bda4fcc877df76ee92e91916fc1d52a18c655d6e8a` |
| Checkout owner | `2c06ae6d51baaeba6176ef5857a4e7c51a8cd87e7d856697d005ca63495c6ea2` |
| Development export, basic | `62d12d77eafd5ad5169b9159df44bdc7eaf63182ffcc1b0f4bf0298188513556` |

Use the following focused commands for review. The SDK host build reuses the
existing pinned configuration. Append the SDK checkout to inherited
process-local Git safe-directory entries. For firmware, prepend the verified
`build/p78-b/clangd-tool/esp-clangd/bin` to the child PATH. Logs are in
`build/p78-b` and the Debug build directory.

```text
cmake --build build/p77-b-debug --parallel 5 --target dp8382x_link_tests dp8382x_cable_tests dp8382x_native_restart_tests
ctest --test-dir build/p77-b-debug -R "^((ai_|ae_|p25_)?link_|p22_link$|p22_cable$|(e_)?native_restart_)" --output-on-failure --no-tests=error
cmake --build build/p76-b2-tests --parallel 5 --target dp8382x_link_tests dp8382x_cable_tests dp8382x_native_restart_tests dp8382x_cli_fixture
ctest --test-dir build/p76-b2-tests -R "^((ai_|ae_|e_|p25_)?link_|p22_link$|p22_cable$|(e_)?native_restart_|cli_diagnostic_transcript$|cli_hil_features_p22_p25$)" --output-on-failure --no-tests=error
cmake --build build/p76-b2-tests/pinned --parallel 5 --target dp8382x_native_cli_tests dp8382x_native_host_tests dp8382x_native_host_100hz_tests dp8382x_native_host_333hz_tests
ctest --test-dir build/p76-b2-tests/pinned -R "^(native_(cli_(link_events|observation_details|features|feature_admission|reconciliation|shared_silence)|factory|hard_reset_silence|rejected_raw_reads|observation_.*)|(ai|ae|e)_native_cli_feature_admission)$" --output-on-failure --no-tests=error
python -B -m unittest discover -s test -p "test_*ledger.py"
python -B tools/check_doxygen.py
python -B tools/verify_references.py
python -B tools/verify_ledger.py
```

The additional named cases are in `audit-tests.log` and `family-tests.log`.
The portable build used `cmake --build build/p77-b-noexceptions` and
`python -B test/check_ci_consumers.py test/consumer build/p77-b-noexceptions`.
For each checkout application, run `scripts\idf.cmd -C examples/esp_idf/<app>
-B <dir> --no-ccache -D IDF_TARGET=esp32p4 -D SDKCONFIG=<dir>/sdkconfig build`
with `C:/esp/build/dp8382x-loop/76bb` for basic and `76bo` for owner.
The development export used `tools/check_package.py`'s portable and SDK
consumer functions. The SDK export root was `C:/esp/build/dp8382x-loop/78b/src`.
For clean phase d acceptance use the archive commands in the
[package guide](../../packaging.md) against the synchronized implementation SHA.

## Phase c independent review and fixes

The wrapper synchronized `4927e881771962284eb43b9218a9ef6bb10e8a50` on
`main`. Its parent is the phase b entry revision `ea8430b`. The diff matched
all 29 paths in the prior commit request. Wrapper receipt
`20261211-233518-native-69340` passed 656 native tests on the pre-commit
working tree (`clean_source=false`).

Two fresh read-only reviewers examined that diff in parallel with the session
model for silicon interpretation and failure-path analysis. One traced copper
bookends, forced mode, reset and SDK agreement. The other traced ALCD, latch
consumption, cleanup and CLI replay. The lead reproduced the three behavioral
findings and a fourth found while checking dependent writes. The peer revisions
in the phase b table still matched. The finite source sample and outstanding
qualification gates are unchanged.

| Severity and scope | Reproduction, correction and regression |
| --- | --- |
| High · DP83826I/E/AI/AE, copper · SNLS647I table 8-28, SNLS783A table 8-29 | After verification with AN and robust crossover enabled, a raw CR1 read returned `0000`. The cached robust bit still permitted `modifyBasicControl(1000h,0)` to disable AN. The collector now retains the contradictory word and withdraws profile trust. The next request rejects before MDIO. `basicControl` tests both successful release and release failure after the delivered read. |
| High · raw BMCR maintenance · SNLS647I table 8-19, SNLS783A table 8-20, SNLS638C table 7-3 | With cached AN enabled and live BMCR `9000`, both explicit and preserved AN paths returned success and wrote during PCS reset. The same locked read now requires reset clear before any maintenance write. The caller gets `CONFIG_MISMATCH`, the collector withdraws initialization and the write incurs no debt. `basicControl` checks both paths, the untouched register and retained desired mode. |
| High · DP83825I RMII copper · SNLS638C tables 7-3/13/19 | A running SDK with verified AN kept publishing UP after BMCR/BMSR/PHYSTS read `2000/0004/0005`. Independent BMCR mode reads now withdraw conflicting configuration trust. A complete sample still reports forced 100/full. The adapter withdraws agreement, delivers administrative DOWN and requires stop. `p25_native_observation_mode_drift` also fails the read immediately after BMCR. The adapter then preserves the MDIO timeout and the stale prior link sample while retaining the contradictory BMCR. |
| High · DP83822I/H/IF/HF copper ALCD · SNLS505H tables 8-18/50/66/67 | Reading MISR1 after command acceptance invalidates the installed interrupt mask. With only interrupt policy owned the driver reported success. With EEE also owned it rejected completion after already marking the gains fresh and releasing the session. `p22_cable` reproduces both on DP83822I. The terminal owner now verifies all owned controls before publishing freshness. Both cases retain PGA/FAGC and return `DEVICE_INVALIDATED`. A separately budgeted `stopCableTest` executes HARD, restores the masks and clears the debt. |
| Medium · transport documentation | The direct-access guide said all DP83826 dependent-write masks were zero. It now requires every backend to apply the per-frame predicate and identifies the raw BMCR guards. The pinned adapter implements the predicate in `Phy::execute`. |
| Low · DP83825I source attribution | The original PDF on page 46 identifies CR2[5] in table 7-13. The phase b row now cites that table and table 7-19 for PHYSTS. |

The copper sequence retains PHYSTS before BMSR at both bookends. A failed
release preserves the delivered prefix. Reset quiet-time admission and
cancellation retain their existing budgets and cleanup rules. The ALCD
collector distinguishes an observed low latch from possible consumption and
from a proved effect-free denial. Both live and replay validators reject
`fresh=1 link_history_lost=1`. Schema 1 also admits older status records
without this field. Its absence supplies no independent latch-history evidence.

### Phase c checks

Windows x64, GCC 15.1.0, same SDK/toolchain as phase b. These results cover
the edited working tree based on `4927e88`. Focused logs are in `build/p78-c`.

| Layer | Result |
| --- | --- |
| Host driver, CLI and offline runner | **PASS.** Before correction, `native_restart_basic_control`, `p22_cable` and the new pinned SDK test failed at their behavioral assertions. After correction, Debug passed 43/43 and Release passed 66/66, including the current/legacy CLI receipts. Three additional E/AI/AE Release `basic_control` runs each passed 258 checks. |
| Pinned SDK host | **PASS, 56/56.** Includes the new DP83825I regression, observation/reset, accepted-write timeout, cancellation, native reconciliation and tick-rate cases. The build checked 45 SDK inputs against `fff9895c82d744c7237be8847347bdd1b07c6643`. |
| Documentation and source records | **PASS.** Doxygen checked 328 pages and rejected five negative fixtures. Checker unit tests passed 8/8, ledger tests 121/121. Reference, ledger and Git whitespace checks passed. |
| Portable consumers | **PASS, 2/2.** Release tests-OFF checkout consumers in `build/p77-b-noexceptions`. Clean archive and relocated-install checks for this revision belong to phase d. |
| ESP32-P4 checkout links | **PASS, 2/2.** Basic and owner embedded `4927e88 / dirty` with the board gate closed. BIN SHA-256 values were `41d7006bf3062577db7802158d59a1e006389a869c099baee4426a62b3455bf4` (basic) and `211116a7166cc5f271d4afac941a58c05402c9b8357c1b033aa737c14cc78f89` (owner). |
| Remote CI and physical | **NOT RUN** for prompt 78. No fixture actions. The prompt 71 tested SHA and the outstanding physical/source gates are recorded above. |

The phase b build targets, pinned SDK environment and checkout link commands
also apply here. The exact focused test selections for the three builds are:

```text
ctest --test-dir build/p77-b-debug -R "^((ai_|ae_|e_|p25_)?link_|p22_link$|p22_cable$|(e_)?native_restart_)" --output-on-failure --no-tests=error
ctest --test-dir build/p76-b2-tests -R "^((ai_|ae_|e_|p25_)?link_|p22_link$|p22_cable$|(e_)?native_restart_|(p25_)?negotiation_|cli_diagnostic_transcript$|cli_hil_features_p22_p25$)" --output-on-failure --no-tests=error
ctest --test-dir build/p76-b2-tests/pinned -R "^(p25_native_observation_mode_drift|(ai_|ae_|e_)?native_(a_lifecycle|cli_(link_events|observation_details|reconciliation|feature_admission)|observation_.*|forced_lifecycle|raw_state_reconciliation|uncertain_basic_control|configuration_admission|factory|hard_reset_silence|cancelled_reset_board_floor|raw_accepted_write_timeouts)(_(100|333)hz)?)$" --output-on-failure --no-tests=error
```

Include `dp8382x_negotiation_tests` in the Release build before that selection.
The phase d results below cover the clean wrapper run, pinned SDK host tests,
checkout links and exported consumers after the wrapper retry.

### Phase c retry after the wrapper's native failure

The wrapper deferred the 21-path review checkpoint on `4927e88`. Receipt
`20261212-000003-native-64408` records a dirty tree, successful configure,
build and whitespace checks, and **FAIL, 1 of 656 native tests**. The four
clock-route/isolation combinations in `interface_vectors` each failed three
assertions. The pending paths matched `commit_20261211-234703.json` exactly.
The preceding 29-path commit and its parent matched the phase b request and
entry SHA. Two fresh read-only reviewers independently traced the committed
and pending changes against the original TI tables. The session model was
used for both reviews of silicon semantics and partial effects.

| Severity and scope | Reproduction, cause and closure |
| --- | --- |
| High · DP83826I direct interface application · SNLS647I table 8-19 | `test/interface.cpp::vectors` installed the link owner's BMCR mode `1000`, changed BMCR to `3101`, then expected a verified clock/isolation write. Bits 13 and 8 are ignored for negotiated line resolution, but the configuration owner explicitly writes and verifies the `3100` mask. The driver detected drift at preflight, then submitted the interface writes before reporting failure and cleanup debt. `_advanceInterface` now stops at the batch that disproves another owned control. The successful cases retain the exact isolation write for both an unowned `3101` and an owned `1001`. The adverse `3101` case in `failures` verifies one two-read preflight, zero mutation, retained desired AN and no cleanup debt. |
| High · DP83822I/H/IF/HF copper ALCD · SNLS505H tables 8-2/16/50 | After the second baseline BMSR, an intervening BMSR read could consume link-low before the next poll issued the command. Even a failed read with a possible effect could leave a later up/up capture marked fresh. The collector now opens the link-history interval at baseline completion. A returned BMSR low, returned PHYSTS down or possible BMSR consumption prevents command submission and leaves no cleanup debt. `test/p22_cable.inc::p22Cable` distinguishes those three cases from an effect-free transport denial that permits completion. Later loss after an accepted command still retains raw gains and recovery ownership. |
| High · DP83825I RMII leader, SDK running · SNLS638C table 7-3 | With negotiated copper UP, setting BMCR[10] disconnected the MAC and disabled its leader clock. The timer kept publishing UP. `Phy::verifiedSettings` now checks the interface collector's delivered BMCR. `p25_native_observation_mode_drift` verifies administrative DOWN, required stop and separate copper/profile evidence on a complete acquisition and when the next MDIO read times out. The timeout remains the primary result. |

Before the fixes, the new assertions failed in `interface_failures`,
`p22_cable` and `p25_native_observation_mode_drift`. The corrected
`interface_vectors` success cases passed independently before the driver fix.
Peer revisions, grade admission, reset timing and the original forced-PHYSTS
clarification remain as recorded above.

| Layer on the revised working tree based on `4927e88` | Result |
| --- | --- |
| Host driver, CLI and offline runner | **PASS.** Debug 51/51 and Release 74/74. Both included the failed wrapper case. Release included diagnostic transcript and current/legacy runner replay. Each additional E/AI/AE `basic_control` run passed 258 checks. |
| Pinned SDK host | **PASS.** Focused 56/56, then the complete registered SDK host suite 411/411 at `fff9895c82d744c7237be8847347bdd1b07c6643`. |
| Documentation and source records | **PASS.** Doxygen 328 pages and five rejected fixtures, checker tests 8/8, ledger tests 121/121, reference and ledger validators. |
| Portable and package consumers | **PASS, 2/2** checkout tests-OFF Release executables. Clean archive and relocated consumers await phase d. |
| ESP32-P4 checkout links | **PASS, 2/2.** Basic BIN SHA-256 `5d987ac671e87a862d494cb59d60f67ed6c07ff0d9ee730d93dd7b789f1b650a`, owner `141ffb27010807e41a3cd2e25a59aa5294768c84df331c584d9471cc8c690e6b`. Both identity headers record `4927e88 / dirty` and both configurations disable board readiness. |
| Remote CI and physical | **NOT RUN** for prompt 78. Physical cases executed: 0. Prompt 71 CI and the hardware/source gates above retain their original scope. |

Logs are in `build/p78-c/recheck-*.log`. For the two core selections above,
also build `dp8382x_interface_tests` and include `(p22_|p25_|ai_|ae_|e_)?interface_`
in the anchored CTest expression. For the SDK host suite use
`cmake --build build/p76-b2-tests/pinned --parallel 4`, then
`ctest --test-dir build/p76-b2-tests/pinned --output-on-failure --no-tests=error -j 4`.
The portable, documentation and checkout firmware commands and build directories
are recorded in phase b.

## Phase d acceptance

**Complete on `22010f6982cea3c9d882563b47a02d2d1d883376`.** The review
closed 12 reproduced software defects and two documentation findings. The
five phase b fixes are in `4927e88`. All 28 paths in the phase c request
matched the commit above. The wrapper verified `main` and `origin/main`
equal at 00:31:22 on 12 December 2026. Clean acceptance used that exact
commit. Only the report and progress row changed at closeout.

| Evidence layer | Result on the accepted revision |
| --- | --- |
| Host driver, CLI and offline runner | **PASS, 656/656.** Windows x64 Release CTest with tests ON. Wrapper receipt `20261212-003124-acceptance-58204` records clean source, whitespace, configure, build and test success. It includes `interface_vectors`, `p22_cable`, `p25_link_forced`, BMCR maintenance and CLI transcript/replay. The preceding 656-test pass in `20261212-002702-native-56144` was the pre-commit retry. |
| Pinned SDK host | **PASS, 411/411.** The build verified 45 SDK inputs against ESP-IDF v6.1 `fff9895c82d744c7237be8847347bdd1b07c6643`. The suite included DP83825I mode drift and MAC isolation with full and partial observations. |
| Portable checkout and package | **PASS.** Both tests-OFF Release checkout consumers ran with exceptions disabled. All 174 archive files matched the accepted Git blobs. Both the extracted example and the relocated installed `find_package` consumer built and ran with GCC 15.1.0, CMake 4.0.1 and Ninja 1.12.1. Archive size 991,516 bytes, SHA-256 `8489b1e3b5f57c4e9c988d83e973cec61edfe8a1350967ba59ec56ca120274dd`. |
| ESP32-P4 SDK link | **PASS, 3/3.** Both checkout BIN/ELF pairs contained the full accepted SHA and their generated identity headers reported `clean`. The archive linked the basic application from 20 exported component units with `unknown / unknown` firmware Git identity. All three builds kept board readiness disabled. |
| Documentation and source records | **PASS.** Doxygen validated 328 pages and rejected five negative fixtures. Checker unit tests passed 8/8 and ledger tests 121/121. The ledger and reference validators passed, including hashes for 29 vendor artifacts and 27 text extracts. |
| Remote CI | **NOT RUN** for prompt 78. The six successful prompt 71 jobs tested `9dbea9972dc41058bcfbad81177cd6cb1544c27b`. |
| Physical | **NOT RUN, 0 cases.** The prompt 72/73 fixture and authorization gates remain open. The 13 physical decisions, original DP83826 SFD clarification, optical Q14, RMII Q15 and native RX quiescence retain their existing dispositions. The source ambiguities and measurement dependencies identified in phase b remain open. |

| ESP32-P4 application | BIN bytes | BIN SHA-256 | ELF SHA-256 |
| --- | ---: | --- | --- |
| Checkout basic | 800,752 | `d38c3e693a80759729d88b3d8dc40f88f13e9f3481954d8e3dec3cd9561032bb` | `746fd0142451ec427353fc0111924f887ee75078a026ec16919aaf20044c4d2e` |
| Checkout owner | 675,696 | `4aa637ec0d16ad645310a777165e08d710253900c9c75162f9b7d2eaacadef09` | `2e71b58173bc00218b5dfe54b89a9e435f4b180b2247054d98e6b5e7c52c6723` |
| Exported basic | 800,688 | `e3a672f720c97f379e37c129c2df78a2d91a9c835ff04f1d6e825458dedc3579` | `f2b6fc35e61cea39d980a3dfdc3c3dfe371933b2d628bd9478b4f2cb405413b9` |

The wrapper used `C:/esp/build/dp8382x-loop/local-verification/host`.
Phase d used the pinned SDK host and checkout commands given above, with
logs in `build/p78-d`. The portable and SDK package checks used the same
archive, created with `git archive --format=tar.gz -o build/p78-d/DP8382x.tar.gz HEAD`.
Run the two [package consumer checks](../../packaging.md) with that archive,
`--consumers --work-dir build/p78-d` for portable and
`--sdk --windows-clangd-archive <pinned-Win64-archive> --work-dir C:/esp/build/dp8382x-loop`
for ESP32-P4. The SDK check used `build/p78-d/tool-temp` outside the SDK.
