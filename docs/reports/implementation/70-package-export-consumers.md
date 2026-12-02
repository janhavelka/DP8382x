# Prompt 70 — Bounded archives and extracted consumers

## Assessment and ownership

The wrapper verified `main` equal to `origin/main` at
`7dd5e55e620dcda2dff6f01bd60fc58878b9c0af` on 2026-12-01 at 11:22:22 Prague
time. Its parent `86666f0` passed the 651-case native acceptance for prompt
69. The two-path closing commit matches `commit_20261201-110203.json`.
Prompt 68 supplies the two-instance portable application and prompt 69 supplies
the committed source membership, SDK manifest and portable CMake install/export.
Prompt 70 owns no ledger procedures.

| Reference | Audit and decision |
| --- | --- |
| TCA9548A `63b356afd6cb90642628e407548cacea3851aa96`, clean | `tools/check_package.py:61–205` and `.github/workflows/ci.yml:94–97` show expected membership, a private snapshot, bounded commands and a separate consumer. No dedicated checker negatives were registered in the audited tree. |
| SCD41 `de7d79754970a6853f6f935493e30937d05f867d`, clean | `tools/check_clean_consumer_compile.py` (`safe_extract`, `compile_link_run`), `tools/check_package_contents.py`, `tools/test_audit_guards.py:33–96` and workflow lines 63–64 and 168–177 show membership, containment and negative tests. The DP8382x checker writes validated regular files individually and uses the committed Git export. |

Both sibling audits reopened `AGENTS.md`, `include/<peer>/Config.h`,
`src/<peer>.cpp`, `examples/01_basic_bringup_cli/main.cpp` and the respective
`tools/tca9548a_hil.py` and `tools/scd41_hil_runner.py`. The builds and evidence
stay separate from checkout and fixtures. PlatformIO is outside the supported
package paths. The lead implemented and checked the package changes.

## Phase (b) implementation

`tools/check_package.py` bounds one compressed snapshot and its actual expanded
tar bytes. It checks framing, the global PAX commit record, exact tracked
file and directory membership, path safety and contents before extraction.
The host build runs the exported tests-OFF application and a separate
`find_package` probe from a relocated installation. Build environments are
isolated, and the checker keeps workspace files in a temporary directory.
`tools/package_process.py` limits combined child output and elapsed time and
terminates the Windows Job Object or POSIX process group. The fixtures cover
archive rejection, snapshot replacement, child failure, output cap, timeout
and cleanup. The README's packaging link still applies. The packaging and test
guides and the changelog describe the new checks.

| Evidence at the phase (b) base | Result |
| --- | --- |
| Source archive | **PASS.** `git archive --format=tar.gz -o build/p70-b/DP8382x.tar.gz HEAD` exported 174 files and 20 directories. SHA256 `bdbe719fefa48ebcb11b7ddbf6395c8a3abca902cb279f22fbc97ee417a1e1bd`. It measured 971355 compressed bytes, 4167680 expanded bytes and 4019308 file bytes. The exact blob checks include the MIT license and reference notices. Vendor archives and derived text, fixtures, development tools and build outputs are absent. |
| Portable/package consumers | **PASS, 2/2.** `python -B tools/check_package.py build/p70-b/DP8382x.tar.gz --consumers --work-dir build/p70-b` checked the exported version and generated `unknown` for both Git identity fields with Git disabled. The renamed portable application and the relocated `find_package` executable both built and ran. The installed portable headers and MIT license matched the export. Windows x64, GCC 15.1.0, CMake 4.0.1, Ninja 1.12.1, Release and Python 3.12.10. See `build/p70-b/portable.log`. |
| Tool fixtures and documentation | **PASS.** Python discovery ran 337 cases with 75 skips, including 16 package cases and 19 version cases. Generated version, reference integrity, ledger and whitespace checks passed. Doxygen generated 326 pages and rejected two negative cases. Logs are under `build/p70-b`. |
| Extracted SDK link | **BLOCKED before configure.** `python -B tools/check_package.py build/p70-b/DP8382x.tar.gz --sdk --work-dir C:/esp/build/dp8382x-loop` reached the exported wrapper for ESP-IDF v6.1 at `fff9895c82d744c7237be8847347bdd1b07c6643`. Activation exited 1 because the local sandbox could not discover the `esp-clangd` executable. See `C:/esp/build/dp8382x-loop/p70-sdk.log`. No ELF or native archive provenance was obtained. |
| Native host, remote CI and physical | **NOT RUN for the phase (b) edit.** The wrapper owns native acceptance. First-execution remote CI belongs to prompt 71. |

Phase (c) reviews the committed diff in two fresh read-only threads, one for
archive framing and containment, and one for child processes and consumers.
Phase (d) needs exact-revision archive runs and a matching native receipt.
The extracted SDK link remains an open gate.

## Phase (c) independent review

The wrapper synchronized all eight requested paths on `main` at
`10db87c5e9fae43296ee5290b704960806ec8b7a`, parent `7dd5e55`. Two fresh
read-only reviewers used the wrapper-selected model in parallel. One traced
the archive bytes from decompression through extraction. The other checked
the child-process lifetime and both consumer build paths. The lead reproduced
the archive case and checked the consumer findings against the tests, wrapper
and pinned SDK sources. The sibling package references above retain their
recorded revisions.

| Finding | Checked change |
| --- | --- |
| Python's tar parser converted a legacy NUL type on `src/` into a directory. | The checker now tests the original type byte. A regression fixture rejects the header before it can satisfy directory membership. |
| The SDK success message printed a constant SHA without checking which SDK configured the image. | The checker requires the generated project description to identify the pinned SDK path, ESP32-P4 target, extracted example, build and sdkconfig. It reads the configured SDK revision before reporting success. Fixtures exercise each metadata field. |
| The launcher clears inherited `IDF_*` settings during activation. | The checker limits its bootstrap PATH, passes `--no-ccache` and selects offline configuration in the exported basic example. A standalone CMake probe checked that the manager is disabled at SDK include time for this switch and retains its caller's value by default. |
| Startup delays could hide a surviving descendant in the timeout test. | The child and grandchild now record their PIDs after taking separate exclusive database locks. The test verifies both locks become available after timeout. POSIX containment covers tools that stay in the launch process group. |

| Evidence on 2026-12-01 | Result |
| --- | --- |
| Archive and portable/package consumers | **PASS.** `git archive --format=tar.gz -o build/p70-c/DP8382x.tar.gz HEAD` and `python -B tools/check_package.py build/p70-c/DP8382x.tar.gz --consumers --work-dir build/p70-c` checked 174 files and 20 directories from `10db87c5`, including both notices. SHA256 `40accf7fa4ddebaaf966935bf46a555a3e220cbfadf17c7132e43503cea41835`, 971915 compressed bytes, 4167680 expanded bytes. Both consumers ran, relocated headers and license matched, and the missing-Git check returned unknown/unknown. Windows x64, Python 3.12.10, CMake 4.0.1, Ninja 1.12.1, GCC 15.1.0, Release. Log at `build/p70-c/portable.log`. |
| Review edits | **PASS.** Package discovery 18/18 and version discovery 19/19. Logs at `build/p70-c/package-tests.log` and `version-tests.log`. Whitespace passed. |
| Host | **PASS for the phase (b) precommit tree.** Wrapper receipt `local-checks/20261201-113615-native-31436/receipt.json` records 651/651 at parent `7dd5e55` with working changes. Phase (d) needs acceptance on the synchronized review revision. |
| Extracted SDK link | **BLOCKED before configure.** The same archive with `--sdk --work-dir C:/esp/build/dp8382x-loop` reached the pinned launcher. Activation exited 1 because the sandbox could not access the installed esp-clangd directory for `esp-21.1.3_20260408`. Log at `build/p70-c/sdk.log`. No extracted P4 image or generated project description was available. |
| Remote CI and physical | **NOT RUN.** Remote CI belongs to prompt 71. |

Phase (d) requires a fresh archive of the synchronized review commit, its
wrapper acceptance receipt and a successful extracted SDK link.

## Phase (d) acceptance checkpoint

The wrapper verified `main` equal to `origin/main` at
`a5b9b5748fd64810be205d6499a62bef77a8ba46` on 2026-12-01. The results below
apply to that revision. The test registration edit still needs a wrapper
acceptance receipt on the synchronized checkpoint.

| Layer | Result |
| --- | --- |
| Host acceptance | **FAIL, 650/651.** The 14:02 wrapper receipt `local-checks/20261201-140207-acceptance-69508/receipt.json` records successful Release configure, build and whitespace checks. CTest ran three suites concurrently and stopped `cli_hil_features` at 180.01 s. The same revision passed 651/651 in the 13:44 receipt. |
| Archive and portable/package consumers | **PASS, 2/2.** `git archive --format=tar.gz -o build/p70-d/DP8382x.tar.gz HEAD` produced 174 files and 20 directories. The PAX record matched the synchronized SHA. SHA256 was `55bf84c1ea3113fe756fd7af4c42b3997a2f073ac758a8c27c02bd74f768f943`, with 972170 compressed bytes and 4167680 expanded bytes. The exact blob checks covered LICENSE and the third-party notices. The archive checker with `--consumers --work-dir build/p70-d` ran the renamed tests-OFF consumer and relocated install consumer and verified unknown/unknown Git identity. Windows x64, GCC 15.1.0, CMake 4.0.1, Ninja 1.12.1, Python 3.12.10, Release. |
| Package and documentation checks | **PASS.** Package tests 18/18, version tests 19/19, generated version, references, ledger and Doxygen (326 pages, two rejected negatives). Logs and exit codes are in `build/p70-d`. |
| Extracted SDK link | **BLOCKED before configure.** The archive checker with `--sdk --work-dir C:/esp/build/dp8382x-loop` stopped during activation (exit 1, `build/p70-d/sdk-124140.log`). The 14:02 dispatch reverified the archive hash, PAX record and installed SDK revision `fff9895c82d744c7237be8847347bdd1b07c6643`. Windows denied execution of the pinned esp-clangd binary with `--version` (WinError 5, exit 1, `build/p70-d/clangd-140207.log`). Extracted P4 project provenance, firmware identity and ELF hash are pending. |
| Remote CI and physical qualification | **NOT RUN.** |

The 180 s aggregate limit dated to the original 12 feature tests. The suite
now has 32 tests covering additional variants and replay cases. The checkpoint
raises its CTest limit to 300 s and enables verbose unittest output to identify
the active case in a timeout log. Fixture commands and individual deadlines
are unchanged. The compiled offline fixture passed all 32 tests alone in
105.197 s. A focused concurrent run of the wrapper's three starting suites
passed features (111.23 s), interruptions (157.69 s) and campaign (27.92 s).
See `build/p70-d/features-140207.log` and `build/p70-d/parallel-140207.json`.

Phase (d) remains open for acceptance and a fresh archive of the next
synchronized revision, including the extracted P4 link on a runner with
access to the pinned tools.

### Windows acceptance at 7649f69

The wrapper verified `main` equal to `origin/main` at
`7649f69b0f8a457883a3b6d7e38e02b1454ce558`. Both receipts below tested
that clean revision on Windows x64 with the Release configuration.

| Layer | Result |
| --- | --- |
| Host acceptance | **PASS, then FAIL.** The 14:32 receipt (`local-checks/20261201-143240-acceptance-56516`) passed 651/651. The 14:47 receipt (`local-checks/20261201-144705-acceptance-73500`) passed whitespace, configure and build. CTest with three jobs passed 649/651 and exited 8. The runner hit its 30 s limit while features and interruptions were active. Interruptions passed in 263.37 s. Features completed 20 test methods before its 300 s timeout. |
| Archive and portable/package consumers | **PASS, 2/2.** The archive SHA256 was `7a112831d1c7469316c391024699cb4e72b26339e3fb90072aad2ee6096cd1e0`. The PAX commit matched this revision. The checker verified the committed blobs, including LICENSE and the third-party notices, across 174 files and 20 directories. It measured 972151 compressed bytes and 4167680 expanded bytes. Both the renamed tests-OFF consumer and relocated install consumer built and ran. The Git-free identity was unknown/unknown. See `build/p70-d/portable-142245.log`. |
| Package and documentation checks | **PASS.** Package tests 18/18, version tests 19/19, generated version, references, ledger and Doxygen (326 pages, two rejected negatives). Logs in `build/p70-d` use the suffix `-142245`. |
| Extracted SDK link | **BLOCKED before configure.** SDK HEAD was `fff9895c82d744c7237be8847347bdd1b07c6643`. Windows denied execution of the pinned esp-clangd binary with `--version` (WinError 5, probe exit 1, `build/p70-d/clangd-144705.log`). This archive still lacks extracted P4 project provenance, firmware identity and an ELF hash. |
| Remote CI and physical qualification | **NOT RUN.** |

The scheduling edit gives the feature and interruption suites exclusive CTest
execution on Windows. The remaining suites can still run in parallel. A fresh
read-only reviewer checked the registration diff, Python entry points and
timeout log and confirmed that the fixture commands and deadlines are intact.

A separate Release configure used the edited registration and the compiled
fixture from the wrapper build (matching SHA256
`09f3d38a07f49b7bc1f4395ebd73dd7d46216d99c0fbbcff338eab8ba1aed8b2`).
`ctest -C Release -j 3 -R "^cli_hil_(campaign|runner|features|interruptions)$"`
passed 4/4 in 337.01 s. Runner and campaign overlapped (7.98 s and 24.90 s).
Features ran alone in 114.52 s, followed by interruptions in 197.58 s.
See `build/p70-d/schedule-144705.log` and `schedule-plan-144705.json` in
the same directory. Phase (d) awaits full wrapper acceptance and an archive
from the synchronized scheduling checkpoint, including the extracted P4 link.

### Windows feature-suite timeout at 55f35cf

The wrapper verified `main` equal to `origin/main` at
`55f35cf12e75377573ce3269dc7948d48265b48b`. These results apply to the
synchronized archive and the Windows x64 Release build.

| Layer | Result |
| --- | --- |
| Host acceptance | **FAIL, 650/651.** The 15:12 and 15:22 receipts passed 651/651 at the same SHA. In `local-checks/20261201-152829-acceptance-90708`, whitespace, configure and build passed. Interruptions finished before features started. The isolated feature suite reported 20 completed methods before CTest stopped it at 300.04 s. |
| Archive and portable/package consumers | **PASS, 2/2.** The archive PAX commit matched this SHA. SHA256 was `9a43d7009f1851147dc15a450315bdf192fdbb3e5d34d161221b37e9b523306a`, with 174 files, 20 directories, 972126 compressed bytes and 4167680 expanded bytes. The exact blob checks covered LICENSE and the third-party notices. The renamed tests-OFF consumer and relocated install consumer ran, and Git-free identity was unknown/unknown. See `build/p70-d/payload-151240.json` and `portable-151240.log` in the same directory. |
| Package and documentation checks | **PASS.** Package tests 18/18, version tests 19/19, generated version, references, ledger and Doxygen (326 pages, two rejected negatives). Logs use suffix `-151240`. |
| Extracted SDK link | **BLOCKED before configure.** SDK HEAD was `fff9895c82d744c7237be8847347bdd1b07c6643`. Windows denied execution of pinned `clangd.exe --version` (WinError 5, probe exit 1, `build/p70-d/clangd-152829.log`). Extracted P4 project provenance, firmware identity and ELF SHA256 remain pending. |
| Remote CI and physical qualification | **NOT RUN.** |

CTest now gives the common feature tests, DP83822/25 variants and DP83826
grades their own 300 s limits. Windows runs them separately. The test guide
lists the three registrations and the repeater coverage row names its group.
A fresh read-only reviewer compared the test methods and assertions to the
parent and checked the configured selectors against unittest discovery.

On the edited tree, `ctest -C Release -j 3 -R "^cli_hil_features" -V` in
`build/p70-d/groups-152829` passed 3/3 with the wrapper's compiled fixture.
All 32 original methods ran once. The common group ran 18 in 32.12 s,
DP83822/25 ran 11 in 31.18 s and the DP83826 grade group ran 3 in 50.40 s.
The registration check initially failed in a configure-only combined host
tree because CTest omitted commands for missing binaries. After building
the portable and pinned SDK host executables, `cli_matrix_registrations`
passed all 10 checks. See `build/p70-d/groups-registrations-built-152829.log`.
The execution log, method inventory and generated CTest plan are under
`build/p70-d` with suffix `-152829`. Full wrapper acceptance and an archive
from the next synchronized checkpoint remain due.

### Windows acceptance at de320c8

On 2026-12-01 the wrapper verified `main` equal to `origin/main` at
`de320c8c4591411a15a7fc51e5b510461e71feda`. The diff from `55f35cf`
contains the six paths in `commit_20261201-152829.json`. The two phase (c)
reviews and the later registration review above cover this implementation.

| Layer | Result |
| --- | --- |
| Host | **PASS, 653/653.** The clean Release acceptance receipt in `local-checks/20261201-160207-acceptance-80828` records exit 0 for whitespace, configure, build and CTest. The common, DP83822/25 and DP83826 grade groups passed in 32.28 s, 42.25 s and 60.53 s respectively. |
| Archive | **PASS.** `git archive --format=tar.gz -o build/p70-d/DP8382x.tar.gz HEAD` produced SHA256 `58dacd5562be30c82ac11bd94c9220f6414707ceef1d8d8b45e343ccac342162`. Its PAX commit matched this revision. The checker verified the exact payload of 174 files and 20 directories, 972125 compressed bytes and 4167680 expanded bytes. Both `LICENSE` and `docs/reference/THIRD_PARTY_NOTICES.md` matched their committed blobs. See `build/p70-d/payload-160207.json`. |
| Portable/package consumers | **PASS, 2/2.** `python -B tools/check_package.py build/p70-d/DP8382x.tar.gz --consumers --work-dir build/p70-d` exited 0. The renamed tests-OFF application and relocated `find_package` consumer built and ran. The Git-free identity check returned unknown/unknown. Windows x64, GCC 15.1.0, CMake 4.0.1, Ninja 1.12.1, Python 3.12.10. See `build/p70-d/portable-160207.log`. |
| Package and version checks | **PASS.** Python discovery passed all 18 package tests and all 19 version tests. The generated version check passed. See the `package-tests-160207.log`, `version-tests-160207.log` and `version-160207.log` files in `build/p70-d`. |
| Extracted SDK link | **BLOCKED before configure.** The installed SDK revision matched `fff9895c82d744c7237be8847347bdd1b07c6643`. Windows denied execution of pinned esp-clangd `esp-21.1.3_20260408` with `--version` (WinError 5, probe exit 1, `build/p70-d/clangd-160207.log`). The SDK build was not started for this archive. Generated P4 project provenance, firmware identity and ELF SHA256 remain pending. |
| Remote CI | **NOT RUN.** Scheduled for prompt 71. |
| Physical | **NOT RUN.** |

Phase (d) remains open for the extracted ESP32-P4 link on a runner that can
execute the pinned tools. Use the archive and matching Git revision together
because the checker verifies the PAX commit against HEAD.

### Windows runner and campaign scheduling at c32b804

The wrapper verified `main` equal to `origin/main` at
`c32b8046e0dde538fcff04ca2539ea53e2beb28c` on 2026-12-01 at 16:21:04.
Both clean Release acceptance receipts below tested that revision.

| Layer | Result |
| --- | --- |
| Host acceptance | **PASS, then FAIL.** The 16:13 receipt (`local-checks/20261201-161342-acceptance-83744`) passed 653/653. The 16:21 receipt (`local-checks/20261201-162107-acceptance-55040`) passed whitespace, configure and build. CTest passed 651/653 and exited 8. Runner, campaign and the injected serial suite started together in both runs. Runner and campaign took 9.36 s and 29.32 s in the first run and timed out at 30.22 s and 90.09 s in the second. |
| Archive and portable/package consumers | **PASS, 2/2.** The 16:13 archive has SHA256 `34d8a5230f952fd6bdbfd4ab551060114de6827f8fdd8ccc39d144676af66614`, rechecked at 16:21. The PAX commit, 174 files, 20 directories, license and third-party notices matched. The extracted and relocated consumers ran and Git-free identity was unknown/unknown. Package tests passed 18/18 and version tests passed 19/19. See `build/p70-d/payload-161342.json` and `build/p70-d/portable-161342.log`. |
| Extracted SDK link | **BLOCKED before configure.** On this runner Windows denied execution of pinned `clangd.exe --version` again (WinError 5, probe exit 1, `build/p70-d/clangd-162107.log`). P4 project provenance, firmware identity and the ELF hash are pending. |
| Remote CI and physical qualification | **NOT RUN.** |

The scheduling edit runs the runner and campaign suites exclusively on Windows.
Their CTest limits are 30 s and 90 s respectively. A fresh read-only reviewer
checked the diff, the CTest property, both receipt logs and the Python entry
points. The logs show contention within CTest was possible. External machine
load during the failed run is unknown.

On the edited tree, the generated Release CTest plan contained 653 tests.
`ctest -C Release -j 3 -R "^cli_hil_(runner|campaign|serial|soak)$" -V`
passed 4/4 in 45.92 s in `build/p70-d/groups-152829` using the fixture
with the same SHA256 as the wrapper binary. Runner ran alone (16 tests,
8.52 s), serial and soak overlapped, then campaign ran alone (28 tests,
28.50 s). See `build/p70-d/schedule-162107.log` and
`build/p70-d/schedule-plan-162107.json`. Phase (d) remains open for clean
acceptance on the new revision and the extracted ESP32-P4 link.

### Offline fixture checks at c32b804

The wrapper deferred the previous three-file scheduling request. Both receipts
below have base `c32b804`, the same source fingerprint and `clean_source: false`.
Whitespace, Release configure and build passed in both.

| Windows host receipt | Result in `04.log` |
| --- | --- |
| `local-checks/20261201-163845-native-91436` | **FAIL, 648/653, exit 8.** Runner, serial, DP83826 grades and the diagnostic transcript timed out. Two interruption tests failed. The stalled publication left an empty transcript and the stalled console child returned 2 instead of 0. |
| `local-checks/20261201-170221-acceptance-66528` | **FAIL, 651/653, exit 8.** Runner ran alone and timed out at 30.09 s. The diagnostic transcript timed out at 30.04 s. The interruption suite passed in 220.35 s. |

Runner and feature replay tests now sample the checkout's Git identity once per
test class. Each fixture still supplies its own firmware identity. Runner and
serial have 90 s suite limits. The diagnostic transcript has 120 s for its
matrix of fixture launches, each with a 5 s watchdog. The two interruption
children exercise a real host fixture with a fixed unknown runner identity,
an 8 s session and a 16 s parent watchdog. Each child writes to stderr when it
enters the injected stall. The parent checks that marker, the exit code and
the evidence files.

**Focused host PASS.** On the revised working tree, Windows x64 Release CTest
ran the eight affected registrations with the wrapper-matched fixture binary
in `build/p70-d/groups-152829`. The command below passed 8/8 (121 unittest
methods) in 285.89 s. Runner took 2.21 s, diagnostics 3.18 s, DP83826 grades
25.35 s and interruptions 183.37 s. See `build/p70-d/focused-170221.log`.

```sh
ctest --test-dir build/p70-d/groups-152829 -C Release -j 3 -R "^(cli_hil_(runner|serial|features.*|interruptions|campaign)|cli_diagnostic_transcript)$" --no-tests=error -V
```

Two fresh read-only reviewers used the current model in parallel. One traced
the registrations and class cleanup against the actual timeout logs. The other
checked both fault sites, watchdogs, artifact assertions and published
verdicts. Both found the coverage intact. Full wrapper acceptance on the
synchronized test changes is pending.

**Archive and portable/package consumers PASS at the base.** The saved archive
still has SHA256 `34d8a5230f952fd6bdbfd4ab551060114de6827f8fdd8ccc39d144676af66614`.
The 16:13 receipt above records both consumers on those bytes.
**Extracted SDK link BLOCKED before configure.** The pinned SDK checkout still
resolves to `fff9895c82d744c7237be8847347bdd1b07c6643`. Windows CreateProcess
denied the clangd version probe again (WinError 5, exit 1,
`build/p70-d/clangd-170221.log`). Project provenance, firmware identity and
the P4 ELF digest remain pending. **Remote CI and physical qualification NOT RUN.**

### Fragmented serial replay at c32b804

The wrapper deferred the six-file request from 17:02. Its 17:30 native
receipt and 17:47 acceptance receipt both identify base `c32b804`, source
fingerprint `3bfc4f9cf78097bd661213ebb1c4a8d227768e53b7ea73f95e7237dc79185770`
and `clean_source: false`. Both passed whitespace, Release configure and build.

| Windows host receipt | Result |
| --- | --- |
| `local-checks/20261201-173000-native-19316` | **FAIL, 652/653.** The fragmented positive replay in `cli_hil_serial` reported a receive deadline. The suite finished in 11.44 s and CTest exited 8. The log does not identify the read that expired. |
| `local-checks/20261201-174712-acceptance-67800` | **PASS, 653/653**, exit 0 on the same six-file working tree, before the replay edit below. |

The injected port returns at most 23 bytes per read. For the positive replay,
the test now allows 2 s per command, 7 s for active work and 10 s for the
session. It still checks the provisional reservation, the entire transcript,
the close receipt and offline replay. The deadline, recovery and stalled-worker
tests keep their own budgets. A controlled 300 ms pause after the first
nonempty read reproduced the receive deadline with the old limits. The same
pause passed with the new limits (`build/p70-d/replay-pause-174712.log`).
The original log does not measure host scheduling delay.

**Focused host PASS.** All 17 cases passed, including the compiled host
producer, in 8.285 s (`build/p70-d/serial-174712.log`).

```sh
python -BS test/test_hil_serial.py --fixture C:/esp/build/dp8382x-loop/local-verification/host/test/cli/dp8382x_cli_fixture.exe
```

Two fresh read-only reviewers used the current model in parallel. One traced
the replay's deadlines and independently ran the replay, recovery and budget
clipping cases (3/3). The other checked the carried six paths against the
deferred request and both wrapper receipts. Neither found a blocking issue.
Full clean-revision acceptance is pending.

**Archive and portable/package consumers PASS at the base.** The checker
revalidated the saved archive against `c32b804` and ran both exported
consumers (2/2). Its SHA256 was
`34d8a5230f952fd6bdbfd4ab551060114de6827f8fdd8ccc39d144676af66614`
and its Git-free identity was unknown/unknown (`build/p70-d/portable-174712.log`).
Package tests passed 18/18, version tests passed 19/19 and the generated
version check passed.

**Extracted SDK link BLOCKED before configure.** The pinned SDK checkout is
`fff9895c82d744c7237be8847347bdd1b07c6643`. Windows denied execution of
the clangd version probe (WinError 5, exit 1, `build/p70-d/clangd-174712.log`).
The extracted project, firmware identity and ELF SHA256 remain pending.
**Remote CI and physical qualification NOT RUN.**

### Campaign suite timeout at 7740caa6

The wrapper verified `main` equal to `origin/main` at
`7740caa6d4f59544b2990c13e66b4c00efe25d27` on 2026-12-01 at 19:57:40.
Two Windows Release acceptance receipts have the same clean source fingerprint.

| Host receipt | Result |
| --- | --- |
| `local-checks/20261201-194705-acceptance-33700` | **PASS, 653/653** in 272.18 s. The campaign suite passed in 30.79 s. |
| `local-checks/20261201-195754-acceptance-59028` | **FAIL, 652/653** in 579.29 s. Whitespace, configure and build passed. Only `cli_hil_campaign` timed out, at 90.08 s. CTest exited 8. |

The campaign suite was already running alone on Windows. The failed log
identifies the suite deadline and gives no individual case or assertion.
The compiled campaign tests now sample runner checkout provenance once per
class using the existing fixture helper. Each run still checks its own firmware
identity and transcript. CTest prints unittest case names and allows 300 s
for the full campaign suite, matching the feature suites. That budget covers
fixture launches and more than 30,000 field mutations. Individual operation
deadlines and the mutation assertions are unchanged.

**Focused host PASS.** On the edited tree, the Release build directory
`build/p70-d/groups-152829` was reconfigured. Its compiled fixture matched
the wrapper fixture by SHA256. The following command passed 1/1 registration
in 28.11 s, including all 28 unittest cases. See `build/p70-d/campaign-195753.log`.

```sh
ctest --test-dir build/p70-d/groups-152829 -C Release -R "^cli_hil_campaign$" --no-tests=error -V
```

**Package and portable consumers PASS at 7740caa6.** The saved archive has
SHA256 `c0047145a747cb0bb860207efc2472c54ca44c625a13f9286a5cdfb1918266cc`,
972163 compressed and 4167680 expanded bytes. Its 174 files and 20 directories
matched the Git export, including LICENSE and the third-party notices. The
extracted tests-OFF consumer and relocated install consumer both ran (2/2).
Git-free identity was unknown/unknown. See `build/p70-d/payload-182115.json`
and `portable-182115.log`. Package fixtures passed 18/18 and version tests 19/19.

**Extracted SDK link BLOCKED before configure.** The pinned SDK checkout is
`fff9895c82d744c7237be8847347bdd1b07c6643`. Windows denied execution of the
clangd version probe (WinError 5, probe exit 1, `build/p70-d/clangd-195753.log`).
Extracted project provenance, firmware identity and ELF SHA256 remain pending.
**Remote CI and physical qualification NOT RUN.**

Two fresh read-only reviewers used the current model in parallel. One traced
the campaign deadlines, provenance and assertions. The other matched the
archive digest and consumer results to the base revision and verified both
acceptance receipts. Full clean acceptance and a fresh archive with portable
consumers and the extracted P4 link are required at the next checkpoint.

### Injected serial soak at 638ce80

The wrapper verified `main` equal to `origin/main` at
`638ce80c6b413d5f16b3781832cf6a905c65163f` on 2026-12-01 at 22:35:06.
Two clean Windows Release receipts cover that commit.

| Wrapper acceptance receipt | Host result |
| --- | --- |
| `local-checks/20261201-222706-acceptance-33280` | PASS, 653/653 in 255.39 s. |
| `local-checks/20261201-224705-acceptance-68744` | FAIL, 652/653 in 277.92 s. Whitespace, configure and build passed. Only `cli_hil_soak` failed. CTest exited 8. |

The positive injected-port subtest reported a serial receive deadline. The
log does not identify whether a command reply or the final idle read expired.
The test inherited a 200 ms write/reply budget and polled a 35 ms receive
tail. Its in-memory port queues each whole response during the write, but
every 256-byte read schedules a worker. The test now allows 2 s per command,
10 s for both iterations and 14 s for the session. After the last reply, one
empty poll and its idle wait cover a 250 ms tail. The stalled-close case
keeps its 320 ms cleanup budget and checks the failed command and joined
worker. Failure output includes stderr, writes versus expected commands and
bytes read. These settings apply only to the injected soak test.

**Focused host PASS.** Five consecutive executions passed all 12 soak tests
each in 35.21 s total. Each execution rejected 19,224 required-field
mutations in repeated cases and 4,245 in the injected serial transcript.
The Release fixture matched the wrapper executable by SHA256. See
`build/p70-d/soak-final-224705.log`.

```sh
ctest --test-dir build/p70-d/groups-152829 -C Release -R "^cli_hil_soak$" --repeat until-fail:5 --no-tests=error -V
```

**Archive and portable consumers PASS at 638ce80.** The archive SHA256 was
`47122739a93435c37662ad40d6262810d8d1f233bcb37a4a02fe142707798e1b`.
It contained 174 files and 20 directories, including LICENSE and the
third-party notices, in 972,161 compressed and 4,167,680 expanded bytes.
Both the extracted and relocated consumers built and ran. Archive firmware
Git identity was unknown/unknown. Package fixtures passed 18/18, version
tests passed 19/19 and the generated version check passed. See the
`payload-202546.json`, `portable-202546.log`, `package-202546.log`,
`version-tests-202546.log` and `version-202546.log` receipts in `build/p70-d`.

**Extracted SDK link BLOCKED before configure.** The v6.1 checkout was
`fff9895c82d744c7237be8847347bdd1b07c6643`. Windows denied process creation
for the pinned clangd version probe (WinError 5, exit 1 in
`build/p70-d/clangd-224705.log`). Extracted project and component provenance,
board-gate readback, firmware identity and ELF SHA256 are pending.
**Remote CI and physical qualification NOT RUN.**

Two fresh read-only reviewers used the current model in parallel for serial
deadline behavior and archive provenance. The archive excludes the changed
test and reports. The next commit still needs its own clean acceptance
receipt, Git archive and consumer checks because the archive records its
source commit.

### Compiled serial bridge at 39bdea9

The Windows wrapper verified main equal to origin/main at
`39bdea9392ce6b57cef9e00c52f30ff3bf00fac7`. Two clean Release acceptance
receipts have the same source fingerprint.

| Layer | Result |
| --- | --- |
| Host acceptance | **PASS, then FAIL.** `local-checks/20261201-232834-acceptance-39272` passed 653/653 in 240.56 s. In `local-checks/20261202-000204-acceptance-57268`, whitespace, configure and build passed. CTest passed 652/653 in 238.10 s and exited 8. Only the compiled producer case in `cli_hil_serial` failed. Lines 228-241 of `04.log` record a receive deadline without identifying the read. |
| Archive and portable consumers | **PASS at 39bdea9.** The saved archive matched SHA256 `3a63afadaf50d525eb0471b03882243a907bbda96929f3229dd8f3f1425cfa28`. The PAX commit matched HEAD. The export held 174 files and 20 directories, including the MIT license and third-party notices, in 972167 compressed and 4167680 expanded bytes. Both the extracted tests-OFF consumer and relocated install consumer ran. Archive Git identity was unknown/unknown. See `build/p70-d/payload-230948.json` and `portable-230948.log`. Package fixtures passed 18/18, version tests 19/19 and the generated version check passed. |
| Extracted SDK link | **BLOCKED before configure.** The checkout matched `fff9895c82d744c7237be8847347bdd1b07c6643`. Windows denied process creation for the pinned clangd version probe (WinError 5, probe exit 1, `build/p70-d/clangd-000204.log`). Extracted project/component provenance, closed board gate, firmware identity and ELF SHA256 are pending. |
| Remote CI and physical qualification | **NOT RUN.** |

The compiled bridge queued each reply from the child process and delivered
23 bytes per serial read. The 0.85 s active limit covered the entire exchange
and clipped the 1 s per-command limit. The positive bridge test now allows
7 s of active work, 2 s per command, 1 s for cleanup and 10 s for the
session. The child has a 12 s watchdog. After the last fragment a single
empty poll and idle wait cover the 250 ms tail. The test records the received
byte count and write count on assertion failure.

**Focused host PASS.** On the edited tree the following command passed all
17 cases three consecutive times in 8.184 s, 7.979 s and 8.080 s. The fixture
was the wrapper's Windows Release executable. See
`build/p70-d/serial-final-000204.log`.

```sh
python -BS test/test_hil_serial.py --fixture C:/esp/build/dp8382x-loop/local-verification/host/test/cli/dp8382x_cli_fixture.exe
```

A controlled 950 ms pause before the first receive reproduced the deadline
on the base and passed on the edit with the same executable
(`build/p70-d/serial-owner-pause-000204.log`). The acceptance log does not
measure scheduling delay. An earlier delay inside the write worker exited 2
on the base before unittest could report a comparison.

Two fresh reviewers used the current model in parallel for serial deadline
semantics and independent package provenance verification. The bridge now
uses the receipt's write count so its diagnostic also works if port creation
fails. Phase (d) stays open for clean checkpoint acceptance, an exact-revision
archive with both consumers and the extracted ESP32-P4 link.

### USB serial replay at 1dfee0d

**Host acceptance FAIL.** The wrapper synchronized main at
`1dfee0de57c28ec306f372620b99c1189529a13a`. Its clean Windows Release
receipt `local-checks/20261202-002226-acceptance-42488` passed whitespace,
configure and build. CTest passed 652/653 in 255.17 s and exited 8. The
compiled bridge passed. Lines 18-32 of `04.log` identify the USB baud and
control-state case as the sole failure. It expired during serial receive.
The log does not identify the read.

The USB case inherited a 200 ms command deadline and an 850 ms active
budget while delivering each reply in 23-byte fragments. The three
positive passive replays now share the compiled bridge's bounded timing
settings. The USB case still checks the baud recorded in the identity,
the driver's baud, reset and the requested control-line states.
The fault and recovery cases use their original budgets.

**Focused host PASS.** Three runs of the serial suite with the wrapper's
Release fixture passed 17/17 each in 8.547 s, 8.559 s and 8.462 s. See
`build/p70-d/serial-final-002226.log`. With a controlled 350 ms pause before
the first receive, the USB test reproduced the error on the base and passed
on the edit (`build/p70-d/usb-owner-pause-002226.log`). Two independent
read-only reviews checked the timing change, assertion coverage and the
revision attached to each receipt.

**Archive and portable consumers NOT RUN at this revision.** The latest
2/2 consumer receipt belongs to `39bdea9`. **Extracted SDK link BLOCKED**
at the last pinned tool probe (WinError 5 before configure). This host-only
slice leaves clean checkpoint acceptance, an exact-revision archive, both
consumers and the extracted ESP32-P4 link pending. **Remote CI and physical
qualification NOT RUN.**

### Interruption matrix at 0c266870

The wrapper verified clean `main` equal to `origin/main` at
`0c26687008edb2c6751aec8c75cfd71909db50ee` on 2026-12-02 at 08:59:21.
The following acceptance and package receipts apply to that commit.

- **Host acceptance FAIL, 652/653.** The previous clean Windows Release
  run passed 653/653 in 318.64 s (`local-checks/20261202-084254-acceptance-52868`).
  In `local-checks/20261202-085941-acceptance-61480`, whitespace, configure
  and build passed. CTest exited 8 in 572.30 s. Lines 3–4 of `04.log` show
  the interruption suite running alone and reaching its 360 s limit at
  360.01 s. The log does not identify a failing case.
- **Archive and portable consumers PASS, 2/2.** The SHA256 of
  `build/p70-d/DP8382x.tar.gz` matched `payload-003608.json` and
  `portable-003608.log` at
  `e2eb76fd260795bfa291269cd20b44d444bcee343d97f47bcb13bd7584c6b52a`.
  The archive's PAX commit matched this revision. It contained 174 files and
  20 directories, with 972159 compressed bytes and 4167680 expanded bytes.
  The license and third-party notices matched their committed blobs. Both
  the renamed tests-OFF consumer and relocated `find_package` consumer ran.
  The archive Git identity check returned unknown/unknown. Package fixtures
  passed 18/18, version tests passed 19/19 and the generated version check
  passed (exit files with suffix `003608`).
- **Extracted SDK link BLOCKED before configure.** The SDK checkout matched
  `fff9895c82d744c7237be8847347bdd1b07c6643`. Windows denied execution of
  the pinned `clangd.exe --version` (WinError 5, probe exit 1,
  `build/p70-d/clangd-085940.log`). Extracted project and component paths,
  board gate, firmware identity and ELF SHA256 remain pending.
- **Remote CI and physical qualification NOT RUN.**

The interruption matrix previously placed all 64 eligible campaigns and ten
standalone tests under one CTest timeout. The checkpoint gives campaign,
diagnostic and control cases separate 360 s limits and keeps each suite
exclusive on Windows. The ten standalone tests run with the campaign cases.
The matrix prints each case name before running it. The CLI test guide lists
the command that selects all three families.

**Focused host PASS on the edit.** After reconfiguring the Release tree at
`build/p70-d/groups-152829`, the following command passed 3/3 in 166.72 s.
Its fixture SHA256 matched the wrapper's compiled fixture. The CTest plan,
execution log and counts derived independently from the base revision's
compiled tapes are in `build/p70-d/matrix-{plan,focused,counts}-085940.*`.

```sh
ctest --test-dir build/p70-d/groups-152829 -C Release -j 3 -R "^cli_hil_interruptions" --no-tests=error -V
```

| Family | Cases | Interrupted prefixes | After admission | Peer/stimulus | Setup | Field mutations |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Campaign | 21 | 932 | 96 | 6 | 0 | 139413 |
| Diagnostics | 25 | 1144 | 116 | 8 | 1 | 175083 |
| Controls | 18 | 882 | 77 | 4 | 22 | 126687 |

Two independent read-only reviewers used the current model for the matrix
and registration diff and for the acceptance and package evidence. Phase (d)
remains open for clean acceptance, an exact-revision archive with both
portable consumers, and the extracted ESP32-P4 link at the new checkpoint.

### Serial suite scheduling at 553e5f8

The wrapper verified clean `main` equal to `origin/main` at
`553e5f8140c123f4045bf0808cea8c8059acfb77` on 2026-12-02 at 11:11:53.

- **Host acceptance FAIL, 654/655.** The previous clean Windows Release run
  passed 655/655 in 301.01 s. The latest run passed whitespace, configure
  and build. CTest exited 8 in 309.73 s. Lines 17-22 of `04.log` show
  `cli_hil_serial` running alongside `cli_hil_soak` and
  `cli_diagnostic_transcript`. It printed eight passing cases and exited
  after 2.30 s. The log contains no traceback or worker diagnostic. The
  receipts are `local-checks/20261202-110205-acceptance-87556` and
  `local-checks/20261202-111158-acceptance-29864`, respectively.
- **Archive and portable consumers PASS, 2/2 at 553e5f8.** The rehashed
  archive matches `build/p70-d/payload-094331.json` and `portable-094331.log`
  at SHA256 `36ba4dcc98336cec7c97404fc1746e1d3c2ecd0345cd6159776dd808aa260588`.
  It contains 174 files and 20 directories in 972136 compressed bytes and
  4167680 expanded bytes. The PAX commit, license and third-party notices
  matched. The missing-Git check returned unknown/unknown. Both the renamed
  tests-OFF consumer and the relocated installed consumer built and ran.
  Package fixtures passed 18/18, version tests passed 19/19 and the generated
  version check passed (logs with suffix `094331`).
- **Extracted SDK link BLOCKED before configure.** The SDK checkout matched
  `fff9895c82d744c7237be8847347bdd1b07c6643`. Windows denied execution
  of the pinned esp-clangd version probe (WinError 5, probe exit 1,
  `build/p70-d/clangd-111158.log`). There is no SDK build exit code or ELF.
- **Remote CI and physical qualification NOT RUN.**

The checkpoint applies the existing Windows CTest exclusivity rule to
`cli_hil_serial`. Verbose unittest output identifies each case as it starts.
The 17 cases retain their deadlines, child watchdogs and assertions.

**Focused host PASS on the edit.** The Windows Release fixture in
`build/p70-d/groups-152829` matched the wrapper fixture by SHA256. After
reconfiguration, the CTest plan showed `RUN_SERIAL=TRUE` and a 90 s suite
timeout. The commands below passed. In the first run the serial suite
finished all 17 cases before the other two started. All three registrations
passed in 16.18 s. The repeat ran all 17 serial cases three more times in
27.07 s. See `build/p70-d/serial-{plan,schedule,repeat}-111158.*`.

```sh
ctest --test-dir build/p70-d/groups-152829 -C Release -j 3 -R "^cli_(hil_serial|hil_soak|diagnostic_transcript)$" --no-tests=error -V
ctest --test-dir build/p70-d/groups-152829 -C Release -R "^cli_hil_serial$" --no-tests=error --repeat until-fail:3 -V
```

Two fresh read-only reviewers used the current model in parallel to check
the scheduling diff and the revision-specific acceptance and package receipts.
Phase (d) awaits clean acceptance and both exported portable consumers on the
new revision, plus the extracted ESP32-P4 link.

### Package acceptance at bcd6cd8

The wrapper verified clean `main` equal to `origin/main` at
`bcd6cd877667e5373839c96308a8de6ca15e0126` on 2026-12-02 at 13:33:28.

- **Host PASS.** Windows Release whitespace, configure and build passed.
  CTest passed 655/655 in 256.74 s, including the exclusive serial suite in
  9.40 s. See `local-checks/20261202-133331-acceptance-93308/receipt.json`
  and `04.log`.
- **Archive and portable consumers PASS.** The Git archive had SHA256
  `a581909ee05142dd27f9b408eaa61238952e2a24033043f54e9ea919b9e041fd`.
  The PAX commit, both notices, 174 files and 20 directories matched the
  payload receipt. The checker consumed 972165 compressed and 4167680
  expanded bytes. Both the renamed tests-OFF consumer and relocated
  `find_package` consumer built and ran. Missing-Git identity was
  unknown/unknown. Package tests passed 18/18, version tests passed 19/19
  and the generated version check passed. See the `113307` payload, logs
  and exit records in `build/p70-d`.
- **Extracted SDK link BLOCKED before configure.** The SDK checkout matched
  `fff9895c82d744c7237be8847347bdd1b07c6643`. Windows denied execution
  of the pinned clangd probe at 13:39:47 Prague time (WinError 5, probe
  driver exit 1). See `build/p70-d/clangd-133331.log`. There is no firmware
  build exit code or ELF for this revision.
- **Remote CI and physical qualification NOT RUN.**

The checker previously removed the temporary tree without printing the
extracted project and component paths after a successful link. The acceptance
edit checks the component root against `build_component_paths` from the SDK
project description. After all link checks pass, the receipt prints both
paths, board gate and build exit alongside identity, SDK revision and ELF
hash. The pinned SDK populates the path list from built component directories
in `tools/cmake/project.cmake` and emits it in `project_description.json.in`.

**Focused host PASS on the edit.** `python -B -m unittest discover -s test
-p test_package_payload.py -v` passed 18/18, including rejection of missing
or unrelated component roots. A separate metadata check accepted the stored
`56b` checkout build description with 145 component paths and rejected a
copy with its component root removed. The `p69b-basic` description was
rejected for its external sdkconfig path. These checks are recorded in
`build/p70-d/package-133331.log` and `project-description-133331.log`.
The reference check passed for 2716 local links and the vendor artifacts.
Two fresh read-only reviewers checked host and package evidence. Two then
reviewed the receipt diff against the SDK generator, negative cases and
packaging guide. Both pairs used the current model for source review.
The receipt change needs clean acceptance, a fresh archive with both portable
consumers, and a real extracted SDK link at the synchronized revision.

## Phase (d) final verification

On 2026-12-02, the scheduled runner passed clean host acceptance at
`904271e99f3da257cd04e3312f99819d762e4479` and hit Windows `Access denied`
when launching the pinned `clangd.exe` before SDK configuration. The same
binary ran in a local Windows session. The package check then completed in that
session using the same archive, SDK pin and exported launcher.

```powershell
python -B tools/check_package.py build/p70-d/DP8382x-receipt.tar.gz --consumers --sdk --work-dir C:/esp/build/p70-local
```

| Evidence | Result |
| --- | --- |
| Clean host acceptance | **PASS, 655/655.** The 16:43 Prague-time receipt `local-checks/20261202-163821-acceptance-22548/receipt.json` records Release configure, build and CTest at `904271e`. CTest took 291.87 s. Windows x64, GCC 15.1.0, CMake 4.0.1, Ninja 1.12.1 and Python 3.12.10. |
| Exact archive | **PASS.** The PAX record matched `904271e`. The checker verified 174 files and 20 directories against the export, including the MIT license and third-party notices. The archive was 972179 compressed bytes and 4167680 expanded bytes. SHA256 `bc26da418f8e94058228dd2fbbf2bea12d628f94fc637722cb651ad5a7869d43`. |
| Portable package consumers | **PASS, 2/2.** The renamed tests-OFF application and the relocated `find_package` consumer built and ran. The exported version check passed and the archive firmware Git identity reported `unknown` for both fields. |
| Extracted ESP32-P4 link | **PASS.** ESP-IDF v6.1 at `fff9895c82d744c7237be8847347bdd1b07c6643` linked 20 extracted component units. The checker verified the closed `CONFIG_DP8382X_BOARD_READY` gate, build exit 0 and firmware Git identity `unknown` / `unknown`. ELF SHA256 `82345c52fba84b30f2a61faec7371c33d1f88147b2355d51c561ac1333939c3f`. |
| Package, version and source checks | **PASS.** Package fixtures 18/18, version fixtures 19/19, generated version check, Doxygen (326 pages and two rejected negative fixtures), reference/link, ledger and whitespace checks. |
| Remote CI and physical qualification | **NOT RUN.** The link verifies an extracted software build. Prompt 71 owns the first remote CI checkpoint. |

The SDK used project `C:/esp/build/p70-local/pkg-p0qnr1xv/renamed-source/examples/esp_idf/basic`
and component `C:/esp/build/p70-local/pkg-p0qnr1xv/renamed-source`. The checker
removed the temporary tree on success. Its output and exit code are in
`build/p70-d/sdk-local-20261202.log` and `build/p70-d/sdk-local-20261202.exit`.

An independent read-only review checked the completion criteria and existing
receipts. The README and changelog already describe package consumption, and
the packaging and test guides already document the verified commands. This
checkpoint records evidence without changing the shipped archive contents.
