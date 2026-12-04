# Prompt 71 — Dedicated CI checkpoint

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
