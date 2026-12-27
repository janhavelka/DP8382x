# 87 — Correct restoration checks and close the audit follow-up

**Goal.** Implement and verify the five items below in one work order. The
first two concern live driver state. The remaining items cover the shared
budget contract, portable header checks and Windows test reliability.

**Needs** [prompt 86](86-consumer-handoff.md). Follow the
[queue and verification rules](README.md#run-the-queue).
Read `Projects/AGENTS.md`, the [repository instructions](../../AGENTS.md),
[README](../../README.md),
[architecture](../architecture.md), [variants](../variants.md),
[evidence method](../reference/README.md#evaluating-evidence),
[API contracts](../api-contracts.md) and [qualification record](../qualification.md).
Inspect [CI](../../.github/workflows/ci.yml) and the existing test registrations.

The audit examined `d197838`. Record the actual starting commit, check current
sources and reproduce the findings before changing behavior. Make the
checks reproducible without ignored reports, probes or binaries.
The labels below identify the audit decisions. If a later revision already
addresses an item, demonstrate that with an executing check and retain the fix.

## Assign work and integrate

Spawn subagents. Give each the relevant contracts, acceptable outcomes and
exclusive writable paths. Use separate build and artifact directories under
`build/`. Run in waves if slots are limited. Record the model choices and a
short rationale. Use the current model if selection is unavailable.

- Assign loopback code and regressions to one implementer in
  `src/DP8382xDiagnostics.cpp` and `test/loopback.cpp`.
- Assign OP-6 and the two header test units to another in
  `docs/api-contracts.md`, `test/header_fiber.cpp` and `test/header_dp83822_cable.cpp`.
- Assign offline Windows diagnosis to a third. Start read-only. Agree on any
  changes to specific `test/test_hil_*.py` or `tools/dp8382x_hil_*.py` files
  with the lead after establishing the failure mechanism.
- The lead owns the VOD work, shared core code, headers, CMake registration,
  additional boundary tests, integration, remaining docs and self-audit.
  Review every contribution.
  Workers must not touch each other's paths, Git state or the queue.
  Follow AgentCore's checkpoint and push process on `main`. Group the
  driver changes with their tests and docs, then the remaining work with
  its checks. Keep this one queue item through both checkpoints.

Keep the portable C++17 core allocation-free and independent of the SDK.
Preserve serialized access, complete bus batches, deadlines, result lifetime
and application ownership of recovery. Keep the SDK pin and board gates
unchanged. Use simulated fixtures only. Do not access a board or serial
port, edit a sibling repository, tag or release.

## 1. Reject a contradictory final loopback read (C15)

Trace `_beginLoopbackRestore`, `_advanceLoopback` at `VERIFY_STOP_BMCR`,
the shared observation checks and `_finishOperation`. Read
[loopback restoration](../loopback.md#effects-failure-and-restoration) and
[reconciliation](../reconciliation.md). Verify BMCR against SNLS647I table
8-19 and SNLS783A table 8-20. Distinguish the driver’s stable profile mask
`0x3100` from the hardware meaning of the bits in each mode.

In `test/loopback.cpp`, extend `stopFailures` or register an equivalent suite.
Use the public start, poll, stop and take paths. After the persistent profile
passes verification and the saved FIFO is restored, inject a valid changed
sample **only in the stop operation’s own last Clause 22 register 0 read**.
Assert that this exact read completed and delivered the injected value.
Do not add an independent raw read, writer or reset to trigger detection.

| Persistent profile | Verified BMCR | Returned BMCR | Contradiction |
| --- | --- | --- | --- |
| Autonegotiated | `0x1000` | `0x0000` | AN disabled |
| Forced 100/full | `0x2100` | `0x2000` | Duplex changed |

Run both profiles on DP83826I, E, AI and AE for MII, PCS input, PCS output,
analog, reverse and external loopback. The 48 cases previously returned
success because ordinary stop checked only `0x4000`. Keep the eight digital
HARD controls, which already detect the contradiction, and matching positive
controls. Retain the existing interleaved-read regressions. The baseline
registers `loopback_stop_failures` for I, AI and AE. Cover E explicitly via
`add_e_suites` or a variant loop. The `restored` helper assumes AN, so check
the forced profile against its own expected values. In particular,
`representative` uses temporary 10 Mbit/s for PCS input even when the
persistent forced profile requires 100 Mbit/s.

- Check the persistent mode in the final sample while preserving the loopback
  bit check, HARD mask `0x7D80`, reset handling, unowned fields and
  temporary profiles.
  Reuse the read already performed. Review BIST and other parts sharing this
  path against their own rules and cover any changed behavior.
- With clean transport expect `CONFIG_MISMATCH`, the first mismatch with
  address, mask, expected and actual bits, dirty settings and stale link.
  Keep desired intent, `cleanupOwed` and `temporaryMayBeActive`. Do not report
  `persistentRestored` or `loopback.stopped`. Retry the owning stop or run
  an explicitly admitted HARD initialization with a fresh budget. Verify
  that successful restoration clears the obligation and leaves the first
  failed result unchanged.
- Exercise a delivered mismatch followed by a release error or late return.
  Keep the mismatch while the terminal error takes precedence. Confirm a
  successful ordinary stop still has its original bus and timing bounds.

## 2. Handle an interrupted termination override (C10)

Trace `_vodProved`, `_provedVod`, `_analogVod3`, the analog write and readback
in `src/DP8382xAnalog.cpp`, and the receipt, verification and reset paths in
`src/DP8382x.cpp`. Check [electrical ownership](../electrical.md), OP-9,
OP-13 and OP-14. VOD_CFG3 is DEVAD 31, offset `0x030E`, mask `0xFFC0`
(SNLS647I table 8-81 and SNLS783A table 8-82).

Use `test/link.cpp::independentSettings` and the analog tests. On each of the
four DP83826 grades initialize, configure a verified AN profile and refresh
link. Start an admitted analog override from `0x4A40` to `0x5A40` with
`mdiTermination=5`. Inject each of these separately at the target transaction.

1. Lose acknowledgement of a write that may have taken effect.
2. Complete the write and lose its verification read.
3. Cancel after the acknowledged write and before verification.

Collect the operation result. Check that the write invalidated the old link.
Exercise the permitted link refresh and then return `0x8400` on a successful
`readMmd(31, 0x030E, ...)`. The sample contradicts **both** possible values.
In all 12 cases the former code kept initialization, verified copper settings
and the refreshed link current despite this sample. Analog trust was already
DIRTY and cleanup was already owed.

- Preserve the last proved value before mutation, the requested override and
  the uncertainty of a possibly applied write. Define how a later sample is
  evaluated in each state. A contradiction must withdraw initialization,
  dirty the profile and stale the link. Retain the raw word and its validity,
  the original failure or cancellation, desired intent and cleanup owner.
  Never change a completed result, including one still awaiting collection.
- Test old and requested values separately, low six-bit variation, a proved
  override, a demonstrably effect-free failure, and a delivered word followed
  by release or deadline failure. On a clean raw read return OK and the word
  even on mismatch. On a late or failed release, retain valid contradictory
  evidence internally, preserve the error and leave the caller's output
  untouched. A lost read supplies no new value. Raw reads alone cannot
  prove restoration or clear cleanup. Limit these comparisons to DP83826
  grades and invalidate obsolete proof on reset.
- After the contradictory raw read, check that `startVerify` and a new link
  refresh reject with `NOT_INITIALIZED` on an otherwise idle instance.
  Recover through a separately budgeted `startInitialize`. Verify mandatory
  `0x4A40` setup, replay of the desired override and the restored profile.
- In a separate run, start verification before any contradictory raw read.
  With initialization still valid and no temporary stimulus, VERIFY already
  detects `0x8400` against `0x5A40` as `CONFIG_MISMATCH`. Preserve that route
  and show that even a matching VERIFY cannot discharge owed cleanup.
  No automatic retries or new permission to resume traffic.

## 3. Correct the shared budget contract (D01 and D02)

Update OP-6 and check OP-5 in [API contracts](../api-contracts.md). Trace
`pollOperation`, `_execute`, `_admitResetStep`, `_admitProfilePass`,
`_admitEeeStep` and their callees. Describe aggregate admission, slice yield,
the fresh clock check before callback, strict deadline equality, waits and
the distinct frame and time errors. Confirm the order at each site. At
poll entry the next-batch budget check precedes the slice check, then
profile and reset admission. At callback entry the executor rechecks the
budget and applies reset, profile and EEE or functional-mode reservations.
Account for variant-specific profile, fiber, interface, SFD, pin, quality,
wake, interrupt and functional-mode reservations where applicable.

- Use `test/p22_fiber_operations.cpp::profileBounds` as a concrete check.
  The three-row DP83822IF profile takes 33 frames in 11 calls. Assert
  `OPERATION_TIMEOUT` with `FRAME_BUDGET` at 32 frames and `BOUND_ADMISSION`
  at exact time equality, both before the first read. Equality for the
  remaining 31 frames and nine calls after the two initial reads must also
  reject before mutation. Keep the 33-frame success control.
- Reconcile [EEE costs](../eee.md) with the executing code. Original I/E
  reserve 75 frames and 21 callbacks, or 71 and 20 after capability checking.
  AI/AE reserve 111 frames and 30 callbacks plus 67 frames and 29 callbacks
  for the minimum replay path. Deduct four frames and one callback after
  the capability check and include additional owned replay as applicable.
  Separate prior preflight and extra polling. DP83825I and DP83822 use
  their own paths. Keep the specific formulas in the owning guides.
- Retain the stronger admission checks. Add missing boundary tests if a
  documented branch lacks executing evidence.

## 4. Compile every portable header independently (B49)

Add the two assigned translation units to `dp8382x_header_checks` in the
root CMake file. Include only `<DP8382x/Fiber.h>` or
`<DP8382x/Dp83822Cable.h>` in the respective unit. Use a meaningful
`static_assert` on `FiberSettings` or `Dp83822CableSnapshot` following
`test/header_driver.cpp`. Confirm all seven standalone units compile in
Debug and Release. Keep SDK headers separate and tests off for consumers.
The two headers passed manual compilation. The missing coverage is in CMake.

## 5. Investigate intermittent Windows fixture failures (R11)

Read the [dated functional audit](../functional-audit-2026-12-25.md) and
[offline runner guide](../hil-runner.md). Preserve the historical record.
The December 25 and 26 failures concern simulated sessions. The two suites
missing at the overall timeout have no recorded verdict. Later clean runs
do not establish a cause.

- On Windows, record OS, compiler, Python, CMake, Ninja, revision and fixture
  identity. The December 26 report used GCC 15.2 and Python 3.13. Record
  any difference. Start with `ctest -j 1` for the compiled suites without
  concurrent builds. Use a fresh artifact directory for each attempt.
  Compare with CI's `-j 2` when testing a scheduling hypothesis. Bound
  each run and retain failures.
- Exercise `cli_hil_serial` deadline and transcript cases, `cli_hil_campaign`
  short/late apply and short restore, `cli_hil_features_p22_p25` DP83822H
  EEE, LPI and wake pattern, `cli_hil_soak` stalled close, `cli_hil_features`
  cable scenarios and `cli_hil_interruptions_diagnostics` interruption points.
  Separate device replies, worker scheduling, file publication, close and
  process timeouts. Record the first divergent command, timestamps and
  expected versus actual verdict or transcript prefix.
- Fix a demonstrated cause and add a deterministic regression using existing
  fake clocks, injected ports or controlled worker events as appropriate.
  Preserve deadlines, watchdogs, artifact verification, primary failure
  and independent cleanup. No retries until green, blanket timeout increases,
  skipped cases or reduced assertions. If checks pass without a reproducible
  cause, close the investigation with the attempted matrix and record
  reliability as unresolved. An unexplained failing required check blocks
  acceptance. Continue the other independent work.

## Verification and independent audit

1. Show the new driver regressions failing against the starting code for the
   intended reasons, then passing with the fixes. Use independent literal
   values. Verify actual CTest registration and execution for all four grades.
   Include the positive, negative, partial-effect and recovery controls above.
2. Follow [CONTRIBUTING](../../CONTRIBUTING.md#local-verification) and
   [test commands](../../test/README.md#local-host-and-consumer-commands).
   Run `python -B test/check_ci_python.py` in an unbuilt checkout.
   Run Debug and Release, both tests-off consumers in `test/consumer`,
   the standalone `examples/portable/basic` project and the
   [pinned SDK host tests](../../test/esp_idf/host/README.md). In a combined
   Release build enable both test options. Run ordinary CTests with
   `-LE '^compiled_python$'` and compiled tests with
   `-L '^compiled_python$' --verbose`, both with `--no-tests=error`.
   Preserve exit codes. Pass only the complete verbose `-L` output from
   that combined build, saved as UTF-8, to
   `python -B test/check_ci_python.py --compiled-log <log>`. Keep the
   ordinary `-LE` log separate. The baseline has ten simulated registrations
   plus `cli_matrix_registrations` in the combined build.
3. Update public Doxygen, affected guides, coverage and CHANGELOG. Review
   README and qualification for changed claims. Run the reference, ledger,
   version and strict Doxygen checks and `git diff --check`. Check the
   [archive and relocated install](../packaging.md#source-archive-and-version)
   on committed sources. Use only `scripts\idf.cmd` for local ESP-IDF builds,
   v6.1.1 at `051e4c4e`, with short external build directories.
4. **Self-audit.** Review the entire diff from the recorded base. For each
   item record the original observation, changed paths, executed tests,
   counterexample or control, outcome and remaining limits. Inspect actual
   evidence for each worker's contribution. Keep logs outside Git.
5. **Independent audit.** Spawn a fresh read-only reviewer who did no
   implementation. Give them this prompt, the starting and candidate commits
   and an independent build directory. Require them to challenge all five
   items, reproduce both driver cases through public APIs, inspect the
   budget math and test registrations, and review Windows failure evidence.
   Resolve each supported finding, repeat affected checks and obtain a fresh
   review of the final committed changes after corrections.
6. Follow the queue handoff. Report PASS, FAIL, BLOCKED or NOT RUN separately
   for host, package consumers, SDK links, remote CI and physical evidence.
   Include exact revisions, commands, results, unresolved inputs and the
   independent verdict. Keep physical checks NOT RUN. Return
   `RESULT: CI_PENDING` only when post-push checks alone remain. The lead
   verifies sync and all CI jobs on the reviewed commit and the separate
   index-only completion commit. Never mark this work Done in advance.
