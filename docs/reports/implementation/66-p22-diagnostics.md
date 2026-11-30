# Prompt 66 — DP83822 diagnostics and test procedures

## Phase (a) assessment

The ten assigned procedure IDs are `loopback`, `bist`, `tdr`, `alcd`, `quality`, `dsp`, `cable-break-profile`, `electrical`, `compliance` and `repeater`. Together they own 106 field rows in the exact-part ledger. Cable-break and repeater have no field rows of their own. Their acceptance tests cover the ordered recipe and board/interface requirements. [Prompt 66](../../prompts/66-p22-diagnostics.md) · [Ledger](../../registers/dp83822.json) · [Audit dispositions G9-11/12/14](../promptset-audit-dispositions.md)

On 2026-11-30 the index and worktree were clean on `main`, zero ahead and behind `origin/main` at `97aefae7fe5ea5b149b807cefd9d214e61dec553`. The previous wrapper request matched the title, parent `e943a31` and three committed files. The wrapper recorded equality at 00:24:24 Prague time. Prompt 62 supplies the four grade declarations, register map, scoped recipes and source conflicts. Prompt 63 supplies revision-0 identity, reset, copper link and destructive collectors. Prompt 64 supplies the interface, clock, FIFO and pin owners. Prompt 65 supplies medium admission, the IF/HF forced optical profile, drive and explicit refresh. Each grade shares ID words `2000 A240` and the application declares the ordering suffix. [62](62-p22-source-subtypes.md) · [63](63-p22-copper-core.md) · [64](64-p22-interface-clock.md) · [65](65-p22-fiber.md#phase-d-final-verification)

### Implementation brief

Use the existing typed feature entry points and operation slot. In `src/DP8382x.cpp::_execute`, both operation kind and traffic class limit DP83822 access. Extend those permissions only for the admitted steps. An address used by a TI script grants no general raw-write permission. Keep one lock across the selector, data and dependent RMW frames. Route BISCR and FIFO reads through the existing collector so consumed evidence survives a later frame or release failure. Store larger results in bounded driver-owned storage correlated with the operation token. Preserve delivered historical samples and the public `OperationResult` size contract. [API contracts](../../api-contracts.md) · [Verification](../../prompts/VERIFICATION.md)

Record copper rows independently for I, H, IF and HF on each applicable MII, RMII and RGMII profile. For IF/HF on FX, cover forced 100 Mbit/s on MII and both RMII roles, including reverse loopback and optical drive. Keep the open FX/RGMII decision visible. Reject known incompatible medium, role, speed, enum, field mask or missing maintenance grant before clock or bus callbacks. For live prerequisites record the bounded validation reads, raw words and any mismatch before mutation. Use each field's documented W0C, W1S, RC or ordinary access semantics. Test command-neutral writes against nonzero prior words. The ledger establishes no W1C field for this family.

| Procedure | Phase (b) behavior and independent acceptance |
| --- | --- |
| Loopback | SNLS505H §7.4.8 and tables 8-1/17/22. BMCR[14] selects MII. BISCR[4:0] selections are 01/02/04/08/10 hex for PCS input/output, digital, analog and reverse. Cover the documented 10/100 and interface combinations, the 100-only MII transmit option [6], both copper termination pairs at 100 Ω and an external loop fixture. Disable AN and Auto-MDIX before near-end selection. Restore the saved link and pair policy. Exercise reverse FIFO codes 0/1/2/3 for 4/5/6/8 nibbles and peer readiness. Check IF/HF FX reverse without copper crossover writes. The CLI currently imposes other-part restrictions on PCS input and digital. [SNLS505H](../../reference/source/TI-DP83822-SNLS505H.pdf) · [TI fiber guide, table 1-5](https://www.ti.com/lit/pdf/snla479) |
| BIST | Cover independent checker/generator, single/continuous count, 11-bit packet length, raw 8-bit IPG, overflow/saturation as documented and interval validity. Table 8-22 locates lock at 0016[11], read-clear sync loss at [10] and active at [9]. In the analog example follow HARD, BMCR=2100, BISCR=0108, vendor 030B=3380, BISCR=3108, 001B=807D, then count readback. Capture pulses bit 15 once while preserving the selected IPG. Include lost count after a successful pulse and failed read. The guide's 0017 lock reference and 3B04 readback conflict with the exact table. Preserve the opaque 030B effect and require evidence for its restoration. For the two-PHY test verify local 7100, peer 0110, forced 100/full and at least one second **after both are established**. A missing peer observation leaves the result inconclusive. [SNLA437A §§2.5.2–3](../../reference/source/TI-DP83822-Troubleshooting-SNLA437A.pdf) |
| TDR | Manual requires a disconnected or quiet copper peer. Autorun requires an identified link drop and provenance for the sample. Cover 0170 cross/TD/RD selection and averaging codes 0–6, rejecting reserved 7. Under DEVAD 31 update 0171 mask 000F to 000C, 0173 mask FF00 to FF00, then 0177 mask 1F00 to 1800. Launch via C22 001E[15] or arm 0009[8]. Manual completion requires a correlated launch, Start clear, Done set and Fail clear. Test initially-set Done, pending 8002, failed 0003 and a prior autorun result. Read all eleven plain result words 0180–018A. In 0182 the low byte is TD5 and high byte RD1. Use eight-bit locations, seven-bit amplitudes per byte, TD/RD signs [15:6], cross flags [5:4] and excess flags [3:2]. Retain raw words and per-word validity. Exclude invalid 0C samples from interpretation. For location 33 hex, the guide gives `IL = 51 × 0.8621 − 8`, then `IL + (70 − IL) × 0.01 ≈ 36.31 m`. Report the estimate with its cable assumptions. The physical amplitude scale is unresolved. [SNLA253 §2.3](../../reference/source/TI-DP83822-TDR-SNLA253.pdf) · [SNLS505H §7.4.10.1, tables 8-29/51–65](../../reference/source/TI-DP83822-SNLS505H.pdf) |
| ALCD | On active copper link issue vendor 0155[15] once (W1S). Observe busy [12] followed by completion before marking a sample fresh. Immediate idle can also be the reset level. Retain uncertain freshness, elapsed budget and raw sum [11:4], 0215[3:0] PGA and 021D[11:0] FAGC independently. Test no link, missed busy, timeout, link loss mid-capture and partial results. Conversion, abort timing and measured accuracy remain open. [SNLS505H tables 8-50/66/67](../../reference/source/TI-DP83822-SNLS505H.pdf) |
| Quality | Extend `readSignalQuality` for a linked copper PHY in normal operation. Sample vendor 0218 under the owner and retain link context and validity through failure. This guide-only register has no documented reset value. The vectors 0209/020A/033B/033C map to excellent/good/good/poor. Keep the inclusive middle band specific to DP83822. Thresholds 0121/0122/0123 have separate field ownership. Exercise missing/stale link, fiber, temporary stimulus and passive snapshots. [SNLA437A tables 2-10/11](../../reference/source/TI-DP83822-Troubleshooting-SNLA437A.pdf) |
| DSP | Reconcile every named DSP, gain, threshold, filter, timer and calibration field with the exact tables and its reset domain. Test independently programmable fields and units where documented. Preserve unlisted 0101[6:0], the missing function at 003F[7:4] and reserved neighbors. The current link-up threshold is 0123. Keep unknown independent operating ranges and units explicit. A whole-word recipe proves only its stated conditions. [Ledger, gate `timers-and-raw-fields`](../../registers/dp83822.json) |
| Cable-break profile | Run the 22 indexed copper writes from SNLA383 §3.1 under exclusive maintenance, or 21 with optional 04D1=0182 omitted. Start with 001F=8000, honor the hard-reset quiet floor, establish board identity and required link intent, preserve the script's order, and finish with 001F=4000. Reconcile the reset and replay owners so no ordinary profile write silently changes the test. Include 0107=0605, 04D4=3322 and 003F=B40F only in this recipe. Verify both traces and recovery after each prefix, including a write that may have reached silicon. Without sufficient reset/restoration evidence retain cleanup owed and the affected gate. The TI timing criteria require a break machine and observations from both endpoints. [TI SNLA383 §§2–3](https://www.ti.com/jp/lit/pdf/snla383) |
| Electrical | Share 0403 with the existing FX owner. Test all 16 codes in each applicable field: FX [11:8] (code 13 = 976 mVpp), TX [7:4] (1600–2100 mVpp) and Te [3:0] (3200–3700 mV per table). Test 0404=0020 Class B and 0024 Class A. Compare all 16 fractional MAC RX termination values in 0461[4:1], including 99.25, 58.07 and 42.51 Ω at codes 0, 8 and 15. Preserve neighboring bits. Read actual rail indications at 0421 before a board-qualified 041F override. Reject unlisted detection codes and separate nominal settings from calibrated measurements. The pinned Linux `mac_termination` property uses whole ohms. [SNLS505H tables 8-68/69/74/75/80](../../reference/source/TI-DP83822-SNLS505H.pdf) · [TI Linux source at 97becb13](https://github.com/TexasInstruments/ti-linux-kernel/blob/97becb13b81c314c1d17fcf2226aac9a32086f3d/drivers/net/phy/dp83822.c) |
| Compliance | Exercise isolated 100BASE-TX and 10BASE-Te, forced MDI and MDIX. Check HARD, BMCR=2100 or 0100, PHYCR=0021 or 4021, and digital restart. The 10BASE-Te standard procedure adds BISCR=7108 before restart. For TX idle count 0–31 clear 0428[4], position 0428[5] and 0027[3:0], then enable. Zero clears the shift register. Preserve power-control neighbors. Exercise all fourteen 10M patterns and reject codes 14/15. Keep repetitive-one/zero available as documented lab patterns. Gate the harmonic compliance verdict pending corrected TI guidance because table 8-32 prohibits that measurement. [SNLA266B tables 5-1–5](../../reference/source/TI-DP8382x-Compliance-SNLA266B.pdf) · [SNLS505H tables 8-32/76](../../reference/source/TI-DP83822-SNLS505H.pdf) |
| Repeater | Figures 7-7/8 implement crossed RMII data paths with a leader/follower pair or followers sharing 50 MHz. Admit the actual clock, RX_DV wiring, FIFO/frame limits and compatible pin owners for both ends. Reuse the interface/FIFO owner. Distinguish reverse-loop FIFO depth from RMII elasticity. Exercise COL behavior, including 0011[4] full-duplex indication, BMCR[7] collision stimulus on an applicable pin, admission and verified stop. Record local state separately from peer state, measured reach and observed pin timing. [SNLS505H §§7.4.1.2–3, tables 7-3, 8-1/17/23](../../reference/source/TI-DP83822-SNLS505H.pdf) |

### Ownership, failure testing and user interfaces

Phase (b) starts with the medium-aware admission and destructive collector paths in `include/DP8382x/DP8382x.h`, `src/DP8382x.cpp` and `src/DP8382xDiagnostics.cpp`. Integrate through `DP8382xCable.cpp`, `DP8382xQuality.cpp`, `DP8382xAnalog.cpp`, `DP8382xElectrical.cpp`, `DP8382xInterface.cpp` and the existing fiber owner in `src/`. The lead owns the public C++17 contracts, operation transitions, source registration and integration. The existing cable code reads only 0180/0185/018A. Its capture format and the DP83825 strict MSE endpoints need exact-part alternatives. Preserve existing callers and previous-family tests.

For every changed procedure, exercise rejected admission, each selector/data/readback failure, release failure, failed and possibly-applied writes, reset during a session and explicit invalidation. Test zero budget, before/at/after deadline, frozen or regressing clocks, cancellation across mutations, separate start/stop budgets and reset waits anchored after completion. Check retained evidence, bus-silent snapshots and a subsequent owner. A failed primary freezes its result. OP-9 protects the later restoration attempt with its own deadline and result. A successful measurement with failed restoration yields a failed or unresolved overall session. Verify the original medium, interface, pins and owned settings before allowing traffic again. [Operation contract](../../api-contracts.md) · [Verification contract](../../prompts/VERIFICATION.md)

Extend `examples/common/Dp8382xCliDiagnostics.h`, the shared command tables and the existing owner routes. Current cable help and interpretation are SNLA428-specific. Publish raw words, sample validity, units, partial effects, token and restoration through bounded records. In `tools/dp8382x_hil_campaign.py` the existing general DP83822 feature gate currently admits selected clock cases through a special declaration. Add explicit per-procedure part, medium, peer and fixture eligibility in the diagnostic/control campaigns. Preserve replay of older declarations. Exercise the compiled CLI fixture, stopped/denied maintenance, strict malformed inputs, every required transcript field, interruption, reboot and replay of the saved transcript/JSON pair. Keep hardware campaigns explicitly selected. Update Doxygen with each usable API, plus the loopback, BIST, cable, quality, electrical, interface, CLI, runner, hardware-validation and feature-coverage guides. README, CHANGELOG and the variant guide need their behavior updates with implementation.

### Source review

Two fresh read-only reviewers worked in parallel using the session model for the stateful silicon and recovery questions. One checked loopback, BIST, TDR, ALCD and quality. The other checked DSP, cable-break, electrical, compliance and repeater. The lead checked their findings against the original TI tables, the scoped recipe words, code paths and existing literal tests, including the older 7101 compliance word in `test/electrical.cpp`. Both reviewers finished in phase (a).

Both sibling checkouts were clean on `main` tracking `origin/main`. Their root AGENTS and registered checks were inspected. No remote workflow is tracked in this repository at entry.

| Sibling revision | Reopened paths and convention used here |
| --- | --- |
| TMP1x2 `0791429f8fce1170e2082f1b011456fc461318b8` | `include/TMP1x2/TMP1x2.h`, `src/TMP1x2Operations.cpp`, `test/jobs/test_jobs.cpp`, `test/variants/test_variants.cpp`, `examples/common/Tmp1x2CliDiagnostics.cpp`, `tools/hil_tmp1x2_runner.py`, `tools/test_hil_tmp1x2_runner.py`, `CMakeLists.txt`, `.github/workflows/ci.yml`. Adopt retained token/cancel evidence, counts on invalid selections, failed-restoration verdicts and withholding replay after reboot. Use the PHY's existing separate restoration operation. |
| MB85RC `a9a83cafd6cd84cd41e7233332e854d9c32cde47` | `include/MB85RC/CommandTable.h`, `src/MB85RC.cpp`, `test/test_basic.cpp`, `examples/common/DiagnosticCore.h`, `tools/hil_runner.py`, `tools/test_hil_runner.py`, `.github/workflows/ci.yml`. Use explicit per-part selection and tests that remove a required restoration record. The shared PHY ID requires the board-declared grade. Preserve this project's correlated machine records, two-file artifact and MDIO transaction owner. |

### Local verification

Windows x86-64, GCC 15.1.0, CMake 4.0.1, Ninja 1.12.1, Release and Python 3.12.10. Logs for the entry checks are under `build/p66-a/`.

| Phase (a) evidence | Result |
| --- | --- |
| Host baseline | PASS. Built `build/p63-baseline` and ran the selection below. All 169 existing tests passed, including the compiled diagnostic transcript and simulated feature campaigns. See `build.log` and `ctest.log`. |
| Current diagnostic admission | Six simulated MII profiles: all four copper suffixes plus IF/HF fiber. With `--attest-features`, `diagnostics loopback-start reverse 100 4` and `controls mse` each returned UNSUPPORTED, detail 2. The three cached samples held at 12 batches and 27 attempted/completed frames on every profile. See `entry-<grade>-<medium>.log`. This reproduces the entry gate. |
| Python and documentation | PASS. All 16 DP83822 ledger tests passed. Full Python discovery ran 306 tests with 67 skips. The reference checker verified 29 payloads, 27 extracts and 2,613 local links. Doxygen checked 305 pages and rejected both negative fixtures. Ledger, generated version and whitespace checks passed. See `ledger-tests.log`, `python.log`, `references.log`, `doxygen.log`, `ledger.log` and `version.log`. |
| Portable consumer, source-package consumer and native SDK link | NOT RUN in phase (a). The commands below apply to the implementation. |
| Remote CI and physical | NOT RUN. Remote CI belongs to prompt 71. Cable calibration, break timing, optical peer behavior, repeater reach, rail and signal measurements each require an identified fixture. |

The first four commands reproduce the host baseline. For phase (b), register new four-grade diagnostic tests under `p22_` in the same Release tree. Require at least one new executing case for each of the ten IDs, all applicable medium rows, all frame failure boundaries and replay checks. Run the full Release suite after integration and again on the reviewed implementation.

```powershell
cmake -S . -B build/p63-baseline -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=ON
cmake --build build/p63-baseline --parallel 4
$focus = '^(p22_.*|(ai_|ae_)?(loopback|bist|cable|analog|electrical|quality)_.*|interface_repeater|cli_(diagnostic_transcript|processor_grammar|hil_features))$'
ctest --test-dir build/p63-baseline -R $focus -j 3 --output-on-failure --no-tests=error
ctest --test-dir build/p63-baseline -j 4 --output-on-failure --no-tests=error
cmake --build build/p64-ubsan --parallel 4
ctest --test-dir build/p64-ubsan -R '^p22_' --output-on-failure --no-tests=error
cmake -S test/consumer -B build/p63-consumer -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=OFF
cmake --build build/p63-consumer
ctest --test-dir build/p63-consumer --output-on-failure --no-tests=error
cmake --build build/p60-tests --parallel 4 --target dp8382x_native_host_tests dp8382x_native_host_100hz_tests dp8382x_native_host_333hz_tests dp8382x_native_cli_tests
ctest --test-dir build/p60-tests -R 'native_factory|native_cli_' --output-on-failure --no-tests=error
python -m unittest discover -s test -p 'test_*.py' -v
python tools/verify_references.py
python tools/verify_ledger.py
python tools/check_doxygen.py
python scripts/generate_version.py check
git diff --check
```

Use the existing GCC undefined-behavior trap profile in `build/p64-ubsan`. At final verification also copy and hash-check the current exported inputs into a fresh `build/p66-d/export/package`, including each added production source. Build a separate tests-OFF public diagnostic consumer from `build/p66-d/export/application` with `cmake -S build/p66-d/export/application -B build/p66-d/export/out -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=OFF`, then `cmake --build build/p66-d/export/out` and `ctest --test-dir build/p66-d/export/out --output-on-failure --no-tests=error`. Require a linked and executed API call with an independent expected value. Keep package, native-host and real SDK evidence separate.

The project wrapper checks ESP-IDF v6.1 at `C:/esp/v6.1/esp-idf`, verified at `fff9895c82d744c7237be8847347bdd1b07c6643`. Use its existing process-local environment and board-disabled ESP32-P4 profiles. Require all three final links and record tested Git identity, ELF and binary hashes. [SDK wrapper](../../../scripts/README.md) · [Previous SDK link environment](65-p22-fiber.md#local-reproduction)

```powershell
scripts/idf.cmd -C test/esp_idf/adapter_link -B C:/esp/build/dp8382x-loop/64l -D IDF_TARGET=esp32p4 -D SDKCONFIG=C:/esp/build/dp8382x-loop/64l/sdkconfig -D DP8382X_FIXTURE_VARIANT=DP83822IF build
scripts/idf.cmd -C examples/esp_idf/basic -B C:/esp/build/dp8382x-loop/56b build
scripts/idf.cmd -C examples/esp_idf/owner -B C:/esp/build/dp8382x-loop/56o build
```

## Phase (b) implementation

The wrapper committed the two-file planning request as 86c1e3d148c59de49b9c0d3e09ad298082550dfc, parent 97aefae7fe5ea5b149b807cefd9d214e61dec553, and confirmed main equaled origin/main at 09:19:31 Prague time. The implementation and checks below use that base with the phase (b) worktree. The clean committed implementation SHA belongs to the next wrapper receipt.

| Procedure | Implementation and executing evidence |
| --- | --- |
| Loopback and BIST | The existing owner now handles exact-grade copper paths, IF/HF optical reverse, raw IPG, independent generator/checker operation and all three SNLA437A guide roles. Each peer has its own owner. Acquisition after peer verification waits at least one second. A possibly consumed BISCR event survives release failure. A possible 030B gain write prevents a restored verdict after HARD. The three p22_loop_bist suites exercise both media, 2,048 packet sizes, all 256 gap codes, frame and release failures, cancellation and clock boundaries. |
| TDR and ALCD | The separate cable snapshot retains token, timestamps, partial words and masks. Manual TDR waits for Start clear and Done set. Autorun correlates arming with a link drop and pending hardware. The packed TD5/RD1 boundary, seven-bit magnitudes, invalid samples and the 36.31 m example have literal tests. ALCD checks busy, completion and latched loss, then returns raw sum/PGA/FAGC. The p22_cable suite covers every primary and HARD restoration frame. |
| Quality, DSP and electrical | Linked copper MSE uses a six-frame observation. The raw range 020A through 033B is inclusive. Fourteen persistent fields share the existing analog replay path. Each update preserves neighboring bits and subsequent updates retain earlier intent. Nominal mVpp and hundredths of an ohm follow the exact tables. Protected gain, filter and timer cells retain their ledger restrictions. The p22_quality_tuning suite checks four grades, numeric boundaries, no-link and partial-transfer failures. |
| Cable-break and compliance | The 21/22-write script checks reset-strap link mode against the verified entry profile. An opaque write that may have landed preserves cleanup debt across software replay. The p22_cable_break_failures suite cuts each transfer in the full recipe. The compiled diagnostic transcript verifies both ordered scripts, all 14 pattern codes and all 32 split counts on each grade, plus the 7108 PRBS10 word and reset sequence. |
| Repeater and fixture | The RMII interface owner verifies a locally admitted crossed side with leader or follower reference. The replay runner checks its exact frame count. The MSE and four loopback campaigns also use the exact-grade declaration, preserving replay of earlier recordings. CLI transcripts cover diagnostic starts, cached cable words, peak interpretation, tuning and opaque restoration. |

Two implementation workers using the session model handled the separate cable and loopback/BIST state machines and their literal tests. The lead integrated the collector, public and native routes, remaining procedures, fixture and runner, and checked the combined diff against the entry brief. Independent implementation review belongs to phase (c). The full registered host suite includes the previous-family campaigns and interruption tests.

No physical fixture was operated. Cable amplitude, ALCD conversion, analog accuracy, optical behavior, break timing, repeater reach and compliance waveforms remain unqualified. The two opaque recipes require external reset or power disposition and subsequent verification before normal traffic. Refer to the [cable](../../cable.md), [BIST](../../bist.md), [electrical](../../electrical.md) and [interface](../../interface-clock.md) guides for use and restoration.

### Phase (b) verification receipts

The verification commands above used the local GCC 15.1 Release and UBSan builds. Logs below are relative to build/p66-b. Each named CTest invocation used --output-on-failure and --no-tests=error.

| Layer | Result and log |
| --- | --- |
| Host and fixture | PASS. cmake --build build/p63-baseline --parallel 4 and ctest --test-dir build/p63-baseline -j 4 completed 645/645, including CLI, campaign replay, interruptions, four-grade diagnostics and previous-family suites. See accepted-release-build.log and accepted-release.log. |
| Instrumented host | PASS. GCC UBSan trap build; ctest --test-dir build/p64-ubsan -R '^p22_\|cli_diagnostic_transcript\|cli_pin_transcript' completed 38/38. See accepted-ubsan-build.log and accepted-ubsan.log. |
| Native host and consumer | PASS. The four pinned native targets built and native_factory/native_cli_ completed 23/23. Both portable tests-OFF consumers passed. See final-native.log and final-consumer.log. Fresh export consumption is scheduled on reviewed inputs in phase (d). |
| SDK link | PASS. The three ESP32-P4 builds using the pinned v6.1 wrapper completed. See link-64l.log, link-56b.log and link-56o.log. The IF/RMII leader adapter binary was 448400 bytes; the basic and owner binaries were 776112 and 654528 bytes. linked-images.log contains six SHA-256 digests and confirms the base SHA in both ELF and binary for all three worktree builds. |
| Python and documentation | PASS. Python discovery ran 308 tests, 69 skipped by that invocation. The compiled fixture CTests ran separately. Doxygen checked 316 pages and two negative fixtures. Reference, ledger, generated-version and whitespace checks passed. See final-python.log, final-doxygen.log, final-references.log, ledger.log and version.log. |
| Remote and physical | NOT RUN. Remote CI belongs to 71. No bench, serial, power or network fixture action was taken. |

Integration checks caught premature BIST activity in older-grade start records, a missing native typed route, a missing reverse-FIFO reset default in the fixture and a runner count that assumed two additional RMII GPIO writes. The final runs above include those corrections. An earlier concurrent host run timed out in the simulated serial manifest-sync case; the final complete run passed that test.

## Phase (c) independent review

The implementation request in `commit_20261130-091933.json` matched all 43 committed paths, the title and parent `86c1e3d148c59de49b9c0d3e09ad298082550dfc`. The wrapper verified equality of main and origin/main at `72047aafc53bf5454ee6614d796e77f3a32ac12f` on 2026-11-30 at 10:07:34 Prague time. All review fixes and checks below use that commit plus this phase's working changes.

Two fresh read-only reviewers used the session model for the silicon fields, destructive observations and recovery state machines. One traced loopback, BIST, TDR, ALCD and MSE. The other traced DSP, electrical controls, the cable-break script, compliance and repeater. Both checked the committed diff through the typed API, CLI, native route, compiled fixture and campaign replay. Both returned their final findings. The lead checked the original SNLS505H register tables, fixture behavior and affected operation exits.

| Confirmed finding | Correction and regression |
| --- | --- |
| Cable preflight accepted sleep | TDR and ALCD now require BISCR[8] before the first recipe or command write. Both sleep cases leave the write count unchanged. |
| Disabling cross detection still produced a positive decoded result | The snapshot retains `crossDisable`. The decoder and CLI expose cross-result validity. Identical raw 018A flags yield a positive TD indication only with detection enabled. |
| Compliance compared all of PHYCR | The TI pair writes remain 0021 and 4021. Table 8-25 verification masks writable pair and LED controls with C0A0. The regression models address 2 and nonzero pause/link status across the write. |
| A diagnostic HARD alone marked a stimulus active | Cancellation after the accepted HARD retains reset debt with a clear temporary flag. Guided BIST keeps its saved loopback, IPG and packet settings for the next HARD restoration. The regression restores independently seeded IPG 0053 and packet length 0123. |
| Replay stopped at the family or medium gate | Exact-grade campaigns now exercise the ten procedure groups. IF/HF optical reverse checks the entry and exit FX profiles. The simulated autorun fixture shows link up after arming, then drops link and completes TDR. Cable replay validates the token, observation times and raw words. Fault injection after a partial read retains the primary MDIO error and tests both successful and failed restoration. |
| Opaque restoration needed an end-to-end verdict | Analog-guide BIST and the SNLA383 campaign validate their clean primary receipts and retained restoration debt. The saved artifact remains INCONCLUSIVE when software cannot establish disposition of 030B or the cable-break words. |

TMP1x2 and MB85RC remained clean at the revisions in the phase (a) sibling table. The lead reopened the listed variant declarations, operation sources, CLI, adverse tests, runner tests and agent rules. This review used their separate restoration verdict and explicit variant selection. The local workflow inventory remains empty. README, CHANGELOG, the CLI, diagnostic and fixture guides were reviewed. The updated guides describe the affected preflight, fields, recovery and runner cases. The source gates and physical qualification requirements from phases (a) and (b) still apply.

### Review verification

Logs are in `build/p66-c/`. Use the phase (a) build directories and commands. The native host and SDK builds require the per-process SDK Git safe-directory entries, clangd path and ccache directory documented for the preceding prompts. No persistent SDK or Git settings changed.

| Layer | Result |
| --- | --- |
| Release host and compiled fixture | PASS. Windows x86-64, GCC 15.1.0, CMake 4.0.1 and Ninja 1.12.1. Built `build/p63-baseline` and ran `ctest --test-dir build/p63-baseline -j 3 --output-on-failure --no-tests=error`. All 645 registered cases passed, including prior families, soak, interruption and saved-artifact replay. See `accepted-release.log`. The focused tamper tests reject contradictory cross-pair and stop evidence. |
| Instrumented host | PASS. GCC 15.1.0 UBSan trap, 38/38 four-grade and CLI tests. See `ubsan-build.log` and `accepted-ubsan.log`. |
| Python, source and documentation | PASS. Python 3.12.10 discovery ran 311 tests with 72 fixture-dependent skips. Compiled fixture tests ran under CTest. Doxygen verified 316 pages and two negative fixtures. References, ledger, generated version and whitespace checks passed. See `final-python.log`, `doxygen.log`, `references.log`, `ledger.log` and `version.log`. |
| Native host and portable consumer | PASS. The four pinned native targets built and 23/23 native factory/CLI tests passed. The tests-OFF consumer build passed 2/2. See `native.log` and `consumer.log`. The fresh exported consumer is due in (d). |
| SDK links | PASS. The pinned v6.1 wrapper linked the board-disabled ESP32-P4 IF/RMII adapter, basic example and owner example. `linked-images.log` records the six ELF/binary SHA-256 digests and the embedded implementation base SHA. See `link-64l.log`, `link-56b.log` and `link-56o.log`. |
| Remote CI and physical | NOT RUN. Remote verification belongs to prompt 71. Physical TDR/ALCD calibration, cross-pair behavior, FX, break timing, repeater reach, electrical levels and compliance waveforms require identified fixtures. |

The first full regression run exposed a fixture launcher that treated the soak controller as a single campaign, and a tuning case that reused an existing gated quality name. The launcher now uses the declared variant, and the dedicated tuning cases preserve the earlier quality gate. The full Release receipt above includes both fixes. Phase (d) starts at the wrapper-verified review checkpoint and includes the fresh exported consumer.

## Phase (d) exported consumer

**PASS, 1/1.** The wrapper recorded main equal to origin/main at `15f3deeb52d3f81cf6a07df65186b6f341616e19` at 10:48:01 Prague time on 2026-11-30. The phase (c) title, parent `72047aafc53bf5454ee6614d796e77f3a32ac12f` and all 24 paths matched its commit request. The index and worktree were clean when the consumer ran.

The fresh `build/p66-d/export/package` contained 34 files from that commit. The inputs were `CMakeLists.txt`, `library.json`, `idf_component.yml`, `LICENSE`, and the tracked headers and C++ sources under `include/` and `src/`. Each copy matched the SHA-256 of its committed blob before and after the build. The compilation database listed all 17 portable sources and the separate consumer. Ninja's compiler dependency records placed every checkout-local input inside the export, including the public diagnostic header.

The C++ consumer included `DP8382x/Dp83822Cable.h` and linked `DP8382x::DP8382x` from the adjacent package. Its CMake project requested C++11 and checked that the public target supplied at least C++17. Release-active return checks called `decodeDp83822Peak` on a complete, fresh manual capture with CDCR 0002. The literal words at 0182, 0187 and 018A were 331D, C42A and 0050. RD1 decoded to location 51, seven-bit magnitude 68, negative polarity, a cross-pair indication and 36.31 m. Disabling cross detection cleared both decoded cross fields while preserving 0050. Clearing the final result-valid bit returned RESULT_NOT_AVAILABLE. The distance is the SNLA253 example estimate. [Cable interpretation](../../cable.md#dp83822-copper-diagnostics)

Windows x86-64, GCC 15.1.0, CMake 4.0.1 and Ninja 1.12.1. Reproduce from the fresh application and package with:

```powershell
cmake -S build/p66-d/export/application -B build/p66-d/export/out -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=OFF -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build/p66-d/export/out --parallel 4
ctest --test-dir build/p66-d/export/out -V --output-on-failure --no-tests=error
```

The manifest, dependency audit and command logs are `package-files.log`, `package-dependencies.log`, `package-configure.log`, `package-build.log` and `package-ctest.log` under `build/p66-d/`. The remaining phase (d) host, native and real SDK checks are pending. Remote CI belongs to 71. Physical qualification remains NOT RUN.

## Phase (d) host verification

All four host checks passed on clean `main` at `e907ec8d12f94901cef954c649a39cfbfd8b183a`. The previous two-file export receipt matched its commit request and parent `15f3deeb52d3f81cf6a07df65186b6f341616e19`. The wrapper verified equality with `origin/main` at 10:51:19 Prague time on 2026-11-30. That commit changed only the report and progress row.

Windows x86-64, GCC 15.1.0, CMake 4.0.1 and Ninja 1.12.1. The existing build directories and build targets are listed under [Local verification](#local-verification). CMake reconfigured the Release and consumer trees. Ninja found their compiled inputs current. All four CTest selections executed again. Logs below are relative to `build/p66-d/`.

| Check | Executed scope | Receipt |
| --- | --- | --- |
| Release host | 645/645. Ran the full registered suite with `ctest --test-dir build/p63-baseline -j 3 --output-on-failure --no-tests=error`, including the compiled CLI, campaign replay, soak, and interruption cases. | `release-configure.log`, `release-build.log`, `release-ctest.log` |
| UBSan host | 38/38. Release with `-fsanitize=undefined -fsanitize-undefined-trap-on-error`. Selected `^p22_\|cli_diagnostic_transcript\|cli_pin_transcript` in `build/p64-ubsan`. | `ubsan-build.log`, `ubsan-ctest.log` |
| Pinned native host | 23/23. Built the four native targets in `build/p60-tests` and selected `native_factory\|native_cli_`. The verifier checked 45 SDK source/header files at `fff9895c82d744c7237be8847347bdd1b07c6643` for each of the three host configurations. Git used a process-local safe-directory entry for the pinned checkout. | `native-build.log`, `native-ctest.log` |
| Ordinary portable consumers | 2/2. The separate Release build of `test/consumer` ran `portable_consumer` and `portable_cable_consumer` with library tests OFF. The fresh source-package result is recorded in the preceding section. | `consumer-configure.log`, `consumer-build.log`, `consumer-ctest.log` |

## Phase (d) final verification

**COMPLETE for the ten assigned software procedures.** The wrapper verified clean `main` equal to `origin/main` at `c4f09b8acbe77fb7b08301ab851b38c9b786b8c5` on 2026-11-30 at 10:56:30 Prague time. Its parent was `e907ec8d12f94901cef954c649a39cfbfd8b183a`. The title “Record DP83822 final host verification” and the two changed paths (this report and the progress row) matched `commit_20261130-105121.json`.

| Layer | Result |
| --- | --- |
| Host | PASS. The Windows acceptance wrapper configured, built and ran all 645 registered native tests at `c4f09b8`. The separate UBSan trap (38/38) and pinned SDK host (23/23) runs used `e907ec8`. |
| Portable and package consumers | PASS. The two ordinary consumers ran at `e907ec8`. The fresh source-package consumer passed 1/1 against the 34 hash-checked inputs at `15f3dee`. Only the report and progress row changed between these checkpoints and `c4f09b8`. |
| ESP32-P4 SDK link | PASS. The wrapper linked all three targets through `scripts/idf.cmd` with ESP-IDF v6.1 at `fff9895c82d744c7237be8847347bdd1b07c6643`. The adapter selected DP83822IF, RMII leader and `runBoardFixture = false`. Both examples had `CONFIG_DP8382X_BOARD_READY` unset. All three generated Git identity headers recorded the full accepted commit and a clean tree. Each ELF and application binary contained that commit and matched the receipt digest below. |
| Python and documentation | PASS. Python 3.12.10 discovery ran 311 tests with 72 skips. The compiled fixture cases ran under CTest. Doxygen verified 316 pages and rejected both negative fixtures. Reference integrity, ledger structure, generated version and diff whitespace passed. Commands are under [Local verification](#local-verification). Closing logs are under `build/p66-d/final-*.log`. |
| Remote CI | NOT RUN. The first-execution CI checkpoint is prompt 71. |
| Physical | NOT RUN. Cable calibration, FX peer behavior, electrical levels and waveforms, repeater reach and two-endpoint break timing require identified fixtures. The harmonic compliance verdict remains gated on corrected source guidance. The analog BIST and cable-break recipes retain restoration debt until their opaque writes have a verified disposition. |

The acceptance receipt is `local-checks/20261201-000204-acceptance-81184/receipt.json` in the wrapper log directory. The wrapper used fresh target directories under `C:/esp/build/dp8382x-loop/local-verification/`. Logs `05.log`, `06.log` and `07.log` record the exact SDK commands for `p4-if`, `p4-basic` and `p4-owner`. Copies of the three build logs, the receipt, the wrapper digest list and the independent byte and identity checks are in `build/p66-d/`.

| Image | ELF SHA-256 | Application binary SHA-256 |
| --- | --- | --- |
| IF/RMII adapter | `05a597f5fec3c00d35a688f3d97808ba2e941fbacf0693cdb4b34a227a0e3e7c` | `a5b0d615ad452113ab6022292b5c4b20a032232e49970c3e7918e388ce6f74a6` |
| Basic example | `5abcc080460751f1bee2fcc9926c23fe57385abdaa7b2501b9c247ddf7c376a5` | `d10c79098c2ee6d0371ee0732d77847963af2397780a5e236dce7ec988b704ca` |
| Owner example | `14d026904bfdc1df77e223fac4a2a7f68f80ef317592715f010d1e1255b7acd6` | `4db85c23c100990b80499a76d8922263e69348f24b6bc08e7c57298c312bd936` |
