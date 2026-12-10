# Prompt 76 — Exported contracts and Doxygen

## Phase b checkpoint, 10 December 2026

Work started on clean `main` at `c1e263353811303bc570b29ffbca8135e1e90622`.
The wrapper recorded equality with `origin/main` on 6 December at 01:10:02
Prague time. The prerequisites are the [consumer journeys](74-docs-user-consumers.md#phase-d-acceptance),
[feature evidence](75-docs-feature-evidence.md#phase-d-acceptance), and the
[native detail-code deferral](37-39-board-controller-follow-up.md).
The silicon ledgers assign no implementation procedure to 76.

### Source and ownership

| Read-only peer, revision and tree | Inspected precedent and decision |
| --- | --- |
| TUSB32x `6989c77fad3bc4651403942a4c9f7ca3940f859b`, clean | `include/TUSB32x/Config.h` distinguishes callback units, borrowed buffers, context lifetime, terminal results and pure validation. Compared `src/TUSB32x.cpp`, `examples/common/Tusb32xCli.cpp`, `test/test_compile_contracts.cpp` and `tools/tusb32x_hil_runner.py`. Use explicit output validity and owner-specific diagnostic vocabulary. DP8382x keeps its MDIO frame and aggregate microsecond budgets. |
| MB85RC `b64c75df342456ba868e2200968ce55b9f214368`, clean | `Doxyfile` and `CONTRIBUTING.md` require public member, enum, parameter and return coverage. Enabled the specific undocumented-enumerator warning. |
| TMP1x2 `8823c989bb967d13e0b76ae9a7519e316c2704d6`, clean | `tools/check_doxygen.py`, `tools/test_check_doxygen.py`, `Doxyfile` and `CMakeLists.txt` pair generated-page inspection with adverse fixtures. DP8382x uses its existing Python discovery and temporary outputs. Blanket extraction and replacement of last-good HTML are unsuitable for this checker. |

Reopened the peer agent rules, project and parent guidance, API contracts,
the original feature matrix and the existing CI commands. No peer release,
maintainer or model-selection policies were imported. The lead owned public
headers, native/CLI behavior, integration and the wrapper request. One worker
implemented the disjoint checker and fixtures. Two fresh read-only reviewers
examined the checker and native/CLI changes independently using the current
model for the source, process-lifetime and result-domain checks.

### Native observation evidence

The pinned v6.1 `components/esp_eth/src/esp_eth.c` uses `get_link` during
start and from the timer. `Phy::getLink` now records distinct signed details
for failed shared admission (1), lost SDK/PHY agreement (2), unresolved UP
mode (3) and an already-owed stop with no prior observation error (4).
All retain `Err::NOT_INITIALIZED` and the existing SDK callback return.
An earlier failed query survives a repeated poll while stop is owed. An
actual MDIO failure retains its backend detail. Other initialization and
stopped-state reconciliation errors have their own scope. The four reasons,
stop semantics and numeric values are in the [native guide](../../esp-idf.md).

Both P4 examples use the same `cached observation` command. One gated
lifecycle journal copy supplies the query status and current stop flag.
The portable owner returns UNSUPPORTED. A successful journal copy can
carry an unsuccessful observation. The [wire fields](../../cli.md) and
[coverage matrix](../../feature-coverage.md) identify that distinction.
Named both raw-hook parameter lists and checked the signatures against
v6.1 `esp_eth_driver.h` and the unconditional rejections in `Phy.cpp`.

The native reviewer found that an unrecognized command-specific record
could pass the Python decoder with a nonzero token or missing observation
fields. The new decoder rule enforces terminal, tokenless records, exact
fields, a signed detail, a stop bit and code-local cause names. The checker
reviewer identified the stale two-fixture count in the verification guide.
Both findings were reproduced and corrected. Running the coverage test also
exposed an older assertion equating the AI/AE LEDCR fixture with original
I's Q4 trial. The A row and its independent negative now require stable
alias reads and typed pin restoration. No raw-write permission changed.

### Documentation checker

Doxygen warnings reject an undocumented declaration, a wrong parameter name,
a missing field comment, an undocumented enumerator and an omitted parameter
description. The checker requires rendered member and enumerator anchors,
public union pages and representative SDK types. The adverse tests remove
pages, anchors and assets, expose private and vendor content, fail generation
with exit 7 and time out a running generator. Both process failures preserve
the adjacent sentinel and previous output while removing partial generation.
Inspected the generated OperationResult terminal and cleanup descriptions and
EspIdf::Phy owner, parameter and output-on-error contracts.

### Result storage

The [OwnerSession example](../../api-contracts.md#operation-acceptance-scenarios-and-examples)
now delivers directly into caller-owned storage. `takeResult` in
`src/DP8382x.cpp` validates the token and pending slot before assignment.
A wrong-token poll preserves the old delivery and outstanding token. A
successful take of a cancelled operation delivers CANCELLED and clears the token.

| Current object size in bytes | Windows x64, GNU 15.1 | ESP32-P4 ILP32F, GNU 15.2 |
| --- | ---: | ---: |
| OperationResult | 2,016 | 1,920 |
| CableResult | 520 | 520 |
| OperationSnapshot | 96 | 88 |
| OwnerSession | 2,136 | 2,032 |

These are pre-compaction compiler measurements. Removing the extra local
OperationResult saves one result object's explicit storage demand in the
example. Actual runtime stack usage was not measured. Extracted the
`cpp example` block into `build/p76-b/owner-layout.cpp`, instantiated
`layout<sizeof(OperationResult), sizeof(CableResult), sizeof(OperationSnapshot), sizeof(OwnerSession)>`
and read the demangled symbols with each compiler's `nm -C`. Compiled at
`-O2 -Iinclude` with C++17 and the P4 build's `toolchain/cxxflags` for the
target. The host harness in `build/p76-b/run-owner.cpp` linked the extracted
example with SimulatedMdio.cpp and the built portable library, then passed
the rejected delivery and cancelled delivery assertions.

### Checked layers

Windows x64, Python 3.12.10, Doxygen 1.13.2, Ninja and Release host builds.
The SDK checkout was `fff9895c82d744c7237be8847347bdd1b07c6643`.
Logs are in `build/p76-b` and `build/p76-b-doxy`.

- **Pinned host PASS.** Configured with `cmake -S test/esp_idf -B build/p76-b/pinned -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_PINNED_IDF_PATH=C:/esp/v6.1/esp-idf`. Used process-local Git ownership for the SDK after the initial ownership rejection. Built `dp8382x_native_host_tests` and `dp8382x_native_cli_tests`. Ran `ctest --test-dir build/p76-b/pinned -R "^native_(cli_(observation_details|raw_access|link_events)|observation_(miss_bound|reset_trust|publication_admission|bus_contention)|peer_board_failure_observation)$" --output-on-failure --no-tests=error`, **8/8 PASS**. Four real callback causes exercised, with unchanged frame counts for the cached CLI queries.
- **Portable CLI and matrix PASS.** Configured `build/p76-b/cli` from the root with Ninja, Release and `DP8382X_BUILD_TESTS=ON`. Built the CLI fixture and ran its portable transcript. Enabled `DP8382X_BUILD_PINNED_IDF_TESTS=ON` with the same SDK path, built the combined inventory and ran `ctest --test-dir build/p76-b/cli -R "^(cli_matrix_registrations|cli_fixture_transcript)$" --output-on-failure --no-tests=error`. Both registrations passed, covering **10 matrix tests and 35 transcript tests**. The wrapper owns the standard native suite for this checkpoint.
- **Python and documentation PASS.** Ran `python -B -m unittest discover -s test -p <pattern> -v` for `test_hil_protocol.py` (16), `test_hil_artifacts.py` (12) and `test_check_doxygen.py` (8). `python -B tools/check_doxygen.py` verified **326 generated pages and five rejected source fixtures** after the public edits.
- **Checkout SDK links PASS.** Both examples linked via `scripts\idf.cmd -C examples/esp_idf/<app> -B <dir> --no-ccache -D IDF_TARGET=esp32p4 -D SDKCONFIG=<dir>/sdkconfig build` under `C:/esp/build/dp8382x-loop`. The first activation could not execute installed esp-clangd. The documented hash-verified Win64 archive supplied it on the process PATH. Final links used process-local Git ownership for the SDK and repository. Both images report `c1e263353811303bc570b29ffbca8135e1e90622 / dirty` with the board gate disabled. Basic (`76bb`), 800,160-byte BIN SHA-256 `e7a513b3ab72fbcbe5a97faa9c6b6bab4c2fdb3b23966257e98472b9d175e760`. Owner (`76bo`), 678,608-byte BIN SHA-256 `2af51159d801434421cc528e5460c83a86e58e2bbeb83bf9667e40efd0a7a955`.
- **Portable checkout consumers PASS.** Configured with `cmake -S test/consumer -B build/p76-b/consumer -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=OFF`, built that directory and ran `ctest --test-dir build/p76-b/consumer --output-on-failure --no-tests=error`. Both consumers passed, including the cable consumer.
- **Source checks PASS.** `python -B tools/verify_references.py` verified 29 vendor artifacts, 27 extracts and 2,761 local links in 299 Markdown files. `python -B tools/verify_ledger.py`, `python -B scripts/generate_version.py check` and `git diff --check` passed. No silicon field, mask, procedural ownership or generated version changed.
- **Archive consumers NOT RUN for this intermediate tree.** Repeat the clean extracted, relocated and archived SDK consumers after the compact public API is integrated.
- **Remote CI NOT RUN for 76.** Prompt 71's six hosted jobs passed for `9dbea9972dc41058bcfbad81177cd6cb1544c27b` in run 47338367682, attempt 1. [CI checkpoint](71-ci-checkpoint.md#phase-d-final-verification)
- **Physical NOT RUN (0 cases).** The identified assembly, electrically verified board, matched image/console and cold-boot grant remain outstanding. Q4 requires that boot, released LEDs, replayable acquisition, decoded MDIO and restoration authorization. All thirteen decisions remain open, including Q14 optical and Q15 RMII. Original DP83826 SFD configuration needs exact-part TI clarification. Native reusable teardown still needs RX quiescence proof.

### Handoff from the first phase b checkpoint

Compact the retained result toward 256 bytes with explicit host/target ceilings.
The freeze in `_finishOperation`, including shared restoration tails and
per-word cable validity/timestamps, and every `takeResult` consumer need a
coordinated change. Preserve previously delivered evidence across later
operations and snapshot updates. Add literal adverse tests for partial
consumption, restoration and output validity, then remeasure both ABIs and the
example. Complete the exported declaration and procedure-comment walk,
including the Python session/protocol/artifact contracts. Repeat affected
SDK/package links and strict documentation checks on that interface. Phase c
review and final wrapper acceptance follow the finished implementation.

## Compact result checkpoint, 10 December 2026

The wrapper synchronized the previous edit at `91a45201af45344074b84f9c98dcf6154599c02c`
at 08:52:03 Prague time. Its native receipt `20261210-084801-native-62472` passed
656/656 on the preceding edit based on `c1e2633`. The measurements and focused
checks below used the new working tree based on `91a4520`.

### What the owner retains

The common `OperationResult` carries the status, token, identity, raw straps,
configuration mismatch, mutation and cleanup evidence, pre-write settings and
last or failing batch. The batch records the raw post-callback sample in
microseconds when valid. Cancelling before the first callback produces no
sample. A regressed clock invalidates that batch timestamp. A late return on
a valid clock retains its time and deadline violation.

The driver keeps the existing single operation slot. It holds a full frozen
set for the pending token because one restoration can touch several features,
and live snapshots may go stale before delivery. The size reduction applies
to caller storage and the result copy. The pending slot still reserves space
for large measurements. The owner selects the `OperationResultOutputs` it
needs at take time. Neither callbacks nor deferred writes to caller buffers
are involved. Rejected takes preserve the common and selected outputs.
A successful take of a failed operation publishes the operation error and
each valid partial sample. Retaining those objects across a later operation
requires only separate caller storage for the later result. The exact-part
mode and wake-filter overloads use the same delivery path.

| Object or static frame, bytes | Windows x64 GCC 15.1 | ESP32-P4 GCC 15.2 |
| --- | ---: | ---: |
| Common result before and after | 2,016 to 224 | 1,920 to 192 |
| Compiled common-result ceiling | 224 | 192 |
| Optional cable measurement | 520 | 520 |
| Operation snapshot | 96 | 88 |
| OwnerSession before and after | 2,136 to 344 | 2,032 to 304 |
| `ownerPoll` static frame, `-O2` | 176 | 128 |

The per-ABI static assertions in `src/DP8382x.cpp` use the measured sizes,
both below the 256-byte target. The optional cable measurement retains all
word validity and timestamps. The frame excludes called functions. No target
task stack high-water mark was measured. Recompiled the guide's unchanged
example block in `build/p76-b/owner-layout.cpp` with
`g++ -std=c++17 -Iinclude -O2 -fstack-usage -c` and the P4 compiler with
`@C:/esp/build/dp8382x-loop/76bb/toolchain/cxxflags -std=gnu++17 -Iinclude -O2 -fstack-usage -c`.
The `nm -C` template symbols and compiler `.su` files are under `build/p76-b2`.
The extracted OwnerSession harness also passed wrong-token and cancelled delivery.

### Source, regressions and reproduction

Two disjoint workers migrated the feature test consumers and the shared
portable/native CLI. The lead owned the public headers, core and SDK
implementation, portable examples, checkout consumers and integration.
Two fresh read-only reviewers used the current model for independent
lifetime/ABI and CLI/consumer checks. Both found no blocking defect.
The first traced all 16 destinations through validation and the pending slot,
inspected the compiler symbols and ran the cable lifecycle, DP83825I partial
page, BIST acquisition-failure and cable consumer executables. The second
compared old and new rendered fields, checked the example and both compiler
objects. The lead added the suggested note in `Initialize.h` explaining
that a repeat poll returns the saved status after the take has filled the
original destinations.

- **Portable feature regressions PASS.** Ninja Release, GCC 15.1,
  `cmake -S . -B build/p76-b2-tests -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=ON`.
  Scoped executables and final build logs are in `build/p76-b2-tests`.
  CTest ran 144/144 with `-R '^(analog_|autorun_|bist_|cable_|eee_|electrical_|interface_|interrupt_|loopback_|negotiation_|pins_|quality_|wol_|p22_(cable($|_break_failures$)|clock$|collector$|copper_|eee$|loop_bist_|power_pins_sfd$|quality_tuning$|wol$)|p25_(core$|diagnostics$|events$|functional_modes$|negotiation_|outputs$|profiles$))'`.
  Tests retain partial ANER evidence across external invalidation, a frozen
  cable capture across restoration, sentinels through three rejected takes,
  and simultaneous mode/EEE and pin/interrupt/wake evidence. Built
  `dp8382x_operation_tests dp8382x_reset_tests` in the same directory.
  `ctest --test-dir build/p76-b2-tests -R '^(operation_admission|reset_timing)$' --output-on-failure --no-tests=error`
  passed 2/2 timestamp cases. The wrapper owns the standard native suite.
- **CLI and pinned host PASS.** In `build/p76-b2-cli/portable`, CTest ran
  `-R '^cli_(processor_(retention|routes|operation_edges)|(fiber|fixture|diagnostic|control|pin|selftest)_transcript)$'`,
  9/9. In `build/p76-b2-cli/pinned` it ran
  `-R '^native_cli_(admission|reconciliation|cross_entry_boundaries|link_events|lifecycle|features|feature_admission|blocked_poll)$'`,
  8/8. In `build/p76-b2-tests/pinned` the native factory delivery test
  passed 1/1. Pinned checks use `cmake -S test/esp_idf` with the same Release
  profile and `-D DP8382X_PINNED_IDF_PATH=C:/esp/v6.1/esp-idf`.
- **Portable checkout consumers PASS.** `cmake --build build/p76-b/consumer`
  and `ctest --test-dir build/p76-b/consumer --output-on-failure --no-tests=error`
  passed 2/2 with tests OFF in the library. The cable consumer holds the primary
  capture through a separate HARD restoration and checks the raw return time.
- **ESP32-P4 checkout links PASS.** Both board-disabled examples linked on
  SDK `fff9895c82d744c7237be8847347bdd1b07c6643`, firmware `91a4520 / dirty`.
  Reused `scripts\idf.cmd -C examples/esp_idf/<app> -B <dir> --no-ccache -D IDF_TARGET=esp32p4 -D SDKCONFIG=<dir>/sdkconfig build`,
  the process-local ownership and clangd setup above, and `76bb` and `76bo`
  under `C:/esp/build/dp8382x-loop`. Basic BIN, 800,032 bytes, SHA-256
  `3e2b7437370cb9f514b64af8c0e897491bc49178bf811af286667cbb9f85c63e`.
  Owner BIN, 674,976 bytes, SHA-256
  `22a58833dc8f0381c086c6539dbb3d458e10e43adc1d157190a78d3b189a972a`.
- **Python contracts PASS.** Compared `Session.issue/accept/finish`,
  `Decoder.feed/finish`, wire identity validation, and
  `EvidenceFiles.write/abort/finish` with their callers and tests.
  Corrected two docstrings. A rejected handshake retains the stated identity
  with unverified firmware strength for the failure artifact. The corresponding
  legacy-console test asserts the observed boot, request, firmware and
  strength. The decoder counts noise in its stream budget, closes on a
  malformed machine record and leaves correlation to the session. Artifact
  finalization checks the byte limit, size and digest before atomic replacement.
  No protocol grammar or artifact schema changed. Ran
  `python -B test/test_hil_runner.py --fixture build/p76-b2-cli/portable/test/cli/dp8382x_cli_fixture.exe -v`
  (16/16), and `python -B -m unittest discover -s test -p <pattern> -v`
  for `test_hil_protocol.py` (16/16) and `test_hil_artifacts.py` (12/12).
- **Documentation PASS.** `python -B tools/check_doxygen.py` checked 328
  generated pages and five rejected source fixtures. The checker suite
  passed 8/8. In a separate temporary output under `build/p76-b2`, inspected
  the common result, optional outputs and batch timing pages. The private
  pending type is marked private in XML and has no public HTML
  type page. Both temporary outputs were removed.
- **Version and coverage.** `python -B scripts/generate_version.py check`
  matched the generated release files. `python -B tools/verify_ledger.py`
  passed. `python -B tools/verify_references.py` verified 29 vendor artifacts,
  27 extracts and 2,761 local links in 299 Markdown files. `git diff --check`
  passed. The feature guide now points to the delivery contract. No register
  mask, procedure assignment, firmware release version or board gate changed.

### Next phase b slice

Finish the semantic walk of the remaining declarations in `Status.h`,
`Config.h`, `CommandTable.h`, `DP8382x.h`, `Dp83822Cable.h`, `Fiber.h`,
generated `Version.h` and SDK `Phy.h` against the implementation. Use the
existing source/feature matrix and targeted regressions. Record each family's
no-change reason or fix. Check masks, order and side-effect citations beside
the procedures. The Python and retained-result work above provides the
baseline for that continuation.

**Exact archive consumers pending.** After the wrapper commits and synchronizes
this interface, use the actual Git archive and `tools/check_package.py` with
`--consumers` for extraction/relocation and `--sdk` for the archived P4
link. The checker verifies the archive against the committed tree. Repeat
affected checks if the source walk changes an export. Phase c and d remain
open. Remote CI and physical qualification retain the dispositions above.

## Phase b delivery and exported source walk

The wrapper synchronized the compact-result checkpoint on main at
`b98425b3dd7e5e6378ddf88d58af8780b100269c` on 10 December at 09:10:42
Prague time. Its precommit receipt `20261210-090639-native-56196/receipt.json`
records 656/656 native tests on the edited tree based on `91a4520`.
The exact archive below is from the synchronized commit. The remaining
checks use that commit plus the source-contract and example corrections.

Rechecked the three sibling revisions and files listed under Source and
ownership above. All three trees were clean. Used the generated public XML
declarations as an index, then compared the contracts with their producers,
consumers, source tables and existing tests. The local index is
`build/p76-b3/public-inventory.tsv`. Its 2,245 entries include enumerators
and struct fields. A generated entry establishes visibility only.

| Exported surface (entries) | Implementation and evidence | Disposition |
| --- | --- | --- |
| Status.h (74), Config.h (158) | Status construction and rendering, binding checks, clock role and transport normalization in DP8382x.cpp, native factory and stopped-feature admission | Clarified the adapter's UNSUPPORTED domain and the MDC ceilings. Full signed backend detail, borrowed static messages and callback buffers, per-batch release, frame bounds and absolute microsecond deadlines already match their consumers. |
| CommandTable.h (398) | Direct and indirect policy in DP8382x.cpp, BMCR, W0C wake and low-byte interrupt composition, test_access_policy.py and the literal access vectors | Retained target-specific masks, explicit acknowledgment and the prevalidated operand contracts. The policy tests compare named addresses and field masks with the existing ledger. No register assignment changed. |
| DP8382x.h (1,368), core and configuration | PartTable.h, DP8382x.cpp, DP8382xConfiguration.cpp and DP8382xLink.cpp. Followed bind, identity, raw reads/writes, reset, restore, cancel, take, invalidation and cached health/link getters. | Corrected the nine-grade scope, original/A identity revisions, RGMII admission, per-instance token precondition, exact-map VOD, full reset deadline, collector clearing and raw mux access. Current identity, observed register words, verified settings, operational health and resolved link have separate validity conditions. The compact result continues to preserve terminal status and selected frozen outputs. |
| DP8382x.h, diagnostics and controls | Diagnostics, Cable, Eee, Quality, Electrical, Analog, Interface, Pins, Power, Wake and Interrupts modules and DP83822 clock, interface-mode and SFD procedures. Compared the feature matrix and the existing per-part operation traces. | Corrected BIST partial delivery, RECR width, PCS status effects, reset and EEE policy, deep power, Fast Link Drop admission, MSE context and classification, and COUNT100. Kept the documented owning collector, temporary/restoration obligations, exact-part pin/source masks and optical/electrical fixture gates. Configuration and output words remain distinct from physical results. |
| Dp83822Cable.h (44), Fiber.h (22) | The cable decoder checks freshness, pair and peak index before publishing the decoded output. DP83822Fiber.cpp and the optical profile tests cover signal detect, forced link, reset and replay. | The cable mask and command/status times preserve partial reads. A valid raw peak can have no valid distance. The optical controls and retained observations match the IF/HF path. EEE_PCS also runs on optical IF/HF. The copper restriction applies to explicit PCS RX-clock ownership. |
| esp_idf/Phy.h (177) | Phy.cpp, PhyControl.cpp and the header templates for typed calls and passive snapshots. Compared board preparation, framework ownership, stopped raw access, result delivery, link publication and teardown with the pinned v6.1 host tests. | Corrected the board release interval, four-frame FX versus eight-plus-two copper observation, and original LEDCR versus DP83825I pin 2 mux RMW. The per-instance gate, shared controller, caller-owned outputs, separate SDK errors and retained RX teardown contract match the implementation. |
| Version.h (4) | Generated constants checked against library.json, CMake and the component manifest | The release version is reproducible and independent of the checkout or archive firmware identity. No generated edit was needed. |

For the DP83825I mux, SNLS638C table 7-61 specifies 31:0305h bits 2:0.
The implementation requires mask 0007h, current clock-role straps and
approval to change a leader away from code zero. COUNT100 uses the special
DP83825I procedure in table 7-35 despite the reserved bits in register
table 7-75. SNLS505H table 8-76 defines the DP83822 bits directly.
For channel MSE, SDAA081 table 2-6 leaves the two DP83825I endpoints
unclassified, while SNLA437A table 2-11 includes both in the DP83822 good
band. The procedure comments and Doxygen now give these distinctions at use.

### Portable owner regression and review

The old example inferred a missing HARD-reset time from any completed or
possible mutation in a result whose planned reset was HARD. Stopping digital
loopback clears controls before scheduling the reset. Cancellation in that
interval owes restoration on the affected PHY, but the example closed the
whole controller indefinitely. The new test failed on the old example at
the peer-admission assertion (`quiet-red.log`).

The shared owner now merges the core's valid deadline immediately after
each poll and latches clock failure before taking the result. A cancelled
stop with only earlier control writes leaves peers available. An actual
HARD write with a regressed completion clock keeps peers blocked even at
the largest representable timestamp. Existing tests also hold a second PHY
through the deadline after failed and cancelled writes and across teardown.
At a declared 333 Hz MDC the DP83825I test observes a 3,004 us minimum.

Two fresh parallel source reviewers checked the core feature families and
the SDK/configuration contracts. Two further independent readers reviewed
the resulting diff for shared admission and exact-part documentation. All
were read-only and used the session model for the cross-module timing and
source checks. The lead verified the findings against the code, clarified
the optical EEE_PCS case and COUNT100 source exception, and corrected the
fixed 2 ms and initialized-on-admission statements in the guides.

### Focused checks

- **Portable host PASS, 15/15.** Used the previous x64 GCC 15.1 Release/Ninja
  configuration. Built the loopback, link, quality, reset, EEE, interface,
  electrical and fiber test executables. Exact CTest selection and build targets:

```text
cmake --build build/p76-b2-tests --parallel 3 --target dp8382x_fiber_tests dp8382x_loopback_tests dp8382x_link_tests dp8382x_quality_tests dp8382x_reset_tests dp8382x_eee_tests dp8382x_interface_tests dp8382x_electrical_tests
ctest --test-dir build/p76-b2-tests -R "^(p22_(fiber_operations|startup|link|copper_I_RGMII|quality_tuning|eee)|p25_(core|profiles|diagnostics)|((ai_|ae_)?loopback_cancellation)|reset_timing|eee_recipe|electrical_traces)$" --output-on-failure --no-tests=error
```

- **Pinned host and checkout consumers PASS.** Built
  `dp8382x_native_host_tests` in `build/p76-b2-tests/pinned` and ran
  `ctest --test-dir build/p76-b2-tests/pinned -R "^native_(factory|raw_routing)$" --output-on-failure --no-tests=error`,
  2/2. Built `build/p76-b/consumer` and ran its CTest with the same failure
  flags, 2/2. The library's tests were disabled in that consumer build.
- **Synchronized package PASS.** Exact archive from `b98425b`, 174 files,
  985,606 compressed bytes, SHA-256
  `143e7fb2bb1f58da7acdb647ffc89c194623d001ec9b5a43af570bd3beae54bc`.
  Extracted-source and relocated installed consumers both built and ran.
  Archived basic P4 linked 20 component units with board readiness disabled
  on SDK `fff9895c82d744c7237be8847347bdd1b07c6643`. Firmware identity
  was unknown / unknown. BIN 799,968 bytes, SHA-256
  `8df67160e708aa87aea0ebfc9486c9f930b4ff709747c91fb5e227311ee014cf`.
  ELF SHA-256 `f044eed86e9fedce72f800e16e61dac120d4298d6fdb7dbf771d00cb33d8e7f9`.

```text
git archive --format=tar.gz -o build/p76-b3/DP8382x.tar.gz HEAD
python -B tools/check_package.py build/p76-b3/DP8382x.tar.gz --consumers --work-dir build/p76-b3
python -B tools/check_package.py build/p76-b3/DP8382x.tar.gz --sdk --windows-clangd-archive C:/esp/v6.1/tools/dist/clangd-esp-21.1.3_20260408-x86_64-w64-mingw32.tar.xz --work-dir C:/esp/build/dp8382x-loop
```

- **Edited checkout P4 links PASS.** Repeated the pinned `scripts\idf.cmd`
  command documented above for basic (`76bb`) and owner (`76bo`). Both
  generated identity headers report `b98425b / dirty` and both sdkconfigs
  disable board readiness. Basic BIN 800,048 bytes, SHA-256
  `3efe13a609a9ce1a4de2af80a0ec6c0e010ea7c280436cb6743ab4b97c0955f3`.
  Owner BIN 674,992 bytes, SHA-256
  `ef08ea42ee2c07f00bb2cde5a271a0178b5fca2d6f5f1394b5f63dee9e202915`.
- **Documentation and policy PASS.** `python -B tools/check_doxygen.py`
  checked 328 public HTML pages and rejected five source fixtures.
  `python -B -m unittest discover -s test -p <pattern> -v` passed
  `test_check_doxygen.py` (8/8) and `test_access_policy.py` (2/2).
  Version generation check, source/ledger integrity and whitespace passed.
  Logs for this delivery are in `build/p76-b3`. The previous checkpoint
  supplies runner, protocol, artifact, CLI, result lifetime and ABI evidence.

Phase c follows wrapper verification of this checked edit. Review the complete
prompt delta from `c1e2633` through the synchronized checkpoint and repeat the
exact archive consumer and SDK checks on that revision. The wrapper owns
standard native checks and final phase d acceptance. Remote CI and physical
qualification retain the earlier dispositions. No completion marker is due.

## Phase c independent review and fixes

The wrapper synchronized `main` at `5ad887d442b420f2fda6ec95be454e86156e0ded`
on 10 December at 09:30:27 Prague time. Its 656/656 native receipt
(`20261210-092607-native-3140`) covers the precommit edits based on `b98425b`.
Two fresh read-only reviewers examined the integrated changes since `c1e2633`
in parallel. Both used the session model for the cross-module source review.
The three sibling precedents listed above still had clean trees at the recorded revisions.

- **Result delivery and native observation.** The reviewer traced the 16 destinations
  from validation through copying and slot release, checked the ABI objects, and
  compared native detail codes with CLI rendering and Python decoding. No correction
  was needed. The protocol tests passed 16/16. The observation-details and cable
  lifecycle cases passed using their phase b binaries.
- **Exact-part contracts and Doxygen.** The second reviewer traced the HARD-reset
  floor through cancellation, result delivery and clock failure, and ran all eight
  Doxygen checker adverse tests. The quality guide contradicted its DP83822 section
  on frame count and classification. The public comment also promised stale data
  after an early admission rejection. The lead checked `readSignalQuality` and the
  original tables. SDAA081 table 2-6 (p8) excludes 020Ah and 033Bh from its good
  band on DP83825I. SNLA437A table 2-11 (p14) includes both on DP83822.
- **Corrections.** The header and quality guide now describe the four- and six-frame
  reads, partial PHYSTS collection, classification and cache lifetime. New assertions
  in `test/quality.cpp` verify that early NOT_BOUND and BUSY preserve the cache and
  caller output, and a final CR2 failure preserves the preceding PHYSTS sample.
  The lead also qualified the DP83826 VOD verification plan, interrupt read effects,
  and the reset used for owned EEE in the public header, example and affected guides.
  The existing literal tests cover the per-part boundaries, EEE recipes and verification
  traces. The corrections describe existing driver behavior. The README already links
  the maintained contracts. The feature assignments and source gates still apply.

### Phase c checks

- **Focused host PASS, 10/10.** Used the Windows x64 GCC 15.1 Release/Ninja build.
  Logs for this phase are in `build/p76-c`.

```text
cmake --build build/p76-b2-tests --parallel 3 --target dp8382x_quality_tests dp8382x_interface_tests dp8382x_verify_tests dp8382x_interrupt_tests dp8382x_eee_tests
ctest --test-dir build/p76-b2-tests -R "^(quality_raw|p22_quality_tuning|p25_diagnostics|eee_recipe|p22_eee|p25_profiles|verify_traces|interrupt_replay)$" --output-on-failure --no-tests=error
ctest --test-dir build/p76-b2-tests -R "^(ai|ae)_quality_raw$" --output-on-failure --no-tests=error
```

- **Exported consumers PASS on synchronized `5ad887d`.** The archive matched all
  174 files and parent directories. The 986,278-byte gzip has SHA-256
  `187e407ab708a895c8c83f26a41ed4c219db7b51b8963567e066699acfb93eae`.
  Extracted-source and relocated installed consumers each built and ran with
  CMake 4.0.1, Ninja 1.12.1 and GCC 15.1.
- **Archived ESP32-P4 link PASS on the same archive.** The first attempt stopped
  at Git ownership verification. The retry used process-local safe-directory
  entries for the repository and SDK. The archived basic application linked
  20 component units on SDK `fff9895c82d744c7237be8847347bdd1b07c6643` with
  board readiness disabled and firmware identity unknown / unknown. BIN 799,984
  bytes, SHA-256 `0d54bdfb89d69ac5cb9f52486696dccb359aa67c6f2aed80cc0a2a6c1754666b`.
  ELF SHA-256 `4cfb48f618112baed6fd0815251e1747dc71f6e039e31cce560fac7cb84e0e08`.

```text
git archive --format=tar.gz -o build/p76-c/DP8382x.tar.gz 5ad887d442b420f2fda6ec95be454e86156e0ded
python -B tools/check_package.py build/p76-c/DP8382x.tar.gz --consumers --work-dir build/p76-c
python -B tools/check_package.py build/p76-c/DP8382x.tar.gz --sdk --windows-clangd-archive C:/esp/v6.1/tools/dist/clangd-esp-21.1.3_20260408-x86_64-w64-mingw32.tar.xz --work-dir C:/esp/build/dp8382x-loop
```

- **Documentation PASS.** `python -B tools/check_doxygen.py` checked 328 public
  pages and rejected five source fixtures. `python -B tools/verify_references.py`
  verified 29 vendor artifacts, 27 extracts and 2,761 local links.
  `python -B tools/verify_ledger.py` and `git diff --check` passed.
- **Remote CI NOT RUN for 76.** Prompt 71 retains its six passing jobs on
  `9dbea9972dc41058bcfbad81177cd6cb1544c27b`. **Physical NOT RUN** (zero
  cases). The board, cold boot, acquisition, restoration and source gates recorded
  above remain open.

Phase d requires the wrapper's clean acceptance receipt for the synchronized
review fixes. This checkpoint leaves prompt 76 in progress.

## Phase d acceptance

**COMPLETE, 10 December 2026.** The wrapper committed the ten phase c files
at `d45d483c9636513ebb9c05fad15464619cea50ac` and verified equality of
`main` and `origin/main` at 09:44:36 Prague time. Its acceptance receipt
`local-checks/20261210-094438-acceptance-64004/receipt.json` identifies that
commit as clean and records exit 0 for whitespace, configure, build and all
656 host tests. The earlier `20261210-094029-native-56036` receipt ran before
the commit. Phase d required only the report and progress-row updates.
The closeout passed the reference check for 29 vendor artifacts, 27 extracts
and 2,761 local links, and passed `git diff --check`.

The eight-header audit covered 2,245 entries. The common result passed its
compiled 224-byte x64 and 192-byte ESP32-P4 ceilings. The caller can retain
partial feature evidence through subsequent operations. The two independent
phase c reviews and their corrections are recorded above. Final checks used
Windows x64, GCC 15.1, Ninja 1.12.1, CMake 4.0.1 and the pinned ESP-IDF v6.1
checkout at `fff9895c82d744c7237be8847347bdd1b07c6643`.

| Layer | Acceptance evidence on `d45d483` |
| --- | --- |
| Native host | **PASS, 656/656.** Wrapper Release build in `C:/esp/build/dp8382x-loop/local-verification/host`. The suite included the revised MSE tests and compiled CLI fixtures. |
| Pinned SDK host | **PASS, 7/7.** Rebuilt `dp8382x_native_host_tests` and `dp8382x_native_cli_tests` in `build/p76-b2-tests/pinned`. CTest exercised native factory delivery, bus contention, miss bounds, reset trust, publication admission, peer board failure and the CLI's four observation details. |
| Portable checkout | **PASS, 2/2** in `build/p76-b/consumer`. The same two tests passed with GCC undefined-behavior trap instrumentation in `build/p76-d/ubsan-consumer`. Both consumers configured the library with tests OFF. |
| Exported package | **PASS.** All 174 archive files and parent directories matched the tested commit. Both the extracted source consumer and the relocated installed consumer built and ran. The gzip was 986,508 bytes, SHA-256 `1472a5fc940cb35b944c18088f7ea5487a1ab0e3550a3ba591ddbec03f64707e`. |
| ESP32-P4 SDK link | **PASS.** Basic and owner linked from the checkout with firmware identity `d45d483 / clean`. The archived basic application linked 20 component units with identity `unknown / unknown`. All three sdkconfigs disabled board readiness. Image identities are listed below. |
| Documentation and tools | **PASS.** Doxygen 1.13.2 checked 328 public HTML pages and rejected five source fixtures. The checker adverse suite passed 8/8 and Python protocol tests passed 16/16. The generated-version and ledger checks passed. |
| Remote CI | **NOT RUN for 76.** Prompt 71 retains six passing jobs on `9dbea9972dc41058bcfbad81177cd6cb1544c27b`, run `47338367682`, attempt 1. |
| Physical | **NOT RUN, 0 cases.** Prompt 72 still needs the identified, electrically verified DP83826IRHBR assembly, matched firmware/console and cold-boot grant. Prompt 73 Q4 also needs released LEDs, replayable acquisition, decoded MDIO and restoration authorization. All thirteen decisions remain open, including Q14 optical and Q15 RMII. Original DP83826 SFD configuration needs exact-part TI clarification. Native reusable teardown still needs RX quiescence evidence. |

| ESP32-P4 application | BIN bytes | BIN SHA-256 | ELF SHA-256 |
| --- | ---: | --- | --- |
| Checkout basic | 800,048 | `2285b23c188e1a491c86bd78449aad211488b49394e80c76b36c9e4cccdb74eb` | `59e45e3dddae0351a96e4132f68c82ec4b25db623f26226821ff1bd18dfc7bf4` |
| Checkout owner | 674,992 | `79d248da29b3fe0a56f7b0f0934bb5e500c666edb07c93667f999d768c1cad45` | `faf0f85f3829eb4c2fa885b4fe5df27d2ec086ee5d0aa7acd430b8e41dcb7b92` |
| Archived basic | 799,984 | `6ba8d713b232c2d75e48677595f65b4ddd638435c03cfb10a9e3ae23ee7a4080` | `ea493eb508eda089a4e923f2b405872014f31751fe354cebb7008632654ac8c3` |

The phase d logs are in `build/p76-d`. The checkout SDK builds used
`scripts\idf.cmd` with the phase b commands and the existing short `76bb`
and `76bo` build directories. Exact archive, host and checker commands follow.

```text
git archive --format=tar.gz -o build/p76-d/DP8382x.tar.gz d45d483c9636513ebb9c05fad15464619cea50ac
python -B tools/check_package.py build/p76-d/DP8382x.tar.gz --consumers --work-dir build/p76-d
python -B tools/check_package.py build/p76-d/DP8382x.tar.gz --sdk --windows-clangd-archive C:/esp/v6.1/tools/dist/clangd-esp-21.1.3_20260408-x86_64-w64-mingw32.tar.xz --work-dir C:/esp/build/dp8382x-loop
cmake --build build/p76-b2-tests/pinned --parallel 3 --target dp8382x_native_host_tests dp8382x_native_cli_tests
ctest --test-dir build/p76-b2-tests/pinned -R "^native_(cli_observation_details|factory|peer_board_failure_observation|observation_(miss_bound|reset_trust|publication_admission|bus_contention))$" --output-on-failure --no-tests=error
cmake --build build/p76-b/consumer --parallel 3
ctest --test-dir build/p76-b/consumer --output-on-failure --no-tests=error
cmake -S test/consumer -B build/p76-d/ubsan-consumer -G Ninja -DCMAKE_BUILD_TYPE=Release -DDP8382X_BUILD_TESTS=OFF "-DCMAKE_CXX_FLAGS=-fsanitize=undefined -fsanitize-undefined-trap-on-error"
cmake --build build/p76-d/ubsan-consumer --parallel 3
ctest --test-dir build/p76-d/ubsan-consumer --output-on-failure --no-tests=error
python -B tools/check_doxygen.py
python -B -m unittest discover -s test -p test_check_doxygen.py -v
python -B -m unittest discover -s test -p test_hil_protocol.py -v
```
