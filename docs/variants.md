# Device coverage

The core and native adapter accept application-declared DP83826I and DP83826E
in BASIC or ENHANCED mode at revision 1. They use the same register map and
procedures. The operating temperature range and electrical limits depend on
the ordering grade. Both parts retain the procedure gates in the primary
ledger, and physical qualification is pending for each grade.
[Shared silicon evidence](https://github.com/janhavelka/DP8382x/blob/fdf78f97948c3e97c116de21b2c7e84c44b68810/docs/reports/implementation/56-e-support.md#shared-silicon-record)
· [Initialization](initialization.md)

The DP83826I ledger and behavior contract define exact-part diagnostic masks,
procedures and source gates. Cable distance and SNR calibration need their own
evidence. BASIC and ENHANCED model IDs identify the operating mode. The board
declares the I/E suffix. Any additional revision requires explicit acceptance
and its own evidence for PHYSTS forced-mode interpretation and software HARD
reset strap resampling. [Register ledger](registers/dp83826i.json) · [Device behavior](device-behavior.md)

## Software admission

| Board-declared part | Accepted revision | Portable interface and medium | Specification |
| --- | --- | --- | --- |
| DP83826I, DP83826E | 1 | MII or RMII, copper | [SNLS647I, Aug 2025](reference/source/TI-DP83826I-E-SNLS647I.pdf) |
| DP83826AI, DP83826AE | 4 | MII or RMII, copper | [SNLS783A, Oct 2025](reference/source/TI-DP83826AI-AE-SNLS783A.pdf) |
| DP83825I | 0 | RMII copper. Declare the 25 MHz leader or 50 MHz follower. | [SNLS638C, Apr 2026](reference/source/TI-DP83825I-SNLS638C.pdf) |
| DP83822I, DP83822H | 0 | MII, RMII or RGMII, copper | [SNLS505H, Jul 2026](reference/source/TI-DP83822-SNLS505H.pdf) |
| DP83822IF, DP83822HF | 0 | MII, RMII or RGMII on copper. Forced 100BASE-FX half/full on MII or RMII. | [SNLS505H, Jul 2026](reference/source/TI-DP83822-SNLS505H.pdf) |

The native adapter accepts MII and RMII on ESP32-P4 and ESP32-S31 with
[ESP-IDF v6.1.1 at `051e4c4e`](packaging.md#copying-the-native-component).
S31 support covers RMII firmware links for DP83826E, DP83826I, DP83825I,
DP83822I and DP83822IF (FX). S31 MII has no linked or tested image.
Physical qualification has not started on either target.
The [P4X and S31 profiles](board-profiles.md) specify DP83826IRHBR. AI is rated −40 to +85 °C,
and AE −40 to +105 °C. Each grade needs its own physical qualification.
The feature matrix records the available procedures, source gates and physical
cases. The development checkout includes the original TI PDFs.
[Feature coverage](feature-coverage.md) · [Qualification status](qualification.md)

The DP8382x name follows the family grouping in TI's compliance guide. The
table above defines the library's supported device profiles.
[TI compliance and debug guide](reference/source/TI-DP8382x-Compliance-SNLA266B.pdf)

For DP83826I/E, both operating modes admit MII and RMII. Match the interface
strap to the assembled wiring before board admission. [Identity policy](identity.md)

## DP83822 declaration and medium

All four grades share the documented ID words `2000 A240`. The board supplies
the ordering part, interface, medium and clock wiring. The observed
operating mode stays UNKNOWN. Each grade has a 32-pin RHB VQFN package.

`decodeDp83822Straps` interprets an existing SOR1/SOR2 capture for any
of the four grades. For example, `0FC3 0000` selects address 1, copper MII,
Auto-MDIX and all four advertised 10/100 abilities. The board supplies the
LED_1 strap mode. Read CR2[14] separately to establish the current medium.
[Decoder contract](api-contracts.md#identity-capabilities-and-link-intent)

| Part | Ambient range | Copper MAC interface | 100BASE-FX |
| --- | --- | --- | --- |
| DP83822I | −40 to +85 °C | MII, RMII, RGMII | Unavailable |
| DP83822H | −40 to +125 °C | MII, RMII, RGMII | Unavailable |
| DP83822IF | −40 to +85 °C | MII, RMII, RGMII | Forced 100, half/full duplex over MII or RMII |
| DP83822HF | −40 to +125 °C | MII, RMII, RGMII | Forced 100, half/full duplex over MII or RMII |

For each grade, the portable copper driver supports MII TX clock phase,
RMII leader and follower settings, and independent fixed RX and TX shifts
on RGMII. Both native targets reject RGMII. Board wiring determines
which transitions and GPIO clock outputs the application can admit.
[Interface and clock controls](interface-clock.md#dp83822-boot-interface)

The IF/HF straps can encode FX and RGMII together. That combination remains
outside the admitted optical profiles pending exact-part evidence. Each copper declaration has executing
startup, link and configuration tests on all three interfaces. Physical
qualification is pending for every grade and medium. See the [procedure
matrix](feature-coverage.md#dp83822-procedures) and [source decisions](registers/dp83822.json).

## Identifiers appearing in software

TI's Linux source contains DP83825S, DP83825CM and DP83825CS identifiers. Official
product, GPN and datasheet-symlink checks for those names returned HTTP 404 during
this review. No current public standalone datasheet was located. Treat those
names as source-code references until their exact silicon documentation and
supported ordering codes are established.

Similarly, Linux's DP83826C/DP83826NC labels must not be mapped directly to TI
orderable suffixes. Resolve their operating-mode/compatibility meaning from the
exact datasheet and observed device ID. See [the pinned source](reference/source-code.md).

## A-generation software scope

Declare `Variant::DP83826AI` or `Variant::DP83826AE` in the binding. Identity,
reset, startup VOD, link configuration and observation, fast link drop, recovery
and interface/clock control use the shared driver. The diagnostic owners
also support A-grade loopback, BIST, TDR, counters, IRQ, wake, power, EEE,
LPI and electrical controls. Reversible deep power and the COUNT100 pattern
remain gated at 0428. Pin 31 retains the figure/table conflict, and the raw
MSE sample has no qualified conversion. Each grade needs its own fixture
record. [Exact-part coverage](feature-coverage.md#dp83826ai-and-dp83826ae)

For either A declaration, the accepted BASIC identity is `2000 A114` and
ENHANCED is `2000 A134`. Only revision 4 has an accepted A source record.
The application supplies the suffix. The register comparison identifies each
field by its original semantic ID and A table, including reserved bits, strap
defaults and OTP-loaded values. Core/link, FLD, clock, diagnostic and optional
control tests apply separately to AI and AE. [Register comparison](registers/dp83826a.json)
· [Procedure comparison](registers/dp83826a-procedures.json)

The [family source catalogue](reference/library-family.md) adds the 2026-10-26
numeric comparison. DP83825I identity remains a specific conflict: SNLS638C
table 7-6 gives `0x2000A140`, while the pinned TI Linux driver labels
`0x2000A150` as I and `0x2000A140` as S. The driver follows the exact datasheet's documented
admission policy. The tests retain this discrepancy. Qualify actual observed
identity separately; accepting an alternate ID needs exact-part/revision evidence.

Use these source anchors when establishing support:

- Original DP83826 and A-generation use model values 0x11 BASIC / 0x13 ENHANCED.
  Their documented revision defaults differ (1 / 4); these are not a future-proof
  revision acceptance policy or an I/E suffix detector. See SNLS647I table 8-22
  and SNLS783A table 8-23.
- SNLS783A 8.3.13 repeats the 10BASE-Te `0x030E=0x4A40` setting. Share proved
  common behavior and qualify reset/order differences rather than duplicating it.
- DP83826, A-generation and DP83825I prohibit local ANAR remote-fault bit 13
  despite its R/W label (SNLS647I table 8-23, SNLS783A table 8-24, SNLS638C table
  7-7). Partner/status observation is separate; other parts require exact evidence.
- DP83822 IF/HF fiber parts are identified in SNLS505H section 4; MII/RMII
  operation is described in 7.4.1.1/7.4.1.2. FX+RGMII is not explicitly stated;
  there is no documented exclusion and table 7-10 RX_ER mode 3 can encode it,
  but physical evidence is NOT RUN. 100BASE-FX has no autonegotiation (7.4.6).
  RGMII shifts are fixed 3.5 ns with opposite RX/TX enable polarities
  (table 8-23), not a programmable tap range.
- SDAA067A sections 2 and 3.2 disagree on whether an A-generation register
  setting can substitute for Strap11 in EMC guidance. Keep that specific source
  conflict open and separate software FLD control from measured EMC qualification.

The family comparison covers the original identity and device tables and the
rollover guide. Use the exact specification and evidence for each ordering
grade. [Family source comparison](reference/library-family.md)

| Exact declared parts | Required independent evidence |
| --- | --- |
| DP83826I, DP83826E | SNLS647I shared software records and procedures. Qualify each grade's temperature range and temperature-dependent electrical limits. Shared ID words leave the suffix to the board declaration. |
| DP83826AI, DP83826AE | SNLS783A and SDAA067A defaults, revision acceptance, Strap11/FLD/EMC conflict, diagnostics and optional controls. |
| DP83825I | SNLS638C RMII-only topology, identity discrepancy, package and straps, and power, wake and EEE differences. SNLA328 applies to this part. |
| DP83822I, DP83822H, DP83822IF, DP83822HF | SNLS505H grade-specific media and temperature, fiber and negotiation, interfaces and fixed shifts, reset, diagnostics, electrical and WoL access. |

Record shared facts once with explicit differences. Use the board declaration
for ordering suffixes that share model IDs and revision defaults.
Undocumented Linux suffixes remain reference-only.

For each additional device, document its identity/mode behavior, register map,
reset defaults, available interfaces, feature differences and initialization
requirements. Add tests for the actual differences and record hardware evidence
separately. Unsupported feature calls should fail explicitly.

No dedicated silicon-errata PDF was found among the reviewed TI product
documentation. This is a bounded search result, not a statement that no errata
or silicon issues exist. Recheck product documentation and TI support information
when implementing and before hardware qualification.

The four DP83822 grades share the copper TDR, ALCD, MSE, tuning and test
procedures. IF and HF additionally admit reverse loopback in a verified 100FX
profile. Optical RGMII, cable calibration and analog measurements remain open.
[DP83822 diagnostics](feature-coverage.md#dp83822-diagnostic-procedures)

All four revision-0 DP83822 declarations share the typed sleep, IEEE power, wake-pattern and pin controls. Copper admits negotiated EEE and MAC-driven TX_ER. MII admits SFD routing with a board-approved 120 ns IPG. IF/HF also admit wake on supported FX interfaces. The board declares the suffix and wiring independently of the identical device IDs. Deep-power recovery, FX/RGMII applicability and physical timing remain open. [Procedure matrix](feature-coverage.md#dp83822-procedures)
