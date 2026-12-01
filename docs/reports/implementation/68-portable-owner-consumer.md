# Prompt 68 — Independent two-instance application

**COMPLETE.** The two-instance application, both build-tree link consumers and both board-disabled ESP32-P4 firmware links passed on clean `3debb0ba`. [Final verification](#phase-d-final-verification)

## Phase (a) assessment

**IN PROGRESS. Phase (b) is next.** The deliverable is a standalone host application with two declared DP83826I PHYs on one simulated MDIO controller. It uses the library's build-tree CMake target. No register procedure has `owner.implementationStage == 68`. The shipped interfaces already provide the required operations, result lifetime and passive views. [Prompt 68](../../prompts/68-portable-owner-consumer.md) · [Operation contracts OP-1 through OP-17](../../api-contracts.md) · [Audit dispositions M-1, G10-9 and G10-10](../promptset-audit-dispositions.md)

The wrapper verified clean `main` equal to `origin/main` at `eb6de6723f06a70a8024f2499b934973d10f3d2b` on 2026-12-01 at 08:34 Prague time. Its parent `28b90c7cee13e0cb95165fb2550d14d47765797f`, title “Record final DP83822 power, wake and pin acceptance” and four paths match `commit_20261201-082220.json`. The diff updates the coverage matrix, progress, DP83822 grade records and prompt 67 report. The predecessor's acceptance receipt records 648/648 native tests on the parent. [67 final verification](67-p22-optional-closure.md#phase-d-final-verification)

Prompt 55 supplies primary software coverage. The example uses supported DP83826I initialization and copper link configuration. Full I/E feature closure at 56 and the DP83825I IRQ alias, TDR calibration and DSP encodings at 61 remain open. The revision-4 AI/AE dispositions at 59 and the four DP83822 grade dispositions at 67 apply only within their recorded scopes. Prompt 47 supplies the real basic and owner P4 applications, shared CLI and default-closed board gates. No additional device, board or MCU is qualified by this example. [Variants](../../variants.md) · [55](55-regression-coverage-portability.md) · [56](56-e-support.md) · [59](59-a-feature-closure.md) · [61](61-p25-feature-closure.md) · [47](47-cli-native-integration.md)

### Source audit

The four read-only sibling worktrees reported clean. TCA9548A, TMP1x2 and 24Cxx tracked `origin/main`. FieldCore-node tracked `origin/rodtester`. Each repository's `AGENTS.md` and the parent project rules were checked. This checkout has no tracked workflow. The first remote run belongs to 71.

| Checkout and revision | Files examined and decision |
| --- | --- |
| TCA9548A `63b356afd6cb90642628e407548cacea3851aa96` | `test/core_no_arduino/{CMakeLists.txt,compile_main.cpp}` starts at C++11 and links the library target for its include path and C++17. Adopt this build check. `include/TCA9548A/Config.h` and `src/TCA9548A.cpp` show borrowed bounded callbacks. Use MDIO frame and release evidence for the PHY. |
| TMP1x2 `0791429f8fce1170e2082f1b011456fc461318b8` | `test/core_no_arduino/compile_main.cpp` consumes public declarations. `CMakeLists.txt` selects production sources explicitly and defaults tests OFF. `src/TMP1x2Operations.cpp` checks binding, pending results, token exhaustion and finite admission. Preserve caller ownership using DP8382x's absolute microsecond deadlines and per-instance tokens. |
| 24Cxx `139e76cd38ecdeec40be5fdb1ce5e633158ea59a` | `CMakeLists.txt`, `src/EEPROM24Cxx.cpp` and `test/core_no_arduino/compile_main.cpp` separate actual linked sources from optional regression tools. Keep Python, CLI targets and sibling paths out of this build. EEPROM write-cycle timing does not transfer to MDIO. |
| FieldCore-node `453db51f399ae8b33e483e2c2fd78d3460a7d65b` | `src/devices/i2c/Ina228Module.h` owns the driver, copied transport descriptor, token and result. `include/TunnelMonitor/i2c/I2cOwnerTransport.h` borrows context and transfers synchronously. `include/TunnelMonitor/contracts/DeviceMeasurement.h` separates admission, progress, result identity, validity and module counters. Apply these ownership boundaries without linking firmware types or assuming a FieldCore Ethernet integration. |

In `Ina228Module.cpp:695–703`, `snapshot` and `copyStatus` copy cached values. Serialize the PHY copies with all other instance access, then format them outside controller ownership. At lines 761–840, `mapLibraryStatus` interprets a typed code in operation context and `mapJobEffect` may replace the backend detail with an effect code. For MDIO keep signed detail, possible mutation, failing batch and release evidence in separate fields. An admitted `IN_PROGRESS` has a live token. It must remain distinguishable from a rejected start.

The I2C siblings' `examples/01_basic_bringup_cli/main.cpp` entries select Arduino/Wire. The corresponding `examples/common/{Tca9548aCli,Tmp1x2Cli,Eeprom24CxxCli}.cpp` files own presentation. Their `tools/{tca9548a_hil,hil_tmp1x2_runner,hil_runner}.py` runners check finite deadlines or clock evidence. Keep this application C++17 with finite owner turns and a process exit status. It needs no serial runner, firmware task topology or sensor policy.

### Implementation and review brief

1. Add `examples/portable/basic/{CMakeLists.txt,main.cpp,README.md}`. Link `DP8382x` from the repository root with `add_subdirectory`. Use the example's relative helper headers and the target's public include directory. Keep `test/consumer` as its own tests-OFF link check. Select only portable sources on host. Keep SDK and CLI source selection application-specific.
2. Use two bound drivers, distinct PHY addresses and borrowed endpoint contexts, one controller and one caller-owned monotonic clock. The single-thread application owner serializes every instance call. In the terminal callback, acquire the same controller for the entire batch, including dependent MMD/RMW frames. Report the attempted/completed prefix, possible side effect and release status. Unlock before waiting or writing output. Keep endpoint, clock and controller storage alive through terminal callbacks, result take, any separately admitted restoration and successful detach.
3. `examples/portable/DirectRead.h` currently constructs a temporary driver. Add an overload for an already-bound driver, reuse it inside the existing config overload and preserve the original output-on-success and detach contract. Reuse `MmdAccess.h::readStrapWord` under the bound owner. Document helper inputs, units, ownership, output validity and errors with Doxygen. Treat raw ID and strap words as observations. Use existing initialize/configure entry points for the primary device.
4. Drive initialization and an ordinary successful configuration through explicit scheduler turns, with one bounded poll per turn, a total frame budget, absolute deadline and outer turn limit. Honor `nextPollAtUs` and shared quiet intervals. Service the peer between eligible turns. Read link explicitly, then render copied health, link and configuration views. Show the peer's independent binding and state.
5. Demonstrate two distinct outcomes. Cancel running work at a known turn and take its frozen result. In a separate configure attempt, model a target write applied before a terminal MDIO error. Report the actual public uncertainty flags, signed error and retained barrier. After taking the primary result, explicitly admit restoration with a new token and finite budget under OP-9. Preserve the two results separately. Verification alone cannot clear the barrier. No implicit retry, reset or replay. Unexpected execution or recovery failure must give nonzero exit.
6. Write `docs/firmware-integration.md` with a mapping table for typed status code, signed detail, display message, progress and terminal result, transport health, desired/observed configuration and trust, link validity/staleness/resolution, and application readiness. Cover independent clock validity and observation age. A healthy transport can report link down, and a resolved PHY link can coexist with an unready application. Update the main README, CHANGELOG and test guide for the new entry point.

Registered assertions already exist in `test/transport.cpp` (sentinels/direct failures), `test/mmd.cpp` (atomicity/admission), `test/operations.cpp:690–876` (pending/take, two addresses, isolation, snapshots), and the reset, negotiation, verify, health and link suites. Check cross-instance token ownership using the instance plus token, including equal numeric values issued by different instances. Add a focused registered regression for any uncovered behavior. The application demonstrates the sequence and reports its outcome.

The lead owns helper contracts, application mapping and integration. Phase (a) used the current model for a single source/API assessment. In phase (c), give two fresh read-only reviewers the actual phase (b) diff in parallel. One checks terminal batches, cancellation, retained effects, bounds and restoration against OP-1–17. The other checks public-only consumption, evidence mapping, registered assertions, docs and P4 source selection. The lead verifies findings on the code and fixes the confirmed issues.

### Evidence and acceptance commands

**Entry portable consumer PASS, 2/2 on `eb6de672`.** On Windows with MinGW-w64 GCC 15.1.0, configured the existing `test/consumer` in fresh `build/p68-a/consumer`, Release/Ninja, both test options OFF, compile commands exported, with the exact two UBSan flags below. Built with four jobs and ran both registered consumers. The database shows two consumer translation units and 18 portable library units. The application compile line inherits C++17 and the single project include directory. The process PATH contained only the compiler bundle and Windows directories, with IDF variables unset. Git, Python and idf.py were absent from PATH. The compiler bundle includes Doxygen. This run proves the existing link baseline only. Configure, build, CTest and compiler records are in that directory.

For phase (d), obtain the wrapper's acceptance receipt on the synchronized reviewed source revision. The wrapper owns the ordinary host configure/build/CTest. Run these additional checks from the repository root, using fresh directories for the clean consumer builds. Use a toolchain-only environment for the application, omit SDK and sibling search paths, and verify that configure/build invoke none of Git, Python, Doxygen or the SDK. Inspect compile commands, Ninja commands and header dependencies for the actual executable.

```powershell
$release = @('-G','Ninja','-DCMAKE_BUILD_TYPE=Release','-DCMAKE_EXPORT_COMPILE_COMMANDS=ON')
$off = @('-DDP8382X_BUILD_TESTS=OFF','-DDP8382X_BUILD_PINNED_IDF_TESTS=OFF')
$trap = '-DCMAKE_CXX_FLAGS=-fsanitize=undefined -fsanitize-trap=undefined'
cmake -S examples/portable/basic -B build/p68-app @release @off
cmake --build build/p68-app
ctest --test-dir build/p68-app --output-on-failure --no-tests=error -V
cmake -S examples/portable/basic -B build/p68-app-trap @release @off $trap
cmake --build build/p68-app-trap
ctest --test-dir build/p68-app-trap --output-on-failure --no-tests=error -V
cmake -S test/consumer -B build/p68-link @release @off
cmake --build build/p68-link
ctest --test-dir build/p68-link --output-on-failure --no-tests=error
cmake -S . -B build/p68-ubsan @release -DDP8382X_BUILD_TESTS=ON $trap
cmake --build build/p68-ubsan --parallel 4
ctest --test-dir build/p68-ubsan -R '^(transport|mmd|operation|negotiation|verify|link|health|reset)_' --output-on-failure --no-tests=error
cmake --build build/p60-tests --target dp8382x_pinned_driver_tests dp8382x_example_host_tests dp8382x_owner_cli_host_tests
ctest --test-dir build/p60-tests -R '^(pinned_driver_|example_gate_closed$|owner_cli_integration$)' --output-on-failure --no-tests=error
```

Expect one application smoke run in each standalone app build, two existing link checks, and passing nonempty registered behavior selections. Record actual counts and the application's observed primary and restoration outcomes. Include new registered regressions in the selection. Inspect Release test flags for active assertions. Local second compiler, ASan/LSan/TSan and non-trap UBSan are NOT RUN and belong to Linux at 71.

For both ESP32-P4 links use the process-local SDK environment recorded at 53 and 67, including the scoped clangd path and ccache directory. The repository wrapper checks ESP-IDF v6.1 at `fff9895c82d744c7237be8847347bdd1b07c6643`. Use a separate PowerShell from the toolchain-only consumer.

```powershell
foreach ($name in 'basic','owner') {
  $out = "C:/esp/build/dp8382x-loop/local-verification/p4-$name"
  scripts/idf.cmd -C "examples/esp_idf/$name" -B $out -D IDF_TARGET=esp32p4 -D "SDKCONFIG=$out/sdkconfig" build
  if ($LASTEXITCODE) { throw "P4 $name link failed" }
}
python tools/check_doxygen.py
$helperDocs = @('INPUT = examples/portable/DirectRead.h examples/portable/MmdAccess.h',
                'OUTPUT_DIRECTORY = build/p68-helper-docs','WARN_AS_ERROR = YES')
((Get-Content Doxyfile -Raw) + [Environment]::NewLine + ($helperDocs -join [Environment]::NewLine)) | doxygen -
python tools/verify_references.py
python tools/verify_ledger.py
python -m unittest discover -s test -p "test_*.py" -v
python scripts/generate_version.py check
git diff --check
```

Expect both firmware identities to match the reviewed clean revision. Check the ELF and binary, closed board gates, both native PHY sources, shared CLI/UART and the application's own main in the actual build records. The owner additionally selects `PhyOwner.cpp` and `FramePort.cpp`. Record hashes and counts separately for the two links. [SDK environment](53-regression-transaction-ownership.md) · [Prior P4 links](67-p22-optional-closure.md#phase-d-final-verification)

**Prompt 68 acceptance outstanding.** Host behavior on new code, independent portable application and real SDK links are NOT RUN. Installed/exported and extracted package checks belong to 69–70. Remote CI and physical qualification are NOT RUN. There is no fixture action in this phase.

## Phase (b) implementation

**IN PROGRESS. Phase (c) independent review is next.** The wrapper synchronized the phase (a) checkpoint on 2026-12-01 at 08:57 Prague time. Commit `0e45c22ac4af9e1395f6d04ec073a5ffaf9e3622` matches the assessment request's title, parent and two documentation paths. The four sibling worktrees still matched the clean revisions in the source audit. The lead implemented the application, example helper overload, regression and firmware mapping. Public library declarations, silicon procedure ownership and variant dispositions did not change.

The application binds addresses 1 and 2, initializes address 1 without a reset and services address 2 between initialization turns. A shared try-lock covers the whole terminal batch. The endpoint reports a lost acknowledgement after applying the ANAR write. The owner takes the failure, checks the restoration obligation and controller evidence, and explicitly admits a new configuration to restore the previous policy. The original signed error survives restoration. The build, helper contracts and firmware mapping are documented with the implementation. [Application](../../../examples/portable/basic/README.md) · [Firmware mapping](../../firmware-integration.md)

### Checks on the phase (b) working tree

| Layer | Result |
| --- | --- |
| Standalone tests-OFF application | **PASS, 1/1** in `build/p68-b/clean-app`. Windows x64, GCC 15.1.0, CMake/Ninja Release. CMake, GCC and Ninja used explicit executable paths. PATH contained only toolchain runtime DLLs copied into the build directory and Windows directories. Git, Python, Doxygen and idf.py were absent from PATH. The IDF and compiler include environment variables were unset. `compile_commands.json`, Ninja `headers.log` and `commands.log` give 18 portable core and two application translation units. The application inherited C++17 and the single public include path. `source-selection.txt` lists its actual project dependencies. |
| UBSan application | **PASS, 1/1** in `build/p68-b/app`, Release with `-fsanitize=undefined -fsanitize-trap=undefined -Wall -Wextra -Werror`. Both app runs showed primary READY/verified/link down and peer UNINIT, then CANCELLED (token 3), MDIO_TIMEOUT/-37 with possible mutation, cleanup owed and release OK (token 4), and restored persistent state with the original error retained (token 5). |
| Focused host regressions | **PASS, 11/11** under UBSan trap in `build/p68-b/registered`. Selection: `^(operation_(portable_owner\|ownership\|failures\|lifecycle\|slice_bound)\|transport_(ownership\|reports)\|mmd_(ownership\|failures)\|negotiation_failures\|verify_barrier)$`. The new `operation_portable_owner` executed 23 checks on distinct borrowed contexts, same-controller contention from another thread, unchanged outputs, zero-frame denial/yield and concurrent pending/running slots with equal numeric tokens. |
| Existing public link check | **PASS, 2/2** in the separate Release, tests-OFF `build/p68-b/link`. All four build directories retain configure, build and CTest logs. |
| Documentation and source guards | **PASS.** Both helper HTML pages contain their documented public functions. The standard Doxygen check generated 326 pages and rejected two negative fixtures. Python discovery ran 316 tests with 75 skips. Ledger, references, generated version and diff whitespace passed. |
| Pinned SDK host, ESP32-P4 firmware and full native acceptance | **NOT RUN for this phase (b) receipt.** Use the phase (a) command set and the wrapper acceptance receipt on the synchronized reviewed inputs in phase (d). |
| Package, remote CI and physical | **NOT RUN.** Installation/extraction belong to 69–70. Second compiler and other sanitizers remain assigned to Linux at 71. Physical qualification requires separate fixture evidence. |

Review the wrapper's implementation commit against the phase (a) parent. For the ownership review, inspect `examples/portable/basic/SimulatedMdio.cpp:41–107`, `main.cpp:26–135` and `test/portable_owner.cpp:11–60` against OP-1–17 and the terminal callback contract. For the separate consumption review, inspect both CMake entry points, the two helper headers, the firmware mapping, application README and the registered tests. Give the reviewers the scope and actual diff in fresh read-only threads.

## Phase (c) independent review

**IN PROGRESS. Phase (d) acceptance is next.** On 2026-12-01 the wrapper verified `main` equal to `origin/main` at `3390aa7e97d2e9fbd433d6b57233ca4e8c776f80`. The implementation title and all 15 paths match `commit_20261201-085705.json`. Both independent reviewers read the diff from its parent `0e45c22ac4af9e1395f6d04ec073a5ffaf9e3622` in fresh parallel threads. The source-audit revisions above still matched the four clean sibling worktrees. The precommit wrapper receipt `20261201-092229-native-4400` recorded 649/649 native tests on the phase (b) edits.

| Review | Findings confirmed against the implementation and corrected |
| --- | --- |
| Controller and operation ownership | The simulated callback reported a transport fault when a batch exceeded the remaining budget before any frame started. It now returns `OPERATION_TIMEOUT` with the applicable deadline, frame or admission detail. The attempted ANAR write retains `MDIO_TIMEOUT/-37`. A peer read refusal could leave initialization running, and a terminal first poll could leave a result pending at detach. The owner now takes the outstanding result, cancelling running work first. Detach still refuses an outstanding restoration obligation. [Controller](../../../examples/portable/basic/SimulatedMdio.cpp) · [Exit helper](../../../examples/portable/basic/OwnerExit.h) |
| Public consumption and firmware mapping | The standalone mutex user now links `Threads::Threads` privately. Firmware guidance distinguishes a controller acquisition timeout from a launched frame and requires `valid && !stale` for current speed, duplex and pause as well as link state. The original source selection for the ESP32-P4 component and the two applications is unchanged. [Build target](../../../examples/portable/basic/CMakeLists.txt) · [Firmware mapping](../../firmware-integration.md) |

### Checks on the reviewed edits

- **Host PASS.** On Windows x64, GCC 15.1.0, Release/Ninja with UBSan trap, `ctest --test-dir build/p68-c/registered -R '^(operation_portable_(owner|exit)|transport_portable_budget)$' -V --output-on-failure --no-tests=error` passed 3/3. The suites executed 23, 23 and 14 checks. Exit cases include interruption after the VOD write, where the owner receives the cancelled result and detach returns `BUSY/CLEANUP_REQUIRED`. [Registered cases](../../../test/portable_owner.cpp)
- **Portable application PASS.** Fresh tests-OFF builds in `build/p68-c/clean-app` and `build/p68-c/app-trap` each passed 1/1. The clean build ran with Git, Python, Doxygen and idf.py absent from PATH. The compile database, Ninja commands and header dependencies confirm 18 portable core units, two application units, inherited C++17 and the single public include path. The executable linked the core and `-lpthread`. Both runs reported token 3 cancelled, token 4 failed with detail -37 and possible mutation, and token 5 restored the 100/full policy. Logs and the source-selection inventory are under those build directories.
- **Documentation PASS.** The standard Doxygen check generated 326 pages and rejected both negative fixtures. The helper-only run generated the exit, direct-read and MMD documentation with warnings treated as errors. The exit helper page describes output validity when detach fails.
- **Acceptance pending.** Phase (d) needs the synchronized reviewed revision, its wrapper acceptance receipt, pinned SDK-host results and both clean board-disabled P4 links with firmware identity and source-selection evidence. Use the phase (a) commands above and include the two new registered cases. Package installation/extraction, remote CI and physical qualification were **NOT RUN**.

## Phase (d) final verification

The wrapper verified `main` equal to `origin/main` at `3debb0ba2ce697c4d37639523e2892d683ac3708` on 2026-12-01 at 09:50 Prague time. The commit title, 11 paths and parent `3390aa7e97d2e9fbd433d6b57233ca4e8c776f80` match the phase (c) review-fix request. Both independent reviews are recorded above. The four sibling checkouts still matched the [source audit](#source-audit). Acceptance required no source corrections.

The simulated peer returned its own ID and strap observations while the primary initialized. The primary then reported verified configuration, healthy managed transport and link down. The peer remained uninitialized. The owner took the cancelled verification result for token 3. Token 4 retained the failed ANAR write as `MDIO_TIMEOUT/-37`, with possible mutation, cleanup owed and successful controller release. Token 5 restored the 100/full policy while the original error remained available.

| Evidence on the reviewed commit | Result |
| --- | --- |
| Native host | **PASS, 651/651.** The clean Windows wrapper receipt `local-checks/20261201-095008-acceptance-25700/receipt.json` records successful whitespace, configure, build and test checks. |
| UBSan host | **PASS, 72/72.** GCC 15.1.0, Release/Ninja, `-fsanitize=undefined -fsanitize-trap=undefined`. The phase (a) CTest selection ran all three portable-owner regressions plus the transport, MMD, operation, negotiation, verification, link, health and reset cases. The new owner test compiled with `-UNDEBUG`. All nine selected test executables returned exit 1 for the intentional failed-check probe. Logs and compile commands are in `build/p68-d/ubsan`. |
| Clean build-tree application and link consumers | **PASS.** Release and UBSan application builds each passed 1/1. The separate `test/consumer` project passed 2/2. All three builds used fresh directories, both test options OFF and a process PATH containing only runtime DLLs and Windows directories. Git, Python, Doxygen and idf.py were absent from PATH. Each compile database showed 18 core and two application or consumer translation units, inherited C++17 and the single public include path. Ninja dependencies confirmed the application used public and example headers, and its link command included `-lpthread`. See `build/p68-d/{clean-app,app-trap,link}/` for the configure, build, CTest and source-selection records. |
| Pinned SDK host | **PASS, 9/9.** Rebuilt the three phase (a) targets in `build/p60-tests` against ESP-IDF v6.1 at `fff9895c82d744c7237be8847347bdd1b07c6643`. Seven pinned driver cases, the closed example gate and owner CLI integration passed. See `build/p68-d/sdk-host-{build,tests}.log`. |
| Source and documentation | **PASS.** Standard Doxygen generated 326 pages and rejected two negative fixtures. Helper-only Doxygen covered `endBinding`, both identity-read overloads, strap read and LED RMW. Python discovery ran 316 tests with 75 skips. The reference, ledger and generated-version checks passed. |

**ESP32-P4 SDK links PASS, 2/2.** Both applications linked through `scripts/idf.cmd` against the pinned SDK using the phase (a) project and output pairs. Both sdkconfigs kept `CONFIG_DP8382X_BOARD_READY` unset. Each compile database included the 18 core units, `Phy.cpp`, `PhyControl.cpp`, the shared CLI and UART console, and the application's own main. The owner added `PhyOwner.cpp` and `FramePort.cpp`. Both identity headers, ELFs and binaries carried the accepted commit and clean-tree identity. Logs and source inventories are in `build/p68-d/p4-{basic,owner}*`.

| Application | Repository / total compile units | ELF SHA-256 | Application binary SHA-256 |
| --- | ---: | --- | --- |
| Basic | 23 / 986 | `f43d33b254329ebe6c77751944d18018a83b983c3e07a5e22d1605e7cb8bb89c` | `0b3efdad5c31ff640fac871c9befafb06e4077cf3dd3d78bebf485b18987bf80` |
| Owner | 25 / 988 | `e7c7d207fb14b5971f71f7b72fbe72bf9a19147fa59e5dd690406901ffd87420` | `05fcef21f8a8889b16bcdad6d499e5035fd8c2282bfd5507dfa946e2984b58db` |

Installed and extracted package consumers were **NOT RUN** and belong to prompts 69–70. Remote CI, a second compiler, ASan/LSan/TSan and non-trap UBSan were **NOT RUN** locally and remain assigned to 71. Physical qualification was **NOT RUN**. The execution evidence covers the host simulation and the SDK links.
