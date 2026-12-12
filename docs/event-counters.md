# Event and counter acquisition

`collectEvents(output, budget)` reads PHYSTS, FLDS, MISR1, MISR2, FCSCR and RECR
once, in that order, using one six-frame terminal batch through the existing
collector. `counterSnapshot()` copies the last complete aggregate without I/O.
`evidenceSnapshot()` exposes independently retained partial samples. The
[portable example](../examples/portable/Events.h) acquires once and formats any
number of copied views, checking buffer truncation without accessing the driver.

The serialized application owner admits exact-part diagnostics and shares the
controller lock with all PHYs, MMD diagnostics, link reads and later IRQ service.
The same OP-14 reset WAIT and hard-reset floor apply. No lock spans a wait; this
call has no waits, drain loop or retries. Short frame allowance or an inadequate
remaining callback bound rejects before MDIO. The budget includes acquisition,
execution and release. Source-backed host behavior does not establish physical
bus timing or error rates.

## Sources and ordering

The [ledger](registers/dp83826i.json) and [named register fields](../include/DP8382x/CommandTable.h)
own numeric masks and per-field access. The six-source default supplies typed
current-pass event masks and raw words. Explicit `acquireEvidence` requests can
also select BMSR, ANER, RCSR, 10BTSCR and RXFS through that same collector.
PHYSTS comes first when requested, before reads that clear its mirrors. Live
link observation has its own bounded consistency plan using this retention path.
ANER acquisition is rejected while the typed next-page operation owns its events.
On the original DP83826I/E, requesting those eleven sources takes fourteen
frames in two callbacks (eight plus six), including four for RXFS. On DP83822,
RCSR also uses a four-frame indirect read. Other selectable sources include
BIST and EEE words and, on DP83825I, the separately requested C22 000Ch
latches. The typed six-source pass adds no implicit RXFS or ANER acquisition.

| Source | Meaning of returned data | Retention/limitation |
| --- | --- | --- |
| MISR1/MISR2 | High-byte events; low-byte enables | Reading consumes events. Retained event union excludes enables; distinct events use their register's named masks. |
| FLDS | Read-clear fast-link-drop causes | Raw word and cause union; not a resolved link result or safe-dump read. |
| FCSCR | Low-byte saturating false-carrier counter | Reading clears it. A saturated sample is a lower bound, not a wrap delta. |
| RECR | Full raw read-clear word | DP83822 accumulates the count with a lower bound at FFFFh, per SNLS505H table 8-21. Original DP83826 has conflicting width and saturation descriptions and Q16 remains open. Keep raw samples on the other parts without a derived sum. |
| PHYSTS/BMSR | Current bits mixed with latched history/mirrors | Preserve raw/one/zero evidence; event collection alone does not resolve current link. |
| ANER/10BTSCR | Page/polarity history with clearing dependencies | Captured during all admitted reads and future source-specific RMW/readback. |
| RCSR | Raw RMII word including conflicting RC fields | No fault-polarity/rearm interpretation; Q17 remains open. |
| RXFS | Raw filter/wake status and source selector | SFD configuration-reference gate remains. An observed selector does not establish its earlier event epoch. |

MISR2's shared polarity-or-WoL bit is unclassified without stage-27 owned selector
evidence. No extra RXFS read is added merely to label it. The [interrupt owner](interrupts.md)
establishes qualified selection with whole-word writes and a crossing-history
drain. Each collector sample retains its context and separate sticky attributed/
ambiguous history; generic history may span earlier state and unknown writes.
WoL control writes, reset and contradictory readback withdraw selection knowledge.
DP83822's default and W1S semantics cannot be imported into this primary-part API.

## Partial evidence versus complete output

Suppose MISR1 returns an event, then MISR2 times out after its hardware latch has
cleared. The ordinary CounterSnapshot remains unchanged. Its cached predecessor
becomes stale with the returned error. The MISR1 sample immediately retains its
new word, event union, timestamp validity and sample count. MISR2 retains old
history with `historyLost=true`; it does not report a new zero. Any other valid
prefix survives later release, deadline or clock failure too. The raw transport
receipt preserves primary and release statuses separately.

Each per-source `valid`, `stale`, `timeValid` and `historyLost` flag is independent.
Missing optional frame timestamps use the conservative completion upper bound.
Malformed timestamps or clock failure cannot manufacture a valid new time. Zero
is a legal timestamp. Complete aggregate publication requires success for the
whole bounded acquisition; it does not claim simultaneous silicon sampling.
An event arriving after one source's read remains for a later acquisition, while
an event arriving before another source's read can appear in this pass.

Any subsequent collector read makes the prior complete counter aggregate
historical until another complete `collectEvents` succeeds. Reset, external or
configuration uncertainty marks samples and aggregate stale. Clock faults also
withdraw aggregate use without changing its historical values/time. Cached
getters and safe-dump formatting never consume evidence a second time.

## Retained history and counter domains

The fixed per-source window starts at binding or explicit `clearEvidence()`.
`raw` is the latest exact returned word. `observedOnes`/`observedZeros` retain
raw unions, including latch-low evidence. `eventBits` retains only sourced event
bits for MISRs, FLDS, ANER, 10BTSCR and RXFS. `coalesced` explicitly means event
occurrence is known but multiplicity is unavailable, even after one hardware
latch sample. This is not an allocated queue or a lossless record of flaps.

`samples` counts successful consumed words; `samplesSaturated` reports attempts
to advance past the retained limit. FCSCR `sampledSum` accumulates its low byte,
with separate `counterSaturated` (hardware), `sumSaturated` (host arithmetic),
and sticky `counterLowerBound` flags. Ambiguous lost reads and history
discontinuity also force the lower-bound flag. A later zero cannot repair them.
Without those flags the sum is exact for returned samples, not automatically
the PHY lifetime or any wall-time interval. The DP83822 RECR accumulation
uses the same retained lower-bound mechanism with its 16-bit limit. For
other parts, RECR `sampledSum` stays zero because arithmetic is gated.

Reset/restart does not discard host history. `discontinuous` records that the
retained unions/sums cross uncertain hardware history. New latest words can be
fresh while these unions/sums remain mixed history. There is no per-reset epoch
archive or attribution of old bits to a later reset. Sample validity/time and
discontinuity must be inspected together.

`clearEvidence()` is an explicit, bus/clock-silent discard of **host** collector
history and the counter aggregate. Copy any needed evidence first. It refuses
callbacks, polls and running operations, and preserves link, configuration trust,
identity, transport counters and retained operation results. It never clears
hardware: the next returned sample may contain events predating the discard.
Binding/end also begin a new local history. Multiple cached readers do not clear
or acknowledge one another's evidence.

MISR1 half-full events also retain pending counter requests for bounded IRQ
service. Any valid FCSCR/RECR collector read satisfies its request; incomplete
service cannot lose it merely because the MISR event was already consumed.
`clearEvidence` discards these host requests and the cached IRQ aggregate too.

Chip receive/false-carrier samples are distinct from actual MDIO frame counts in
`transportSnapshot()`, and from [managed health](health.md) implemented in prompt 21. Explicit collector
acquisition is diagnostic traffic and does not alter the managed failure streak. Cable
traffic errors do not imply an MDIO failure; successful MDIO cannot prove clean
Ethernet traffic or application readiness.

See [independent literals](register-vectors.md#prompt-20-event-and-counter-vectors),
[source audit](https://github.com/janhavelka/DP8382x/blob/fdf78f97948c3e97c116de21b2c7e84c44b68810/docs/reports/implementation/20-source-review.md) and
[implementation verification](https://github.com/janhavelka/DP8382x/blob/fdf78f97948c3e97c116de21b2c7e84c44b68810/docs/reports/implementation/20-event-counter-acquisition.md).
Physical event/counter, Q16 and Q17 measurements remain NOT RUN.

Stage 24 adds BISCR and BICSR1 to the same raw collector. BICSR1 reads alone
do not capture/reset the live counter; only the owning BIST procedure issues the
command/read pair. A possible clear without returned data retains history loss.
No FCSCR accumulation rules transfer to BIST. Cached [BIST views](bist.md) and
formatting never reread counters.

On DP83822 copper, the collector sums the low eight bits of FCSCR and the
full 16-bit samples from RECR and MMD 3/0016 (EEE wake errors). Saturation,
uncertain consumption and reset discontinuities leave lower bounds. A later
PHYSTS or BMSR sample that contradicts the cached link marks that snapshot
stale, including a completed read followed by a failed batch release. The
next complete link acquisition can publish the new state.
[DP83822 counter and link dispositions](registers/dp83822.json)

EEE status and wake errors extend this collector in stage 29. The wake-error word
is retained raw; saturation or history loss cannot become an exact accumulated
physical rate. Reset marks prior host evidence discontinuous. [EEE](eee.md)
provides the separate complete aggregate and bounded acquisition contract.

Stage 34 quality configuration reuses this collector for PHYSTS, FLDS, RCSR and
every 10BTSCR prerequisite/RMW/readback. Polarity and jabber/next-page evidence
remain available through existing samples; no new counter acquisition path is
introduced. Raw MSE is nondestructive and has its own [staged snapshot](quality.md).
