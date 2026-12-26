# Scope and architecture

The framework-independent C++17 core serves portable applications and the
native ESP-IDF adapter for ESP32-P4 and ESP32-S31. S31 support covers
the RMII examples and link fixtures. Physical operation is unmeasured.
The [variant guide](variants.md) lists the admitted board declarations, interfaces and media. The
[feature matrix](feature-coverage.md) describes the procedures implemented for
each part and their evidence limits.

Initialization uses the shared operation slot and phase switch.
[Initialization](initialization.md) documents reset choices, retained
operation evidence and separately admitted restoration.

A private part table binds the application declaration to its register map,
reviewed model and revision set, interface mask and forced crossover policy.
I and E use one transaction owner, register policy and initialization sequence.
The shared model words preserve the board declaration. [Identity](identity.md)

The A-generation profiles require revision 4 and preserve the declaration
through reset, strap capture and restored configuration. On AI and AE,
FLD configuration owns CR3 mask `040F`, while the collector owns the
consuming FLDS read. Clock, IRQ and wake procedures that need a pin share its
board-assigned mux owner. The 27-write EEE sequence includes a write after
the AN restart, so a failure there must retain evidence of the restart.
[A field map](registers/dp83826a.json) and [procedure contracts](registers/dp83826a-procedures.json).

Read [API contracts](api-contracts.md) for transport, values and OP-1 through OP-17,
[ownership decisions](design-decisions.md) for native execution/lifecycle, and the
[ledger](registers/dp83826i.json) for silicon access/evidence. Those documents own
the rules; this guide does not duplicate operation declarations or state tables.

## Layer responsibilities

For the DP83822 portable identity probe, observed ID and board declaration
are separate inputs. Its exact-part procedures cover copper and admitted IF/HF
optical profiles, interface and clock settings, diagnostics, power, wake and pins.
The RMII transition, SFD sequence and copper cable-break profile touch
multiple owners' settings. Each procedure must check those owners before
mutation and retain restoration obligations after partial effects. The SDK
adapter checks its MAC independently of generic PHY interface capability.
[Procedure assignments and test cases](registers/dp83822.json)

| Layer | Responsibility |
| --- | --- |
| Portable core | Identity, source-backed access, chip procedures, desired/observed/trust, operations and one destructive-evidence collector |
| Native PHY adapter | Owned esp_eth_phy_t wrapper, same core, SDK cache reconciliation and retained publication/lifecycle record |
| ESP-IDF MAC/framework | DMA, Ethernet frame I/O, public framework integration and actual MDIO frame transport |
| Application/board | Pins, PHY address, interface, clocks, reset, supplies and power delivery. Set up the controller and its locks, supply monotonic time and schedule finite operations and recovery. |
| Network/EtherCAT stack | Protocol behavior for ordinary Ethernet networking and EtherCAT, application readiness, master cycle scheduling and servo timing |

The [native owner](esp-idf.md) implements factory/install, explicit board readiness,
typed AN/forced configuration, all reset choices under shared logical silence,
public SDK reconciliation, owner-routed raw/collector access, separate MAC/PHY flow
policy, terminal framework restart, link notifications and bounded stop/fencing. Real-driver host and RMII link tests
cover their own layers. RX task lifetime still prevents reusable destruction of
installed resources; terminal retirement retains them through system restart.
Transient live-query misses use a validated count limit and recover on later
evidence; reset detected by the live read, FAILED_CLOSED board readiness and
controller quarantine require owner stop. Gate-denied polls do not advance the
miss count or bound stale UP in wall time. Event repair debt cannot withhold
the native hardware-stop attempt. Core result delivery remains a separate
obligation, including after a forbidden raw uninstall closes normal admission.

The first board advertises 100 Mbit/s full duplex, but the reusable driver supports
all source-qualified 10/100 modes. Configured policy, resolved link and application
readiness are separate. The [link guide](link-observation.md#meaning-and-validity)
specifies forced mode evidence per part and the raw optical observations.

The core uses fixed storage and borrowed callbacks. Native `Phy::create`
allocates the SDK-facing owner with nonthrowing allocation, creates its
FreeRTOS gate and creates an ESP timer for stop fencing. These lifetimes
belong to the native adapter. See the [native owner guide](esp-idf.md).
The transport serializes each complete indirect or RMW batch across controller users.
The application also serializes all instance calls, even snapshots. Release the
controller lock before hardware waits, SDK callbacks, notifications or output.
Shared controller quarantine and SMI silence are application-owned admission,
distinct from passive transport health and from an operation's cleanup barrier.
The native shared admission enum prevents board preparation and initialization
from replacing each other's reservation. MAC installation has its own logical
silence reservation across reset and CSR-clock setup, with no mutex across waits.
A pre-GPIO failure with known timing and controller release restores prior
admission while preserving the shared POR floor. Partial/unknown board effects
stay closed independently of the adapter lifetime. Applications invalidate
every peer affected by shared RESET_N through its owner. Explicit address discovery uses the core's
raw two-ID batch audit and counters without accepting or retargeting a device.

The collector retains every validated consumed sample and possible history loss;
ordinary aggregates publish only complete observations. Safe raw dumps exclude
destructive addresses and show cached evidence. Explicit acquisition and narrow
mixed-register maintenance, link acquisition, IRQ and diagnostics share the
collector. Unknown register semantics remain named source gates.

Identity acquisition runs one exact-address two-read batch. Partial or rejected raw
words remain diagnostic evidence; only fresh accepted identity supplies
foundational capabilities. Mode changes invalidate older observations. See
[identity admission](identity.md); no factory, scan or suffix inference is used.

## Operations and native integration

One core operation slot holds IDLE, RUNNING or RESULT_PENDING. Starts copy input
without I/O; polls execute at most one admitted batch. A short frame slice defers
work; aggregate deadline/frames and a stall counter keep work finite. Failure or
cancellation freezes its result. cleanupOwed admits only defined restoration and
observation routes; later restoration receives a separate token, result and budget.
takeResult can deliver evidence while the barrier remains. abandonCleanup requires
application-established external disposition and never claims restoration.

The native target is unmodified ESP-IDF v6.1.1 at
`051e4c4eb20346e043cdd47bc388fde75ff8af63`. Use an owned esp_eth_phy_t wrapper
without the generic IEEE base. Board reset/readiness precedes install, install
callbacks are local, and typed core initialization follows MAC setup. SDK-called
mutators complete one no-wait terminal batch or reject in favor of the typed route.
Raw mediator hooks always reject; approved owner traffic calls actual MAC frames.

The native public lifecycle route fences timer callbacks before final DOWN/MAC
stop, coordinates STOP delivery/glue and RX ownership, and retains resources on
unresolved failure until reboot. The SDK's remaining RX handoff race and hidden
HAL flush errors are documented limits. Source review, executing pinned-driver
host tests, P4 and S31 link builds and physical concurrency evidence remain separate.

## Source, feature and verification coverage

The [feature matrix](feature-coverage.md) owns one row per ledger feature/procedure,
including exact-part support, CLI route, host test and physical case. The ledger
owns per-field encodings/access effects and exact procedure-only actions. Add
later variants only with their individual register/procedure and qualification
evidence; family names never grant compatibility.

Examples own board resources and actual SDK links. The [shared CLI](cli.md)
routes identity, configuration, register, link, event, lifecycle and feature
commands through the application owner. Diagnostic and control commands share
the typed core procedures and preserve separate stimulus and restoration results.
The application attests wiring and fixture prerequisites. Typed profile apply uses the existing core
operation and native public SDK reconciliation. Discovery, dumps and stress
advance one complete transaction per tick. Watch copies cached link. The CLI holds a complete
terminal record when the console queue fills. The host fixture runs this
processor and the core on simulated MDIO. Python fixture, offline and passive
serial sessions use the same decoder, correlation and case classifier. One
serial owner admits bounded I/O on an explicitly qualified running console.
Each run produces a raw transcript and an atomically finalized JSON record
with verdict, case results,
fixture/identity, cleanup, hash/length and truncation. Zero/skipped-only or failed
restoration evidence cannot be PASS. Physical fixture actions need separate scope.

Ordinary consumers use committed generated version metadata and build without
Git/Python/Doxygen or sibling paths. Keep vendor archives outside firmware and
packages. The [contributor workflow](../CONTRIBUTING.md) covers verification.
The [qualification record](qualification.md) tracks open dependencies.

## Core feature responsibilities

`src/DP8382xConfiguration.cpp` owns validated negotiated profile composition,
stable verification and finite Clause 28 page service. The existing driver still
owns one token/result slot, aggregate admission, transport accounting and the
single destructive collector. Negotiated and forced profiles share the profile
phases and initialization replay. The native adapter owns SDK publication and
the application owns flow-control policy. [Negotiation](negotiation.md) ·
[Forced profiles](forced-settings.md)

`src/DP8382xLink.cpp` owns the two-batch copper link check, the single-batch
FX indication read and retained change evidence. It reuses the same transport, collector and invalidation
hooks; cached access has no callbacks. [Link observation](link-observation.md)
keeps current link, consumed history, mode/pause validity and application age
policy distinct. There is no core notification scheduler or second collector.

The collector in `DP8382x.cpp` uses `collectEvents` to publish
one six-source aggregate, while per-source evidence survives partial failure.
`DP8382xEvidence.h` is a private arithmetic helper used by the collector and
independent limit tests; it owns no transport or storage. Explicit host-history
discard is bus-silent. [Event/counter semantics](event-counters.md) separate
current words, coalesced history, FCS lower bounds and source-gated raw RECR/RCSR.

The driver projects [passive health](health.md) at the terminal callback
boundary. Managed initialization/configuration/link batches count once each;
raw/probe/collector traffic only contributes transport totals. Cached state is
derived from initialization and the failure streak, with no admission latch or
automatic recovery. A private arithmetic helper owns saturating accumulation
and retained timestamps only; it adds no transport or state-machine owner.

The [verification operation](reconciliation.md) uses the same slot. Identity
and mandatory-state acquisition feed the mode-specific configuration
comparisons. Shared slot setup preserves prior obligations; verification cannot
clear them. Explicit restoration uses the same initialization/replay path.

`DP8382xDiagnostics.cpp` owns [loopback sessions](loopback.md) and [BIST](bist.md)
through the same operation slot and transport. BIST also retains BISCR and BICSR1
through the collector.
Temporary profile targeting reuses configuration without replacing desired intent;
stop/HARD reuse initialization and one saved-field verification tail.

`DP8382xCable.cpp` owns manual cable capture, typed raw controls and result
interpretation. Six bounded result rows preserve nondestructive per-word evidence.
Autorun reuses the manual result reads. Shared initialization restores owned
autorun policy after saved diagnostic settings. [Cable diagnostics](cable.md)

## Interrupt ownership

`src/DP8382xInterrupts.cpp` adds policy/test phases to the existing operation slot
and one finite deferred service pass. All destructive reads still enter
`_retainEvidence`, including selector attribution and pending half-full counter
requests. No second IRQ collector, event queue, scheduler or generic manager is
introduced. The shared initialization tail replays explicitly owned IRQ policy
after diagnostic/autorun restoration. The [interrupt guide](interrupts.md) defines
pin conflicts that the LED/GPIO owner must preserve.

`DP8382xPower.cpp` owns [power policy and observations](power.md) through the
same slot, transport and collector. One software power intent is shared
by every BMCR writer; live pre-reset PLL preparation and final power replay
extend initialization. There is no second power engine, scheduler or clock owner.

`DP8382xEee.cpp` owns [EEE](eee.md). Its exact recipe is a once-only
prefix to shared initialization; it never re-enters reset from a replay tail.
The existing collector gains DEVAD-qualified EEE history, with no second event
owner. Ordinary profile/VERIFY tails compare EEE stable controls without reset.


Forced TX LPI extends the existing EEE source with two direct bounded calls.
It uses the shared transaction executor and OP-9 temporary barrier while leaving
the operation slot idle during application dwell; see [LPI ownership](lpi.md).
No additional job engine, collector or MAC scheduling responsibility is added.


[Wake-on-LAN](wake-on-lan.md) uses a cohesive source module within the same
operation-kind/phase dispatch and collector. Its route/control restoration runs
before IRQ attribution and final power policy. There is no second event owner or
wake scheduler; physical MAC/application wake belongs to the application.


[LED/GPIO profiles](led-gpio.md) use `DP8382xPins.cpp`: one fixed row/phase pass
serves bounded direct configuration and the existing restoration operation.
It prepares source/value, clock/mux and final force enable, preserving unowned
fields. Pin dependencies precede WoL/IRQ replay and final power completion.
There is no pin registry, independent collector, scheduler or per-pin object.


`DP8382xInterface.cpp` owns one interface, clock and compatibility
pass. The direct call and existing cooperative restoration share its rows; no
new operation engine or bus owner exists. It runs before pin/source/power replay
and uses the existing collector for RCSR. Repeater coordination is two explicit
application calls with independent results, not a core device registry.

The quality owner runs one quality, TX and link-loss pass in the existing operation
slot. It shares controller transactions, destructive collector and initialization/
verification tails; no scheduler or second diagnostic reader is introduced.
See [quality controls](quality.md) for independent raw MSE and profile evidence.

The core keeps persistent analog sequencing in `DP8382xAnalog.cpp` and finite
electrical sessions in `DP8382xElectrical.cpp`. Both extend the existing slot,
collector and shared reset/configuration/replay paths. No controller lock spans
a wait; no independent job framework or raw reserved-write route is introduced.

The [native guide](esp-idf.md) defines entry, notification and timing contracts.
Acquired core link snapshots remain independent of accepted SDK field publication;
terminal receipts prevent callback gate contention from losing effects or stranding
admission. No base polling or second chip procedure is introduced. Finite native
wall time requires the explicit workload qualification described by native_wall_time;
installed reusable destruction remains gated separately by native_rx_quiescence.
