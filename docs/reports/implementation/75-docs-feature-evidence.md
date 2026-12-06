# Prompt 75 — Feature claims and evidence guides

## Phase b reconciliation

Started on clean `main` at `872914f3b6855c21e1a4c501a29752b449e2a284`.
The wrapper verified equality with `origin/main` on 5 December 2026 at
04:15:13 Prague time. Prompt 74 supplies the accepted user and package
journeys. The samples below use the matrices maintained in 55, 59, 61 and 67.
Prompts 72 and 73 supply blocked physical dispositions and software receipts.
No ledger procedure is assigned to stage 75.

The [admission table](../../variants.md#software-admission) now owns the exact
grade, revision, interface and medium list. README and packaging link to it.
The [feature matrix](../../feature-coverage.md) remains the procedure and
coverage inventory. The integration guide, link/collector guides, CLI and
generated API describe the same live and cached observations. The change is
limited to Markdown and public comments. Runtime behavior, grammar, register
permissions, build inputs other than documentation, workflow and metadata were
reviewed with their existing contracts. The runner, example and hardware guides
already describe the relevant offline replay, board gate and fixture steps.

### Source audit

The exact-part input is the repository's pinned TI archive and ledgers. The
SDK checkout is ESP-IDF v6.1 at `fff9895c82d744c7237be8847347bdd1b07c6643`.
Reopened `components/esp_eth/src/esp_eth.c` at `esp_eth_driver_uninstall`
and compared its lifetime with `src/esp_idf/Phy.cpp` and the existing SDK
source and host review. Reviewed `.github/workflows/ci.yml` at the base.
Two fresh read-only reviewers used the current model in parallel for
exact-part source and claim tracing. One sampled original I/E and AI/AE.
The other sampled DP83825I and DP83822. The lead checked findings and owns
the guide changes, verification and wrapper request.

| Read-only peer, revision and tree | Relevant files and convention |
| --- | --- |
| MB85RC `b64c75df342456ba868e2200968ce55b9f214368`, clean | `docs/DEVICE_REFERENCE.md`, `docs/IDF_PORT.md`, `docs/RELEASE_CHECKLIST.md`, `include/MB85RC/MB85RC.h`, `src/MB85RC.cpp`, the shared diagnostic console and native example, `test/test_public_contracts.cpp`, `tools/hil_runner.py`. Use a maintained device admission table and separate build/release evidence. Keep DP8382x's declared suffix and package rules. |
| TMP1x2 `8823c989bb967d13e0b76ae9a7519e316c2704d6`, clean | `Doxyfile`, `tools/check_doxygen.py`, `tools/check_contracts.py`, `tools/test_check_doxygen.py`, `include/TMP1x2/TMP1x2.h`, `src/TMP1x2.cpp`, `examples/common/Tmp1x2Cli.cpp`, `tools/hil_tmp1x2_runner.py`. Use generated-page inspection, negative fixtures and the header contract. Keep PHY-specific ownership and frame bounds. |
| TCA9548A `bde6af0cbcd475a73c07493d26dd058c31a085a5`, clean | `include/TCA9548A/TCA9548A.h`, `src/TCA9548A.cpp`, `examples/common/Tca9548aCli.cpp`, `tools/tca9548a_hil.py`, `tools/test_hil_artifacts.py`, `docs/VALIDATION_STATUS.md`. Adapt identity and hash/length replay evidence to the PHY's two-file protocol. Keep dry plans and simulated trials distinct from fixture results. |
| FieldCore-node `a23d833a863e9513f4afa17641638018666c2081`, clean | `docs/README.md`, `docs/repository_map.md`, `docs/guidelines/README.md`. Use maintained guides for current ownership and dated reports for execution evidence. Network, machine and product responsibilities stay with the application. |

Read each peer's `AGENTS.md` and the parent Projects guidance. Git returned
no status entries for these peers. It warned that the user-level ignore file
was inaccessible. Commands used a process-local ownership setting only.

### Claim samples

| Claim | Source, implementation and executing evidence | Disposition |
| --- | --- | --- |
| DP83826I/E EEE and LEDCR | SNLS647I §8.3.3.1 and table 8-42. `src/DP8382xEee.cpp`, `src/DP8382xPins.cpp`, `test/eee.cpp` and `test/pins.cpp`. `eee_recipe`, `eee_acquisition_failures`, `pins_vectors` and the shared `eee configure/read/status` and `controls pins` routes. | Recipe permissions and literal host vectors establish software behavior. Q1 needs the separately recorded wire probe and peer trial. Q4 requires both entry reads, the indivisible MMD update and both readbacks, then restoration from the indirect route's entry word. |
| DP83826AI/AE EEE, quality and LEDCR | SNLS783A §8.3.3.1, table 8-31 (CR3) and table 8-43 (LEDCR). SDAA067A §§2 and 3.2 differ on Strap11. `src/DP8382xEee.cpp` and `src/DP8382xQuality.cpp`. Both `ai_eee_recipe`/`ae_eee_recipe` and corresponding failure suites exercise C22 00=3300 before vendor 0466=FD00. The A `quality_vectors` and `reset_access` registrations check TX100/TX10 and raw LEDCR write rejection respectively. | An error on the last EEE row can retain the earlier restart effect. The typed `controls quality` operation and collector stay separate from Strap11 EMC qualification. The original I/E CLI writes and Q4 mutation plan exclude A. |
| DP83825I revision 0 | SNLS638C tables 7-5 and 7-6 identify 2000/A140, with a different Linux name association. Tables 7-15 and 7-32 leave the 000C/MISR1 relationship and CDCR[14] completion open. `p25_identity`, `p25_events`, `p25_diagnostics`, `p25_profiles` and `p25_functional_modes` trace the exact RMII scope, including separate `link collect register12`. `src/DP8382xPower.cpp` verifies IEEE down before control at DPDWN[2] (table 7-75). | Both RMII roles are implemented. The original-part deep-power gate cannot be generalized to this typed DP83825I control. Independent recovery and clock grants are required. Q15 and the missing register/calibration/DSP semantics remain open. |
| DP83822 copper and IF/HF FX | SNLS505H §§4 and 7.4.6 and tables 8-16/21. `src/DP8382xLink.cpp` uses PHYSTS-first copper reads and derives forced mode from PHYSTS. `src/DP8382x.cpp` retains the 16-bit saturating RECR on DP83822. `p22_link`, `p22_collector`, `p22_fiber_operations` and `cli_fiber_transcript` exercise the separate copper and FX paths. | Copper uses ten reads in two batches. The four-read FX query reports untracked indications. `fiber refresh` is separate maintenance. I/H lack FX. FX/RGMII stays source-gated and ESP32-P4 admits MII/RMII. |
| DP83822 pin, SFD and wake controls | SNLS505H §7.3.3 and tables 8-78/81/87. `src/DP83822Sfd.cpp`, `src/DP8382x.cpp`, `p22_power_pins_sfd`, `p22_wol` and `cli_control_transcript`. | The MII 120 ns IPG sequence excludes the RX_D3/GPIO3 data pad. Other interface recipes need source evidence. DP83822 uses write-one wake acknowledgement. Original I/E receive-filter SFD control remains separately source-blocked. |
| SDK lifecycle and consumer scope | Pinned SDK uninstall order and host `pinned_driver_raw_rx_lifetime` and `pinned_driver_glue_rx_lifetime` in the prompt 73 logs. The actual component manifest and the packaged example agree with the prompt 74 build path. | Reusable native teardown remains blocked at `native_rx_quiescence`. Stop/fence and terminal retirement retain resources through reboot. P4 links establish SDK integration and do not qualify physical stop, raw frame timing or EtherCAT operation. |

The reviewed checks include literal failure paths, not only table presence.
The original DP83826 SFD configuration setter still needs TI to clarify
RXFCFG1[13]. For the other source items, the linked procedure rows retain
the exact conflicting field and the next required source or instrument work.
Physical blockers include the first electrically verified assembled DUT,
matching image and console, and an exact cold-boot grant. The 13 feature
decisions remain open. Q4 follows the cold boot and requires released LED
routes, a qualified replayable acquisition plan, decoded MDIO and a restoration
grant. Q14 and Q15 retain exact optical and RMII fixture requirements.
[Hardware admission and case requirements](../../hardware-validation.md)

### Focused checks

Windows x64, Python 3.12.10, PyMuPDF 1.27.2.2 and Doxygen 1.13.2.
Local artifacts are in `build/p75-b`. The branch, worktree scope and
document findings were checked with the actual Git diff.

| Layer | Result |
| --- | --- |
| Generated public API | **PASS.** `python -B tools/check_doxygen.py` verified 326 HTML pages and two negative fixtures. Independently generated HTML via `doxygen Doxyfile` and inspected the portable class page for the PHYSTS-first bookends, DP83822 forced mode and RECR saturation text. The relevant output is in `generated-api-evidence.txt`. |
| References, ledger and metadata | **PASS.** `python -B tools/verify_references.py` verified 29 vendor artifacts, 27 extracts and 2,746 local links in 298 Markdown files. `python -B tools/verify_ledger.py`, `python -B scripts/generate_version.py check` and `git diff --check` passed. `python -B build/p75-b/check_fragments.py` resolved 94 local fragments. `python -B -m unittest discover -s test -p 'test_p*_ledger.py' -v` passed 21/21, including the DP83822 and DP83825I original PDF table checks. Online freshness was outside the local checks. |
| Host console and runner | **PASS.** The wrapper-built `dp8382x_cli_fixture.exe` under `C:/esp/build/dp8382x-loop/local-verification/host/test/cli` gave 7 correlated terminal results for original I (session, four help commands, cached link and live link). The DP83822IF/MII fixture with `--variant DP83822IF --mii --fiber` gave 5 (session, fiber help, live untracked link, refresh and its correlated sample token). Both reported `sim-mdio` and unknown firmware. `python -B tools/dp8382x_hil_runner.py dry-run --suite fixture-operations --target host --backend sim-mdio --variant DP83822IF --interface MII --address 1 --medium fiber` reported `executed=false`. `verify-artifacts` replayed `build/p74-b/quickstart-fixture.json` and `build/p73-d/accepted-wol.json` PASS for host protocol. |
| Standard native host | **NOT RUN for this edit.** Wrapper acceptance `20261205-040204-acceptance-36092` passed 656/656 at `8f521bccc3ae038a36f0d771f10371d8cf127113`, including the sampled host tests. Prompt 73 recorded 409/409 pinned-driver host tests at `3e6ccfb`. |
| Portable and package consumers | **NOT RUN for this edit.** Both clean consumers and the tests-OFF Release quick start passed at `8f521bc`. The package SDK snippet now uses the same isolated SDKCONFIG form already verified by prompt 74. [Consumer acceptance](74-docs-user-consumers.md#phase-d-acceptance) |
| SDK link | **NOT RUN for this edit.** The prior archived basic ESP32-P4 link at `8f521bc` used the pinned SDK with the board gate closed. The prompt 74 checkout build records cover both examples. [SDK evidence](74-docs-user-consumers.md#phase-d-acceptance) |
| Remote CI | **NOT RUN for prompt 75.** The six hosted jobs passed for `9dbea9972dc41058bcfbad81177cd6cb1544c27b` in run 47338367682, attempt 1. [CI checkpoint](71-ci-checkpoint.md#phase-d-final-verification) |
| Physical | **NOT RUN (0 cases).** Fixture and authorization gates above remain open. |

## Phase c independent review

The wrapper verified `main` and `origin/main` at
`cd1e8c042f65be2d5d5b77cfee75a62367f2f7c9` on 6 December at 00:18:24
Prague time. Two fresh read-only reviewers examined `872914f..cd1e8c0`
in parallel. Both used the current model for source and contract review.
The lead verified their findings against the implementation, registered
tests and original PDFs. The four peer revisions in the source audit still
matched and their status listings were empty.

| Review finding | Verified correction |
| --- | --- |
| Power observation and configuration counts | `readPowerStatus` in `src/DP8382xPower.cpp` uses three direct frames on the DP83826 grades. DP83825I and DP83822 also read DPDWN, requiring seven frames in two callbacks. The original nine-frame configuration count has its own scope. `test/p25_modes.inc` rejects six frames and accepts seven. `test/p22_optional.inc` checks the DPDWN word. The power guide, public comment and console help now identify the additional read. |
| Exact-part citations | Original PDF inspection confirmed SNLS638C tables 7-5/6 for identity (pp. 41–42) and 7-75 for DPDWN (p. 71). SNLS783A tables 8-31 and 8-43 cover CR3 and LEDCR (pp. 63 and 71). The claim samples above use those tables. |
| Copper and optical observations | `src/DP8382xLink.cpp` and `test/p22_fiber_operations.cpp` distinguish ten copper reads from four raw FX reads. The link brief, architecture, console help and SDK callback table now distinguish them. The original forced-PHYSTS gate is scoped to the original part. DP83822 copper uses PHYSTS[2:1]. The native factory still budgets for copper on either medium. |
| Destructive sources and counters | The public header, `acquireEvidence` and `_retainEvidence` in `src/DP8382x.cpp` establish the common sources, the extra DP83825I request, the DP83822 RCSR indirect read and the DP83822 full-word sums. The API, access, quality and counter guides now reflect these in addition to raw aggregate fields. SNLS505H tables 8-21 and 8-87 establish RECR and wake-clear semantics. |
| DP83825I bilateral LPI | `src/DP8382xEee.cpp`, the shared CLI proof check and `test/p25_modes.inc` admit force code 3 with independent partner confirmation and resolved 100 Mbit/s link. The vector succeeds with zero partner EEE advertisement. The CLI and LPI guides now state the local controls, two entry paths and host-owned exit interval. |

### Phase c checks

Windows x64, Python 3.12.10, Doxygen 1.13.2. The checked edits change guides,
public comments and shared CLI help strings. The driver, command grammar
and runner are unchanged. Outputs are under `build/p75-c`.

- **Focused host PASS.** Configured with `cmake -S . -B build/p75-c/cli -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=ON` and built `--target dp8382x_cli_fixture`. Sent `session phase-c`, `help link`, `help power`, `help lpi`, `link read`, `link partner` and `power read` to each simulated console. Both the DP83825I RMII follower and DP83822IF MII/FX returned 7/7 correlated OK records. The FX responses withheld partner and mode validity. See `DP83825I-console.log` and `DP83822IF-console.log`.
- **Documentation PASS.** `python -B tools/check_doxygen.py` verified 326 generated pages and both negative fixtures. Independently generated the class page from `Doxyfile` and checked the copper/FX brief, seven-frame power budget and RECR text. `generated-api-evidence.txt` records the matches. `python -B -m unittest discover -s test -p 'test_p*_ledger.py' -v` passed 21/21. Reference integrity passed for 29 payloads and 27 extracts. Local link checks passed for 2,750 links in 298 Markdown files and 96 fragments in the 19 changed Markdown files. The ledger, generated-version and diff whitespace checks passed.
- **Checkout SDK link PASS.** Built both examples with `scripts\idf.cmd -C examples/esp_idf/<app> -B <dir> --no-ccache -D IDF_TARGET=esp32p4 -D SDKCONFIG=<dir>/sdkconfig build` on ESP-IDF v6.1 at `fff9895c`. Build directories under `C:/esp/build/dp8382x-loop` were `75cb` (basic) and `75co` (owner). Both compilation databases include the reviewed CLI, both boards were disabled, and the firmware source identity was `cd1e8c0 / dirty`. ELF SHA-256 values were `827663a08576ce4d43c6ef865b9631aa1aa33d98c05bfb166e634e7fac3db002` (basic) and `a129b3275c0af2af37288db09b339d4188101fde7c837cc05956252c41d155a5` (owner). The BIN sizes and hashes are in `sdk-images.txt`.
- **Standard native, portable and package acceptance pending.** Wrapper native receipt `20261206-001338-native-6552` passed 656/656 on the phase b working tree with base `872914f`. Phase d requires acceptance on the synchronized phase c edit. Check the clean archive and its consumers, including the archived P4 example containing the updated help.
- **Remote CI NOT RUN for 75. Physical NOT RUN (0 cases).** The prompt 71 CI SHA and the fixture, SDK lifetime and source gates recorded above still apply.

## Phase d acceptance

Accepted on Windows x64 on 6 December 2026 at
`fe9d8936dfc91c87c2083d5c503d739aca872d16`. The wrapper verified `main`
equal to `origin/main` at 00:47:48 Prague time. The clean-source wrapper receipt
`local-checks/20261206-010203-acceptance-69868/receipt.json` identifies that
revision. The lead reviewed `872914f..fe9d893` and the acceptance receipts.
Two fresh read-only reviewers using the current model worked in parallel.
One checked exact-part link, power, collector and LPI claims against code,
literal tests and pinned sources. The other checked package isolation,
SDK identity, receipts and evidence scope. Both found the accepted diff
consistent with the prompt. The implementation delta consists of guides,
public comments and three CLI help strings.

| Layer | Acceptance |
| --- | --- |
| Native host | **PASS.** The clean-source wrapper receipt records Git whitespace, Release configure, build and CTest at exit 0. CMake used Ninja with `DP8382X_BUILD_TESTS=ON` under `C:/esp/build/dp8382x-loop/local-verification/host`. CTest passed **656/656** in 205.57 seconds. |
| Portable and package consumers | **PASS.** The checkout `test/consumer` Release build with tests OFF passed **2/2** CTests in `build/p75-d/public-consumer`. `git archive --format=tar.gz -o build/p75-d/DP8382x.tar.gz HEAD` and `python -B tools/check_package.py build/p75-d/DP8382x.tar.gz --consumers --work-dir build/p75-d` checked 174 files and built and ran both the extracted and relocated consumers. Archive SHA-256 `2bdd0c2f32824fb09b30d9635629b9482cf67e33c41a2b569e96696e8420c226`. The documented tests-OFF Release quick start passed **1/1** from the separate `build/p75-d/portable-extracted` tree and restored the profile after the simulated timeout. CMake 4.0.1, Ninja 1.12.1 and GCC 15.1.0. See `consumers.log` and `portable-quickstart.log` under `build/p75-d`. |
| Archived SDK component | **PASS.** Ran `python -B tools/check_package.py build/p75-d/DP8382x.tar.gz --sdk --windows-clangd-archive <pinned-archive> --work-dir C:/esp/build/dp8382x-loop`. The archive came from `C:/esp/v6.1/tools/dist/clangd-esp-21.1.3_20260408-x86_64-w64-mingw32.tar.xz`. The successful invocation used process-local Git ownership for both checkouts and `build/p75-d/sdk-temp` for temporary tool extraction. The archived wrapper linked the basic project and 20 component units on ESP-IDF v6.1 at `fff9895c82d744c7237be8847347bdd1b07c6643`. Board readiness was disabled and firmware Git identity was `unknown / unknown`. The 799,280-byte BIN SHA-256 was `726c23947721ca1b1ab22662b3ab63712cd2099dad6937be337de595f0eea1cf`. ELF SHA-256 was `46a845672877389feec6188c00ed201fa9249f8ce05c8ae5f9a3b6167967d69a`. See `build/p75-d/sdk.log`. |
| Checkout SDK link | **PASS on phase c inputs.** Both board-disabled checkout examples linked on the same pinned SDK, with firmware source identity `cd1e8c0 / dirty`. The phase c checks record both image hashes. |
| Offline console and runner | **PASS.** The exact-revision wrapper-built fixture returned **14/14** correlated OK records across two sessions, DP83825I RMII follower and DP83822IF MII/FX. The three help strings appeared and FX reported untracked observations with partner and resolved mode withheld. `python -B build/p75-d/check_console.py` records the exercise. Phase b holds the dry-plan and artifact replay receipts. |
| Documentation | **PASS.** Doxygen checked **326 pages** and rejected **2** negative fixtures. Exact-part PDF/ledger tests passed **21/21**. `python -B tools/verify_references.py` checked 29 payloads, 27 extracts and 2,751 local links. The phase c fragment checker resolved 97 fragments across 19 changed Markdown files. `python -B tools/verify_ledger.py`, `python -B scripts/generate_version.py check` and `git diff --check` passed. Phase c holds the representative generated-class-page inspection. |
| Remote CI | **NOT RUN for prompt 75.** The six hosted jobs passed on `9dbea9972dc41058bcfbad81177cd6cb1544c27b` in run `47338367682`, attempt 1. [CI checkpoint](71-ci-checkpoint.md#phase-d-final-verification) |
| Physical | **NOT RUN (0 cases).** Prompt 72 needs the identified electrically verified DP83826IRHBR assembly, matched image and console, and an exact cold-boot grant. Prompt 73 Q4 follows that boot and needs released LED outputs, qualified replayable acquisition, decoded MDIO and restoration authorization. All thirteen decisions remain open, including Q14 optical and Q15 RMII. Original DP83826 SFD detection configuration requires exact-part TI clarification. Native reusable teardown requires a verified RX quiescence route. |

Phase d closes the feature-claim and evidence-guide acceptance. The closeout
changes this report and the progress row. The wrapper owns the closeout
commit and remote equality check.
