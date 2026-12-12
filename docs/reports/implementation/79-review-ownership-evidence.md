# 79 — Independent ownership, bounds and evidence review

## Phase b findings

Phase b fixed five reproduced software findings. The first checkpoint covered the runner. The [driver fixes and checks](#driver-fixes-and-checks) cover retained optical results and SDK agreement after an advertisement changes.

The review froze clean `main` at `11226b477f81714ba2062801bdbfb6f530510a61`,
with no staged or working patch. The wrapper verified upstream equality at
00:38:44 on 12 December 2026. The closeout commit contains exactly the report
and progress paths in `commit_20261212-003124.json`. Its parent is the
[accepted silicon implementation](78-review-silicon.md#phase-d-acceptance)
at `22010f6982cea3c9d882563b47a02d2d1d883376`. The original execution base is
`5e148fffde074b85fadc15d8ff66fe2c77111036`. No ledger procedure is assigned
to implementation stage 79.

Two fresh read-only reviewers worked in parallel on the frozen tree. Both
used the session model to trace cross-file state and evidence. One followed
the public core, adapter, SDK and retained results. The other followed the
CLI, runner, test registration and package consumers. The lead checked all
five findings against the implementation and exercised each one offline.

### Findings and dispositions

| Severity and disposition | Reproduction, actual behavior and closure |
| --- | --- |
| High · fixed · fixture deadlines | In `tools/dp8382x_hil_runner.py::Session.accept`, replacing initialization's admission and terminal deadlines together could still pass the compiled fixture plan. The same issue applied to the two selftest samples. The producer's `CONFIG_US` and `DIRECT_US` in `examples/common/Dp8382xCli.cpp` are 5,000,000 and 2,000,000 µs. The shared admission check and the sample check now enforce those upper bounds against the firmware record clock, while preserving token and deadline equality. `RunnerTests.test_compiled_fixture_and_full_identity` accepts exactly the ceiling and rejects one microsecond more with every copy changed consistently. A later delivery of a frozen operation result is distinct from its admission. |
| Medium · fixed · initialization restoration | `cases_for` accepted the restoration flag on DP83825I even when the returned SOR1 or RCSR contradicted the declared role. The stored case failed while restoration passed. The runner now checks current part-specific strap evidence before crediting restoration. Campaigns and fixture replay share the DP83825I SOR1[3]/RCSR[7] role check. `test_dp83825_restoration_requires_the_declared_clock_role` tests both declared roles, changes each role bit, each validity flag and staleness, and checks that the primary remains OK while restoration fails. A separate DP83826I replay falsifies strap freshness. |
| High · fixed · failure before stalled close | An injected degraded health record failed the passive case. A subsequent stalled close forced the old single-session aggregate to INCONCLUSIVE. New serial manifests use schema 2 to give an established case or restoration FAIL precedence. The carrier still takes its bounded exit 2. A published verdict is included in best-effort diagnostics. Schema-1 pairs verify under their recorded rules. `SerialTests.test_known_failure_survives_stalled_close` exercises the child process, the two files, rejection of a changed schema-2 verdict, and historical replay. The soak test checks both schema versions. |
| High · fixed · retained optical operation result | On DP83822IF and HF, configure forced 100/full, leave the result pending, change BMCR duplex and issue the four-read optical observation before taking the token. The original implementation attached a later mismatch (expected `2100`, observed `2000`) to an OK result. Live settings correctly became DIRTY. `src/DP8382xLink.cpp::readLinkStatus` now updates live settings without attaching a mismatch to that result. |
| High · fixed · running SDK agreement after ANAR drift | On a running DP83825I RMII leader, change ANAR from `0101` to `0501`. The timer returned OK, kept `rawAnar=0101`, VERIFIED and UP, and allowed continued operation. A timeout immediately after ANAR withdrew UP but left settings VERIFIED. `src/DP8382x.cpp::_retainEvidence` now retains the delivered contradiction in both cases. |

### Source and coverage

The [transaction regressions](53-regression-transaction-ownership.md#phase-d-final-verification)
ran 647 Release CTests at `65ec309`. In `native_cli_cross_entry_boundaries`
the holder retained one mutex take/give across 4/4/5 modeled MDIO frames
for an MMD read, write and masked update. The [lifecycle regressions](54-regression-lifecycle-deadlines.md#phase-d-final-verification)
ran 662 Release CTests at `7fbdab2`, including `operation_slice_bound`,
`operation_poll_schedules`, `native_board_reset_window` and
`native_mdio_elapsed_deadlines`. The later variant, CLI/evidence and
packaging deltas were the review boundary. Prompt 78 supplied the reset,
partial ALCD sample and running mode/isolation cases for comparison.

- **Transaction owner.** `src/DP8382x.cpp::makeMmdBatch` constructs whole
  words, including vendor selectors `001F` and `401F`.
  `src/esp_idf/Phy.cpp` installs rejecting raw SDK hooks. Its native batch
  takes the shared controller mutex once, checks the guarded read before the
  dependent write and releases the mutex before publication or scheduled
  waits. An uncertain terminal MAC outcome quarantines the controller.
  The pinned SDK's `components/esp_eth/src/esp_eth.c` raw ioctls and
  `src/phy/esp_eth_phy_802_3.c` indirect helpers were inspected alongside
  the installed public route. The shared core owns the selectors and payload.
- **Bounds.** At ESP-IDF v6.1 `fff9895c82d744c7237be8847347bdd1b07c6643`,
  `components/esp_eth/src/mac/esp_eth_mac_esp.c` can return busy before
  issuing a command. After issue, it samples busy every nominal 100 µs up to
  a 1,000 µs delay total. Scheduler and callback overhead still need a
  qualified bound. The adapter floors RTOS tick allowances, reserves
  per-batch and per-frame costs and records late effects. Board preparation
  reserves shared-bus silence and releases the controller mutex before pin
  callbacks and readiness waits. The distinct TI timing columns and the
  board-specific elapsed-time gate are recorded in [SDK evidence](../../reference/library-sdk.md).
- **Attribution and retention.** In `src/DP8382x.cpp::_execute`, a managed
  logical transaction updates health once. The valid frame prefix updates
  transport counts and destructive evidence independently of later failure.
  `test/health.cpp::lifecycle` checks seven callbacks and twenty frames,
  then tests cached access with unchanged callback and clock counts.
  `test/mmd.cpp` uses literal selectors. `test/cli/processor.cpp::loss`
  checks zero owner reads after malformed input, and the bounded console
  tests exercise saturation. `test/support/Check.h` rejects empty suites.
  The CLI Release registrations explicitly undefine NDEBUG. The new runner
  regressions change real fixture bytes independently of production masks.
- **Package and workflow.** `tools/check_package.py` compares the archive to
  Git blobs, excludes development/vendor files, disables discovery of
  optional maintainer tools for portable consumers and builds an installed
  consumer after moving its prefix. The workflow at the entry SHA retains
  push, pull request and manual triggers, pinned SDK inputs, and separate
  host, sanitizer, documentation, package and firmware jobs.

| Current read-only peer, clean on main | Source reopened and convention used |
| --- | --- |
| TMP1x2 `0d5b1ab0858db48cb7ce5210097498e2b95461ca` | `include/TMP1x2/TMP1x2.h::HealthSnapshot`, `src/TMP1x2.cpp::track/terminalTransportStatus`, `test/jobs/test_jobs.cpp`, `examples/common/Tmp1x2Cli.cpp` and AGENTS.md. Preserve terminal callback errors, saturating counters and token-scoped results. PHY management health has separate link, configuration and application evidence. |
| MB85RC `af1aba71d72eb39742d0beac8a0cc5ed73a462d9` | `include/MB85RC/MB85RC.h`, `src/MB85RC.cpp` variant selection/read/recovery, `test/test_basic.cpp`, `examples/common/CliShell.h`, `tools/hil_runner.py`, `tools/test_hil_runner.py` and AGENTS.md. Adopt independent variant checks, retained partial responses and no reconnect on uncertain framing. The PHY runner additionally binds boot, nonce and operation. |
| TCA9548A `373a75dde44a6db441fac439d12174623de5263f` | `tools/test_hil_artifacts.py` checks preserved identity, transcript hashes and path collisions for `tools/tca9548a_hil.py`. Adopt the integrity checks with this repository's two-file artifact format. Its AGENTS.md and the common project rules were checked. |

### Runner checkpoint checks

Checks ran on Windows x64 on 12 December 2026. Logs and the two local
reproduction programs are in `build/p79-b`. The CLI executable came from the
Release checkout build accepted at prompt 78. The Python files under test
came from this working tree.

| Layer | Result |
| --- | --- |
| Host runner | **PASS after correction.** Before the fixes, the altered initialization deadline passed, ten clock-role mutations credited restoration and the stalled-close case lost its aggregate FAIL. The ten compiled-fixture CTests first passed 9/10. The soak test projected a new receipt into a single-session receipt while expecting schema-1 semantics. It now checks both versions explicitly. The affected runner, serial and soak recheck passed 3/3. Protocol tests passed 16/16 and artifact tests 12/12. Full native acceptance for this patch belongs to the wrapper. |
| Pinned SDK host | **PASS, 11/11** existing cross-entry, raw-rejection, reset-window, elapsed-deadline and DP83825I mode-drift cases. The new independent ANAR probe reproduced the original ANAR defect on the same host build. |
| Portable/package consumer | **PASS** for the frozen entry archive. All 174 files matched `11226b4`, SHA-256 `9404a31697223f0bd7f85d9fca55d1242ecdbc5476b0ca11deb3140952f48b8c`. Both the extracted tests-OFF project and the relocated installed consumer built and executed with GCC 15.1.0. |
| ESP32-P4 SDK link | **NOT RUN** in this runner checkpoint. The accepted implementation at `22010f6` passed two checkout links and one exported link. Repeat the affected links when the driver changes. |
| Source records | **PASS.** The pinned SDK header encoding probe exercised 256 control and 16 data vectors and reproduced 192 partial-control hazards. The ledger passed. Reference verification checked 29 payloads, 27 extracts and the local links. |
| Remote CI | **NOT RUN** for 79. The six successful prompt 71 jobs tested `9dbea9972dc41058bcfbad81177cd6cb1544c27b`. |
| Physical | **NOT RUN, 0 cases.** Prompt 72 needs the identified and electrically verified DP83826IRHBR assembly, matched image/console and cold-boot grant. Prompt 73 Q4 also needs released LED outputs, replayable acquisition, decoded MDIO and restoration authorization. The 13 physical decisions, original DP83826 SFD clarification, optical Q14, RMII Q15 and native RX quiescence retain their gates. |

```text
ctest --test-dir build/p76-b2-tests -R "^cli_hil_(runner|serial|campaign|features(_p22_p25|_p26_grades)?|soak|interruptions(_diagnostics|_controls)?)$" --no-tests=error --output-on-failure -j 1
ctest --test-dir build/p76-b2-tests -R "^cli_hil_(runner|serial|soak)$" --no-tests=error --output-on-failure -j 1
ctest --test-dir build/p76-b2-tests/pinned -R "^(native_(cli_cross_entry_boundaries|rejected_raw_reads|board_reset_window|mdio_elapsed_deadlines)(_(100|333)hz)?|p25_native_observation_mode_drift)$" --output-on-failure --no-tests=error
python -B -m unittest discover -s test -p test_hil_protocol.py
python -B -m unittest discover -s test -p test_hil_artifacts.py
python -B tools/probe_sdk_mmd.py C:/esp/v6.1/esp-idf/components/esp_eth/include/eth_phy_802_3_regs.h --compiler gcc
git archive --format=tar.gz -o build/p79-b/entry.tar.gz HEAD
python -B tools/check_package.py build/p79-b/entry.tar.gz --consumers --work-dir build/p79-b
python -B tools/verify_ledger.py
python -B tools/verify_references.py
git diff --check
```

The [runner guide](../../hil-runner.md) and changelog describe the behavior
change. The public C++ header/Doxygen inputs, README quick starts, CLI wire
grammar and register/feature ledgers have no changed contract in this
checkpoint. The wrapper owns native acceptance and synchronization.

## Driver fixes and checks

The wrapper synchronized the ten runner, test and documentation paths at
`e9773e5e8a8c6cc8cb5ad58aef0cecec4f48d2f3` on 12 December at 01:02:54.
Precommit receipt `20261212-005917-native-69908` passed whitespace,
Release configure/build and 656 native tests on the runner patch against
`11226b4`. Two fresh read-only reviewers traced the optical operation slot
and negotiated advertisement separately on clean `e9773e5`. Both used the
session model for cross-file ownership analysis. The lead checked each call
site, registered the regressions, reproduced both failures before the driver
edits and checked the integrated diff.

- **Optical result.** The configuration owner verified BMCR `2100` and
  finished. A later four-frame observation saw `2000` on both IF and HF.
  It cost one callback, dirtied live settings and preserved the desired full
  duplex. Token delivery took zero controller or clock calls and returned OK
  with its original mismatch and cleanup evidence. A link read between
  configuration admission and the first poll also left that operation free
  to verify its own result. Active quality, analog and collision procedures
  retain their explicit mismatch destination in the collector.
- **Copper agreement.** The collector keeps the verified-at-entry decision
  across a delivered batch prefix and uses the configuration owner's ANAR
  verification mask. A simultaneous BMCR contradiction still leaves the
  later ANAR word observable. A complete read of `0501` retained the
  physical link sample, withdrew SDK agreement and published DOWN once. On
  ALNPAR timeout the prior complete link sample became stale, settings kept
  `0501`, desired pause stayed clear, and MDIO_TIMEOUT remained primary.
  DP83825I ANAR[14] is reserved in SNLS638C table 7-7. Changing it retained
  the raw negotiated word and preserved agreement. In forced mode, a change
  in ANAR[10] appeared only in the link sample. Typed next-page readback
  remains within its polling owner.
- **Failure evidence.** The prerepair fiber test reported two unexpected
  mismatch records. The pinned host test failed on the stale verified ANAR.
  During recheck a test counted a timed-out read as a delivered frame.
  The instrumented MAC records the read call before consuming its scripted
  error and appends a frame only on delivery. The corrected test checks
  both six calls/five delivered frames on timeout and ten/ten on success.

| Layer | Result on the driver patch against `e9773e5` |
| --- | --- |
| Host driver | **PASS.** Debug and Release each passed 196 focused CTests covering optical operations, link, forced and negotiated settings, verification, quality, analog and electrical procedures. |
| CLI and offline runner | **PASS, 11/11.** The rebuilt Release CLI fixture passed its diagnostic transcript and all ten runner, serial, campaign, feature, soak and interruption suites. |
| SDK host | **PASS, 411/411.** The build verified the pinned ESP-IDF v6.1 inputs at `fff9895c82d744c7237be8847347bdd1b07c6643`. The DP83825I timer test also passed separately. |
| Portable consumers | **PASS.** Both checkout tests-OFF executables ran with exceptions disabled. All 174 archive files matched the checkpoint, SHA-256 `95e349d9c233549fa145d53643c26430648cd836afa621e410dae43873e45305`. The development export overlaid the seven changed package paths, then built and ran the extracted portable example and the relocated installed consumer. GCC 15.1.0, CMake 4.0.1, Ninja 1.12.1. |
| ESP32-P4 SDK link | **PASS, 3/3.** Basic and owner linked from the checkout with identity `e9773e5 / dirty`. The development export linked the basic application using 20 exported component units with identity `unknown / unknown`. Each build disabled board readiness. |
| Documentation and source records | **PASS.** Doxygen validated 328 pages and rejected five negative fixtures. Checker unit tests passed 8/8, ledger tests 121/121. Reference and ledger validators passed. The pinned SDK header probe checked 256 control and 16 data vectors and reproduced 192 partial-control hazards. |
| Remote CI and physical | **NOT RUN** for prompt 79. Physical cases executed: 0. Prompt 71 CI tested `9dbea9972dc41058bcfbad81177cd6cb1544c27b`. Prompt 72/73 grants and the physical and source gates above retain their existing dispositions. |

| Image | BIN bytes | BIN SHA-256 | ELF SHA-256 |
| --- | ---: | --- | --- |
| Checkout basic | 800848 | `0b413c33cba24000d126d39c5ef53c24f30ce3f3569f11ce52c6163f790a41a6` | `2e3d43d17f80fa4321ba8eb32ea0e85e51b7c6ac05b2c176e26bd76610778c97` |
| Checkout owner | 675792 | `c4a0a29a3ecf28895258e066cbe2982a9c2044e3783806d893e2e774f4365dae` | `db2236a53cf46bb1841082c056b602d1432c0583d4e39a7c76e0c2df732c8c43` |
| Export basic | 800784 | `af6abe2453039f0eaaf8581a8c6b9c2f767c3f7f95a0d3678f72c5f24ecc5a19` | `e7aa4cf815a34e3b56db5444a1926f29a92488d3c2565b5bf461a8bfecf9505e` |

Logs and the development export driver are in `build/p79-b2`. For the two
core configurations use PowerShell with `$b` set to `build/p77-b-debug` and
`build/p76-b2-tests` respectively. The two one-case red checks used the
Release fiber target and pinned native host target before the source edits.

```powershell
cmake --build $b --parallel 4 --target dp8382x_fiber_tests dp8382x_link_tests dp8382x_forced_tests dp8382x_negotiation_tests dp8382x_verify_tests dp8382x_quality_tests dp8382x_analog_tests dp8382x_electrical_tests
ctest --test-dir $b -R '^((ai_|ae_|e_|p22_|p25_)?(link|forced|negotiation|verify|quality|analog|electrical)(_|$)|p22_fiber_)' --no-tests=error --output-on-failure -j 4
ctest --test-dir build/p76-b2-tests -R '^p22_fiber_operations$' --no-tests=error --output-on-failure
ctest --test-dir build/p76-b2-tests/pinned -R '^p25_native_observation_mode_drift$' --no-tests=error --output-on-failure
cmake --build build/p76-b2-tests/pinned --parallel 4
ctest --test-dir build/p76-b2-tests/pinned --no-tests=error --output-on-failure -j 4
cmake --build build/p76-b2-tests --parallel 4 --target dp8382x_cli_fixture
ctest --test-dir build/p76-b2-tests -R '^cli_(diagnostic_transcript|hil_(runner|serial|campaign|features(_p22_p25|_p26_grades)?|soak|interruptions(_diagnostics|_controls)?))$' --no-tests=error --output-on-failure -j 1
cmake --build build/p77-b-noexceptions --parallel 4
python -B test/check_ci_consumers.py test/consumer build/p77-b-noexceptions
scripts\idf.cmd -C examples/esp_idf/basic -B C:/esp/build/dp8382x-loop/76bb --no-ccache -D IDF_TARGET=esp32p4 -D SDKCONFIG=C:/esp/build/dp8382x-loop/76bb/sdkconfig build
scripts\idf.cmd -C examples/esp_idf/owner -B C:/esp/build/dp8382x-loop/76bo --no-ccache -D IDF_TARGET=esp32p4 -D SDKCONFIG=C:/esp/build/dp8382x-loop/76bo/sdkconfig build
git archive --format=tar.gz -o build/p79-b2/entry.tar.gz HEAD
python -B build/p79-b2/dev_export.py portable
python -B build/p79-b2/dev_export.py sdk
python -B tools/check_doxygen.py
python -B -m unittest discover -s test -p test_check_doxygen.py
python -B -m unittest discover -s test -p '*ledger*.py'
```

The development export uses `tools/check_package.py` to validate the entry
archive, extract the overlaid payload and run each consumer. The SDK export
root is `C:/esp/build/dp8382x-loop/79b2/src`. Both checkout builds used
the cached Win64 esp-clangd tool. The exported build used the pinned
`clangd-esp-21.1.3_20260408-x86_64-w64-mingw32.tar.xz`. Each SDK check
used process-local SDK Git access and a scoped temporary directory.
The ledger, reference, SDK encoding and whitespace commands are listed in
the runner checkpoint. Changes to the public observations are documented
in Doxygen, the changelog and the link and ESP-IDF guides. README quick
starts invoke the same APIs. Register facts, feature coverage, procedure
assignments and the CLI grammar did not change.

## Phase c independent review and fixes

The wrapper verified clean `main` equal to `origin/main` at
`b74af7af6d55b11f05146eae87de52185b77b413` at 01:20:06 on 12 December.
Its eleven committed paths match `commit_20261212-010256.json`. Precommit
receipt `20261212-011537-native-58764` passed whitespace, configure, build
and 656 native tests on the driver patch against `e9773e5`.

Two fresh read-only reviewers traced the combined `11226b47..b74af7a` diff
in parallel. Both used the session model for cross-file reasoning. One
examined the collector, active feature and retained optical result, copper
observation and native timer. The other examined the CLI producer, command
correlation, restoration, incomplete capture and schema-1/2 replay. The lead
checked both handoffs against the code, tests and actual diff. The peer
revisions in the phase b table still matched clean peer trees. The pinned
SDK raw ioctl and MAC polling source, test registrations and workflow
definitions still support the phase b ownership and timing conclusions.

| Severity and disposition | Reproduction, fix and closure |
| --- | --- |
| High · fixed · collision start | Change negotiated BMCR to forced `2100` after MII preflight. Previously a link read retained the mismatch and left activation pending. The dependent batch could set bit 7 and incur cleanup debt. The collector now freezes the start on the independent read. The activation batch also checks the preflight mode under the controller lock. In `test/electrical.cpp::collision`, both paths return the observed mismatch with zero BMCR writes and zero new cleanup debt. Stop still has its own clear procedure. |
| High · fixed · SDK crossover agreement | On a running DP83825I, change PHYCR from `8001` to `0001`. The timer delivered the word while settings retained the old routing and SDK agreement. `_retainIndependentSettings` now keeps the raw word and uses the configuration owner's routing mask. The timer withdraws UP once. A timeout on the ninth read stays primary. SNLS638C table 7-28 distinguishes automatic selection, the manual pair and pause status. `p25RoutingObservation` checks complete and partial delivery, a manual pair change, inactive bit 14 in automatic mode, and bits 13:12. |
| High · fixed · selftest deadline | A first successful sample recorded at the common deadline could be followed by a second successful sample and PASS. `Dp8382xCli.cpp::selftestStep` checks time again before the second call. `Session.accept` rejects that sequence and still accepts a final sample recorded at expiry. The test moves the firmware timestamps on a compiled transcript while preserving the original deadline. |
| Medium · fixed · retained command delivery | A campaign or compiled setup rejected a successful token delivered after expiry, even though polling had already frozen the result. `CampaignSession.accept` and `baseline_reply` now apply the time allowance at admission and correlate the terminal token and original deadline. Compiled verify and IRQ setup tests deliver the terminal one microsecond after expiry. Direct commands retain their existing timing checks. |
| High · fixed · interrupted serial evidence | A passing passive transcript with a stalled close could verify after changing the manifest's case and aggregate to FAIL. The verifier now rebuilds single-session case claims from confirmed commands, transcript and intervention receipts. Schema 3 records the byte boundary supplied to the case decoder before teardown and recovery. Schema 2 retains its failure precedence and replays the available command prefix. Schema 1 retains its historical aggregate. Injected serial tests cover a genuine failure, a fabricated failure with unchanged RX bytes, invalid byte boundaries, and a late reply completed during nonce recovery. Soaks keep their existing consumed-record boundary. |
| Medium · fixed · initialization restoration | Changing only the terminal's `temporary` flag to 1 could leave restoration PASS. `cases_for` now requires a cleared temporary override before it credits claimed restoration. The compiled transcript regression retains primary OK and reports restoration FAIL. |
| Medium · fixed · CI fixture inventory | The lead found that the phase b DP83825I role regression skipped without a fixture but had no selector in `test/check_ci_python.py`. Unbuilt discovery requires an exact skip set. The selector now requires the skip in discovery and a passing method in the compiled `cli_hil_runner` log. |

### Phase c checks

Windows x64, working patch against `b74af7a`. Logs are in `build/p79-c`.
The original collision test failed six new assertions and the pinned host
test failed on the retained PHYCR word before the production edits.

| Layer | Result |
| --- | --- |
| Host driver | **PASS.** Debug and Release each passed the 196 focused driver CTests listed in phase b. The electrical filter also passed 22/22 in each build. |
| Offline CLI and runner | **PASS.** The 11 registered CLI and offline suites passed. Final direct rechecks passed 18 serial, 29 campaign, 12 artifact and 16 protocol tests. The final selftest, delayed campaign verify and delayed compiled setup regressions each passed separately. All serial backends used here were injected. |
| Local CI test inventory | **PASS.** `python -B test/check_ci_python.py` verified 303 passes and 80 expected skips in 383 discovered tests. The checker verified all four required fixture methods in a fresh verbose `ctest --test-dir build/p76-b2-tests -R '^cli_hil_runner$' --no-tests=error --verbose` log. |
| Pinned SDK host | **PASS, 411/411.** The DP83825I timer regression also passed separately. The source probe checked 256 control and 16 data vectors and reproduced 192 partial-control hazards at the pinned SDK revision. |
| Portable/package consumers | **PASS.** Both checkout tests-OFF consumers ran with exceptions disabled. The development export matched all 174 files of the entry archive, SHA-256 `70fa246fa99661977745dafc35a4b19e1eb4e4c0ca1c20f9237f21f5cbc0527c`, before overlaying the package changes. Both the extracted executable and relocated installed consumer built and ran. |
| ESP32-P4 SDK link | **PASS, 3/3**, ESP-IDF v6.1 `fff9895c`. Checkout basic and owner embedded `b74af7a / dirty` with BIN sizes 800992 and 675936 bytes. The development export linked 20 component units, BIN size 800928 bytes, identity `unknown / unknown`. Each board readiness gate was closed. Initial pinned/export commands encountered Git directory ownership checks. Rechecks passed with process-local access to the exact checkout and SDK directories. |
| Documentation and source records | **PASS.** Doxygen validated 328 pages and five negative fixtures. Reference, ledger, pinned-header and whitespace checks passed. The public header, electrical, link, SDK and runner guides and changelog reflect the changes. README build entry points, register facts, procedure assignments, feature coverage and CLI wire grammar remain applicable. |
| Remote CI | **NOT RUN** for 79. Prompt 71 tested `9dbea9972dc41058bcfbad81177cd6cb1544c27b`. |
| Physical | **NOT RUN**, 0 cases. The prompt 72/73 fixture grants, 13 physical decisions, original DP83826 SFD clarification, optical Q14, RMII Q15 and native RX quiescence retain their phase b gates. |

Use the phase b focused driver, pinned host, CLI, portable, Doxygen and
checkout SDK commands with the same build directories. The development
export used `git archive --format=tar.gz -o build/p79-c/entry.tar.gz HEAD`
and `python -B build/p79-c/dev_export.py` with `portable` and `sdk` separately.
The SDK export root was `C:/esp/build/dp8382x-loop/79c/src`. The standalone
runner regressions used the compiled fixture from `build/p76-b2-tests/test/cli`.

## Phase d acceptance

**Complete on `3c1291d491eee7d2451d64d5c4c8d4c5d0805b73`.** Prompt 79
closed five phase b findings and seven phase c findings. The phase c commit
contains the 20 paths in `commit_20261212-013208.json`. The wrapper verified
that `main` and `origin/main` matched at 01:53:59 on 12 December 2026.
All checks below used that revision before the report and progress row were
edited. The read-only peer revisions matched the phase b source table.

| Evidence layer | Result on the accepted revision, Windows x64 |
| --- | --- |
| Host driver, CLI and offline runner | **PASS, 656/656.** Clean wrapper receipt `20261212-015400-acceptance-66100` records Release configure, build, CTest and whitespace. The local precommit receipt `20261212-014948-native-30844` had also passed 656 tests on the phase c patch against `b74af7a`. |
| Host sanitizer | **PASS, 196/196.** The focused driver suites from phase b ran in a separate GCC 15.1.0 Release build with UBSan trap mode. |
| Pinned SDK host | **PASS, 411/411.** The build verified the pinned ESP-IDF v6.1 inputs at `fff9895c82d744c7237be8847347bdd1b07c6643`. The executed suites include cross-entry transaction ownership and the running DP83825I agreement regression. |
| Portable and package consumers | **PASS.** Both checkout tests-OFF executables ran with exceptions disabled. The archive's 174 files and directory layout matched the accepted Git tree. Its compressed size was 992,833 bytes and SHA-256 was `daf91c71ddb99a6343964c53617122f64e8cf13437ef4660cdeed139c60ac988`. The extracted project and relocated installed consumer both built and ran with GCC 15.1.0, CMake 4.0.1 and Ninja 1.12.1. |
| ESP32-P4 SDK link | **PASS, 3/3.** Both checkout BIN/ELF pairs contained the full accepted SHA and their generated identity headers reported `clean`. The same archive used for the portable consumers supplied all 20 component units for the extracted basic link, which reported `unknown / unknown` Git identity. Board readiness was disabled for all three images. |
| Documentation and source records | **PASS.** Doxygen validated 328 pages and rejected five negative fixtures. Checker unit tests passed 8/8 and ledger tests passed 121/121. Reference verification checked 29 vendor artifacts and 27 text extracts. The ledger passed. The pinned SDK header probe checked 256 control and 16 data vectors and reproduced 192 partial-control hazards. |
| Remote CI | **NOT RUN** for prompt 79. The six successful prompt 71 jobs tested `9dbea9972dc41058bcfbad81177cd6cb1544c27b`. |
| Physical | **NOT RUN, 0 cases.** Prompt 72 needs the identified, electrically verified DP83826IRHBR assembly, matched firmware and console, and cold-boot authorization. Prompt 73 Q4 also needs released LED outputs, replayable acquisition, decoded MDIO and restoration authorization. The 13 physical decisions, original DP83826 SFD clarification, optical Q14, RMII Q15 and native RX quiescence remain open. |

| ESP32-P4 image | BIN bytes | BIN SHA-256 | ELF SHA-256 |
| --- | ---: | --- | --- |
| Checkout basic | 800,992 | `46ed190ee6120309bdfaedda107641e127dbdd0faf49d28d3911c0ab7368645e` | `b6a5cf58d9ba86c525b319810edf11420a10d0b67eb86f4bbe8342ac5270cb1b` |
| Checkout owner | 675,936 | `b12eb1a5c77b6d19a80ad3498b365a0a7e17cfa50ff93c81050502b1783ee967` | `b1383eabe7b7e18c676428bd0dd400401a7c4f0a03b695527bbd8290135acc7f` |
| Extracted basic | 800,928 | `6f071306c8fda7a5cdb87109ffe5b245ef88b5e609438f8fa0893e20a63ac765` | `5a097188aeaa7fad61381ba3f0cb3b1e5082715e56ba021c22669a6185f4753c` |

Phase d logs and checkout image identities are in `build/p79-d`. The wrapper
used `C:/esp/build/dp8382x-loop/local-verification/host`. The pinned host,
checkout consumers, SDK links and source checks used the phase b commands.
The sanitizer build used the same eight driver targets and CTest filter in
`build/p79-d/ubsan` with `-fsanitize=undefined -fsanitize-undefined-trap-on-error`.
The archive checks used the following commands with a process-local SDK
environment and a temporary directory outside the SDK.

```powershell
git archive --format=tar.gz -o build/p79-d/DP8382x.tar.gz 3c1291d491eee7d2451d64d5c4c8d4c5d0805b73
python -B tools/check_package.py build/p79-d/DP8382x.tar.gz --consumers --work-dir build/p79-d
python -B tools/check_package.py build/p79-d/DP8382x.tar.gz --sdk --windows-clangd-archive C:/esp/v6.1/tools/dist/clangd-esp-21.1.3_20260408-x86_64-w64-mingw32.tar.xz --work-dir C:/esp/build/dp8382x-loop
```
