# Live and cached link observations

On DP83825I, twisted-pair AN supports every nonempty subset of the four
10/100 half/full technologies. The configuration owner writes local ANAR[13]
as zero and verifies that it reads back as zero. Partner ALNPAR[13] records
the partner's advertisement. [SNLS638C, tables 7-7 and 7-8](reference/source/TI-DP83825I-SNLS638C.pdf)

Forced operation permits either robust crossover setting. Extended full duplex
is meaningful with a forced 100BASE-TX peer. PHYSTS[2:1] reports the live local duplex and speed. Partner configuration requires separate evidence.

`readLinkStatus` acquires a bounded observation at the configured PHY address.
`linkSnapshot` copies the retained value without MDIO, clock callbacks, event
acknowledgement or age calculation. Serialize both through the application owner.
The [linked example](../examples/portable/LinkStatus.h) separates sampling from
the application's optional 100/full and maximum-age policy.

## Admission and acquisition

Copper link acquisition rechecks the eleven-frame, two-callback reserve at the
first submission. An observed
BMCR reset stales the cached link and leaves the caller's output untouched
while the collector retains completed reads. Reinitialize before acquiring
a fresh link.

A delivered BMCR mode, owned copper ANAR field or PHYCR routing bit that contradicts the verified
profile withdraws configuration trust even if the remaining reads fail. In
negotiated mode the settings snapshot retains the delivered advertisement.
In forced mode it keeps the historical advertisement. A complete copper
observation records the live word in either mode. PHYCR bit 15 selects automatic
crossover. Bit 14 specifies the pair only in manual mode. PHYCR pause status
bits can change while the routing settings remain verified. The native adapter requires
stop when the observation withdraws SDK agreement. An optical observation can
withdraw live settings trust while a completed operation awaits delivery.
Taking that token returns the original status and mismatch evidence.

Independent Clause 22 or DEVAD 31 alias reads can also expose a change to the
copper controls in CR1 or CR2. The driver compares the same fields it verified
when applying the profile, including DP83822 fast timing and effective parallel
detection. A change to an owned field marks the cached link stale and withdraws
profile trust. Other owners may still change their own fields. On DP83826 the
next forced 100/half observation then leaves duplex unresolved until the
profile passes verification again. The copper link read plan stays at eleven
frames. Shared register samples from other procedures use the same checks.

Initialization and accepted identity are required; verified settings are not
required merely to observe link. OP-14 admits the call between operation polls
and while a result is pending. It rejects callback reentry, reset WAIT, the
persistent hard-reset quiet floor and an active typed next-page exchange. The
last restriction prevents stealing ANER page evidence from the exchange owner.
The backend must honor the shared controller owner across every PHY address.

Stage 20 [event/counter acquisition](event-counters.md) extends the same collector.
A link read can update per-source partial history and stale a previously complete
counter aggregate; cached link/counter readers consume neither. Chip error counts
remain separate from MDIO activity and [passive managed health](health.md).

Each successful copper observation uses eleven Clause 22 reads. Addresses are hexadecimal.

| Declared PHY | First batch | Second batch |
| --- | --- | --- |
| DP83826I/E, DP83825I, DP83826AI/AE, DP83822I/H/IF/HF | `10 01 01 00 04 05 06 19` | `0B 10 01` |

Reading BMSR clears the remote fault in BMSR[4]
and its PHYSTS[6] mirror. The collector retains fault bits from completed reads
even if a later read or the controller release fails. [SNLS647I tables 8-20 and 8-34](reference/source/TI-DP83826I-E-SNLS647I.pdf), [SNLS638C tables 7-4 and 7-19](reference/source/TI-DP83825I-SNLS638C.pdf), [SNLS783A tables 8-21 and 8-35](reference/source/TI-DP83826AI-AE-SNLS783A.pdf), [SNLS505H table 8-16](reference/source/TI-DP83822-SNLS505H.pdf)

Admission reserves eleven frames and both callback bounds under one absolute
deadline. Each batch rechecks its remaining allowance. The lock is released
when each callback returns; there is no wait, retry or resampling loop. All
destructive receipts use the existing collector. A later failure cannot erase
the successfully consumed prefix, and an ambiguous destructive failure marks
possible history loss. The snapshot retains the first BMSR word and uses the
second as its current link sample. PHYSTS precedes ANER's dependent clearing effects.

Current/final BMSR and both PHYSTS words must agree on link and AN completion,
including agreement between BMSR and PHYSTS at each bookend. Applicable resolved
PHYSTS mode must also agree. Detected change returns BUSY/OBSERVATION_CHANGED,
leaves ordinary output unchanged and marks the previous aggregate stale.
The independent [literal vectors](register-vectors.md#prompt-19-link-observation-vectors)
give exact masks. This checks consistency, not simultaneous sampling: a change
which returns to the same state between observations can remain unseen.

### Lost port mirror

CR3 opens the second batch so that the final PHYSTS and BMSR reads stay last.
No register ledger lists a side effect of reading it. The collector compares
bits 6:5 (mask `0x0060`) with the last copper profile that the driver verified.
This applies to every `Config::portMirror` value, including `UNSPECIFIED`. Other
CR3 bits do not count.

The comparison continues when another changed register has already made the settings
dirty. It ends when the driver writes the two bits itself, invalidates the device
or binds again. The next verified profile starts it again. A maintenance write that
provably had no effect does not end it.

Power-up, RESET_N and a hard reset clear both bits. A difference therefore
means that the PHY lost its register contents, including the 10BASE-Te setup
that only initialization writes. The observation ends like an observed BMCR reset:

- The call returns `INVALID_CONFIG/DEVICE_INVALIDATED`. An error of a later read,
  the bus release or the deadline takes precedence. The invalidation stays.
- The caller's snapshot does not change, and the cached link becomes stale.
- The driver is no longer initialized. Only a completed `startInitialize`, which
  replays the desired profile, restores it. A configuration, a verification or
  SDK reconciliation alone does not.
- A running operation ends with `INVALID_CONFIG/DEVICE_INVALIDATED`, even if the
  observation returns the error of a later step.

A successful raw CR3 read makes the same comparison and invalidates the device. The
read itself still returns `OK` and the word. A configuration reads CR3 before its first
write, so it also ends with `DEVICE_INVALIDATED` and writes nothing. A verification
reports `CONFIG_MISMATCH`. The next observation or configuration then reports the loss.

A failed CR3 read delivers no value and proves nothing. `LinkSnapshot::rawCr3` keeps
the raw word. When neither swap is verified, both bits are clear before and
after a reset, and this check cannot detect it.
A working link does not prove the mirror. Auto-MDIX can correct swapped pairs, and
100BASE-TX does not depend on polarity. The interaction of the mirror with Auto-MDIX
is unmeasured. [Q11](hardware-validation.md#boot-link-and-recovery-case-inventory)

On DP83822IF/HF in 100BASE-FX, ordinary observation uses a single four-read
batch (`0A 00 10 01`). It returns raw indications with `changeTracked=false`.
For an explicit, disruptive optical sample, use the [maintenance refresh](api-contracts.md#dp83822if-and-hf-optical-profiles).

## Meaning and validity

| Evidence | Meaning | Separate concern |
| --- | --- | --- |
| `valid && !stale && changeTracked`, `linkUp=false` | Successful current DOWN observation | The completed batches count as successful managed MDIO traffic. |
| `valid && !stale`, `changeTracked=false` | Current raw FX indications | The observation withholds resolved link and mode. |
| UP, negotiation IN_PROGRESS | Link bit observed; mode may be unresolved | No implicit negotiation wait |
| `resolvedModeValid` | Applicable local speed and duplex | Forced mode does not prove partner duplex |
| `pauseValid` | Qualified IEEE pause result agrees with PHYCR | MAC flow-control policy is application-owned |
| `stale`, old values/time | Previous coherent observation is historical | No synthetic DOWN or fresh timestamp |
| `lastRefreshStatus` and transport receipt | Acquisition/error evidence | Managed health counts each batch separately; see [health](health.md) |
| Application 100/full/age policy | Owner decides whether the value is usable | DHCP, IP, EtherCAT and machine readiness are not PHY fields |

With AN disabled on DP83822 copper and DP83825I, speed and duplex come from PHYSTS[2:1].
On DP83826I/E/AI/AE, forced speed and duplex come from BMCR and
PHYSTS mode bits remain raw. On those profiles, forced 100/half is unresolved
unless prior whole-profile VERIFIED evidence proves CR2 extension zero and
extension is not desired. Strap-forced BMCR readback remains source-implied
pending Q11 measurements. Forced mode never establishes pause.

With completed AN, PHYSTS supplies mode unless ANER reports parallel-detection
fault. Parallel full duplex requires verified CR2 extension and a 100 Mbit/s
result; it has no negotiated pause. Normal pause additionally needs an AN-capable
partner, IEEE base-page selectors, and a highest-common full-duplex technology
matching observed speed. IEEE Table 28B-3 determines local RX/TX; PHYCR is a
cross-check. Disagreement invalidates pause while retaining both advertisements,
PHYCR and the independently qualified mode. Half duplex, pending AN and forced
mode keep pause invalid, including when numeric defaults happen to be zero.

During a running operation after an attempted/possible semantic write, or while
temporary settings may be active, a coherent link bit can still be published,
but mode and pause remain unresolved. Writes, reset, external invalidation and
changed identity make prior observations stale. Rebind/end clear binding-local
history. No configuration, SDK notification or automatic recovery is performed.

## Time, retained changes and failure

`observedSinceUs` is the raw clock lower bound before acquisition;
`observedAtUs` is the completion upper bound including clock quantization lag.
Both belong to the binding's monotonic microsecond domain. `timeValid` explicitly
qualifies the interval; zero is a valid time. For a conservative maximum age use
the owner's current upper time minus `observedSinceUs`, after checking order and
overflow. Subtracting the completion upper bound could understate sample age.
The example accepts a supplied current upper time and does no clock reads.

An admitted failed refresh, including insufficient frames, aggregate time or
controller quarantine,
preserves old values and interval, sets stale and retains its exact error.
Quarantine rejection performs no bus/clock callbacks or managed-health accounting;
repeated rejection does not duplicate the retained STALE transition.
Local owner/lifecycle admission rejection does not manufacture an acquisition.
A clock regression/overflow detected anywhere in the driver invalidates cached
link use with CLOCK_CONTRACT; old time remains historical and cannot be compared
to the failed domain. Partial collector samples keep their independent timestamp
validity even when ordinary aggregate publication fails.

`change` reports FIRST_VALID, CHANGED, REPEATED, STALE or REGAINED. The saturating
`observations` count advances on every coherent publication. `changes` counts
first validity, semantic tuple changes and fresh/stale transitions. Repeated
failure while stale adds no transition. Raw latch history and timestamps are
excluded from semantic equality. Cached readers neither consume nor alter these
values. This retains change evidence for later adapter polling; it is not an
event queue or a guarantee that every physical flap was observed.

## Evidence and limits

[Original-source review](https://github.com/janhavelka/DP8382x/blob/fdf78f97948c3e97c116de21b2c7e84c44b68810/docs/reports/implementation/19-source-review.md) covers
SNLS647I tables 8-19/20/23/24/25/29/34/43 and IEEE 802.3 Table 28B-3.
[Host tests](../test/link.cpp) inject each read failure and read-boundary change,
exercise independent pause literals, clock/budget boundaries and shared ownership.
The [stage report](https://github.com/janhavelka/DP8382x/blob/fdf78f97948c3e97c116de21b2c7e84c44b68810/docs/reports/implementation/19-link-observation.md) separates host,
portable-consumer, SDK and physical results. Q11, real cable/partner behavior,
MDIO timing and hardware qualification remain NOT RUN. The original DP83826I/E
`forced_physts` gate leaves its forced-mode PHYSTS bits raw. DP83822 copper
has its own forced-mode definition in SNLS505H table 8-16.

[Raw MSE](quality.md) retains the previously cached link context with its own
time/validity. A changed link observation invalidates that sample's freshness;
neither acquisition claims simultaneous PHY sampling or derives SNR. Next-page
and pause continue to use the existing link/collector contracts.
