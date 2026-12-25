# Prompts for the next driver changes

These prompts prepare DP8382x for its first consumers on ESP32-P4 and
ESP32-S31 boards whose Ethernet pairs are wired mirrored. Numbering continues
after the [80 original prompts](https://github.com/janhavelka/DP8382x/tree/fdf78f97948c3e97c116de21b2c7e84c44b68810/docs/prompts).
Each file is one work order and nothing in it is implemented until its
acceptance checks have run. Done prompts describe the state before their change.

| Prompt | Result | Needs | State |
| --- | --- | --- | --- |
| [81](81-esp-idf-6.1.1.md) | The one pinned ESP-IDF release moves from v6.1 to v6.1.1 on ESP32-P4 | Nothing | Done |
| [82](82-esp32-s31-rmii.md) | The adapter supports ESP32-S31 over RMII and links there | 81 | Open |
| [83](83-port-mirror.md) | A board declares its port mirror; a contradicting profile is refused and a lost mirror is detected | Nothing | Done |
| [84](84-usb-console.md) | The example console also runs on USB Serial/JTAG | 81 | Open |
| [85](85-board-profiles.md) | Both examples, the link fixture and the test runner fit the current P4X and S31 boards | 82, 83, 84 | Open |
| [86](86-consumer-handoff.md) | Consumers get a source list, open hardware cases and a commit to pin | 81–85 | Open |

Do not run two prompts in the same checkout at once.

## Run a prompt

```text
Execute docs/prompts/<file> completely. Follow AGENTS.md and the parent
AGENTS.md, and read docs/prompts/README.md first. Finish with the prompt's
acceptance checks, the pushed commit and its CI result.
```

## Rules for every prompt

- File and line references were read at `cb6c4d6`. Find the code again before
  changing it. If a stated fact is no longer true, follow the source and say so.
- [AGENTS.md](../../AGENTS.md) governs Git, the pinned SDK wrapper, tests and
  documentation. Update the affected guides and CHANGELOG with each change.
- Run the local checks for the changed inputs from
  [CONTRIBUTING](../../CONTRIBUTING.md#local-verification) before pushing. Then
  confirm every CI job on the final commit. Never weaken a check to pass.
- Name each result by its layer: host test, linked image, package check, CI or
  hardware. These prompts produce no hardware evidence. No board may be
  flashed or powered without the user's approval for that board.
- The library has no release yet. Rename or remove a public name when that is
  clearer, and do not keep an alias.
