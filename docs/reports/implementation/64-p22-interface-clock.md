# Prompt 64 — DP83822 interface and clock control

## Phase (a) assessment

At phase (a) entry, prompt 64 was **IN PROGRESS**. The two assigned procedures are
`mac-interface` and `clock-phase` for revision-0 DP83822I, H, IF and HF.
On 2026-11-28 the wrapper verified the prompt 63 completion commit
`8d01295baa3be81241c4dce824d477724c935ebc` on both `main` and
`origin/main`. Entry had a clean worktree and index and zero ahead/behind.
Prompt 62 supplies the exact-part field inventory. Prompt 63 supplies copper
identity, straps, reset, link and destructive-read collection. The existing
interface API supplies bounded configuration, verification and restoration
for the earlier parts. [Numbered prompt](../../prompts/64-p22-interface-clock.md)
· [Exact-part ledger](../../registers/dp83822.json)
· [Prompt 63 verification](63-p22-copper-core.md#phase-d-final-verification)
· [Existing interface contract](../../interface-clock.md)

The lead traced the public contract, transport admission and replay. Two
parallel read-only assessments used the session model for silicon interpretation
and cross-layer admission. Sources included the original TI tables, pinned
drivers and SDK, peer tests, actual CLI and runner. Both assessments finished.
The dispositions below also cover G9-6, G9-13, G9-15 and G9-17.
[Audit dispositions](../../reports/promptset-audit-dispositions.md)

## Current behavior and integration decisions

- `src/PartTable.h` advertises portable MII, RMII and RGMII for the four
  grades. `src/DP8382xInterface.cpp::_validateInterface` gates all DP83822
  configuration. Its existing eight-row pass contains addresses, masks and
  clock choices specific to other parts. Keep their public behavior and
  tests. Supply exact-part settings, observations and pass costs for DP83822.
- In `src/DP8382x.cpp`, `_dp83822BoardStatus` checks accepted identity,
  fresh SOR1/SOR2, LED test modes, address, observed CR2 medium and strapped
  interface/role. Preserve that default contract. A board deliberately
  strapped for one interface and wired to run another needs an explicit
  declaration of its expected boot straps and intended wiring. Test that path
  from bind through startup and HARD recovery. Keep the decoded boot
  interface, requested target and observed RCSR distinct in snapshots and
  runner records. A silent relaxation of the strap check would lose prompt
  63's wrong-board protection.
- Keep the existing direct-call contract for earlier parts. A DP83822 change
  that needs a digital restart needs a bounded operation that can yield while
  the device acts. Extend the interface owner and shared replay steps for
  preflight, apply, restart completion and verification. Release the controller
  before each wait. Reserve the complete applicable path before its first
  consuming read and recheck at submission. For cooperative execution budget
  each complete transaction and the remaining operation. Reuse restart
  command semantics and conservative post-callback timestamps.
- Check both direct and poll dispatch in `_execute`, the shared collector,
  reset invalidation, `_admitProfilePass`, `_addOwnedReplayCost` and the
  `_interfaceTailPending` path. Restoration temporarily clears
  `_initialized` while re-establishing owned state. Check current board
  evidence at that boundary and reserve initialized-only admission for the
  public mutation entry. A changed medium or invalid strap sample must withdraw
  interface trust along with the existing copper evidence.

## Silicon acceptance for phase (b)

The original SNLS505H PDF has SHA-256
`d73d83c018e6dab3f935ea45ca1771bbc34c030b6b24de45fccd1dfa6998a2d3`.
Use the printed field tables for independent test literals. TI RTOS
`94bf4343` in `rtos_drivers/src/dp83822.c` admits all three MAC modes but
its configuration path handles MDIX. TI Linux `97becb13` in
`drivers/net/phy/dp83822.c` updates the two shift bits under a mask. The
combined TI Linux tree at `450af114`, `linux_drivers/dp83822.c`, sets
nonzero bits and can leave an old shift enabled. The comparison motivates the
sixteen prior-to-target tests below. [Original datasheet](../../reference/source/TI-DP83822-SNLS505H.pdf)
· [Pinned source comparisons](../../reference/library-family.md#interface-clock-analog-and-led-facts)

| Area | Source and independent acceptance |
| --- | --- |
| Board, medium and direction | Section 4 and tables 5-1, 7-10 and 7-13. For each grade exercise MII and RGMII with 25 MHz, RMII leader with 25 MHz input and 50 MHz output, and RMII follower with external 50 MHz CMOS. Reject reserved XI/interface rows and conflicting clock drivers. IF/HF FX over MII/RMII is documented in §§7.4.1.1/.2. RX_ER mode 3 can encode FX plus RGMII, but applicability is open. Keep optical operation with prompt 65. |
| RCSR mode and phase | Table 8-23 at 0017. Bit 9 takes precedence over bit 5. Bits 12/11 select fixed 3.5 ns RX/TX delay with opposite polarity. For off/off, on/off, off/on and on/on use 0800, 1800, 0000 and 1000 under mask 1800, from **each** prior combination. Default shift bits 00 mean RX aligned and TX delayed. Bit 10 requires a shared reference for synced TX. Independently exercise RMII TX shift [8], reference [7], recovered FIFO use/bypass [6], revision [4] and elasticity [1:0]. Ordinary default before strap overrides is 0041. |
| RMII elasticity and clocks | Tables 7-3 and 8-23. Codes 0/1/2/3 have tolerance 14/2/6/10 bits and packet limits 16800/2400/7200/12000 bytes at ±50 ppm, halved at ±100 ppm. Test each limit and one byte over. Distinguish FIFO tolerance from start threshold. Check the RX_CLK/XI receive selection and inverted FIFO-bypass polarity. The repeater layouts in §7.4.1.3 are board wiring between two PHYs. |
| Companion controls | Tables 8-1/10/11/17/78. Cover BMCR[10] isolation, CR1[9] enhanced RMII and [1] fast RX_DV, CR2[3:0] conditional MII isolation, idle RX_ER, odd-nibble disable and RMII receive clock, PHYSCR[4] full-duplex COL and GENCFG 0456[3] 120/200 ns minimum IPG. Bit 3 defaults to 1 and sub-200 ns is MII-only. Exercise pre-existing intent and defaults during transition. Compose neutral values for mixed access and preserve prompt 63's CR1/CR2 MDIX and IRQ ownership. |
| GPIO clock routing | Tables 8-81/82 and §7.3.4. Cover GPIO3 on 0462[14:12], GPIO1 on 0462[6:4] and GPIO2 on 0463[6:4], each with its own function field set to 011. Selectors 0/1/2/4/6/7 mean MAC clock, XI, internal 25 MHz, RMII leader 50 MHz, free-running 125 MHz and recovered 125 MHz. Reject 3/5. Test pin/data/LED/WoL reservations, GPIO1 versus FX signal detect on pin 24 (inferred), leader output direction and the recovered-clock partner prerequisite. Preserve unrelated pin fields and reserved bits on ordinary updates. |
| MII TX phase | Table 8-36 at vendor 0042. Use a four-bit code 0–15 and a distinct [4] W1S apply action. Exercise every code, including downward changes and the 2→9 example (+28 ns at 4 ns per count). Preserve the conflict between enable prose [4:0] and the operand row [3:0]. Verify stable fields separately from acceptance of the action. Record uncertainty after a failed action without blind retrigger. Physical phase and trigger ordering need qualification. |
| Pin-only status and timing | §7.4.1.4 table 7-5. Under RX_DV low, nibble 9 denotes 10/full/up and 3 denotes 100/half/up. Exercise the reserved speed codes and RX_DV-high validity rule as MAC-side vectors. The MAC samples pins, so a PHY register poll cannot deliver this status. Account for RX_CLK stretching. §§6.20/.21 give qualified 100BASE-TX latency figures. Only the RGMII timing footnotes add 0457=0410 to CR1=0002. This opaque setting lacks a documented inverse. Keep ordinary interface programming clear of 0457 and record the measurement conditions and open restoration gate. |

### Transition, failure and restoration vectors

1. Reject invalid enum values, wrong declared medium/interface, missing
   maintenance/MAC-stop/reference grants and known pin conflicts before clock
   or MDIO callbacks. Preserve prior desired settings, trust, token and caller
   output. A conflict discoverable only from a live preflight may consume a
   read. Keep its FIFO evidence and make zero target writes.
2. Read live RCSR and 0462 before any mode write. For software RCSR[5] 0→1
   entering RMII, check permission to temporarily drive GPIO3/RX_D3 and
   tri-state GPIO1/LED_1. Upper-field owners must permit [14:12]=4 and
   [10:8]=3. A board needing uninterrupted lower-pin service cannot admit
   that interval. Write the new RCSR, then **literal** vendor 0462=4300,
   then C22 001F=4000. Retain the lower [6:4]/[2:0] values before the
   literal. After restart, restore applicable nonzero, owned or strap-loaded
   fields by mask and verify them (inferred). For example, starting with
   compatible upper fields and lower 0063, the final word should have 4363
   under mask 7777. The literal selects the leader clock even for software
   follower entry. Record this open electrical question and require the board
   to admit the transient. Hold the application's maintenance and mux ownership
   across preflight, restart and restore so another writer cannot take the pins
   between controller transactions. Strapped RMII already active skips the recipe.
3. On live RMII exit ([5] 1→0 or [9] 0→1), restore 0462[10:8] to normal
   data function by masked write, then digital restart. This sequence is
   inferred from table 5-1. Test both edges, upper clock-selector retention,
   unaffected lower fields, already-active/no-edge cases and restored readback.
   Restart retains registers/straps and invalidates live link evidence.
4. Exercise C22 and vendor-31 alias access to RCSR. The indirect read is
   W0D=001F, W0E=0017, W0D=401F, R0E in one controller hold. Include the
   dependent W0E in the same hold for RMW. Every completed RCSR read consumes
   FIFO [3:2] through the one collector, even on later write or release
   failure. Force those bits to zero in the write. Keep 0D and 0E direct
   only (§7.4.2.1). Exercise competing access and interrupted prefixes.
5. Inject errors before and after each target write, including effect-possible
   errors, late or failed release, insufficient frames, deadlines and frozen
   clocks. In particular, if bit 5 already changed but 4300 or 4000 failed,
   the next RCSR sample alone cannot prove that the recipe completed. Retain
   the saved lower fields and the completed/uncertain step through OP-9.
   Exercise cancellation, retry from the retained state, independently
   budgeted restoration, mismatch after restore and silent cached snapshots.
   Include HARD relatching the original straps, RESTART retaining the words
   and a read-only verify pass. Check separate primary, controller-release and
   later restoration results. [Verification contract](../../prompts/VERIFICATION.md)

## SDK, CLI and work ownership

At pinned ESP-IDF v6.1 `fff9895c82d744c7237be8847347bdd1b07c6643`,
`components/esp_eth/src/mac/esp_eth_mac_esp.c` has MII/RMII paths. Its
RGMII path requires `SOC_EMAC_SUPPORT_1000M`, absent from the P4
`components/soc/esp32p4/include/soc/soc_caps.h`. The P4 factory currently
checks the DP83822 LED_1 attestation and delegates interface admission to
portable bind. Add an explicit native diagnostic before resources or bus
callbacks for an unavailable interface. Cover native maintenance entry too.
Keep the portable interface mask 7 and preserve output on rejection. Run
the actual pinned native factory and supported MAC image paths. The adapter
link project's current part allowlist omits DP83822. Include an identified
DP83822 build on supported wiring when reporting a DP83822 link.

For phase (b) the lead owns the public contracts in `include/DP8382x/`,
boot/runtime declarations, `src/DP8382x.cpp` integration, native admission,
registration, progress and final documentation. Assign the interface procedure
and independent literal tests in `src/DP8382xInterface.cpp` and
`test/interface.cpp` to one implementer after agreeing the types. Assign
the shared CLI, compiled fixture and Python runner/replay changes to the
other. Keep files disjoint and route every entry through the same driver owner.

The legacy CLI parser in `examples/common/Dp8382xCliPins.h` accepts MII and
the two RMII roles. `test/cli/dp8382x_cli_fixture.cpp` already supports
`--rgmii`. Extend its exact-part reset, selector and RC effects alongside the
parser, help and status records. In `tools/dp8382x_hil_protocol.py`,
preserve checks against the original strap declaration. Extend the specific
control cases in `tools/dp8382x_hil_controls.py` and the per-part feature
gate in `tools/dp8382x_hil_campaign.py`. Validate grade, target and observed
interface, shift polarity, mux, operation outcome and restored profile against
real compiled transcripts, including altered saved receipts. Update public
Doxygen, the API/interface, variant, adapter, CLI and fixture guides and the
two coverage rows with the executing paths. README and CHANGELOG currently
describe prompt 63 copper support.

### Read-only sibling audit

All three peers were clean on `main`. The parent and peer AGENTS guidance,
example and runner conventions were checked against this repository's
serialized MDIO, clock and SDK contracts.

| Peer revision | Paths reopened and convention selected |
| --- | --- |
| TMP1x2 `0791429f8fce1170e2082f1b011456fc461318b8` | `include/TMP1x2/Config.h`, `src/TMP1x2Configuration.cpp`, `test/helpers/test_helpers.cpp`, `test/variants/test_variants.cpp`, `examples/common/Tmp1x2Cli.cpp`, `tools/hil_tmp1x2_runner.py`. Adopt pure board/enum validation and literal per-variant adverse cases. |
| TUSB32x `6989c77fad3bc4651403942a4c9f7ca3940f859b` | `include/TUSB32x/Config.h::DeviceProfile`, `src/TUSB32xOperations.cpp`, `test/test_profile_application.cpp`, `test/test_profile_observation.cpp`, `examples/common/Tusb32xCli.cpp`, `tools/tusb32x_hil_runner.py`. Its 256-encoding admission sweep checks token, desired generation and verified state. Adapt complete-profile rejection to uncertain writes and destructive PHY reads. |
| MB85RC `a9a83cafd6cd84cd41e7233332e854d9c32cde47` | `include/MB85RC/CommandTable.h::VariantInfo`, `src/MB85RC.cpp::variantForExpected`, `test/test_basic.cpp`, `examples/common/DiagnosticCore.h`, `tools/hil_runner.py`. Adopt explicit declared capability rows and zero-transfer unsupported operations. Retain board-declared suffixes under the common PHY ID. Sibling I2C build targets do not establish EMAC support. |

## Entry verification and remaining gates

Windows x86-64, GCC 15.1.0, Ninja Release, Python 3.12.10. These checks
establish the entry behavior and source evidence for the brief.

```powershell
cmake --build build/p63-baseline --parallel 4
ctest --test-dir build/p63-baseline -R '^(p22_.*|(ai_|ae_)?interface(_.*)?|cli_controls.*)$' -j 3 --output-on-failure --no-tests=error
ctest --test-dir build/p63-baseline -R '^cli_(pin_transcript|control_transcript|hil_runner|hil_campaign)$' -j 3 --output-on-failure --no-tests=error
python -m unittest discover -s test -p test_p22_ledger.py -v
python tools/verify_ledger.py
```

| Layer | Phase (a) result |
| --- | --- |
| Host behavior | PASS. Release build current, 38/38 DP83822 and existing interface CTests, then 4/4 compiled CLI/runner/campaign tests. In the existing fixture on DP83822HF with `--rgmii --attest-features`, `caps` reported interface mask 7, and `controls interface rgmii 0 0 1518 50 0 keep keep` returned INVALID_PARAM. The MII form returned UNSUPPORTED. Both transport snapshots showed 8 batches and 27 completed frames. This is the missing programming path at entry. |
| Research | PASS. 16/16 DP83822 ledger tests, including original PDF field cells, plus the family ledger verifier. |
| Report and source integrity | PASS. The reference checker verified 29 archived payloads, 27 text extracts and 2536 local links. Tracked/staged whitespace and the new report's UTF-8, whitespace, eight local link destinations and two procedure IDs passed. |
| Portable/package consumer | NOT RUN in phase (a). Exercise the changed exports through both ordinary and clean package consumers in implementation verification. |
| SDK link | NOT RUN in phase (a). P4 MAC source admission was assessed at the recorded pin. |
| Remote CI | NOT RUN. No tracked workflow exists at entry. Prompt 71 owns the checkpoint. |
| Physical | NOT RUN on all four grades. Record identified boards, direction/frequency, scope traces for fixed shifts and TX phase, GPIO contention, FIFO and transition behavior, including follower entry, reverse transition and restore. FX/RGMII applicability remains open for IF/HF. |

Phase (b) can proceed with both assigned software procedures. The wrapper
owns this planning checkpoint and upstream verification.

## Phase (b) ESP32-P4 interface admission

The wrapper verified clean `main` and `origin/main` at
`0f73f32f929a36bc756e6d39383170b9ecdba002`. This slice implements the
native MAC admission requirement of `mac-interface`. Both portable
procedures remain in progress.

At ESP-IDF v6.1 `fff9895c`, lines 905 and 922 of
`components/esp_eth/src/mac/esp_eth_mac_esp.c` implement MII and RMII.
Line 1001 guards the RGMII case with `SOC_EMAC_SUPPORT_1000M`, absent in
`components/soc/esp32p4/include/soc/soc_caps.h`. The component manifest
selects ESP32-P4. The factory now reports `ESP_ERR_NOT_SUPPORTED` before
allocating the owner, gate or fence for an LED_1-attested DP83822 RGMII
request. The installed, stopped interface entry checks its existing owner
and identity requirements, then rejects RGMII before invoking the portable
procedure. The capability snapshot continues to report interface mask 7.
[Native API and guide](../../esp-idf.md)

The lead implemented the native gate and updated its public Doxygen, README,
changelog and adapter guide. One agent added regressions in
`test/esp_idf/host/native.cpp`. In parallel, a read-only agent checked the
SDK and reopened the three clean peer revisions and paths in the phase (a)
sibling table. Their explicit declaration checks and pre-I/O rejection tests
apply here. Both used the session model to trace native ownership and finished.

Windows x86-64 Release, GCC 15.1.0, Ninja. With the process-local SDK Git
setting from [prompt 61](61-p25-feature-closure.md#phase-d-esp32-p4-sdk-links),
run the following from the repository root.

```powershell
cmake --build build/p60-tests --parallel 4 --target dp8382x_native_host_tests dp8382x_native_host_100hz_tests dp8382x_native_host_333hz_tests dp8382x_native_cli_tests
ctest --test-dir build/p60-tests -R '^((e_)?native_factory(_(100|333)hz)?|native_cli_.*|native_board_.*|native_feature_.*)$' -j 3 --output-on-failure --no-tests=error
python tools/check_doxygen.py
python tools/verify_references.py
git diff --check
```

- Host PASS. The build verified 45 pinned SDK inputs. All 47 selected CTests
  passed, including all four factory registrations. For each I/H/IF/HF
  declaration the factory test rejects RGMII under both MAC attestations
  with the output sentinel, clock count, frame trace and unconsumed mutex
  failure intact. It creates an MII owner, initializes an RMII owner and
  verifies the P4-specific stopped diagnostic, preserved result and desired
  state, and zero additional clock samples or MDIO frames.
- SDK link PASS for the existing DP83826I RMII owner regression. Using the
  scoped SDK environment from prompt 61, `scripts\idf.cmd -C examples/esp_idf/owner -B C:\esp\build\dp8382x-loop\56o build`
  linked a 611072-byte image from `0f73f32` plus working changes. SHA-256
  `55529c82875593c55033cd84b98f0cf1308f8f76b7cdf7b04709376f459bc275`.
  The DP83822-declared supported-interface image is still due.
- Doxygen PASS for 300 pages and two negative fixtures. Portable/package
  consumers, remote CI and physical qualification NOT RUN in this slice.

Continue phase (b) with the portable board declaration and independent
bind/startup tests for expected boot straps versus intended copper wiring.
Then implement RCSR collection and interface/clock programming, interruption,
restoration and CLI/runner evidence from the matrix above. Keep the native
MAC check on any new cooperative interface entry. The wrapper owns the
checked commit and upstream verification.

## Phase (b) portable boot interface

The wrapper verified the native admission checkpoint at
`4bb6509c7f6feefa069a73ddfe3d714d399e0e6f` on both `main` and
`origin/main`. The worktree and index were clean at entry. This slice of
`mac-interface` implements the expected boot row for a copper binding.
`clock-phase` and runtime interface programming remain in progress.

SNLS505H table 7-13 (printed pp. 50–51) gives a 25 MHz XI for MII, RGMII
and RMII leader, and 50 MHz for RMII follower. RGMII takes priority over
RMII_EN. The explicit declaration models a board with a fixed XI reference.
Bind rejects clock-frequency crossings before installing the new configuration.
Existing boards default to `AS_WIRED`. The cached strap snapshot continues
to reflect the words actually read. An unexpected boot row fails the board
check even when the observed interface happens to match the target. A correct
boot row requiring a transition reaches a separate `UNSUPPORTED/FEATURE`
gate before reset or configuration writes. This keeps native readiness closed
until the portable owner can establish and verify the target.
[Board declaration](../../interface-clock.md#dp83822-boot-interface)

The lead owned the public type, bind and startup checks, integration and
guides. One agent implemented the independent literal matrix in
`test/reset.cpp`. A second, read-only agent checked the original table, native
readiness and the six paths per peer in the phase (a) audit. TMP1x2, TUSB32x
and MB85RC remained clean at the revisions recorded there. The session model
was used for the cross-product tests and silicon interpretation. Both agents
finished.

| Layer | Windows x86-64, GCC 15.1.0, Ninja Release |
| --- | --- |
| Host | PASS. Rebuilt reset, quality, identity, interrupt and link test targets in `build/p63-baseline`. CTest with `-R '^p22_\|^reset_'` passed 34/34. The four-grade test varies declared boot row, target, observed SOR words and NONE/HARD startup. It verifies the 11-frame rejection trace, retained straps, initialized state and zero-callback bind failures. The native host build verified 45 pinned SDK inputs. Both `e_native_factory` and `native_factory` passed in `build/p60-tests`. |
| Portable/package consumers | PASS. Both tests-OFF consumers passed in `build/p63-consumer`. Copied the 29 source-package paths from the prompt 63 export list, byte-checked each against the working tree and built a fresh tests-OFF application in `build/p64-boot-export/out`. Its 1/1 CTest checks the public default, a compatible DP83822IF MII-to-RMII leader declaration and rejection of a 50 MHz target. |
| Documentation | PASS. Doxygen verified 300 pages and two negative fixtures. README, changelog and the interface guide document board admission. |
| SDK link / remote CI / physical | NOT RUN in this slice. The supported DP83822 P4 link remains due. Prompt 71 owns remote CI. Clock and transition measurements require an identified authorized fixture. |

Continue phase (b) with RCSR access through the shared FIFO collector. Trace
both direct and vendor-31 reads, including failed releases and the dependent
RMW write, before enabling the runtime transition. Keep the explicit boot row
as the identity of the expected board across HARD recovery.

## Phase (b) live RCSR observation

The wrapper verified the boot-interface checkpoint
`817f057598552a3493d7108055b61e9a51c26ddc` on both branches. The worktree
and index were clean on entry. This slice implements a one-frame direct
read for initialized DP83822 copper. The existing four-frame vendor alias
and the direct read share the same FIFO collector and mode decoder. Both
now honor the priority of RCSR[9] over [5] in SNLS505H table 8-23. A board
invalidation withdraws current interface words while retaining their raw
history. [Application contract](../../interface-clock.md#dp83822-boot-interface)

The lead owned the public API, implementation, guides and integration. One
agent checked the register table, raw access policy and the phase (a)
sibling paths and conventions at the same three clean revisions. Another
implemented independent literal tests in `test/interrupts.cpp`. Both used
the session model for register interpretation and failure coverage.

| Layer | Local evidence on Windows x86-64, GCC 15.1.0, Ninja Release |
| --- | --- |
| Host | PASS. Built `dp8382x_interrupt_tests`, `dp8382x_interface_tests` and `dp8382x_reset_tests` in `build/p63-baseline`. CTest with `-R '^(p22_collector$\|p22_startup$\|p25_core$\|interface_\|interrupt_\|reset_)'` passed 26/26. The four-grade collector checks every mode-bit combination on both paths, literal frames in a single hold, cut prefixes, failed release, insufficient frames, passive caches and CR2 board invalidation. Log in `build/p63-baseline/p64-rcsr.log`. |
| Portable/package consumers | PASS. Rebuilt `build/p63-consumer` with tests OFF and passed both CTests. Copied and byte-checked all 29 source-package files into `build/p64-rcsr-export/package`. A fresh tests-OFF application linked the new method and checked unbound rejection and unchanged output (1/1 CTest). |
| Documentation | PASS. Doxygen verified 300 pages and two negative fixtures. |
| SDK link / remote CI / physical | NOT RUN in this slice. The DP83822-declared P4 link and fixture measurements remain pending. |

Continue phase (b) with the typed dependent RCSR write in a single hold,
including neutral FIFO bits, cut-prefix receipts and all fixed shift vectors.
Keep raw writes and unimplemented mode transitions gated. The wrapper owns
the checked commit and upstream verification.

## Phase (b) fixed RGMII shifts

The wrapper verified `ebf8143b3ced8ede7645e14f4eeb2c4f5183e790` on
`main` and `origin/main`. The worktree and index were clean at entry.
For `clock-phase`, the portable interface owner now configures fixed RX and
TX shifts on initialized, strapped DP83822 copper RGMII boards. An
independent source check reopened SNLS505H table 8-23 and the three clean
sibling revisions and paths in the phase (a) audit. A second agent added
the literal traces in `test/interrupts.cpp`. Both used the session model
for silicon and failure-prefix reasoning. The lead integrated the API,
driver, guides and checks. [Fixed shift contract](../../interface-clock.md#fixed-rgmii-shifts)

The dependent target write requires a live RCSR[9] in the same hold.
The wire word preserves writable bits under 07F3h, emits zero for the
read-only reserved and read-clear fields, and sets the two owned bits under
1800h. The subsequent direct read verifies mask 1A00h. Both reads feed the
existing FIFO collector. HARD replay uses the same procedure after the board
checks. A five-frame allowance fails before the consuming read.

| Layer | Evidence on Windows x86-64, GCC 15.1.0, Ninja Release |
| --- | --- |
| Host | PASS. Built the interrupt, interface, reset and CLI fixture targets in `build/p63-baseline`. The final 27/27 CTests passed, including `p22_collector` and `cli_control_transcript`. The collector tests all 16 prior/target pairs per grade, cut prefixes with and without effects, live-mode rejection, corrupt readback, failed releases and HARD replay. Log in `build/p63-baseline/p64-shifts-final.log`. The CLI transcript is an existing regression. Exposing the shifts through the CLI remains due. |
| Portable and package consumers | PASS. Rebuilt both tests-OFF consumers in `build/p63-consumer` (2/2). Copied and SHA-256 checked all 29 exported paths from the working tree. A fresh tests-OFF application set the two public shift fields and exercised unbound rejection in `build/p64-shifts-export/out` (1/1). |
| Source and documentation | PASS. The 16 exact-part Python ledger tests, family ledger verifier, generated version check and Doxygen check passed (300 pages and two negative fixtures). |
| SDK link / remote CI / physical | NOT RUN in this slice. A DP83822-declared P4 MII or RMII link remains due. Scope measurements of both shifts remain open per grade. |

Continue phase (b) with the independent MII TXCPSR phase control in table
8-36, including the distinct apply action, all 16 codes and interrupted
write handling. RMII mode transitions and companion controls, GPIO clock
routing, CLI/runner coverage and SDK linking remain open.

## Phase (b) interface and clock implementation

On 2026-11-29 the wrapper admitted prompt 64 on clean `main` at
`ad30b986ca424ace5fcc093a039bf2b8f0dc5e5c`. Its log confirms the prior
fixed-shift checkpoint equals `origin/main`. Prompt 62 supplies the field
tables and prompt 63 the copper/reset owner. This implementation completes
the software work for `mac-interface` and `clock-phase` on revision-0 I, H,
IF and HF copper. Prompt 64 remains in progress for independent review and
final verification.

The lead integrated the public declarations, shared interface state machine,
CLI, test registration, SDK fixture and guides. Two parallel implementers
used the session model for silicon sequences and interrupted operations.
One implemented the cooperative mode transition in `src/DP83822InterfaceMode.cpp`
and its initialization dispatch. One implemented the GPIO source and owner
checks in `src/DP83822ClockOutput.cpp` and the Python campaign/replay changes.
Both supplied separate literal test matrices and finished before handoff.
The header, implementation, tests, CLI, runner and AGENTS paths in the
[phase (a) sibling audit](#read-only-sibling-audit) were reopened at the same
three clean commits. The implementation uses the peers' explicit declarations,
pre-I/O validation and adverse tests with complete MDIO ownership here.

### Wire behavior and independent evidence

| Procedure | Implementation and tested boundary |
| --- | --- |
| Software mode | An explicit boot row, compatible fixed XI and board grant admit the cooperative transition. A guarded vendor-31 RCSR RMW precedes the full 0462=4300 literal and C22 001F=4000 on a bit-5 rising edge. The poll releases the bus during restart. Lower GPIO1 fields, including a zero strap-loaded LED_1 selection, are restored and read back. Both RMII exits restore the RX_D3 data mux under a mask. A board already strapped for RMII skips the recipe. The FIFO collector retains both RCSR samples. |
| Interruption and recovery | `test/p22_interface_mode.inc` covers all 26 frames of entry, target errors with and without effect, retained 0063 across the literal, cancellation, frozen wait, release failure, mode drift and corrupt verification. Accepted restart and uncertain restart have different recovery paths. The latter requires HARD. Read-only verification cannot discharge incomplete recipe debt. HARD relatches straps and replays persistent owners. |
| MII, RMII and RGMII | `src/DP8382xInterface.cpp` verifies the active mode and role. TXCPSR has a four-bit operand and independent W1S action, issued together in one target write. Stable readback compares only the operand. An uncertain action survives ordinary reinitialization admission and requires a confirmed HARD reset. The shared pass handles both RGMII polarities, optional common-reference TX synchronization, RMII shift/revision/FIFO/elasticity and separately owned compatibility and isolation fields. `test/p22_phase.inc` covers all 16 commands, applied and declined frame failures, failed release, silent caches, verify/HARD replay, all four elasticity codes at both packet limits and one byte over, mixed-word preservation and the application-side pin decoder. |
| GPIO clocks | A grant for GPIO1/2/3 names the affected pin. The six documented source codes pair with function 3 in 0462 or 0463. A recovered source requires PHYSTS link, the 50 MHz leader output requires the corresponding mode, and both four-bit interfaces reserve RX_D3. `test/p22_clock_output.inc` exercises every code and each physical pin, reserved codes, owner conflicts, complete indirect RMWs, cut prefixes and restore. |
| CLI and runner | The same stopped owner serves the shared CLI. The four exact-part simulated MII/RGMII/RMII-leader/RMII-follower campaigns exercise 16 grade/interface profiles and restore the baseline. The runner checks observed mode, applicable fields, frame counts, release and action receipts. Tests mutate saved evidence and reject wrong wiring before setup. Prior-checkpoint artifacts in `build/p64-gpio-check/legacy/receipts` retain their original HARD PASS and feature-gate BLOCKED verdicts on replay. |

The source decisions follow SNLS505H tables 5-1, 7-3/5/10/13 and
8-10/11/17/23/36/78/81/82. The TI RTOS and Linux comparisons and archive
hash at phase (a) apply. Lower-field restoration, the reverse mux sequence,
the pin-24 FX conflict and the combined phase operand/action are identified
inferences. Unowned GENCFG is preserved across a mode edge. The stopped owner
can apply the 200 ns profile before resuming non-MII traffic. The timing
footnotes' opaque 0457=0410 has no documented inverse. Physical trigger order,
waveforms, actual short-gap traffic and the software follower transient remain
unmeasured. IF/HF optical operation belongs to prompt 65. [Application contracts](../../interface-clock.md)

### Reproduction

Run these commands on the Windows x86-64 host with GCC 15.1.0, Ninja,
CMake 4.0.1 and Python 3.12.10. `build/p63-baseline` is configured for
Release with portable tests ON. The tests-OFF consumer and the independent
source-package consumer use their own build directories.

```powershell
cmake --build build/p63-baseline --parallel 6
ctest --test-dir build/p63-baseline -R '^(p22_|p25_core|interface_|interrupt_|reset_|cli_(pin_transcript|control_transcript|hil_campaign|hil_features|hil_runner))' -j 4 --output-on-failure --no-tests=error
cmake --build build/p63-consumer --parallel 3
ctest --test-dir build/p63-consumer --output-on-failure --no-tests=error
ctest --test-dir build/p64-clock-export/out --output-on-failure --no-tests=error
cmake --build build/p60-tests --parallel 4 --target dp8382x_native_host_tests dp8382x_native_cli_tests
ctest --test-dir build/p60-tests -R '^(native_factory|e_native_factory|native_cli_.*)$' -j 3 --output-on-failure --no-tests=error
ctest --test-dir build/p64-ubsan -R '^p22_(collector|clock)$' --output-on-failure --no-tests=error
python -m unittest discover -s test -p "test_*.py" -v
python tools/check_doxygen.py
python tools/verify_ledger.py
python tools/verify_references.py
python scripts/generate_version.py check
git diff --check
```

For the real SDK link, use the repository IDF wrapper, the process-local
SDK and project safe directories, `build/p53-baseline/sdk-tools/esp-clangd/bin`
on the process PATH and `C:/esp/build/dp8382x-loop/53cache` as CCACHE_DIR.
The stock activation probe could not find the installed clangd executable.
Using the previously verified local copy from the pinned SDK archive fixed
activation. Build output stays under the assigned short path.

```powershell
scripts/idf.cmd -C test/esp_idf/adapter_link -B C:/esp/build/dp8382x-loop/64l -D IDF_TARGET=esp32p4 -D SDKCONFIG=C:/esp/build/dp8382x-loop/64l/sdkconfig -D DP8382X_FIXTURE_VARIANT=DP83822IF build
```

| Layer | Phase (b) local receipt |
| --- | --- |
| Host | PASS. Full Release build and 58/58 focused CTests in 71.21 s, including the actual CLI, campaign and artifact checks. See `build/p64-final-host.log`. The separate GCC UBSan trap build passed `p22_clock` and `p22_collector` (2/2). |
| Native host | PASS. Both native targets verified 45 pinned SDK sources and headers at `fff9895c82d744c7237be8847347bdd1b07c6643`. Native factory and CLI passed 15/15. The factory exercises P4 RGMII rejection independently from portable capabilities. |
| Portable / package consumers | PASS. Tests-OFF consumer passed 2/2. A separate tests-OFF application compiled and linked against 31 byte-checked files in `build/p64-clock-export/package` and passed 1/1. It uses the public transition grant, MII phase and GPIO fields. |
| ESP-IDF firmware | PASS. Final ESP32-P4 DP83822IF RMII leader adapter image is 432272 bytes, SHA-256 `1ab4a3d8725ebbd42b777d6da9e7e3e92e45c64b932d1e1bc28ad30d33e1d268`. The embedded application identity records `ad30b986ca424ace5fcc093a039bf2b8f0dc5e5c`, dirty. This was a link-only build. |
| Python / documentation | PASS. Standalone discovery ran 302 tests, 239 passed and 63 skipped. Compiled-only interface cases ran through CTest. Doxygen passed 300 pages and both negative fixtures. Reference integrity passed for 29 payloads, 27 extracts and 2557 local links. Ledger, generated version, and whitespace checks passed. |
| Remote CI / physical | NOT RUN. Prompt 71 owns remote CI. The owner has not authorized an identified electrical fixture for these measurements. No flash, serial or bench traffic occurred. |

Integration caught and corrected missing enum documentation, a clipped CLI
help signature, the modeled MII reset RCSR and the receipt dispatch for a
managed mode RMW. The reference scan initially included the partial historical
checkout used for replay. Its source was retained under the external run log
as `p64-legacy-source-ad30b98`. Historical receipts and both firmware and
host build artifacts remain in their respective build directories.

Phase (c) starts from the wrapper's verified checkpoint for this change.
Review the live driver and wire traces against the original tables, with
particular attention to independent GPIO ownership across the restart
literal, possible W1S effects, HARD restoration and the fixed-XI boundary.
No repository or hardware blocker prevents that review.

## Phase (c) independent review

On 2026-11-29 the wrapper confirmed clean `main` and `origin/main` at
`d0c2469e0beeddf259b4981be028a78e34d7f392` (0 ahead, 0 behind). The
review covered the five implementation commits after the phase (a) brief,
including the P4 gate, strap checks, live collector and fixed shifts. The
two assigned procedures remain `mac-interface` and `clock-phase`.

Two read-only reviewers used the session model at high effort in parallel.
One traced the cooperative transition through admission, interruption and
HARD recovery. The other traced clock and pin ownership, action receipts
and cache validity against SNLS505H. Both finished and supplied executable
counterexamples under `build/p64-c-transition` and `build/p64-c-clock`.
The lead checked CLI identity and runner replay, made the fixes and reviewed
their integration. The source PDF matched the SHA-256 recorded in phase (a).
The three sibling revisions were clean. Their headers, sources, profile
tests, CLI, runners and AGENTS were reopened at the paths in the
[sibling audit](#read-only-sibling-audit). Their pre-I/O declaration checks
and separate observation tests apply here. The pinned P4 MAC still gates
RGMII on unavailable gigabit support.

| Reproduction at the implementation checkpoint | Correction and executing evidence |
| --- | --- |
| After a successful entry from `0462=0063`, a fresh edge from `0013` restored `4363`. Repairing just RCSR[7] also lost the RX_D3 route and the next verify failed. | Independent edges sample the current mux. Only unfinished entry retains displaced GPIO1 values through recovery. The fixed target interface determines the persistent RX_D3 route. Tests check `4313`, a one-write role repair and subsequent read-only verification. |
| A valid contradictory IOCTRL1 read followed by failed release left the driver initialized. An interrupted write could also leave the pre-write RCSR or IOCTRL1 word marked current. | Verify records the masked mismatch and withdraws readiness while preserving the release failure. A later GPIO RMW guards the retained RX_D3/board fields. Accepted and possible mode/mux writes clear the affected validity bit until readback. Historical words and FIFO evidence survive. |
| Recovery could submit the whole `4300` write after a scheduling jump left 48 µs, then reject the required restart. On exit after HARD, a board requiring lower fields `0063` could instead receive a successful restoration receipt for zero. | Mux writes reserve their remaining wait, restoration and verification at poll and callback admission. The exit preflight checks the actual external-owner fields before changing RCSR. A contradictory relatch requires the external owner to re-establish its fields. The tests exercise all 26 entry frames and all 22 frames of each exit, including both target-error outcomes. |
| Changing between MII full-duplex COL and GPIO2 clock could report verified with both PHYSCR[4] set and `0463=0013`. Relinquishing the old software profile left the pin driving XI. | Retained conflicting owners reject before callbacks. A live PHYSCR or IOCTRL2 preflight catches the relinquished hardware selection before writes. The tests exercise both orders, live rejection and a successful retry after the pin owner restores the prerequisite. |
| The CLI could label an invalid RMII role as follower. An altered reset receipt could substitute the opposite legal RMII strap while retaining the declared role and a PASS verdict. | Processor setup validates role and wiring. Campaign and fixture-operation replay compare SOR1 RX_DV straps with the session's actual declared role. Tests alter leader/follower words `0FE3/0FF3` and keep historical role-less records readable. |

The interface and fixture guides now specify the TX_CLK pin 2 handover. In
hardware reset the PHY drives low. In RGMII the MAC drives 2.5 or 25 MHz
after reset release and mode selection. Software restart pin timing remains
unmeasured. README, CHANGELOG, the API, adapter and coverage guides were
reviewed. The changes to existing programming, pin ownership and replay
instructions are in the [interface guide](../../interface-clock.md),
[fixture guide](../../hardware-validation.md) and [runner guide](../../hil-runner.md).

### Local review receipts

Windows x86-64, GCC 15.1.0, CMake 4.0.1, Ninja and Python 3.12.10. These
are phase (c) results on the working tree based on `d0c2469`.

| Layer | Result |
| --- | --- |
| Host | PASS. Release build and 58/58 focused CTests in 79.44 s (`build/p64-c-host.log`). The final compiled CLI grammar and fixture-operation replay ran 2/2. After extending the exit fault matrix, Release and UBSan trap each passed `p22_clock` (55,340 checks) and `p22_collector` (473,420 checks). The first compile rejected signed mask narrowing, which was corrected before testing. |
| Pinned native host | PASS. The native factory and CLI targets verified 45 real SDK inputs at `fff9895c82d744c7237be8847347bdd1b07c6643` and passed 15/15. |
| Portable and package consumer | PASS. The ordinary tests-OFF consumer passed 2/2. A separate tests-OFF source package with 31 byte-checked inputs built, linked and passed 1/1 in `build/p64-c-export/out`. |
| ESP-IDF link | PASS. The DP83822IF RMII leader adapter linked for ESP32-P4 with the pinned v6.1 wrapper and phase (b) settings in `C:/esp/build/dp8382x-loop/64l`. Image size 433488 bytes, SHA-256 `7b7299a8b5f4afbe8fc7ff75f4f42d7161dd76cb720a2c1d049443caffbf9517`. Generated identity is dirty `d0c2469e0beeddf259b4981be028a78e34d7f392`. |
| Python and documentation | PASS. Standalone discovery ran 303 tests with 64 compiled-only skips. Doxygen checked 300 HTML pages and both negative fixtures. Reference, ledger, generated version and diff checks passed. |
| Remote CI and physical | NOT RUN. Remote CI belongs to prompt 71. Electrical handover, actual 3.5 ns shifts, 4 ns phase increments, GPIO waveforms and the follower transient still need identified equipment. IF/HF FX applicability keeps the phase (a) gates. |

Reproduce from the configured build directories using the WinLibs `bin`
directory from `build/p63-baseline/CMakeCache.txt` on PATH. Use the same
three process-local Git safe directories as phase (b) for the pinned SDK.

```powershell
cmake --build build/p63-baseline --parallel 5
ctest --test-dir build/p63-baseline -R '^(p22_.*|p25_core|interface_.*|interrupt_.*|reset_.*|cli_(processor_grammar|pin_transcript|control_transcript|hil_campaign|hil_features|hil_runner))$' -j 3 --output-on-failure --no-tests=error
cmake --build build/p64-ubsan --target dp8382x_interrupt_tests --parallel 3
ctest --test-dir build/p64-ubsan -R '^p22_(collector|clock)$' -V --no-tests=error
cmake --build build/p60-tests --parallel 4 --target dp8382x_native_host_tests dp8382x_native_cli_tests
ctest --test-dir build/p60-tests -R '^(native_factory|e_native_factory|native_cli_.*)$' -j 3 --output-on-failure --no-tests=error
cmake --build build/p63-consumer --parallel 3
ctest --test-dir build/p63-consumer --output-on-failure --no-tests=error
cmake --build build/p64-c-export/out --parallel 4
ctest --test-dir build/p64-c-export/out --output-on-failure --no-tests=error
python -m unittest discover -s test -p "test_*.py" -v
python tools/check_doxygen.py
python tools/verify_references.py
python tools/verify_ledger.py
python scripts/generate_version.py check
git diff --check
```

Phase (c) is finished. After the wrapper verifies the review commit, phase
(d) can run final local checks and record the prompt verdict.

## Phase (d) final verification

The wrapper verified clean `main` and `origin/main` at the phase (c) commit
`78ef666dbc1e05c5ae8221ef4eda11b4efd2bb1c` on 2026-11-29. The index and
worktree were clean, with zero commits ahead or behind. The software scope is
the two revision-0 copper procedures below on DP83822I, H, IF and HF.
Prompt 62 supplied the exact-part tables and prompt 63 the copper startup,
reset and FIFO collector.

| Procedure | What the final checks exercised |
| --- | --- |
| `mac-interface` | MII, RGMII and both RMII clock roles. The mode tests distinguish strap-selected RMII from the software entry, check the literal 0462=4300 and 001F=4000 sequence, and interrupt all 26 entry frames and all 22 frames of each exit. They verify lower mux restoration, role-only repair, release errors, separate HARD recovery and the FIFO evidence consumed by RCSR reads. |
| `clock-phase` | All 16 prior/target pairs for the fixed RGMII shifts, all 16 MII TXCPSR operands, six documented GPIO clock sources, reserved selectors and pin conflicts. The tests check register readback and retained action evidence. The native factory tests confirm that P4 rejects RGMII before callbacks and the portable interface mask remains 7. |

The [phase (a) sibling audit](#read-only-sibling-audit) lists the exact
headers, implementations, CLI examples, runners and tests reopened at the same
three clean revisions. Their validation and declared-capability conventions
apply to the portable code. Native admission uses the pinned P4 MAC. The
original SNLS505H PDF matched the SHA-256 in the silicon assessment. Two
agents used the session model for disjoint build and provenance checks. One
verified the three P4 images. The other checked the pinned host adapter and
both consumer build paths. The lead verified the portable tests, offline
replay and documents, and compared the agents' receipts with their build logs.

### Local results

Windows x86-64, WinLibs GCC 15.1.0, CMake 4.0.1, Ninja 1.12.1 and
Python 3.12.10. Firmware used ESP-IDF v6.1
`fff9895c82d744c7237be8847347bdd1b07c6643` and the RISC-V 15.2.0 toolchain.

| Layer | Final evidence |
| --- | --- |
| Portable Release | PASS 637/637 in 160.74 s, including the original-family regressions, all DP83822 registrations and the compiled CLI, campaign, soak and interruption suites. Log in `build/p64-d-release.log`. |
| DP83822 UBSan trap | PASS 29/29 in 0.67 s. The `p22_clock` and `p22_collector` suites executed 55,340 and 473,420 checks respectively. The first build command named a nonexistent configuration-test target. The registered copper tests use `dp8382x_quality_tests`. Building the five actual executables ran the complete selection. |
| Compiled CLI and offline replay | The feature suite runs and replays the 16 grade/interface cases and checks restoration. A separate saved DP83822HF follower run of `interface-rmii50` passed execution, restoration and `verify-artifacts`. Its 34 commands produced a 13,799-byte transcript with SHA-256 `489ca3da71ed4940e0c6f6d6a1cbc80924f51956768fb009331a7a90cc68c1ca` in `build/p64-d-replay/hf-rmii50.txt`. The fixture used an explicit simulated identity. |
| Pinned native host | PASS 15/15 factory and CLI registrations in 0.23 s. The build verified all 45 pinned SDK inputs. Factory and stopped-owner tests exercise rejection and preserve caller outputs. |
| Portable consumer | PASS 2/2 in 0.11 s with library tests OFF. |
| Source-package consumer | PASS 1/1 in 0.06 s. Each of the 31 files in the fresh source package matched its source SHA-256. The standalone application compiled and linked the public transition grant, MII phase and GPIO fields, and checked unbound rejection. File hashes are in `build/p64-d-export/sha256.txt`. |
| Standalone Python | PASS. Discovery ran 303 tests, with 239 passing and 64 skipped. The compiled CLI cases ran through CTest. |
| Documentation and integrity | PASS. Doxygen checked 300 generated HTML pages and rejected both negative fixtures. The reference verifier checked 29 vendor payloads, 27 extracts and local links. The ledger, generated version and diff whitespace checks passed. |
| ESP32-P4 firmware links | PASS 3/3. Each ELF and binary contains the clean phase (c) SHA. The table below identifies the board declarations and binaries. |
| Remote CI | NOT RUN. Prompt 71 owns the first remote checkpoint. |
| Physical qualification | NOT RUN for all four grades. The fixed shifts, MII phase increments, GPIO clocks, TX_CLK handover and the leader-output transient on software follower entry still need identified hardware and measurement. Lower-field restoration and RMII exit follow the recorded inferences. Prompt 65 owns IF/HF optical operation and the unresolved FX plus RGMII combination. |

| P4 project and declared wiring | Bytes | Binary SHA-256 |
| --- | ---: | --- |
| Adapter link, DP83822IF RMII leader, 25 MHz XI and external reference into MAC | 433488 | `8d6d0142fff11d8d96ffd3d800b455f8ea5457a7c8b4a48b7e593ffb05c1671c` |
| Basic Ethernet with shared CLI, DP83826I RMII | 746256 | `3ad198977d5fa690743464cabceaad506400de9676908ac0d2bd00f405468e3c` |
| Owner example with shared CLI, DP83826I RMII | 624528 | `06ceb8559c29f4129bb05a06149d507fd79d7358b476b1045c4eefa6db3c5ba4` |

### Reproduction

Use the phase (c) native-host, Python and documentation commands above.
Configure and build the portable Release suite, then run every registration.
The separate UBSan Release build uses
`-fsanitize=undefined -fsanitize-undefined-trap-on-error` in `CMAKE_CXX_FLAGS`.

```powershell
cmake -S . -B build/p63-baseline -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=ON
cmake --build build/p63-baseline --parallel 4
ctest --test-dir build/p63-baseline -j 3 --output-on-failure --no-tests=error
cmake --build build/p64-ubsan --parallel 3 --target dp8382x_interrupt_tests dp8382x_identity_tests dp8382x_reset_tests dp8382x_link_tests dp8382x_quality_tests
ctest --test-dir build/p64-ubsan -R '^p22_' -V --no-tests=error
```

The saved follower example uses the same fixture options as the grade matrix.
Use a fresh output directory when reproducing the run.

```powershell
$sample = '0123456789abcdef0123456789abcdef01234567'
$opts = @(
  '--suite','campaign','--case','interface-rmii50','--target','host','--backend','sim-mdio',
  '--variant','DP83822HF','--fixture-variant','DP83822HF','--interface','RMII',
  '--rmii-role','follower','--fixture-rmii-role','follower','--address','1',
  '--firmware',$sample,'--fixture-identity',$sample,'--clock','simulated',
  '--console','host-stdio','--baud','0','--operating-mode','none','--medium','copper',
  '--polling','exclusive','--board','compiled-P64','--authorization','offline-qualification',
  '--reinitialize','--run','hf-rmii50','--out-dir','build/p64-d-replay'
)
python -S tools/dp8382x_hil_runner.py run-fixture build/p63-baseline/test/cli/dp8382x_cli_fixture.exe @opts
python -S tools/dp8382x_hil_runner.py verify-artifacts build/p64-d-replay/hf-rmii50.json
```

For the source-package consumer, copy the tracked `CMakeLists.txt`,
`LICENSE`, `library.json`, `idf_component.yml` and non-Markdown files under
`include/` and `src/` into `build/p64-d-export/package`, preserving paths.
The phase (c) application is in the adjacent `application` directory.
Configure it into `build/p64-d-export/out` with Ninja, Release,
`DP8382X_BUILD_TESTS=OFF` and `DP8382X_BUILD_PINNED_IDF_TESTS=OFF`.
Build and run CTest in that output directory. For the two ordinary consumer
tests, use `test/consumer` as source and `build/p63-consumer` as output.

For the DP83822IF image, run the phase (b) adapter command above. With the
same process-local SDK environment, run the following two example links.
The board readiness gates were off. The identity, binary hashes and ELF
hashes are recorded in `build/p64-d-sdk/identity-hashes.log`.

```powershell
scripts/idf.cmd -C examples/esp_idf/basic -B C:/esp/build/dp8382x-loop/56b build
scripts/idf.cmd -C examples/esp_idf/owner -B C:/esp/build/dp8382x-loop/56o build
```

**Prompt 64 is COMPLETE for revision-0 copper interface and clock software.**
The README and variant guide now describe the active RGMII wiring requirement
and the P4 interface boundary. The implementation, public contracts, feature
coverage, CLI, fixture and changelog entries remain at the reviewed checkpoint.
The wrapper records and synchronizes the documentation commit after this run.
