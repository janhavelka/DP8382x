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
