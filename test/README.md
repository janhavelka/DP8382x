# Verification

## Hosted CI

The CI workflow runs on pushes to every branch, pull requests and manual dispatch.
The two Clang configurations run independently. The six required jobs use Ubuntu 24.04.
For historical job results and the exact tested commit, see the
[CI checkpoint record](../docs/reports/implementation/71-ci-checkpoint.md#phase-d-final-verification).
Use the [hardware validation guide](../docs/hardware-validation.md) for
board bring-up and instrumented measurements.

| Job | Evidence |
| --- | --- |
| GCC 13 Release | Portable and variant suites, compiled CLI, pinned SDK host tests, the C11 register encoding probe and both separate tests-OFF link consumers. |
| Clang 18, address and undefined behavior | The e_, ai_, ae_, p22_ and p25_ CTest groups, selected driver and owner tests, concurrent frame reception and console output, both link consumers and the two-instance application. Leak detection is enabled. |
| Clang 18, thread | The same tests and applications with the thread sanitizer. |
| Documentation | Reference and ledger checks, original DP83822 and DP83825I PDF tables with PyMuPDF 1.27.2.2, version drift, Python discovery and Doxygen 1.13.2 with its negative fixtures. |
| Package | A Git archive of the tested commit, the extracted portable application and the relocated installed consumer. The checker records the actual compiler, CMake and Ninja paths and versions. |
| ESP32-P4 firmware | ESP-IDF v6.1 with the esp-15.2.0_20251204 RISC-V toolchain, CMake 4.0.3 and Ninja 1.12.1 builds the basic and owner examples with their board gates closed, the adapter-link fixture, and a separate basic example from the export. |

The GCC job checks each fixture-dependent Python method against its named
CTest registration. Each registration must pass and emit a terminal `ok`
for every required method. Its final unittest count must match all completed
methods in that registration and its final verdict must be `OK`.
Unbuilt discovery inventories each unittest method declared in the repository's
top-level test modules. It checks every required pass and the method and reason
for each expected fixture or platform skip.
The Linux run also skips the CPython Windows pipe-handle case. Use the same
source revision for both jobs. Run discovery in an unbuilt checkout with
the pinned PDF parser installed.

```sh
python tools/package_process.py --timeout 600 python -B test/check_ci_python.py
```

With a combined Release build, run the two CTest selections from the GCC job.
The checker reads the verbose log after CTest succeeds.

```bash
set -eo pipefail
python tools/package_process.py --timeout 1200 ctest --test-dir build/host -j 2 -LE '^compiled_python$' --output-on-failure --no-tests=error
python tools/package_process.py --timeout 1200 ctest --test-dir build/host -j 2 -L '^compiled_python$' --verbose --no-tests=error | tee build/compiled-python.log
python tools/package_process.py --timeout 30 --output-limit 65536 python -B test/check_ci_python.py --compiled-log build/compiled-python.log
```

The package and firmware jobs give Git 60 seconds and 8 MiB per output
stream to create the source archive. To reproduce the export in Bash, use
an existing build directory and check the command's exit before consuming it.

```bash
set -e
python tools/package_process.py --timeout 60 --output-limit 8388608 git archive --format=tar.gz HEAD > build/DP8382x.tar.gz
python tools/check_package.py build/DP8382x.tar.gz
```

The GCC and sanitizer jobs also check the CTest results from each separate
tests-OFF build. Run `python -B test/check_ci_consumers.py test/consumer build/consumer`
after building the link consumers. For the two-instance example, pass
`examples/portable/basic` and its build directory. The checker runs the whole
standalone suite and reads a fresh JUnit report. Each registered case must
execute successfully, including both named link consumers or the named
two-instance application for the selected project.

The host and sanitizer jobs allow 360 seconds per configure, 720 seconds per
build and 1,200 seconds per CTest invocation. Python discovery has 600 seconds.
Each command accepts up to 2 MiB per output stream. A failing CTest keeps up to
4 KiB each from its assertion output and error summary.
The reference and ledger checks each have 120 seconds, the version check has
30 seconds and the full Doxygen check has 480 seconds. Each accepts 64 KiB
per output stream. The supervised Doxygen process group covers five source fixtures.
Python discovery also checks missing pages, anchors and assets, private and vendor
exposure, generator failure, timeout and cleanup in an isolated output directory.
Installing the verified PDF wheel and unpacking the verified Doxygen archive
each have 120 seconds. Before the P4 tool installation, Git has 30 seconds to
check the SDK and its tracked submodules for local changes. Each of these three
commands accepts up to 64 KiB per output stream.

The pinned P4 SDK installer has 900 seconds. Installing CMake and Ninja has
240 seconds. Each installer accepts up to 2 MiB per output stream.
The checkout firmware builds have 720 seconds and 2 MiB per output stream.
Image inspection with esptool and readelf has 30 seconds and 64 KiB per stream.
The verifier returns stdout for the image checks and reports failures on stderr.

Use the synchronized commit to find its push run on main. Require a completed, successful run. Record its ID,
attempt, URL, full SHA and six completed successful jobs. The sanitizer
matrix has two job IDs. Record each job's URL and compiler or tool version.
If only failed jobs were rerun, use the successful producing attempt for each
job's latest execution and keep its job ID. A pending, canceled, skipped or missing job leaves
the checkpoint open.

```sh
repo=janhavelka/DP8382x
gh run list --repo "$repo" --workflow ci.yml --branch main --event push --commit "$sha" --json databaseId,attempt,event,headBranch,headSha,status,conclusion,url
gh run view "$run_id" --repo "$repo" --attempt "$attempt" --json databaseId,attempt,event,headBranch,headSha,status,conclusion,jobs,url
```

Set `firmware_attempt` to the attempt that produced the successful images.
The commands select its firmware job by name and terminal result. Use a fresh directory for each download. In Bash,
these commands compare each downloaded BIN and ELF against the checksum
printed by that job. They require the three named projects and exactly six files.

```bash
set -euo pipefail
receipt=$(mktemp -d)
images="$receipt/images"
artifact="esp32p4-images-$sha-attempt-$firmware_attempt"
gh run view "$run_id" --repo "$repo" --attempt "$firmware_attempt" --json databaseId,attempt,event,headBranch,headSha,jobs > "$receipt/jobs.json"
firmware_job=$(python - "$receipt/jobs.json" "$run_id" "$firmware_attempt" "$sha" <<'PY'
import json
import sys

with open(sys.argv[1], encoding="utf-8") as source:
    run = json.load(source)
if (run["databaseId"], run["attempt"], run["headSha"], run["event"], run["headBranch"]) != (
    int(sys.argv[2]), int(sys.argv[3]), sys.argv[4], "push", "main"
):
    sys.exit("Unexpected firmware run or attempt")
jobs = [job for job in run["jobs"] if job["name"] == "ESP32-P4 checkout and extracted package links"]
if len(jobs) != 1 or (jobs[0]["status"], jobs[0]["conclusion"]) != ("completed", "success"):
    sys.exit("Expected one successful firmware job in this attempt")
print(jobs[0]["databaseId"])
PY
)
gh run download "$run_id" --repo "$repo" --name "$artifact" --dir "$images"
gh run view --job "$firmware_job" --attempt "$firmware_attempt" --repo "$repo" --log > "$receipt/firmware.log"
test "$(find "$images" -mindepth 1 -printf x | wc -c)" -eq 6
(cd "$images" && sha256sum --binary dp8382x_{adapter_link,p4_ethernet,p4_owner}.{bin,elf}) | LC_ALL=C sort > "$receipt/downloaded.sha256"
awk '{sub(/\r$/, "")} NF >= 2 && $(NF-1) ~ /^[0-9a-f]{64}$/ && $NF ~ /[.](bin|elf)$/ {print $(NF-1) " *" $NF}' "$receipt/firmware.log" | LC_ALL=C sort > "$receipt/job.sha256"
diff -u "$receipt/job.sha256" "$receipt/downloaded.sha256"
```

Record the six verified digests with the firmware job URL. The upload retains
the six checkout files for five days. The extracted build records its own
project, component paths and archive firmware identity in the log.
Physical boot, link and traffic require a separate authorized fixture.

## Local host and consumer commands

Use the development checkout with CMake and CTest 3.26 or newer, Ninja, a
C++17 compiler and Python 3.10 or newer. From the repository root, configure
separate directories so Debug and Release do not share cached settings.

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

Assertions stay active in Release. The standalone consumer links and runs
the production portable library with simulated direct and indirect MDIO.
See the [native guide](../docs/esp-idf.md#reproducible-build-and-verification-layers)
for the additional pinned SDK host configuration.

## Local source documentation

With Doxygen on PATH, run the strict checker and the checker tests from the
repository root. The checker validates public pages, members and links and
requires the five negative source fixtures to fail for their expected reasons.

```sh
python tools/check_doxygen.py
python -B -m unittest discover -s test -p test_check_doxygen.py -v
```

The checker uses temporary output. To inspect generated pages locally, run
`doxygen Doxyfile` and open `build/doxygen/html/index.html`.

## Host verification

`operation_portable_owner` exercises the portable application's actual endpoint
contexts, controller contention, unchanged outputs, zero-frame slices and two
outstanding operations with equal token numbers. `operation_portable_exit` checks
detach after a refused peer read and after a terminal first poll, and confirms
that a write awaiting verification can still block detach.
`transport_portable_budget` checks the callback's deadline, frame and time-bound
refusals and the first read that fits. The standalone application
registers `portable_two_instance_owner` in its own build. The separate
`test/consumer` project retains its two public link checks.
[Build and run the application](../examples/portable/basic/README.md).

The [DP83826I coverage matrix](../docs/feature-coverage.md) maps all primary
feature and procedure IDs to commands, test names and physical cases. In a
combined portable and pinned SDK host build, `cli_matrix_registrations`
checks those names against CTest's generated inventory. Python discovery can
check the field routes and campaign IDs independently of a build.

`cli_native_console_framing` exercises formatted bodies of 300, 376, 377 and
379 bytes. The latter two must be dropped whole. `cli_native_console_verdict`
and `native_uart_verdict` check process exit codes and the assertion diagnostic.
The console probe requires failure for an empty named suite and a log
record missing its final LF. The six P4 example output checks require both
a successful child process and the expected fields on one stdout line.
`example_output_verdict` exercises those conditions with real child processes.
Ordinary successful binds share the [bound driver fixture](support/BoundDriver.h).
The [initialization controller](support/InitializationController.h) shares bus
and fault accounting between operations and reset. The suites keep separate PCS
and HARD wire models for counter effects, strap resampling and bus silence.

The pinned-host suite `native_cli_cross_entry_boundaries` exercises two installed
adapters at PHY addresses 0 and 1. Reentry from the holding task and a competing
task checks the public raw ioctls, mediator hooks, PHY callbacks, application
and CLI against both MAC traces. `native_cli_restart_after_raw_observation`
checks restart after a raw BMCR change or observed HARD command with the SDK's
AN cache both enabled and disabled.

`native_start_callback_ownership` reenters the installed PHY during the
three-frame AN restart, START publication and periodic timer arming. It checks
task identity, callback order, read/write counts and subsequent timer observations.
A failed START post leaves the event trace empty. A posted START followed by
exhausted link-callback gate attempts leaves exactly one START and one STOP.
The same registration runs at 1,000, 100 and 333 Hz.

`native_raw_accepted_write_timeouts` applies each possible selector, address
or target write before returning a timeout in the modeled MAC. It checks the
actual register value, the retained uncertain frame, successful mutex release,
controller quarantine and the effect of a later explicit read on trust.
The native harness runs this suite at 1,000, 100 and 333 Hz.

`reset_timing`, `loopback_timing`, `electrical_calibration` and
`eee_ownership_timing` exercise finite admission across clock jumps. With
the EEE fixture's 8 µs fixed cost, 4 µs per frame and 1 µs clock lag, equality
at 2,472 µs before capability or 2,448 µs before HARD rejects without another
frame. One more microsecond admits that batch. See the [source vectors and
CTest commands](../docs/reports/implementation/53-regression-transaction-ownership.md).

Prompt 49 registers `cli_hil_serial` in the portable Release build. It uses
Python with site-packages disabled and drives the real CLI fixture through an
injected serial backend. It checks passive attachment, write framing, timeouts,
teardown and evidence publication without a physical fixture.

Prompt 46 registers `cli_diagnostic_transcript`, `cli_control_transcript`,
`cli_pin_transcript` and `cli_selftest_transcript` against the real-core fixture.
They check typed admission, literal wire words, result retention and separately
failed or successful restoration. `native_cli_features` exercises application
proof, reset reservation and peer quarantine through the pinned SDK owner.

Prompt 45 extends `cli_fixture_transcript` with exact wire reset values, latch-low
link evidence, partial events, cancellation, cleanup debt and bounded watch and
stress. `native_cli_link_events` and `native_cli_lifecycle` exercise the pinned
SDK stopped-owner and application release paths.

Prompt 44 expands `cli_fixture_transcript` and adds `cli_processor_routes`.
The pinned SDK cases named `native_cli_*` exercise owner admission, discovery,
raw access, shared silence, AN/forced reconciliation and cancellation after
clock regression. The fixture transcripts exercise safe MMD dumps, rejected
mutations and retained next-page timeout evidence. Run the separate portable
and pinned host builds to cover the byte stream and SDK owner.

Prompt 43 registers CLI processor, console and subprocess transcript cases.
Configure the portable Release build with `DP8382X_BUILD_TESTS=ON`,
build it and run `ctest --test-dir build/host -R '^cli_' --output-on-failure
--no-tests=error`. Configuring with tests enabled requires Python 3.10 or newer. The
portable failure probes check the exit code, check count and diagnostic of an
intentional failure, then verify the distinct exit code for an unknown suite.
The DP83822 fiber binary runs the full optical suite with no arguments or with
`fiber`. Its separate `p22_fiber_failure_path` case also requires an empty
suite to fail.
The [CLI fixture](cli/README.md) provides simulated partner, error, reboot and
output controls.

Use the pinned-host CTest filter `board_deadline_domains|board_reset_window|shared_quarantine`
to rerun board deadline admission, release-on-failure and application-directed
controller recovery at 100, 333 and 1,000 Hz. These tests run with an
instrumented MAC and clock. The real P4 adapter and basic application are
linked through the repository IDF wrapper.

The [40–42 audit](../docs/reports/implementation/40-42-independent-review.md)
records the full pinned-driver rerun. The `example_*` suites include netif
MAC mismatch, reset release failure, negotiating startup and the last allowed
event delivery. `owner_continuity` and `native_application_frames` exercise
the final clock check, malformed frame descriptors and verified recovery from
a cached SDK DOWN.

Prompt 42 registers `frame_queue`, `frame_session` and `frame_load` in the
portable host build. In the pinned SDK host build, `native_application_frames`
executes the raw callback and gated SDK transmit, including backpressure,
cached link-down, failed stop and RX delayed across readmission or retirement.
It runs at each configured tick rate alongside raw and netif lifetime tests.

Prompt 41 registers `owner_policy`, `owner_continuity` and `owner_recovery`
in the portable host build. In the pinned-driver build, run
`ctest --test-dir <build> -R 'application_recovery|incomplete_negotiation|observation_cable_flap' --output-on-failure`.
The recovery case crosses the real SDK start/stop callbacks and the application
admission gate at each registered tick rate. See the
[owner example](../examples/esp_idf/owner/README.md) for the P4 image command.

## Current workspace

Run from the repository root using Python 3.10 or newer:

```sh
python tools/verify_references.py
python tools/verify_ledger.py
python -m unittest discover -s test -p "test_*.py" -v
git diff --check
```

The checker verifies every archived file's size and SHA-256, PDF signatures,
ZIP members and CRCs, derived-text hashes, archive inventory, and local Markdown
file links. It is offline and does not claim that TI has not published an update.
PDF parsing was also checked while collecting the initial archive.

The ledger validator checks the [part-specific schema](../docs/registers/README.md),
complete source inventory, masks, aliases, reset knowledge, citations and ownership.
`test_ledger.py` is registered through standard-library unittest discovery. It
tests valid/malformed temporary files and independently transcribed original-PDF
vectors, including every core field partition, access type and the pause matrix.
It also rejects missing core procedures, unproved MMD aliases and masks outside
their procedure feature's register coverage. Assertions
are unittest methods and remain active under Python optimization. Run both
commands as prompts 4–5 extend the ledger. These are research-tool tests, not
executing driver, package or hardware tests.

The default ledger check also validates the AI/AE field partitions against the
archived SNLS783A detailed tables and joins the A records to their I/E
comparisons. It checks both occurrences of a repeated EEE write and the final
write after the AN restart. `test_a_ledger.py` supplies independent identity,
field, reset, strap and ordered-recipe vectors, and exercises corrupted
comparisons. Run it alone with
`python -m unittest discover -s test -p test_a_ledger.py -v`.

`test_diagnostic_ledger.py` extends registered discovery with original-PDF field,
access and reset literals for every prompt-4 detailed record, recipe actions and
legal encodings. Temporary malformed files prove rejection of dropped diagnostic
rows/procedures, invented/retargeted actions, changed recipe addresses and lost
required action ownership.

`test_remaining_ledger.py` covers every remaining detailed reset/access partition,
LED placement, odd-nibble polarity, pin legality, analog split fields, W0C neutral
writes, MAC/password ordering, nominal EEE timing and exact recipe actions.
Its independent oracles match every semantic field's mask/access type and all
24 remaining procedure ownership maps. Split-field arithmetic covers all 289
valid endpoint pairs, legal intermediate codes and restoration prefixes.
Malformed temporary files reject incomplete source coverage, erased gates,
borrowed exceptions, altered selected EEE wire mappings and reclassified software scope.
The 80 ledger tests above are research-tool evidence only.

`test_operation_timing.py` adds seven executable operation-contract design probes for
strict aggregate admission, whole MMD frame allowances, post-callback wait
anchors, tick quantization, certain versus uncertain expiry, uint64 overflow,
finite stalled-clock polls and the four-lag hard-reset floor. They use
independent synthetic values and integer arithmetic, not a fake PHY or unused
operation engine. The [operation scenarios](../docs/api-contracts.md#operation-acceptance-scenarios-and-examples)
remain execution-ready call/status/effect recipes for the first real consumer.
Together with two structural catalog/policy checks and 13 version-tool tests,
current Python discovery contains 103 tests. These Python tests do not claim driver execution;
the C++ transport suites below exercise the compiled driver separately.

## Portable C++17 foundation

`operation_poll_schedules` checks actual reset polling with 1 µs and 100 Hz
clocks. `operation_slice_bound` checks admission at exact aggregate equality.
`operation_allocations` counts ordinary global C++ scalar and array allocations
after binding across real polling, result delivery, collection and cached views.
Both allocation hooks have a positive control. The C allocator, over-aligned
allocations and SDK allocation are outside this measurement.

The pinned board tests inject backward samples and exercise the remaining reset
poll allowance at 100, 333 and 1,000 Hz. The basic application tests cover
queued STOP delivery on either side of late RX after retirement, event-post
timing, and delivery of a frozen result across owner contention. They also
check that two different owed tokens produce distinct diagnostic lines.
`native_board_release_at_deadline` covers timely, failed and overlong reset
release after the primary deadline expires between the hold and release. See the
[lifecycle regression report](../docs/reports/implementation/54-regression-lifecycle-deadlines.md).

Prompts 37-38 add four terminal AN restart/BMCR maintenance suites; their independent
audit adds explicit-address identity probes to the current **236 portable Release CTests**.
The separate opt-in [native harness](esp_idf/CMakeLists.txt)
compiles actual pinned `esp_eth.c` and `esp_eth_netif_glue.c`, with the native
adapter and small platform fakes. Its **63 tests** (seven driver, 54 adapter at 1kHz and two cases at 100Hz)
cover install/start/stop errors, raw ioctl denial, board readiness, notification
partial effects, shared quarantine, finite discovery, raw/glue RX lifetime, SDK
configuration/cache agreement, cross-owner raw/collector access and flow interference.
Audit regressions cover exclusive board/initialization silence, discovery accounting,
controller wait classification and per-callback control/policy bounds.
Assertions stay active in Release; the same suites run under UBSan. Configuration
and each build verify the complete compiler-selected SDK dependency closure
against [45 pinned source/header blobs](esp_idf/host/sdk-files.json).

See the [native guide](../docs/esp-idf.md#reproducible-build-and-verification-layers)
for the opt-in host command and the actual [P4 firmware fixture](esp_idf/adapter_link/README.md)
for image-link commands. Ordinary portable consumers do not enable the SDK test
option. Modeled timer/RX scheduling does not qualify actual hardware timing;
installed resources remain retained under the explicit RX lifetime gate.

The root `DP8382x` CMake target provides five standalone public headers and links
the portable direct/indirect implementation. `DP8382X_BUILD_TESTS` defaults to OFF.
With tests ON, four foundation CTest suites exercise
Status helpers, valid/invalid link settings, register-mask operations and passive
transport values. Five extra translation units compile each public header alone.
Five transport suites (`binding`, `direct`, `reports`, `timing`, `ownership`)
execute the production facade with independent literal access vectors and a
controller fault-injection model. They exhaust all Clause 22 addresses, all
16-bit LEDCR values and all primary status byte encodings, plus report/release,
deadline, output-sentinel, no-retry, lifetime and two-instance ownership cases.
Five MMD suites (`traces`, `admission`, `failures`, `reports`, `ownership`) bring
the original subtotal to 14 behavioral CTest suites. They execute literal four-frame access
and five-frame stable RMW, every selector/address/data failure, complete next-call
reselection, competing users between frames, alias policy, reserved/recipe/EEE
rejection, aggregate budgets and retained effects. The shared controller fake
models selection per PHY while one lock excludes all PHY addresses. Deliberate
corrupt reports test the driver's second check, not a conforming backend example.
The controller model covers transaction ordering and simulated failures.
See the [backend requirements](../docs/direct-access.md) for lock and
controller timing obligations on physical MDC/MDIO.

## Side-effect access and shared harness

Nine `access` suites exercise literal command-neutral composition, all-source
acquisition, each destructive failure phase, later-batch failure, MISR updates,
WoL W0C behavior, admission, cached invalidation and cross-owner exclusion.
They retain partial samples and raw counter arithmetic without inventing a
qualified event total. Their literals come from original tables, independently
of production constants. Four registered WILL_FAIL probes prove Release checks
remain active, bringing CTest to 27 tests. `support/Check.h` is shared by all
executables; `support/FakeController.h` supplies the transport/MMD controller.
The independent access fake models clear effects and pending wake state.
`test_access_policy.py` checks catalog/ledger and raw-access coverage structurally;
it is not the numeric oracle. The tests-OFF consumer also links
`examples/portable/EvidenceAccess.h` and exercises the actual collector/MISR API.

## Exact identity

Five `identity` suites (`decode`, `policy`, `failures`, `lifecycle`, `ownership`)
test literal BASIC/ENHANCED IDs, every model/revision code, both OUI portions,
all protocol addresses, zero/FFFF precedence, partial and malformed reports,
release/clock/deadline failures, cached query silence, negative-evidence write
admission, mode changes, invalidation, rebind and two-owner exclusion. A fifth
registered negative probe proves active Release checks; CTest now has 33 tests.
The tests reuse the shared controller's ownership/descriptor engine with an
identity-specific fixture. The tests-OFF consumer also executes
`examples/portable/IdentityProbe.h` against the real linked driver.

## Release version tooling

`test_version_tool.py` is registered by the Python discovery command at the top
of this guide. Its temporary repositories check valid boundary versions, strict
JSON/schema/version failures, unchanged committed output on invalid input or
injected write failures, no-write `check`, import silence and idempotent `sync`.
The committed generated `Version.h` is also compiled alone with strict warnings
and included by the tests-OFF CMake consumer. Run these from the repository root:

```sh
python scripts/generate_version.py sync
python scripts/generate_version.py check
python -m unittest discover -s test -p "test_*.py" -v
```

The second `sync` must leave the generated header unchanged. The
[tool guide](../scripts/README.md) defines the exact version syntax and the
separate future firmware Git-identity rule. Neither CMake configure nor the
consumer invokes the generator.

Run the bounded archive and child-process fixtures from the repository root.

```sh
python -B -m unittest discover -s test -p "test_package_payload.py" -v
```

These fixtures check malformed archives, path and membership rules, measured
limits, input replacement, child failure and termination, and cleanup.
Use the [packaging guide](../docs/packaging.md#source-archive-and-version) to
build and run consumers from an actual Git export and the relocated install.

Prompt 6 also supplies an isolated C11 SDK encoding probe. Obtain the original
[pinned register header](https://github.com/espressif/esp-idf/blob/fff9895c82d744c7237be8847347bdd1b07c6643/components/esp_eth/include/eth_phy_802_3_regs.h)
outside the repository (an existing exact SDK checkout is sufficient), then run:

```sh
python tools/probe_sdk_mmd.py /path/to/eth_phy_802_3_regs.h --compiler gcc
```

The tool rejects an unexpected Git blob hash before compiling, copies only that
header into a temporary build directory, and runs
[`sdk_mmd_poison.c`](sdk_mmd_poison.c) with C11, warnings-as-errors, optimization
and `NDEBUG`. Explicit checks remain enabled. It tests 256 poisoned control and
16 data-word cases against the SDK's actual C types, reproducing 192 partial-
control initialization hazards and checking zeroed reserved/upper bits for
complete construction. Compilation/execution have 30/10-second limits. It is a
separate source-evidence check, not one of the Python ledger tests, a production
MMD implementation or a linked SDK image. Production width/admission/failure
and two-instance SDK tests remain assigned in the
[ownership acceptance matrix](../docs/design-decisions.md#8-source-selection-api-documentation-and-acceptance).

No firmware build, CI workflow or physical hardware test exists at this stage.
The [80-prompt promptset](../docs/prompts/README.md) now defines those future
deliverables. Its [verification contract](../docs/prompts/VERIFICATION.md)
separates host, portable consumer, SDK link, package, remote CI and physical
evidence. The [prompt 9](../docs/reports/implementation/9-portable-source-foundation.md)
and [prompt 10](../docs/reports/implementation/10-version-tooling.md) reports
record current source/tool checks. The older
[planning validation](../docs/reports/promptset-validation.md) records only
the planning-stage documentation checks.

## Planned implementation evidence

- Host tests: exact register transactions, identity/variant checks, advertisement
  masks, error propagation, bounded reset completion and partial-write failures.
- SDK integration: compile and link the example against a pinned ESP-IDF release.
- Hardware: boot and repeated reset, straps and clock, MDIO, 100/full link,
  reconnect/recovery, diagnostics and a separate 10 Mbit/s configuration.

Use datasheet behavior as the test oracle. Keep the evidence for each layer
separate; register mocks do not prove a linked firmware image or physical link.

## Initialization and PCS reset (prompt 15)

`operations.cpp` executes six registered suites: initialization, admission,
timing, failures, lifecycle and ownership. Its independent controller model
checks literal NONE/PCS traces (20/32 frames), all 52 successful-trace frame
failure positions, every release phase, retained strap words and malformed
release reports. It checks exact frame counts, initialized preservation on a
proved effect-free failure, cancellation at each poll/effect boundary, separate
restoration tokens/results, stale tokens and bus-silent cleanup/teardown.

Timing cases include strict OP-6 equality at 100 Hz, re-admission at the actual
pre-callback sample, post-return wait anchors, uint64 overflow, regression latch,
raw expiry, frozen-clock stalls, zero/short slices and unsplit MMD. Contention
covers every batch frame and two PHY addresses. The six suites execute 14,338
active checks; their negative probe demonstrates Release checks remain enabled.

```sh
cmake -S . -B build/init15-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=ON
cmake --build build/init15-release
ctest --test-dir build/init15-release --output-on-failure --no-tests=error
cmake -S test/consumer -B build/init15-consumer -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/init15-consumer
ctest --test-dir build/init15-consumer --output-on-failure --no-tests=error
python tools/check_doxygen.py
```

The stage 15 checkpoint registered 40 tests; stage 16 extends this to 47,
including seven intentional failure probes. [Initialize.h](../examples/portable/Initialize.h) is linked and executed
by the tests-OFF consumer for NONE/PCS and separate failed restoration/abandon.
Doxygen requires the public operation/evidence pages and rejects undocumented
negative fixtures. These results prove portable software behavior; physical
bus/reset timing, SDK link and package export remain separate evidence layers.

## HARD/RESTART and external reset (prompt 16)

`reset.cpp` adds registered traces, floor, failures, timing, external and ownership
suites, plus its Release failure probe. Current total is 47 CTests. The independent
PHY model checks all 64 HARD/RESTART successful-trace frame failure positions,
all 24 batch-release positions, malformed semantic receipts, raw sentinel outputs,
actual attempt/completion counts and no retries. Reset, restore and readback are
separate observations. A successful callback with a missing command receipt
cannot erase possible mutation or the shared-bus floor.

The universal PHYRCR precheck updates earlier operation traces to NONE20 and
PCS 32 frames; HARD/RESTART use 32 each. Existing operation coverage remains active.
Reset tests cover 1000us polling with a 2000us floor, strict 100Hz OP-6 arithmetic,
clock regression, unrepresentable floor, late accepted command, sticky/overlapping
commands, zero budgets, every cancellation boundary, mode/strap changes, stale
results, two PHYs and full transaction exclusion. External reset/POR notifications
have zero callbacks. Host models do not resolve the physical hard-reset strap gate.

```sh
cmake -S . -B build/reset16-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=ON
cmake --build build/reset16-release
ctest --test-dir build/reset16-release --output-on-failure --no-tests=error
cmake -S test/consumer -B build/reset16-consumer -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/reset16-consumer
ctest --test-dir build/reset16-consumer --output-on-failure --no-tests=error
```

The linked owner consumer executes all four kinds and carries SharedMdioQuiet
outside driver lifetime. It holds other PHYs through failed/cancelled HARD,
take/abandon/end and exact floor expiry. SDK link, exported package and Q5 physical
qualification remain NOT RUN; no fixture action or remote CI was invoked.

## Negotiated configuration and Clause 28 exchange

`negotiation.cpp` adds registered Release suites for all 60 technology/pause
vectors, admission, replay, faults, ownership, pages, page faults/grammar,
completion, every-page-frame/cancel boundaries and timing. Independent literals
exercise selector replacement, RF prohibition, reserved preservation, no extra
VOD, every reset replay, first-error retention, partial read-clear evidence,
BASE/NEXT distinction, toggle, null continuation, refusal and finite budgets.
No production masks generate expected wire values. Failure probes remain active
in Release. The tests-OFF linked consumer runs both generic and 100/full examples.

```sh
cmake -S . -B build/an17-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=ON
cmake --build build/an17-release
ctest --test-dir build/an17-release --output-on-failure
cmake -S test/consumer -B build/an17-consumer -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=OFF
cmake --build build/an17-consumer
ctest --test-dir build/an17-consumer --output-on-failure
python tools/check_doxygen.py
```

Host traces do not qualify physical Q10, MDC timing or SDK integration. See the
[stage 17 report](../docs/reports/implementation/17-negotiated-link-settings.md).

## Forced and coupled profile verification

`forced.cpp` registers matrix, admission, transitions, failures, replay, ownership
and timing suites plus an active Release failure probe. Stage 18 checkpoint:67 CTests.
Independent literals cover all 36 forced and 24 negotiated routing combinations,
20/24-frame traces, every-frame failure/cancel boundaries, all reset kinds,
late accepted writes, small indivisible poll slices and two-PHY exclusion.
Observed tuples are decoded from actual readbacks on complete mismatch; partial
failure preserves older tuple/time as stale. The negotiated tests retain all
next-page/pause assertions with the additional coupled controls.

```sh
cmake -S . -B build/forced18-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=ON
cmake --build build/forced18-release
ctest --test-dir build/forced18-release --output-on-failure --no-tests=error
cmake -S test/consumer -B build/forced18-consumer -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=OFF
cmake --build build/forced18-consumer
ctest --test-dir build/forced18-consumer --output-on-failure --no-tests=error
```

The consumer executes [Forced.h](../examples/portable/Forced.h) against the real
core. Host success does not qualify hardware partner compatibility or Q11.

## Independent prompts 13-18 audit

Current total: 68 CTests. `forced_verification_outcomes` interrupts an already
mismatched verification pass with transport error, cancellation, clock fault,
deadline, invalidation or frame exhaustion, both in CONFIGURE and initialization
replay. The original mismatch survives separately from the terminal status.
Existing access suites now reject missing whole/suffix receipts while preserving
valid prefix samples and possible history loss; sound zero-frame denials remain
effect-free. Negotiation tests cover NONE reset flags, message 5/6 grammar,
16-page limits, inverted initial toggle, and completed loads before late/release
failures. The [audit report](../docs/reports/implementation/13-18-independent-audit.md)
records source review and final checks.

The Release command above also runs in `build/audit13-18-release`. For Windows
UBSan trap coverage, configure a separate directory with:

```sh
cmake -S . -B build/audit13-18-ubsan -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=ON "-DCMAKE_CXX_FLAGS=-fsanitize=undefined -fsanitize-undefined-trap-on-error"
cmake --build build/audit13-18-ubsan
ctest --test-dir build/audit13-18-ubsan --output-on-failure --no-tests=error
```

## Live/cached link observation

`link.cpp` adds nine registered suites (`read_plan`, `transitions`, `coherence`,
`pause`, `forced`, `failures`, `budgets`, `clocks`, `ownership`) and an active
Release failure probe. The current total is 78 CTests. Independent literals cover
the exact ten reads in 8+2 batches, both-direction changes at each read boundary,
every failed frame, partial destructive history/loss, all 16 pause combinations,
highest-common technology, forced/parallel-extension gates and cached changes.
Clock zero, missing per-frame stamps, conservative age, quantization, overflow,
regression through link and other APIs, resets and complete budget admission
remain separate cases. No production mask supplies the expected result.

```sh
cmake -S . -B build/link19-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=ON
cmake --build build/link19-release
ctest --test-dir build/link19-release --output-on-failure --no-tests=error
cmake -S test/consumer -B build/link19-consumer -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=OFF
cmake --build build/link19-consumer
ctest --test-dir build/link19-consumer --output-on-failure --no-tests=error
```

The consumer executes [LinkStatus.h](../examples/portable/LinkStatus.h) with the
real core and proves cached policy has no MDIO/clock callbacks. Use the same
UBSan trap flags above in a separate `build/link19-ubsan` directory. Host protocol
and linked consumer checks do not establish SDK or physical partner/timing
qualification. See the [stage report](../docs/reports/implementation/19-link-observation.md).

## Typed events and counters

`events.cpp` adds five suites (`vectors`, `failures`, `history`, `ownership`,
`clocks`) plus its active Release failure probe. Current total:84 CTests.
Literal vectors cover every MISR/FLDS bit, ANER/10BTSCR/RXFS projections, raw RCSR,
FCS hardware boundaries and raw-only RECR. The private accumulator used by
production is directly tested at UINT32/UINT64 limits without changing driver
state or executing billions of frames. Other tests inject every read failure,
possible consumption, release/primary errors, new events between reads, invalid
timestamps, reset history, two cached readers, local discard and MMD contention.

```sh
cmake -S . -B build/events20-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=ON
cmake --build build/events20-release
ctest --test-dir build/events20-release --output-on-failure --no-tests=error
cmake -S test/consumer -B build/events20-consumer -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=OFF
cmake --build build/events20-consumer
ctest --test-dir build/events20-consumer --output-on-failure --no-tests=error
```

Repeat with the existing UBSan trap flags in `build/events20-ubsan`. The consumer
executes [Events.h](../examples/portable/Events.h): acquire once, format two cached
views without MDIO or clock callbacks. The [stage report](../docs/reports/implementation/20-event-counter-acquisition.md)
separates executing software evidence from unmeasured physical counter/error rates.

The independent promptset revalidation adds `forced_power_pin`: initial
software/pin power-down rejection, pin assertion between preflight and atomic
BMCR update, and shared NONE/PCS/HARD/RESTART replay. It models the OR readback
from SNLS647I table 8-19 independently; Q6 still requires hardware observation.

## Passive health (prompt 21)

`test/health.cpp` registers lifecycle, transitions, accounting, raw_local,
reports, timing, restoration, isolation, saturation, configuration and cancellation suites plus its required
intentional failing assertion probe. Release CHECKs exercise exact batch/frame
counts, every four-frame MMD failure phase, all ten link-read failure positions,
raw exclusion, semantic mismatch, zero-attempt/release normalization, late and
broken-clock receipts, retained restoration results and no-I/O cached access.
The private accumulator is tested at UINT32_MAX boundaries without a public
counter-seeding hook or billions of callbacks. See [health](../docs/health.md).

Run focused tests after configuring/building the host target:

```sh
ctest --test-dir build/host -R "health_|dp8382x_health_tests_failure_path" --output-on-failure --no-tests=error
```

The tests-OFF portable consumer also compiles and executes
[Health.h](../examples/portable/Health.h), projecting health separately from a
valid cable-down link. No SDK or physical wire health is established.

## Verification and reconciliation (prompt 22)

`test/verify.cpp` registers traces, comparisons, failures, admission, lifecycle,
recovery, ownership, timing, interrupted_replay, reset_observation_errors and barrier suites plus its
intentional Release failure probe. Literal traces prove 6/12/11 frame plans
without semantic writes for mandatory-only/AN/forced verification. Cases cover
all read/release boundaries, unowned bits, partial/mismatched evidence, changed
identity, raw/external invalidation, cleanup owner retention, cancelled/failed
verification and every reset/replay frame followed by explicit recovery.
The reset-observation regressions retain valid BMCR/PHYRCR evidence through
release failure, late completion, regressing clocks and uint64 overflow, while
preserving the original error, health classification and distinct reset domains.

```sh
ctest --test-dir build/host -R "verify_|dp8382x_verify_tests_failure_path" --output-on-failure --no-tests=error
```

[Reconcile.h](../examples/portable/Reconcile.h) is compiled and executed by the
tests-OFF consumer: partial raw observation, failed restoration and explicit
unchanged-intent retry remain separate results. See [reconciliation](../docs/reconciliation.md).

## Loopback sessions (prompt 23)

`test/loopback.cpp` registers matrix, admission, start_failures, stop_failures,
cancellation, barriers, timing and ownership plus its active Release failure
probe. Independent literals cover every legal MII/RMII mode/speed and exact
successful frame/callback totals; exhaustive failure injection follows every
actual frame and release boundary. Tests cover effect-free attempted mutation,
partial stop/retry, hard-reset strap reload, retained mismatch/primary errors,
FIFO/routing overlap, sticky restart, clocks and cross-PHY exclusion.
Line-enabled MII cases check table 8-40's BMCR 14 prerequisite at each write,
including every injected failure and restoration retry.

Run `ctest --test-dir build/host -R "loopback_|dp8382x_loopback_tests_failure_path" --output-on-failure --no-tests=error`.
The tests-OFF consumer links [Loopback.h](../examples/portable/Loopback.h), with
an unchanged desired profile, failed stop and explicitly admitted retry.
See [loopback evidence limits](../docs/loopback.md); no MAC/peer/electrical
qualification follows from simulated register receipts.

## BIST sessions (prompt 24)

`test/bist.cpp` registers matrix, fields, measurements, acquire_failures,
operation_failures, cancellation, lifecycle and timing_ownership, plus the
Release failure probe. Run `ctest --test-dir build/host -R "bist_" --output-on-failure --no-tests=error`.
Literals, all callback failure/cancel boundaries, saved fields, atomic capture,
partial validity, generator-off waits and source-gated outcomes are checked.
Audit regressions cover identity rejection before stop writes, dwell collector
activity/loss through all read routes, and HARD replay after late stop failure
or cancellation. Admitted 10-Mbit paths retain their independent control vectors.
The tests-OFF consumer links [Bist.h](../examples/portable/Bist.h), acquires once
and copies two cached views before separate stop. Physical results remain NOT RUN.

## Manual cable capture

`test/cable.cpp` registers eight suites plus an active Release failure-path probe.
Run `ctest --test-dir build/host -R cable --output-on-failure --no-tests=error`.
Independent source literals cover six-run/subset and raw matrices, freshness,
partial nondestructive results, every frame/release/cancel boundary, clocks,
calibration gating, full restore/retry and pure interpretation. The tests-OFF
`test/consumer` build registers `portable_cable_consumer`, which executes raw
B-to-A capture, passive views, explicit reread and separate HARD restoration.
The host model proves protocol/ownership only; see the [fixture plan](../docs/cable.md)
for unexecuted physical qualification.

Multi-run interruption cases retain completed earlier rows, explicitly reacquire
only the current row without another trigger, and leave later selected rows
NOT_RUN. Incomplete plans cannot produce a derived distance or clear cleanup.

## Cable autorun

`test/autorun.cpp` registers seven suites and an active Release failure probe.
Run `ctest --test-dir build/host -R autorun --output-on-failure --no-tests=error`.
Independent literals exercise owned enable/disable, old done/identical words,
hardware updates at every read/handoff frame, frame/release/cancel failures,
partial evidence, reset replay, read-only verify, clocks and cross-PHY exclusion.
The existing tests-OFF cable consumer now executes policy enable, raw acquisition,
passive views, explicit disable and the manual/HARD-restoration flow. No hardware
generation, timing or physical distance is asserted by the fake controller.

## Interrupt configuration and deferred service

`test/interrupts.cpp` registers nine suites plus the active Release failure probe.
Run `ctest --test-dir build/host -R interrupt --output-on-failure --no-tests=error`.
Independent literals cover every source and both identity modes, pending events
during mask/source changes, pin conflicts, direct and shared-collector attribution,
finite service, retained counter requests, all apply/readback/test-stop/restore
failures, cancellation, malformed receipts, clocks, exact slices and cross-PHY
exclusion. Tail identity changes cannot turn dirty earlier proof into success.
The tests-OFF cable consumer now executes the deferred-owner IRQ example, two
cached views, explicit stimulus clear and IRQ replay after cable HARD restoration.
Physical Q9 remains NOT RUN; the fake cannot establish MCU notification delivery.

## Power suites (prompt 28)

`ctest --test-dir build/host -R "power_|dp8382x_power_tests_failure_path" --output-on-failure`
runs policy, transitions, failures, replay, ownership and timing plus the active
Release-check rejection probe. `test/power.cpp` uses independent literal tables,
all transition/readback failure phases, accepted effects, partial/reset invalidation,
pin OR races, PLL preparation, cancellation, clocks and reset replay. The tests-OFF
consumer executes `examples/portable/Power.h`. Q6 clock/power tests remain NOT RUN.

Stage 29 registers `eee_raw`, `eee_recipe`, `eee_settings`, `eee_admission`,
`eee_status`, `eee_failures`, `eee_acquisition_failures`, `eee_replay` and
`eee_ownership_timing`, plus the active Release failure-path check. Independent
literal tests use separate DEVAD banks, exact recipe and self-check words,
per-frame accepted/error injection, all reset/disable replay, status contradictions,
latched/RC partials, owner contention and persistent HARD floors. They qualify
host protocol behavior, not physical EEE interoperability or power savings.


Stage 30 registers `lpi_traces`, `lpi_admission`, `lpi_failures`, `lpi_timing`,
`lpi_ownership`, `lpi_recovery` plus its active Release failure-path probe.
Run `ctest --test-dir build/host -R lpi --output-on-failure --no-tests=error`.
Independent literals cover every start/stop frame, accepted errors, malformed
reports, primary/release precedence, late/overflow/regressing/frozen clocks,
shared-bus exclusion, cached prerequisites, bypass contradiction debt and HARD
restoration failures. The owner example executes normal/failed exit handling;
the tests-OFF consumer compiles/links and exercises rejection. See [Q2](../docs/lpi.md)
for physical traffic/timing/energy checks that a fake cannot establish.


Stage 31 registers `wol_vectors`, `wol_admission`, `wol_routing`,
`wol_acquisition`, `wol_failures`, `wol_replay`, `wol_ownership`, `wol_timing`
and the active Release failure probe. Run `ctest --test-dir build/host -R wol
--output-on-failure --no-tests=error`. Literal byte/pulse/W0C vectors are independent
of codecs. Tests exercise collector partials/history loss, every frame and release,
cancellation, malformed receipts, exact bounds, raw contradictions, GPIO/IRQ
conflicts and reset/power replay. The [owner example](../examples/portable/Wake.h)
executes normal/failed acknowledgement; tests-OFF consumption links its public API.
Physical Q3 remains [unmeasured](../docs/wake-on-lan.md).


Stage 32 registers `pins_vectors`, `pins_admission`, `pins_routing`,
`pins_failures`, `pins_replay`, `pins_ownership`, `pins_timing`, `pins_collector`
and `dp8382x_pins_tests_failure_path` with Release-active checks. The fixed fake exercises
all fifteen sources on every admitted pin, modes/reserved bits, source-owner
conflicts, every transfer failure, direct aggregate admission, replay cancellation,
read-only mismatch retention, power/reset restoration and collector LED effects.
The [portable example](../examples/portable/Pins.h) executes normal/conflict
paths in the host suite and links in the tests-OFF consumer. Physical Q12 stays
[NOT RUN](../docs/led-gpio.md).


Stage 33 registers `interface_vectors`, `interface_admission`,
`interface_failures`, `interface_replay`, `interface_ownership`,
`interface_collector`, `interface_timing`, `interface_repeater` and the deliberate
Release failure-path probe. Independent literals cover all RMII role/shift/
revision/elasticity combinations, MII compatibility, clock/isolation, reserved
bits and exact frame limits. Failure injection covers each application/replay
frame, accepted writes, release, RC history loss, raw contradictions and cancel.
The [example](../examples/portable/Interface.h) compiles in the tests-OFF consumer
and executes admitted/rejected owner sequences in the host suite.

The prompts 32-33 audit extends these registered suites with premature-readiness
failure/cancellation cases, pin-owned clock uncertainty, and declared-versus-live
interface mismatches. LED2 IRQ/WoL tests exercise the same collector prerequisite
without a separate pin profile. Full Release and UBSan trap runs are recorded
in the [audit report](../docs/reports/implementation/32-33-independent-audit.md).

Stage 34 `test/quality.cpp` registers quality vector/admission/failure/replay/
collector/ownership/timing/raw suites with active Release checks. The fixture
uses original-PDF literals, injected effects before errors, and shared-owner
contention; it does not establish physical Fast Link Drop latency or MSE scale.
The portable Quality example is compiled in the tests-OFF consumer.

Stage 35 registers `analog_*` and `electrical_*` Release-active suites. They
exercise independent electrical literals, all 289 split-amplitude endpoint pairs,
source-gated zero-I/O requests, failure/cancel prefixes, explicit stop and shared
replay, calibration adjacency and HARD quiet floors. The portable consumer
compiles the maintenance owner example. Host fakes do not qualify analog output,
COL timing or calibration accuracy.

The prompts 34-35 audit extends existing registered quality/analog/electrical
suites with combined downstream replay, failure/cancel handoff boundaries,
external-reset/POR obligation clearing, reset-only effect classification and
interleaved reset observations. Numeric literals remain independent of production
masks; no extra test framework or physical qualification is introduced.

Prompt 36 adds `verify_raw_reset_observation`: literal PCS/HARD/RESTART evidence
through direct and vendor-alias reads in IDLE/RESULT_PENDING, including release,
deadline and regressing-clock failure. `quality_ownership` checks the same shared
path while an IRQ operation is running; no dependent writes may follow.
`eee_acquisition_failures` checks stale retained EEE evidence after quarantine.
These extend existing fixtures and registered Release suites.

The independent prompt 36 audit adds `verify_configuration_reset_observation`:
literal BMCR reset during negotiated/forced preflight, atomic RMW and final
readback, including release/deadline/clock failure and accepted-write timeout.
`link_failures` now checks controller quarantine after a valid sample, repeated
stale publication, unchanged caller output/time and zero I/O/health accounting.
`electrical_collision` injects reset into both entry/exit RMW reads with success,
release/deadline/clock failure and accepted-write timeout; it asserts immediate
termination, exact bounds and retained temporary-state debt.

Prompt 39 extends native conformance with live tuple transitions, all portable pause
resolutions versus Boolean peer notification, per-field partial/late receipts,
callback contention, event retry deadlines and start/timer completion contention.
The same adapter/driver/fake sources also compile at 100Hz; tick-boundary waits prove
elapsed readiness checks rather than assuming delay(1) lasts a full tick. These are
modeled host cases; actual P4 SDK linking and physical timing remain separate.

The [native audit corrections](../docs/reports/implementation/37-39-native-fixes-2026-11-18.md)
run the complete 68 native suites at both 1000Hz and 100Hz plus seven actual-driver
tests and a 333Hz rational-tick test (144 total). Failure/cancellation, incomplete
retirement, receipt contention, late cleanup, deleted-timer rejection, ordered
events, resolved pause and one-controller peer exclusion all execute production
adapter code. Physical timing, stack headroom and reusable RX teardown remain gates.

The [second-round corrections](../docs/reports/implementation/37-39-native-fixes-round2-2026-11-18.md)
extend the same real-driver harness with transient observation recovery and its
miss limit, own-publisher contention, foreign quiet floors, subtick board budgets,
rejected stop admission, persistent event loss, raw-uninstall cleanup/result
delivery and precise SDK/core error domains. The complete native suite runs at
1000, 100 and 333 Hz, in Release and UBSan trap builds. These cases model the
source paths and retained outcomes; they do not qualify physical timing.
