# Verification

Use the development checkout for the tests and tools below. Record the tested
commit, toolchain, command, and result. Keep host tests, package consumers,
ESP32-P4 and ESP32-S31 firmware links, hosted CI, and physical measurements as separate results.
See [qualification status](../docs/qualification.md) and the
[hardware validation guide](../docs/hardware-validation.md).

## Local host and consumer commands

Use CMake and CTest 3.26 or newer, Ninja, a C++17 compiler, and Python 3.10 or
newer. Run from the repository root in separate build directories.

```sh
cmake -S . -B build/host-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug -DDP8382X_BUILD_TESTS=ON
cmake --build build/host-debug
ctest --test-dir build/host-debug --output-on-failure --no-tests=error
cmake -S . -B build/host -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=ON
cmake --build build/host
ctest --test-dir build/host --output-on-failure --no-tests=error
cmake -S test/consumer -B build/consumer -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=OFF -DDP8382X_BUILD_PINNED_IDF_TESTS=OFF -DCMAKE_DISABLE_FIND_PACKAGE_Python3=TRUE
cmake --build build/consumer
ctest --test-dir build/consumer --output-on-failure --no-tests=error
```

Assertions stay active in Release. The tests-OFF consumer exercises direct and
indirect MDIO against the production portable library. For stricter CTest
result validation, use `python -B test/check_ci_consumers.py test/consumer build/consumer`
after the build. The same checker accepts `examples/portable/basic` and its build
path for the [standalone two-instance example](../examples/portable/basic/README.md).
Test an exact source export and a relocated install through the
[package checker](../docs/packaging.md#source-archive-and-version).

## Host verification

Use the [feature matrix](../docs/feature-coverage.md) to find the test and physical
case for a procedure. CTest registrations live in the [root CMake file](../CMakeLists.txt),
[CLI test build](cli/CMakeLists.txt), and [pinned host build](esp_idf/CMakeLists.txt).
Use `ctest --test-dir build/host -N` to list the configured tests.

| Area | Useful CTest selections or setup |
| --- | --- |
| Transport and evidence | `^(transport|mmd|access|operation|reset|identity|verify|link|health)_` covers whole batches, deadline and reset admission, retained partial effects, and no-I/O snapshots. |
| Exact-part features | `^(e|ai|ae|p22|p25)_` selects the later-grade suites in the portable build. The feature matrix also identifies the original DP83826I procedures and shared tests. |
| CLI, runner, and owner | `^(cli|owner|frame)_` covers compiled line processing, simulated transcripts, runner replay and failures, and finite frame handoff. See the [CLI fixture](cli/README.md) and [offline runner examples](../docs/hil-runner.md#offline-fixture-and-replay). |
| ESP-IDF framework behavior | Follow the [pinned host guide](esp_idf/host/README.md) to run the real SDK driver and glue, the adapter, and the example code with instrumented host interfaces. |
| Native firmware links | Build the [examples](../examples/esp_idf/README.md) and the [RMII fixtures](esp_idf/adapter_link/README.md) for P4 and S31 with the board gates closed. Run both manifest checks in fresh directories. |

For example, run `ctest --test-dir build/host -R '^cli_' --output-on-failure --no-tests=error`.
The simulated CLI does not need a serial device. For hardware, use the
[fixture admission rules](../docs/hardware-validation.md#common-fixture-and-owner-admission).

## Local source documentation

With Doxygen 1.13.2 on PATH, run the strict checker and the checker tests.
The checker validates generated public API pages, member anchors and local
links, and expects all five negative source fixtures to be rejected.

```sh
python -B tools/check_doxygen.py
python -B -m unittest discover -s test -p test_check_doxygen.py -v
```

The checker uses temporary output. To inspect the API locally, run
`doxygen Doxyfile` and open `build/doxygen/html/index.html`.

## Current workspace

Run the reference, register ledger, version and Python checks from the repository
root. Use PyMuPDF 1.27.2.2 for the original PDF table tests, as pinned in the
[workflow](../.github/workflows/ci.yml).

```sh
python -B tools/verify_references.py
python -B tools/verify_ledger.py
python -B scripts/generate_version.py check
python -B test/check_ci_python.py
git diff --check
```

The reference checker validates archived file and extracted text hashes, PDF and
ZIP structure, and local Markdown file links. The ledger checker validates
[part-specific register data](../docs/registers/README.md), masks, aliases, reset
knowledge, citations and procedure ownership. Python discovery checks the
expected passing cases and documented skips for compiled fixtures and platform
constraints. Run discovery in an unbuilt checkout to check that contract.
When changing version metadata, follow the [version workflow](../scripts/README.md).

## Hosted CI

The [workflow](../.github/workflows/ci.yml) runs on branch pushes, pull requests
and manual dispatch. The seven jobs use Ubuntu 24.04.

| Job | Evidence |
| --- | --- |
| GCC 13 Release | Portable and variant suites, compiled CLI and Python suites, pinned SDK host tests, the C11 SDK register probe, and the separate tests-OFF link consumers. |
| Clang 18 ASan/UBSan | Selected operations and application tests, variant suites, concurrent frame and console tests, both link consumers, and the standalone two-instance example. Leak detection is enabled. |
| Clang 18 TSan | The same selected tests and applications under the thread sanitizer. |
| Documentation | Reference and ledger checks, original DP83822 and DP83825I PDF tables, generated version drift, Python discovery, and strict Doxygen. |
| Package | The archive for the tested commit, the extracted portable application, and the relocated installed consumer. |
| ESP32-P4 firmware | Pinned ESP-IDF v6.1.1 and RISC-V GCC 15.2.0 build the board-disabled basic and owner examples, the default DP83826E fixture, four RMII fixtures, the extracted basic example and the copied component project. |
| ESP32-S31 firmware | The same pinned SDK and compiler link both board-disabled examples, the default DP83826E fixture, four RMII fixtures, the extracted basic example and the copied component project. |

Each firmware job installs tools for its target only. The component manager
must accept the original manifest and reject a copy missing that target.
Both jobs link DP83826I, DP83825I, DP83822I and DP83822IF in separate build
directories with their own SDKCONFIG. Check the effective target, USB Serial/JTAG
with no secondary console, P4 minimum revision 3.0, part, chip name and ID
(P4 18, S31 32), checksum, digest, ELF and source identity.

To reproduce the GCC job's CTest separation, configure and build with both
`DP8382X_BUILD_TESTS=ON` and `DP8382X_BUILD_PINNED_IDF_TESTS=ON`. Use the
[pinned host guide](esp_idf/host/README.md) for the SDK path. In Bash:

```bash
set -eo pipefail
python tools/package_process.py --timeout 1200 ctest --test-dir build/host-ci -j 2 -LE '^compiled_python$' --output-on-failure --no-tests=error
python tools/package_process.py --timeout 1200 ctest --test-dir build/host-ci -j 2 -L '^compiled_python$' --verbose --no-tests=error | tee build/compiled-python.log
python tools/package_process.py --timeout 30 --output-limit 65536 python -B test/check_ci_python.py --compiled-log build/compiled-python.log
```

The compiled-log checker requires each registered fixture-dependent method to
emit a passing verdict and verifies the final unittest count. The workflow
records the full commands, tool versions, timeouts and output limits.

### Windows offline fixture checks

For a timing investigation, use a console interpreter and run the compiled
selection above with `-j 1` and no concurrent builds. Save its complete UTF-8
log separately from ordinary CTest output. Keep fresh artifact directories,
the fixture hash, platform and tool versions, exit status and timestamps for
each attempt. On Windows nine of the ten simulation suites use `RUN_SERIAL`.
Changing to the CI setting of `-j 2` still respects that property.

The [December 25 and 26 audit](../docs/qualification.md#verification-records)
recorded intermittent failures. On December 27 the ten simulated suites
passed together on the `bd0015b` Release fixture with Windows 11 build 26300,
GCC 15.1, MinGW Makefiles and CPython 3.11.7. This covered serial deadlines
and transcript prefixes, short and late apply, short restore, DP83822H
EEE, LPI and wake pattern, cable diagnostics, stalled close and all three
interruption suites. The earlier cause remains unresolved. The two suites
without a December 26 verdict still have no result for that run.

If a failure recurs, retain the first differing command, expected and actual
verdict or transcript prefix and the time of each available event. Distinguish
the simulated device response, worker dispatch and return, evidence publication,
close and the outer process timeout. Preserve the primary and cleanup results.

### Hosted results

For a synchronized `main` checkpoint, look up the push run by exact commit.
Use its run ID and attempt for the job listing.

```sh
repo=janhavelka/DP8382x
sha=$(git rev-parse HEAD)
gh run list --repo "$repo" --workflow ci.yml --branch main --event push --commit "$sha" --json databaseId,attempt,event,headBranch,headSha,status,conclusion,url
gh run view "$run_id" --repo "$repo" --attempt "$attempt" --json databaseId,attempt,event,headBranch,headSha,status,conclusion,jobs,url
```

Require all seven jobs to complete successfully and record their run and job URLs.
If only failed jobs were rerun, use the producing attempt and job ID for each
successful job. Each firmware job retains checkout BIN/ELF pairs for five
days, seven pairs per target. Download
`esp32p4-images-$sha-attempt-$firmware_attempt` and
`esp32s31-images-$sha-attempt-$firmware_attempt` from their producing attempts.
The four common fixtures have a part suffix. Compare every file's SHA-256 with
the producing job's log. Each firmware job logs the extracted and
[copied component](../docs/packaging.md#copying-the-native-component) images separately.
