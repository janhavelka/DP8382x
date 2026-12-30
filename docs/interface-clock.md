# Clock, interface and repeater configuration

## DP83822 boot interface

`Config::interface` describes the intended MAC wiring. On DP83822I/H/IF/HF
copper boards, `Config::dp83822BootInterface` defaults to `AS_WIRED`.
Startup compares the boot straps with the intended interface and checks the
RMII role when one is declared. To check a specific boot row, set the field
to `MII_25MHZ`, `RMII_LEADER_25MHZ`, `RMII_FOLLOWER_50MHZ` or
`RGMII_25MHZ`. With an explicit boot row, declare `Config::rmiiClock` for
an RMII target. This binding assumes a fixed XI reference. Only the follower
row uses a 50 MHz CMOS input. A boot row and target that need different input
frequencies fail at bind before any clock or MDIO callback.

With `AS_WIRED` on copper RMII, you can leave `rmiiClock` unspecified.
The driver then uses the current SOR1/SOR2 pair to check clock-loss approval.
A leader needs `Config::clockLossApproved` for [stoppable PCS RX](lpi.md#dp83822-external-mac-request),
[either sleep mode or IEEE power-down](power.md#dp83822-power-and-sleep).
These checks add no MDIO reads. [SNLS505H tables 7-13 and 8-84](reference/source/TI-DP83822-SNLS505H.pdf)

Startup checks the observed strap row, address, medium and LED modes before
issuing a software reset. An unexpected row returns `CONFIG_MISMATCH`.
When the observed row is correct but the target requires programming, set
`dp83822TransitionAdmitted` only if the MAC is stopped, XI and SMI stay
available, and the application owns the affected pins through restart and
restoration. Without this grant startup returns `UNSUPPORTED`. The owner can
still inspect the captured words with `strapSnapshot()` and
`decodeDp83822Straps`. Those words describe the boot configuration.
[SNLS505H table 7-13](reference/source/TI-DP83822-SNLS505H.pdf)

On initialized DP83822 copper, `readDp83822Interface(mode, budget)` reads
Clause 22 register 0x17 once. Bit 9 selects RGMII. With bit 9 clear, bit 5
selects RMII when set and MII when clear. The caller receives the mode on
success. For the vendor-31 alias, request `EvidenceSource::RCSR` through
`acquireEvidence` with at least four frames. The owner selects and reads the
word in one controller hold. Both paths retain the raw word in
`interfaceSnapshot().raw[5]` and accumulate the consumed overflow and
underflow indications in `evidenceSnapshot()`, including a completed read
followed by release failure. Inspecting either cache costs no frames. A
contradictory board strap or active medium invalidates the cached mode and
preserves the historical word. Electrical timing and working MAC traffic
require separate evidence. [SNLS505H §7.4.2.1 and table 8-23](reference/source/TI-DP83822-SNLS505H.pdf)

### Fixed RGMII shifts

On an initialized copper board running on declared RGMII wiring, set
`InterfaceSettings::interface` to `RGMII` and `referenceClockMHz` to 25.
Set `rgmiiRxShift` and `rgmiiTxShift` independently. True requests a
3.5 ns delay on that path. False requests aligned clock and data. Keep
the other control fields at their defaults. The application must attest
maintenance admission, a stopped MAC, available pins, stable reference,
available management clock and approval for the clock change.

`configureInterface` requires six frames and two callbacks within one
deadline. The first hold selects vendor-31 register 0017 in nonincrementing
mode, collects the FIFO status and updates the shift bits only if the
sample still selects RGMII. The second hold reads Clause 22 register 17h
to verify mode and both shifts. RCSR[12:11] at reset is 00, which leaves
RX aligned and TX delayed. The collector retains FIFO events from either
read. A failed or uncertain target write leaves the admitted settings
available for recovery. Inspect `InterfaceResult::mutationPossible` and
the operation's cleanup status. A separately admitted initialization
reapplies the owned shifts after rechecking the board. Physical timing on
each grade awaits measurement. [SNLS505H table 8-23](reference/source/TI-DP83822-SNLS505H.pdf)

### Software interface transition

`startInitialize` runs the transition cooperatively on a board with an explicit
boot declaration and grant. It checks live RCSR and IOCTRL1 before a mode
write. Each RCSR RMW checks the original mode and role under the controller
lock. Both reads feed the FIFO collector. A software 0-to-1 edge of RCSR[5]
requires the whole word `0462=4300`, followed by `001F=4000`. A strap-selected
RMII interface takes no such action. The literal drives the leader clock on
RX_D3 and temporarily tri-states LED_1. A software follower entry has an open
electrical question about that leader output. The fixed-XI board declaration
rejects a 25-to-50 MHz crossover.

Declare other owners' required IOCTRL1 fields in `dp83822Ioctrl1OwnedMask` and
`dp83822Ioctrl1OwnedValue`. Conflicting upper-field owners prevent entry.
After restart the driver reapplies the saved lower function and clock fields, including a zero strap-loaded LED_1 selection,
under a mask and verifies the mux and interface. On leaving RMII it returns
RX_D3 to its data function by masked write and restarts. TI documents the
entry literal and restart. Lower-field restoration and the exit procedure
are inferred from tables 5-1, 8-23 and 8-81. Keep consumers stopped across
these steps. `modeRecipePending`, `savedIoctrl1` and the restart receipt in
the interface snapshot carry interrupted work into a separately budgeted
initialization. An uncertain restart requires an accepted HARD reset.
Each new entry saves the current GPIO1 fields. Recovery of an interrupted
entry keeps the fields saved before its literal write. A correction to the
RMII role leaves the existing GPIO3 reference route under verification.
On exit, a HARD relatch that contradicts an external pin owner's declaration
returns `CONFIG_MISMATCH` before the mode write. That owner must re-establish
its fields before retry. A completed read that contradicts the required route
withdraws readiness even if controller release also fails. The result carries
the sampled word and the release failure separately.
[SNLS505H sections 7.4.1.2 and 7.4.2.1](reference/source/TI-DP83822-SNLS505H.pdf)

For hardware reset, release the MAC's TX_CLK driver on pin 2 before asserting
reset. The PHY drives the pin low in reset. For RGMII, enable the MAC clock
driver only once reset is released and the PHY is configured as the input.
The MAC supplies 2.5 MHz at 10 Mbit/s or 25 MHz at 100 Mbit/s. Keep the MAC
driver released through a software transition into RGMII. Pin direction during
a software reset or restart and the actual handover timing need measurement.
[SNLS505H tables 5-1 and 5-2](reference/source/TI-DP83822-SNLS505H.pdf)

### MII TX_CLK phase

Set `miiPhaseOwned` and choose `miiPhaseCode` from 0 through 15. The register
resets to zero. Table 8-36 gives the stable operand as [3:0], although the
enable prose calls it [4:0]. The owner reads 0042, writes one word containing
the four-bit code and a separate bit 4 W1S action, then verifies only the low
nibble. Combining operand and trigger in that target write is an inference
from the two field rows. The datasheet gives 4 ns per count of change relative
to XI. Its example changes 2 to 9 for +28 ns. Physical trigger ordering and
phase still require a scope.

The phase-only pass reserves 14 frames in five holds. If the same accepted
code reads back, replay can finish without another trigger. Inspect
`miiPhaseAction` alongside `raw[9]` and validity bit 9. A read-only verify
needs a retained accepted action. A possibly executed write with uncertain
completion requires HARD recovery. HARD replay establishes the new baseline
and reapplies the desired code. [SNLS505H table 8-36](reference/source/TI-DP83822-SNLS505H.pdf)

### RMII, compatibility and clock pins

For RMII declare the board role explicitly, including an external 50 MHz
CMOS input for follower or 25 MHz XI for leader. RCSR supplies TX shift,
revision and elasticity. The four elasticity codes 0/1/2/3 allow
16800/2400/7200/12000 bytes respectively at 50 ppm. At 100 ppm each
limit halves. The corresponding tolerance is 14/2/6/10 bits. With
`bypassRecoveredFifo` the value of RCSR[6] is zero, and 50 MHz appears
on RX_CLK. Declare recovered RX_CLK wiring and an active partner. In RGMII
`rgmiiSyncOwned` controls bit 10 independently of the fixed shifts.
Enabling TX sync requires the common reference attestation.

Set `dp83822CompatibilityOwned` to apply the applicable CR1 enhanced RMII
and fast RX_DV fields, CR2 conditional MII isolation, idle RX_ER, odd-nibble
disable and RMII RX clock selection, PHYSCR full-duplex MII COL, and
GENCFG minimum IPG. CR2 conditional isolation applies at 100BASE-TX half duplex
or either 10BASE-Te duplex. GENCFG[3] resets to 1 for 120 ns. An owned
profile clears it for 200 ns unless shorter MII IPG is requested. The mode
transition preserves unowned GENCFG. Before resuming non-MII traffic, the
application must ensure gaps of at least 200 ns or apply the 200 ns profile
while the MAC is stopped.
`isolationOwned` separately grants BMCR[10]. Board wiring owns RX_DV in
RMII and both sides of the repeater diagrams in section 7.4.1.3.

Set `gpioClock[0..2]` for GPIO1 (LED_1), GPIO2 (COL) and GPIO3 (RX_D3).
Each bit in `clockPinGrants` attests that its pin's data, LED, wake, SFD and
external consumers are released and that any wired RMII reference remains
available. MII requires unused COL on a full-duplex-only board to repurpose
GPIO2. MII and RGMII require RX_D3 for data. Pin 24 also supplies FX signal
detect on fiber-capable parts. The source and function share a single RMW
per mux word, 0462 for GPIO1/3 or 0463 for GPIO2. Function 3 enables the
source. Setting a pin to `UNOWNED` relinquishes replay responsibility and
leaves the current mux in place for the next pin owner. Codes 0, 1, 2, 4, 6, 7 select MAC interface clock, XI, internal
25 MHz, RMII leader 50 MHz, free-running 125 MHz or recovered 125 MHz.
Codes 3 and 5 are reserved. The recovered source requires a live partner.
Each owned mux adds nine frames and a readback. The application retains
responsibility for the physical load and reference direction.
For full-duplex MII COL, preflight reads IOCTRL2 and requires normal pin
function (bits 2:0 clear). To move from a clock to COL, release the clock
profile and have the pin owner restore the normal mux. To move from COL to a
clock, explicitly clear PHYSCR[4] first or let the new compatibility profile
clear it before the clock write. Relinquishing software ownership alone
leaves the existing hardware selection active.
[SNLS505H tables 5-1, 7-3, 8-10/11/17/23/78/81/82](reference/source/TI-DP83822-SNLS505H.pdf)

### MAC samples and latency qualification

The portable example decodes a MAC-supplied RGMII inter-frame nibble with
RX_DV low. Nibbles 9 and 3 report 10/full/up and 100/half/up. RX_D[2:1]
codes 2 and 3 are reserved. RX_CLK can stretch on either edge during
recovery or a speed change. Physical measurements must identify the grade,
clock source, interface, direction and pin timing. For 100BASE-TX latency,
sections 6.20 and 6.21 specify separate test conditions. The RGMII footnotes
require both 0009=0002 and the opaque 0457=0410. Its inverse is undocumented.
Normal profiles leave 0457 alone. IF/HF optical profiles support MII and RMII.
Recovered clock routing requires tracked partner evidence and is gated on FX.
GPIO1 clock output conflicts with SD wiring or the strap-selected input.
HARD rechecks this ownership before restoring a previously granted clock.
On FX, compatibility writes preserve CR2[3]. Requesting conditional MII
isolation returns INVALID_CONFIG before any clock or MDIO callback.
Software RMII entry that would tri-state a selected SD input is rejected.
FX+RGMII remains source-gated. [Optical profiles](api-contracts.md#dp83822if-and-hf-optical-profiles)
[Application example](../examples/portable/Interface.h) and
[SNLS505H sections 6.20/21 and 7.4.1.4](reference/source/TI-DP83822-SNLS505H.pdf)

## DP83825 and DP83826 clocks

For DP83825I, set `Config::interface` to `RMII` and `rmiiClock` to
`LEADER_25MHZ` or `FOLLOWER_50MHZ`. The two confirmations are SOR1[3]
and RCSR[7]. Both clear means leader, both set means follower. Every RCSR
sample goes through the FIFO collector, including the read of an atomic RMW.
The driver preserves reserved bits 6:5 despite the conflicting reset values in
table 7-26. Revision and elasticity occupy 4 and 1:0 respectively.

Follower `txClockShift` applies RCSR[8] and then vendor 0042=0014 for the
7.5–10.5 ns setup option in section 5.6. A completed companion write is
retained as procedural evidence. Recovery replays both writes. To return
to the default, establish a board reset baseline and a fresh binding. The
datasheet gives no inverse value for 0042. Electrical timing awaits measurement.

For a leader, setting BMCR isolation or selecting a nonzero pin 2 mux also
requires `Config::clockLossApproved`. An owner can set the mux with
`modifyMmd(31, 0x0305, 7, code, budget)`. Raw maintenance invalidates
configuration trust. Deep power remains gated. A later contradictory role
sample withdraws mutation authority. For repeater wiring, declare both PHYs
as followers of the same external 50 MHz oscillator as shown in figure 6-4.
The application owns that clock and the simultaneous external reset required
by section 6.3.10 for a managed pair. For an ordinary leader, section 6.3.9
permits `rxDv=true` with `repeater=false`.
[Source inventory](registers/dp83825i.json)

On AI/AE, initialization records the raw startup straps, which the interface
owner checks against SOR2. RCSR supplies the live mode. RMII owns IO_CFG1[8].
Pin 30 clock selection uses LED0_GPIO_CFG[5:0] at 0303, preserving the upper
bits. PLL selects 29h and recovered 125 MHz selects 31h with a live partner.
The owner must admit the pins, reference and clock change. Set `observePin31`
for an ENHANCED status read at 0308. The snapshot retains 0303 at index 8,
with validity bit 8. After HARD reset, only words sampled again have valid
bits. Raw values for unrequested pins remain available as historical data.
Programming the pin 31 mux remains source-gated.
[Register tables and ownership](registers/dp83826a-procedures.json)

The [typed control CLI](cli.md#typed-controls) applies one interface and repeater side per owner and exposes cached clock and mode evidence.

`configureInterface` applies one complete `InterfaceSettings` profile with a
finite `IoBudget`. `interfaceSnapshot` copies retained desired settings, observed
words and configuration trust without MDIO or clock sampling. The application
serializes these calls and every controller participant honors each complete
indirect or read/modify/write transaction.

The direct call checks its complete time allowance again at the first MDIO
submission. If scheduling consumed the reserve, the prior desired profile and
the caller's result remain intact and the controller receives no transaction.

The exact DP83826I sources are SNLS647I sections 8.3.7–10 and tables 8-19, 8-28/29,
8-35, 8-41, 8-73 through 8-78 and 8-84. The [ledger](register-map.md) owns field facts;
[independent vectors](register-vectors.md) and host tests establish literal
composition. Neither related-family registers nor vendor example code extend
the accepted exact-part permissions.

## Admission and interface matrix

The profile's `interface` must match the binding's application-declared MII or
RMII wiring. It does not change that declaration or configure a MAC. UNKNOWN,
RGMII and a mismatched declaration reject before I/O. A hardware strap may load
a different register value; applying an admitted profile establishes the requested
software setting while preserving observed mode separately.

Every request requires `maintenanceAdmitted`, `macStopped`, `pinsAvailable`,
`referenceClockStable`, `managementClockAvailable` and `clockChangeApproved`.
These are explicit application attestations, not measured properties. Stop the
affected MAC and clock consumers, establish the required reference and ensure
that the MDIO controller remains usable before calling. The same admission is
required for both isolating and reconnecting an interface. No automatic source
switch, clock wait, reset-pin operation or MAC restart is hidden in the call.

| Declared interface | Reference and direction | Admitted settings |
| --- | --- | --- |
| MII, BASIC or ENHANCED | Application supplies the declared 25 MHz reference; PHY supplies the MII interface clocks | Fast RX_DV, odd-nibble policy, COL in full duplex, minimum IPG and optional isolation. RMII-only settings must retain their dormant defaults. |
| RMII leader, BASIC or ENHANCED | 25 MHz crystal or CMOS oscillator reference; PHY supplies 50 MHz to the MAC or peer | RMII revision, elasticity, CRS_DV/RX_DV selection, compatible receive/IPG settings and optional isolation. TX clock shift rejects. |
| RMII follower, BASIC or ENHANCED | Shared 50 MHz CMOS reference from the MAC or another admitted source; never a second driver on the same clock net | Leader settings plus the documented transmit-clock shift. |

`referenceClockMHz` must be 25 for MII/leader and 50 for follower. Selecting
`RmiiClock` is a register intent, not proof that the reference is present. A live
change that lacks the required stopped-consumer declarations rejects even when
the silicon field itself is programmable.

BASIC and ENHANCED describe different pin maps and hardware bootstraps.
Table 4-3's absence of a BASIC repeater bootstrap does not remove the documented
runtime RX_DV control. BASIC odd-nibble detection is disabled by default; its
detailed register field remains programmable. ENHANCED Strap 1/Strap 6 are
POR-only observations; runtime writes do not resample them. Other families and
interfaces require their later exact-map qualification.

## RMII and compatibility controls

`revision10=false` selects RMII 1.2, where CRS_DV toggles at the end of a packet
to indicate carrier deassertion. `true` selects RMII 1.0, where CRS_DV remains
asserted through the final data without that toggle. `txClockShift` is accepted
only with the follower reference.

Elasticity encoding is deliberately not ordered by buffer depth:

| `elasticityCode` | Tolerance in bits | Maximum packet bytes at the documented ±50 ppm case | At ±100 ppm |
| --- | --- | --- | --- |
| 0 | 14 | 16800 | 8400 |
| 1 | 2 | 2400 | 1200 |
| 2 | 6 | 7200 | 3600 |
| 3 | 10 | 12000 | 6000 |

`maxFrameBytes` must be positive and within the selected source-backed bound;
`clockTolerancePpm` accepts the documented 50 or 100 ppm arithmetic cases. This
buffer-capacity validation does not certify clock electrical compliance, jitter
or the board's actual frequency error. The exact electrical specifications and
identified measurements still apply. MII does not use the RMII capacity fields.

`rxDv` selects RX_DV instead of CRS_DV on the RMII output. Repeater intent
requires RX_DV and the explicit `repeaterWiringAdmitted` declaration. There is no
additional repeater-enable register or autonomous forwarding/recovery policy.

The profile also owns these independent compatibility settings:

| Setting | Meaning |
| --- | --- |
| `fastRxDv` | Assert RX_DV on the first /J/ symbol instead of waiting for /JK/; a missing following /K/ produces RX_ER. |
| `oddNibbleDisable` | True disables odd-nibble transmit-error detection. False enables the documented extra TX_CLK cycle/error behavior. |
| `collisionFullDuplex` | Enable the COL signal in full duplex as well as half duplex. Admitted only for MII with a compatible COL pin owner. |
| `shortIpg` | Select 120 ns rather than 200 ns minimum IPG. This does not set application transmit scheduling. |

CR2's separate RX_ER-during-IDLE control is preserved; it is not the minimum-IPG
setting. Other owners' robust crossover, autorun, extended duplex, power,
loopback and IRQ fields are preserved. No setting establishes protocol or
EtherCAT conformance from register readback alone.

## Clock output and pin ownership

`ClockOutput::UNOWNED` preserves the current clock/LED1 route. ENHANCED mode
additionally admits the documented IO_CFG1 selection:

- `CLKOUT25` selects CLKOUT availability. The enum follows the field's name;
  section 8.3.8 describes buffered XI output, and actual output frequency and
  waveform still depend on the reference and physical configuration.
- `LED1` selects LED1/GPIO availability after the application releases its
  clock consumer. The pin/source owner remains responsible for the LED or
  interrupt/wake mux and source; clock selection does not enable those features.

The pass verifies the owned control and the read-only clock/LED availability
status. BASIC rejects these runtime clock-output requests because the detailed
override is ENHANCED-only. On original I/E, `PLL` and `RECOVERED` requests remain explicitly
source-gated: selectors are named, but the detailed mux tables do not provide
an unambiguous usable activation route. No input or tri-state clock-disable
encoding is invented from prose.

The interface profile and `PinSettings::led1ClockOverride` cannot both own the
clock-release field. Explicitly release the old owner before assigning the new
one. CLKOUT selection conflicts with a retained LED1 pin, IRQ or WoL role.
An owned COL request similarly conflicts with LED2 GPIO/IRQ/WoL use. Reverse
setters honor the same ownership. Enabled EEE's clock recipe excludes explicit
clock-route ownership and isolation. Application wiring is not an exception to
these source and ownership checks.

## Isolation and power

`isolationOwned` makes `isolate` authoritative; otherwise isolation remains
outside this profile. Isolation is distinct from the power owner's software
power-down request. Its BMCR update neutralizes reset/restart commands and uses
the existing software power intent instead of echoing a hardware-OR power-down
observation into a new software request.

Isolation disconnects the MAC interface while preserving serial management
access. In RMII leader mode it also disables the 50 MHz output. Releasing isolation
can reconnect that clock and the MAC pins, so `clockChangeApproved` is required
on both paths. The caller controls when downstream consumers and MAC traffic may
resume. A successful readback proves only the requested control bit.

The finite live preflight rejects an active reset/restart, an unowned interrupt
test, an unowned power-down observation or a disabled PLL before mutation. Owned
power intent remains separately visible. Shared initialization performs its
existing power preparation and restores final power policy after interface and
dependent pin/source settings.

If preflight finds that an owned BMCR mode has changed, the direct pass retains
the observed word and stops before its first interface write. A contradiction
seen later stops further batches and preserves any earlier write effects.

## Ordered application, evidence and restoration

The whole request and complete direct allowance are validated before desired
intent changes. The pass observes BMCR/PHYSCR prerequisites, prepares compatible
receive/COL/IPG controls, applies the IO route, configures RCSR and applies owned
isolation at the final dependency point. Each owned control has one atomic
read/modify/write and one masked readback. An owned clock route additionally
checks the read-only availability status.

The ordinary RMII profile takes 32 frames / 13 callbacks; a profile owning both the
clock route and isolation takes at most 39 frames / 16 callbacks. Admission computes
the exact smaller plan for the requested fields. Callbacks receive the remaining
aggregate allowance and hold at most one complete transaction. No lock spans
owner scheduling, no wait is invented and no failed phase retries.

Every RCSR read, including RMW and verification, enters the existing collector.
Its successfully consumed RC samples survive later failures. A read that may
have cleared hardware without valid data records possible history loss; it does
not become a zero-fault sample. Writes preserve reserved bit 6 and do not replay
the RC status bits. The `rmii_rc` conflict keeps raw samples available without
asserting overflow/underflow polarity or rearm semantics.

`InterfaceResult` retains primary and release status, exact attempted/completed
frames, target-effect evidence and the first mismatch. `InterfaceSnapshot`
retains desired intent separately from the RCSR-observed interface and per-word
validity. Failed requested words lose current validity; historical words/time
remain explicitly stale. A successful later word cannot erase an earlier
contradiction. Cached rendering performs no I/O or second destructive read.
LED1 pin, interrupt and wake views also require a verified owned clock route.
This applies equally to a pin-owned clock override and an interface-owned route.
An uncertain route makes those views stale even when their individual controls
were verified earlier. Reading wake detector status cannot repair clock routing.

After an accepted or possible mutation fails, OP-9 retains restoration debt.
There is no guessed rollback when a clock write makes readback unavailable.
Cancellation of a cooperative restoration freezes its own result; direct calls
have no intermediate token cancellation point. Local end cannot certify restored
clocks or stopped hardware. Separately admitted `startInitialize` restores the
same persistent profile with a new budget/result, before pin/IRQ/WoL and final
power completion. NONE, PCS, HARD, RESTART and existing power/diagnostic recovery
reuse this path with their distinct reset effects. `startVerify` uses the same
owned masks without writes. Reset never invents an unrequested interface profile.
Initialization does not publish readiness between mandatory setup and unfinished
pin/interface replay. Failed or cancelled restoration retains uninitialized state.

## Two-PHY repeater ownership and qualification

The application configures and verifies each identified PHY independently. It
first admits both board profiles and finite allowances, declares crossed
RX_D[1:0] to peer TX_D[1:0] and RX_DV to peer TX_EN, and establishes either one
leader plus one follower (DP83826), or two followers sharing one external
50 MHz source (DP83826 or DP83825I).
It must never connect two clock outputs. Matching traffic/speed requirements,
MAC replacement, scheduling and cable paths remain application responsibilities.

If the second PHY fails, preserve the first PHY's successful result and the
second PHY's partial evidence. Restore each owner separately as needed; success
on one side does not imply a working repeater, and software must not drain or
retry until the environment happens to work.

Physical qualification remains NOT RUN. Record exact part/revision, mode/straps,
board wiring, clock sources and consumers, firmware identity and instruments.
Measure reference/output frequency, jitter, interface edges, isolation/removal
and reconnect behavior, packet limits and repeater traffic in each admitted topology.
`pin_fields`/Q12 retains unresolved clock/mux permissions; `rmii_rc`/Q17 needs
controlled clock-offset/fault-injection and read-clear traces. Host tests prove
bounded composition, ownership and retained effects, not a working MAC clock,
repeater link or compliant electrical timing.

[Quality profiles](quality.md) own CR2 RX_ER-during-IDLE separately from this
profile's odd-nibble-disable bit and GENCFG IPG. Enabling Fast Link Drop on
DP83826 requires declared and observed MII. DP83825I supports it on RMII.
Both profiles preserve one another's masks and share restoration.

## DP83822 RMII repeater wiring

For each copper side, declare the board clock role, crossed RX_DV/data wiring,
stable reference, frame size and FIFO tolerance. The application can select a
leader and follower or two followers sharing an external 50 MHz reference.
Set both `repeater` and `rxDv` and grant `repeaterWiringAdmitted`. Isolation,
recovered RX clock and FIFO bypass conflict with this profile. Local register
verification covers one PHY. Peer wiring, COL timing and reach require a
separate observation. [SNLS505H figures 7-7 and 7-8](reference/source/TI-DP83822-SNLS505H.pdf)

## DP83822 MII delimiter outputs

Under stopped-MAC maintenance, grant the affected pads and the 120 ns minimum IPG to `startConfigureDp83822Sfd`. Select independent TX/RX pads and phase codes 0?7 in 8 ns steps. The core confirms live MII, programs PTPPSEL, PTPCFG, any owned GPIO mux and the documented 0456=000A word, then observes the digital restart clear. The optional accuracy aid shares wake enable and RXFS selection. Active packet filters require their wake owner. The cached snapshot retains each verified register with a validity bit, including a successful read followed by a failed controller release. Cable-break timer bits and TX_ER routing have separate owners. RMII/RGMII indication and timestamp accuracy await further evidence. [SNLS505H ?7.3.3](reference/source/TI-DP83822-SNLS505H.pdf) ? [SNLA437A ?2.3.5](reference/source/TI-DP83822-Troubleshooting-SNLA437A.pdf)

A cancelled or uncertain SFD update needs a completed restart before the
driver can verify the route. An external power or state invalidation also
withdraws that proof. Use initialization to replay the owned route and poll
through the post-write quiet interval. The operation publishes its next poll
time. The SDK owner holds shared-bus admission through result delivery and
releases the controller mutex between callbacks.

When the accuracy aid changes wake selection, the collector saves the pending
RXFS and MISR2 evidence, treats events at the transition as ambiguous, and
then attributes later events to the verified selector. Releasing the aid
honors a subsequently installed IRQ policy. The interrupt owner reinstalls
its masks after restart when the application owns them.
