# 79 — Independent ownership, bounds and evidence review

## Phase b checkpoint

Three runner findings are fixed in this checkpoint. Two reproduced driver
findings remain open. Both affect software behavior and have host reproduction
paths. Neither requires bench access.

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
| High · OPEN · retained optical operation result | `src/DP8382xLink.cpp::readLinkStatus` calls `_retainOwnedMode` in `src/DP8382xConfiguration.cpp` while a successful configuration token can be RESULT_PENDING. On both DP83822IF and HF, configure forced 100/full, leave the result pending, change BMCR duplex and issue the ordinary four-read optical observation before taking it. The delivered primary was OK with a later mismatch (expected `2100`, observed `2000`). Live settings correctly became DIRTY. Close with a regression in `test/p22_fiber_operations.cpp` proving the completed result retains its original mismatch and settings evidence while live trust changes. Preserve mismatch reporting during active procedures. |
| High · OPEN · running SDK agreement after ANAR drift | `src/DP8382x.cpp::_retainEvidence` checks observed BMCR mode and robust crossover. It misses the ANAR read during `readLinkStatus`. On a running DP83825I RMII leader, change ANAR from `0101` to `0501`. The timer returned OK, retained `rawAnar=0101`, VERIFIED, reconciled, UP and no required stop. If the read immediately after ANAR timed out, the adapter already withdrew UP and required stop on the transport error, but settings still said VERIFIED with `0101`. Close with complete/partial acquisitions in `test/esp_idf/host/native.cpp` that retain the observed word, dirty the owned advertisement, withdraw SDK agreement, preserve the timeout and leave desired intent intact. Compare only owned bits for an applicable negotiated profile. Include ignored-bit and forced-profile controls. |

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

### Checks and remaining work

Checks ran on Windows x64 on 12 December 2026. Logs and the two local
reproduction programs are in `build/p79-b`. The CLI executable came from the
Release checkout build accepted at prompt 78. The Python files under test
came from this working tree.

| Layer | Result |
| --- | --- |
| Host runner | **PASS after correction.** Before the fixes, the altered initialization deadline passed, ten clock-role mutations credited restoration and the stalled-close case lost its aggregate FAIL. The ten compiled-fixture CTests first passed 9/10. The soak test projected a new receipt into a single-session receipt while expecting schema-1 semantics. It now checks both versions explicitly. The affected runner, serial and soak recheck passed 3/3. Protocol tests passed 16/16 and artifact tests 12/12. Full native acceptance for this patch belongs to the wrapper. |
| Pinned SDK host | **PASS, 11/11** existing cross-entry, raw-rejection, reset-window, elapsed-deadline and DP83825I mode-drift cases. The new independent ANAR probe reproduced the OPEN defect on the same host build. |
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
Phase b continues with the two OPEN findings above. First reproduce them in
the registered `p22_fiber_operations` and `p25_native_observation_mode_drift` cases.
Use `build/p76-b2-tests` for the Release fiber target
(`dp8382x_fiber_tests`) and its `pinned` subdirectory for
`dp8382x_native_host_tests`. The two independent entry probes and their
literal output are in `retained.cpp/.log` and `advert.cpp/.log` in the
checkpoint log directory. After the fixes, rerun affected configuration,
link, SDK-host and consumer tests and both board-disabled checkout links as
specified in [the prompt 78 build commands](78-review-silicon.md). Phase c
reviews the integrated revision. Phase d requires its clean acceptance receipt.
