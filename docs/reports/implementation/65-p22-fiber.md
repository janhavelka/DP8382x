# Prompt 65 — DP83822IF/HF 100BASE-FX

**COMPLETE for revision-0 IF/HF optical software on MII and RMII.** The final checks cover forced 100 Mbit/s half and full duplex. Both grades still need physical qualification. [Final verification](#phase-d-final-verification)

## Phase (a) assessment

**IN PROGRESS.** The three assigned procedures are `fiber-mode`, `fiber-fault` and `fiber-drive`. Prompt 62 supplies the field inventory and source decisions, prompt 63 the shared identity, strap, reset and collector paths, and prompt 64 the copper interface and clock owner. The wrapper verified prompt 64's completion commit `c71476350b61a868e4e66491657964d80511b6b4` on 2026-11-29. Phase (a) entered on clean `main` tracking `origin/main`, zero ahead and behind, with an empty index diff. [Prompt](../../prompts/65-p22-fiber.md) · [Ledger](../../registers/dp83822.json) · [62](62-p22-source-subtypes.md) · [63](63-p22-copper-core.md) · [64](64-p22-interface-clock.md#phase-d-final-verification)

The lead traced the public declarations, operation admission, reset replay and link publication. Two parallel read-only assessments used the session's high-reasoning model for the silicon conflicts and the SDK, CLI and sibling contracts. Both finished. The plan covers G9-1, G9-2, G9-5 and G9-14/16/17/18. [Audit dispositions](../promptset-audit-dispositions.md)

### Source facts and independent test vectors

The original SNLS505H PDF has SHA-256 `d73d83c018e6dab3f935ea45ca1771bbc34c030b6b24de45fccd1dfa6998a2d3`. SNLA437A has SHA-256 `b4d24ce5df7505d99caea0e75a23475e6d9f15645ab6f6a5fcc309d9d88aeffc`. Use the printed tables for the independent host oracle. [SNLS505H](../../reference/source/TI-DP83822-SNLS505H.pdf) · [SNLA437A](../../reference/source/TI-DP83822-Troubleshooting-SNLA437A.pdf)

| Procedure | Phase (b) acceptance |
| --- | --- |
| Medium and duplex | SNLS505H §4, §§7.4.1.1/.2, 7.4.4 and 7.4.6, tables 7-10/11/13 and 8-1/11. Exercise IF and HF on MII, RMII leader and RMII follower, each forced 100 half and full. The 12 board profiles cover eight part/interface/duplex rows. BMCR mode mask `3100` yields `2000` or `2100`, with reset and AN-restart commands neutral. Keep copper modes mask `0F`, FX modes mask `0C` for IF/HF and zero FX modes for I/H. The BOM supplies the suffix. All four share revision-0 ID words `2000 A240` and observed operating mode UNKNOWN. RX_ER mode 3 can encode FX with RGMII. Its operating applicability remains OPEN, with the existing source-gated rejection. |
| FX selection and SD | C22 CR2 `000A[14]` requires one dependent read/write under the controller lock. From `0082`, enable gives `4082` and disable gives `0082`. Table 8-84 stores strap mode minus one. Cross all 16 SOR1 combinations. SD is selected only when `0467[11:10]` is 1 or 2 **and** `[9:8]` is 2 or 3. RX_ER otherwise retains its AMDIX_EN meaning on copper straps. Software FX enable alone leaves SD unavailable. Expose declared medium, boot FX selection, observed CR2, software selection evidence, strap-selected SD and board wiring separately. Register evidence alone cannot establish module presence. |
| SD polarity and fault controls | Vendor DEVAD 31 `0465[0]` selects active-high (0) or active-low (1). Preserve every other bit. `0456` is a different register. Verify the module's required polarity before insertion when using SD on LED_1/GPIO1 (pin 24). Table 8-35 gives `0040[13]` force-100 link, `[6]` disable FEF generation and `[5]` disable FEF detection. Test all eight choices under mask `2060` from nonzero reserved fields and preserve their readback. Record force-link as an override. Copper applicability of bit 13 remains open. |
| Optical swing | Table 8-68, vendor `0403[11:8]`, mask `0F00`. Exercise codes 0–15 against 533, 567, 600, 633, 667, 700, 733, 767, 800, 833, 867, 900, 933, **976**, 1000 and 1033 mVpp. From `9FCF`, code 13 gives `9DCF`. Restore the owned nibble independently of both copper fields. Prompt 65 implements the FX field. Prompt 66 uses the same LDCTRL access owner for the other electrical fields. |

The TI Linux mirror at `97becb13` and `7bd96b21`, and the combined TI Linux file at `450af114`, all pass unshifted 1 for the FX-enable mask. The three pinned snippets were reopened through GitHub. Use the positioned `4000` value and preserve CR2 bit 0. [Mirror](https://github.com/TexasInstruments/ti-linux-kernel/blob/97becb13b81c314c1d17fcf2226aac9a32086f3d/drivers/net/phy/dp83822.c#L582) · [Second mirror revision](https://github.com/TexasInstruments/ti-linux-kernel/blob/7bd96b217efb4bd1b17a8e053dacae92b0621179/drivers/net/phy/dp83822.c#L584) · [Combined tree](https://github.com/TexasInstruments/ti-ethernet-software/blob/450af1144b8caeb58724bcbae081b409f6bf5c3a/linux_drivers/dp83822.c#L424)

### Startup, observation and recovery

1. `Config::medium`, `decodeDp83822Straps` and `observeDp83822Medium` already exist. In `src/DP8382x.cpp`, bind rejects FX, `_dp83822BoardStatus` requires both strap and CR2 medium to match the declaration, and `_execute` invalidates copper trust on an observed FX bit. Preserve strict checking for existing callers. Add explicit board intent for software selection from a known boot medium. Admit only the requested transition after identity, address, LED modes, interface, clock and ownership checks. Exercise copper → FX, FX → copper, an already-selected medium and an unexpected change in CR2 between polls. Keep actual CR2 evidence distinct from a pending or uncertain write. Recheck prior medium and target at submission and verify the resulting word.
2. Extend the existing configuration and replay steps. The validator in `src/DP8382xConfiguration.cpp` accepts a variant alone, and `LinkSettings` defaults to AN with robust crossover. Provide a usable forced FX profile and a pure medium-aware validator. Reject AN, 10 Mbit/s, advertisements, next pages, negotiation wait/restart and active copper routing options before the first clock or bus callback. On FX, forbid writes to CR1[6:5], PHYCR[15:14] and CR3[6:5] and exclude copper TDR, TX link-loss and 10BASE-Te recipes. Report crossover as unknown. Check actual frame traces for configuration, verification and reset replay.
3. Keep one operation slot and one collector. Preserve independent transfer and release results, consumed words, desired settings, observed values and trust. Test NONE, HARD (relatch), RESTART (retain), PCS and EEE_PCS (reobserve affected domains), plus external invalidation. A hard reset on a software-selected board must rediscover its declared boot medium before reapplying the intended target. Check halt and recovery after every selector, target, readback and release boundary, including possible effects, strict deadline equality, stalled clocks and cancellation. Reserve the remaining path before mutation. OP-9 cleanup and subsequent restoration get their own receipts and budgets. Keep VERIFY read-only and snapshots bus- and clock-silent. [Verification](../../prompts/VERIFICATION.md)
4. `src/DP8382xLink.cpp::readLinkStatus` currently runs a ten-frame copper observation. SNLA437A §2.3.4 p. 15 says FX BMSR[2] can remain fixed through link changes. Treat PHYSTS[0] as lacking change tracking by inference from SNLS505H table 8-16. Table 8-2 describes ordinary latch-low link and table 8-83 describes SD dropping link. Preserve this discrepancy in the public result. Ordinary polling may expose historical or untracked evidence. It must never manufacture a fresh optical link, negotiated pause, partner readiness or an MDIO fault from those bits.
5. Provide an explicit maintenance operation to write literal C22 `001F=4000` (table 8-30), release the controller, wait under an application-supplied bound, then read C22 `0001` twice through the collector. Anchor the wait to observed write completion or a conservative later time. TI gives no fixed duration. Retain both samples, use the second for the observation at that instant, and retain the first alone if the second fails. Test fixed high and low, a latched-low first word followed by high, incomplete observations, forced link and failed release. Never issue the restart from polling, a cache getter or an SDK timer. Applying digital restart to electrical-link loss without active SD is the explicit inference from §7.4.4.2.
6. Audit inherited MAC and event paths per field. Share eligible MII/RMII controls and destructive IRQ/counter collection under the same owner. Preserve consumed partial evidence. Exclude copper-only status interpretation and keep later diagnostic and power controls at their existing gates. Test GPIO1/SD conflicts in both acquisition orders, the effect of software RMII entry's literal `0462=4300` on the pin, HARD replay and the recovered-clock prerequisite. A fixed FX PHYSTS bit cannot prove a connected partner for clock routing. [Interface contract](../../interface-clock.md) · [Source gates](../../reference/library-family.md#fiber-reset-diagnostic-and-power-procedures)

### Native adapter, CLI and fixture plan

The pinned ESP-IDF v6.1 checkout was clean at `fff9895c82d744c7237be8847347bdd1b07c6643`. Its `components/esp_eth/src/mac/esp_eth_mac_esp.c` admits MII and RMII on P4. RGMII requires a SoC capability absent from `components/soc/esp32p4/include/soc/soc_caps.h`. In `components/esp_eth/src/esp_eth.c`, installation caches negotiation state, start may restart AN, and immediate and timed link checks invoke the PHY callback. Exercise stopped-mode reconciliation of AN disabled, speed 100 and both duplexes through the public SDK. In `src/esp_idf/Phy.cpp` and `PhyControl.cpp`, test start, timer, publication, stop and `withAdmissionEvidence`. Prevent artificial or untracked link from establishing current readiness. Keep forced operation usable through a supported P4 interface.

`test/esp_idf/adapter_link/main/main.cpp` currently exercises AN and forced copper 10/half, even in the IF build. Add a declared FX path, exercise the real SDK lifecycle in `test/esp_idf/host/native.cpp` and `driver.cpp`, and link for P4 through `scripts/idf.cmd` with board execution disabled. Keep portable copper RGMII support and the P4 preflight rejection. Pure invalid declarations must preserve token, outputs and bus/clock counts. Wrong, incomplete or revision-mismatched ID allows only the bounded identification reads.

The shared CLI rejects fiber session identity and emits literal copper. The compiled fixture accepts the spelling `--fiber` but rejects every DP83822 fiber combination in `parseOptions`. Extend `examples/common/Dp8382xCli.cpp`, `test/cli/dp8382x_cli_fixture.cpp` and the Python protocol, runner and campaign modules in `tools/dp8382x_hil_*.py`. Make declared and simulated medium independently selectable. Carry per-medium modes, CR2, straps, SD polarity, force and tracking state, both refresh samples, failure and restoration through strict grammar, owner admission and saved transcript replay. Check unsupported suites before mutation, historical copper receipts and tampered FX records. Register compiled positive and negative cases under `test/cli/CMakeLists.txt`.

Q14 remains **NOT RUN** on both IF and HF. Record each module, SD wiring and polarity, interface/role and duplex. Observe electrical path loss and return with active and absent SD and compare BMSR, PHYSTS and independent endpoint evidence around explicit refresh. With FEF generation disabled, DUT RX loss can leave the peer indicating up. With FEF detection disabled, DUT TX loss can leave the DUT indicating up. Check forced-link indication separately. Optical swing needs a measurement at each claimed setting. FX/RGMII needs an exact-part applicability decision or an identified optical trace. [TI SNLA479 tables 1-1, 1-2, 1-5 and 2-1](https://www.ti.com/lit/pdf/snla479) · [Hardware validation](../../hardware-validation.md)

### Sibling audit and work ownership

All three siblings were clean on `main` tracking `origin/main`. Their root AGENTS, declarations, implementations, executing tests, examples and runners were inspected read-only.

| Sibling and revision | Paths and selected convention |
| --- | --- |
| MB85RC `a9a83cafd6cd84cd41e7233332e854d9c32cde47` | `include/MB85RC/CommandTable.h`, `include/MB85RC/MB85RC.h`, `src/MB85RC.cpp`, `test/test_basic.cpp`, `examples/01_basic_bringup_cli/main.cpp`, `tools/hil_runner.py`. Adopt explicit per-variant capability rows and count transfers on rejection. Use the declared PHY suffix for dispatch because its ID is shared. |
| TMP1x2 `0791429f8fce1170e2082f1b011456fc461318b8` | `include/TMP1x2/Config.h`, `src/TMP1x2Configuration.cpp`, `test/variants/test_variants.cpp`, `examples/common/Tmp1x2Cli.cpp`, `tools/hil_tmp1x2_runner.py`. Adopt the model matrix, sentinel outputs and bus/clock checks. Its distinction between pin availability and register capability applies to SD and FX. |
| TUSB32x `6989c77fad3bc4651403942a4c9f7ca3940f859b` | `include/TUSB32x/Config.h`, `src/TUSB32x.cpp`, `src/TUSB32xOperations.cpp`, `test/test_validators.cpp`, `test/test_profile_application.cpp`, `examples/common/Tusb32xCli.cpp`, `tools/tusb32x_hil_runner.py`. Validate the complete profile before operation admission. Preserve token, desired generation and verified state on pure rejection. Use this repository's controller and collector for MDIO effects. |

For phase (b), the lead owns `include/DP8382x/`, `src/PartTable.h`, shared operation/configuration and native integration, build registration, progress and the commit request. Agree the medium-aware validation, trust and refresh result contracts first. Assign independent literal portable tests to one implementer and the CLI, host fixture, runner and replay tests to the other. Keep delegated files disjoint. Add Doxygen with each working entry point. Update the API, variant, interface, optical fixture, feature coverage, CLI, runner, README and CHANGELOG alongside the behavior they describe. Preserve the existing `OperationResult` size contract for new feature results. [Shared contracts](../../prompts/COMMON.md) · [Coverage](../../prompts/FULL_COVERAGE.md)

### Entry checks

Windows x86-64, GCC 15.1.0, CMake 4.0.1, Ninja Release and Python 3.12.10.

```powershell
cmake --build build/p63-baseline --parallel 4
ctest --test-dir build/p63-baseline -R '^(p22_.*|cli_(processor_grammar|hil_campaign|hil_runner|control_transcript|pin_transcript))$' -j 3 --output-on-failure --no-tests=error -O build/p65-a-baseline.log
python -m unittest discover -s test -p test_p22_ledger.py -v
python tools/verify_ledger.py
python tools/verify_references.py
git diff --check
```

| Evidence layer | Phase (a) result |
| --- | --- |
| Host baseline | PASS. Release build current, 34/34 existing DP83822 and compiled CLI/runner CTests. `caps` on the compiled fixture with `--variant DP83822IF --mii` returned modes=15, interfaces=7, copper=1, fiber=1. Adding `--fiber` returned usage and exit 2 before setup. HF RMII leader, I MII and IF RGMII with `--fiber` also exited 2 at parsing. This reproduces the gap between declared capability and executing FX support. |
| Research and documentation | PASS. All 16 exact-part ledger tests, ledger and reference verification, and diff whitespace checks. These tests validate source records. |
| Portable/package consumers and SDK link | NOT RUN in phase (a). Runtime implementation and supported fiber link checks belong to the following phases of 65. |
| Remote CI and physical | NOT RUN. First-execution CI belongs to 71. No fixture was accessed. |

Phase (a) is complete. After the wrapper verifies this brief's checkpoint, phase (b) can begin with medium-aware admission, the forced FX profile and the ownership of CR2 across startup and replay.

## Phase (b) implementation

The wrapper verified clean `main` and `origin/main` at
`dd61354f24d2e3f81c6addfecec4c2844443f22b` before entry. The lead integrated
the public board and profile contracts, medium transitions, configuration,
link, SDK and test registration. Two implementation agents used the session
model for the stateful register procedures and for CLI and transcript replay.
One owned the optical helpers, maintenance refresh and independent word
vectors. The other owned the CLI, simulated fixture, runner and interruption
cases. The lead owns the checked commit request. Prompt 65 remains in progress.

Reopened the sibling declarations, implementation, CLI/examples, tests,
runner and AGENTS paths listed in the assessment above. All three siblings
were clean and their revisions matched the table. The implementation follows
their pure combination checks, output preservation and per-variant test
matrix. MDIO address selection, destructive reads and operation receipts
remain under this driver's existing controller and collector. No remote
workflow was present. Prerequisites were the completed 62 ledger, 63 identity,
reset and collector paths and 64 interface/clock owner. The SNLS505H section
4 grade distinction, tables 7-10/13 and 8-11/35/68/83/84, and SNLA437A
section 2.3.4 supply the numeric and observation decisions.

### Implementation and ownership

- `Config.h`, `DP8382x.h` and `src/DP8382x.cpp` separate the declared
  target, expected boot medium, strap-selected SD, board wiring, live CR2
  and verified software selection. Default copper startup keeps its strict
  mismatch checks. An explicit transition checks the prior selection beneath
  the controller lock, writes CR2[14], then reads back the full word. HARD
  relatches the board row before replay. A failed target or readback preserves
  the last available raw word and the effect/cleanup receipt.
- `DP8382xConfiguration.cpp` and `DP83822Fiber.cpp` implement the three
  assigned procedures. The FX profile owns forced 100/full at initialization
  and accepts half or full subsequently. The pure validator rejects AN,
  negotiation waits, pages, 10 Mbit/s and active crossover. Separate masks
  own SD polarity, the three FEF bits and the optical swing nibble. The
  configuration slot applies and verifies owned rows and replays them across
  reset. A read-only verification reports partial words and mismatches.
  The register policies for later copper diagnostics remain gated.
- Ordinary polling reads CR2, BMCR, PHYSTS and BMSR. The public result
  identifies the fixed indications as untracked. Foreground refresh separately
  samples FEFCR, guards the literal restart against CR2, releases the controller,
  waits for the application-specified interval and reads BMSR twice. The
  token-correlated snapshot retains both words and the force-link override.
  P4 timer polling cannot promote this evidence to a published link or
  application readiness. The native fixture exercises SDK reconciliation and
  both duplexes. The native CLI uses the stopped-owner route for refresh.
- The compiled fixture can vary declared medium, boot medium, strap medium,
  active CR2, SD wiring and the simulated optical input independently. CLI and
  runner tests check literal register writes, exclusions, preflight, state
  restoration and replay of edited records. The new campaign runs only with
  an admitted simulated IF/HF profile. The maintained API, variants, interface,
  fixture, CLI, runner, coverage, SDK fixture, README and changelog describe
  the resulting behavior.

### Local reproduction

Windows x86-64, GCC 15.1.0, CMake 4.0.1, Ninja Release, Python 3.12.10.
Use the existing process-local safe directory for the pinned SDK on native
host builds. The real P4 build also used the exact project safe directory,
the verified SDK clangd copy and ccache path recorded in the prompt 64 report.
All three ESP-IDF projects were built through the repository wrapper.

```powershell
cmake --build build/p63-baseline --parallel 5
ctest --test-dir build/p63-baseline -j 4 --output-on-failure --no-tests=error
cmake --build build/p64-ubsan --parallel 3 --target dp8382x_fiber_tests dp8382x_identity_tests
ctest --test-dir build/p64-ubsan -V -R '^p22_(fiber_operations|identity_.*)$' --no-tests=error
cmake --build build/p60-tests --parallel 4 --target dp8382x_native_host_tests dp8382x_native_host_100hz_tests dp8382x_native_host_333hz_tests dp8382x_native_cli_tests
ctest --test-dir build/p60-tests -R 'native_factory|native_cli_' --output-on-failure --no-tests=error
python -m unittest discover -s test -p 'test_*.py' -v
python tools/check_doxygen.py
python tools/verify_ledger.py
python tools/verify_references.py
python scripts/generate_version.py check
git diff --check
scripts/idf.cmd -C test/esp_idf/adapter_link -B C:/esp/build/dp8382x-loop/64l -D IDF_TARGET=esp32p4 -D SDKCONFIG=C:/esp/build/dp8382x-loop/64l/sdkconfig -D DP8382X_FIXTURE_VARIANT=DP83822IF build
scripts/idf.cmd -C examples/esp_idf/basic -B C:/esp/build/dp8382x-loop/56b build
scripts/idf.cmd -C examples/esp_idf/owner -B C:/esp/build/dp8382x-loop/56o build
```

The registered literal suite exercises 12 grade/interface-role/duplex profiles,
all 16 swing codes, all eight FEF combinations, both SD polarities, both
software-selection directions and all five reset choices. Cancellation,
strict budget equality, target/release failures, incomplete readback and
both samples from a fixed or latch-low BMSR are covered. Additional transition
tests inject every cut in the guarded CR2 transaction, failed release and
a corrupted readback. Review phase (c) should independently trace admission,
effect accounting, initialization tails, polling, native publication and
artifact interpretation against the original tables.

| Evidence layer | Phase (b) result |
| --- | --- |
| Host and replay | PASS. Full portable Release passed 639/639 in 172.55 s (build/p65-b-verified-host.log). Both Release and UBSan trap passed all 13 optical/identity CTests including 13,765 executing checks in the optical suite. The CLI/runner selection passed 7/7. A 57-exchange IF/RMII interruption tape covered 4,893 field mutations and 31 interrupted prefixes, including loss of the restart terminal. The full compiled interruption suite passed all 11 tests. |
| Python and documentation | PASS. Standalone Python ran 305 tests with 66 fixture-dependent skips. Doxygen generated 305 pages and rejected both negative fixtures. Ledger, reference, generated version and diff checks passed. |
| Portable / package consumers | PASS. Two tests-OFF consumers in `build/p63-consumer`. An independent application in `build/p65-b-export` linked against 33 byte-checked source-package inputs with tests OFF. It checked the forced half profile, I rejection and the literal 976 mVpp code. |
| Pinned native host | PASS. 23 factory and CLI CTests against pinned ESP-IDF v6.1 at `fff9895c82d744c7237be8847347bdd1b07c6643`. Both optical grades ran start and timer observations with fixed-high bits. No write appeared in their trace. SDK AN remained disabled, published link stayed down and application admission remained closed. |
| SDK link | PASS for the IF RMII leader adapter with board execution disabled. The dirty `dd61354` image is 438848 bytes, SHA-256 `366b7856e0e8af771487a2a70a8a4690f64742c74a39fcd9707c48ec6d0303b4`. The basic and owner DP83826I P4 CLI examples also linked, 757488 and 635904 bytes respectively. |
| Remote CI | NOT RUN. First-execution remote CI belongs to prompt 71. |
| Physical | NOT RUN. Both grades need the Q14 module, wiring, duplex, path-loss and return traces, FEF peer observations and per-code measurements. FX/RGMII remains source-gated. |

## Phase (c) review of explicit refresh

The wrapper verified the implementation at `23a093232da54eed2e4b9d048675f2d21b4d44f4`. Two parallel read-only reviewers examined the core restart and the CLI campaign in the diff from `dd61354`. SNLA437A §2.3.4 requires the restart before sampling BMSR. SNLS505H table 8-30 identifies the command. The application supplies the settling interval. The sibling revisions and conventions in the phase (a) table still match the clean reference checkouts.

The compiled IF/RMII campaign accepted three altered sample timestamps with a genuine token and unchanged BMSR words. Values of 0, 46,061 and 50,080 µs all replayed as PASS. The recorded admission and 1,000 µs wait put the earliest possible sample at 46,062 µs. The terminal timestamp and simulated clock lag put its latest bound at 50,079 µs. Replay now carries the matching admission timestamp into the terminal record and checks both bounds and the exclusive deadline. The cached sample command may run later. A timing failure retains its own primary verdict through profile verification.

On Windows x86-64, the focused regression below reproduced all three false positives before the fix. It passed after the fix, including the interval boundaries and deadline equality. The Release fixture and portable optical test built in `build/p63-baseline`.

```powershell
python -S test/test_hil_campaign.py --fixture build/p63-baseline/test/cli/dp8382x_cli_fixture.exe --work-dir build/p63-baseline/test/cli CompiledCampaignTests.test_optical_sample_time_belongs_to_the_refresh
```

Release CTest passed 5/5 in 155.70 s with the selection `^(cli_(hil_(campaign|interruptions|soak)|fiber_transcript)|p22_fiber_operations)$`. Standalone Python discovery ran 306 tests with 67 fixture-dependent skips. Reference verification passed for 29 vendor payloads, 27 extracts and 2,584 local links. The tracked diff passed its whitespace check.

At the end of that slice, the core reviewer identified a separate discrepancy in `DP8382x::_retainEvidence`. An attempted PHYRCR restart with a valid receipt certifying zero effect invalidated link and marked counter and interrupt evidence discontinuous. The following review reproduced it with primed history. Portable/package consumer, SDK link, remote CI and physical checks were NOT RUN in the earlier slice.

## Phase (c) review dispositions

On 2026-11-30 the wrapper admitted clean `main` at `3043d85245ec1e90a1da154310c3d89e585bf1a9`, equal to `origin/main`. Two fresh, parallel read-only reviewers used the session's high-reasoning model for the stateful core and the GPIO, native and CLI paths. They reviewed the implementation since `dd61354`. The lead reproduced their findings, integrated fixes and checked the resulting diff. The three phase (a) sibling revisions and their validator, dispatch, test, CLI and runner conventions were rechecked. Each sibling remained clean.

| Finding | Reproduction and disposition |
| --- | --- |
| Rejected optical restart interrupted history | Primed the ordinary link cache, a MISR1 event (`0400`), three false carriers and seven RX errors. At the PHYRCR write, an attempted timeout certifying zero effect marked history stale and counts discontinuous. The matching CR2 guard also lost its board proof. A callback declining all frames could likewise prevent immediate retry. The refresh owner now uses the audited command receipt. A definite rejection preserves the prior evidence and admits another refresh. Possible, accepted and malformed writes retain discontinuity and any cleanup debt. A failed CR2 read still withdraws board proof. The regression also checks cancellation, release failures, partial BMSR samples and a separately admitted restoration with the original error retained. |
| Medium selection could strand an interface change | On IF with copper/MII boot and an FX/RMII leader target, initialization consumed 17 preflight frames. With 51 total frames it could change CR2 before discovering insufficient budget. Selection now reserves the guarded update (3 frames), interface procedure (26), forced profile (6), and any owned replay. A 52-frame budget completes the transition. At the exclusive deadline, 35 remaining frames, 15 callbacks, an 11 µs wait and 2 µs clock allowance are reserved before the write. Equality leaves CR2 and RCSR unchanged. One additional microsecond passes on the simulated bus. |
| Copper-only MII isolation reached FX | The reviewer's compiled IF/MII fixture accepted compatibility flag 32 and wrote CR2 = `4088`. SNLS505H table 8-11 limits CR2[3] to 100BASE-TX half duplex and 10BASE-Te. On FX the request now fails before any callback. Applying other compatibility fields preserves a pre-existing bit 3. |
| Optical cache and GPIO1 ownership | An uninitialized FX cache advertised change tracking, and a later optical poll lost the acquisition start, change count and stale recovery. Both media now share the timestamp and transition bookkeeping. FX remains untracked from bind, including failed initialization and fixed-high timer samples. GPIO1 tests cover both acquisition orders, a conflicting board-declared output, HARD relatching SD onto a former clock output, and recovered-clock rejection. |

The source check covered SNLS505H §7.4.4.2 and tables 8-11, 8-30, 8-35, 8-68, 8-81 and 8-83, and SNLA437A §2.3.4. The reviewers traced copper admission, identity/strap checks, forced duplex, selector and target effects, OP-9, timer publication and saved CLI records. The reviewed public behavior is documented in the API and interface guides and header. README, CHANGELOG and the CLI, runner and fixture guides keep their existing commands and physical limits. [SNLS505H](../../reference/source/TI-DP83822-SNLS505H.pdf) · [SNLA437A](../../reference/source/TI-DP83822-Troubleshooting-SNLA437A.pdf)

### Review checks

Windows x86-64, GCC 15.1.0, Ninja Release, CMake 4.0.1 and Python 3.12.10. All working-tree receipts below apply to the changes on the dispatch SHA. The optical regressions are registered under `p22_fiber_operations` and `cli_fiber_transcript`. The initial failures are retained in `build/p65-c-before.log` and `build/p65-c-combined-before.log`.

| Layer | Command and evidence |
| --- | --- |
| Portable Release and CLI | PASS. `cmake --build build/p63-baseline --parallel 5` followed by `ctest --test-dir build/p63-baseline --output-on-failure --no-tests=error -j 4` passed 639/639 in 167.39 s, including copper/family, optical, CLI and replay suites. The IF/MII CLI now rejects compatibility flag 32 with 12 batches and 27 frames before and after. See `build/p65-c-final-release.log`, `build/p65-c-optical-release.log` and `build/p65-c-isolation-cli.log`. |
| UBSan trap | PASS. Built `dp8382x_fiber_tests` and `dp8382x_identity_tests` in `build/p64-ubsan`. CTest selection `^p22_(fiber_operations\|identity_.*)$` passed 13/13. The optical executable ran 14,507 checks. See `build/p65-c-ubsan.log`. |
| Pinned native host | PASS. Rebuilt the four native host/CLI targets from phase (b). CTest selection `native_factory\|native_cli_` passed 23/23 in `build/p60-tests`, including both grades, timer/readiness and three tick rates. See `build/p65-c-native.log`. |
| Portable and package consumers | PASS. Rebuilt `build/p63-consumer`, 2/2 CTests. Copied and byte-checked 33 current source-package files separately with tests OFF and ran the exported application, 1/1. See `build/p65-c-consumer.log` and `build/p65-c-export/test.log`. |
| ESP-IDF link | PASS. P4, pinned v6.1 `fff9895c82d744c7237be8847347bdd1b07c6643`. Ran `scripts/idf.cmd -C <project> -B <directory> build` for the three phase (b) projects and directories. IF/RMII leader adapter, board execution disabled, 439248 bytes, SHA-256 `4b1c9e7f5efe3e8ae6b358d4dbb0a99e2c373234b34f71d7e9b28ab787c43bf0`. The basic and owner CLI images linked at 757888 and 636304 bytes. Logs are `build/p65-c-sdk-{64l,56b,56o}.log`. |
| Python, docs and ledger | PASS. Standalone discovery ran 306 tests, including 67 fixture-dependent skips. Doxygen checked 305 HTML pages and both negative fixtures. Reference verification checked 29 payloads, 27 extracts and 2,586 local links. The ledger and generated version checks passed. See `build/p65-c-python.log`, `build/p65-c-references.log` and `build/p65-c-doxygen.log`. |
| Remote CI | NOT RUN. First execution reserves remote CI for prompt 71. |
| Physical | NOT RUN. Q14 still needs identified IF and HF modules, wiring and polarity, both duplexes, path loss/return, peer FEF observations and swing measurements. FX/RGMII applicability remains open. |

Phase (c) is complete. Phase (d) starts by confirming the wrapper's commit and synchronization receipt for these checked files. The full prompt remains in progress.

## Phase (d) final verification

On 2026-11-30 the wrapper recorded `main` equal to `origin/main` at `e943a313b33b4a50eda612059f39410c508a4d98` at 00:18:01 Prague time. The parent, commit title and all 13 changed paths matched the phase (c) request. The index and worktree were clean for the final builds. Two fresh read-only reviewers checked the portable acceptance cases and the SDK, CLI and fixture evidence in parallel. Both found the documented software scope covered. The lead checked the test registrations, original TI PDF hashes and tables, replay receipts and linked images. The three clean sibling revisions still matched the phase (a) source table.

The `fiber-mode` tests exercised both grades on MII, RMII leader and RMII follower in both forced duplexes. They covered strap and software selection, reset and restoration, and the bounded maintenance restart with two collector reads. Ordinary polling left optical link untracked. `fiber-fault` covered all eight combinations of force-link, FEF generation disable and FEF detection disable. `fiber-drive` exercised all 16 LDCTRL settings while preserving the copper fields. [Procedure matrix](../../feature-coverage.md#dp83822if-and-dp83822hf-optical-operation)

### Final local results

Windows x86-64, WinLibs GCC 15.1.0, CMake 4.0.1, Ninja 1.12.1 and Python 3.12.10. Reproduction uses the phase (b) commands and build directories. The logs below are under `build/p65-d/`.

| Evidence layer | Result on the synchronized commit |
| --- | --- |
| Portable host and CLI | PASS. Reconfigured and built `build/p63-baseline` as Ninja Release with tests ON. Full CTest with `-j 4 --output-on-failure --no-tests=error` passed 639/639 in 172.05 s, including the copper/family, optical, CLI, campaign and interruption regressions. See `release-ctest.log`. |
| UBSan trap | PASS. Rebuilt the optical and identity targets in `build/p64-ubsan`. All 13 selected CTests passed. The optical suite executed 14,507 checks with zero failures. See `ubsan-ctest.log`. |
| Offline campaign replay | PASS. Ran `run-fixture --suite campaign --case fiber-refresh` on the compiled host fixture for IF/RMII leader, copper boot without SD wiring, and HF/RMII follower, optical boot with SD. Each captured 23 commands and passed `verify-artifacts` against its saved transcript. The fixture identity was explicitly simulated. See `replay/dp83822if.json` and `replay/dp83822hf.json`. |
| Portable and source-package consumers | PASS. Both tests-OFF consumers in `build/p63-consumer` passed. A fresh export copied and byte-checked 33 tracked files. Its separate tests-OFF application built and passed 1/1 from `export/out`, exercising forced half duplex, I-grade rejection and the 976 mVpp code. See `consumer-ctest.log`, `package-files.log` and `package-ctest.log`. |
| Native host, pinned SDK | PASS. Rebuilt the four phase (b) native test targets and ran the factory and CLI selection in `build/p60-tests`, 23/23 passed. IF and HF on RMII leader exercised both duplexes. Fixed-high status inputs at SDK start and on timer polls produced reads only and kept published link down and readiness closed. See `native-ctest.log`. |
| Python and documentation | PASS. Standalone discovery ran 306 tests with 67 fixture-dependent skips. Doxygen checked 305 HTML pages and rejected both negative fixtures. Ledger, version, reference integrity and diff whitespace checks passed. See `python-discovery.log`, `doxygen.log`, `ledger.log`, `version.log` and `references.log`. |
| Remote CI | NOT RUN. The first-execution CI checkpoint is prompt 71. |
| Physical | NOT RUN. Q14 is pending for each of the 12 IF/HF interface-role/duplex rows above. It requires identified modules, SD wiring and polarity, independent DUT/peer observations of RX/TX loss and return, FEF and force-link behavior, and measured swing for each claimed code. FX/RGMII applicability remains open on both grades. [Fixture requirements](../../hardware-validation.md#dp83822if-and-hf-optical-fixtures) |

### ESP32-P4 image links

**PASS.** The project wrapper `scripts/idf.cmd` rebuilt all three P4 images against ESP-IDF v6.1 commit `fff9895c82d744c7237be8847347bdd1b07c6643`. Each generated identity header recorded the full tested SHA and a clean tree. The SHA was present in every binary and ELF. The adapter's board-execution flag was false and both examples had board readiness disabled. `identity-hashes.log` records binary and ELF hashes alongside the identity. The three wrapper logs are `sdk-64l.log`, `sdk-56b.log` and `sdk-56o.log`.

| Linked image | Bytes | SHA-256 |
| --- | ---: | --- |
| DP83822IF RMII leader adapter | 439248 | `93cf9779fab0e3f5ab379ad245fff25cc558fc6e9657611892ab017217a7b0c0` |
| DP83826I basic CLI | 757888 | `6bd6d6e132e860585144c56f3c392f849271027dcb1146db8bfd9601ec61a16a` |
| DP83826I owner CLI | 636304 | `adba0606000112e34b1a52e587bb892a6aba6ae3313ea2842846e4d683a28d70` |
