# Electrical controls and finite maintenance sessions

The [typed diagnostic CLI](cli.md#typed-diagnostics) exposes explicit compliance, collision and calibration requests. [Typed controls](cli.md#typed-controls) exposes analog intent.

`startConfigureAnalog` applies an explicitly owned `AnalogSettings` profile.
`startCompliance`/`stopCompliance` and `startCollisionTest`/`stopCollisionTest`
are separate bounded calls around application-controlled instrument dwell.
`startCalibrationRecovery` executes the conditional resistor-calibration
contingency. All use the existing operation slot, retained token/result and
application-wide MDIO owner. Starts are bus/clock silent; each poll submits at
most one complete batch. No controller lock spans a wait or a later poll.

The [ledger](registers/dp83826i.json) remains the numeric/access catalogue;
[original-source vectors](register-vectors.md) and independent host literals
verify the implementation. The DP83826 procedures require accepted I/E or AI/AE identity,
maintenance admission and a stopped MAC. They do not establish electrical
compliance, calibrated impedance, EMC or analog signal integrity.

## Persistent analog profile

Ownership groups cover positive/negative MDI and MDIX amplitude with raw zero
DAC code, MDI/MDIX termination and enables, MAC output slew, and IO slew.
Unowned groups remain untouched. A replacement profile retains every previously
owned group so reset restoration cannot silently drop responsibility. Invalid
encodings or unowned nondefault values reject before desired-state change or I/O.
Receiver-gain interpretation stays gated; no write to the wholly reserved analog
register or the conflicting IOCTRL example is exposed.

Amplitude changes snapshot the current split MDIX code before mutation. When
its high bits change, a verified low-nibble bridge keeps every intermediate
code legal. Every write is followed by readback before dependent continuation.
Unavailable or undocumented current codes retain a cleanup barrier and permit
no guessed split-field write. There is no claim of glitch-free analog output.

On DP83826 grades initialization writes and verifies the mandatory VOD setup first.
An explicitly admitted termination override follows in the shared analog tail.
`startVerify` compares that owned desired override; otherwise it checks the
mandatory baseline. Link configuration does not duplicate the setup write.
Persistent replay follows interface and quality restoration, before pin/source
activation and final power policy. Re-observe current VOD words on every replay.

On DP83826I/E and AI/AE, VOD_CFG3 is DEVAD 31, offset `0x030E`.
Compare only `0xFFC0` (SNLS647I table 8-81, SNLS783A table 8-82).
The following rules apply to independent reads.

| Last evidence | Consistent termination bits |
| --- | --- |
| Before an override write or after a proved effect-free failure | The last verified value |
| Possibly applied or acknowledged write, interrupted before verification | The previous verified value or the requested override |
| Successful readback | Only the verified target |
| Reset or withdrawn proof | No comparison with the old hardware state |

For example, after an interrupted change from `0x4A40` to `0x5A40`,
`0x8400` contradicts both possibilities. This withdraws initialization,
dirties the link profile and invalidates the cached link, even if a refresh
succeeded after the write. A completed sample is retained even on late
return or release failure. Only a successful raw read publishes its word
to the caller. A missing sample provides no new evidence.

The operation's own readback and VERIFY require the requested bits. A
matching raw word cannot establish restoration. VERIFY can run while
initialized with cleanup owed and no temporary stimulus, but cannot clear
the obligation. After a contradiction, VERIFY and link refresh require
initialization first. The owner budgets initialization separately to
verify `0x4A40` and replay the profile and desired override. Neither a
raw read nor recovery rewrites a retained failure or cancellation.

`analogSnapshot()` separates desired settings, each retained raw word/validity,
whole-profile trust, timestamp and stale evidence. Full application uses at most
70 frames in 18 callbacks: two prerequisite reads, five four-frame snapshots,
six writes and six readbacks, including the optional split-code bridge. A
read-only pass uses at most 22 frames in six callbacks. Reset/profile restoration
adds its own bounded work under the same operation budget. Short poll slices
yield before the entire next batch. Failure/cancel stops immediately; a later
`startInitialize` has its own token, budget and result, preserving the earlier
failure. An invalid current code may require explicitly admitted HARD recovery.

## Compliance and collision ownership

A link read between MII collision preflight and activation can expose a change
in speed, duplex or negotiation mode. The start token then returns
`CONFIG_MISMATCH` with the observed BMCR. The activation batch also checks these
bits under the controller lock. Either check can stop the first collision write.

If collision entry/exit consumes an active reset during its BMCR RMW, it stops
with INVALID_CONFIG/DEVICE_INVALIDATED unless a primary callback/clock failure
already occurred. The same batch may have accepted the write before returning;
temporary uncertainty and restoration debt remain, with no successful readback
or implicit retry claimed.

| Session | Admitted behavior | Stop and evidence |
| --- | --- | --- |
| TX100 | SNLA266B table 5-1, shared forced 100/full and selected manual pair, then restart | HARD stop; later initialization restores persistent ownership |
| NLP10 | Table 5-2, forced 10/full and selected manual pair, then restart | Same |
| PRBS10 | Table 5-4, speed-specific digital loopback/generator fields and restart | Same; traffic is not a passing measurement |
| PATTERN10 | Fourteen exact table 8-50 patterns; recipe-specific COMPT bit 4 exception | HARD stop; no generic reserved-bit permission |
| COUNT100 | Typed count 0..31, including E/F in that distinct context | Rejects before I/O under `compt_reserved`; no speculative 0428 read |
| Collision | MII, explicit COL mux and owner-declared TX_EN stimulus/frequency | Clear/verify collision bit; incomplete stop retains possible stimulus |

Compliance uses the existing forced profile sequence, including robust crossover
and reserved/strap preservation. It never imports script power-down/isolation
or undocumented PHYCR low bits. Requested power-down/isolation rejects before
entry, with live preflight before mutation. Persistent desired link settings
are not replaced by the temporary stimulus. HARD start destroys hardware
configuration; register success does not restore other persistent owners.
HARD stop verifies completion and identity, then leaves `cleanupOwed` until a
separately admitted initialization replays the persistent profile. Application
dwell does not hold the operation slot after its result has been consumed.

Collision verifies an explicit COL route; the ambiguous default mux label is
not treated as proof. The requested 10/100 rate is an owner fixture-frequency
policy, not an additional datasheet restriction. Forced speed comes from BMCR;
AN status is used only with observed link/completion. The documented COL
assert/deassert bounds require measured TX_EN and COL traces. Normal stop can
discharge its own barrier only while unrelated persistent proof remains valid.

Cancellation performs no bus work. A failed or cancelled start may leave stimulus
active. Consume and preserve that result, then explicitly stop with a fresh
budget. Failed stop remains visible, blocks teardown/rebind under OP-9, and never
becomes instrument PASS. `electricalSnapshot()` is passive; cached rendering
cannot repeat destructive prerequisite reads. The single collector retains
consumed RCSR/BMSR/BISCR evidence even if a later acquisition fails.

## Calibration contingency

On DP83826I/E and AI/AE, this procedure requires quiesced diagnostics, a
stopped MAC and explicit maintenance and HARD-reset admission. Cable preflight
can observe bit 14 and reject before changing hardware. After taking that result,
the owner can admit this procedure under those prerequisites. An outstanding
cable session keeps its cleanup barrier after a rejected stop.
[Cable stop and external disposition](cable.md#stop-cancellation-and-restoration)

Read CDCR once and preserve that word as evidence. If bit 14 reads low and the
driver has no earlier outstanding high observation, recovery ends after the read.
A current or retained high requires one indivisible two-write batch. Use the
fresh word to deassert calibration with manual start neutral, then immediately
issue literal HARD. Reserve the complete pair,
minimum quiet period and first completion poll before mutation. The backend
stops at its first failure. An ambiguous clear cannot authorize an automatic
post-error continuation: retain its effect and cleanup obligation, then let the
owner admit a new HARD recovery. Any attempted or unprovably omitted HARD frame
establishes the persistent bus-wide quiet floor, including error/cancel/take.

Successful HARD completion and re-identification prove reset completion only.
They do not prove resistor calibration completed or achieved an accurate value.
Later initialization restores persistent controls with a separate retained
result. No calibration polling loop or automatic reset retry exists.

## Fixture and application responsibilities

The compiling [owner example](../examples/portable/Electrical.h) separates
entry, application dwell, explicit stop and later initialization. Identify the
PHY ordering suffix/revision, board, supplies/VDDIO, clock, magnetics, cable,
termination/load and routing. Use a calibrated differential MDI probe and
suitable compliance fixture/reference conditions, plus MAC-pin probes for slew
and TX_EN/COL timing. Record instrument calibration, bandwidth/loading, selected
pair/rate/pattern, raw traces, limits, ambient conditions and each entry/exit
result. Keep the MAC stopped until verified restoration and application approval.
A missing or failed exit invalidates the session verdict even if a stimulus
looked correct. Do not operate a fixture from these host examples automatically.

`ioctrl_example`, `analog_rx_gain`, `compt_reserved` and `hard_reset_straps`
remain explicit source/qualification limits. Q19 covers the sourced script
adaptations and physical compliance; hardware results, electrical timing,
resistor accuracy and energy measurements are NOT RUN.

A reset command alone does not mean a compliance stimulus is active: reset
acceptance, completion, quiet floor and restoration debt remain separate from
the first attempted companion/profile/stimulus write. Cancellation immediately
after the initial HARD therefore permits ordinary bounded reconciliation once
the floor expires. An owner-attested external reset or POR clears current
electrical sessions and calibration HARD debt without changing a frozen result.

Shared replay leaves the analog pass before handing control to owned pins, WoL,
interrupts and power. Combined profiles retain readiness and cleanup barriers
until those later passes also finish. An admitted read observing an active reset
interrupts a maintenance pass before another dependent snapshot-based write.

## DP83822 copper procedures

The stopped owner can select a TX or Te swing code, line-driver class, MAC RX
termination, supply detection and documented DSP controls with
`startConfigureDp83822Tuning`. Each request adds one field to persistent intent.
Unowned LDCTRL fields survive the read-modify-write. Use
`dp83822CopperSwingMvpp` and `dp83822MacImpedanceCentiOhms` for nominal values.
The application identifies the rail before enabling an override. The driver
reads 0421 during preflight. Protected timer, gain and filter words have only
the SNLA383 recipe values and conditions established by the ledger.

For compliance, stop the MAC and identify the pair and fixture. TX100 and
10BASE-Te start with HARD and force the requested speed and pair. A reset alone leaves restoration debt. A companion write can activate the temporary profile. PHYCR verification checks writable pair and LED controls under mask C0A0h, allowing the strapped address and live link/pause bits to vary. PRBS10 writes
7108 to BISCR before digital restart. COUNT100 stages the high and low count
fields with the enable clear. PATTERN10 accepts codes 0 through 13. The
harmonic measurement remains open under the table 8-32 conflict.

CABLE_BREAK and CABLE_BREAK_EEE_OFF apply the SNLA383 section 3.1 copper recipe
after checking that the reset-strap link mode matches the verified entry profile. The latter includes 04D1=0182. A possible
opaque write leaves cleanup owed across stop and ordinary replay. Establish
external reset or power disposition and reinitialize before releasing traffic.
The recipe writes the whole published CR3 word 120F, which clears both port mirror
bits. The initialization after that disposition writes the mirror of the persistent
profile again. The other compliance modes use the mirror from `Config::portMirror`.
On a mirrored DP83822 the driver writes and verifies CR3 mask 0060 after HARD.
The application measures disruption and link recovery at both endpoints.
See the [procedure sources and limits](https://github.com/janhavelka/DP8382x/blob/fdf78f97948c3e97c116de21b2c7e84c44b68810/docs/reports/implementation/66-p22-diagnostics.md).
