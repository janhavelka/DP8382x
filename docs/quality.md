# Quality and hardware link-loss controls

On DP83825I, section 6.3.16.2 permits all combinations of CR3[10,3:0].
The quality owner updates those bits independently of the crossover fields
and retains PHYSTS and FLDS evidence. If preflight reads an RCSR[7] value
that contradicts the declared role, the operation retains the mismatch and
the collector keeps the FIFO events. A later transfer or release error stays
primary. The TX100 owner sets CR2[2] for idle
RX errors. Leave `scramblerBypass` false and `fifoDepthCode` zero. Configuration
and restoration preserve PHYSCR[11] and [9:8] for compliance and loopback.
Requests for bypass or a nonzero FIFO code return `UNSUPPORTED` at admission. The DP83826
threshold recipe and its maximum timing claim apply only to that map.
[DP83825I register and procedure inventory](registers/dp83825i.json)

AI/AE admit FLD in declared and observed MII. MLT3, low SNR or descrambler
selection requires energy or RX-error detection, including with raw threshold
overrides. The owner disables detectors before programming thresholds and
verifies the recipe before enabling CR3[10,3:0]. Bits 6:5 remain preserved.
For the documented MLT3 recipe, any subsequent read of 0117 that differs
from 0417 withdraws verification, including a change in the read-only nibble.
If that read arrives between polls, the pending configuration stops before
its next write and retains the mismatch and any cleanup obligation.
Use `strapSnapshot()` for the sampled Strap11 level. RX-error with MLT3
(option 4) and energy alone (option 5) are distinct board choices. TI recommends
disabling energy detection when baseline wander is expected. The rollover
guide recommends Strap11 HIGH for its EMC result. Each board needs its own
timing and EMC measurements. AI and AE admit the documented TX100 and TX10
controls through the same quality owner and CLI.

The [typed control CLI](cli.md#typed-controls) applies quality and link-loss settings and exposes raw or cached MSE through the existing owner.

`startConfigureQuality` admits an explicit `QualitySettings` profile into the
existing operation slot. Starts perform no MDIO or clock calls. The application
stops MAC traffic, admits maintenance, then polls with a finite deadline, frame
budget and stall limit. Each complete indirect or read/modify/write batch holds
the shared controller owner; no lock survives a poll. Configuration success
proves owned register readback, not link recovery or physical signal quality.

Profiles independently own Fast Link Drop, 100BASE-TX controls, 10BASE-Te controls
and hardware recovery. Unowned groups are untouched. Once admitted, an owned
group remains in the persistent profile; change its values explicitly instead
of silently dropping restoration responsibility. Desired settings, partial raw
words and whole-profile trust are separate in `qualitySnapshot()`.

| Group | Controls and admission | Evidence limits |
| --- | --- | --- |
| Fast Link Drop | Named cause subset, MII for nonzero causes; zero disable legal on RMII | Unknown reset nibble is observed, never assumed. MLT3 and descrambler use the documented recipes unless raw threshold override is explicitly requested. |
| 100BASE-TX | Scrambler bypass, far-end-loopback FIFO depth and RX_ER during idle | Bypass requires coordinated traffic/partner use. FIFO depth is not a general MAC buffering control. |
| 10BASE-Te | Lower threshold, legal squelch codes, NLP/jabber disables, short/long preamble with partner admission | No cable-length or packet-acceptance guarantee. Initialization retains sole ownership of mandatory VOD setup. |
| Link-loss recovery | One explicitly owned hardware policy flag | Partner events govern behavior; this is not software retry or automatic reset policy. |

The [ledger](registers/dp83826i.json) owns the numeric field map. Original-source
[literal vectors](register-vectors.md) and `test/quality.cpp` check encodings and
preservation independently. CR2 odd-nibble detection remains
[`configureInterface`](interface-clock.md) ownership: set disables detection.
Quality owns only its separate RX_ER-idle bit; GENCFG IPG is another control.
Next-page exchange remains [`startConfigure`](negotiation.md) ownership.

Fast Link Drop captures PHYSTS before FLDS, disables detector causes before
changing thresholds, verifies each prerequisite, then enables and verifies the
requested cause set. Nonzero activation checks both the declared and observed
MII mode. MLT3 window/threshold zero codes are prohibited. Raw overrides retain
`fld_threshold_recipe`; they do not inherit the recipe's physical claims.
For source-recipe combinations, modes 1–4 have a printed maximum of 10 us,
descrambler 11 us. Modes 2, 3 and 5 require energy-loss or RX-error detection
enabled for those maxima. Other legal combinations remain configurable without
that claim. An unexpected preserved reserved nibble also withholds recipe-based
maximum applicability without authorizing a reserved-bit write. These silicon bounds exclude host observation latency and are never
converted into driver completion deadlines.

All 10BTSCR prerequisite, RMW and verification reads pass through the single
collector. Consumed polarity and PHYSTS mirror evidence survives a later failed
frame. A possibly consumed read without returned data marks possible history
loss. `collectEvents` uses that collector for FCSCR, RECR and MISR evidence.
DP83822 accumulates its 16-bit saturating RECR. The original DP83826I/E
retains raw RECR and RMII status under its interpretation gates. Cached
readers consume nothing. [Counter evidence](event-counters.md#sources-and-ordering)

Cancellation or failure ends the operation immediately, retaining accepted or
uncertain effects and the original error. After mutation, OP-9 blocks new
configuration until a separately admitted `startInitialize` restores the owned
profile, or the application explicitly abandons cleanup. No retry, hidden
rollback or post-failure write is issued. Initialization, diagnostic restoration
and reset-bearing power/EEE recovery share the same quality pass, after interface
restoration and before output activation/final power policy. `startVerify` reads
owned fields without writing controls and cannot discharge a cleanup obligation.

`readSignalQuality` reads vendor 31:0218h in one controller hold. DP83826
grades and DP83825I use four frames. DP83822 adds PHYSTS and CR2 for six.
Only a successful acquisition replaces the caller's output. An unbound
instance or an early OPERATION_ACTIVE rejection preserves the cache.
Other failures record their status and mark the prior sample stale at its
original time. Cached identity and link context have independent validity.

DP83826 grades report the raw word, including zero, with the class
UNCLASSIFIED. Their address, scaling and update-time questions remain under
`mse_address`. The driver uses 0218h and reports the raw value without conversion.
On DP83825I, SDAA081 table 2-6 rates values below 020Ah excellent and above
033Bh poor. Values strictly between the endpoints are good and both endpoints
remain unclassified. DP83822 uses the inclusive band described below.

The [portable example](../examples/portable/Quality.h) shows explicit MII policy
and one acquisition rendered through multiple cached views. The shared CLI
uses the same owners and formats cached evidence without live reads.

Physical qualification requires an identified MII fixture, controlled energy,
symbol/error/descrambler stimuli, a partner and oscilloscope timing correlated
with actual link indication. Test each detector and combination, threshold
override, scrambler/FIFO setting, polarity, preamble and jabber/NLP behavior;
record part, straps, clock, cable and firmware identity. MSE needs authoritative
address/scaling evidence and calibrated measurements before derived units.
Host tests establish protocol and evidence retention only. Physical latency,
signal quality, partner compatibility and unavailable MII fixtures remain
NOT RUN; the initial RMII board does not remove the MII software controls.

Quality prerequisite reads retain active-reset and contradictory BMCR mode
evidence before a later read or release can fail. An interleaved admitted read
that observes reset/restart terminates the current maintenance pass before any
next dependent write. Raw observation success and interrupted-operation failure
remain distinct. A quarantined-controller MSE request performs no I/O, leaves
caller output unchanged, and marks the previous cached value stale at its old
timestamp with the rejection status.

## DP83822 channel quality

Read a current copper link with `readLinkStatus` before `readSignalQuality`.
The latter holds the controller for six frames to sample vendor 0218, PHYSTS
and CR2. The collector retains returned PHYSTS latch evidence even if the
final CR2 read fails. A lost link, changed medium or temporary diagnostic stimulus
invalidates the measurement. SNLA437A table 2-11 classifies raw values below
020A as excellent, 020A through 033B inclusive as good and higher values as
poor. `signalQualitySnapshot()` copies the retained value and timestamps.
Hardware thresholds at 0121, 0122 and 0123 have separate tuning ownership.
