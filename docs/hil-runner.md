# Console protocol and evidence runner

`tools/dp8382x_hil_runner.py` uses Python 3.10+ and the standard library for
help, dry-runs, recorded streams and the compiled host fixture. Live serial
attachment also uses the optional pySerial 3.5 native backend. A serial PASS
records the specified console cases for one session. PHY qualification needs
its own fixture cases and evidence.

## Commands

- `dry-run` prints the selected plan and expected target. It starts no
  process and writes no evidence files. Successful plan printing exits 0
  with `executed: false`. Treat the plan as NOT RUN evidence.
- `run-fixture` starts the explicitly supplied compiled CLI fixture for
  `host` and `sim-mdio`. It sends one complete command at a time and writes
  a new evidence pair. The default nonce is generated for this run.
- `run-serial` attaches once to an explicitly identified, already-running
  console using the `passive` or `campaign` suite. Add `--dry-run` to validate and print
  the same plan and declarations without importing pySerial or creating files.
- `verify-transcript` reads a raw recorded stdout file and writes a new
  evidence pair. Supply the suite, expected target and the session nonce
  actually used in the recording.
- `verify-artifacts` reads an existing JSON and its sibling transcript.
  It checks the file receipt and case aggregate, then replays soak evidence
  and complete non-soak runs against the known plan. It leaves both files
  untouched.

All plan modes require `--suite`, `--target`, `--backend`, `--variant`,
`--interface` and `--address`. Use `--help` on the runner or a subcommand
for its options. For a first offline plan, run from the development checkout.

```sh
python tools/dp8382x_hil_runner.py dry-run --suite fixture-operations --target host --backend sim-mdio --variant DP83826I --interface RMII --address 1
```

`--out-dir` and a unique `--run` basename are required when creating
evidence. Names start with an ASCII letter or digit followed by up to 95
ASCII letters, digits, dots, underscores or hyphens.

## Offline fixture and replay

From the development checkout, run the [Release host configure command](../test/README.md#local-host-and-consumer-commands)
for `build/host`, then build just the fixture target as shown below. Use a fresh
`build/evidence` directory or select unused run names for each execution.

```powershell
& {
    $ErrorActionPreference = 'Stop'
    function Invoke-Checked($program) {
        & $program @args
        if ($LASTEXITCODE -ne 0) { throw "$program exited with code $LASTEXITCODE" }
    }

    Invoke-Checked cmake --build build/host --target dp8382x_cli_fixture
    Invoke-Checked ctest --test-dir build/host -R '^cli_hil_runner$' --output-on-failure --no-tests=error
    $fixture = 'build/host/test/cli/dp8382x_cli_fixture.exe'
    $session = @('--suite', 'fixture-operations', '--target', 'host', '--backend', 'sim-mdio', '--variant', 'DP83826I', '--interface', 'RMII', '--address', '1', '--nonce', 'fixture-demo')
    $runner = 'tools/dp8382x_hil_runner.py'
    Invoke-Checked python $runner dry-run @session
    Invoke-Checked python $runner run-fixture $fixture @session --out-dir build/evidence --run fixture-demo
    Invoke-Checked python $runner verify-artifacts build/evidence/fixture-demo.json
    Invoke-Checked python $runner verify-transcript build/evidence/fixture-demo.txt @session --out-dir build/evidence --run replay-demo
    Invoke-Checked python $runner verify-artifacts build/evidence/replay-demo.json
}
```

Omit the fixture's `.exe` suffix on POSIX. The original fixture receipt and
the offline replay receipt should both report `PASS (host protocol)`. Keep
each JSON and transcript together. Replay verifies the recorded stdout. The
original fixture verdict also accounts for the child exit and teardown.
A failed fixture launch or transcript
read gets an incomplete evidence pair after valid arguments and successful
reservation. Argument errors and output collisions return an error immediately.

## Suite selection

Use `--variant` to specify the expected board-declared grade. For DP83826I
and DP83826E the revision-1 ID words match within each operating mode.
DP83826AI and DP83826AE likewise share A114/A134 for BASIC/ENHANCED. The
runner checks the declaration even when the ID words match. For DP83825I
specify the [RMII clock role](#dp83825i-feature-campaigns). For DP83822I,
H, IF and HF specify the [copper medium](#dp83822-simulated-copper) or, on
IF/HF with MII or RMII, the [fiber medium](#dp83822if-and-dp83822hf-simulated-optical-refresh).

Live copper requires `--port-mirror normal` or `--port-mirror mirrored`
from the fixture record. A missing or unspecified value stops before opening
the port. A missing or contradictory firmware declaration stops at the
session handshake, before maintenance. Omit the option for fiber.
Earlier recordings without this field retain their original replay rules.
For an offline fixture, `--fixture-port-mirror` selects simulated wiring.
It defaults to the expected routing and can be set independently for
negative tests.

The runner applies the declared swaps to the case target, its readback
and the quality case CR3 words. It saves the complete verified entry
profile unchanged. For example, `owned-apply` on mirrored copper sends
`configuration apply an 9 symmetric auto 2`. On normal copper the flags
are 0. Forced profiles also retain robust crossover, giving 3 or 1.

After `pcs`, `hard` and `restart`, require `link_valid=0` in the reset
receipt and take a fresh `link read 15`. Compare `cr3 & 0x0060` against
`0x0060` for mirrored or zero for normal. Cached link data cannot prove
replay. A lost mirror withdraws initialization even when `cleanup_owed=0`.
With `--reinitialize`, the runner checks the stopped owner, transport,
slot and known desired profile before `connection initialize none`,
then reapplies and verifies the saved profile. Without that grant it
reports that the saved profile was not restored. The original failure
remains in either case.

For `10base-te`, a failed VOD readback assertion also triggers a cached
health check. The raw read can succeed while the returned word invalidates
initialization. The same grant and ownership checks apply before replay.
The failed VOD assertion remains in the verdict after a successful recovery.

The first evidence of mirror loss can arrive while checking a reconnected
peer or applying the saved profile. If the apply reports device invalidation
before any possible write, the runner can repeat the ownership checks,
reinitialize and try the saved profile once. This requires the same grant
and known intent. It cannot repeat a reinitialization already attempted.
The runner limits peer retries to leave room for restoration within 64
commands. A failed peer check stays visible even if the profile is restored.
A repeated campaign stops on the failure and keeps its status through cleanup.

The compiled A fixture holds Strap7 and Strap11 low. Its HARD reset reloads
the simulated interface and FLD controls before the driver replays owned
settings. The control cases check full register words, including the PHYSCR
defaults of 010Bh in BASIC and 0108h in ENHANCED, and distinguish pin 31's
raw 0002h status word from its route bit 0.

The `passive` plan checks cached owner/transport evidence and submits a
register write with a syntactically out-of-range value. The exact expected rejection
needs the specified status, detail and reason, plus matching usable
before/after settings, health, slot and unsaturated transport counts.
A recorded native example can use this suite when its background
traffic is quiesced and the observed counts remain unchanged.

`fixture-operations` adds the host-only `connection initialize none`,
the two-sample passive selftest and a final idle-slot check. The operation
must complete on its admitted token. At admission its deadline may be at most
5 seconds ahead of the firmware timestamp. Both selftest samples share one
deadline, at most 2 seconds ahead of each valid sample timestamp. A first
sample recorded at expiry leaves no time to start the second call. The final
sample and a frozen operation result can be recorded after the work finishes.
The host session uses a separate clock.

Persistent replay requires a current strap receipt for the declared part and
zero cleanup debt and a cleared temporary override. On DP83825I, SOR1 bit 3 and RCSR bit 7 must both match the
declared RMII clock role. A stale or contradictory receipt fails restoration
and retains the firmware's primary status. Missing terminal evidence or a successful cleanup
cannot erase an observed primary failure.

The `campaign` suite selects one case from the [hardware validation table](hardware-validation.md)
with `--case`. The session and wire identity, full entry/target/restored
profiles, resolved link, and bounded peer action declarations form one
evidence pair. The same case definitions drive the compiled fixture,
serial execution and offline replay. Missing compatible equipment yields
a retained NOT RUN case. A dry-run prints the initial handshake and the
conditional case definition. Later commands depend on the responses and
saved entry profile.

For a profile change, reset, optical refresh or feature stimulus, `primary`
records the operation's terminal status. A new stimulus needs a new result
and restoration proof. If its reply is lost, `primary` stays empty. A failed
case assertion identifies the failing step. A separate restoration failure
keeps the successful primary intact and makes the overall verdict FAIL.
If applying the saved profile first exposes `DEVICE_INVALIDATED`, that
failure becomes the case result even when authorized reinitialization and
restoration succeed. An earlier case failure still takes precedence.
An optical restart failure remains a failure if collecting the subsequent
sample is interrupted. The recorded sample and restoration can both be
incomplete.

Older manifests that attributed a guard, a cleanup reply or the simulator's
`UNSUPPORTED` application probe to the primary can fail replay. Preserve
the original pair and use `verify-transcript` with a new run name to
recheck a complete recording.

Diagnostic and control case IDs use the same suite and artifact schema.
Choose the exact BASIC/ENHANCED mode and MII/RMII binding from the
[feature fixture guide](hardware-validation.md#feature-fixtures). Case
selection in `run-fixture` enables the compiled fixture's synthetic
feature attestations. When a case needs owned settings, a fixed prelude
of up to eight typed commands installs them before the nonce. That traffic
is retained as an uncorrelated prefix. The case then independently verifies
the owned entry baseline in the correlated session. `commands` records
only the nonce and later requests. The 64-command ceiling includes reserved
prelude slots. A case may request up to four interventions. Each feature
command exchange has a two-second host ceiling inside its primary or
cleanup allowance. Closure has its own remaining allowance.

For example, select `--case loopback-digital` with the compiled RMII fixture.
`compliance-*` and `calibration-recovery` additionally require
`--reinitialize` for separate saved-profile replay after verified HARD exit.
After an autorun enable is admitted, restore the saved disabled policy even
if the failed request completed no writes. Autorun cleanup debt requires
`--reinitialize` and verified retained intent before no-reset replay and
the typed disable. Pins, quality and analog use their own known-intent
checks before the corresponding no-reset replay.
The host diagnostic/control cases prove their typed software paths, with
simulated inputs for packet errors, calibration, interrupt and wake status.
They cannot qualify the cable, signals, timing, packet generator, power or
wake behavior of a real board. Stock native feature cases are BLOCKED
before stimulus. Their instrument requirements and controlled procedures
are in the [feature fixture guide](hardware-validation.md#feature-fixtures).
Q1–Q19 labels identify qualification decisions. Use the actual registered
case name for runner execution. For example, `wol-magic` in the compiled
fixture can prove the replay and restoration checks, while Q3 also needs
a known packet and a measured wake level. Q4 has CLI access to LEDCR but
still needs a replayable case and a correlated physical MDIO trace.
[Physical decision cases](hardware-validation.md#exact-part-decision-cases)

The runner blocks an incompatible operating mode or interface before sending
the fixture prelude. A feature case samples the ordinary link before stimulus
and verifies the same link state, including partner ability when valid, after
restoration. A correlated reply with malformed feature payload fails the
primary assertion. The runner may still attempt a typed stop after checking
the owner, slot and transport. Primary and restoration outcomes remain
independent. Lost framing or boot continuity stops further commands.

For a compiled offline example, first build `dp8382x_cli_fixture`, then run:

```powershell
$opts = @(
  '--suite', 'campaign', '--case', '10base-te', '--target', 'host', '--backend', 'sim-mdio',
  '--variant', 'DP83826I', '--interface', 'RMII', '--address', '1',
  '--clock', 'simulated', '--console', 'host-stdio', '--baud', '0',
  '--firmware-prefix', 'abcdef0', '--operating-mode', 'enhanced', '--polling', 'exclusive',
  '--port-mirror', 'mirrored', '--board', 'compiled-fixture', '--authorization', 'offline-simulation',
  '--peer', 'simulated-peer', '--peer-profile', 'an-10-half', '--cable', 'simulated-cable'
)
python -S tools/dp8382x_hil_runner.py dry-run @opts
python -S tools/dp8382x_hil_runner.py run-fixture build/host/test/cli/dp8382x_cli_fixture.exe @opts --fixture-identity abcdef0 --out-dir build/evidence --run campaign-10base-te
python -S tools/dp8382x_hil_runner.py verify-artifacts build/evidence/campaign-10base-te.json
```

For an AI or AE core/link session, set both the expected and fixture variant
to the exact grade. For an E run, change the expected `--variant` in `$opts` to `DP83826E` and
add `--fixture-variant DP83826E` to `run-fixture`. Use a fresh `--run` name
and verify that pair. The compiled fixture binds I by default. Selecting the
simulated part and checking its reported identity are independent.

## Finite soak

Supply both `--soak-count` and `--soak-duration-ms` to repeat the selected
case in one nonce session. Both must be positive integers. Duration is a
single monotonic primary window of at most 120000 ms, starting before
provenance, reservation and setup. Each repetition rechecks admission and
the saved baseline. A cold boot can be observed once per session.
Using the offline `$opts` and fixture from the example above:

```powershell
$soak = @('--soak-count', '2', '--soak-duration-ms', '8000')
python -S tools/dp8382x_hil_runner.py dry-run @opts @soak
python -S tools/dp8382x_hil_runner.py run-fixture build/host/test/cli/dp8382x_cli_fixture.exe @opts @soak --timeout 15 --fixture-identity abcdef0 --out-dir build/evidence --run soak-10base-te
python -S tools/dp8382x_hil_runner.py verify-artifacts build/evidence/soak-10base-te.json
```

For count `N`, admission reserves `C = 1 + 70*N` correlated command
slots, including six measurement slots per case. It budgets two 1024-byte
records per command, another eight setup commands and one recovery reply.
The resulting `(2*(C+8)+1)*1024` bytes must fit `--max-bytes`. That same
capture limit covers ordinary console output and combined child stdout and
stderr at runtime. The JSON estimate includes base64 stderr, 32 KiB of
fixed metadata, 640 bytes per command and 12 KiB per iteration. The
capture and manifest ceilings are 1 MiB and 2 MiB. Dry-run reports each
product, including `planned_ms = N * duration_ms`, the sum of the individual
iteration ceilings before applying the shared window. Up to four
interventions per iteration fit the receipt budget. Runtime stops at the first applicable
count, primary deadline or fault.

For a compiled soak, `--timeout` covers setup through publication. After
reserving `--closure`, the runner sets aside one quarter of the remaining
time for restoration (up to 3 s) and another quarter for publication (up to
2 s). For serial it uses the declared session, cleanup and finalize limits.
Authorized restoration draws from one cumulative allowance. A later
iteration still uses the original primary deadline. A short or unknown
write, boot change or damaged record ends further case writes. A timed-out
full serial write at a clean boundary permits only the bounded continuity
handshake. A later response cannot complete the interrupted case.

If primary time expires between correlated commands after a mutation, the
case owner can use its remaining cleanup allowance for the guarded stop or
saved-profile restore. The receipt records the consumed record and intervention
counts in `cleanup_boundary` so replay can follow the same decision. The run
keeps its duration stop even when restoration succeeds. An outstanding write,
partial record or carrier failure prevents this transition. A stalled operator
prompt retires that console. The runner can still service independent PHY
cleanup, close the port and publish the observed results.

The `soak` receipt gives requested, attempted, terminally completed and
remaining iterations, the stop reason, the consumed record count, possible
unconfirmed write, compiled setup steps and elapsed host milliseconds
through carrier closure. A completed case can have a failing verdict.
Unstarted iterations retain their own NOT RUN row. Each measured group
includes its originating request number. Console queue/loss, all-source
MDIO frames, managed health and cached chip events have separate fields.
Native pump counters are null on the host fixture. The event mask identifies
retained source words. Validity, freshness and timestamp describe the last
complete aggregate. FCSCR contributes its low byte to the false-carrier sum.
A saturated hardware sample makes that sum a lower bound, while `saturated`
reports overflow of the software sum. RECR remains a raw word. Host capture
loss is recorded by `transcript.truncated`.

The verifier reconstructs the outbound prefix and every credited iteration
from the transcript and intervention receipts. Elapsed host time comes from
the run that wrote the pair. For `verify-transcript` it measures offline
processing time. Keep the original pair for the carrier timing evidence.
If publication fails, bounded diagnostics report known case and restoration
outcomes and the reserved result remains nonpassing.

Replay checks the command-specific setup effects before the nonce and the
last intervention even when it ends the case. A serial continuity claim
requires the fully written fresh nonce, its reply and the original boot,
request sequence and identity.

For offline replay of an intervention case via `verify-transcript`, pass
the original declarations and the captured `campaign.interventions` array
as `--interventions FILE`. It is bounded to 4096 bytes per requested case. `verify-artifacts`
reads the array from the existing manifest. The replay derives the expected
case, step order, actions, outcome and restoration from the case definition,
correlated records and acknowledgment receipts. A compiled fixture control
stays in the child harness. Serial intervention receipts are manual
declarations tied to an action, boot, preceding request and finite budget.
Enter the action and prompt code shown for that intervention. The code changes
even when cleanup repeats the same action. An acknowledgment at the deadline
is a timeout. If a late receive leaves an incomplete machine record, a
campaign closes the session without sending a resynchronization command.

## Live serial attachment

Supply an explicit local COM port on Windows or a local tty device path on
POSIX, a board or fixture identifier, and the record authorizing that attachment.
`--reset-silent` declares that open and close on this exact driver, port and
wiring are qualified to leave the device running. `--clean-input` declares
exclusive attachment while the firmware is at a clean CLI input line. Use both
only when the fixture record supports them. Firmware reports its build context
but has no per-board identifier. The operator links the board to the run.

`uart0` needs the firmware's actual baud rate. Qualify the bridge reset and
boot wiring, including drivers that assert or glitch DTR/RTS as they acquire
the handle. An image that reports `usb-serial-jtag` uses `--baud 0`, which
declares that baud does not apply on the wire. The driver receives a nominal
115200. Native USB control lines have their own reset behavior and require
separate open/close evidence. Both [board profiles](board-profiles.md) require USB
Serial/JTAG and no secondary console. Keep UART0 images off P4X because
GPIO37 and GPIO38 carry I2C even with the PHY disabled. USB host frames can
continue with no reader. After a gap or reconnect, requalify clean input
and start a new session. Queued bytes may belong to the previous one.
[Console limits](cli.md#console-service)

For an authorized P4X basic image, set `$FixturePort`, `$BoardId`,
`$AuthorizationId` and `$FirmwareRevision` from the fixture record. Confirm the
firmware's address, bus interface and console values before running.
For the first cold boot, use the case-specific options and preserve request 1
on the new boot. The passive example below is a separate session.
For S31 use `--target esp32s31 --board-profile s31`. Select
`--backend dp8382x_owner` for the raw owner on either board.
The physical `--board` identifier remains specific to the assembly.
[Cold-boot admission and observations](hardware-validation.md#first-physical-run)

```powershell
$serialPlan = @(
  'run-serial', '--suite', 'passive', '--target', 'esp32p4', '--backend', 'dp8382x_basic',
  '--board-profile', 'p4x', '--port-mirror', 'mirrored',
  '--variant', 'DP83826I', '--interface', 'RMII', '--address', '0',
  '--console', 'usb-serial-jtag', '--baud', '0', '--firmware', $FirmwareRevision,
  '--port', $FixturePort, '--board', $BoardId, '--authorization', $AuthorizationId,
  '--reset-silent', '--clean-input', '--out-dir', 'build/evidence', '--run', 'p4-passive-01'
)
python -S tools/dp8382x_hil_runner.py @serialPlan --dry-run
python tools/dp8382x_hil_runner.py @serialPlan
python tools/dp8382x_hil_runner.py verify-artifacts build/evidence/p4-passive-01.json
```

Install pySerial 3.5 in the Python environment for live runs. The runner
accepts only its platform-native Windows or POSIX serial backend. It reserves
the INCONCLUSIVE JSON and transcript before constructing a closed serial
object. It requests deasserted DTR and RTS, disables flow control, assigns the
port and opens once. The requested line states are software settings.
The OS acquires the handle before pySerial applies those settings, and
pySerial's own open sequence can purge queued bytes. The runner issues no
flush, drain, reset-buffer or break calls. Attachment itself has no reset or
power-cycle action. An explicitly selected campaign can issue the specified
CLI software reset after an admitted entry snapshot.
[pySerial 3.5 API](https://pyserial.readthedocs.io/en/latest/pyserial_api.html)

Attachment starts with `session <fresh-nonce>`. It needs no startup banner
and requires the matching reply and an explicitly verified firmware revision
or prefix. The cached before/after case requires a quiesced owner and usable
cached state. If a timely full write receives no terminal, the runner can
issue one new nonce query using its recovery allowance. A successful recovery
requires the same boot, full reported identity and the expected next request.
Late replies stay in the raw transcript. A fresh reply without an earlier
verified boot is recorded as unproven continuity. The run retains its original
failure either way. A short, zero or uncertain write leaves the input framing
unsafe, so the runner sends no further bytes. The passive suite has no firmware
restoration command. [Session handshake](cli.md#session-handshake)

| Serial option | Default | Scope |
| --- | --- | --- |
| `--session-timeout` | 30 s | Absolute monotonic budget from provenance collection through finalization |
| `--duration` | 20 s | Provenance, reservation, open, commands and receive tail, clipped to leave cleanup and finalization time |
| `--command-timeout` | 1.5 s | One write and its correlated response within the active budget |
| `--tail-timeout` | 0.15 s | Observe the stream after the last terminal without sending another command |
| `--cleanup-timeout` | 3 s | At most half for resynchronization, with the remainder available for close |
| `--finalize-timeout` | 2 s | Write, sync, hash and atomically publish the evidence pair |

All times are finite and at most 120 seconds. Cleanup and publication are
also clipped to their remaining session time. A single owner supervises
one daemon backend call at a time. Reads poll in chunks of at most 256 bytes
using a nonblocking driver setting. An empty read means idle. On Windows the
runner uses pySerial's positive write timeout to wait for the reported count
from one overlapped write. On POSIX it makes one nonblocking OS write to
pySerial's descriptor. A short count or a would-block error ends the session
without issuing another write. The absolute host deadline bounds either path.

The owner closes once after completed I/O, including a returned open failure if
a serial object was created. It never closes concurrently with a stalled I/O
call. A still-pending backend call is recorded as INCONCLUSIVE and the process
uses `os._exit(2)` after bounded artifact finalization. Console diagnostics on
this path use only remaining session time. Hard exit also avoids backend
destruction if a failed native close could run again. Use this runner as a
standalone Python command. The serial transport uses no child process.

## Protocol and limits

The decoder recognizes the schema-1 marker `@DP8382X` at column zero. A
record requires one space after the marker and fits in 1024 bytes including
CRLF. The decoder keeps only a bounded candidate across reads. It skips
ordinary echo, prompts and ANSI output as bytes. A malformed, duplicate-field
or unterminated candidate fails verification. The implemented suites require
the declared enums, widths and validity flags. [CLI schema](cli.md#schema-1)

The matching nonce establishes the boot and first request. Prior well-formed
unrelated traffic cannot establish that session. After synchronization,
each issued request must match the exact boot, request, command and
operation token. An admission only records progress. A duplicate or conflicting
terminal, including a late one during closure, invalidates the run. A machine
record that begins in received bytes before the next write ends live command
admission even if its delimiter is pending. Reboot, reordering, request
rollover and mismatched deadlines also fail correlation.
Admissions carry no cleanup result. Cached queries carry no command deadline.
Scheduled feature reads use the producer's 2-second bound. Scheduled writes,
starts, observations and resets use 5 seconds. Starts, observations and
resets require their admitted token when successful. Direct feature reads and
writes require a direct terminal. For operations with an admitted token, a
terminal delivered after expiry must carry the original token and deadline.
This also applies to the compiled fixture's setup commands. Clean stopped-owner, controller and slot
checks precede eligible restoration, with a separately verified feature exit.
The record clock may be unavailable, including throughout a passive run. A
valid timestamp cannot follow an unavailable clock within one boot. The offline
verifier consumes the bounded file through EOF.

`--timeout` bounds the child lifetime from launch in seconds, with a default
of 5 and a maximum of 120. `--closure` bounds the final drain to EOF and exit.
It defaults to 0.5 seconds, is at most 5 seconds, and must be shorter than the
aggregate timeout. For a compiled soak, `--timeout` also covers setup and
publication. On child failure the runner requests termination, then kills
if necessary and waits for the direct child in bounded steps. A failed teardown
is recorded alongside the original error. Stdout and stderr are drained
concurrently. A short stdin write ends the session without repeating the
command or writing its suffix. Fixture selection is an explicit executable
path. The runner launches the direct child without a shell.

`--max-bytes` accepts 1 through 1,048,576 bytes and defaults to the upper
limit. For a child it bounds retained stdout and stderr combined. For raw
offline input it bounds stdout capture, including ordinary text. Reaching
the limit with additional bytes marks the capture truncated. The verifier
also enforces the 1 MiB combined limit and a 2 MiB JSON limit.

`--firmware` requires an exact 40- or 64-digit lowercase hexadecimal revision.
`--firmware-prefix` explicitly requests 7–64 lowercase hexadecimal digits.
An observed abbreviated revision can prove only a prefix that fits entirely
within it. The receipt keeps the observed spelling and records the strength
as `exact`, `prefix` or `unverified`. A known expectation fails on
`unknown` or an incompatible revision. `--fixture-identity` is an optional
value reported by the simulated producer for host tests. Older schema-1
recordings may omit both `console` and `baud`. A recording with one of the
two is malformed. An explicit console or baud expectation requires those
fields in the recording. The runner records its Git revision and tracked
tree state separately from firmware identity. Host UTC timestamps and device
monotonic microseconds remain separate.

## Files and exit status

The runner exclusively reserves `<run>.json` with an INCONCLUSIVE
placeholder and `<run>.txt` for the raw stdout bytes. The finalized JSON
records the suite, target evidence and expected identity, fixture, UTC
timestamps, commands, case verdicts and primary/restoration outcomes. For
a subprocess, commands lists writes that completed before their deadline.
For a supplied legacy transcript, commands records the declared replay plan.
For a campaign transcript it records the validated request prefix derived from
the case and retained records.
The `stderr` field is base64 for the captured stderr bytes.

The runner flushes, syncs and closes the transcript before hashing it. It
writes and syncs a temporary JSON file and atomically replaces its placeholder.
Failed or interrupted finalization may leave the placeholder and captured
prefix, which remain nonpassing. An interruption before transcript reservation
releases the new placeholder. Offline verification checks JSON schema,
byte length, SHA-256 and verdict, and replays complete protocol evidence.
Keep the original filenames when moving the pair into an evidence directory.
The verifier derives the transcript filename from the JSON basename and
checks the run name stored in the JSON.

| Exit | Meaning |
| --- | --- |
| `0` | Verified console evidence PASS, or successful help or dry-run output. |
| `1` | FAIL asserted by a case or its restoration evidence. |
| `2` | INCONCLUSIVE, invalid input, or unverifiable evidence. |
| `130` | Interrupted execution. |

FAIL dominates incomplete evidence. INCONCLUSIVE includes blocked, skipped,
zero-executed, unfinished, corrupt and truncated evidence. PASS requires
complete closure and a passing executed case set with any required
restoration proved.

Serial JSON uses scope `serial_session` and adds typed fixture declarations,
console and baud applicability, requested control-line states, limits, write
attempts, open/close and resynchronization results. `commands` contains only
timely full writes. A stalled serial carrier exits with status 2. Schema 2 and
later retain a definite case or restoration FAIL through that exit.
With no known failure, a stalled carrier leaves the verdict INCONCLUSIVE.
`verify-artifacts` reports the stored verdict after checking it against the
evidence. Historical schema-1 serial manifests use their original rule for
single-session hard exits, which recorded INCONCLUSIVE even with a failed case.
Schema-1 soak manifests already gave failures precedence. New single-session
serial manifests use schema 3. Their `serial.case_rx_bytes` records how many
captured bytes reached the case decoder before teardown or nonce recovery.
Verification replays that prefix against confirmed commands and recorded
interventions, including when close stalls. For unfinished schema-2 single
sessions, verification uses the confirmed command prefix and recovery receipt.
Soak manifests keep their schema-2 consumed-record count.
The in-memory RX prefix includes ordinary
text and machine records. It is persisted after serial teardown, so abrupt
process loss can leave only an empty transcript or a partial prefix. If final
publication fails or misses admission to atomic replacement, the INCONCLUSIVE
placeholder remains. On a publication stall the runner allows up to 50 ms
to unlink its exclusive temporary file before hard exit. A forced process
kill or an unresponsive filesystem can interrupt that removal. Filesystem
operations already in the kernel may complete as the process exits.
After publication the soak allows 50 ms to print its verdict. If the host
console stays full, the process exits with the published result.

### Revision-4 feature fixtures

Use matching `--variant` and `--fixture-variant` values of `DP83826AI` or
`DP83826AE` with the compiled fixture. The runner selects mode-specific
settings and checks A readback, including clock and LED muxes, PHYSCR,
transmit controls and the EEE restart. Wake setup validates the disabled
detector baseline and its subsequent acknowledgement before the nonce.
Soak artifacts retain each setup command and its last confirmed state if
communication ends there. Native campaigns still require their independent
fixture grants. [Qualification cases](hardware-validation.md#feature-fixtures)

### DP83825I feature campaigns

Use `--fixture-variant DP83825I --variant DP83825I --operating-mode none`
with matching `--fixture-rmii-role` and `--rmii-role` set to `leader` or
`follower` for a compiled host campaign. Use `--reinitialize` when the
case requires separately budgeted restoration. The controls and diagnostics
modules declare their exact-part case sets. The campaign checks its entry
state and reads back the restored state. Wake setup and replay require
`match_word_mask=7` for plain DP83825I Magic Packet and `63` for Secure-ON.
Older plain-mode transcripts reporting 63 fail that check because they
accessed the password words. Replay uses the declared variant, role,
bounded commands and intervention receipts. A stock native feature
grant and the physical Q15 observations require board-specific evidence.

## DP83822 simulated copper

Use the same exact ordering grade for `--fixture-variant` and `--variant`,
specify `--medium copper`, and select MII, RMII or RGMII. For campaigns use
`--operating-mode none`. The fixture sets LED_1 mode 1 and uses the matching
strap literals at address 1. The runner can replay the correlated session
and grade-specific PHYIDR2, initialization and link evidence with
`verify-artifacts`. The simulated interface campaigns are `interface-mii`,
`interface-rgmii`, `interface-rmii25` and `interface-rmii50`. RMII campaigns
also require the matching leader or follower role. The cases restore their
baseline and check the saved field and frame receipts during offline replay.

DP83822 reset replay checks the returned strap words for functional LED_0,
copper mode, PHY address and MAC interface. When the session declares an
RMII clock role, the RX_DV straps must also encode that role on replay.
A campaign that may change
configuration also requires a saved profile the CLI can restore, including
valid fast-mode flags and peer confirmation.

## DP83822IF and DP83822HF simulated optical refresh

Use `--medium fiber` for the expected session identity and
`--fixture-medium fiber` for the simulated board declaration. Select MII or
RMII on IF or HF. `--fixture-boot-medium copper` requests software FX selection
after a declared copper boot. `--fixture-strap-medium` sets the simulated strap
independently. To check a specific board declaration during replay, supply
`--boot-medium copper|fiber` and `--sd-wired 0|1`. `--fixture-sd` models wired,
strap-selected SD on an FX boot.

The exclusive `fiber-refresh` campaign requires the host `sim-mdio` producer.
It captures the live CR2 and strap snapshots, checks the forced profile and
untracked ordinary link read, requests a 1000 microsecond digital restart refresh, and
checks the latch-low first sample, high second sample and operation token.
Replay requires the sample timestamp to follow admission by at least the
requested wait, precede the operation deadline and fall no later than the
terminal timestamp plus the simulated clock's one-microsecond lag.
It verifies the saved profile and released slot after the operation. All words
and results are simulated. Optical loss, signaling and drive measurements
require separate physical evidence. Copper feature and link campaigns report
BLOCKED for an optical declaration before issuing their first device command.

DP83822 diagnostic campaigns use the declared grade, interface and medium.
The compiled copper fixture supports loopback, BIST, manual and link-drop
TDR, ALCD, MSE, tuning, compliance and both local RMII repeater roles.
The autorun fixture drops its simulated link after the driver observes arming.
Cable replay checks the originating token, timestamps, raw words and separate
HARD exit. A failed command retains its partial sample in the transcript.
The `bist-analog` and `compliance-cable-break` cases end with inconclusive
restoration when an opaque write requires external disposition.
IF/HF `loopback-reverse` on FX checks the forced optical profile before
and after the session. Each campaign covers local software behavior.

## DP83822 optional controls

The host `sim-mdio` campaign records the declared grade, medium and interface.
On copper, `power-ieee`, `power-sleep` and `power-passive` require
`--power-record` identifying the independent clock and recovery arrangement.
They check BMCR, PHYSCR, BISCR and the 50/100 ms deep-exit selection on apply
and restore. Deep-power entry remains blocked pending a qualified exit.
For an active or passive sleep policy, the runner accepts either a normal
indication with BISCR[8] set or the selected sleep indication with the bit
clear. The cached state must match the preceding live observation.

The MII `pins` and `sfd` cases require `--cable` to identify the simulated
pad wiring. They restore the installed LED0 or TX/RX SFD profile. Copper
`eee` and `lpi` require `--peer`, `--peer-profile an-100-full` and `--cable`.
The MII LPI profile checks the external TX_ER route in both mux words and
checks that the rejected software stimulus used zero MDIO frames.

`wol-pattern` requires `--peer` and `--cable` identifying the synthetic
indication source and wake path. It checks all 64 filter octets, four ignore
masks, the offset, the owned event acknowledgment and baseline restoration.
It also runs on declared IF/HF fiber with an independently checked forced
optical profile. The simulated event exercises the collector and acknowledgment.
On-wire matching, LED and SFD timing, sleep current and LPI signaling require
separate physical measurements. Older saved declarations retain their original
campaign gates when replayed.
