# DP8382x engineering and agent guidance

## Scope and entry

This workspace contains the C++17 PHY driver, ESP-IDF adapter for
ESP32-P4 and ESP32-S31 (RMII), examples, verification tools and reference
material. Follow parent
`Projects/AGENTS.md`. Read README, the [architecture](docs/architecture.md),
[device coverage](docs/variants.md), [reference index](docs/reference/README.md)
and the guides relevant to the change. Track unresolved dependencies in the
[qualification record](docs/qualification.md). Siblings and FieldCore-node are
read-only references. When adapting their conventions, record the source and
revision.

## Git: work on main until version 0

Routine commits and synchronization are authorized for completed implementation
and maintenance changes.

- Inspect status, staged changes, branch and upstream before edits. Fetch the
  configured remote and compare histories. Fast-forward only when safe and
  preserve local/concurrent work.
- Work directly on `main` during version-zero development. Create a branch only
  when the user asks for one. Checkpoint coherent verified units with their tests
  and docs. A no-change review needs no empty commit.
- The lead alone switches branches, stages, integrates, commits and pushes.
  Stage only task changes after reviewing the diff. Preserve unrelated work and
  shared history; avoid stash/discard, force-push and history rewriting.
- Sync means fetch, safely integrate if needed, push to the configured upstream,
  fetch again and verify equal commit IDs with zero ahead/behind. Resolve normal
  merge conflicts within task scope and rerun affected checks.
- Retain checked local work if access/network/protection or an unsafe conflict
  blocks sync. Report exact failure, local SHA and remaining action; retry when
  possible. A commit or fetch alone is not a completed sync.
- Record checkpoint IDs in the final handoff or next progress update, avoiding
  a self-referencing commit loop. Use actual configured repository/owner data.
  Release publication, fixture operation and sibling edits need their own scope.

## Verification and CI

Use `CONTRIBUTING.md` for the maintained verification entry points and
`test/README.md` for the registered host and consumer commands. Run the
affected checks and `git diff --check`. The reference and ledger tools verify
research records. Use the executing CTest suites for PHY behavior evidence.

ESP-IDF v6.1.1 (commit 051e4c4e) is installed side by side in `C:\esp\v6.1.1`. Run
`idf.py` only through `scripts\idf.cmd` (see `scripts/README.md`), with a short
build folder such as `C:\esp\build\<name>`. Never install ESP-IDF globally, run
Espressif's GUI installer or set `IDF_PATH`/`IDF_TOOLS_PATH` in Windows
settings: PlatformIO in `C:\pio` uses its own ESP-IDF 5.5 and has broken before.

Follow the parent CI policy for hosted verification. Preserve the existing push,
pull request and manual triggers, hooks and required checks. Record the exact
CI-tested revision and results. The historical implementation checkpoint is
linked from the [qualification record](docs/qualification.md#verification-records).

Inspect workflow definitions initially and when affected; reuse actual commands,
registered tests and pinned dependencies. Repeat checks for changed inputs,
failures or unresolved concerns. Keep assertions active in Release and register
real executing suites. Fix failures while preserving required behavior/tests.

Report host, portable/package consumer, SDK link, remote CI and physical evidence
separately as PASS/FAIL/NOT RUN/BLOCKED. Include actual environment, identity and
scope. A source review, fake backend or linked image proves its own layer.

Before tagging a release, check CI for every commit pushed for the release
and for the exact commit to tag. Fix each failure at its cause without
weakening checks, push the fix and tag only a commit whose complete CI run
passed. After pushing the tag, confirm its own CI run passes. If a run fails
before the release is published, fix it and move the unpublished tag to the
fixed commit. Report each failed run with its cause and fixing commit.

## Engineering requirements

- Maintain the framework-independent C++17 core and native ESP-IDF adapter.
  Qualify exact parts individually. Use the [feature matrix](docs/feature-coverage.md)
  and [register ledgers](docs/registers/README.md) to account for each documented
  procedure and its restrictions.
- Keep core public interfaces in `include/DP8382x/`, implementation in `src/`,
  SDK-only code in separate `esp_idf/` subdirectories, examples in `examples/`,
  tests in `test/`, and focused tools in `tools/`/`scripts/`. Create real behavior
  and useful contracts rather than empty scaffolding or successful hardware stubs.
- Use namespace/class `DP8382x`, PascalCase types, camelCase methods/fields,
  `_camelCase` private members and uppercase enum/constants. Follow the
  [API contracts](docs/api-contracts.md) for Status, health and lifecycle.
- Prefer simple explicit values, procedures and state switches. Share chip
  behavior and the example CLI; add abstractions/files for current responsibilities.
  Keep SDK headers, RTOS, allocation, platform clocks and logging outside core.
- Applications own board pins/address/clocks, controller setup, scheduling,
  synchronization, retry/recovery policy, network/EtherCAT stacks and power
  delivery. Reuse the supported ESP-IDF MAC/PHY framework with one executing
  owner per operation and explicit treatment of SDK state/partial effects.
- Serialize every access to a driver instance, including snapshots, under the
  application owner. Serialize complete indirect and RMW transactions across all
  bus participants. Release the controller lock before hardware waits/output.
  Guard raw selector and read-clear access through the same owner/collector.
- Use bounded terminal callbacks and aggregate deadlines. Anchor post-write
  waits to observed completion or a conservative later timestamp. Keep admission,
  controller lock, primary result and finite cleanup separate. Preserve accepted
  or uncertain effects on failure, cancellation and teardown.
- Maintain desired settings, observed values and configuration trust separately.
  Restore persistent owned state in a finite order; temporary diagnostic settings
  remain temporary. Follow exact mixed command/status access semantics.
- Give destructive event/counter evidence one collector, retaining consumed
  partial samples. Cached health/link/configuration views perform no I/O.
  Keep transport health, resolved link and application readiness distinct.
- Follow the [evidence method](docs/reference/README.md#evaluating-evidence).
  Compare actual pinned sources with exact-part datasheets, original tables and
  applicable clarification. Preserve numeric namespaces, access effects and
  timing qualifiers. Use independent literal tests and identified measurements.
  Keep unknowns explicit and update affected contracts when evidence changes.
- Preserve vendor payloads/provenance/hashes. Keep archives outside firmware and
  release packages. Use factual GPL references without copying implementation
  into MIT files; retain applicable notices for actually reused permissive code.

## Documentation, examples and tools

Use simple engineering language in code, comments, diagnostics and handoffs.
Write public Doxygen and meaningful procedure comments with each implementation:
units, legal states, ownership, side effects, output validity, errors and bounds.
Review README, CHANGELOG and affected guides with each change. Run the strict
Doxygen check for public documentation changes.

Keep examples application-owned and actually linked against the selected SDK.
The shared CLI provides strict input, bounded output and owner-routed feature
coverage. Python runners use finite sessions, explicit fixtures, actual firmware
identity, correlated outcomes and complete bounded artifacts. Preserve failures,
missing evidence and cleanup results in the verdict. Fixture actions require
identified authorized scope.

Use `library.json` as version truth, generating
`Version.h` and applicable manifests reproducibly. Keep firmware Git identity
separate. Ordinary consumers build without Git, Python, Doxygen or sibling paths.
For a release-version change, follow `scripts/README.md` and commit all changed
generated outputs with `library.json`. Test clean installed/exported consumers
and preserve required licenses. The supported paths for this execution are
portable CMake and native ESP-IDF on ESP32-P4 and ESP32-S31
(RMII). S31 evidence covers linked fixtures only. Hardware remains unmeasured.
PlatformIO is unsupported.

## Collaboration and completion

Use subagents for useful disjoint work or independent review. Assign outcomes,
writable/forbidden paths, shared contracts and acceptance cases. The lead owns
shared headers, architecture, progress, integration and Git. Reviewers are
read-only; use independent build directories and review every contribution.

Choose available models/effort by task: lightweight for mechanical inventories,
capable coding for implementation/tests/docs, stronger reasoning for silicon,
ownership/deadlines and independent review. Record a short rationale and use the
current model if selection is unavailable.

Review the final diff against the task scope, source evidence and acceptance
checks. Deliver affected tests and documentation with the working behavior, and
keep the coverage and qualification records current. Finish with the verified
commit, synchronization result and any remaining gates.

## Commit and pull request attribution

Credit human contributors for their work. Omit AI co-author trailers, AI-generated
signatures or sign-offs, generated-by footers, session links, and other AI
attribution from commit messages and pull request titles and descriptions.
