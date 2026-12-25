# Prompts for the next driver changes

These prompts prepare DP8382x for its first consumers on ESP32-P4 and
ESP32-S31 boards with mirrored Ethernet pairs. Numbering continues
after the [80 original prompts](https://github.com/janhavelka/DP8382x/tree/fdf78f97948c3e97c116de21b2c7e84c44b68810/docs/prompts).
Each numbered file is one work order. Its starting assumptions describe the
code before the change. Use this table for both manual and scheduled runs.

| Prompt | Result | Needs | State |
| --- | --- | --- | --- |
| [81](81-esp-idf-6.1.1.md) | The one pinned ESP-IDF release moves from v6.1 to v6.1.1 on ESP32-P4 | Nothing | Done |
| [82](82-esp32-s31-rmii.md) | The adapter supports ESP32-S31 over RMII and links there | 81 | Open |
| [83](83-port-mirror.md) | The driver enforces a board's port mirror and detects its loss | Nothing | Done |
| [84](84-usb-console.md) | The example console also runs on USB Serial/JTAG | 81 | Open |
| [85](85-board-profiles.md) | Both examples, the link fixture and the test runner fit the current P4X and S31 boards | 82, 83, 84 | Open |
| [86](86-consumer-handoff.md) | Consumers get a source list, open hardware cases and a commit to pin | 81, 82, 83, 84, 85 | Open |

The [SDK update](https://github.com/janhavelka/DP8382x/actions/runs/51825465900)
and [mirror implementation](https://github.com/janhavelka/DP8382x/actions/runs/51835135187)
passed CI at `a04eb1c` and `1f628db` respectively.

## Run the queue

Run one prompt at a time in this checkout. Select the first Open row whose
prerequisites are all Done. Read the whole file and both AGENTS.md files.
Keep the row Open across checkpoints, including while checks are pending.
If a required external input is unavailable, mark the row Blocked, record
the missing input and how to resume below the table, and continue eligible
independent work. If no row is eligible, keep the current number in the
handoff, set the phase to `idle` and distinguish blocked work from a finished
queue. The scheduler skips Blocked rows. When the input becomes available,
the operator can reopen the row between runs, sync the index and set the
private handoff to the first eligible prompt in phase `b`. Preserve the
starting revision and any work already checked for each unfinished prompt.

The scheduled Codex runner admits one phase or part of a phase per turn.
Its private handoff records the prompt, phase, starting revision, checks,
findings and next action. Follow these phases in order.

1. **b — Implement.** Check prerequisites against current sources, make the
   change and run focused tests. Keep unfinished work in this phase.
2. **c — Review.** Have a fresh reviewer check the full change against the
   work order and sources. Fix findings and repeat affected checks.
3. **d — Accept.** Check the committed work against every acceptance item.
   Record the tested SHA, local results, CI run and open hardware cases in
   the handoff. Check in any corrections separately and repeat review and
   acceptance as needed. Change the row to Done in a separate update to this
   index only. Verify CI on that push too before advancing or issuing a pin.

For scheduled runs the wrapper handles Git writes, synchronization and CI
lookups. The lead reviews the diff and requests a commit of named files.
The wrapper runs the portable Release suite for source changes and acceptance.
The lead runs the additional checks each prompt requires, including the
[pinned SDK host suites](../../test/esp_idf/host/README.md) for native changes.
Keep the final pushed SHA and CI result in the handoff outside Git.

## Rules for every prompt

- File and line references were read at `cb6c4d6`. Find the code again before
  changing it. If a stated fact is no longer true, follow the source and say so.
- [AGENTS.md](../../AGENTS.md) governs Git, the pinned SDK wrapper, tests and
  documentation. Update the affected guides and CHANGELOG with each change.
- Run the applicable [local checks](../../CONTRIBUTING.md#local-verification)
  on the working tree before requesting a checkpoint. The scheduled wrapper
  commits and pushes together. For checks that require a committed revision,
  such as the [archive checks](../packaging.md#source-archive-and-version),
  test the resulting `HEAD` before closing the prompt. Record the SHA and
  repeat affected checks after corrections. Confirm every CI job on the
  final commit. Never weaken a check to pass.
- Report host tests, linked images, package checks, CI and physical evidence
  separately. Keep board gates closed. Run only offline tests of the
  [hardware test runner](../hil-runner.md). No serial or fixture access,
  flashing, reset, power changes, release or edits to other repositories
  are authorized by this queue.
- The library has no release yet. Rename or remove a public name when that is
  clearer, and do not keep an alias.
