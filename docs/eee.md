# EEE configuration and observations

The [typed control CLI](cli.md#typed-controls) exposes EEE configure, explicit read and cached status under the existing reset and collector ownership.

`startConfigureEee` owns a complete, explicit `EeeSettings` policy in the existing
operation slot. `readEeeStatus` acquires bounded live evidence;
`eeeSnapshot` and `evidenceSnapshot` are passive. No default initialization
activates EEE. The exact DP83826I procedure is SNLS647I 8.3.3.1, with the
[source-implied mapping and independent literals](register-vectors.md).
The `eee_wire` and `eee_control_semantics` gates remain physical-check pending
under Q1. Host success does not qualify the wire mapping or interoperability.

## Admission and effect ownership

Enable requires an initialized accepted device, an explicitly owned verified
AN profile and maintenance admission. Both MII/RMII and every legal AN technology
subset remain supported. The 10BASE-Te amplitude behavior does not create a
10-Mbit EEE advertisement bit or prove negotiated LPI100. Advertisement accepts
only zero or 100BASE-TX EEE; reserved technologies reject before I/O.

`bypassBit0` and `bypassBit3` name the two exact-part capability-bypass controls.
True clears the respective bit; false disables bypass by setting it. The source
does not establish independent TX/RX directional meanings for these controls.
Only the admitted control mask is modified; opaque recipe bits are preserved.
EEE configuration keeps forced TX LPI clear. [Explicit LPI calls](lpi.md) own its temporary bit 12 session.

Host-controlled next-page exchange cannot run while EEE is enabled. Forced link
profiles, explicit active-sleep/IEEE-down/PLL-disable policies, alternate LED IRQ
routes and temporary loopback/BIST/manual cable overrides must first disable EEE.
Those choices conflict with this recipe's AN, clock or opaque diagnostic state;
the library does not silently turn them off. A known conflict rejects without
callbacks or desired-state changes. The exact clock row remains in the recipe;
its explicit sequence permission does not authorize generic reserved-bit writes.
The recipe owns the LED1 clock setting. A BASIC or ENHANCED pin profile
must release LED1 before enabling EEE. The same check applies when an
application requests LED1 after enabling EEE.

## One reset-bearing procedure

The following sequence applies to DP83826I/E. Admission uses no bus or clock
callbacks. Polls perform one complete terminal batch, yielding
before an indivisible MMD transaction if the slice is too short. The shared MDIO
owner includes every PHY and observes the persistent HARD silence floor.

1. Read identity/straps and reset state through existing initialization admission.
2. Require the whole capability word to equal the Q1 literal before HARD. Selector
   frames are physical writes, but this check performs no target mutation.
3. Issue the single literal HARD command, wait cooperatively through its minimum
   silence, poll completion and reselect identity/straps.
4. Execute row 2 and require its whole advertisement word to match before the
   other sixteen rows. Every row uses its exact DEVAD and a complete fresh
   selector/address/data sequence. Opaque words are not individually certified by
   invented readback masks.
5. Apply the requested legal advertisement and bypass controls, verify their
   stable owned bits, then replay mandatory VOD and the owned link profile.
   Thus the final profile restart uses the desired EEE advertisement.
6. Verify EEE stable controls, then restore/verify owned autorun, IRQ and power
   policies in the existing order. Only complete proof publishes restoration.

For I/E the eighteen recipe rows and two self-checks cost 74 frames.
Including the first reset poll, reserve 75 frames in 21 callbacks before
capability and 71 in 20 before HARD. Allow separately for identity and
profile replay. On all DP83826 grades the earlier identity, two strap reads,
BMCR and PHYRCR cost 12 frames in five calls. These precede both reservations.

At each reservation require at least the remaining frame count `F` and
`raw + 4 * clockLagUs + F * frameUs + C * fixedUs + max(hardResetQuietUs(), pollIntervalUs) < deadlineUs`
for `C` remaining callbacks. Either shortage returns OPERATION_TIMEOUT with
BOUND_ADMISSION after the ordinary batch check. Extra reset polls and late
owner scheduling can still exhaust the budget. No nominal EEE sleep/wake
interval is used as a completion maximum. [Poll order and other reservations](api-contracts.md#one-cooperative-operation-and-retained-result)

Disable uses HARD plus shared persistent replay, then verifies advertisement
clear. There is no inverse opaque recipe. With owned EEE on DP83826 grades, each
`startInitialize` restores it through exactly one effective HARD, including a
caller request of NONE, PCS or RESTART. `OperationResult.reset` reports that
actual kind; requests without owned EEE retain the earlier reset semantics.
This explicit upgrade ensures interrupted opaque setup is never repaired by
stable-register checks alone. Ordinary CONFIGURE/VERIFY read the EEE controls;
they do not recursively restart the recipe. VERIFY cannot clear restoration debt.

Failures and cancellation freeze their own result, possible effects, primary and
release statuses, and OP-9 restoration obligation. Another initialization has a
new token/budget/result. It does not rewrite the earlier failure. Failed HARD
attempts retain the shared-bus silence floor through cancellation and result take.
No lock spans a wait. End/rebind obey the existing debt/lifetime rules.

## Acquisition and cached meaning

A complete status pass is exactly 31 frames in eight terminal callbacks: leading
BMCR/two BMSR/PHYSTS reads, six separately addressed EEE words, and trailing
BMSR/PHYSTS/BMCR checks. No drain, retry or wait for negotiation occurs. A changing
bookend returns OBSERVATION_CHANGED with ordinary output unchanged. This bounded
check is not simultaneous silicon sampling and cannot exclude an unobserved ABA
change. The selected raw 3/7 allowlist remains only the three non-destructive
capability/local/partner words; raw writes and other offsets reject.

The single collector owns latched EEE status and the read-clear wake counter,
qualified by DEVAD so they cannot alias vendor BMSR/BISCR. Each successfully
consumed sample survives any later error. An ambiguous destructive-read failure
marks possible history loss. Saturated wake-error raw data is a lower bound,
not an exact accumulated error rate. Host sample/history consumption remains
separate from hardware clearing and MDIO/managed-health counters.

| Evidence | Meaning |
| --- | --- |
| desired/trust | Requested policy and stable owned verification; opaque setup additionally needs a completed recipe. |
| capability/local/partner raw words and validity | Distinct observed support/advertisements, including valid negative evidence. |
| status/wakeErrors | Source-implied current/latched/RC words with history retained by the collector. |
| negotiatedValid/negotiated | Applicable coherent AN 100/full proof and local/partner EEE agreement; no current-LPI or power-saving guarantee. |
| stale/timeValid/observedAtUs | Freshness is explicit; old words and time survive incomplete acquisition. |

Observed reset, loopback, isolation, restart-pending state, disabled AN, unknown
capability bits or inconsistent bookends cannot publish negotiated success.
A later link loss/change or contradictory raw advertisement withdraws cached
negotiated validity. Valid contradictory control prefixes dirty trust even if
release or a later read fails. No later independent policy completion can bless
that dirty EEE proof. Cached readers cause no callbacks.
Controller-quarantined refreshes also mark cached evidence stale and negotiated
validity false, retaining raw words and their old timestamp. The BUSY status is
retained without callbacks or ordinary output publication.

[The portable example](../examples/portable/Eee.h) uses the shared owner-loop and
quiet-floor helper. Check Status before using ordinary output, then render any
number of passive copies. Applications coordinate MAC queues, latency and clock
ownership before explicit LPI entry; the PHY has no implied packet buffer.

Q1 remains NOT RUN: record exact part/revision/straps and real DEVAD 3/7 traces,
self-check words, partner agreement, bypass behavior and wake-error access.
Measure MAC/PHY interoperability, wake latency and energy separately. SDK/package
and physical evidence are separate from portable protocol tests.

## DP83826AI and DP83826AE

The revision-4 profile executes SNLS783A section 8.3.3.1 in order. From the
capability check the recipe, whole-word advertisement check and first HARD
poll require 111 frames in 30 callbacks. Admission also includes at least
67 frames in 29 calls for replay. Reidentification and straps cost 10/3,
EEE policy 17/4, mandatory VOD 8/2, AN 24/18 and final EEE proof 8/2.
This gives 178 frames in 59 callbacks before capability and 174 in 58
after deducting its four frames and one call. Both checks add the cost of
replaying other owned settings.
Further hardware polling consumes the remaining allowance. Live status reads
take PHYSTS before the consuming BMSR samples at both ends.

The last two writes are BMCR=3300 and vendor 0466=FD00. The result retains
the restart outcome separately if the last transaction fails. The 36 microsecond wake
value is nominal. [A procedure ledger](registers/dp83826a-procedures.json)

## DP83825I functional mode

Enabling selects EXTENDED_REACH_EEE. Disabling selects DEFAULT. The
functional-mode reservation before HARD includes the first reset poll,
the selected script and its restart wait when present, identity and board
checks, applicable policy replay and saved settings for outstanding
diagnostic sessions. With DEFAULT, an AN profile and no other owned
features, the complete initialization takes 42 frames in 28 callbacks
when the first reset poll clears. Restoring loopback adds 9 frames in
6 callbacks. BIST with both packet settings saved adds another 5 in 4.
Cable restoration instead adds 57 frames in 14 callbacks. See the
[functional-mode contract](api-contracts.md#dp83825i-functional-mode-and-feature-ownership).

## DP83822I, H, IF and HF on copper

`startConfigureEee` applies the explicit policy on a declared copper PHY.
An enabled policy requires an owned autonegotiated link profile. The driver
reads the 100BASE-TX capability at MMD3/0014, installs the local advertisement
in MMD7/003C, updates 04D1[3:0] and verifies the owned fields before the link
owner replays its profile. This path requires no opaque analog script or hard
reset. A later initialization reapplies these settings before link restart.
On an IF/HF board strapped for FX and declared for copper, initialization
selects and verifies copper before replaying the PCS RX clock and EEE policy.
Verification reads them without commanding a restart. Forced 100BASE-FX
does not exchange EEE advertisements.

After any capability and pin preflight, the first advertisement update
requires room for two five-frame updates and two four-frame readbacks.
That is 18 frames in four calls, or 36 in eight with the two owned TX_ER
words. Require `raw + clockLagUs + F * frameUs + C * fixedUs < deadlineUs`.
Reserve separately for the later link replay and final verification.

The shared settings retain their existing encoding. With `enabled=true`,
leave `bypassBit0=false` to set the capability-enable field. Set
`bypassBit3=true` to clear the vendor bypass and use the standard local
advertisement. With vendor bypass set, bit 0 selects what the PHY advertises.
Set `disableNextPageReception` to suppress received EEE next pages and
`shutdownRxDuringQuiet` to shut down the analog RX path during quiet periods.
Disabling EEE explicitly clears bit 0 and the local advertisement. Bits
15:4 retain their observed values on every write.

On this family, `readEeeStatus` reserves 39 frames across ten callbacks.
It brackets the standard registers and vendor controls with direct link
observations. The snapshot reports both the local advertisement and bypass
word, including the strap-loaded policy before software configuration.
Check `negotiatedValid` before using `negotiated`. Pending autonegotiation,
a 10BASE-Te link, absent link or disabled next-page reception cannot establish
a negotiated 100BASE-TX LPI path. MMD3/0001 has ordinary read access on
DP83822. The wake-error counter at MMD3/0016 saturates at FFFF and clears on
read or PCS reset. The collector retains consumed samples across later errors.
A BMCR PCS-reset indication invalidates PCS observations and preserves the
strap capture on these grades.
Physical interoperability and power measurements remain pending per grade.
[SNLS505H §7.3.1 and tables 8-132/133, 8-137–142](reference/source/TI-DP83822-SNLS505H.pdf)
