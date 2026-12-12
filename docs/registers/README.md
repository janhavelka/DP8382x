# DP8382x research ledgers

## DP83822I, H, IF and HF

One family map covers all 142 register headings in SNLS505H. Each field carries
the printed bit limits, name, access and reset, a technical interpretation and
its procedure owner. A register's `ordinaryWriteMask` covers settings under
the named owner and prerequisites. `neutralZeroMask` identifies bits that
must receive zero during unrelated updates, including the BICSR1 capture
overlay. `collector` applies to the whole read transaction. Original-table
blanks and the two unlisted ranges remain explicit. [Family ledger](dp83822.json)

Use `parts` for declared grade and media, `procedures` for implementation
prompts and their test cases, and `gates` for competing source statements and
the evidence needed to resolve them. `recipes` records scoped whole-word
writes. Each cable-break step belongs to the same ordered procedure, including
the optional EEE step. `reads` records the separately published MSE observation.
The standard-library checker runs through `python tools/verify_ledger.py`.
The Python tests also compare the ledger against original PDF cells when
PyMuPDF is available. [Research report](https://github.com/janhavelka/DP8382x/blob/fdf78f97948c3e97c116de21b2c7e84c44b68810/docs/reports/implementation/62-p22-source-subtypes.md)

For a wake interrupt-source update, compose RXFS from the owned selector.
Keep the complete low byte zero, including reserved event lanes [4:2].
For packet matching, `wol.wireExamples` gives the packet octets and the
corresponding register words. The MAC labels printed in tables 8-89 through
8-91 count from the opposite end to TI's leftmost-first example. The password
and pattern tables have their own byte numbering. [TI wake examples](../reference/source/TI-Wake-on-LAN-SNLA261A.pdf)

Each SNLA383 step has an `optional` flag. Only the EEE-disable step may be
omitted from that profile. The separate SFD write at 0456 selects a 120 ns
minimum IPG and requires MII. The timing rows distinguish interface, reference
edges and measurement conditions for 100BASE-TX transmit and receive latency.

## AI/AE comparison

Start with the [A field map](dp83826a.json) and [A procedures](dp83826a-procedures.json)
for either A ordering grade. An `originalField` links to its legal values,
neutral write, validity and read effects in the original ledger. The A record
supplies its mask, exact TI access notation, printed reset and any replacement
semantics. `reservedRows` includes TI rows labelled R/W. Preserve those bits
on ordinary updates. Compare observed defaults only under `resetKnownMask`.
`modeDefault` and each field's reset notes identify cases that also require
mode, strap or OTP observations.

Procedure IDs join to the original prerequisites, waits, partial effects and
restoration. Use the A record's replacements for changed steps, masks and
values. Each `owner` is the implementation prompt (58 or 59). The
`eeeRecipe` array records both the printed tuple and the selected wire action
for each write. Position counts from one, including repeated writes. An
original-only action has no A recipe position. `fldStraps` records the
published strap combinations and the corresponding CR3 mechanism bits.
`timeoutPlan` selects the A interface or pin-routing budget. Count the
selected register transactions, prerequisite reads and source-owner work.
RMII selection at 0302 and pin 30 clock routing at 0303 need separate
transactions. The worked example records frame and callback counts for
both application and read-only verification. `readBatches` lists the
ordered C22 link reads in hex. `startupSelections` indexes the initial MAC
interface by the named strap pair in binary order (00, 01, 10, 11).
Research progress and executing support are tracked separately.
[Variant status](../variants.md).

## Original I/E schema (version 1)

[dp83826i.json](dp83826i.json) is the authoritative research ledger for exact
DP83826I / SNLS647I. It is deliberately a small part-specific JSON document,
not a register-code generator. The older reference catalogues are source inputs.
Prompts 3–5 complete all primary-part source dispositions, including unresolved gates.
No record claims an implemented driver merely because its research is complete.

Run `python tools/verify_ledger.py` and
`python -m unittest discover -s test -p "test_*.py" -v` from the repository root.
The checker uses only the Python standard library. Its structural and coverage
checks do not prove silicon numbers; independent literal oracles live in
[register vectors](../register-vectors.md) and the executing test suite.

## Common representation

All numeric bit values, masks and addresses are uppercase hexadecimal strings
with a `0x` prefix; widths, stage numbers, page numbers and schemaVersion are JSON
integers. Booleans are not integers. Semantic `id` values are globally unique,
including field IDs. References use these IDs rather than display names. Empty
arrays mean none; `null` means unknown, never zero. Text must explain unknowns.
Every register, field and procedure has nonempty `sources`: objects containing
`source` (a key in root sources) and `location` (section/table/page).

The root contains `schemaVersion` (1), `variant` (DP83826I), `specification`
(SNLS647I), `sources`, `identity`, `timings`, `registers`, `procedures`, `features`
and `gates`, plus `printedAddresses`, `pauseResolution` and `writeActions`. Source entries have `id`, `path`, `revision`, `authority` and
`license`; local paths are repository-relative and must exist. The archived
payload hashes remain in the original provenance manifest.

## Registers and fields

Each register has `id`, `name`, `modes` (BASIC and/or ENHANCED), `space` (C22 or
MMD), `devad` (null for C22), `address`, `width` (16), `aliases`, `resetValue`,
`resetKnownMask`, `resetNotes`, `reservedMask`, `access`, `readEffects`, `sources`,
`researchStage` (3, 4 or 5), `status` (COMPLETE, RECIPE or PENDING), `fields` and `gates`.
`aliases` contains complete `{space, devad, address}` alternative access tuples.
C22 addresses are 0..31; MMD offsets are 0..65535 and DEVAD is 0..31.
REGCR/ADDAR never have indirect aliases. Duplicate primary or alias tuples are
invalid, even when names differ. Standard registers other than these two have
explicit DEVAD-31 aliases; there is no inferred bank-wide write permission.
No aliases for an MMD-primary record are currently established. They must remain
empty until an explicit source-backed allowance is added with its tests; an alias
cannot bypass hole, direct-only selector or unresolved printed-address restrictions.

`resetValue` contains only known one bits, and must be a subset of
`resetKnownMask`. It is a partial value, not a value to write. A known zero bit
has its mask set and value clear. Defaults absent from the specification stay out
of the known mask. Documented dynamic reset values describe the reset instant,
not persistent readback; strap/mode dependencies and contradictory printed defaults
are stated in resetNotes and gates. PENDING is no longer accepted in the completed
primary inventory. An all-reserved completed register has
reservedMask 0xFFFF and no fields: it has no ordinary writable bits.

RECIPE means the exact procedure-only write is researched but field/reset meanings
are not documented. It keeps resetValue/resetKnownMask/reservedMask
null and fields empty. Eighteen loopback, TDR, EEE and shared power/compliance offsets
use this status. Known prose bits are exact actions, not invented field partitions.
Its source-backed action does not permit arbitrary reads,
writes, saved-word restoration or a claimed reset value.

Completed registers partition all 16 bits between reservedMask and disjoint
fields. Each field has `id`, `name`, `mask`, `access`, `legal`, `prohibited`,
`neutral`, `readEffects`, `validity`, `sources` and `owner`. Legal/prohibited
arrays hold **unshifted** encodings. `legal: "range"` means all encodings fitting
the contiguous field except prohibited values; reserved encodings are prohibited.
`neutral` is the unshifted write-command-neutral value or null for ordinary
state/read-only fields. Access vocabulary is R, RH, RC, RCH, RW, RHW, W1S,
W0C, W1C. W1S/W1C neutral is zero; W0C neutral is all field bits one. Mixed
register writes must compose field semantics, not echo an arbitrary read value.
The CDCR start field retains its published RW access while requiring neutral zero:
its description explicitly defines a self-clearing trigger, not persistent state.
Owner is a feature ID. Research for a non-core shared field may remain in its
feature's assigned stage even when the numeric field partition is complete.

## Procedures, features and gates

A procedure has `id`, `feature`, `modes`, `sources`, `ownedMasks` (objects with
`register` and `mask`), `prerequisites`, `steps`, `waits`, `timeout`,
`partialEffects`, `cleanup`, `restoration`, `gates`, and `owner`, with optional
`writeActions` IDs for the exact exceptional writes below. These text/list
contracts are required and nonempty except waits/gates/ownedMasks may be empty
when no such action exists. `steps` is an ordered nonempty list of instructions.
Owned masks must fit documented non-reserved writable fields and the owning
feature's register coverage. There is no read-only ownership exception. Read-only observation
procedures use no owned masks. Exact recipe exceptions must be documented rather
than legalized by a broad mask. Owner is an object with `api`, `cli`, `test` and
`implementationStage`; these are planned responsibilities, not frozen signatures.

A feature has `id`, `name`, `researchStage`, `implementationStages`, `registers`,
`procedures`, `owner`, `scope` (SOFTWARE, HARDWARE_ONLY, OUTSIDE_PHY or ABSENT),
`evidence`, `gates` and `notes`. `evidence` has separate `documented`,
`implemented`, `hostTested`, `sdkBuilt`, `hardwareQualified` values, each one of
COMPLETE, PARTIAL, PENDING, NOT_RUN or NOT_APPLICABLE. Host-tested means driver
behavior, not successful ledger validation. Feature register/procedure links and
field owners must resolve. Every register has a feature owner and every feature
has API/CLI/test ownership (hardware-only/outside features explain applicability).
Every software feature has a procedure and a primary implementation owner in
prompts 11–36. Straps, outside-PHY work and absent capabilities have fixed explicit
scopes; board wiring cannot reclassify programmable controls as hardware-only.
Later SDK/CLI/fixture stages are integration/test owners, not replacements for
the primary software owner.

`writeActions` entries have `id`, `register`, `mask`, `value`, `neutral`, `effect`,
`prerequisites`, `sources`, `gates` and `feature`. Values are positioned register
bits, unlike unshifted field encodings. The checker accepts only 28 audited
action tuples: BICSR1 capture, digital loopback, EEE/LPI, DPD entry and compliance.
BICSR1's read counter remains read-only; its write command
overlaps that read view without creating overlapping field partitions. Its zero
neutral protects ordinary IPG writes. Whole-word recipe actions have null neutral
because there is no documented general command field. Every action must be used
by its exact owning procedure, which must retain the action's evidence gates.
Even another procedure of the same feature cannot borrow an exceptional action.
Unknown actions, changed values/masks/owners and invented writable aliases fail.

A gate has `id`, `conflict`, `decision`, `nextEvidence`, `ownerStage` and `sources`.
Gates name unresolved behavior; they are not claims of unsupported hardware.
Identity records and timing records carry independent source citations and
explicit policy/qualifier text. Timing values separate silicon MIN/NOM/MAX from
application deadlines; no nominal value becomes a completion bound.

`identity` contains `oui`, `id1`, `ouiLowMask`, `modelMask`, `revisionMask`,
`models` and `combinedIds` keyed by BASIC/ENHANCED, `documentedRevision`,
`policy` and `sources`. Timing entries contain `id`, numeric `value`, `unit`,
`qualifier`, `start`, `end`, `conditions` and `sources`. The number describes the
qualified source interval, not a driver timeout. Timing numbers must be
nonnegative and representable within the finite binary64 range; this is a JSON
tool representation bound, not a silicon timing limit. `pauseResolution` contains
`fields` (ordered local/partner encodings), `phycrRxTx` (row-local, column-partner
matrix), `eligibility` and `sources`.

`printedAddresses` contains `{id, devad, printedAddress, wireAddress, readRoute,
sources, gates, feature, status, controls}` records and explanatory `disposition`.
Status is SOURCE_IMPLIED, retaining the Q1 physical gate. The validator admits only
the five selected printed-to-wire associations and their safe-read/collector routes;
no generic digit-stripping convention or DEVAD 31 alias follows. These are cross-part
inferences, not new exact-part detailed field records. A disputed MSE address stays
in its gate, not an established alias.

`tdrRecipe` records the selected SNLA428 source/location, six named `runs`, ordered
`writeOrder`, eight rows of six `words`, scope/interpretation/cleanup and gates.
The validator checks dimensions, order, source and evidence references; independent
PDF literals in the diagnostic tests check numeric contents. The printed GENCFG
word is a recipe example; composition owns only the separately enumerated mask.

## Coverage and evolution

The validator requires the exact core register set and the complete 79-entry
summary inventory, the feature-only address entries and all 12 core procedures
with their assigned features. Removing a row cannot
make coverage pass. It checks the seeded feature families and their stage owners.
Prompt 4 originally required 37 diagnostic rows (34 detailed and three opaque);
WP3 adds the SNLA428 TDR opaque row. Eight diagnostic feature families and
16 procedures remain required.
Prompt 5 requires the final 39 rows (25 detailed and 14 opaque recipe records),
24 further procedures and complete research for every feature. The final
inventory is 97 records, 283 fields, 52 procedures and five source-implied printed
associations. All 79 detailed entries have complete bit partitions.
Independent tests check each remaining field's semantic identity, mask and exact
access type, plus all 24 remaining procedure ownership maps. Aggregate writable
masks alone cannot detect swapped controls or lost strap-dependent access.
Continue adding independently sourced vectors and negative tests with changes.
Do not fill unknown reset bits with zeros or
turn an EEE inference into a physically verified fact while its gate remains open.
