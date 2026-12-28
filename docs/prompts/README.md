# Prompts for the next driver changes

These prompts prepare DP8382x for its first consumers on ESP32-P4 and
ESP32-S31 boards with mirrored Ethernet pairs. Numbering continues
after the [80 original prompts](https://github.com/janhavelka/DP8382x/tree/fdf78f97948c3e97c116de21b2c7e84c44b68810/docs/prompts).
Each numbered file is one work order. Its starting assumptions describe the
code before the change. [SEQUENCE.json](SEQUENCE.json) gives AgentCore the
order and excludes prompts 81–83, accepted before the migration.

| Prompt | Result | Needs | State |
| --- | --- | --- | --- |
| [81](81-esp-idf-6.1.1.md) | The one pinned ESP-IDF release moves from v6.1 to v6.1.1 on ESP32-P4 | Nothing | Done |
| [82](82-esp32-s31-rmii.md) | The adapter supports ESP32-S31 over RMII and links there | 81 | Done |
| [83](83-port-mirror.md) | The driver enforces a board's port mirror and detects its loss | Nothing | Done |
| [84](84-usb-console.md) | The example console also runs on USB Serial/JTAG | 81 | Done |
| [85](85-board-profiles.md) | Both examples, the link fixture and the test runner fit the current P4X and S31 boards | 82, 83, 84 | Done |
| [86](86-consumer-handoff.md) | Consumers get a source list, open hardware cases and a commit to pin | 81, 82, 83, 84, 85 | Done |
| [87](87-audit-follow-up.md) | Correct restoration checks, document budget rules, cover portable headers and investigate Windows fixture failures | 86 | Done |

The [SDK update](https://github.com/janhavelka/DP8382x/actions/runs/51825465900),
[S31 acceptance](https://github.com/janhavelka/DP8382x/actions/runs/51859245972)
and [mirror implementation](https://github.com/janhavelka/DP8382x/actions/runs/51835135187)
passed CI at `a04eb1c`, `87263c6` and `1f628db` respectively.

## Run the queue

Select **All remaining prompts** in `docs/prompts`. Run one prompt at a time
on `main`. Read the full work order and both AGENTS.md files. Start only
when all prerequisites are Done. AgentCore handles commits and pushes.
Sessions leave the index to the lead and report missing external inputs
with the evidence needed to resume. A blocked prompt stops its dependents.

1. Check the existing implementation against the cited sources. Preserve
   correct work and run the applicable checks before each checkpoint.
2. In a fresh review, check the entire change from the original base.
   Verify each acceptance item on committed sources. If fixes affect a
   committed-source check, request another review after the checkpoint.
3. When only post-push checks remain, return `RESULT: CI_PENDING`.
   The lead verifies synchronization and every CI job on that exact SHA,
   then marks the row Done in a separate index-only commit. Verify CI on
   that push too before advancing or issuing a pin. Keep the final SHA,
   run URL, local evidence and open hardware cases outside Git.

## Rules for every prompt

- Prompts 81–86 used `cb6c4d6` as their reference. For
  [prompt 87](87-audit-follow-up.md#resume-from-the-december-28-review),
  resume the blocked review with subagents enabled. Keep `bd0015b` as
  the original AgentCore base. The audit used `d197838`. Find the code
  again before changing it. If a stated fact is no longer true, follow
  the source and say so.
- [AGENTS.md](../../AGENTS.md) governs Git, the pinned SDK wrapper, tests and
  documentation. Update the affected guides and CHANGELOG with each change.
- Run the applicable [local checks](../../CONTRIBUTING.md#local-verification),
  including the portable Release suite, the [pinned SDK host suites](../../test/esp_idf/host/README.md)
  for native changes and [archive checks](../packaging.md#source-archive-and-version)
  on committed `HEAD`. Record the tested revision, commands and results.
  Repeat affected checks after corrections. Never weaken a check to pass.
- Report host tests, linked images, package checks, CI and physical evidence
  separately. Keep board gates closed. Run only offline tests of the
  [hardware test runner](../hil-runner.md). No serial or fixture access,
  flashing, reset, power changes, release or edits to other repositories
  are authorized by this queue.
- The library has no release yet. Rename or remove a public name when that is
  clearer, and do not keep an alias.
