# Side-effect-aware register access

Under OP-14, running operations, retained results and cleanup obligations
block raw writes. Reset WAIT blocks raw reads and collector calls. DP83822
requires initialization for raw reads and uses typed procedures for changes.
The historical `configurationDirty` latch is independent of the
current `isInitialized` result and is not cleared by verifying mandatory VOD.
See [initialization](initialization.md) for invalidation and restoration.

Explicit destructive acquisition and narrow mixed-register maintenance use
the bounded transport. The [ledger](registers/dp83826i.json) remains
the complete field/access/encoding/reset catalogue. Named addresses and masks in
[CommandTable.h](../include/DP8382x/CommandTable.h) are checked against it; neither
a name nor a readable word authorizes a raw write. Unknown reset bits stay unknown.
The private policy table classifies every ledger address, including reserved,
selector, recipe-only and mandatory-follow-up entries. No register-manager layer
or caller-supplied transaction is exposed.

The application's serialized owner establishes the exact part/address, readiness,
maintenance admission and safe board wiring. IRQ pin setup, WoL configuration and
diagnostic sessions have typed owners in the [feature matrix](feature-coverage.md).
All participants share controller ownership and quarantine. Actual
MDIO timing and silicon behavior remain physically unqualified.

## Safe dumps and explicit acquisition

Ordinary `readClause22`/`readMmd` admit only safe-read policy entries. A safe dump
uses those routes and displays copied `evidenceSnapshot()` for destructive
sources. It never refreshes destructive state implicitly. Selectors, CDCR,
all-reserved entries and procedure-only addresses remain rejected; CDCR's rescal
follow-up makes it unsuitable for an ordinary dump despite having no RC fields.
Stable EEE reads use DEVAD 3 offset 0x0014 and DEVAD 7 offsets 0x003C and
0x003D. DP83825I and DP83822 also permit reading DEVAD 3 offset 0x0000.
EEE status and errors require the collector. The five source-implied DP83826
offsets still need Q1 physical verification.

`acquireEvidence(mask, output, budget)` is an explicit consuming operation. The
mask selects from fifteen common sources, plus `REGISTER_12` on DP83825I.
The header and ledger define the numeric masks and addresses. The collector
reads the selected sources in the order shown below.

| Source | Read effect and interpretation boundary |
| --- | --- |
| PHYSTS | Capture first when requested. Several mirrors clear only when another source is read. Its jabber bit is not cleared by reading PHYSTS. |
| BMSR | Retain latched-low and latched-high evidence; one sample is not a resolved link result. |
| ANER | Page-received clearing follows PHYSTS's description even though ANER is typed RH. |
| FLDS | Destructive fast-link-drop causes; raw masks do not prove current link state. |
| MISR1/2 | Reading consumes event bytes; low bytes are stable enables. MISR2 polarity/WoL stays raw without qualified routing state. |
| FCSCR | Consumed low-byte counter sample; saturation can hide additional events. |
| RECR | Read-clear word. DP83822 counts all 16 bits and saturates at FFFFh. Other parts retain the raw word. |
| RCSR | Raw RC status; reset polarity and rearm meaning remain gated. |
| 10BTSCR | Polarity history clears per description despite its R access label. |
| RXFS | Retains raw filter/WoL history and routing; reserved returned bits are not controls. |
| BISCR | Captures current BIST activity, checker lock, sync-loss indication and normal-power status. |
| BICSR1 | Captures the error byte and IPG. The explicit freeze/clear write has its own BIST owner. |
| EEE_STATUS | DEVAD 3 offset 0x0001. Keep latched LPI history and current indications separate. |
| EEE_ERRORS | DEVAD 3 offset 0x0016. Retain the read-clear error word even if a later acquisition fails. |
| REGISTER_12 | DP83825I C22 000Ch, explicitly requested. Reading consumes upper-byte latches. Its effect on MISR1 history remains open. |

PHYSTS mirrors depend on RECR, 10BTSCR, FCSCR, ANER, MISR and BMSR reads
(SNLS647I table 8-34). Collection orders requested sources accordingly, but does
not add unrequested destructive reads. It is not a simultaneous hardware snapshot.
The complete requested frame count is admitted before I/O, then batches of at
most eight frames share the original deadline and remaining count. Every RXFS
read includes its complete four-frame MMD selection. Any failure stops the call;
there are no retries or selector cleanup writes.

## Partial evidence and cached views

Every valid consumed read prefix is retained when its terminal batch returns,
before the next batch or public return. A later frame, release or deadline failure
does not erase it. The ordinary aggregate output is assigned only on complete
success. On error use the cached snapshot and its per-source validity/staleness;
`lastRequested` identifies the acquisition, not which sources succeeded.

Each source retains the latest exact word, sample count and unions of observed
ones and zeros. The zero union preserves latched-low history. The collector records
coalesced event unions and explicit sample-count overflow. FCSCR contributes
its low byte to `sampledSum`. On DP83822, RECR and the EEE wake-error word
also have full-width sums. Hardware saturation, host overflow and history loss
have separate flags. The
[event/counter guide](event-counters.md) defines the complete typed aggregate,
partial validity, mixed history across resets and bus-silent host-history clear.

Data validity and time validity are separate. A valid supplied frame timestamp is
used; otherwise the conservative post-callback upper bound is used. Invalid timing
metadata or a broken clock prevents a new valid timestamp without discarding a
separately valid word. A failed read with possible consumption, or an untrusted
completed read, sets sticky `historyLost`. A malformed receipt cannot prove that
an unreported destructive read never ran: unreturned requested samples also
record possible loss, while independently valid prefix words survive. A sound
no-effect denial does not invent lost history. Missing data never becomes zero events.

Cached readers perform no MDIO or clock callbacks. Raw semantic writes mark
`configurationDirty` and observations stale, even if the write later fails or
a malformed receipt omits its effect flags;
selector setup alone does not. `invalidateDeviceState` records external/raw
uncertainty without I/O and retains samples. No transport success clears dirty
configuration evidence. [Typed verification](reconciliation.md) can establish
current owned-profile trust; the historical configurationDirty latch remains. Binding
or local end resets local history; the owner copies needed evidence first.

A failed/rejected identity probe now blocks mixed maintenance before any I/O,
including WoL preharvest. Reprobe or explicit rebind is required to clear that
negative evidence; invalidation alone cannot. [Identity admission](identity.md)
describes the retained owner-attested exception before the first probe.

## Mixed-register maintenance

`modifyInterruptEnables` accepts only MISR1/2 low-byte masks. One two-frame owned
read/dependent-write retains the consumed high event byte even if the write fails.
It never echoes status bits. From sampled `A55A`, mask `0024`, replacement `0004`,
the literal write is `005E`; the captured event byte remains `A500`. This updates
enables only; it does not configure interrupt routing or implement IRQ service.

`modifyWakeControl` admits stable RXFCFG1 fields, excluding the undefined bit-mask
flag, reserved bits and direct access to the acknowledgement bit. A pulse-width
change owns the entire coded field. The owner excludes external configuration
writers for the call and quiesces traffic. Four frames compare stable state; an
unchanged unrelated request stops there. Otherwise five frames harvest MISR2 and
RXFS, then a five-frame atomic RMW updates RXFCFG1. Admission requires the worst-case
14-frame allowance. Each batch releases ownership before the next; the actual
read/modify/write remains indivisible. Failed preharvest prevents mutation.

SNLS647I table 8-90 says bit 11 is W0C. Unrelated writes put one there; explicit
acknowledgement puts zero there, including when stable fields are unchanged.
Other stable, undefined and reserved bits are preserved from the RMW read.
For sampled `1181`, neutral output is `1981` and acknowledgement is `1181`.
Changing pulse width with mask `0600`, value `0400` gives neutral `1D81` or
acknowledging `1581`. An event arriving after preharvest can still race an explicit
acknowledgement; this is not lossless hardware event storage. Q3 qualifies polarity
on the exact part; DP83822 write-one examples do not override it.

Pure `cmd::` compositions cover these stable/neutral rules and BMCR's command
suppression. BMCR power-down is supplied from owner intent, never echoed from the
power pin observation. Reset/restart commands remain distinct literal words for
their owning procedures. CDCR's self-clearing R/W trigger, BICSR1's lock-and-clear
action and description-only read effects remain named in the catalogue; they are
not generic W1C behavior. No W1C field is asserted for DP83826I.

Reserved handling is per register: LEDCR forces zero, whereas LEDCFG and CR2
preserve their reserved readback outside owned fields. Their independent poisoned
vectors are `FFFF/00F0/00A0 -> FFAF` and `FFFF/0020/0000 -> FFDF`.
LEDCFG LED1/LED3 masks and LEDCFG2 reserved fields remain protected by the catalogue
and literal tests. Recipe-only writes remain limited to their exact named sequence,
prerequisites and gates; no generic access is granted by their presence in the map.

`lastRequested` describes the latest admitted acquisition. `lastStatus` is the
latest acquisition or admitted mixed-update outcome, not per-sample validity;
a comparison-only WoL exit leaves it unchanged. Consult each sample explicitly.

The persistent HARD quiet floor applies to every frame, including raw
reads, the collector and later operations. A timed call can sample the clock to
reject or expire the floor before MDIO. Cached access remains clock-silent; the
shared owner must also exclude other PHY addresses. See [initialization](initialization.md).

The [typed exchange](negotiation.md) is another consumer of this collector.
It retains ANER events immediately and associates base/next payload validity
separately. Public ANER acquisition is excluded during an owning exchange so it
cannot steal a protocol event. Other admitted raw reads remain serialized.

Loopback PHYSTS prerequisite/relink reads also pass through this collector.
Session writes remain owner-routed: raw access cannot select opaque digital
companions or clear the temporary barrier. See [loopback](loopback.md).

BISCR/BICSR1 now have single-collector raw sources. BICSR1 high-bit samples are
never replayed into writes: capture uses a literal command plus owned IPG.
Public acquisition cannot interleave those sources with an executing BIST
operation; cached evidence remains available. See [BIST](bist.md).

The same collector handles `EEE_STATUS` and `EEE_ERRORS`. Their MMD 3
namespace is distinct from vendor aliases; safe dumps must not consume them.
See [EEE acquisition](eee.md) for current/latched/RC interpretation, retained
partial words, possible history loss and source-implied Q1 qualification.

Typed [WoL procedures](wake-on-lan.md) and admitted raw maintenance share
the RXFCFG1 composer. On DP83826 grades and DP83825I, bit 11 acknowledges
with zero. On [DP83822](wake-on-lan.md#dp83822i-h-if-and-hf), the typed
procedure acknowledges with one. Every control write harvests RXFS/MISR2 first. Raw changes withdraw
typed trust. An unchanged raw maintenance request skips the write unless it
explicitly acknowledges an event. Bit 6 does not authorize pattern matching.

[Pin profiles](led-gpio.md) reuse the stable-field transaction path and exclude
reserved LEDCFG2 fields and PHYCR[5]. Raw/external mutations withdraw pin proof;
ordinary pin reads are non-destructive and do not imply new event acquisition.
The single collector's BMSR read clears LINK_LOST indication. BICSR1's documented
capture/clear command affects the PRBS_ERROR indication; an ordinary BICSR1 read
is not that command. No LED-owned destructive reader is introduced.


[Interface updates](interface-clock.md) route both RCSR RMW reads and
masked readback through the single collector. RC[3:2] are retained before a later
error and written as zero, while reserved bit 6 remains preserved. A timeout after
a possibly consuming read records history loss. Raw samples never become decoded
FIFO faults merely because the printed polarity or fake seems convenient.
