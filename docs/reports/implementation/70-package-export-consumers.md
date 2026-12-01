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
