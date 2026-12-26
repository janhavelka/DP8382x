# DP8382x hardware validation

## First physical run

**BLOCKED.** Both [board profiles](board-profiles.md) specify DP83826IRHBR
in ENHANCED RMII mode at address 0 with mirrored copper. The first intended
DUT is P4X. Its fitted silicon revision is unconfirmed. Keep both gates
closed until the assembly, rail source and measurements, RESET_N waveform,
clock stability, straps, USB console and exact bench authorization are
established. Check identity against the matching schematic and image.
Verify CR3 bits 6 and 5 after first configuration and every reset.

The first case after admission is **one cold boot**. Use the existing serial
plan with `--suite campaign --case cold-boot --operating-mode enhanced
--polling concurrent` for the running basic application. Take the prior boot
cookie from a separately identified earlier boot. Record the approved power
action under `--power-record` and supply the cookie with `--previous-boot`.
In the linked serial plan replace the passive suite and run name. Set
`--clock rmii-ext-50MHz` for the basic image and supply `--sdk` and `--tree`
from its build. Pass the full firmware Git revision to `--firmware`. Verify
USB Serial/JTAG with baud 0, board profile and fitted address. Record
the image digest, runner revision, board and cable IDs, peer port and its
independently read settings. Qualify exclusive, reset-silent attachment
at a clean input line before the power trial. Reserve
the new boot's first request for this case. Use a fresh run name and nonce.
[Serial plan and limits](hil-runner.md#live-serial-attachment)

1. Before power, document the initial power, reset, owner and partner states,
   the time limit for each action and the return-to-entry procedure. Include
   the basic image's automatic actions in the grant. It drives RESET_N,
   initializes and configures the PHY over MDIO, and starts Ethernet with
   DHCP. Its normal cycle then stops, restarts and stops the interface.
   Cover the resulting traffic on the named segment. Capture rails, stable
   XI and RMII clock, RESET_N at U5, strap levels and the first MDC/MDIO
   access together. Compare with the [exact-part readiness intervals](initialization.md#board-readiness-and-ownership).
2. Require distinct boot, request 1, matching session and local-board identity,
   raw ID1/ID2 `2000 A131` for the declared revision-1 ENHANCED unit,
   observed mode/address, initialized health and verified desired/observed
   configuration. Compare the returned profile, including both mirror bits,
   with the admitted board profile. The runner checks agreement between
   desired and observed settings. Retain the strap words and reset readback
   through their owners and correlate them to the trace. Record missing
   instrument or readback evidence explicitly. An unexpected ID or mode
   stops admission.
3. Keep the actual elapsed time and closure result. Restore externally changed
   power, peer and cable conditions under their own grant. Run
   `verify-artifacts` on the JSON, retain its matching TXT even on failure,
   and associate the fixture owner's capture references with the run ID.
   The console verdict covers its recorded assertions. Physical qualification
   also requires the independent measurements and proved restoration.

## P4X and S31 fixtures

Physical qualification has not started. The P4X fixture is the first
intended DUT. Qualify the S31 fixture independently with its own image,
assembly record and authorization. Follow the [board admission checks](board-profiles.md#before-board-admission)
and [common fixture rules](#common-fixture-and-owner-admission) for each.
Neither design record establishes the fitted silicon revision.

| Fixture | Required identification | Status |
| --- | --- | --- |
| P4X (`p4x`) | ESP32-P4NRW32X, `esp32p4` image compatible with the fitted stepping, REF_CLK input GPIO50 | NOT RUN |
| S31 (`s31`) | ESP32-S31-WROOM-3-N16R16V, `esp32s31` image, RMII set 1, REF_CLK input GPIO13, unique Ethernet MAC address | NOT RUN |

Both use U5 DP83826IRHBR, ENHANCED mode, address 0 and mirrored copper.
Keep separate results, raw captures and restoration records per board. Agree
on the limits, instrument uncertainty, observation window and stop conditions
before each case. The rows below include independent bench measurements
beyond the [runner cases](#case-table).

| Case | Required observations | P4X | S31 |
| --- | --- | --- | --- |
| First boot and identity | Follow the [cold boot procedure](#first-physical-run). Correlate rails, RESET_N, straps, first SMI, ID words `2000 A131`, profile, MAC and image identity. | NOT RUN | NOT RUN |
| RMII levels and clock margin | Measure the 25 MHz source and PHY-supplied 50 MHz reference at the receiving pad under load. Compare levels, duty cycle, skew and TX/RX setup and hold with both devices' limits. Record worst margins. | NOT RUN | NOT RUN |
| Bidirectional 100/full traffic | Confirm negotiated 100 Mbit/s full duplex at both ends. Capture identified traffic in each direction and compare sent, received, lost, duplicate and error counts over a [bounded interval](#packet-and-sustained-traffic-evidence). | NOT RUN | NOT RUN |
| PHY reset with MAC stopped | Close traffic and confirm owner stop and MAC stop before reset. Capture reference interruption and return, SMI silence, replay, CR3 and recovery before resuming the traffic check. | NOT RUN | NOT RUN |
| Link flaps | Repeat bounded unplug/replug cycles. Correlate peer loss/return with DOWN/UP, traffic gating, resolution, recovery times and final restored profile. | NOT RUN | NOT RUN |
| DHCP | With the basic image and an identified server, correlate the MAC, DHCP exchange, lease and netif address event within the window. Verify peer reachability separately. | NOT RUN | NOT RUN |

### CR3 after reset

On **each board**, record separate NOT RUN cases for cold power-on,
external RESET_N, BMCR PCS reset, PHYRCR HARD reset and PHYRCR RESTART.
Record the actual trigger, completion, clock readiness, initialization and
configuration or replay result for each [reset domain](device-behavior.md#reset-domains-and-readiness).
Keep the MAC stopped for deliberate PHY resets. External RESET_N requires
its own grant, waveform and owner invalidation. Do not infer reset defaults
from a read after replay.

After each configuration or replay, retain the raw Clause 22 CR3 word
at `0x0B` and the timestamp of a new, successful copper observation.
Use the stopped owner's `readLinkStatus` or the current framework poll
while running. Require `(rawCr3 & 0x0060) == 0x0060` for the mirrored
image. Bit 6 inverts polarity and bit 5 swaps pairs
([SNLS647I](reference/source/TI-DP83826I-E-SNLS647I.pdf), table 8-30).
Compare with the verified profile. Missing or stale evidence leaves the
case open. A mismatch closes traffic and requires [owner recovery](esp-idf.md#consumer-checklist).

### Wrong-mirror experiment

**NOT RUN.** This separate manual case requires explicit approval for
the identified mirrored board, test and restoration images, peer, isolated
segment and finite trial. First record a working mirrored baseline. Keep
the cable, peer, crossover mode and advertisement fixed. Use a dedicated
test image declaring `PortMirror::UNSPECIFIED` with `swapPair=false` and
`swapPolarity=false`. Confirm a fresh CR3 mask value of zero. Record
whether link resolves at both ends, how long it takes, the actual mode
and whether identified frames pass in both directions. Report either
outcome without assuming the link must fail.

Keep the driver and runner checks intact. The normal campaign requires a
declared routing and cannot run this experiment. Stop the trial even on
failure, restore the approved mirrored image and verify its identity,
both CR3 bits, link and traffic against baseline before reconnecting.
Record restoration separately. If it cannot be proved, leave the port
isolated and down.

## Boot, link and recovery case inventory

Every physical row below is **NOT RUN**. Set a finite observation window,
attempt count and pass limits before stimulus. Record actual times and counts.
A typical FLP interval gives no maximum time to resolve link. For each
mutation preserve the primary outcome, possible effects, cleanup allowance
and independently verified return to the entry profile, peer and owner state.
The [case table](#case-table) gives the implemented runner selectors.
Compare each target profile with the required wiring before running it.
For copper supply `--port-mirror normal` or `--port-mirror mirrored`
from the fixture record. The runner binds the firmware declaration before
maintenance and uses it for AN, forced modes and cable or peer faults.
Use `--port-mirror mirrored` on both boards. Check the [recovery rules](hil-runner.md#suite-selection)
before granting reinitialization.

| Case and scope | Required comparison and disposition |
| --- | --- |
| P4X and S31 startup and resets | After cold boot, verify the board-specific owned profile. Run `pcs`, `hard` and `restart` separately in qualified maintenance. Record issued/effective reset kind, acceptance, completion, replay and fresh readback. An external RESET_N trial needs its own grant and waveform. Recheck [CR3 after reset](#cr3-after-reset), straps, link and peer after each applicable reset. |
| Q5 hard reset | On an instrumented strap-change fixture, record entry straps and SOR words, the identified eligible strap and the changed level at sampling. Time PHYRCR bit 15 write completion to first allowed poll and first valid management read. Preserve failed reads, bit clear, ID and new SORs. Exclude all bus participants during the HARD quiet floor. Internal release time is unknown. ENHANCED Strap1/6 are excluded from relatch. Restore the strap and verify the corresponding reset/readback. |
| Policy and recovery | Run `100-full-only`, `wrong-policy`, `absent-peer`, `no-common`, `unplug-replug`, `peer-reset` and `bounded-recovery` on compatible setups. A restricted 10/half peer tests rejection separately from the drive profile. For incomplete AN, record fresh samples showing AN incomplete inside the window and independently confirm peer behavior. A link-down sample alone leaves that case unproved. Use a bounded repeated `unplug-replug` soak for flaps. Record each intervention, observed down/up, recovery duration and iteration restoration. |
| Generic copper | Use the separate 10BASE-Te, AN and matched forced 10/100 half/full rows on a peer supporting each setting. Record both ends' settings and actual line mode. The production board policy remains 100/full. |
| Q10 next page | Require an NP-capable configurable peer. Capture both sides' base/next pages, toggles, acknowledgments, epoch end and local ANAR NP clear. Initiate a separately observed re-AN, verify ordinary base-page resolution with no stale payload, then restore both advertisements. A serial terminal alone cannot establish what the peer received. |
| Q11 forced mode and mirror | In BASIC and ENHANCED with AN strapped off, compare BMCR[13,8] with independently observed line speed/duplex. Capture raw PHYSTS for each software-forced mode. Require CR1[5] = 1 throughout those forced trials, including manual MDI and MDIX, and compare the selected routing with actual line behavior. Separately test CR3 `0x0060` with automatic PHYCR crossover on identified straight/crossed wiring. Record partner and effective MDI/polarity. Use the typed configuration owner and verify restoration. |
| Controlled MDIO fault | Requires an approved reversible management-path fault, an independent clock/trace, a bounded owner and a known recovery path. Record last good frame, injected and released fault, read/write uncertainty, transport status, link validity and recovery deadline. Verify owner reuse and actual configuration after release. Cable disconnection exercises a different case. |
| Q13 P4 STOP and RX | Under bounded flaps/RX load, observe admission fence before MAC stop, MAC remains stopped, STOP delivery to the intended netif, and resource retention. Test repeated stop and a separately initialized never-started MAC. Record native result, possible SDK effects, callback/queue status, late RX and timeout separately. Retain driver, MAC, glue, mediator and callback context through boot. Reusable teardown under load requires prior software closure of `native_rx_quiescence`. Zero callbacks, repeated success or a stress run cannot authorize deletion or stub substitution. |
| Q14 IF/HF FX | Use an identified IF or HF and optical partner, observing each grade separately. Compare BMSR and SD on loss and return, with SD active/inactive. Admit the disruptive PHYRCR `0x4000` refresh only in maintenance. Bound the wait and retain both collector BMSR reads and raw PHYSTS, plus independent endpoint evidence. Restore the initial optical conditions. The existing `fiber-refresh` selector admits simulation only. [Optical fixtures](#dp83822if-and-hf-optical-fixtures) |
| Q15 DP83825I | Preserve both ID words and revision. SNLS638C specifies `2000 A140`; TI Linux labels A150 as I. Quarantine a mismatch. Correlate single-collector `0x000C` and MISR latch samples with repeatable external events. Independently measure pin 2 on a declared Leader across a separately admitted `0x0305` mux change with a clock-loss recovery route. For Secure-ON at `0x04A5..7`, check matching and nonmatching synthetic packets, indication and restoration on the same board. [Q15 fixture evidence](#dp83825i-q15-fixture-evidence) |

### Packet and sustained traffic evidence

Use the raw example only on a dedicated admitted segment. Compare the
owner's RX handoff and opt-in TX DMA acceptance with independently captured
frames. Record direction, EtherType, source, destination and payload from
the wire capture. The stock RX owner counts frames by EtherType at handoff.
It tags frames when it admits them to the queue. An SDK callback delayed
across a stop can therefore admit a frame in a later generation. For an exact
payload claim, instrument the application handoff, correlate the frame with
its wire capture, and compare the lengths and the full payloads at both
points. A digest over the same payload bytes at each point also supports
the comparison. Record application queue drops. Stop the sender,
release the session, quiesce queues and verify the entry settings.
[Raw owner](../examples/esp_idf/owner/README.md)

For ordinary IP traffic use a local wired peer, the basic application, a
verified 100/full link and its assigned address. Schedule the trial within
one uninterrupted running interval. For example, admit ten 32-byte ICMP
echoes, one per second, with a 500 ms reply limit and a 15 s overall limit,
within the example's second 20 s interval. Start only after address and peer
readiness with the full trial window left. Predeclare ten distinct matching
requests/replies and zero lost or duplicate as the pass limits. Record actual duration,
sent/received/lost/duplicate/error counts from the peer, capture and time
both directions, and record available PHY error-counter deltas and their
validity through the collector. Keep link, DHCP and IP outcomes separate.
On expiry record the partial count. Stop the probe, verify owner phase,
traffic cessation, profile, peer and cable restoration. Associate the peer
and capture observations with the console run. The runner has no sustained-IP
selector. This case needs an independently timed packet source and observer.
[Ordinary Ethernet application](../examples/esp_idf/basic/README.md)

## Device-specific admission

DP83825I Q15 needs an identified board for each measured role. Record the
actual package, ID words, SOR1[3], RCSR[7], XI and pin 2 rate and direction,
plus RESET_N, first idle MDC cycle, first access and negotiated link. Capture
the 25 µs reset pulse, 2 ms reset-to-SMI and 50 ms POR intervals, including
the stable-clock margin when XI arrives late. Measure pin 2 under each
approved isolation/mux/power change and follower setup timing with the paired
RCSR/0042 settings. For a managed DP83825I repeater, confirm that both
identified PHYs receive the same external 50 MHz clock at XI and capture
their simultaneous external reset. These physical observations remain pending.

For each of DP83826AI and DP83826AE, retain the BOM grade, ID1/2, revision,
mode, address, SOR1/SOR2 and live RCSR before testing. Record POR/RESET_N,
the reference clock and first allowed SMI edge. Measure 10/100 link outcomes,
both RMII clock roles, pin 30 PLL/recovered clocks with a known partner and
isolation effects on dependent clocks. For MII FLD capture Strap11, CR3,
0117, 0131, the single collected FLDS word, fault stimulus and independently
timed link loss. Qualify baseline-wander and EMC conditions separately for
each identified board. AI and AE physical results are pending. [Procedure
vectors](registers/dp83826a-procedures.json)

The campaign runner implements the cases below through the shared CLI. The
compiled host fixture, offline replay and injected serial backend exercise
those routes in software. Physical execution requires an identified, approved
fixture and the independent observations specified for each case. The runner
records declared board, wiring, power sequence, cable and peer identifiers
alongside the assertions it executed.

The original DP83826I and DP83826E use the same revision-1 BASIC and
ENHANCED IDs. Record the ordering grade from the fitted part or assembly
record and require the same declaration in the console handshake. Each
grade needs its own identified fixture for physical qualification. The
two RMII examples declare the intended I. [Device declarations](variants.md#software-admission)

## Common fixture and owner admission

Record the fitted part number, board/netlist revision, silicon ID and mode,
MII/RMII wiring, address, reference clock, firmware revision, console and
authorization. Verify supplies, magnetics, differential pairs, RESET_N,
MDC/MDIO and straps against the board schematic and the
[initialization waits](initialization.md#board-readiness-and-ownership).
Supply an unmodified mandatory VOD initialization profile for the VOD cases.
Qualify console open/close and exclusive attachment separately. Both boards
still require supply, reset, clock and strap measurements.

Use `--suite campaign --case ID` with `--operating-mode basic|enhanced`,
`--polling exclusive|concurrent`, `--board`, `--authorization`, verified build
identity, clock and console settings. If a peer is required, supply its
identifier, exact `--peer-profile` from the table, and the cable identifier.
For `open`, record the deliberately disconnected topology under the same
fixture authorization. Keep peer settings, bench wiring and authorization
records with the run. The cited sources define the accepted exact-part
IDs and the distinction between advertisement, partner ability and observed
resolution. [Identity](identity.md) · [Link observation](link-observation.md)

For the basic example, stop the application and confirm maintenance, no
traffic and no shutdown or retirement. For the owner example, release any
raw session, then stop and check the maintenance phase and fence. Use a
fixture record that establishes exclusive polling for the whole-bus delta.
The campaign blocks this delta assertion with concurrent polling because
the current CLI has whole-owner counters. A cold-start observation may use
concurrent polling and leaves whole-bus delta unasserted. Source-proved
inapplicable combinations such as DP83826I/E RGMII remain outside the case
matrix. Missing compatible equipment yields NOT RUN. Missing INT wiring
or a missing supported owner/evidence route yields BLOCKED. Poll-based rows
remain eligible without INT wiring.

## Case table

Every row starts with the correlated session and the common cached checks
below. `A N P` denotes `configuration apply an N P auto flags` with flags
0 for normal or 2 for mirrored. `F S D` denotes `configuration apply forced
S D auto flags` with robust crossover, flags 1 for normal or 3 for mirrored.
For `pcs`, `hard` and `restart` take a new `link read 15` after replay and
compare only `cr3 & 0x0060` with the declared routing.
The table gives measured/asserted outcomes separately from the required
fixture declaration. Every mutating row independently verifies and restores
the entry profile using the procedure below.

| Case ID | Minimum fixture / peer profile | Commands and evidence beyond the common checks |
| --- | --- | --- |
| `observe` | Declared board, exclusive stopped owner, qualified console | Bracket the cached group, perform `registers write c22 24 65536`, require exact range rejection and replay the whole cached group. Require equal state and unchanged, unsaturated frame totals. |
| `fiber-refresh` | Declared IF/HF MII or RMII optical profile and exclusive maintenance owner | Record profile and tracking state, issue one admitted restart with a bounded wait, retain both BMSR words, then verify restoration. Q14 requires the module and independent endpoint measurements. |
| `cold-boot` | Authorized power and boot record, known prior boot cookie and qualified console after board waits | Declare `--power-record` and `--previous-boot`. Require a distinct boot, first request, ready initialized health, accepted identity and equal VERIFIED desired/observed profile. If the application is already stopped and in maintenance, exclusive mode adds `registers read mmd 31 0x030E`. A running application requires concurrent mode, which uses cached evidence. Supply separate instrument records for rails, clock, RESET_N and POR timing. |
| `int-pin` | Wired INT_N and identified edge instrument | GPIO48 on P4X and GPIO1 on S31 are input only. Physical edge capture remains BLOCKED. Physical pin stimulus and instrument procedures belong to diagnostic qualification. |
| `owned-apply` | Stopped board with an owned, verified profile | `A 9 symmetric`; verify and read back all target profile fields, then reapply and verify the saved profile. |
| `pcs` | Same as owned-apply | `recovery reset pcs`; require requested/effective PCS, required/accepted/complete reset and replay, then verify the unchanged entry profile. |
| `hard` | Same as owned-apply, board qualified for the reset route | `recovery reset hard`; require requested/effective HARD and its own acceptance, completion and replay, then verify the saved profile. |
| `restart` | Same as owned-apply | `recovery restart`; require circuitry RESTART acceptance, completion and replay, then verify the saved profile. |
| `10base-te` | `an-10-half`, 10 Mbit/s copper peer and cable | `A 1 none`, `link partner 1`, then `registers read mmd 31 0x030E` must return DEVAD 31, offset 782 and 19008 (0x4A40). Electrical waveform claims require suitable instruments. |
| `100-full-only` | `an-100-full-asym`, restricted 100/full AN with asymmetric pause only | `A 8 both`, `link partner 8`; enforce exactly local mask 8, qualified peer mask 8, 100/full and local RX pause enabled/TX pause disabled. |
| `an-10-half` | `an-10-half`, restricted 10/half AN | `A 1 none`, `link partner 1`; require mask 1 on both sides and resolved 10/half without qualified pause. |
| `an-10-full` | `an-10-full`, restricted 10/full AN | `A 2 none`, `link partner 2`; require mask 2 on both sides and resolved 10/full with both pause directions off and validity present. |
| `an-100-half` | `an-100-half`, restricted 100/half AN | `A 4 none`, `link partner 4`; require mask 4 on both sides and resolved 100/half without qualified pause. |
| `an-100-full` | `an-100-full`, restricted 100/full AN without pause | `A 8 none`, `link partner 8`; require mask 8 on both sides and resolved 100/full with both pause directions off and validity present. |
| `forced-10-half` | `forced-10-half`, matched 10/half forced | `F 10 half`, `link read 1`; require current 10/half with AN disabled and no qualified AN advertisement, partner or pause. |
| `forced-10-full` | `forced-10-full`, matched 10/full forced | `F 10 full`, `link read 2`; require current 10/full with AN disabled and the same withheld AN evidence. |
| `forced-100-half` | `forced-100-half`, matched 100/half forced, extension disabled | `F 100 half`, `link read 4`; require current 100/half and the same withheld AN evidence. |
| `forced-100-full` | `forced-100-full`, matched 100/full forced | `F 100 full`, `link read 8`; require current 100/full and the same withheld AN evidence. |
| `absent-peer` | `open`, confirmed open connection | `A 8 none`, `link read 8`; require down and successful management, with no resolved or qualified peer/pause data. |
| `wrong-policy` | `an-10-half`, restricted 10/half AN peer | `A 9 none`, `link read 8`; require current 10/half, policy mask 8 and `wrong_policy`. |
| `no-common` | `an-10-half`, no compatibility or fallback mode | `A 8 none`, `link read 8`; require down or pending AN and successful management. Lack of common ability comes from the declared peer restriction and observed local mask. |
| `unplug-replug` | `an-100-full`, removable copper cable | `A 8 none`, `link read 8` up, then identified `unplug`, down, `replug` and bounded fresh up observations. |
| `peer-reset` | `an-100-full`, independently controllable peer with reset hold/release | Same profile and observations as unplug/replug, with `hold-peer-reset` and `release-peer-reset` on the peer. |
| `bounded-recovery` | `an-100-full`, removable cable and peer with observable reacquisition | Same bounded unplug/replug sequence. The compiled fixture delays relink to exercise another fresh acquisition attempt. |

The common sequence is `session`, `cached transport`, `local board`,
`capabilities`, `connection identity`, `cached health`, `cached operation`,
`cached settings`, `cached link`, `application status`, `cached transport`.
The runner correlates both identity records to the expected build/board
context and checks literal accepted active-mode ID fields, copper
capabilities, initialized management, idle slot and reusable controller.
The compiled host fixture reports that application status is unsupported.
Mode/fault cases bracket live observations with health snapshots and require
successful management with unchanged failure totals. An unresolved or
physically down link cannot on its own invalidate transport health.

## Bounds, stopping and restoration

Each command is sequential and uses the host exchange bound and its CLI
budget. The campaign issues at most 64 commands and accepts at most four
typed external-action acknowledgments. Each live link wait allows at most
eight attempts and three seconds of device time from the first terminal.
On declared copper the cleanup peer wait reserves 11 commands for the
owner checks, possible health probe and verified profile restoration.
With reinitialization authorized it reserves 17 to cover an invalidated
apply, fresh owner checks, desired readback and initialization.
A correlated `BUSY/OBSERVATION_CHANGED` with no usable sample counts as an
attempt. A down sample may still report completed AN while withholding
current resolution, partner ability and pause. Serial retries space live
polls by 250 ms, limited by the aggregate budget.
An intervention acknowledgment must echo the action and the current prompt
code before `--intervention-timeout-ms` expires (default 10000, maximum
20000). The remaining stage allowance can shorten that deadline.
Responses declare completed actions. Timeout,
decline, application denial and failed observations stay visible.

Before mutation, read `configuration desired` and `configuration observed`,
then run `configuration verify` and re-read both. Require complete, matching,
replayable VERIFIED profiles and an idle slot without debt or temporary
state. For profile cases retain target apply admission, terminal response,
verification and readback before any restore. For reset cases keep the exact
reset receipt and independently verify the unchanged entry profile.

On primary failure stop the main sequence. If a peer intervention may have
changed starting state, recover the declared entry cable/peer condition
and require fresh resolved evidence for peer recovery. A known reusable
owner can still restore and verify the saved profile if peer recovery fails.
The case retains the peer failure. If operation framing or owner continuity
is lost, retain the available evidence and stop issuing restoration commands.
An incomplete restoration stays unproved. Under the separate finite cleanup
allowance a known reusable owner may reapply the saved entry profile,
verify it and read it back. A lost mirror can leave the PHY uninitialized
with no cleanup debt. In that case preserve the failure and report no
restoration unless reinitialization is authorized. Both that recovery
and cleanup debt require the separately authorized
`--reinitialize` option and a current desired profile matching the saved or
selected target. The cleanup route is `connection initialize none`, followed
by explicit saved-profile apply, verify, and readback. Check the final
slot, application state and management health.
If the saved apply itself reports device invalidation before any possible
write, repeat the guards and check for an idle slot without debt before
the authorized replay. Allow at most one reinitialization during cleanup.
Keep an unsuccessful peer recovery separate from verified PHY settings.
An initialization replay of changed intent alone cannot prove restoration.
The application was admitted stopped and remains in maintenance. An
application owner chooses any later start after checking current readiness.

For a repeated campaign, the fixture authorization must cover the named case,
the requested repetition count and the whole maintenance interval. One boot
and one serial attachment cover the run. Review each iteration's saved-state
readback, cleanup verdict and counter snapshots. Loss of the session after
a write can leave the PHY or peer changed. Record the unconfirmed command
and the last proved restoration step before deciding on a separately
authorized recovery. The remaining iterations stay unattempted.

On primary expiry at a clean boundary, inspect the separate restore verdict.
The saved profile or held stimulus can have a verified exit even though the
iteration stopped early. If an operator prompt stalls, its action remains
uncertain. Subsequent prompts on that same console cannot attest recovery.

To exercise these paths offline, run the two-iteration compiled example and
replay its exclusive artifact pair. The interruption tests inject loss during
setup, admitted operations, peer actions, restore/readback and publication.
The firmware fixture also services a held TDR through a stalled output queue
and stops watch/stress with the actual partial count.
[Finite soak commands and limits](hil-runner.md#finite-soak)

## Feature, medium and timing qualification

**BLOCKED. Physical cases executed: 0.** The following inventory and the
[diagnostic and control case tables](#feature-fixtures) define the campaign.
The first candidate after [board admission and cold boot](#first-physical-run)
is Q4 on one identified DP83826IRHBR, revision 1 ENHANCED, copper RMII.
It needs a maintenance owner, permission to change the common blink rate
on all affected LED outputs, and a decoded MDC/MDIO trace.
The CLI supports the Q4 reads and masked update. A Q4 runner pair still
needs a registered plan to replay the requests, observations and restoration.
Other independently admitted fixtures can run their own rows. Record the
ordering grade, package, revision, interface, medium and clock role for
each result. The original I/E, revision-4 AI/AE, 825I and each 822 suffix
have separate profiles. The stock native feature runner stops at admission.
An independent bench case needs an owner and acquisition route qualified
for its exact operations. The simulated selectors specify software coverage.

### Case envelope

Before each trial, bind one case and attempt to the runner revision, exact
firmware Git/tree and image digest, SDK, console transport **and baud**
(including applicability), boot cookie, nonce, request IDs and operation
tokens where issued. Identify DUT/peer, ports, cables/terminations, probes,
instrument model, calibration, bandwidth, sampling rate, thresholds, trigger,
timebase and measurement uncertainty. Record the trace storage ID and the
common trigger or timed bus edge that aligns it to the request.

Start with the MAC fenced, conflicting pin users released, entry link and
owned settings read back, one destructive collector and a saved peer/fixture
configuration. Use one attempt per listed stimulus, termination, direction
or strap combination. Unless the row needs a separately budgeted procedure,
plan a 30 s session with at most 20 s active, 3 s cleanup and 2 s finalization.
For long acquisitions, freeze a sufficient finite bound and sample count
for each trial, including stop and restoration, **before** admission.
These are session budgets. Apply the exact-part electrical limits separately.
Retain timeouts, partial raw words and any uncertain writes. Stop the
stimulus, execute the authorized recovery under its own budget and verify
entry profile (including mirror bits), clocks, route, observer, link,
peer and cable before releasing the MAC. Record primary and restoration
verdicts independently. Failed or unproved restoration precludes PASS.

Keep exactly the runner's `<run>.txt` and `<run>.json` per attempt, with a
fresh name for each retry. Replay the JSON with `verify-artifacts` to check
schema, transcript length/SHA-256, correlations and worst-case verdict.
Keep calibrated raw traces and independent measurements in the instrument
record referenced by the run, including failed and interrupted attempts.
The physical verdict also requires the measurements specified below.
[Runner artifact contract](hil-runner.md#files-and-exit-status)

### Exact-part decision cases

Each row is **NOT RUN**. Register literals such as 04D1, 108B, 1981 and
1181 are hexadecimal. The literals apply to the original DP83826
unless a different exact part is named. The source and interpretation are
in the [TI feature tables](reference/library-ti-features.md).

| Case | Fixture, stimulus and deciding evidence |
| --- | --- |
| Q1, EEE wire offsets and peer | Run the [two separate Q1 trials](#q1-wire-probe-and-peer-trial). The no-partner probe has a restricted read set. The partner trial needs an EEE-capable peer and sole destructive collector. |
| Q2, forced TX LPI | With a resolved 100/full EEE peer, drain/fence TX and pre-arm a line or peer LPI observer. Confirm the request at 04D1 (expected 108B for the selected profile), independently observe TX LPI and exit after the typed stop. Measure first permitted traffic and peer receipt after wake. At 100 Mbit/s the datasheet gives nominal sleep 210 µs, quiet 20 ms, wake 36 µs and refresh 200 µs. A guaranteed wake deadline needs its own bound. |
| Q3, WoL level and reset | With an admitted level output and captured matching Magic Packet for 11:22:33:44:55:66, verify assertion. Capture the actual RXFCFG1 neutral write 1981 then acknowledge write 1181 while probing the level. An unchanged configuration can skip the neutral write. If it is absent from the capture, that observation remains open. If neutral clears the level, stimulate again before testing acknowledgement. Record bit 0 separately across identified resets. Use a nonmatching control, a known packet source and the single RXFS/MISR collector. In pulse mode measure each selected width at the loaded pin (8/16/32/64 cycles at 125 MHz). Record raw RXFS[7] on a known SFD error. Programming an SFD detection control is BLOCKED pending exact-part TI clarification of the RXFCFG1[13] reference. Keep reserved bit 13 untouched. |
| Q4, LEDCR alias | Read direct and indirect LEDCR before changing the common blink rate. Stop before writing if the stable fields disagree. Capture the locked MMD update and both readbacks. Restore through MMD from its own entry value and verify both routes and managed pin trust. [Q4 procedure](#q4-ledcr-comparison-and-restoration) |
| Q6, power pin | On an ENHANCED fixture with separately drivable pin 21, exclude an IRQ output conflict and keep independent management/console available. Verify the software power-down request is clear at entry. Capture pin assertion/release, current, clocks and BMCR[11] before, during and after release. Record software power intent and observed state separately. Verify signal release, original power state and working link. Deep-power entry on the original part remains gated by its unresolved exit. |
| Q7, cable | On the same measured cables run SNLA428 table 2-1 transmit-A and the SNLS647I datasheet raw tuning as separate trials for known opens and shorts, plus a matched termination. Isolate or prove the far end quiet. Record length, pair, propagation delay and uncertainty independently, exact tuning, busy/done/fail freshness, peak words and polarity. Compare only a valid selected-recipe distance with the measured length and declared tolerance. Require link down before manual TDR. Keep the link observation separate from cable distance. Record stale, failed and inconclusive captures without assigning metres. For a live-peer preflight rejection verify zero trigger writes. Use the documented HARD exit and separately verified replay for each admitted capture. [Cable fixture and two recipes](cable.md) |
| Q8, loopback | Use a known/captured frame train, MAC-side return and 100 Ω termination for analog, then an identified 100/full peer supplying and observing reverse traffic. Compare each mode with and without the digital restart from identical restored entry states. Record exact sequence, frame count, payload/CRC, loss and MDIO evidence. The stock original-part procedure includes restart. The comparison arm needs its own source-reviewed maintenance route. [Loopback restrictions](loopback.md) |
| Q9, IRQ and wake selector | Probe the admitted INT pad and raw pin level from event assertion through service/clear to distinguish level from pulse. Induce the same identified cause with its enable clear, then enable and service, recording when any destructive configuration reads occur. Compare latched MISR event, mask and pin before/after. Record whether RXFS[12]=0 is retained with RXFCFG1[7]=1, using the single collector and a known independent stimulus. Restore masks, selector and pin ownership. |
| Q12, LED0 | Hold other LED source, drive, strap and load conditions fixed. Record PHYCR[5] and probe LED0 (pin 30) under known link/activity stimulus for each obtainable setting. Compare actual source and polarity. MLEDCR[6:3] selects LED0. On original I/E, LEDCFG[7:4], [11:8], [15:12] select LED1/2/3 respectively. Record BASIC fixed-low and ENHANCED observations separately. PHYCR[5] has no admitted production setter. Unavailable settings leave the dependency unresolved. [Pin assignments](led-gpio.md) |
| Q16, receive error count | Establish a fresh counter baseline and quiet control per trial. Use valid carrier with RXDV asserted, outside MII loopback. Inject one invalid-symbol event per independently counted receive interval at each boundary in hex (7F/80, FF/100, 7FFF/8000). Suppress competing consumers. Capture RECR and associated half-full evidence in the single collector, then read again without injection to test read-clear. Keep raw values, saturation/threshold ambiguity and exact injected counts. |
| Q17, RMII FIFO | With a controlled clock offset in both directions, capture actual reference frequency/offset and traffic length/rate. Record RCSR[3:2] after reset, before and after the induced overflow/underflow and on a second collector read without stimulus. Repeat the event to show rearm. Establish polarity against the independently observed fault. Restore the nominal clock and verify the link. |
| Q18, FLD straps | Use a strap-selectable board and identified PORs in BASIC and ENHANCED. Capture the levels in the sampling window, SORs and first CR3 low nibble **before configuration writes** for each identified strap setting. Restore straps and power sequence and verify the baseline POR. [FLD policy](quality.md) |
| Q19, compliance | With the MAC stopped, the selected MDI/MDIX load, calibrated differential scope and compliance fixture, capture the named 10/100 stimulus and verify CR1[5]=1 through forced operation. SNLA266B scripts omit that setting. Compare waveform and timing with the selected test's load, template and limits. Retain instrument setup and raw traces. A 100 Ω informative TP_IDL measurement alone cannot qualify required load/template cases. End stimulus, HARD/reapply as prescribed and verify ordinary traffic. COUNT100 remains source-gated. [Electrical sessions](electrical.md) |

### Q1 wire probe and peer trial

Use an exclusive, separately granted literal-probe fixture. The generic raw
API rejects EEE writes. Start with a hard reset and no partner. Keep all
background consumers fenced. **Never read 3.1 or 3.22 during the probe**
(DEVAD 3 offsets 0x0001 and 0x0016).
Record every raw word, frame completion and error. The tuples below give
decimal DEVAD and hexadecimal offset.

1. Read (3,0014), (3,1014), (7,003C) and (7,203C). Write (7,003C)=0002
   and read both advertisement offsets. Only if the completed low readback
   differs from 0002, write (7,203C)=0002 and read both again.
2. If low capability and low advertisement both equal 0002, low works. If
   both low checks fail and the full capability and advertisement checks
   succeed, retain the evidence for a constant-table correction. If only
   one low check passes, write (31,04D1)=008B, repeat the low reads and
   stay blocked. The enable check tests the possibility raised by DP83822
   table 8-133 that the fields are ignored while EEE is disabled. If
   neither mapping works, stay blocked for TI. An incomplete
   transfer leaves the comparison inconclusive.
3. End the probe with a hard reset and separately verify restoration. Close
   only the observed capability and advertisement offsets for this part.
4. In a separate configured 100/full AN trial, require (7,003D)[1], peer
   evidence that the DUT advertised EEE, and collector (3,0001)[10] while
   the peer sends LPI. (3,0016) wake-fault behavior remains source-implied
   until a known wake fault is produced. Stop the peer stimulus and verify
   restored DUT and partner settings.

### Q4 LEDCR comparison and restoration

1. Under exclusive maintenance, save any owned pin profile and its verified
   entry state. Capture `registers read c22 0x18` and
   `registers read mmd 31 0x18`. Keep both raw words. Require two successful
   reads and agreement on the documented LEDCR controls (mask `0x0692`)
   before any update. Record a discrepancy and end the trial if they differ.
2. Select a blink code from 0 to 3 that differs from entry. Send
   `registers modify 31 0x18 0x0600 <value>` with the code shifted left
   nine bits. Decode the five-frame MMD read-modify-write on the bus.
   Read both routes again. Both must show the selected bits and preserve
   the other documented controls from their respective entry words.
3. After any possible update, use the authorized restoration budget and
   the same masked MMD command with the **saved MMD word AND 0x0600**.
   Read both routes and compare each with its own entry controls. If a
   managed pin profile was owned, reapply it, verify its trust and check
   the final controls again. Keep the MAC fenced if restoration or managed
   trust is uncertain. A failed stimulus comparison remains failed after a
   successful restoration.

### Medium, clocks and frame evidence

For each supported BIST/generator/checker/loopback selection in the tables
below, use a known external frame count or known error injection and capture
at the claimed observation point. Record lock, counter mode, interval,
wrap/saturation and payload observations. Include working, disconnected and
indeterminate diagnostic outcomes where supported. For WoL filters capture
positive and negative packets independently, including bad CRC, wrong address
and synthetic wrong password as applicable. Measure wake indication and
acknowledgement on the routed pin. For PHY power/sleep, monitor current,
reference, management availability and peer energy through entry and wake.
Board power delivery and PoE are outside these claims.

For reset, straps, clock and management timing, probe rails, XI/REF_CLK,
RESET_N, MDC and MDIO at the PHY. Measure strap setup/hold, reset pulse,
release to first valid access, MDC period/high/low and MDIO setup/hold at
the applicable edges. On the original I/E, also measure MDC to PHY-driven
MDIO on reads (0 to 13 ns). The PHY input setup and hold minima are 10 ns each
under SNLS647I section 7.6. Compare against the exact grade's limits with
uncertainty. For MII/RMII and supported DP83822 RGMII, capture clock and
data in **both** directions with the configured phase and actual board load.
Record rate, skew, setup/hold and delay for each claimed setting. An
IF/HF optical trial requires its own identified optics, SD polarity,
supported MAC-side interface and peer capture on loss and return.
[Optical fixture gates](#dp83822if-and-hf-optical-fixtures)

The examples supply RMII software images. RGMII needs another suitable
MAC fixture. Packet delivery and visible LEDs establish no fixed delay,
electrical compliance or EtherCAT cycle/servo bound. Any deterministic
latency claim needs a defined traffic profile, endpoints, calibrated common
timebase, measured distribution and applicable limits. Keep these timing
claims open for every unmeasured interface, board, temperature and grade.

## Feature fixtures

Select a single diagnostic or control case using `--suite campaign --case ID`.
The executable cases below currently use the compiled `sim-mdio` fixture. The
runner checks the declared part, supported revision, interface, initialized
owner and exclusive polling. DP83822 uses revision 0 with the declared copper
interface and RMII role where applicable. It checks a clean slot
and matches independently observed link settings to the owned entry profile
before stimulus. The compiled fixture supplies explicit maintenance and
feature grants. A stock example image has no such grants for these cases, and the
serial campaign returns BLOCKED before stimulus. A board name, option or
operator response supplies provenance only.

For physical work, qualify the fixture before running the case. Record the schematic
revision and tested points, instrument ID/calibration/settings, load and probe
loading, selected exact-part source limits, elapsed times, raw captures and
operator actions. Synchronize each relevant capture with the operation token
or observed edge. Compare actual samples against the selected source/fixture
limits. Missing wiring or a compatible peer leaves a measurement NOT RUN.
Unavailable owner admission or unresolved source behavior leaves it BLOCKED.
For DP83822 RGMII, capture TX_CLK pin 2 across reset with the MAC driver
released. Record reset release, verified RGMII selection and the first
MAC-driven edge. The PHY drives low in hardware reset and takes TX_CLK as an
input in RGMII. Record software reset and restart traces separately.
[SNLS505H tables 5-1 and 5-2](reference/source/TI-DP83822-SNLS505H.pdf)

The fixture profile must identify every changed owned setting and the typed
command that restores it. Capture entry, target and restored readback. Preflight
any clock, power, isolation or mux change with a qualified path that keeps
management and console available and an independently authorized fallback.
Changing the MDIO address has no automated route here. A partial write, reboot,
clock fault, unexpected fixture effect or loss of continuity stops stimulus.
Stop external traffic or stimulus at its own source. With a known usable owner,
treat the typed stop, supported replay and independent readback as separate
receipts. A failed primary remains failed after cleanup. If the path is lost,
record the unresolved effect and leave recovery to the identified fixture owner.
Keep the MAC fenced through verification and release it only on an explicit
application decision.

An unchanged link profile alone cannot prove restoration. The compiled cases
also compare fresh ordinary link state before and after stimulus. Keep the
original peer and cable in place except for an explicitly planned disturbance.

### Diagnostic cases

| Case selection | Typed stimulus and return | Physical connection, acquisition and acceptance |
| --- | --- | --- |
| `loopback-mii`, `loopback-mii-line`, `loopback-pcs-in`, `loopback-pcs-out` | `diagnostics loopback-start` with `mii 100`, `mii 100 1`, `pcs-in 10` or `pcs-out 100`. Require verified mode/speed, retained session token in `loopback-status` and released stimulus after `loopback-stop`. | Inject identified frames on the MAC-side path at the selected rate and compare sequence and payload at the return endpoint. For line transmit, also capture the loaded differential MDI trace. Verify the ordinary path after stop. |
| `loopback-digital`, `loopback-analog`, `loopback-reverse`, `loopback-external` | `diagnostics loopback-start` with `digital 100 16`, `analog 100 2`, `reverse 100 4 1` or `external 100 8`. Retain status and stop. Digital must report its HARD exit and persistent replay. | Digital uses MAC stimulus/capture. Analog uses the documented 100-ohm MDI termination and MAC return. Reverse uses a live compatible 100/full peer as stimulus and observer. External uses a compatible loop fixture and MAC capture. Preserve loss, duplication and erroneous frames. Remove external stimulus before exit and prove the original link path. See [loopback](loopback.md). |
| `bist-off`, `bist-single`, `bist-checker`, `bist-both`, `bist-digital`, `bist-analog`, `bist-external` | `diagnostics bist-start MODE COUNTER BYTES IPG OBSERVE-US SPEED PATH [FLAGS]`, `bist-read [single\|stimulus]`, `bist-status`, `bist-stop`. Retain the before/counter/after words and all validity, activity, lock, sync, history, saturation, wrap and interval flags. | Use an identified 100/full generator/checker and capture trigger with the chosen line, digital, analog or external path. Confirm disabled behavior, a correlated single packet, or independently known checker stimulus as appropriate. The simulated error injection proves the software reporting path. Physical zero-error and rate claims require a qualified window and counter semantics. See [BIST](bist.md). |
| `tuning-swing`, `tuning-mse` | Verify the selected copper field at entry, apply a second code and restore the entry value. | Independent calibrated equipment is required to measure swing and signal quality. |
| `cable-alcd` | DP83822 active copper link. Capture the command token, busy transition, raw sum, PGA and FAGC. | Identify a connected peer. Compare length only with independent calibration. |
| `compliance-cable-break` | DP83822 SNLA383 copper script followed by HARD and a separate replay attempt. | An opaque script write leaves restoration inconclusive until the fixture owner supplies external disposition. |
| `cable-manual`, `cable-raw` | `diagnostics cable-start 63 3` or `diagnostics cable-raw aa 1 4 1 0x0d07 0x24 0x1f7a 3`. Then use `cable-read`, `cable-status`, `cable-interpret 5000` (simulated propagation input), then `cable-stop`. Check each selected row's freshness, completion and raw validity. The raw path rejects interpretation. | Use quiet peer conditions, known good/open/short cable ends and measured lengths. Record independent propagation calibration and uncertainty, all selected raw rows and fault classification. Compare interpreted distance with independently measured length and the selected tolerance. Preserve incomplete captures and require verified HARD stop/replay. See [cable procedures](cable.md). |
| `cable-autorun` | Verify typed entry policy off and its CR1 readback, enable and verify it, observe known link loss, `diagnostics cable-autorun-read`, then restore off and re-observe the entry peer. | Use a defined cable disturbance and an independent edge/time capture. Raw stale data can prove acquisition but cannot attribute the retained words to the induced loss or supply distance. Accept event attribution only with independent provenance. |
| `compliance-tx100`, `compliance-nlp10`, `compliance-prbs10`, `compliance-pattern10` | `diagnostics compliance-start` with `tx100 mdi 0 3`, `nlp10 mdi 0 3`, `prbs10 mdix 0 3` or `pattern10 mdix 3 3`. Observe `electrical-status`, stop with `compliance-stop`, then use separately admitted `recovery reinitialize none` and readback. Replay requires `--reinitialize`. | Use the selected MDI/MDIX path, calibrated differential scope and prescribed compliance load. Record the exact pattern and rate, waveform amplitude/mask, timing and pulse observations relevant to that mode, and compare each with the selected SNLA266B and applicable electrical limits. Cover alternate supported paths and PATTERN10 codes when qualifying them. COUNT100 remains source-gated. |
| `collision-10`, `collision-100`, `calibration-recovery` | `diagnostics collision-start 10 3` or `100 3`, `electrical-status` and `collision-stop`. Calibration uses `calibration-recover 1` with a documented CDCR condition, separate HARD completion and `recovery reinitialize none`. | Wire MII TX_EN and the explicitly routed COL to a calibrated logic analyzer, select a compatible 10/100 peer and compare assert/deassert timing to the applicable source bounds. For CDCR, capture the conditional flag, HARD completion and restored configuration. Prove calibration accuracy separately with the identified resistor and instrument setup. See [electrical controls](electrical.md). |

For collision, require COL to assert within 512 bit times of TX_EN assertion
and deassert within four bit times of TX_EN deassertion. The respective bounds
are 51.2 µs and 400 ns at 10 Mbit/s, and 5.12 µs and 40 ns at 100 Mbit/s.
[SNLS647I Table 8-19](reference/source/TI-DP83826I-E-SNLS647I.pdf)

### Control cases

| Case selection | Typed target and restoration evidence | Physical connection, acquisition and acceptance |
| --- | --- | --- |
| `irq` | `irq configure`, `irq test-start`, `irq service`, `irq cached-service`, `irq test-stop` and `irq status`. Use a single destructive collector and compare raw status, masks, requested-counter validity and restored route. | Wire the selected INT/LED alternate to an analyzer with the documented pull and polarity. Establish the ENHANCED INT pin's power-down input role and external levels before changing output enable. Capture assert/deassert edges and cause, compare to the service receipt and prove stimulus clears. First-board INT remains BLOCKED. Polling evidence can be acquired in a separately eligible case. |
| `pins`, `pins-basic` | `controls pins` and `controls pins-status` validate complete typed saved and target roles and stable owned words. | Probe LED0/LED1 and only routed ENHANCED LED2/LED3 under the specified load, with prior pin consumers released. Exercise each admitted LED source, force, polarity, blink/stretch, swap and alternate role against known traffic/link clocks. Measure edges, level and timing at the pin, then verify original owner settings. Source-gated pin mux paths remain BLOCKED. |
| `interface-rgmii`, `interface-rmii25`, `interface-rmii50`, `interface-mii`, `repeater-leader`, `repeater-follower` | `controls interface` and `controls interface-status` validate mode, clock/mux, compatibility, elasticity/isolation and the selected per-owner repeater control. Restore each admitted owner's complete profile. | Probe the selected interface clock and signal timing. Cross RX_D to TX_D and RX_DV to TX_EN for a repeater. Both followers can share one external 50 MHz source. DP83825I requires that topology. A DP83826 pair can also use one RMII leader. Capture traffic in both directions and save each owner's setup and restoration receipts. |
| `power-passive` | On a released DP83822 clock path select passive sleep, sample BMCR/PHYSCR/BISCR, then restore and verify normal policy. | Monitor the reference, generated clocks and partner energy on an identified board. |
| `wol-pattern` | Configure the 64-byte matcher, check all word masks and offset, and restore the known entry filter. | Record independent positive and negative frames, CRC, peer identity and wake pin timing. |
| `sfd` | Grant MII, 120 ns minimum IPG and released TX/RX pads. Verify phase, routing and restored profile through the SFD owner. | Correlate identified frames and both output edges with a calibrated logic analyzer or scope. |
| `power-ieee`, `power-sleep`, `power-pll`, `power-deep` | `power configure`, `power read` and `power status` distinguish requested fields from independently valid BMCR, PHYSCR and BISCR. Restore PLL before clearing IEEE down. Deep-power entry is source-gated by the unresolved exit. | Measure current, clocks and management continuity before, during and after transition. To qualify active sleep/wake, control peer presence and correlate observed sleep and wake with the traces. Prove original power policy, clocks and management return before release. See [power](power.md). |
| `eee`, `lpi` | `eee configure`, `eee read`, fresh `link read`, and independently verified entry replay. `lpi start` and `lpi stop` require separately qualified 100/full EEE and TX drain. | Use an identified EEE-capable 100/full AN partner and link analyzer. Capture advertised/local/partner ability and actual LPI entry and exit on the link; confirm traffic resumes only on owner release. The register receipt alone proves the request and observation path. See [EEE](eee.md) and [LPI](lpi.md). |
| `wol-magic`, `wol-secure`, `wol-pulse` | `wol configure`, `wol read`, `wol acknowledge` for level output, `wol status` and known typed restore. The compiled fixture injects RXFS and MISR2 history and models a pending level latch only for level mode. | Supply an identified packet source and matching/nonmatching packets with the selected CRC policy. Capture wake at the admitted status/IRQ/LED route or application wake endpoint. Measure level through W0C acknowledgment, or pulse width and polarity, and require the expected response only for admitted packets. Expect 256 ns nominal for pulse code 2. Keep live Secure-ON values outside generic artifacts. Custom wake patterns lack exact-part support. Unresolved LED routes stay source-gated. See [WoL](wake-on-lan.md). |
| `quality`, `mse`, `analog` | `controls quality` and `quality-status` verify FLD, 100M/10M and recovery settings. `controls mse` and `mse-status` preserve raw DEVAD 31 offset 0x0218 and prior link context. `controls analog` and `analog-status` verify the admitted amplitude, termination and slew fields. | Use MII for enabled FLD and calibrated 10/100 fault/pattern controls. Compare drop/recovery edges versus the injected energy/symbol/descrambler event, and retain MSE raw without deriving SNR. Probe MDI using the prescribed load and MAC I/O with calibrated bandwidth/impedance. Compare actual amplitude, termination and slew with selected limits. Verify the original settings and route. Receiver gain remains source-gated. See [quality](quality.md) and [electrical controls](electrical.md). |

Run individual submodes and physical measurements only under the fixture
authorization. The [feature coverage matrix](feature-coverage.md) links the
ledger procedures to their typed command and physical scope. Physical evidence
for these feature cases is NOT RUN.

The compiled IRQ target is `irq configure 32 2 wake intr 2` and the entry
policy is `irq configure 0 0 polarity intr 0`. Capture with `irq service 2 5 5`
while stimulus is owned. The IEEE target is `power configure down 0 0`, sleep
policy is `power configure normal 1 0` and PLL target is
`power configure down 0 1`. For PLL, separately prove IEEE down before
`power configure down 0 0`, then verify the original
`power configure normal 0 0`. The EEE target and baseline are
`eee configure on 2 0` and `eee configure off 0 0`. Complete replay and
a fresh 100/full AN and EEE observation precede any LPI start. The complete
literal baseline and target tuples for pins, interface, quality and analog,
and the synthetic WoL vectors are in the
[control case definitions](../tools/dp8382x_hil_controls.py).
The [diagnostic case definitions](../tools/dp8382x_hil_diagnostics.py) list
the full BIST mode, counter, length, IPG and dwell tuples.

AI and AE each need an identified revision-4 fixture and an independent
qualification record. Match the declared grade, mode, interface and board
permissions. Measure pin 30 clock and LED3/CRS on the selected routes,
observe IRQ and wake line levels independently, and correlate EEE/LPI with
the partner. Strap11 EMC and analog amplitude need the specified instruments
and conditions. Both grades have physical status **NOT RUN**.
[Per-feature cases and gates](feature-coverage.md#dp83826ai-and-dp83826ae)

### DP83825I Q15 fixture evidence

Record the part marking, revision and both independent RMII role samples.
On a leader, identify the consumers of the PHY clock before moving pin 2,
resetting, isolating or entering deep power. A deep-power trial needs a
separate recovery and observation path. Measure the actual MAC wake interval
and EEE partner response. For Secure-ON, use synthetic credentials and
capture independent packet recognition, IRQ/level or pulse indication and
acknowledgement. Do not infer a relation between 000C and MISR from fixture
software. For VOD, record the unit's trim, termination, load and measured
amplitude. Record cable velocity before converting TDR output to distance.
These physical observations remain pending.

## DP83822 copper fixtures

Record the exact I, H, IF or HF marking, revision, address, interface and
reference-clock wiring for each board. Record LED_1 resistor/strap mode and
both SOR words. Capture live CR2[14] separately. Measure power, clock and
RESET_N against SNLS505H sections 6.6 through 6.9. Check measured link and FLD
against the identified partner at each forced or advertised speed/duplex.
For interrupt retention, stimulate identified sources twice around a MISR
read and record the pin, both raw words and any deliberate intervening mask
writes. Record RECR half-full events alongside raw counts. The printed
threshold and read effects require independent evidence. IF and HF each
need separate optical Q14 evidence. Physical qualification
and unattended fixture authorization remain pending.

## DP83822IF and HF optical fixtures

Q14 is pending separately on IF and HF. Record the actual module, SD wiring
and polarity, strap words, CR2, MAC wiring, RMII role and forced duplex.
Observe DUT and peer link on RX loss, TX loss and restoration with SD active
and absent. Compare raw BMSR and PHYSTS before and after maintenance refresh
against independent endpoint evidence. With FEF generation disabled the
peer may stay up after DUT RX loss. With FEF detection disabled the DUT may
stay up after DUT TX loss. Repeat with force-link explicitly recorded.
Measure differential swing for each claimed LDCTRL code. FX/RGMII requires
an exact-part applicability decision or a separately identified optical trace.
[Optical procedure and sources](https://github.com/janhavelka/DP8382x/blob/fdf78f97948c3e97c116de21b2c7e84c44b68810/docs/reports/implementation/65-p22-fiber.md)

### DP83822 diagnostic fixtures

Physical TDR distance, reflection amplitude, ALCD length, optical loopback,
compliance waveforms and repeater reach remain NOT RUN. For a cable-break
run record both PHY identities and link modes, the break-machine timing,
whether 04D1 was written, both link histories and the reset/restoration
disposition. SNLA383 uses a disruption indication below 15 µs and stable
recovery within 30 ms forced or 5 s with AN. A completed MDIO script alone
cannot supply those measurements.
