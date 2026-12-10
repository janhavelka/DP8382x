# BIST generator and checker sessions

The [typed diagnostic CLI](cli.md#typed-diagnostics) exposes BIST start, explicit sample acquisition, cached status and separate stop.

`startBist`, `startBistAcquire` and `stopBist` use the existing operation slot,
tokens and finite `OperationBudget`. Admission calls neither clock nor MDIO.
Consume each result before admitting the next operation. The application owns
dwell, normal-traffic quiescence and external stimulus; the controller lock covers
one batch and is released before waits. `bistSnapshot()` is passive.

Start requires fresh identity for the declared part, initialization, a VERIFIED desired
profile and `options.loopback.maintenanceAdmitted`. Persistent desired settings
remain unchanged. Normal line operation uses `useLoopback=false`: it does not
require an external-loop fixture. Optional digital, analog and external
loopback reuse [the existing loopback procedure](loopback.md). SNLS647I 8.3.15
does not establish BIST routing for the same PHY's MII/PCS/reverse loops; those
combinations reject before I/O. DP83826 digital requires admitted HARD exit, analog its
100-ohm termination, and external loopback an actual fixture.

## DP83822 PRBS

On I, H, IF and HF copper, select `GENERATOR` for continuous PRBS transmit,
`CHECKER` for receive, `GENERATOR_CHECKER` for both, or `OFF`. The generation
and checking enables occupy BISCR[12] and [13] independently. The counter
saturates at FF or wraps according to [14]. Packet length accepts all 11-bit
codes. Set `ipgCode` to any raw value from 0 to 255, or pass `raw=N` in
the CLI IPG argument. The byte-form default of 500 selects the documented
code 7D. Other byte durations await source clarification. Lock, read-clear loss and activity come from BISCR
0016[11:9]. The collector retains consumed loss and partial capture evidence.
Each acquisition observes link status, reads the opening BISCR word, issues
one 001B[15] pulse at the selected IPG, reads the locked error byte, and
reads the closing BISCR word. Missing link or lost history leaves the test
inconclusive. A baseline-delimited, locked, linked and traffic-correlated
configured sample with known time, no missed history and a count below
saturation can clear `intervalUncertain`. Wrapping leaves the total uncertain.
The application owns the independent session and stop budgets.
[SNLS505H §7.4.9 and tables 8-22, 8-27 and 8-28](reference/source/TI-DP83822-SNLS505H.pdf)

`BistProcedure::CONFIGURED` selects ordinary line, digital, analog or
external-fixture operation. Each guide mode below separately requires
maintenance and HARD-reset admission, a 100 Mbit/s request, 1518 packet
bytes and a 500-byte IPG. The reset owner checks identity and straps and
honors the bus quiet floor before setting forced 100/full. Cancellation after HARD and before the first companion write leaves reset debt with a clear temporary-stimulus flag. A separate HARD initialization restores the saved BIST and loopback settings.

| Procedure | Setup and observations |
| --- | --- |
| `ANALOG_GUIDE` | Use both engines, saturating count and both RJ45 terminations. After forced 2100, write 0016=0108, vendor 030B=3380 and 0016=3108. An explicit acquisition pulses 001B=807D and reads 001B. Once the opaque 030B write may have landed, stop restores the documented state and reports outstanding cleanup. A hard reset alone supplies no independent restoration evidence for this field. |
| `PARTNER_REVERSE` | On the separately owned peer, select OFF/saturate, declare partner readiness, reverse loop and its reset FIFO code 1. The peer programs 0016=0110 after HARD and forced 2100, then verifies the selector. |
| `PARTNER_GUIDE` | On the source, select both engines, wrapping count and line operation. The source programs 0016=7100 after HARD and forced 2100. Supply `BistObservation::partnerReverseVerified` only after the peer owner has verified its end. The first local BISCR verification after this declaration anchors a new one-second minimum before the capture. Without the declaration, raw evidence remains inconclusive. Stop each PHY with its own operation and budget. |

The CLI path names are `analog-guide`, `partner-reverse` and `partner-guide`.
Their fixture flags are 18, 20 and 16. Use `diagnostics bist-read peer` on the
source following peer verification. The guide's 0017 lock address and
3B04 readback conflict with table 8-22. The implementation uses 0016 and
checks the requested selector independently of the hardware status.
[SNLA437A §§2.5.2–3](reference/source/TI-DP83822-Troubleshooting-SNLA437A.pdf)

## DP83826 settings and source limits

| Setting | Meaning and admission |
| --- | --- |
| OFF | Neither generator nor checker; observation reports DISABLED |
| SINGLE_PACKET | One constant-data packet, checker disabled |
| CHECKER | Checker only; actual external stimulus must be correlated |
| GENERATOR_CHECKER | Continuous pseudo-random generator and checker |
| SATURATE / WRAP | Independent error-counter policy, never packet-generation selection |
| packetBytes | All documented 11-bit codes, 0 through 2047; raw encodings do not promise valid Ethernet frame sizes |
| interPacketGapBytes | Multiples of four from 0 through 1020; default 500 |
| observationUs | Nonzero minimum spacing selected by the owner, not a maximum silicon lock/completion time |

The [ledger](register-map.md) owns the numeric catalog. Source definitions are
SNLS647I 8.3.15, table 8-40 (BISCR), table 8-45 (BICSR1) and table 8-46 (BICSR2).
Mode, packet and gap options have no additional guessed dependency on each other.
The hardware has no documented independent continuous-generator-only encoding.
On AI/AE, SNLS783A table 8-41 assigns BISCR bits 11 through 8 to hardware.
Loopback, PRBS and compliance writes put zero in all four positions, including
the sync-loss indication. [A-generation datasheet](reference/source/TI-DP83826AI-AE-SNLS783A.pdf)

Before any temporary mutation start saves packet/IPG, then invokes the shared
loopback procedure or its ordinary line path. It programs and verifies packet/IPG,
captures/clears a baseline, reads PHYSTS through the collector, enables the selected
PRBS mode and verifies controls. Digital/analog wait for link after their restart,
within the setup budget. No rejected `030B=3380` analog gain write is added.
Lack of lock remains inconclusive under `loopback_recipe`, not a reason to guess
another gain word. Initial BISCR must show both inactive controls and generator.

## Capture and outcome

Each acquire uses four frames in three callbacks: BISCR before, an indivisible
BICSR1 snapshot-write/read pair, then BISCR after. Small poll slices yield before
the whole pair. There is no drain loop, automatic repeat or retry. The minimum
observation spacing is anchored after activation verification and after each
complete acquisition, using the clock's conservative upper bound. Overflow,
deadline and frozen clocks terminate under the existing operation rules.
An incomplete acquisition does not rearm this spacing. Its capture may already
have cleared the counter; a later explicit acquire remains raw interval-uncertain
evidence, not a full-duration error count.

Writing BICSR1 bit 15 captures the error count and clears the live counter; the
write preserves the configured IPG, with other high bits zero. The subsequent
read's bit 15 is a counter MSB, never a command-completion flag. The library does
not poll it clear or invent a write-zero unlatch protocol. Baseline raw data is
retained by the collector but cannot satisfy the current typed acquisition.

The caller selects `OperationResultOutputs::bist` to retain each successfully returned status/counter word
even if a later frame, release or timestamp check fails. `measurementValid` means
a complete successful raw acquisition in this session. It is separate from
`counterValid`, time validity, operation Status, test outcome and restoration.
A snapshot/clear that may have occurred without valid returned data sets possible
history loss. It never becomes zero errors. New sessions reset typed measurement
validity and tokens; collector history keeps its own historical validity.
Permitted dwell reads of BISCR through the collector, C22 or its vendor alias
contribute activity and sync-loss observations to the same session. Clearing
host collector history cannot erase those retained session observations.
For generator/checker mode, attributing a nonzero error sample requires
generator activity during the dwell or the opening bookend of this capture.
An accepted or uncertain counter freeze retires that interval's activity proof.
A definitely ineffective freeze preserves it for a later sample. Earlier
activity remains visible in the session history. Both bookends retain raw lock
bits, and only a mode with the checker enabled can report observed lock.

| Evidence | Result |
| --- | --- |
| Complete zero-error capture | INCONCLUSIVE, even with activity/lock, while the source gate below is open |
| Nonzero error byte with required checker lock/traffic and no observed sync-loss | ERRORS_OBSERVED; no exact rate or interval total |
| Single generator, with actual owner-correlated packet observation | SINGLE_PACKET_OBSERVED; no checker claim |
| Single generator inactive before first sample, no correlated packet | INCONCLUSIVE, not proof of failure |
| Checker-only without actual correlated stimulus, missing lock, or sync loss | INCONCLUSIVE; raw words remain available |
| Saturated FF sample | Lower bound; not an exact count of all errors |
| WRAP mode, including zero | Possible unobserved wraps; no exact total |
| Acquisition error/cancel | Invalid complete measurement, retained partial evidence and primary detail |

`bist_result_semantics` remains open. The datasheet does not fully specify repeat
latch release/overwrite or a reliable sync-loss history interval. RH means
hardware set/clear, not read-clear. Two locked observations cannot prove continuous
lock. Every raw measurement exposes `intervalUncertain`; no PASS enum or derived
error rate is offered. Repeated explicit captures are usable raw observations,
not proof that an undocumented latch lifecycle has been qualified. Source or
identified fixture evidence is required before adding that pass policy.

## Stop, failures and retained state

The first attempted session mutation retains `temporaryMayBeActive` and
`cleanupOwed`. Failure/cancel freezes immediately and performs no cleanup I/O.
An acquire or stop has its own budget/token/result. A failed start still admits
its owning stop; a failed acquire cannot replace the earlier setup result.

Stop rechecks exact identity before any mutation, then disables PRBS, verifies the controls and waits boundedly for generator-active
to clear. Only then does it invoke shared loopback stop, initialization/profile
replay, saved loopback fields and finally saved IPG/packet writes/readbacks.
Digital uses HARD; saved values were acquired before any companion mutation so
early failures can still restore them. Explicit HARD initialization uses the same
tail. No prior PRBS mode is replayed. Failed restoration keeps trust DIRTY and the
barrier; earlier measurements remain separate historical evidence.
Every newly admitted HARD replays both saved-field tails, even after a previous
stop completed one tail before failing or being cancelled in the other.

Plain `stopLoopback` cannot bypass BIST's restoration owner. Other feature starts
and raw mutations remain excluded. Abandon does not claim a stopped generator.
External reset/POR invalidation is bus-silent and retires the session, preserving
historical evidence; a fresh bind starts new local history. Diagnostic start,
acquire and stop, including stop replay, are RAW transport activity. Separately
requested initialization remains managed health activity.

With immediately ready hardware and a persistent AN profile: normal-line start
uses 25 frames/19 callbacks; analog 47/36; digital 59/40. Stop uses 65/39, or
79/45 for digital. Forced profile stop uses four fewer frames/three fewer callbacks.
Each additional link/restart/generator-off poll consumes one frame and callback
within the supplied budget. These are host protocol bounds, not latency promises.

[Bist.h](../examples/portable/Bist.h) compiles in the separate tests-OFF consumer.
It reuses the common owner loop and shared HARD-reset floor. The consumer acquires
once, copies two cached views without I/O, then stops with a separate result.
The compiled runner exercises the BIST modes and replay. Physical counters,
lock behavior, packets, termination and signal integrity await fixture evidence.
