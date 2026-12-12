# 80 — Final implementation and qualification claims

**Prompt 80 COMPLETE. Execution set PARTIAL.** The portable driver admits nine board-declared parts.
The host, portable-consumer and ESP32-P4 link evidence below covers the
implemented procedures. Full original I/E and DP83825I software coverage still
has source dependencies. No physical case has run on any part. Prompts 72 and
73 remain BLOCKED.

## Revisions and scope

On 12 December 2026 the wrapper verified clean `main` equal to `origin/main`
at `5a0890d31e8f8a875c34cdccc7edcd3c281426ea` (02:01:33 local).
The original implementation base is `5e148fffde074b85fadc15d8ff66fe2c77111036`.
The 79 closeout diff against `3c1291d491eee7d2451d64d5c4c8d4c5d0805b73`
contains precisely the requested report and progress row. Both are excluded
from source packages. Prompt 78 closed 12 software and two documentation
findings. Prompt 79 closed 12 further findings. The fixed behavior and tests
are present at entry. [Silicon acceptance](78-review-silicon.md#phase-d-acceptance)
and [ownership and runner acceptance](79-review-ownership-evidence.md#phase-d-acceptance).

The lead owns the final claims, guide corrections and progress. Two fresh,
read-only reviewers used the session model in parallel to trace cross-file
evidence. One checked part admission, gates and the fixture inventory. The
other compared the actual package members, image identities and application
boundaries. The lead checked their findings against the part table, ledgers,
guides, archive and local receipts. No ledger procedure is assigned to stage 80.

## Software and source decisions

The [admission table](../../variants.md#software-admission) agrees with
[the part profiles](../../../src/PartTable.h) and [identity tests](../../../test/identity.cpp).
Original DP83826I/E rev 1 and AI/AE rev 4 support copper MII/RMII in BASIC
and ENHANCED. DP83825I rev 0 supports copper RMII with the declared clock
role. DP83822I/H/IF/HF rev 0 support copper MII/RMII/RGMII. IF/HF also
admit forced 100BASE-FX half/full on MII/RMII. The P4 adapter admits the MII
and RMII profiles. The board supplies the suffix, medium and wiring.

`python -B tools/verify_ledger.py` passed on the entry ledgers. Original
I/E has 97 registers (79 detailed and 18 opaque), 52 procedures and 35
features. AI/AE has 79 detailed tables, 52 procedures and 27 ordered EEE
writes. DP83825I has 101 tables, 570 fields and 33 procedures. DP83822 has
142 tables, 31 procedures and 28 scoped write steps across four declarations.
The [single coverage matrix](../../feature-coverage.md) maps typed operations
and CLI routes to executable tests and individual gates. Its 87 primary
feature/procedure rows were joined to 96 executing tests in the
[coverage audit](55-regression-coverage-portability.md). The counts describe
the inventory and include restricted branches.

| Public-source disposition | Implemented behavior and independent evidence |
| --- | --- |
| Adopt the documented vendor MMD transaction. | The core emits whole Clause 22 selector words `001F` and `401F` for vendor DEVAD 31. The native owner serializes the whole batch. The pinned SDK header probe reproduced 192 partial-control hazards over 256 control and 16 data vectors. [TI core catalogue](../../reference/library-ti-core.md), [literal transaction tests](../../../test/mmd.cpp), [SDK source disposition](../../reference/library-sdk.md). |
| Correct the TI RTOS reset and LED fields. | The RTOS reset poll uses a mask as an address. The original HARD owner writes `1F=8000` and polls register `1F`. SNLS647I table 8-85 places LED1 at shift 4 and LED3 at 12. The pin owner uses those positions on the original part. Repeated SDK copies share that vendor defect. [Reset tests](../../../test/reset.cpp), [pin tests](../../../test/pins.cpp), [TI feature comparisons](../../reference/library-ti-features.md). |
| Reject inference across grades and register spaces. | Shared ID words do not identify ordering suffixes. TI/Linux names alone grant no additional declarations. DP83825I uses its own CDCR `8000` manual cable trigger and forced PHYSTS decode. Original and A DP83826 require vendor 31:030E=`4A40` at initialization. The ordinary original write policy excludes arbitrary opaque recipe words. [Family comparisons](../../reference/library-family.md), [DP83825I vectors](../../../test/p25_diagnostics.inc), [forced-mode and cable review](78-review-silicon.md). |
| Retain unresolved observations. | Original RECR width/threshold and EEE printed-address versus wire interpretation, hard-reset resampling, original SFD route and optical FX/RGMII each retain their own source or measurement condition. No measured wire offsets, latencies, calibrated distances or electrical limits are available. [Source catalogues](../../reference/library-evidence.md), [field and procedure ledgers](../../registers/README.md), [measurement cases](../../hardware-validation.md). |

## Local evidence and application boundary

Windows x64, GCC 15.1.0, CMake 4.0.1, Ninja 1.12.1 and Python 3.12.10.
The following build results belong to the clean prompt 79 implementation
at `3c1291d`. The two closeout paths and the present guide edits change no
library sources, declarations, SDK inputs, CLI grammar, tests or build rules.

| Layer | Command, result and limit |
| --- | --- |
| Host driver, CLI and offline runner | **PASS, 656/656.** Release configure/build and CTest in `C:/esp/build/dp8382x-loop/local-verification/host`, wrapper receipt `20261212-015400-acceptance-66100`. The test targets enable strict warnings and Release-active checks. Tests cover selector words, partial reads/writes, collision preflight drift, malformed CLI input, selftest deadlines, terminal delivery and restoration. The 79 runner probes also exercised stalled close, fabricated case verdicts, mixed-up strap roles and temporary overrides on compiled or injected transports. [Cases and commands](79-review-ownership-evidence.md#phase-c-checks). |
| Host sanitizer and pinned SDK host build | **PASS, 196/196** selected Release UBSan trap tests in `build/p79-d/ubsan` and **411/411** CTest registrations in `build/p76-b2-tests/pinned`. Seven registrations directly run the pinned driver test executable with simulated OS/controller callbacks. The build also exercises adapter, example, UART, CLI and Python checks, including cross-entry locking and withdrawal of SDK link agreement. [CTest filters and targets](79-review-ownership-evidence.md#driver-fixes-and-checks). |
| Portable and package consumers | **PASS.** `python -B test/check_ci_consumers.py test/consumer build/p77-b-noexceptions` ran both tests-OFF checkout consumers. `tools/check_package.py --consumers` on the accepted archive built and ran the extracted portable application and the relocated installed `find_package` owner. Ordinary C++17 consumers need CMake, a build tool and compiler. The checker disables Git/Python/Doxygen discovery and package registries and uses isolated source and install roots. The archive carries the license, headers, portable/SDK sources and examples. Vendor payloads, research reports, HIL results and development tests stay outside. [Package guide](../../packaging.md), [distribution checker](../../../tools/check_package.py). |
| P4 checkout and package links | **PASS, 3/3** on ESP-IDF v6.1 `fff9895c82d744c7237be8847347bdd1b07c6643`, RISC-V GCC 15.2.0. `scripts\idf.cmd` linked the board-disabled checkout basic and raw owner for `esp32p4` (builds `76bb` and `76bo`). Their BINs are 800,992 and 675,936 bytes and embed `3c1291d… / clean`. The same accepted package linked the extracted basic example from 20 exported units with `unknown / unknown` Git identity, 800,928 bytes. The lead rehashed the four retained checkout BIN/ELF files and checked their embedded full revision against `build/p79-d/checkout-identities.json`. [Full digests, extraction and SDK commands](79-review-ownership-evidence.md#phase-d-acceptance). |
| Application | **PASS** for simulated ownership and linked application paths. The basic application owns netif and DHCP. The raw owner registers the RX callback while stopped, copies admitted frames, frees SDK RX buffers and retains its TX buffer through the synchronous transmit call. It uses four 1,518-byte slots per direction. SDK acceptance provides a queue receipt. Physical frame delivery, local IP traffic, master cycle time and servo response are **NOT RUN**. Power delivery belongs to the board. [Raw application](../../../examples/esp_idf/owner/main/FramePort.h), [session and frame contract](../../ethercat-integration.md), [board gate](../../esp32p4-board.md). |

## Hosted CI identity

**PASS only at `9dbea9972dc41058bcfbad81177cd6cb1544c27b`** on 4 December
2026, Ubuntu 24.04, push run 47338367682, attempt 1. All six jobs reached
success. Prompt 80 remote CI is **NOT RUN**. The workflow retains push,
pull request and manual triggers. [Original run](https://github.com/janhavelka/DP8382x/actions/runs/47338367682).

| Hosted job | Terminal evidence |
| --- | --- |
| GCC 13 Release and pinned SDK host | PASS, 1,055 ordinary CTests, 11 compiled Python registrations and two standalone tests-OFF consumers. [Job](https://github.com/janhavelka/DP8382x/actions/runs/47338367682/job/145059472516) |
| Clang 18 ASan/UBSan | PASS, 454 selected registrations and three standalone consumer cases. [Job](https://github.com/janhavelka/DP8382x/actions/runs/47338367682/job/145059472499) |
| Clang 18 TSan | PASS, 454 selected registrations and three standalone consumer cases. [Job](https://github.com/janhavelka/DP8382x/actions/runs/47338367682/job/145059472416) |
| Documentation and Python | PASS, strict Doxygen, reference/PDF/ledger/version checks, 292 Python passes and 78 expected discovery skips. [Job](https://github.com/janhavelka/DP8382x/actions/runs/47338367682/job/145059472542) |
| Extracted and relocated consumers | PASS, both consumers on the 174-file CI archive. [Job](https://github.com/janhavelka/DP8382x/actions/runs/47338367682/job/145059472641) |
| ESP32-P4 firmware and package | PASS, checkout basic, owner and adapter fixture plus extracted basic. Three checkout BIN/ELF pairs had verified digests. [Job](https://github.com/janhavelka/DP8382x/actions/runs/47338367682/job/145059472016), [firmware artifact](https://github.com/janhavelka/DP8382x/actions/runs/47338367682/artifacts/15843706151) |

The [CI report](71-ci-checkpoint.md) retains the three earlier runs with
failures, their fixes, and the local extracted-SDK activation timeout.
Later changes include retained typed result delivery, P4 link-observation
reasons, shared reset admission (76), calibration recovery (77), PHY
reset/mode/ALCD and SDK agreement fixes (78), and collision, link drift and
runner verdict/restoration fixes (79). The Windows checks above cover the
later implementation. A hosted result for that implementation is outstanding.

## Open decisions and owners

| Dependency | Owner and next evidence |
| --- | --- |
| Original I/E software closure (28 PARTIAL, 36 and 56 BLOCKED) | TI/exact-part review and the power, pin, interface and electrical owners need safe 0428 deep-power composition/exit, SMI and clock readiness, per-pin activation/clock mux, IOCTRL, legal RX gain and COUNT100 composition/stop. The original SFD detection reference to reserved RXFCFG1[13] needs exact-part TI clarification. After clarification, implement each admitted branch and run its literal failure, stop and restore tests. The A-family has its own field gates, including the Strap11/FLD EMC conflict. [Primary return to owners](36-primary-feature-closure.md), [E qualification](56-e-support.md), [A-family gates](../../registers/dp83826a-procedures.json). |
| DP83825I software closure (61 BLOCKED) and DP83822 limits | TI/variant owners need the 000C/MISR1 enable relationship, CDCR[14] completion and recovery, and independent DSP encodings/ranges on DP83825I. Recheck with `p25_events` and `p25_diagnostics` after exact-part clarification. DP83822 retains deep-power recovery, opaque restoration and FX/RGMII applicability gates. [DP83825I disposition](61-p25-feature-closure.md#phase-d-final-disposition), [DP83822 dispositions](../../feature-coverage.md#dp83822-reset-and-source-dispositions). |
| First physical case (72 BLOCKED, **NOT RUN, 0 cases**) | Fixture owner must identify and electrically verify the as-built ESP32-P4NRW32X/DP83826IRHBR assembly, rails, pin map, straps, clock and reset, then match the basic image and reset-silent console, peer and cable. Grant the exact cold-boot, MDIO and network actions. Capture power through first MDIO and request 1. Rev 1 ENHANCED copper RMII, address 0 and ID `2000:A131` are expectations. There is no physical pass or failed board trace. Remaining 72 decisions are Q5/Q10/Q11/Q13/Q14/Q15, including separate IF/HF optical fixtures and a DP83825I RMII-role fixture. [First physical run](../../hardware-validation.md#first-physical-run), [72 disposition](72-hw-link-campaign.md). |
| Feature and timing cases (73 BLOCKED, **NOT RUN, 0 cases**) | After cold boot, the fixture owner must release all affected LEDs and authorize a replayable Q4 acquisition, common blink change, decoded MDIO and restoration. The stock runner has no Q4 selector. Use the specified direct and MMD entry words, readback and separate restoration result. Its 13 decisions are Q1–Q4, Q6–Q9, Q12 and Q16–Q19. They cover separate EEE wire/peer trials, LPI, WoL, pins, cable/loopback, counters, FLD and compliance. No physical measurements exist for these or the six 72 decisions. [Q4 protocol](../../hardware-validation.md#q4-ledcr-comparison-and-restoration), [case fixtures](../../hardware-validation.md#exact-part-decision-cases), [73 disposition](73-hw-feature-campaign.md). |
| Native teardown and application qualification | SDK/adapter owner needs a public pre-handoff RX fence before freeing live driver/glue/context. Keep them through boot. Reproduce both pre-callback cases with `ctest --test-dir build/p76-b2-tests/pinned -R '^pinned_driver_.*_rx_lifetime$' --no-tests=error --output-on-failure` before evaluating a new route. Q13 under load needs its own grant and trace. The network/controls owners need an identified local peer for packet delivery and a separately scoped master, timing instruments and load for cycle/servo measurements. [RX lifetime gate](../../esp-idf.md#rx-lifetime-gate), [application scope](../../ethercat-integration.md). |

## Phase b checks and guide changes

The source and package reviews used current siblings read-only. Each had
clean `main` tracking `origin/main` when inspected.

| Peer revision | Sources reopened and convention applied |
| --- | --- |
| TCA9548A `373a75dde44a6db441fac439d12174623de5263f` | `tools/check_package.py` checks exact bounded members and an extracted consumer. `tools/test_hil_artifacts.py` checks transcript hashes, complete firmware identity and failed finalization. DP8382x compares Git blobs and replays its TXT/JSON pair with its own failure precedence. |
| TMP1x2 `0d5b1ab0858db48cb7ce5210097498e2b95461ca` | `tools/check_doxygen.py`, `CMakeLists.txt`, `test/variants/test_variants.cpp`, public `TMP1x2.h`, `src/TMP1x2.cpp`, `examples/common/Tmp1x2Cli.cpp` and `tools/hil_tmp1x2_runner.py`. Use rendered API checks, executing variant registrations and explicit model/firmware identity. DP8382x uses exact PHY profiles and public-header Doxygen inputs. |
| SCD41 `0876d838c6289d52a5bbf91926ba69bd26fce622` | `tools/check_target_package_consumer.py` safely extracts an isolated package, executes its host consumer and distinguishes target linking. DP8382x applies that distinction to portable CMake and native ESP-IDF/P4. The peer's PlatformIO and Arduino S2/S3 targets are outside this project's support. |

Peer and project agent instructions, `library.json`, generated version 0.1.0,
manifests, CMake export rules, workflow definitions, CLI command/help table,
runner and pinned launcher were checked. The device guide now describes the
shipped initialization, diagnostics and collector. The feature guide points to
current family admission and the EtherCAT guide labels the clock direction as
an example requirement. README, CHANGELOG, API/Doxygen, architecture, variant,
testing, package, hardware and contributing guides already match those limits
and commands. The ledger, vendor payloads and notices have no content edits.

Local logs are in `build/p80-b`. Reproduce from the repository root.

- **Archive identity.** The prompt 79 archive, SHA-256 `daf91c71ddb99a6343964c53617122f64e8cf13437ef4660cdeed139c60ac988`, correctly failed exact-HEAD validation at the new revision. `git archive --format=tar.gz -o build/p80-b/entry.tar.gz HEAD` followed by `python -B tools/check_package.py build/p80-b/entry.tar.gz` **PASS**, 992,838 compressed bytes, SHA-256 `2a8406573261ba5b7e4784ee729db3203bf68f11b0b05371b32f5961e52d3722`. All 194 member paths, types, modes and contents (174 files) matched the 79 archive. These are entry archives. The three edited guides ship in the next package.
- **Draft portable package.** `python -B build/p80-b/draft_consumers.py` validated the entry archive, overlaid only the three corrected guides and used the existing package checker to execute extracted and relocated consumers. Both **PASS**. Verify the commit-stamped archive after the wrapper checkpoints the guides.
- **Offline protocol.** `python -B -m unittest discover -s test -p test_hil_protocol.py` and the same command with `test_hil_artifacts.py` passed **16/16** and **12/12** respectively. No live serial endpoint was used.
- **SDK header.** `python -B tools/probe_sdk_mmd.py C:/esp/v6.1/esp-idf/components/esp_eth/include/eth_phy_802_3_regs.h --compiler gcc` **PASS**, pinned header blob `e9091f63a39ac1861bb043b5f25373cbb0d749f0`.
- **Standalone adapter fixture.** A fresh ESP32-P4 link at `5a0890d / dirty` **PASS** for the default DP83826E declaration, version 0.1.0, with `runBoardFixture` false. The dirty identity records the guide edits. The BIN (467,280 bytes, SHA-256 `ccdf8b9c169f9eec02ce48430b1c955c8b6baa97f438b349f7160103cc1b7480`) and ELF (8,264,060 bytes, SHA-256 `dcf9dd5220b5a061cff5bd87f86394765210b66afab0ad3b7d1de678eca89e89`) both contain the full entry SHA. The embedded ELF digest and appended image digest matched. This fixture was linked separately from the three prompt 79 images. The build used the pinned Windows SDK launcher, cached esp-clangd on the child PATH and process-local Git directory settings.
- **Documentation and metadata.** `python -B tools/check_doxygen.py` **PASS**, 328 HTML pages and five rejected negative fixtures. `python -B scripts/generate_version.py check` **PASS** for the public header, CMake version and SDK manifest. The ledger check above passed for all four maps.

To reproduce the adapter fixture link, run the pinned launcher from the checkout.

```powershell
scripts\idf.cmd -C test/esp_idf/adapter_link -B C:/esp/build/dp8382x-loop/80bf --no-ccache -D IDF_TARGET=esp32p4 -D SDKCONFIG=C:/esp/build/dp8382x-loop/80bf/sdkconfig build
```

`python -B tools/verify_references.py` **PASS** for all 29 vendor artifacts,
27 text extracts and local Markdown paths. The phase b check also resolved
the report's heading links against their destination headings. Whitespace
passed for the guide edits, progress row and new report.

## Phase c independent review

The wrapper synchronized `41eef59f5067e2f050ef66bcbba78ba37940894a` at
02:12:36 local on 12 December. The commit contained the five requested paths.
Two fresh read-only reviewers used the session model for cross-file checks.
The silicon reviewer traced the identity, replay and diagnostic claims through
the driver and checked the 19 physical decisions. The integration reviewer
compared the host registrations, package, SDK and CI receipts with the report
and checked application ownership. The peer revisions matched the phase b
table. The lead verified five findings and made these corrections.

- The device guide distinguishes the board declaration from the revision read
  from the PHY, places link replay before interface replay and final power
  policy after IRQ, and assigns loopback and BIST dwell and stop to the
  application. [Identity checks](../../../src/DP8382x.cpp),
  [restoration order](../../initialization.md), [loopback](../../loopback.md)
  and [BIST](../../bist.md).
- The host row identifies the 411 registrations in the pinned SDK build.
  The teardown entry gives the command for its raw and glue RX lifetime
  cases. Both passed on the retained prompt 79 binaries. They reproduce
  the pre-callback lifetime hazard. [Test registration](../../../test/esp_idf/CMakeLists.txt).

On Windows x64, the following commands verified the synchronized phase b export.

```powershell
git archive --format=tar.gz -o build/p80-c/DP8382x.tar.gz HEAD
python -B tools/check_package.py build/p80-c/DP8382x.tar.gz --consumers --work-dir build/p80-c
```

**PASS.** The checker matched all 174 files and their directories to
`41eef59`. The archive was 992,871 bytes, SHA-256
`3b9bdf2acfb3ac062fd854955d22f55bb65daae8b8b90518fc6216bdd89c4bb2`.
Only the device, feature and EtherCAT guides differed from the phase b entry
archive. The extracted and relocated consumers built and ran with the
Windows toolchain above. After the review fixes, `python -B
build/p80-c/draft_consumers.py` overlaid the revised device guide on the
verified export and both consumers passed again.

## Phase d acceptance

The wrapper verified clean `main` equal to `origin/main` at
`2b5dcdfa7e8040cfe96ebf763b4f9bedf6092eea` at 02:21:57 local on
12 December 2026. The comparison showed zero commits ahead or behind. The
accepted commit contains the three requested paths and all five phase c
corrections. Changes since the prompt 79 acceptance are confined to guides,
reports and progress. The two phase d closeout files are excluded from the
source archive.

| Evidence layer | Final disposition |
| --- | --- |
| Host | **PASS, 656/656** on the accepted revision. Windows x64 wrapper receipt `20261212-022159-acceptance-66792` records clean inputs, whitespace, Release configure and build, and CTest in `C:/esp/build/dp8382x-loop/local-verification/host`. The 196 UBSan and 411 pinned-SDK host results above retain their prompt 79 identity. |
| Portable/package | **PASS, 2/2** on the accepted archive. The extracted application and relocated installed `find_package` consumer both built and ran with GCC 15.1.0, CMake 4.0.1 and Ninja 1.12.1. All 174 files and their parent directories matched the commit. The final device guide was the only member whose contents differed from the phase c archive. |
| ESP32-P4 SDK link | **PASS** on the recorded ESP-IDF v6.1 inputs. The prompt 79 checkout basic and raw-owner images and the extracted basic link retain the digests in the local evidence section. The separate default DP83826E fixture has the phase b `5a0890d / dirty` identity. Guide edits did not change firmware build inputs. |
| Remote CI | **NOT RUN** for prompt 80. The six successful hosted jobs apply to `9dbea9972dc41058bcfbad81177cd6cb1544c27b`. |
| Physical | **NOT RUN, 0 cases.** All 19 physical decisions await their identified fixtures and authorizations. Prompts 72 and 73 remain BLOCKED. |
| Application | **PASS** for simulated and linked ownership paths. Physical packet delivery and master/servo timing are **NOT RUN**. Reusable native teardown still requires a public pre-handoff RX fence. |

The following commands produced `build/p80-d/package.log` on the accepted
revision. The archive is 992,902 bytes, SHA-256
`d21c5755a73b9a06cc1a60d9782c4c6d0a9ffc93290ca6a169dd31b88511b5fb`.

```powershell
git archive --format=tar.gz -o build/p80-d/DP8382x.tar.gz HEAD
python -B tools/check_package.py build/p80-d/DP8382x.tar.gz --consumers --work-dir build/p80-d
```

The numbered queue ends here. The [open decisions and owners](#open-decisions-and-owners)
record the source clarifications, first instrumented cold boot and subsequent
feature qualifications required for overall closure.
