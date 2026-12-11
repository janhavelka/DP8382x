# 78 — Independent silicon and configuration review

## Phase b findings

Five defects reproduced against the clean source at
`ea8430b888d8fbc8bb9f8e4813acb9401c89eea2` on 11 December 2026.
The fixes below have executing host regressions. Independent review of the
integrated patch and clean acceptance remain pending.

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
| Medium · DP83825I rev 0, RMII copper · SNLS638C tables 7-14/19 | BMCR `2000`, CR2[5] set and stable PHYSTS `0005` previously yielded unknown duplex. This part defines bits 2 and 1 as live duplex and speed. `src/DP8382xLink.cpp` now publishes local 100/full with pause invalid and rejects changed mode bookends. `p25_link_forced` also exercises 10/full against a contradictory BMCR. The native adapter retains prompt 39's explicit pre-mutation rejection of extended forced half duplex. |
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
