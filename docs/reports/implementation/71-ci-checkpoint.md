# Prompt 71 — Dedicated CI checkpoint

## Python wire-protocol coverage, December 4

The wrapper synchronized the artifact-discovery fix at
`124481b352d3ec262198327420b4fdb06cbdfd30` at 11:21:14 Prague time.
Its precommit Windows native receipt on the working inputs based on
`458026d7` passed 655/655 (`local-checks/20261204-111705-native-91208/receipt.json`).

On that revision, filtering all 15 wire-protocol decoder and firmware identity
methods out of discovery returned success after 354 tests with 77 expected skips.
The revised checker inventories the methods declared in each top-level
`test/test_*.py` module before discovery and requires a passing result or the
exact expected skip. The same filtered run now exits 1 and names all 15 methods.
The six focused verdict tests also cover omitted individual methods, empty
package and artifact suites, and conflicting pass and skip results.

On Windows x64 with Python 3.12.10, `python -B tools/package_process.py --timeout
600 python -B test/check_ci_python.py` verified 293 required passes and 77
expected skips. The compiled-log checker verified 77 required methods across 11
registrations in the retained log. Three fresh read-only reviews covered host
recovery, the prepared workflow and the discovery change. The logs are in
`build/p71-b/{ci-verdict-fixed,discovery,protocol-before,protocol-after}-113204.*`.

The synchronized revision's 174-file archive had SHA-256
`0ac9630a55b32492bd186d03fbda2425faf7e7e40dccc1db2af9a6dbe5dbe9e2`. Both
the extracted and relocated portable consumers ran. At pinned SDK `fff9895c`,
the extracted board-disabled ESP32-P4 example linked 20 component units with
archive Git identity `unknown / unknown`. The two receipts and image digests
are in `build/p71-b/archive-113204/`. Remote CI and physical qualification were
**NOT RUN**.

At 11:55:08 Prague time the wrapper verified the three discovery files at
`318ecf1edc78bb89b5788a581616960b65451901` on both branches. The Windows
native receipt passed 655/655 on precommit working inputs based on `124481b3`
(`local-checks/20261204-115037-native-53292/receipt.json`). With the retained
host edits, discovery verified 293 required passes and 77 expected skips.
Both portable consumers ran from the 174-file archive of `318ecf1`, and the
board-disabled extracted P4 image linked with 20 component units at pinned
SDK `fff9895c`. Archive and image hashes are in `build/p71-b/archive-120205/`.

### Windows checkout links, December 4

The basic example, owner example and adapter link fixture each linked at
ESP-IDF v6.1 commit `fff9895c82d744c7237be8847347bdd1b07c6643` through
`scripts/idf.cmd`. All three generated headers reported checkout commit
`318ecf1edc78bb89b5788a581616960b65451901` and tree state `dirty` with
the pending host changes present. Both example board gates were closed.

For each application, esptool 5.6.0 identified the expected project and
ESP32-P4 chip, verified the checksum, and reported the digest of the linked
ELF. The verifier compared that digest to the actual RISC-V ELF32 executable,
checked the trailing BIN digest and found the full source commit in the BIN.
The basic, owner and adapter BINs measured 799280, 677712 and 467264 bytes,
respectively. Commands, build directories and all six SHA-256 digests are in
`build/p71-b/checkout-images-124705.log`. Hosted CI and physical operation
remain **NOT RUN**.
The host verifier found 0/12 blobs on each synchronized ref. Recovery of
the original wrapper request is still required before installing the workflow.

## HIL artifact test discovery, December 4

On Windows x64 at `458026d7`, discovery with an empty artifact suite exited
zero after 356 tests with 77 expected skips. The corrected checker requires a
passing outcome for every method declared by the runner's evidence-file test
class. The focused verdict suite passed 5/5, including omissions of the entire
class and of one method. A full filtered run now exits 1 and identifies the
missing artifact checks.

On the working changes, `python -B tools/package_process.py --timeout 600 python
-B test/check_ci_python.py` ran 369 tests with 77 expected skips under Python
3.12.10. All 12 artifact tests, 37 package tests and both PDF comparisons
passed. The compiled-log check verified 77 methods across 11 CTest registrations
in the retained log. The host request and the prepared workflow were reviewed
independently. A third reviewer checked the verdict fix and its regression tests.
Logs are in `build/p71-b/discovery-110204.*` and `artifact-{before,after}-110204.*`.

The 174-file archive of synchronized commit
`458026d708e9bef7cbfe44ac6430aea2b49aaae9` had SHA-256
`b68a7b0be35c591a4d097aff3bdd3e2d6ea87c11c32c276442040bea33107308`.
The extracted and relocated portable consumers both ran successfully.
At SDK `fff9895c`, the extracted board-disabled ESP32-P4 example linked all
20 component units with archive Git identity `unknown / unknown`. The two
package receipts and image digests are in `build/p71-b/archive-110204/`.
Remote CI and physical qualification were **NOT RUN**.

## Python discovery checkpoint, December 4

The wrapper synchronized the package-test verdict fix on main and origin/main
at `458026d708e9bef7cbfe44ac6430aea2b49aaae9` at 10:36:20 Prague time.
Its native receipt, `local-checks/20261204-103213-native-41740/receipt.json`,
records 655/655 Release tests on precommit inputs based on `f90ab3d2`.
The original host registration changes were present during those tests.

On Windows x64 with Python 3.12.10 and PyMuPDF 1.27.2.2, the following
command exercised the hosted discovery verdict on the retained working tree.
All 37 declared package checks and both original PDF comparisons passed.
Discovery ran 368 tests with 77 expected skips. The compiled-log command
verified those 77 fixture-dependent methods in 11 registrations using the
earlier combined CTest run. Logs are in `build/p71-b/discovery-104705.log`,
its companion `.err`, and `build/p71-b/compiled-104705.log`.

```sh
python -B tools/package_process.py --timeout 600 python -B test/check_ci_python.py
python -B test/check_ci_python.py --compiled-log build/p71-b/compiled-python-031704.log
```

The previous focused verdict suite passed 4/4. It exercised successful but
incomplete discovery. Omitting either package class or a single required
method now fails the hosted check. Two fresh read-only reviews checked the
recovery manifest and the prepared Linux jobs against the pinned SDK tools.
Hosted CI and physical qualification were **NOT RUN** at this checkpoint.

## Synchronized Git diagnostics checkpoint, December 4

The wrapper synchronized the three package diagnostics files at
`f90ab3d21158170d7c23333639d4a590d7becde1` at 09:36:24 Prague time.
Its native receipt (`local-checks/20261204-093218-native-90392/receipt.json`)
records 655/655 on precommit inputs based on `0d5b3ce`.

On Windows x64, the workflow's bounded archive command with Git tracing
enabled produced exactly the bytes from a direct Git archive of the new
revision. The archive had 174 files and the expected parent directories,
974635 compressed bytes and SHA-256
`ac35eb9462f92b5d00f6c8d7b63046c6d86a95d88872b747d3c515388245b7ba`.
The extracted portable example and the relocated CMake consumer both ran
with GCC 15.1.0, CMake 4.0.1 and Ninja 1.12.1. The extracted ESP32-P4
application linked all 20 component units at SDK `fff9895c`, board gate
closed and Git identity `unknown / unknown`. The 799216-byte BIN had SHA-256
`632412488e693f33b8633c3e51074a4f05e78e190f0c1325eb29aaa8ec7a6224`.
The ELF had SHA-256
`f735a3018821acdff8779eb310677f3967767d7591aaa18baa48900c1c26dce0`.
The commands use the archive, portable and SDK invocations in the
[packaging guide](../../packaging.md). The archive and individual logs are in
`build/p71-b/archive-094704/`.

Two fresh read-only reviews used the current model to check wrapper ownership
and the firmware workflow against the pinned SDK. The working host files
matched all 12 manifest blobs, the index matched 11 and neither branch
contained any. The original host request still requires admission by the PC
wrapper. Hosted CI and physical qualification were **NOT RUN**.

## Git diagnostics in package qualification, December 4

At dispatch, `main` and `origin/main` both pointed to
`0d5b3ce27373c698f038bf893ad6cd260a4b03a3`. With `GIT_TRACE=1`, the checker
passed a trace line from `git rev-parse` to `git ls-tree` as part of the revision.
Git exited 128 on the valid archive. Both the project and SDK metadata queries
now parse stdout and forward bounded stderr. A missing ref still fails.

On Windows x64, Python 3.12.10 ran all 37 package tests successfully with
`python -B -m unittest discover -s test -p test_package_payload.py -v`.
With Git tracing enabled, the edited checker verified all 174 files and their
parent directories in the synchronized dispatch archive. The bounded workflow
archive command and plain Git produced the same 974573 bytes and SHA-256
`3e1a470ddfac77ff51f01cc97b67a6f30f6f6f685403a80b26b44d62b41e2ebd`.
The extracted and relocated portable consumers passed with GCC 15.1.0.
The extracted ESP32-P4 application linked with 20 component units at SDK
`fff9895c82d744c7237be8847347bdd1b07c6643`, board gate closed and firmware
Git identity `unknown / unknown`. The binary was 799216 bytes, SHA-256
`04acdb700e199008ee603e09fc2bb96111329a6b75d9347ab734f38a67e45fbd`.
Its ELF SHA-256 was
`65c496ab382b16da1470fa4f10842dd560aa8a1fffb9daf33231ef38e54a6399`.
See `build/p71-b/package-git-*-091704.log` for the individual checks.

Fresh read-only reviews covered the workflow archive pipe, Release test
selection and the metadata fix. The sanitizer filter matched 453 of the
655 retained portable registrations. Linux execution and hardware remain
**NOT RUN**. The host recovery patch still matched the twelve working files.

## Archive member permissions, December 4

The Windows package check now reads POSIX permissions from each tar member
before extraction. It requires owner read access to every file and owner read
and search access to every directory. The private consumer tree creates files
with local permissions, which previously hid modes that prevent an ordinary
POSIX owner from reading an extracted header or traversing its parent.

On Windows x64, Python 3.12.10, two real Git archives of `981226d` generated
with `git -c tar.umask=0400 archive` and `git -c tar.umask=0100 archive`
passed the previous checker. The updated checker rejected both before
extraction, identifying unreadable `.editorconfig` and unsearchable `cmake`.
The original 174-file archive passed, and the extracted and relocated
applications both built and ran with GCC 15.1.0, CMake 4.0.1 and Ninja 1.12.1.

```sh
python -B -m unittest discover -s test -p test_package_payload.py -v
python -B tools/check_package.py build/p71-b/archive-074704/DP8382x.tar.gz --consumers --work-dir C:/esp/build/dp8382x-loop
python -B tools/verify_references.py
git diff --check HEAD
```

All 36 package tests passed, including owner-only readable files and
readable/searchable directories. The reference check passed for 29 payloads,
27 extracts and 2,721 local links. See `build/p71-b/modes-*-081704.log`.
Two fresh read-only reviewers used the current model for package and P4 job
review and for independent verification of the mode fix. The checkout and
archive consumers still need acceptance on the synchronized workflow revision.
Remote CI and physical qualification remain **NOT RUN**.

### Synchronized archive and extracted link

The wrapper synchronized the three permission-check files on December 4 at
08:35:21 Prague time. Its native Release receipt recorded 655/655 on the
precommit working tree based on `981226d`
(`local-checks/20261204-083051-native-58396/receipt.json`).

A fresh Git archive of the resulting commit
`0d5b3ce27373c698f038bf893ad6cd260a4b03a3` contained 174 files and their
parent directories. Its SHA-256 was
`3e1a470ddfac77ff51f01cc97b67a6f30f6f6f685403a80b26b44d62b41e2ebd`.
The extracted and relocated portable consumers both ran on Windows x64 with
GCC 15.1.0, CMake 4.0.1 and Ninja 1.12.1. At the same commit, archives with
tar.umask 0400 and 0100 each exited 1 at the expected member permission check.

The extracted basic example linked 20 component translation units against
ESP-IDF `fff9895c82d744c7237be8847347bdd1b07c6643`. Its Git identity was
`unknown / unknown` and the board gate was closed. The 799216-byte BIN had
SHA-256 `137f189e4dcb960e54e2988c0c80ee7c4d42b5426339f3742ca2655237f25e74`.
The ELF had SHA-256
`26df4f33fb8239a6881cb1a5b3906469260a824a94874effe6578164d74d13f2`.

For the Windows SDK retry, append the exact SDK checkout to the inherited
process-local Git safe-directory entries and point `TMPDIR` at the absolute
`build/p71-b` directory. The first attempt stopped on SDK directory ownership.
Replacing the inherited entries then stopped Git in the project checkout.
The successful retry preserved both entries. The archive, commands' results
and image digests are under `build/p71-b/archive-084704` in
`archive-checks.log` and `sdk-final.log`. Remote CI and physical
qualification remain **NOT RUN**.

## Verification of the package checkpoint and pending recovery

The wrapper synchronized the package checker, its tests and the packaging guide
at `981226db2a58a022965ff34c45ea1d668bbaac8d` at 07:37 Prague time on
December 4. Native Release passed 655/655 on the precommit working inputs
based on `5694e20` (`local-checks/20261204-073311-native-86760/receipt.json`).
On Windows x64, both tests-OFF consumers from the new 174-file Git archive
built and ran with GCC 15.1.0, CMake 4.0.1 and Ninja 1.12.1. The archive had
974,527 compressed bytes and SHA-256
`5e0ab17f08259c1d22bbee29b522a1428deda990bc7228f297976a9934da3721`.
The commands were the bounded Git archive command from the package job and
`python -B tools/check_package.py <archive> --consumers --work-dir C:/esp/build/dp8382x-loop`.
The full receipt is in `build/p71-b/archive-074704/consumers.log`.

A disposable replay against that commit reproduced all 12 original host blobs.
All nine queued patches then applied in order with whitespace checking.
The lead and a fresh reviewer confirmed 12/12 working blobs, 11/12 in the
index and 0/12 on either ref. The wrapper rejected the carryover request on
`CHANGELOG.md` before staging. The replay receipt lists the patch digests
and projected file blobs in `build/p71-b/integration-074704/receipt.log`.

A second fresh reviewer checked all six Bash blocks, 13 full action pins and
the three retained BIN/ELF pairs against the workflow candidate. Both reviews
used the current model for independent Git and artifact verification. Those
P4 checks used earlier Windows outputs from dirty `6776c02`. SDK link on
`981226d`, remote CI and physical qualification were **NOT RUN**.

### Extracted ESP32-P4 link at the synchronized package checkpoint

On December 4 the Windows x64 package checker linked the basic example from
the same 174-file archive at `981226d`. All 20 component translation units
came from the extraction. The pinned checkout was ESP-IDF v6.1
`fff9895c82d744c7237be8847347bdd1b07c6643`. The board gate was disabled and
the archive firmware reported `unknown / unknown` Git identity.

The first SDK activation failed when Windows denied execution of esp-clangd
in the default temporary directory. For the passing run, PowerShell set
`TMPDIR` to an existing build directory that permits local tool execution.
The Git process configuration admitted the exact project and SDK directories.

```powershell
$env:TMPDIR = (Resolve-Path build/p71-b).Path
$clangd = 'C:/esp/v6.1/tools/dist/clangd-esp-21.1.3_20260408-x86_64-w64-mingw32.tar.xz'
python -B tools/check_package.py build/p71-b/archive-074704/DP8382x.tar.gz --sdk --windows-clangd-archive $clangd --work-dir C:/esp/build/dp8382x-loop
```

| File | SHA-256 |
| --- | --- |
| dp8382x_p4_ethernet.bin (799,216 bytes) | `6675b16665ec7f9332c9110c113bb0645bc32f05a6106e7e2d8b2d0c0a6af5d0` |
| dp8382x_p4_ethernet.elf | `324d4fb8ec76b4129bf2062ecf01ae861cc2c7bde1a89b89576a1803257cb6cd` |

The activation and successful link receipts are
`build/p71-b/archive-074704/sdk-080204.log` and `sdk-080204-retry.log`.
Two independent readers used the current model to verify Git recovery and
Linux SDK activation against the pinned sources. The lead confirmed the
12/11/0/0 working, index, main and origin/main counts. The Linux SDK scripts
select the P4 tools and Python environment, and the 16,253-byte constraints
file matches the workflow digest. Hosted execution and physical qualification
remain **NOT RUN**.

## Relocated portable include check, December 4

The CI package checker now compares every installed include path and its bytes
with the portable headers in the export. It rejects links before traversing
directories or opening files. In a disposable extraction of `5694e20`, removing
only CMake's SDK-header exclusion let both consumers pass with the old checker.
The updated checker rejected the unexpected `DP8382x/esp_idf/Phy.h`. The two
tests-OFF consumers from the unmodified archive both built and ran on Windows
x64 with GCC 15.1.0, CMake 4.0.1 and Ninja 1.12.1.

Python 3.12.10 passed all 35 package tests, including a real Windows directory
junction back to the source headers. The reference check passed for 29 payloads,
27 extracts and 2,721 local links. Reproduce the checks with
`python -B -m unittest discover -s test -p test_package_payload.py -v` and
`python -B tools/check_package.py <archive> --consumers --work-dir <short-parent>`.
The old and new adverse runs and the positive runs are in
`build/p71-b/relocated-*-071703.log`. Two independent read-only reviews using
the current model checked the host recovery gate and the package fix. The
package review identified the link case. This slice has no hosted or physical
result. Archive qualification on the synchronized workflow revision is pending.

## Archive qualification at the December 4 dispatch commit

On Windows x64, the workflow's bounded archive command exported
`5694e20ded309b39c2b1926681f49e222baaa634` (974,466 compressed bytes,
SHA-256 `9d3fe44bab10073cf8072eef96acd6ac7bc0b19036642ed046a577b52800dfbc`).
All 174 file contents, member paths, types and modes matched the earlier
`7806158` archive. The checker rejected that earlier archive at this checkout
because its embedded commit differed. Both tests-OFF consumers from the new
archive built and ran with GCC 15.1.0, CMake 4.0.1 and Ninja 1.12.1.

The extracted basic example linked 20 component units with ESP-IDF
`fff9895c82d744c7237be8847347bdd1b07c6643`. Its board gate was closed and
its firmware Git identity was `unknown / unknown`, as expected outside a
checkout. The 799,216-byte binary had SHA-256
`19ebfea681d2733a00a557d173098d5e7b13782a2ed8d3aefd6f5057dd0ac975`.
The ELF had SHA-256
`24a49aad1c82526bce134a4686429abe4cc29f79999df95bdf1df771d923a8cd`.
Package and SDK receipts are in `build/p71-b/archive-070204/{receipt.log,sdk.log}`.
The workflow revision still needs its own archive check and hosted push run.

## Source registration and local CI commands, December 4

The wrapper synchronized the standalone CTest checker at
`5694e20ded309b39c2b1926681f49e222baaa634` at 06:23:53 Prague time.
Its Windows Release receipt recorded 655/655 on the precommit working inputs
based on `7806158`. At dispatch the twelve retained host changes still
awaited wrapper recovery. The checks below used the prepared workflow
inputs. Hosted execution and physical qualification were **NOT RUN**.

| Local evidence | Result |
| --- | --- |
| Native source registration | Of 84 tracked C and C++ source paths, 81 appeared in the retained combined GCC, standalone consumer/example or P4 compiler inventories. The source bytes for those paths matched the prepared tree. The per-path mapping is in `build/p71-b/source-registration-063204.log`. This check inspected compilation commands. |
| Three sources outside those inventories | The C and C++ SDK include probes feed the dependency scanner. Running its Ninja target verified the 45 pinned SDK inputs for each of the three configurations. The separate C11 MMD executable passed 256 control and 16 data vectors and reproduced 192 partial-word hazards on the hash-checked SDK header. Receipts are `sdk-closure-063204.log` and `mmd-probe-063204.log` under `build/p71-b`. |
| References, ledger and version | 29 vendor artifacts, 27 extracts and 2,724 local links passed. The primary ledger and all variant checks passed. All three generated version files matched. See `build/p71-b/metadata-final-063204.log`. |
| Python | Python 3.12.10 and PyMuPDF 1.27.2.2 ran 363 discovered methods. There were 286 passes and the expected 77 fixture skips. Both original-PDF comparisons passed. See `build/p71-b/discovery-final-063204.log`. |
| Doxygen | Local Doxygen 1.13.2 verified 326 HTML pages, public documentation and local links/assets. Both adverse fixtures failed as required. See `build/p71-b/doxygen-final-063204.log`. The hosted job pins 1.17.0. |

Version verification found CRLF in the earlier out-of-repository Windows
preview. The working checkout already had the required LF. Replaying all seven
patches with per-command `git -c core.autocrlf=false apply --whitespace=error`
restored LF on ten preview files. Comparing all 608 source and workflow files
found only those line-ending differences. The tested workflow SHA-256 was
`3542d24bc6217549333bfe334d38ef6cf51b2e50c24be7b32b8e7063c268e270`.
The patch hashes and comparison are in `build/p71-b/preview-063204.log`.

## Host test registration, 2026-12-03

Phase b started on clean `main` at `aadf0462869d68f5b1e6dc485f36d4316ae7968c`, synchronized by the wrapper. The first-execution CI exception applies. The lead owns test registration, workflow integration and the wrapper commit request. This stage owns no silicon procedures. The predecessor supplied Windows Release acceptance (655 cases), both exported portable consumers, and a board-disabled extracted P4 link at SDK `fff9895c82d744c7237be8847347bdd1b07c6643`. The archive and its receipts identify source commit `904271e99f3da257cd04e3312f99819d762e4479`. [Prompt 70 evidence](70-package-export-consumers.md)

The tests-enabled CMake configuration now requires Python 3.10 or newer. Previously configuration could succeed with the CLI transcripts and verdict checks omitted. The 27 portable Release failure probes now require the intentional assertion diagnostic, its check count and exit code 1. Each also requires exit 2 for an unknown suite. The verifier drains both child pipes under a combined 4 KiB cap and a 15-second deadline per invocation. It reports cleanup errors alongside a primary failure. The shared process helper accepts an expected exit for these probes. Existing CLI sessions use the zero-exit default.

Eleven portable cases and three CLI/SDK-host checks gained explicit timeouts. The combined registration check requires a nonempty inventory and a runnable command, enabled state and positive timeout for every entry before matching the feature matrix. The README, contributor instructions, changelog and test guide reflect the tests-ON Python requirement. Portable consumer builds still load the library with tests OFF.

### Sibling audit

All three sibling checkouts returned empty porcelain status on December 3. Git also warned that the user-level ignore file was unreadable. The audit used read-only local sources, including the siblings' `AGENTS.md` files.

| Checkout and revision | Sources and decision |
| --- | --- |
| TMP1x2 `0791429f8fce1170e2082f1b011456fc461318b8` | `CMakeLists.txt` registers core/CLI and Python suites only when tests are enabled, with required Python and finite CTest timeouts. Adopted that contract. Reopened `include/TMP1x2/TMP1x2.h`, `src/TMP1x2.cpp`, `examples/common/Tmp1x2Cli.cpp`, `test/test_core.cpp` and `tools/hil_tmp1x2_runner.py` for the core, CLI and runner boundaries. `tools/check_doxygen.py` and `tools/test_check_doxygen.py` check generated documentation and adverse link/API fixtures. DP8382x already exercises its actual generator and negative source fixtures. |
| TCA9548A `63b356afd6cb90642628e407548cacea3851aa96` | `.github/workflows/ci.yml` has read-only contents permission, finite jobs, commit-pinned checkout, Python setup and IDF action, a package checker and a linked example. Reuse the pinning and separate package/firmware jobs. The PlatformIO and S2/S3 jobs cover different hardware. |
| SCD41 `de7d79754970a6853f6f935493e30937d05f867d` | `.github/workflows/ci.yml` checks the Doxygen 1.17.0 Linux tarball against SHA-256 `75419ef4f446fc1c24ef12514b574e66e898ee6f527c6ae2ad84f91a905823c2` before extraction. It separately registers clean and target archive consumers. Carry the digest check into the hosted documentation job and run the project's own Git-archive consumers in isolation. |

### Focused checks on the working tree

Windows x64, GCC 15.1.0, CMake/CTest 4.0.1, Ninja and Python 3.12.10. Logs below are relative to `build/p71-b`. The combined check reconfigured an existing build of this same host implementation and used its compiled SDK-host binaries. Its result covers registration and the UART verdict.

| Layer | Result |
| --- | --- |
| Host | **PASS.** Release configure with `-DDP8382X_BUILD_TESTS=ON` found Python. A separate configure with `-DCMAKE_DISABLE_FIND_PACKAGE_Python3=TRUE` failed at the required lookup as expected (`no-python/configure.log`). Focused CTest passed 39/39, including all 27 failure probes, the native console verdict and the 11 bounded variant cases (`final-verdicts.log`). |
| Combined host | **PASS.** With both test options enabled and `DP8382X_PINNED_IDF_PATH=C:/esp/v6.1/esp-idf`, the inventory contained 1,064 entries, all runnable, enabled and bounded. Timeouts ranged from 10 to 360 seconds. Portable-only registration contained 655 bounded cases. The matrix and native UART verdict passed 2/2 (`combined-config.log`, `combined-ctest.log`, `combined-registrations.json`, `portable-registrations.json`). |
| Child process | **PASS.** The 18 fixture-process tests passed. Three additional child probes rejected 4,097 output bytes, an unexpected exit, and a missing assertion diagnostic. |
| Portable build-tree consumer | **PASS.** Both tests-OFF consumer binaries built and passed CTest with Python discovery disabled. |
| Extracted/relocated package, SDK firmware link, remote CI and physical fixture | **NOT RUN** on this edit. Package and SDK prerequisite results belong to the prompt 70 revision above. A hosted run ID, tested SHA, job URLs and image artifacts are pending. |

Commands for the focused host checks, after building the relevant targets:

```sh
ctest --test-dir build/p71-b/host -R '(_failure_path$|^cli_native_console_verdict$|^p22_(cable_break_failures|quality_tuning|cable|startup)$|^p25_(identity|core|events|outputs|functional_modes|diagnostics|profiles)$)' -j 4 --output-on-failure --no-tests=error
ctest --test-dir build/p70-d/groups-matrix-152829 -R '^(native_uart_verdict|cli_matrix_registrations)$' --output-on-failure --no-tests=error
python -B -m unittest discover -s test -p test_hil_fixture_process.py -v
cmake -S test/consumer -B build/p71-b/consumer -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=OFF -DCMAKE_DISABLE_FIND_PACKAGE_Python3=TRUE
cmake --build build/p71-b/consumer
ctest --test-dir build/p71-b/consumer --output-on-failure --no-tests=error
```

Two pairs of fresh read-only reviewers used the current model for independent CMake and subprocess-contract review. Their findings led to the eleven variant timeouts, an explicit build step in the contributor guide, bounded child output and reporting of cleanup failures.

### Remaining phase b work

Implement the hosted workflow with branch push, pull request and manual triggers. Run the combined host suite, Linux compiler/sanitizer checks, reference/metadata/Python and Doxygen checks, isolated package consumers, and real pinned P4 links with required image artifacts. The current extracted SDK checker still uses the Windows launcher and fixed checkout path. Supply a validated Linux build route before selecting that job. Keep caches outside consumer trees and image artifacts under finite retention. After the wrapper syncs the workflow inputs, identify the push run by exact SHA and record every required terminal job and artifact. The evidence-document commit will have its own identity.

### Host checkpoint retry and hosted command checks

The wrapper ran the portable Release suite on the pending host changes based on `aadf0462869d68f5b1e6dc485f36d4316ae7968c`. All 655 tests passed in 255.42 seconds. The native receipt is `local-checks/20261203-091555-native-93552/receipt.json` in the run log directory. The subsequent staged whitespace check found a new blank line at the end of this report. The commit stopped before creating a revision. The retry removes that line and checks the full candidate with `git diff --check HEAD`.

The portable package command was exercised on Windows against a fresh Git archive of the dispatch commit. The checker verified all 174 files and their parent directories, ran the extracted portable example, then installed, relocated and ran the separate consumer. Both passed. The archive SHA-256 was `23c1f45b9b0092a9b0c1d671452120558bef69444b70295933e3e88110a29ae0`. The output is in `build/p71-b/retry-package.log`.

```sh
git archive --format=tar.gz -o build/p71-b/host-base.tar.gz HEAD
python -B tools/check_package.py build/p71-b/host-base.tar.gz --consumers --work-dir C:/esp/build/dp8382x-loop
```

Source review identified three conditions for the hosted workflow.

- The combined host configure accepts a separate SDK tree through `DP8382X_PINNED_IDF_PATH`. The compiler dependency check in `test/esp_idf/host/verify_sdk.py` requires the full commit and compares the selected files against pinned blobs. Keep the SDK beside the checkout so the project's local-document scan sees only its own files.
- At the pinned revision the SDK's `tools/docker/Dockerfile` puts its Git checkout in `/opt/esp/idf` and `tools/docker/entrypoint.sh` sources its `export.sh`. The extracted checker needs a POSIX launcher and a matching project-description check. Preserve the Windows wrapper, verify the full checkout SHA before the Linux build, and check every required ELF and application binary before upload.
- Git currently reports `export-ignore: unspecified` for `.github`. When installing the workflow, exclude the directory in both `.gitattributes` and `EXCLUDED` in `tools/check_package.py`, then verify the synchronized archive against the independent membership check.

An offline candidate in `build/p71-b/ci-host.yml` covers the combined GCC host, Clang sanitizers, documentation/Python and portable package jobs. Independent review caught the two separately registered tests in `test/consumer`. The candidate now configures, builds and runs that project with both test options off. Both consumers passed on Windows (`build/p71-b/retry-consumer.log`). A local YAML parse, action-pin and Doxygen digest comparison, and Bash syntax checks passed for all four jobs and five command blocks (`build/p71-b/retry-workflow.log`). The sanitizer filter selects 75 cases from the portable inventory. WSL is unavailable on this Windows host. Linux execution, real P4 links at the workflow revision, remote CI and physical qualification remain **NOT RUN**.

### Extracted SDK consumer and P4 workflow candidate

At 10:02 Prague time on December 3, the wrapper rejected the host checkpoint retry with `Commit path changed outside this run or is unavailable: CHANGELOG.md`. Both tracked refs still pointed to `aadf0462869d68f5b1e6dc485f36d4316ae7968c` at dispatch. The 12 host paths from the previous request remain in the index, including the stale report. The corrected report is in the working tree. The independent package change uses four previously clean paths. The combined workflow candidate stays in `build/p71-b/ci-integrated.yml` until the wrapper recovers the host checkpoint.

The Linux package checker uses the activated SDK Python and the selected checkout's `tools/idf.py`. Both platforms verify the checkout root and full Git revision before calling the launcher. Windows retains the exported `scripts/idf.cmd`. The checker also requires a nonempty application binary alongside the ELF and retains the project, component, compile-unit, archive identity and board-gate checks. Both the Git export rules and the independent expected-file list exclude the root `.github` directory. The Linux invocation is in the [packaging guide](../../packaging.md).

The workflow candidate adds a recursive checkout of ESP-IDF at `fff9895c82d744c7237be8847347bdd1b07c6643` and installs the P4 tools with the SDK's own target installer. It verifies the SDK Python constraints against the SHA-256 of the installed v6.1 copy before and after installation. The basic, owner and adapter-link projects each supply their named application binary, ELF and Git identity. The two examples also supply their closed board gate. A separate clean extraction invokes the package checker's SDK link. The three checkout image pairs have a five-day retention period. The upload action pin comes from `AT21CS11/.github/workflows/ci.yml` at `c96255f44869ab8334996aeaabdf3bfcfae1e521`. Its status and the three sibling revisions in the earlier audit were unchanged and clean.

| Layer | Result on Windows x64, Python 3.12.10 |
| --- | --- |
| Host | **PASS** for the retained host inputs, 655/655 in the wrapper receipt above. On the package changes, `python -B -m unittest discover -s test -p test_package_payload.py -v` passed **22/22**. Cases cover inactive SDK environments, nested or wrong-revision checkouts, mismatched build paths, missing application images and unexpected workflow entries. |
| Portable package consumers | **PASS** for both applications built from the 174-file dispatch archive. `python -B tools/check_package.py build/p71-b/host-base.tar.gz --consumers --work-dir C:/esp/build/dp8382x-loop`. The archive at the eventual workflow revision still needs its own check. |
| Extracted SDK link | **BLOCKED** before configure. The same checker with `--sdk` verified the archive and SDK checkout, then the Windows activation command exited 1. Its export probe could not access the installed `esp-clangd` tool. No new firmware image was produced. A separate image-reader check on the earlier `p69b-basic` outputs found a 799280-byte application binary and ELF SHA-256 `7082c9f9bec2fa7d38d02e97cdeadeab98dbd2bed07e8e2cae274263b33b3d17`. |
| CI inputs | **PASS** offline for five job definitions, six Bash blocks, source pins and the image checks. A simulated successful build produced all six expected names. Each missing or empty file, a wrong commit and an open board gate failed the gate (14 adverse cases). Run `python -B build/p71-b/check-integrated.py` against the candidate. |
| Hosted Linux CI and physical fixture | **NOT RUN**. The workflow has no published revision or run URL. |

Logs are in `build/p71-b/{sdk-fixtures,sdk-change-consumers,sdk-windows,integrated-workflow}.log`. Three fresh read-only reviews used the current model for host checkpoint recovery, SDK provenance and the P4 job. Their findings were checked against the Git-root query, SDK export variables, installer digest handling and named CMake outputs. Phase b remains open for host checkpoint recovery, workflow installation and exact-SHA execution.

### Package checkpoint and retained host request

The wrapper committed the four package files at `ef4ed74c1636f4fe437b76e54598b94b154f2079` and verified equality with `origin/main` at 11:01:08 Prague time. Its Windows native receipt, `local-checks/20261203-105651-native-47988/receipt.json`, records 655/655 passing on a working tree based on `aadf046` that included the staged host changes. A fresh archive of `ef4ed74` matched all 174 files and their parent directories. The extracted example and relocated consumer both ran successfully. The archive SHA-256 is `e8372dbe4402208e3c10eda79c6b1429498a7f68366221bdd188142151e99988`.

```sh
git archive --format=tar.gz -o build/p71-b/package-ef4ed74.tar.gz ef4ed74
python -B tools/check_package.py build/p71-b/package-ef4ed74.tar.gz --consumers --work-dir C:/esp/build/dp8382x-loop
```

The two earlier host requests name the same 12 paths. Eleven working files match their staged blobs and the host diff from the 09:32 run. This report retains the original staged text through the host review, removes its trailing blank line and adds the subsequent receipts. The four paths changed by the package commit are disjoint. The host request needs the working copy of this report. The wrapper's 10:02 ownership rejection remains the last host commit attempt observed before this run.

### Sanitizer jobs and local checks

Two fresh read-only reviewers used the current model to trace the retained host diff and inspect Linux test selection. The Clang 18 ASan/LSan/UBSan and TSan jobs now select 76 portable tests in the workflow candidate, including `cli_native_console_concurrent_logs`, which exercises concurrent console producers and output. Both jobs also configure, build and run the separate `test/consumer` and `examples/portable/basic` projects with library tests off. Prompt 68 requires this consumer check with the Linux sanitizers. The pinned Python 3.12.10 already returns exit 5 for empty unittest discovery, verified against an empty directory.

On Windows x64, GCC 15.1.0 with `-fsanitize=undefined -fsanitize-trap=undefined` passed both tests-OFF link consumers (2/2) and the two-instance application (1/1). The Release concurrent console case passed (1/1). The candidate's five job definitions, six Bash blocks and all 14 adverse P4 artifact and identity probes passed the offline check again. Its SHA-256 is `0e9d73d65836f191fa3382160d6de4d1a278cbdeb5fbc7095c6b3ed6385f96b9`. Logs are in `build/p71-b/{package-ef4ed74,sanitizer-consumers,recovery-workflow}.log`.

The host checkpoint still awaits wrapper synchronization. Hosted Linux sanitizers, remote CI and physical fixtures are **NOT RUN**. The Windows extracted SDK link remains **BLOCKED** at the recorded activation probe.

### Synchronized phase b inputs and offline workflow checks

The wrapper verified each of the following commits on `main` and `origin/main`
on December 3. Times are local to Prague. Focused logs are under `build/p71-b/`.

| Synchronized commit | Time | Checked change and local evidence |
| --- | --- | --- |
| `ea3196c` | 12:05:32 | Bounded Doxygen output and required the generator's expected exit. 326 generated pages and both adverse fixtures passed (`doxygen-113203.log`). |
| `dee99e0` | 12:45:24 | Bounded the pinned SDK compiler scans and verified the drift diagnostic. See `sdk-verifiers-final-121703.log` and `sdk-drift-final-121703.log`. |
| `63aba48` | 13:06:57 | Verified the SDK's tracked files before the extracted build. 27 package tests passed and the dirty checkout probe stopped before activation (`package-tests-124703.log`, `sdk-tree-124703.log`). |
| `1305e0e` | 13:49:36 | Bounded the version CLI and checked the expected error. 19 version tests passed (`version-tests-131704.log`). |
| `4c164ce` | 14:34:13 | Used the compiler's host byte order and bounded the SDK example verdicts. Eight C/C++ endian probes, 21 SDK-host cases and seven example verdict cases passed (`*-140203.log`). |
| `20bef41` | 15:16:31 | Bounded the ledger CLI and checked the rejection reason. 121 ledger tests and six adverse probes passed (`ledger-144703.log`, `ledger-adverse-144703.log`). |

The wrapper native receipt `local-checks/20261203-151228-native-59516/receipt.json`
records 655/655 passing on a working tree based on `4c164ce`. A fresh archive
of `20bef41a969d77323487654bdf93fe81ea2856df` matched all 174 files and their
parent directories. Both the extracted portable application and the relocated
consumer ran successfully (`package-20bef41.log`).

The offline workflow check used Git Bash, the installed SDK's esptool 5.6.0
and RISC-V readelf, and existing image pairs from checkout `c4f09b8`.
The checkout image checks require the P4 chip and project name, valid checksum
and validation hash, the matching executable ELF digest and the complete
checkout commit in the BIN. A wrong pair from the same project at an older
commit fails the source identity check. The Doxygen and SDK constraints
downloads each have a 120-second deadline, a byte ceiling and a SHA-256 check.
Windows curl 8.22.0 accepted the pinned 16,253-byte constraints and rejected
over-limit files for both downloads with exit 63 (`download-bounds-151703.log`).

The candidate workflow SHA-256 is `ac9e4ce0421d92f9334027c96232900fd1d238c3f1fbb7c46e817e911aa6bf99`.
The offline check passed for five job definitions, six Bash blocks, three
retained image pairs and 27 adverse probes (`workflow-151703.log`).

The local extracted P4 build remains **BLOCKED** before configure. Directly
starting the installed `esp-clangd/esp-21.1.3_20260408/esp-clangd/bin/clangd.exe`
with `--version` returned Windows error 5 under the build account. The installed
SDK's export probe reports Windows error 2. Hosted execution and physical
qualification remain **NOT RUN** at this checkpoint.

The normal Windows documentation run and a relocated checkout under
`build/vendor/private` each generated 326 pages and rejected both negative
fixtures. The preview also checked 2,721 local links and six intentionally
undocumented files in direct and nested excluded directories. The two
existing negative fixtures now scan directory inputs below a `build` ancestor,
so restoring the broad exclusion changes their diagnostic and fails the check.
See `doxygen-151703.log`, `docs-preview-final-151703.log` and
`doxygen-regression-151703.log`.

### Doxygen sync, CLI transcript bounds and firmware build tools

The wrapper verified `f30d28e44f2673b88000a10230937bd8925982ac` on both
refs at 15:44:20 Prague time. Only Doxyfile and its checker changed. Native
receipt `local-checks/20261203-154017-native-57684/receipt.json` records
655/655 passing on their working tree based on `20bef41`. On the 174-file
archive of `f30d28e`, the extracted example and relocated consumer passed
(`package-f30d28e.log`).

On Windows x64, GCC 15.1.0 and Python 3.12.10, the combined Release build
verified its pinned SDK dependencies and passed all 409 registrations
additional to the 655 portable registrations. The selection, command and
outcome are in `sdk-suite-names-154703.txt` and `sdk-suite-154703.log`.

A fresh reviewer reproduced unbounded capture on both CLI transcript pipes.
The six transcript suites now cap each session at 64 KiB across both streams
and five seconds. Invalid option probes require the parser's usage message
as well as exit 2. A setup failure also exits 2 and fails that check.
The six registered suites passed. With both process helpers copied directly
from `f30d28e`, the two changed scripts passed 37 tests, including the exact
limit, one extra byte on either stream and the incorrect rejection reason.
See `transcripts-154703.log` and `transcripts-head-helpers-154703.log`.

The pinned SDK classifies CMake and Ninja as optional tools. The P4 job
explicitly selects CMake 4.0.3 and Ninja 1.12.1 before activation and checks
the versions in the build environment. The SDK manifest supplies the archive
size and digest for each Linux x86-64 download. Both version checks passed
with the local SDK tools' version output and rejected an altered version
(`firmware-tools-154703.log`). The updated workflow bytes have SHA-256
`833f3036037262e29f919fd5308432b0cc4a726fb05f3a674c5e28f52739c5d4`.
Its offline checks passed for all six Bash blocks and 27 adverse P4 image
cases (`workflow-154703.log`). Fresh reviewers checked the transcript diff
and the install/export behavior against the pinned SDK source.

### Transcript checkpoint and extracted P4 image verification

At 16:09:53 Prague time the wrapper verified the three transcript files on
both refs at `f2475213e5a28feab40c3bd03c3587ff3f0fd6e0`. Windows native
receipt `local-checks/20261203-160535-native-32052/receipt.json` records 655/655
on the working tree based on `f30d28e`. On the 174-file archive of `f2475213`,
the extracted portable example and relocated consumer passed. The archive
SHA-256 was `46e4f034277ebfac1232d52526b5a544966929de58c2ad40d6f093dc58cde742`.

The earlier extracted-package checker accepted a one-byte BIN and a four-byte
ELF. The updated checker reads the application header and descriptor from the
basic example's unsigned P4 image. The P4 identifier and descriptor layout
come from the pinned SDK's `components/bootloader_support/include/esp_app_format.h`
and `components/esp_app_format/include/esp_app_desc.h`. Its
`components/esptool_py/project_include.cmake` sets the ELF SHA offset to 0xb0.
The package check requires the basic project name, the SHA-256 of the matching
32-bit RISC-V executable, and a valid SHA-256 trailer over the whole BIN payload.

On Windows x64 with Python 3.12.10, 28 package tests passed. The reader also
accepted the retained `p69b-basic` and `56b` BIN/ELF pairs. Mixing these two
builds, substituting the renamed owner pair, and truncating either basic file
all failed. The Windows SDK retry on the `f2475213` archive stopped before
configure at the installed esp-clangd activation probe. See
`package-tests-161704.log`, `p4-pairs-161704.log`, `package-f247521.log` and
`p4-f247521.log`. No new P4 image or physical result was obtained.

Three independent reviewers used the current model to trace the retained host
files, inspect the workflow and verify image offsets against the P4 artifacts.
All 29 Release verdict executables produced empty stdout and stderr for an
unknown suite. The verifier now rejects an unrelated setup diagnostic with
the same exit code of 2. See `unknown-probe-161704.log`.

### Extracted-image checkpoint and host recovery on December 3

At 16:44:20 Prague time the wrapper verified `70bcffb492d170145cc1df5d02d865f8dd73e087`
on both refs. That commit contains the three requested image-check paths.
Windows native receipt `local-checks/20261203-164013-native-50300/receipt.json`
records 655/655 on the working tree based on its parent `f2475213`.

The complete 12-file host patch was replayed against clean Git blobs from
`70bcffb4` in a temporary directory. Every resulting blob matched the working
file and the manifest from the original host request. The patch SHA-256 is
`711b647fc511b5c03244841090737257c4caf5b04d95c672cfcf010c40e0db4b`.
The working report blob was `053a03a0ca8e772994b1f00483d8253185a59988`.
The wrapper rejected `CHANGELOG.md` twice at its cross-run ownership check.
The patch and replay log are `host-recovery-70bcffb.patch` and
`host-replay-164704.log` under `build/p71-b`.

On Windows x64, 30/30 focused Release CTest registrations passed in
`build/p70-d/groups-matrix-152829` using the retained host files. These cover
27 portable failure paths, both CLI and UART verdicts and the combined
registration inventory. The log is `host-focused-164704.log`.
The 174-file archive of `70bcffb4` passed both extracted and relocated portable
consumer executions. Its SHA-256 is
`5ee0ce391b8c5e44dc3a1808d55200df0cf040b81703c63564e6311204bc1e98`.
The extracted SDK link remained **BLOCKED** before configure. The version
probe for ESP-IDF v6.1 failed during esp-clangd activation with exit 1.
See `package-70bcffb.log` and `p4-70bcffb.log`.

Two fresh read-only reviews used the current model for the host recovery and
Linux job prerequisites. The pinned SDK lists Linux x64 distributions for
CMake 4.0.3 and Ninja 1.12.1. The installer passes its environment to pip.
The checked workflow selects recursive SDK submodules for the firmware job.
Remote CI and physical qualification were **NOT RUN** on this checkpoint.

### Frame reception under the Linux sanitizers

Both Clang 18 matrix entries now select `frame_load`. The test starts a
receiver thread that submits 4,096 frames while the owner closes, drains
and reopens sessions. It checks frame generations and accounts for every
receive attempt. The earlier Clang filter omitted this registered case.

On Windows x64, CTest selected 77 portable cases with the revised expression.
All 77 passed in Release with GCC 15.1.0 and
`-fsanitize=undefined -fsanitize-trap=undefined`. A separate
`ctest -R '^frame_load$' --repeat until-fail:10` run passed ten times.
The commands and logs are in `build/p71-b/check-sanitizer-171703.py`,
`sanitizer-selection-171703.log` and `frame-ubsan-171703.log`. The
Clang ASan/LSan/UBSan and TSan results require the hosted run.

Two fresh reviewers examined Linux suite selection and Windows SDK activation.
The pinned SDK requires esp-clangd for ESP32-P4. The build account received
WinError 5 when executing its installed-path `clangd.exe --version`; directory
access was also denied. The extracted Windows link remains blocked before
configure. The synchronized source commit at this check was
`70bcffb492d170145cc1df5d02d865f8dd73e087`.

### Hosted PDF comparisons

The documentation job installs the Linux x64 wheel for PyMuPDF 1.27.2.2,
the parser recorded in the archive provenance. It checks the SHA-256 from
the release listing before installation and imports that version before test
discovery. This runs the original DP83822 and DP83825I table comparisons
that skip on machines without PyMuPDF. [PyMuPDF release files](https://pypi.org/project/PyMuPDF/1.27.2.2/#files)

Both comparisons executed and passed with Python 3.12.10 and PyMuPDF
1.27.2.2 on Windows x64. The offline workflow check validated Bash syntax,
Linux wheel compatibility and rejection of incorrect wheel bytes, a missing
module and a wrong module version. See `pdf-cells-173204.log` and
`pdf-workflow-173204.log` under `build/p71-b`. The two fresh reviews covered
Python discovery and pinned SDK tool selection. The hosted install and P4
links await execution at the synchronized workflow revision.

### Firmware artifacts across CI attempts

The prepared workflow includes the producing attempt in each firmware artifact
name. The test guide retrieves the artifact by run, SHA and attempt, selects the
firmware job log by job ID, and compares all six whole-file SHA-256 digests by
filename. It resolves the firmware job ID from the selected run and attempt. Partial reruns retain the identities of successful earlier jobs.

Windows Git Bash compared all six whole-file digests from the retained
`c4f09b8` checkout images. With simulated GitHub output the guide rejected
foreign run and attempt records, missing or unsuccessful jobs, changed digests,
truncated files, missing or
extra download, and missing, duplicate or unexpected log entries. Explicit
binary hash mode kept the filename marker consistent on Windows and Linux.
See `build/p71-b/artifact-receipt-174704.log`. Hosted upload and download
still require the synchronized workflow and its actual push-run receipt.

### Combined Release build of the prepared workflow inputs

On December 3 the retained host files, both pending verifier patches and the
prepared workflow and documentation were assembled under
`C:/esp/build/dp8382x-loop/p71b180204/source`. The two Git refs still pointed
to `70bcffb492d170145cc1df5d02d865f8dd73e087`; this source copy includes
uncommitted inputs. Two independent reviewers checked host-file provenance
and the workflow's compiler, Python and SDK prerequisites.

On Windows x64, GCC 15.1.0, CMake/CTest 4.0.1 and Python 3.12.10 built all
160 Ninja steps in a fresh combined Release build. The first configure stopped
at Git's ownership check for the shared SDK. The successful configure and build
used a process-local safe-directory entry for `C:/esp/v6.1/esp-idf`. The SDK
dependency scans verified the pinned revision `fff9895c`.

CTest reported 1,064 enabled registrations with commands and positive timeouts.
All 30 focused verifier registrations invoked scripts from the prepared source
copy and passed. The separate selection of 409 additional SDK-host and
combined registrations also passed. The selections overlap. Logs are
`build/p71-b/gcc-180204-{config-trusted,build,focused,sdk-host}.log`.
The hosted Linux jobs, P4 target link for this candidate and physical fixture
remain open.

### Local checks for the documentation, SDK encoding and image jobs

On December 3 the wrapper verified both refs at
`70bcffb492d170145cc1df5d02d865f8dd73e087`. The two independent reviews
examined Linux job coverage and extracted ESP32-P4 firmware validation.
Both used the current model for source and test interpretation. The three
previously audited sibling revisions and their clean status were unchanged.
This Windows x64 check used Python 3.12.10 and GCC 15.1.0.

- **References PASS.** A nested build guide with a broken link formerly failed
  the source check. A source link to a generated file could also pass locally
  and fail in a clean checkout. The discovery regression passed, including a
  missing source target. The working tree passed 29 artifact checks, 27 text
  hashes and 2,720 local links in 294 source documents.
- **C11 SDK encoding PASS.** The prepared GCC job invokes the documented
  probe against the pinned checkout. Both LF and CRLF copies of Git blob
  `e9091f63a39ac1861bb043b5f25373cbb0d749f0` passed 256 control vectors,
  16 data vectors and the count of 192 partial-control hazards. A changed
  register field failed the blob check before compilation. The Linux GCC 13
  invocation awaits the hosted run.
- **Package fixtures PASS 28/28.** The extracted image checker now walks each
  segment and verifies the ROM XOR checksum before accepting the linked pair.
  The format comes from ESP-IDF v6.1 at `fff9895c`, file
  `components/bootloader_support/src/esp_image_format.c`, functions
  `verify_segment_header` and `process_checksum`. The retained 799,280-byte
  `p69b-basic` application and its ELF passed. Changing the checksum and
  recomputing the SHA-256 trailer caused the expected rejection. These were
  offline checks of an existing link.
- **Windows target link BLOCKED** at the previously recorded esp-clangd
  activation failure. **Remote CI and physical fixtures NOT RUN.**

The focused logs in `build/p71-b` are `reference-181704.log`,
`reference-fixture-181704.log`, `workflow-mmd-181704.log`,
`mmd-endings-181704.log`, `package-fixtures-181704.log` and
`retained-p4-181704.log`.

### Fiber test verdicts and checkout build output

On December 3 at 18:37:56 Prague time the wrapper verified the eight checker
files on both refs at `a52eb6f1d42412eee53163b4d5499b83e1bc673c`. Its native
receipt `local-checks/20261203-183338-native-89380/receipt.json` records 655/655
on the working tree based on `70bcffb4`. The retained host patch still matched
all twelve working blobs. The two refs contained none of the twelve. The index
matched eleven, with the older stage report as the single difference.

Two fresh reviewers used the current model to check the host test entry points
and firmware job output. The DP83822 fiber binary formerly ran its optical
suite even for an unknown argument and could return success for zero executed
checks. With the shared runner, its default invocation and named suite each
passed 14,507 checks. An unknown suite and an extra argument each exited 2.
The empty suite and intentional failure each exited 1 with their respective
count and diagnostic. The transport binary still requires a suite name.
In a separate Release source copy the usual fiber case and its new CTest
verdict case both passed. The retained host registration passed 30/30
focused tests before the fiber edit. Windows x64, GCC 15.1.0, CMake/CTest 4.0.1
and Python 3.12.10 were used. See `fiber-{build,verdict,projection}-184704.log`
and `retained-host-184704.log` in `build/p71-b`.

The prepared P4 job now calls the existing process runner through its command
line. Output above either stream's ceiling rejects the command, even when the
child exits zero. The build allows 2 MiB per stream and 720 seconds. The
esptool and readelf commands allow 64 KiB per stream and 30 seconds.
All six Bash blocks parsed. The bounded image readers accepted the three
previously linked checkout BIN/ELF pairs. Four probes exceeding the limits
by one byte on stdout or stderr failed. All 29 package tests passed, including
the CLI's output separation, exact limit and nonzero child exit. See
`firmware-output-184704.log` and `package-fixtures-184704.log`.

A fresh archive of `a52eb6f1` passed the 174-file payload check. The extracted
portable application and relocated installed consumer both passed. The archive
SHA-256 was `4974fca1198ea51f2d47b5c8eb8d151f2700ad55382c6583780f3d3a964aea15`.
The extracted P4 build remained **BLOCKED** before configure. The pinned Windows
launcher exited 1 when SDK activation could not execute the installed esp-clangd
tool. See `package-a52eb6f.log` and `p4-a52eb6f-sdk.log`. Remote CI and
physical checks were **NOT RUN**.

### SDK host example suite selection on December 3

The last synchronized input was `5773e7ea1437eca8b1dcba80a261b17a43f8ac23`.
Its 174-file archive passed both portable consumers. The wrapper's
`local-checks/20261203-194055-native-90812/receipt.json` records 655/655
portable tests on the dirty parent `341db085`. At 19:54:45 Prague time the
wrapper rejected the separate 12-file host request with
`Commit path changed outside this run or is unavailable: CHANGELOG.md`.
The original host patch still matched every working blob and eleven index
blobs. Neither ref contained any of the twelve recorded versions.
See `host-refs-200204.txt` under `build/p71-b`.

The Release example harness previously returned success and printed a pass
line for `profile_typo`, `glue_registration_1typo` and
`app_registration_6typo`. It now requires an exact profile name or a single
registration digit in the corresponding handler range. A wrong argument count
and a malformed name return 2 with both streams empty. Compiling this
assertion-based host suite with assertions disabled stops the build.

On Windows x64, GCC 15.1.0, CMake/CTest 4.0.1 and Python 3.12.10, the
combined Release build verified the pinned ESP-IDF inputs at `fff9895c`.
All 72 existing example CTests passed. All 13 malformed invocations were
rejected within five seconds each under a 4 KiB per-stream limit. The two
output-verifier tests passed. Repeating the example compilation with the
final option `-DNDEBUG` failed at the explicit assertion guard. A fresh
reviewer independently checked all 20 glue and application single-digit
choices. The other reviews examined the host dispatch and the firmware job.
The three sibling revisions and their clean status matched the earlier audit.

An isolated copy of the proposed workflow, host registrations and source
completed all 160 Ninja steps. With the new CTest registration,
`example_suite_usage`, all 104 selected example, failure-path, console/UART
verdict and registration cases passed. Use the build directory
`build/p71-b/example-projection-200204` and CTest filter
`(^example_|_failure_path$|^cli_native_console_verdict$|^native_uart_verdict$|^cli_matrix_registrations$)`.
Logs are `example-{build,ctest,usage,ndebug,output}-200204.log` and
`example-project-{config,build,ctest}-200204.log` under `build/p71-b`.
The previous Windows target link remains blocked during esp-clangd
activation. Hosted CI and physical checks were not run in this phase.

### Shared SDK host assertion guard

The wrapper synchronized the example selection checkpoint at
`29369a4be0b48227bde87b41401214a7142581f4`. Its three blobs match both refs.
The wrapper's native receipt at
`local-checks/20261203-202016-native-14700/receipt.json` records 655/655 on
the working tree based on `5773e7e`. A clean archive of `29369a4` verified
all 174 package files. The extracted and relocated portable consumers passed
(`package-29369a4-203204.log`).

With a final `-DNDEBUG`, the Release compile commands for `Fakes.cpp` and
`InstrumentedMac.cpp` accepted both translation units with their semaphore,
timer and RX lifetime assertions disabled. Both now include the guard through
`Fakes.h`. The registered `example_sdk_header_drift` case preprocesses the
fake backend with the disabling flag and requires the shared diagnostic.
The adverse child has a ten-second deadline and a 64 KiB stderr limit.

On Windows x64, GCC 15.1.0, CMake/CTest 4.0.1 and Python 3.12.10, the
combined Release build in `build/p70-d/groups-matrix-152829` verified the
37- and 45-file SDK manifests at `fff9895c`. All 408 tests registered by
`test/esp_idf/CMakeLists.txt` passed, including the adverse case. Appending
`-DNDEBUG -fsyntax-only` to the corresponding compiler flags produced the
shared guard diagnostic on seven translation units. Two fresh read-only
reviews inspected the host recovery and workflow dependencies. A third
checked the shared guard, adverse verdict and process bounds. Logs under
`build/p71-b` are `assert-{before,after,build,ctest,refs}-203204.log`.
The SDK-host tests used simulated peripherals. The Windows target link remains
blocked at SDK activation, and hosted CI and physical checks remain pending.

### Portable CLI processor assertions

The wrapper synchronized the shared SDK assertion guard at
`80e611a150055244932085726ee331e4935e6019`. All four requested blobs match
both refs. The wrapper's native receipt
`local-checks/20261203-204917-native-89880/receipt.json` records 655/655
on the working tree based on `29369a4`. The twelve retained host paths
still require wrapper admission. Their working blobs and patch digest match
the recovery record (`refs-210204.txt` under `build/p71-b`).

The portable processor harness uses 74 assertions, including calls to set up
the CLI and feed commands. On Windows x64, GCC 15.1.0 accepted an optimized
syntax check with `-DNDEBUG` before the guard. The same check now fails with
the required diagnostic. With assertions active, the seven processor suites
and all 77 cases selected by the hosted sanitizer filter passed under GCC
Release UBSan trap mode in `build/p71-b/frame-ubsan` (84/84).
See `processor-ndebug-{before,after}-210204.log` and
`processor-ubsan-210204.log` for the compiler, target and CTest commands.
The reference checker passed 2,720 local links on the working tree. Independent
reviews covered the host recovery record, P4 image checks and processor change.

A Git archive of `80e611a` matched all 174 files and both extracted and
relocated portable consumers passed (`package-80e611a-210204.log`). The
extracted SDK link remained **BLOCKED** before configure. The pinned Windows
launcher could not activate esp-clangd (`p4-80e611a-activation-210204.log`).
Hosted CI and physical qualification were **NOT RUN**.

### Windows ESP32-P4 links at the processor checkpoint

At 21:21:53 Prague on December 3 the wrapper verified both Git refs at
`6776c02d90808f3bc0fb65a8461dbb05a26019bd`. Both processor blobs match.
The wrapper's native receipt at
`local-checks/20261203-211739-native-86700/receipt.json` records 655/655
on the working tree based on `80e611a`. All twelve retained host files
match their working blobs and still await wrapper admission. Their complete
diff matches the recovery patch. See `build/p71-b/refs-213204.txt`.

On Windows x64 the SDK's cached Win64 esp-clangd archive matched the v6.1
manifest. Extracting it under the repository build directory and adding
its bin directory to the process PATH let the pinned launcher activate.
The checkout commands in `build/p71-b/checkout-images-213204.log` linked
the basic, owner and adapter-link projects. They used ESP-IDF v6.1 at
`fff9895c82d744c7237be8847347bdd1b07c6643`, CMake 4.0.3, Ninja 1.12.1
and the Espressif RISC-V GCC toolchain. The first builds emitted unknown
Git identity because their process lacked the checkout's Git ownership
setting. Relinking with the checkout and SDK settings preserved produced
the expected full source SHA and dirty tree in all three identity headers.
Both example board gates were closed. Esptool 5.6.0 and GNU readelf verified
each BIN checksum, validation hash, matching ELF digest and ELF32 RISC-V
executable. Each BIN contained the source SHA. The log records all six
whole-file digests. These are local SDK links.

The archive at `6776c02` matched 174 files. Both extracted and relocated
portable consumers passed (`package-6776c02-213204.log`).
The stock Windows `tools/check_package.py --sdk` command remained **BLOCKED**
before configure at esp-clangd activation (`stock-sdk-213204.log`).
A separate direct link used the same archive, extracted launcher and
sanitized tool search path with the verified clangd directory added.
All 20 component units compiled from the export. The basic application had
unknown Git identity and its board gate was closed. The 799,216-byte BIN
and matching ELF passed the package image checks. Commands and digests are
in `build/p71-b/direct-archive-213204.py` and `direct-archive-213204.log`.
Hosted CI and physical fixture checks were **NOT RUN**.

### Extracted Windows SDK check with the pinned clangd cache

The wrapper synchronized the Windows activation guide at
`049ef2b1be1e3e9a4914bcfe649302df50cc9018` at 21:55:58 Prague on December 3.
Guide blob `d734da6f5a7fd8825478ee82136e48b942f0e724` matched both refs.
The wrapper's native receipt at
`local-checks/20261203-215150-native-41592/receipt.json` records 655/655 on
the working tree based on `6776c02`. At dispatch, all 12 working host blobs
matched the recovery record, 11 matched the index and none matched either ref
(`build/p71-b/refs-220204.txt`). The wrapper must admit that retained work.

The Windows package checker can use the SDK's cached Win64 esp-clangd
archive with `--windows-clangd-archive`. It verifies the 14,144,936-byte
download and the SHA-256 from the pinned SDK manifest before extracting the
verified bytes. The first attempt put the tool beside the short SDK build
under `C:\esp`. The side-by-side launcher removed that directory from its
child PATH and activation failed. The checker now holds a separate private
tool directory in the caller's temporary area through the entire link.
The refreshed package and script guides give the command.

On Windows x64, the modified checker verified a 174-file archive of
`049ef2b` (SHA-256
`6beb29c01a6fda71f72100f4e547fa565934ae356090dd56f1180583096ef3c8`).
The extracted portable example and relocated installed consumer both passed.
The exported wrapper and ESP-IDF v6.1 at `fff9895c` built the basic P4
application. Checks verified all 20 component units, unknown archive Git
identity, closed board gate and a 799,216-byte application BIN bound to ELF
SHA-256 `b66af03512724c46f53405b4ca324f248914821e28098439b41481c11fb0a0c8`.
The SDK build used CMake 4.0.3 and Ninja 1.12.1. The checker ran with
Python 3.12.10. Commands, process-local Git settings and terminal results
are in `build/p71-b/package-run-220204.py` and `package-run-220204.log`.
Set the caller's `TMPDIR` to the absolute `build/p71-b` directory to reproduce.
The first activation failure is in `package-activation-220204.log`.

The 31 focused package tests passed, including wrong length, wrong digest,
tool visibility through the build and cleanup on failure. Run
`python -B -m unittest discover -s test -p test_package_payload.py -v`.
The working tree passed the reference checker with 2,721 local links.
Three fresh read-only reviews covered host recovery, archive isolation and
the final launcher lifetime. The three sibling revisions and adopted checks
match the audit above. Hosted CI and physical qualification were **NOT RUN**.

### Extracted BIN and ELF receipt

The wrapper synchronized the four package-checker files at
`11bc153dc5a287855f6f6c7ff195dde618a398d5` at 22:22:09 Prague on December 3.
All four recorded blobs matched both refs. The wrapper's preceding Windows
native receipt, `local-checks/20261203-221759-native-19104/receipt.json`,
passed 655/655 on the worktree based on `049ef2b`. The twelve retained host
paths still matched their working blobs and the original full-index patch.
Eleven matched the index and none matched either ref. The working report
passed whitespace checking. The staged report still had a trailing blank
line. The admission decision and the six hosted results remain pending.

The extracted package checker now records the SHA-256 of the entire BIN,
including its verified trailer, together with the linked ELF digest. The
single-segment test compares the result to a direct whole-file hash. An
independent read of the earlier real P4 pair also matched both file digests
(`build/p71-b/digest-crosscheck-223204.log`).

On Windows x64, the modified checker verified the 174-file archive of
`11bc153` and both extracted and relocated portable consumers ran successfully.
The archive had SHA-256
`9d7a858b8685bb8756c3bd636ee717c62e9958b15e4946da5d9f37ba8c00293d`.
The extracted basic example linked against pinned ESP-IDF v6.1 at `fff9895c`
with 20 exported component units, a closed board gate and unknown Git identity.
The 799,216-byte BIN had SHA-256
`6758c0cb62fdadc24fa883b7e8980699f6714999b2a22b8a31da5080bc4f1be7`.
The ELF had SHA-256
`960995f0205c4f73fb0c30a78e13cfbce29c8ad96da2cad3e5a3a5addb29601a`.
The command and terminal receipt are in `build/p71-b/package-run-223204.py`
and `package-run-223204.log`.

The package Python suite passed 31/31. Reference checks passed for 2,721
links and Doxygen passed for 326 pages and its two adverse fixtures.
Three fresh read-only reviews covered host admission, the workflow prerequisites
and image hashing. Empty unittest discovery on the pinned Python 3.12.10
returned exit 5. The three sibling revisions matched the recorded audit.
Hosted CI and physical checks were **NOT RUN**.

### Extracted SDK component and source isolation

At 22:48:43 Prague on December 3 the wrapper verified main and origin/main
at `1e1c98ad82a3c788b4e19a0d1bb4aded0baee011`. All three blobs from request
223204 match both refs. The wrapper's preceding Windows native receipt
`local-checks/20261203-224435-native-36552/receipt.json` passed 655/655 on
the worktree based on `11bc153`. The twelve retained host paths still match
their recorded working blobs. Eleven match the index and none match either
ref. The full diff is byte-identical to the retained recovery patch.

The previous checker accepted an original checkout or sibling component
alongside the extracted library. The updated checker requires the library
and example main component, and checks every other component against the
selected SDK. ESP-IDF v6.1 `tools/cmake/project.cmake` lines 467?468 append
the test-component list. The checker accepts its trailing empty entry.
Compilation entries must use the temporary build directory or a descendant
and resolve to archive members, the SDK or generated build sources. The
database must contain all library sources and the basic, CLI and UART
application sources.

On Windows x64, Python 3.12.10, six mixed-component fixtures reproduced the
old acceptance. The updated package suite passed 32/32, including mixed
compile inputs and omissions. Run
`python -B -m unittest discover -s test -p test_package_payload.py -v`.
A fresh 174-file archive at `1e1c98a` passed both portable consumers and
the extracted P4 link against SDK `fff9895c`. It compiled 20 library units
and the three required example units. The board gate was closed and archive
Git identity was unknown / unknown. The BIN was 799216 bytes, SHA-256
`c4ac9a9e9013e64ea6e5474695b80bd94443064d05f1edb8bab2cf4590ac2a9b`.
The ELF SHA-256 was
`d125abf60409c53913cc5fb73dc307249174d10a0469be5557571be392c60c00`.
The invocation and process-local environment are in
`build/p71-b/package-run-230204.py`, with output in
`build/p71-b/package-run-230204.log`.

The reference checker passed 2721 links. Doxygen passed 326 pages and its
two adverse fixtures. Three fresh read-only reviews using the current model
covered host recovery, CI isolation and the final checker diff. The last
review replayed 986 recorded compilation entries, including the generated
P4 sources. The sibling revisions and clean status match the earlier audit.
Remote CI and physical qualification were **NOT RUN**.

### December 3 package checkpoint and workflow image checks

The wrapper verified that main and origin/main both pointed to
`d2eb98cdeb60ae646648f722edfe4d4ce7abece6` at 23:20:02 Prague.
All three blobs in package request 230204 match both refs. The wrapper's
preceding native receipt passed 655/655 on a worktree based on `1e1c98a`
(`local-checks/20261203-231558-native-80224/receipt.json`). The twelve
retained working blobs still match the recovery patch byte for byte.
Eleven match the index and none match either ref. The detailed comparison
is in `build/p71-b/refs-233204.txt`.

On Windows x64 with Python 3.12.10, the package suite passed 32/32.
A fresh 174-file Git archive of `d2eb98c` had SHA-256
`c48171dee23d58e8e7e709af8de737d89ece65e9b79af41e6df6a437029cd71a`.
The extracted portable example and relocated installed consumer both passed.
The extracted ESP32-P4 basic example linked against SDK `fff9895c` with
20 component units, a closed board gate and unknown / unknown Git identity.
The 799216-byte BIN had SHA-256
`30eaf32853914ec204ed604b35959d41dda4fda184fa639aae01279f1fbc4052`.
The ELF had SHA-256
`540b4a60203e737a3ea0e77f570fc4d8c63623f728bd28aee26d4afba8359cde`.
The invocation and output are in `build/p71-b/package-run-233204.py` and
`build/p71-b/package-run-233204.log`.

Two fresh read-only reviews used the current model to check host recovery
and the workflow candidate. The earlier 27 adverse image cases exercised
an older candidate. The new replay ran the firmware shell loop from
`ci-184704.yml` (SHA-256
`ea8ae7e0d2641585214a90e390c5b25fbe97cef8ce7dab70756dc380889f3e84`),
including the current bounded process runner. Git Bash ran the image
checks using the Windows SDK's esptool and readelf. The test supplied three
previously linked checkout BIN/ELF pairs and simulated the build command.
The intact images passed. All 28 adverse cases failed as expected, including
build exit 17 and a stale image for each application. All six Bash blocks
parsed. Reproduce with `python -B build/p71-b/check-integrated-233204.py`.
Results are in `build/p71-b/workflow-233204.log`. Hosted CI and physical
qualification remain **NOT RUN**.

### Combined Release tests and workflow command bounds, December 3 and 4

On Windows x64, a fresh copy of the working files at base `d2eb98c` with
all five pending patches applied built all 160 Ninja steps. All 1,066 combined
CTest cases passed in 269 seconds with GCC 15.1.0, CMake/CTest 4.0.1 and the
pinned ESP-IDF host sources at `fff9895c`. This includes the fiber failure
probe, SDK example usage and registration inventory. The source copy and
binary directory are `C:/esp/build/dp8382x-loop/p71b234704/{src,out}`.
The exact commands and results are in `build/p71-b/combined-234704.py`
and `combined-234704.log`. These tests preceded the command-runner edit.

The pending hosted workflow bounds 12 host and sanitizer configure, build and
CTest commands plus the verbose Python discovery step.
The helper reports the last 4 KiB from each stream on a child exit error.
CTest's stderr summary previously hid its stdout assertion. The Windows
runner passed a real configure/build/CTest fixture and rejected CTest exit 8,
retaining both messages. A 33-byte stream failed a 32-byte cap. An exit-7
child with 5,000 bytes on each stream retained the last 4,096 bytes of both.
The six Bash blocks parsed. Removing the 13 prefixes reproduced the prior
candidate, including every firmware check. The new candidate is
`ci-234704.yml`, SHA-256
`3f7181a2d8af9b79e2044df15fd64c8aba05ba0fb0ce5495f336cac59f30edaf`.
See `build/p71-b/check-bounds-234704.py` and its log.

The bounded Python discovery command ran 357 tests with 77 skips on the
Windows checkout. Combined CTest ran the compiled fixture cases separately.
After the helper edit, 32/32 focused registration and verdict cases passed
through the bounded runner. The package regression suite passed 32/32.
Logs are `bounded-registration-234704.log` and `package-tests-234704.log`.
Local reference checks passed with 2,721 links. Fresh read-only reviews used
the current model for wrapper admission, Linux command bounds and the runner
change. The host recovery manifest still matches 12 working blobs, 11 index
blobs and zero blobs on either ref. The host checkpoint and remote execution
remain blocked on wrapper admission. Physical qualification remains pending.

### SDK installer bounds and synchronized package, December 4

The wrapper synchronized the runner changes at
`06a3db26fb73341cd8c333cea0f85338669de9fc` at 00:09:41 Prague time.
Its native receipt passed all 655 tests on the working tree based on
`d2eb98c`. Both refs contain the three runner checkpoint blobs. The twelve
retained host blobs still require wrapper admission. Their complete 43,006-byte
diff matches the saved patch. The working report passes the whitespace check.
The staged report has an extra blank line. See `build/p71-b/refs-001704.txt`.

Two fresh read-only reviews used the current model for recovery and Linux
workflow failure handling. The pinned install.sh invokes both the target
tool installer and the Python environment installer. The pending firmware
job now gives that command 900 seconds and gives the CMake/Ninja installer
240 seconds. Both have a 2 MiB cap per stream. The esptool constraint still
applies inside the stock target installer. The subsequent constraints
checksum runs before the pinned CMake and Ninja install.

On Windows x64, Git Bash parsed all six workflow blocks. The actual command
lines passed an offline installer fixture and rejected seven adverse cases.
Each installer was exercised with a nonzero exit, an oversized output stream
and a shortened timeout. A changed constraints file stopped the second
installer. The SDK parser at `fff9895c` confirmed the target, core features
and noninteractive tool option. The fixture used the repository process
runner and performed no downloads. See `build/p71-b/check-install-001704.py`
and its log. Candidate `ci-001704.yml` has SHA-256
`ea55cdc9efb061f9a179facc5985865063133452781c41ef8ed4762e82953e00`.

A fresh 174-file archive of `06a3db2`, SHA-256
`ce9da38ed974c00cecaadc44b58e90aca99b2b9472af75247b986081893683d0`,
passed both extracted and relocated portable consumers. The extracted ESP32-P4
link passed with 20 component units at SDK `fff9895c`, board gate closed and
Git identity unknown/unknown. The 799,216-byte BIN had SHA-256
`17a72a61d6a030d0dc1d705ca8bca677386b81a0be9c4bdb8d400a39a9224d45`.
The ELF had SHA-256
`b2dcec22d16d51e722acc7bee732c1a75c304f0d241562872626b3b8697ec00d`.
The exact package command and output are in `build/p71-b/package-run-001704.py`
and its log. Remote CI and physical qualification are **NOT RUN**.

### Variant sanitizer selection and package tool versions

Two fresh read-only reviews checked the twelve retained host paths and the
pending workflow on `06a3db2`. The two Clang jobs now include the registered
E, AI, AE, DP83822 and DP83825I cases. Their CTest selector retains all 77
previous cases and adds 377 variant cases. On Windows x64, the Release build
with GCC 15.1.0 and UBSan trap mode passed 454/454. Git Bash parsed all six job
command blocks. See `build/p71-b/variant-selection-004704.py` and its log.
The candidate is `ci-004704.yml`, SHA-256
`379c26cee8b3d6513fc1639ced98fb7aba76991ddaa310098144a03c39ebdcd3`.

The portable package checker queries the three executables it passes to
the builds in their isolated environment. The package tests passed 33/33,
including an empty compiler version with a diagnostic on stderr. Both consumers
ran from the 174-file archive of `06a3db2`. The receipt identifies CMake 4.0.1,
Ninja 1.12.1 and GCC 15.1.0 by executable path. See
`build/p71-b/package-tests-004704.log` and `package-consumers-004704.log`.
Wrapper admission of the twelve host paths remains blocked. Hosted Clang,
remote CI and physical qualification remain **NOT RUN**.

### Package verification at b9b2b56, 2026-12-04

The PC wrapper synchronized `b9b2b56722d1c5eb3aba94d5f8c5a3d98fc6f25f`
at 01:14:27 Prague time. All three package files from the previous request
matched their expected Git blobs in both refs. The wrapper native receipt
`20261204-011006-native-42260` records 655/655 on the pre-commit working tree
based on `06a3db2`, including the retained host changes.

On Windows x64, a fresh Git archive of `b9b2b56` contained 174 files and had
SHA-256 `29407ceab652ade859389533a2ff800bec5e0ad3c5ebd64ad0094a57c3f662f2`.
Both tests-OFF consumers built and ran with CMake 4.0.1, Ninja 1.12.1 and
GCC 15.1.0. The archive's basic ESP32-P4 example linked at the pinned SDK
`fff9895c82d744c7237be8847347bdd1b07c6643` with 20 component units, the
board gate closed and Git identity unknown/unknown. The 799,216-byte BIN
had SHA-256 `b3f0f95d44a8abc3d35b399804325ec7ed8b9578c5ddf90b4d6b30637fcb400b`.
The ELF had SHA-256
`e081ee287659904babe0b5cc98d59c6879e939ecc56c860899727159cd1e94e6`.
The exact command and output are in `build/p71-b/package-run-011704.py`
and `package-run-011704.log`.

Two independent read-only reviews checked the recovery gate and the Linux
workflow. At this revision, `build/p71-b/refs-011704.json` verifies all
twelve retained working blobs, eleven index blobs and zero matching blobs
in either ref. The wrapper still needs to admit the twelve paths before
workflow installation. Hosted CI and physical qualification are **NOT RUN**.

### Python discovery before a host build

On Windows x64, Python 3.12.10 and PyMuPDF 1.27.2.2 ran the documentation
job's bounded discovery command on a fresh copy of the proposed workflow
inputs based on `b9b2b56`. The copy had no build tree. Discovery ran 358
cases. It passed 281, including both original-PDF comparisons. Each of the
77 skips requires a compiled CLI fixture or the combined CTest inventory.
Their method or class selectors map to 11 registered CTest commands. All
11 passed in the earlier 1,066-case combined run. The script, discovery log
and per-method mapping are in `build/p71-b/check-docs-discovery-013204.py`,
`docs-discovery-013204.log` and `docs-discovery-013204.json`.

Fresh independent reviews checked the Python dependencies and the pinned
SDK's tool-selection order. At SDK `fff9895c`, normal activation prepends
the installed recommended CMake and Ninja paths. The Windows pipe-handle
case is platform-specific. Hosted Linux execution is pending.

### Documentation job limits and source registration, December 4

The offline candidate `ci-014703.yml` has SHA-256
`8e70f6ac73cbed0e3b43eeffbc20d2eae07d5d6503759475c2c9bc36d20e062b`.
The reference, ledger, version and Doxygen commands now have deadlines and
64 KiB per output stream. Doxygen keeps its 120-second per-invocation limit.
Its three invocations join the enclosing POSIX process group in supervised mode.

On Windows x64, the four bounded commands passed against the proposed inputs.
A single broken link produced a failing verdict and named the missing file.
A 2,500-link failure exceeded the configured cap and returned a short nonzero
diagnostic. The commands and output are in `build/p71-b/check-doc-bounds-014703.py`
and `doc-bounds-014703.log`.

The Ninja compile rules, build logs and object files in the retained combined
GCC Release, standalone consumer/example and three ESP32-P4 checkout builds
account for 81 distinct tracked C/C++ inputs. The C11 MMD executable and two
compiler dependency probes account for the remaining three. The C11 probe ran
against the pinned header, and the dependency scans passed at all three tick
rates. See `build/p71-b/check-sources-014703.py` and `source-coverage-014703.json`
for each source and its build. This inventory uses local build evidence.

Two fresh read-only reviewers inspected package and firmware identity and
host command bounds. The archive identity check reads the generated header.
The checkout image checks also inspect the commit in each application BIN.
The hosted push still requires a synchronized workflow revision.

### Recovery and Python discovery receipts at 5ef3f60

The wrapper synchronized the Doxygen change at
`5ef3f604cce018d51b9ba90f9c0a91bd1914c2cd` at 02:10:39 Prague on
December 4. Its Windows native receipt, `20261204-020628-native-94048`,
passed 655/655 on the pre-commit working tree based on `b9b2b56`.
At the synchronized revision the twelve working blobs still match the
retained host manifest. Eleven match the index and none match either ref.
`build/p71-b/refs-021704.json` records each comparison.

Fresh Windows discovery against the unbuilt proposed workflow inputs at
this base passed 281 methods, including both original-PDF comparisons.
The 77 fixture or inventory skips map to eleven passing CTest registrations
in the retained 1,066-case combined run. The two independent reviews
covered wrapper admission and hosted job commands. The discovery review
identified one extra platform-specific skip expected on Linux for the
Windows CPython child pipe handles.

To verify discovery from the hosted results, open the Python discovery step
in the documentation job and the combined CTest step in the GCC Release job
for the recorded push. Compare the skipped methods with the registrations
below. Record the observed counts and the URLs of both jobs. The two
original-PDF comparison methods must each report `ok`. Linux also skips
`test_closure_with_retained_pipe_setup_frame`, which uses CPython's Windows
child pipe handles.

| Python class or method in the unbuilt checkout | Skipped methods | Combined CTest registration |
| --- | ---: | --- |
| `CliCoverageTests.test_configured_ctest_registrations` | 1 | `cli_matrix_registrations` |
| `RunnerTests` | 3 | `cli_hil_runner` |
| `SerialTests.test_compiled_producer_through_serial_owner` | 1 | `cli_hil_serial` |
| `CompiledCampaignTests` | 22 | `cli_hil_campaign` |
| `CompiledFeatureTests` | 14 | `cli_hil_features` |
| `Dp83822And25Tests` | 11 | `cli_hil_features_p22_p25` |
| `Dp83826GradeTests` | 3 | `cli_hil_features_p26_grades` |
| `CompiledSoakTests` | 9 | `cli_hil_soak` |
| `Interruptions` and `InterruptionMatrix.test_campaign_boundaries` | 11 | `cli_hil_interruptions` |
| `InterruptionMatrix.test_controls_boundaries` | 1 | `cli_hil_interruptions_controls` |
| `InterruptionMatrix.test_diagnostics_boundaries` | 1 | `cli_hil_interruptions_diagnostics` |

On December 4 the Windows discovery run passed 281 of 358 methods without
a build. A focused run with the compiled host fixture and CTest inventory
from `C:/esp/build/dp8382x-loop/p71b234704/out` produced an individual
`ok` for each of the 77 methods above. The check used each registration's
Python command, selectors, working directory and timeout, with verbose
output. The local case list and logs are under `build/p71-b` as
`compiled-discovery-024704.json` and `compiled-discovery-024704-*.log`.
The earlier receipt comparison rejected six adverse logs.

The package job's portable checks also passed on Windows for the synchronized
commit `5ef3f604cce018d51b9ba90f9c0a91bd1914c2cd`. The archive matched
174 files and their parent directories. Its SHA-256 was
`7423132718d42b3e8ceb98f51d3150cc4cd535ab62bc5769d0c986b4659f4e89`.
Both the extracted application and relocated installed consumer built and
ran with GCC 15.1.0, CMake 4.0.1 and Ninja 1.12.1. The output is in
`build/p71-b/package-5ef3f60-024704.log`.

```sh
git archive --format=tar.gz -o build/p71-b/package-5ef3f60-024704.tar.gz 5ef3f604cce018d51b9ba90f9c0a91bd1914c2cd
python -B tools/check_package.py build/p71-b/package-5ef3f60-024704.tar.gz --consumers --work-dir C:/esp/build/dp8382x-loop
```

The same 174-file archive also passed the extracted ESP32-P4 SDK link on
Windows x64. The checker used the exported `scripts/idf.cmd` and ESP-IDF
`fff9895c82d744c7237be8847347bdd1b07c6643`. It verified 20 component units,
the closed board gate and archive Git identity `unknown / unknown`. The
application BIN was 799216 bytes. Its SHA-256 was
`38f4b352936929324bc23c91af4a82b1ab9a3530c666b26a417c5136423b5274`. The ELF SHA-256 was
`1b498029bb832112ca0476aba1eaa50903f61ebb2080df4e615bba7101e6f084`.
The command below used the installed SDK's pinned Win64 clangd archive.
See `build/p71-b/package-sdk-5ef3f60-034704.log`.

```powershell
$clangd = (Get-ChildItem C:/esp/v6.1/tools/dist/clangd-esp-21.1.3_20260408-*.tar.xz).FullName
python -B tools/check_package.py build/p71-b/package-5ef3f60-024704.tar.gz --sdk --windows-clangd-archive $clangd --work-dir C:/esp/build/dp8382x-loop
```

Hosted Linux results remain pending.

### Compiled Python results in the hosted GCC job

The earlier workflow printed CTest registration summaries on success. A
Python registration could also succeed after skipping fixture methods. The
GCC job now runs the registrations labelled `compiled_python` with verbose
CTest output. Each Python method appears beside its registration number.
CTest rejects unittest's skipped or zero-case summary for these
registrations. Unbuilt discovery still reports its expected skips.

On Windows x64 with GCC 15.1.0, CMake/CTest 4.0.1 and Python 3.12.10, the
two commands in the [test guide](../../../test/README.md#hosted-ci) selected
disjoint sets covering the complete 1,066-case inventory. All eleven labelled
suites passed, including individual `ok` results for the 77 methods listed
above. The complementary selection passed 1,055/1,055. Three isolated CTest
cases exercised the generated failure rules. Removing the fixture argument
skipped three methods, removing the inventory arguments skipped one, and an
empty suite ran zero. CTest exited 8 in all three cases.

The build directory was `C:/esp/build/dp8382x-loop/p71b031704/out`. The
configure and build commands are in `build/p71-b/combined-031704.py`.
The labelled and complementary outputs are `compiled-python-031704.log` and
`compiled-complement-031704.log` in the same repository build directory
as the script. The three `compiled-negative-031704-*.log` files contain
the individual failures. Unittest printed progress between three method
names and their final `ok`. The first receipt parser expected one line and
rejected the successful CTest log. The corrected per-registration check
in `compiled-methods-031704.py` verified the captured output and rejected
a copy with a method's final `ok` removed. YAML parsing and Bash syntax checks passed for
the changed job. The workflow candidate is `ci-031704.yml`, SHA-256
`6bd4e6bf6f3eb875adbe658631eae1b3363ea099471c906340098019a3925df7`.

Two fresh read-only reviews covered host admission and the compiled Python
verdict. The wrapper verified both refs at `5ef3f60` at 03:03:46 Prague.
All twelve working blobs still match the retained host manifest and neither
branch contains them. Hosted execution awaits that checkpoint.

### Python method verdicts in both CI jobs

The documentation job now checks the identities and reasons of discovery
skips against the fixture and inventory methods owned by the GCC job.
Both original-PDF comparisons must pass. The GCC job checks its bounded
verbose CTest output for each required method and a terminal pass from
the same registration. The two jobs resolve fixture-dependent classes from
the tested checkout. The [test guide](../../../test/README.md#hosted-ci)
includes the commands.

On Windows x64, CPython 3.12.10 and PyMuPDF 1.27.2.2, discovery in an
unbuilt copy of the proposed workflow inputs ran 361 tests. It passed
284, including both PDF methods, and accounted for 77 fixture or inventory
skips. The first run exposed a missing repository-root import path. The
corrected command and full result are in `build/p71-b/discovery-final-040204.log`.
The compiled checker verified 77 individual passes across all 11 registrations
in the existing Windows CTest 4.0.1 log. Replaying the same output through
the workflow pipeline preserved a producer failure with exit 23.
See `build/p71-b/compiled-replay-040204.log`.

Three regression tests cover a substituted skip, a changed
skip reason, missing PDF evidence and missing, misplaced, incomplete or skipped
compiled results. Two independent reviews established the two original false
passes and two more read-only reviews examined the selectors and the compiled
parser. The compiled review found that CTest can report zero failures for a
skipped registration. The checker now requires its terminal `Passed` line.

The workflow candidate `ci-040204.yml` has SHA-256
`cae30b8ee2be3f9c2f08a410b71762731c456dc0e0c6fd42d936c9d86aa6706a`.
The PC wrapper last verified both refs at `5ef3f60` at 03:56 Prague. The
retained host inputs still require wrapper recovery. Hosted Linux CI and
physical qualification remain pending.

### Bounded creation of CI package inputs

The PC wrapper synchronized the Python verdict checkpoint at
`85dc51abc0c32d78eac57a7abbbf369558f6bf72` at 04:24 Prague on December 4.
Its precommit Windows native receipt covers 655 passing tests on the working
tree based on `5ef3f60`. A fresh read-only review matched all 12 retained
host files and the 43,006-byte patch to the recovery manifest. The working
report has blob `053a03a0ca8e772994b1f00483d8253185a59988`. Eleven files
match the index. Neither synchronized ref includes the retained host changes.

A second read-only review found that both CI package producers wrote
directly to disk before checking the size. In candidate `ci-043204.yml`
both use the bounded process runner to capture Git's binary stdout. On
Windows x64 with Git Bash, the captured archive of `85dc51a` matched Git's
direct output byte for byte. It contained 174 exported files, 974,450
compressed bytes, and had SHA-256
`cdd94cf77eb0280a4d36ccadc6fa4e2f7e8bad807b9421ea7b4031247745b2ed`.
The extracted and relocated consumers both built and ran with CMake 4.0.1,
Ninja 1.12.1 and GCC 15.1.0. With a 4 KiB test cap or a missing Git tree,
the runner exited 1 and the redirected file contained zero bytes.

All six workflow shell blocks passed Bash syntax checking. The candidate
SHA-256 is `e5453e37b22dd49687cd1631475d7b141613f3705bc10929e88faa775b780c58`.
The archive and consumer receipt is `build/p71-b/archive-043204/receipt.log`.
Hosted CI and physical qualification remain pending.

### Workflow setup bounds and retained checkpoint

The wrapper rejected the December 4 recovery request at 05:04:39 Prague,
identifying `CHANGELOG.md` as changed outside that run. All 12 working files
still match the original manifest. Eleven also match the index. Neither
`main` nor `origin/main` at `85dc51abc0c32d78eac57a7abbbf369558f6bf72`
contains any of the 12 expected blobs. The working patch is 43,006 bytes with
SHA-256 `711b647fc511b5c03244841090737257c4caf5b04d95c672cfcf010c40e0db4b`.
Recovery requires the wrapper to admit the retained paths and stage the working
copy of this report from the manifest.

Two independent source reviews examined the host and documentation jobs and
the SDK and package jobs. The revised candidate bounds the offline wheel
installation, Doxygen extraction and tracked SDK diff. All six Bash blocks
passed syntax checking. On Windows x64, the tracked diff passed on the pinned
SDK with a per-command safe-directory setting and rejected the dirty project
checkout. CPython 3.12.10 installed its bundled pip wheel in a private virtual
environment using the explicit environment interpreter and rejected a missing
wheel. Tar reproduced the archived test file and rejected a malformed archive.
The wheel and tar checks use local fixtures. The pinned Linux downloads and
their version checks still need the hosted run.

The command probes and output are in `build/p71-b/qualification-051704.py`
and `build/p71-b/qualification-051704.log`. Candidate `ci-051704.yml` has
SHA-256 `50d22538147032246240ee81015dd31e8c2a525dce71b910fa836703aa4264a1`.

### Compiled Python teardown and P4 compiler identity

Replaying the verbose CTest log with the interruption suite's final count and
verdict removed reproduced a false pass. The checker now requires one plain
unittest success after a count that matches every completed method in its own
registration. The captured Windows run passed for 77 fixture-dependent
methods across 11 registrations. Focused tests also rejected mismatched,
reordered, missing and duplicate summaries.

The P4 workflow candidate checks the active compiler target and distribution
after SDK activation. The installed v6.1 compiler reported `riscv32-esp-elf`
and `crosstool-NG esp-15.2.0_20251204` with GCC 15.2.0. Both candidate commands
passed on Windows using Git Bash. Wrong-target and wrong-distribution
expectations failed. All six Bash blocks parsed.

The 174-file archive of `85dc51abc0c32d78eac57a7abbbf369558f6bf72`
linked the extracted P4 basic application with its board gate closed at SDK
`fff9895c82d744c7237be8847347bdd1b07c6643`. The checker verified all 20
component units and a 799216-byte BIN. BIN SHA-256 was
`06a7983b735e5485297d39ccca004264d21c6a0c56eb5228d78ce0daaf917bae` and ELF
SHA-256 was `e130b00cf7d90a3dca62555aa833998e6e54e44f19d4603dadd76de50ba78e8e`.
The first activation could not execute clangd from the default temporary
directory. Setting the caller's TMPDIR to the repository build directory
allowed the verified offline archive to supply it. The receipt is
`build/p71-b/package-sdk-85dc51a-053204-retry.log`.

### Standalone consumer verdicts and package checks

The wrapper synchronized the compiled unittest verdict change at
`78061586f04de04deca8c12e3ee81b147e7e1ed0` on December 4 at 05:56:18
Prague time. Its Windows Release receipt recorded 655/655 on the working
inputs based on `85dc51a`. The twelve retained host paths still require
wrapper admission. Eleven expected blobs are staged and the working report
holds the twelfth. Both branch refs contain zero of the twelve expected blobs.

A fresh independent review found that CTest could succeed with one standalone
link consumer missing. On Windows, CTest 4.0.1 also returned success for the
whole suite with the cable consumer disabled, or skipped by its exit-code
property. Selecting that case alone still returned success for the skip.
The GCC and sanitizer workflow commands now use the same local checker to run
the complete standalone suite and check its named results in a fresh JUnit
report. CTest has 1,200 seconds and 2 MiB per output stream. The report reader
accepts up to 1 MiB. Both link consumers and the two-instance application
passed. Each of the three changed registrations failed the checker as expected.
See `build/p71-b/standalone-verdict-060204/receipt.log` for the commands.

The Git archive of `7806158` matched all 174 files. With Windows x64, CMake
4.0.1, Ninja 1.12.1 and GCC 15.1.0, both the extracted portable application
and relocated installed consumer passed. The same archive linked the extracted
ESP32-P4 basic example at ESP-IDF v6.1
`fff9895c82d744c7237be8847347bdd1b07c6643` with 20 component units,
the board gate closed and firmware Git identity `unknown / unknown`. The
799216-byte BIN had SHA-256
`71a62736e395b51457612ddec568637f2e242a836f8321e8925ec16d64d6fead`.
Its ELF had SHA-256
`07c6f3a78038f47661410fd0ab130b61f4416d5f00634fe16e942256c4cf7e5a`.
The archive and both receipts are in `build/p71-b/archive-060204`.
Hosted CI and physical operation remain **NOT RUN**.

## Recovery and workflow integration

On 2026-12-04 the scheduled task was paused with no executing Codex process
or runner lease. The original host commit request, the retry, the recorded
recovery diff and the index named the same 12 paths. All working blob IDs
matched the recovery record. Only the staged report was older than its
working copy. The fresh binary diff matched the recorded recovery patch
byte for byte at SHA-256
`711b647fc511b5c03244841090737257c4caf5b04d95c672cfcf010c40e0db4b`.
The lead staged the corrected report, committed the 12 files and verified
`main` and `origin/main` at `c7db5bae06e1d143bae6d540fec120b67b4905b4`.
Both refs matched all 12 recorded blobs. The scheduler's index protection
was kept in place.

Two independent read-only reviews covered the recovery and the workflow
respectively. The workflow parsed, its Bash blocks passed syntax checks, and
the pinned action commits resolved to releases. Eight focused verdict tests
passed. The integrated workflow file SHA-256 is
`3542d24bc6217549333bfe334d38ef6cf51b2e50c24be7b32b8e7063c268e270`.
The earlier Windows receipt recorded 655/655 CTests on the retained host
inputs. Two new local build attempts stopped in the SDK dependency scan at
its 15-second per-process limit. The current workflow records its own host
and SDK verification separately.

## First hosted run findings

The first push run for `23c567bd327a02992e7562a8485fd9cdf857b53b` exposed
nonportable size-type names and signed integer promotions in the register-word
construction. The size types are now explicit and unsigned shifts are done at
the intended width before narrowing to the wire word. The test warnings remain
enabled. [First hosted run](https://github.com/janhavelka/DP8382x/actions/runs/47335699744)

The P4 job also found a changed response at Espressif's rolling v6.1 Python
constraints URL. It expected SHA-256
`192e8c82a7890164a4e8fe6fafe8423a47f6042c84b5f6a500a003640ae4d32b`
and the 2026-12-04 download measured
`32fd032374e9a926fbfc633962b021f46f4702ce1aea860e94953e2879328f65`.
CI now copies the original 16,253-byte constraints file from the 2026-11-13
side-by-side installation cache. Its metadata names Espressif release/v6.1
at `baf4889fa2488afeff5210a53e16e7e3277b8b10`. This input stays under
`.github/ci/`, outside source archives. The workflow verifies its original
digest before and after the pinned SDK installer uses it. An installer refresh
resolves the exact constraints base URL to that local snapshot. [Espressif constraints endpoint](https://dl.espressif.com/dl/esp-idf/espidf.constraints.v6.1.txt)

Doxygen 1.17.0 generated links to the missing destructor member-index anchor
`functions_~.html#index_~` on hosted Linux. The documentation job now uses
the pinned 1.13.2 release already exercised locally. The strict generated-link
check and both negative fixtures remain enabled.

## Second hosted run findings

At `f86861178cd19195aab7bad552c58710f01180a1`, Clang 18 ASan/UBSan
passed 454/454 selected tests and three standalone consumer cases. The
package job and documentation job passed. The local Windows UBSan build
also passed 77 focused tests after the portability changes.

GCC 13 diagnosed a known short destination in the event formatting test.
The formatter now builds the line in a fixed temporary buffer and copies the
fitting prefix, preserving both the null-terminated short output and the
truncation result. Clang 18 TSan's static runtime defined global allocation
functions that collided with the test executable's own allocation counter.
The TSan job links the same instrumentation through Clang's shared runtime
so the allocation test remains registered. [Second hosted run](https://github.com/janhavelka/DP8382x/actions/runs/47337060284)

The second P4 job passed all three checkout links and the extracted package
link at the pinned SDK. It verified the snapshotted constraints before and
after installation and uploaded all six checkout image files.

## Third hosted run findings

At `c6d1dad4c3bf42779b838d13916a3a23e7dc129a`, the TSan job linked and
passed. GCC 13 rejected an untyped empty initializer for a `PinSettings`
reference in the DP83825I admission test. The test now passes an explicitly
default-constructed `PinSettings` and retains its exact expected rejection
and no-bus checks. The GCC build still fails on any compile error and lets
Ninja finish reporting failures from independent targets. [Third hosted run](https://github.com/janhavelka/DP8382x/actions/runs/47337739312)

## Phase (d) final verification

All six required jobs passed on 2026-12-04 in attempt 1 of the push run
for `9dbea9972dc41058bcfbad81177cd6cb1544c27b`. That commit owns the tested
workflow and source. The later evidence commit records the result. The
workflow uses Ubuntu 24.04 with the pinned actions and Python 3.12.10.
[Hosted run](https://github.com/janhavelka/DP8382x/actions/runs/47338367682)

| Hosted job | Terminal result |
| --- | --- |
| GCC Release and pinned SDK host | **PASS.** GCC 13.3.0, CMake 3.31.6 and Ninja 1.13.2. Passed 1,055 ordinary CTests, 11 compiled Python registrations covering 77 required methods, and both separate tests-OFF consumer registrations. [Job](https://github.com/janhavelka/DP8382x/actions/runs/47338367682/job/145059472516) |
| Clang ASan/UBSan | **PASS.** Clang 18.1.3 passed all 454 selected registrations and all three standalone consumer cases. [Job](https://github.com/janhavelka/DP8382x/actions/runs/47338367682/job/145059472499) |
| Clang TSan | **PASS.** Clang 18.1.3 passed the same 454 registrations, including the allocation test, and all three standalone consumer cases. [Job](https://github.com/janhavelka/DP8382x/actions/runs/47338367682/job/145059472416) |
| Documentation and Python | **PASS.** Reference and ledger checks, version drift, both PDF table comparisons with PyMuPDF 1.27.2.2, 292 Python passes and 78 expected discovery skips. Doxygen 1.13.2 checked 326 pages and rejected both negative fixtures. [Job](https://github.com/janhavelka/DP8382x/actions/runs/47338367682/job/145059472542) |
| Extracted and relocated consumers | **PASS.** Exact 174-file archive, extracted portable application and relocated `find_package` consumer. Archive SHA-256 `5660a478623ff6c7cd579a20b3c96b7ea567a7c72ffd6c30826c0a0df5096fb0`. [Job](https://github.com/janhavelka/DP8382x/actions/runs/47338367682/job/145059472641) |
| ESP32-P4 firmware and package link | **PASS.** ESP-IDF v6.1 at `fff9895c82d744c7237be8847347bdd1b07c6643`, CMake 4.0.3, Ninja 1.12.1 and RISC-V GCC 15.2.0. Linked the ordinary Ethernet, raw owner and adapter fixture with the exact clean Git identity. Both example board gates stayed closed. The extracted archive linked with 20 component units and `unknown` / `unknown` Git identity. [Job](https://github.com/janhavelka/DP8382x/actions/runs/47338367682/job/145059472016) |

The downloaded firmware ZIP contained exactly three BIN/ELF pairs. All six
SHA-256 values matched the job log. Each BIN carried the exact Git identity,
the expected P4 chip and project name, the SHA-256 of its paired ELF, and a
valid image digest. The 11,938,746-byte ZIP's SHA-256 was
`dbd37221b9b890dc8d669150d59b7d0870a133d70e7f2958c851ff85e75617a4`, matching
GitHub's artifact metadata. The separate extracted P4 build produced a
799,232-byte BIN with SHA-256
`827c67cbe6fdffd02953c9ed39773caefc18b6b4cfe87896738bad80772ff4fd` and ELF
SHA-256 `5eaf6ca28f3bc7e0bceccbc99277425df7629345f4fbc74a76d504d3f7a05085`.
[Firmware artifact](https://github.com/janhavelka/DP8382x/actions/runs/47338367682/artifacts/15843706151)

| Checkout image | BIN SHA-256 | ELF SHA-256 |
| --- | --- | --- |
| `dp8382x_p4_ethernet` | `3fbe179e83887e65b52e5a12f570913d75d71ad7a67d59787e3a1782147b7509` | `aa8ea0bbef1351fdef2ad946dcdbaa05ace50017cff69541783f693950963046` |
| `dp8382x_p4_owner` | `54c8e2788f7c52ad7d70db66302238ff38152ff60d5e9fc009b03b3a2a4aa607` | `f7bda442154e967a5d4240cccd958c5ab72947d679b7c0f71e02f56942a941e4` |
| `dp8382x_adapter_link` | `2f83133abfad96d588a108becb834d6db79f6079e1f7bb452d66fb4f96fdf7f4` | `de802f4d1f66d12504bc2f524abcdef714f95ae35c3816abf9a0bef349362811` |

Local checks also passed reference/link, ledger, generated version, Doxygen,
the Windows UBSan selections and both Windows portable package consumers.
The fresh Windows archive SDK attempt on the tested commit stopped at its
45-second activation limit. The hosted SDK and artifact results above own the
exact-revision link evidence. Physical qualification is **NOT RUN**.
