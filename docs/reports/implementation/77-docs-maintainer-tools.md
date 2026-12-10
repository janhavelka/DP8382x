# 77 - Maintenance guidance, tools and ownership

## Phase b guidance checkpoint

Work started on `main` at `f4177529c64bda952549021c8b2d7c05053c9ea4`.
The 10 December 09:52:05 Prague-time wrapper receipt verified upstream equality.
That commit contains the two files requested by the prompt 76 closeout.
Its parent `d45d483c9636513ebb9c05fad15464619cea50ac` has the clean wrapper
acceptance receipt `local-checks/20261210-094438-acceptance-64004/receipt.json`
with 656 native tests passed. The [prompt 76 acceptance](76-docs-api-audit.md#phase-d-acceptance)
records the public API review, linked SDK images, clean package consumers and
Doxygen evidence. The ledgers assign no chip procedure to prompt 77.

The contributor guide now routes checks to the guides that own their commands.
The host test guide distinguishes Debug, Release and consumer builds and
provides the strict Doxygen entry point. The version guide names all three
generated outputs and identifies their commit unit with `library.json`. Root
agent guidance reflects the existing CI triggers, first-execution exception
and portable CMake/ESP32-P4 support. The original base, direct-`main` policy,
lead Git ownership and fetch/push/equality rules are preserved. Maintainer
information agrees with `library.json` and the configured origin. No account
or CODEOWNERS addition was needed.

### Source and peer evidence

Inspected the parent and root agent rules, contributor, architecture, variant,
reference, packaging, native example and test guides, the local CI workflow,
`CMakeLists.txt`, `test/consumer/CMakeLists.txt`, `Doxyfile`, and the version
and documentation checkers. The host test option alone requires Python for
portable builds. The tests-OFF consumer links both registered applications
through `DP8382x::DP8382x`. Public Doxygen takes only exported headers as
input, and the negative suite checks the real tool. The native configuration
continues to use the pinned side-by-side ESP-IDF wrapper.

| Live sibling, clean | Paths and disposition |
| --- | --- |
| TUSB32x `6989c77fad3bc4651403942a4c9f7ca3940f859b` | `CONTRIBUTING.md`, `AGENTS.md`, `scripts/generate_version.py`, `tools/test_version_sync.py`, `include/TUSB32x/Config.h`, `src/TUSB32x.cpp`, `examples/common/Tusb32xCli.cpp`, `test/test_compile_contracts.cpp`, `tools/tusb32x_hil_runner.py`. Adopt the dependency-free consumer description, separate configuration directories and distinct version and firmware identity. DP8382x uses its existing tools, fixed P4 scope and `sync`/`check` generator arguments. |
| MB85RC `b64c75df342456ba868e2200968ce55b9f214368` | `Doxyfile`, `CONTRIBUTING.md`, `AGENTS.md`, `scripts/generate_version.py`, `include/MB85RC/Config.h`, `src/MB85RC.cpp`, `tools/hil_runner.py`. Retain strict warnings for public members, enums and parameter documentation. PlatformIO pre-build generation and board matrices lie outside the supported paths. |
| TMP1x2 `8823c989bb967d13e0b76ae9a7519e316c2704d6` | `tools/check_doxygen.py`, `tools/test_check_doxygen.py`, `CMakeLists.txt`, `.github/workflows/ci.yml`, `Doxyfile`, `AGENTS.md`, `scripts/generate_version.py`, `include/TMP1x2/BusOperations.h`, `src/BusOperations.cpp`, `test/cli/test_cli.cpp`, `tools/hil_tmp1x2_runner.py`. Pair actual generated-page checks with checker regression coverage. Keep the existing DP8382x discovery route, temporary output and strict public-only extraction. |

Peer trees were read-only. Their models, authors, CI scope, publishing and
fixture permissions were outside the audit. The lead owned this documentation
slice. Independent review remains the next phase after delivery.

### Focused checks and continuation

On Windows x64 with Python 3.12.10 and Doxygen 1.13.2, the guidance diff passed
the following checks:

- `python scripts/generate_version.py check` confirmed all three outputs.
- `python -B -m unittest discover -s test -p test_version_tool.py -v` passed
  19/19, including version sync in isolated project copies.
- `python tools/check_doxygen.py` checked 328 HTML pages and rejected five
  source fixtures.
- `python -B -m unittest discover -s test -p test_check_doxygen.py -v`
  passed 8/8.
- `python tools/verify_references.py`, `python tools/verify_ledger.py` and
  `git diff --check` passed (29 vendor payloads, 27 extracts, 2,771 local
  links, 97 primary registers, 52 procedures and 35 features).

Host, portable consumer, package consumer and SDK link are **NOT RUN** for
this guidance slice. The prerequisite evidence remains tied to its
tested commit. No shipped source, public declarations, build inputs or runner
behavior changed. Remote CI is **NOT RUN** for 77. The six successful jobs in
prompt 71 cover `9dbea9972dc41058bcfbad81177cd6cb1544c27b`. Physical is
**NOT RUN** (0 cases), with the fixture gates in the prompt 76 acceptance.

Continue phase b with the ownership and simplicity source audit and bounded
HIL protocol/artifact guide and docstring reconciliation. Check allocation,
exception, SDK dependency and timing boundaries and temporary public names.
Confirm the maintained commands against clean-checkout, package and SDK
evidence for the affected inputs. Use the wrapper's native receipts and the
documented package and SDK commands for their distinct checks. Hand off to
independent review once the remaining delivery and focused checks are ready.

## Phase b offline runner checkpoint

The wrapper synchronized the guidance commit
`24fbb3ea9604621108e676a1fa838a1dbe21203b` at 10:10:45 Prague time on 10
December. Its precommit Release receipt
`local-checks/20261210-100651-native-10464/receipt.json` passed configure,
build and 656 native tests on a working tree based on `f417752` with that
guidance diff. The receipt is identified as a precommit run.

Reviewed `test/cli/CMakeLists.txt` and the actual runner dispatch, byte
decoder, session correlation and artifact publication/replay in
`tools/dp8382x_hil_runner.py`, `tools/dp8382x_hil_protocol.py` and
`tools/dp8382x_hil_artifacts.py`. The sibling trees still matched the clean
revisions above. Reopened `tools/tusb32x_hil_runner.py`,
`tools/hil_runner.py` in MB85RC and `tools/hil_tmp1x2_runner.py` to compare
entry-point documentation. Retained DP8382x's plan exit 0 with
`executed: false`, own deadline rules and exclusive JSON/transcript pair.

The [offline walkthrough](../../hil-runner.md#offline-fixture-and-replay)
now groups the registered fixture build, dry-run, execution, pair verification
and raw transcript replay. The guide and Python docstrings distinguish
record decoding, aggregate verdict verification and session/case replay.
The only CLI text change is the preview help. The Unreleased entry records
the walkthrough. The top-level README already links the runner for offline
replay, and no public source Doxygen input or firmware behavior changed.

On Windows x64 with Python 3.12.10:

- `python -B -m unittest discover -s test -p test_hil_protocol.py -q`
  passed 16/16 and the same command with `test_hil_artifacts.py` passed 12/12.
- `python -B test/test_hil_runner.py --fixture C:/esp/build/dp8382x-loop/local-verification/host/test/cli/dp8382x_cli_fixture.exe -q`
  passed 16/16 using the wrapper-built executable.
- Ran the offline walkthrough using that same fixture and
  `--out-dir build/p77-b-runner`. Dry-run printed `executed: false`.
  The fixture, both read-only artifact checks and transcript replay exited 0.
  `fixture-demo` and `replay-demo` each recorded five host-protocol cases
  and identical transcripts of 5,532 bytes with SHA-256
  `521ef7c57afce768f71cf9acd34d3a227b6fccccc3a0c172ff0b0836b8237ea8`.
- `python tools/verify_references.py` and `git diff --check` passed.

Host runner is **PASS** for this focused scope. Portable consumer, package
consumer and SDK link are **NOT RUN** for this slice. Remote CI and physical
remain **NOT RUN**. The host fixture exercises the shared CLI and simulated
MDIO. The earlier acceptance records retain their own revision and scope.

Continue phase b with the ownership and simplicity source audit and remaining
maintenance-command verification. The temporary-name search identified
`include/DP8382x/DP8382x.h`, `include/DP8382x/README.md` and
`src/DP8382xEee.cpp` for source-backed wording review. Inspect those paths
alongside the mask/procedure, transport/owner, CLI dispatch and SDK boundary
sources before review. No independent reviewer was assigned to this bounded
delivery slice.

## Phase b ownership and command checks

The wrapper synchronized the offline-runner checkpoint on `main` at
`d1bb07cf0fd06a4d5d11b700c2844313bb29ce80`. Its precommit native receipt
`local-checks/20261210-101338-native-500/receipt.json` passed 656/656 on
`24fbb3e` with the runner diff. The checks below ran on 11 December 2026 on
Windows x64. Checkout checks used the ownership, documentation and test edits
on top of `d1bb07c`. Archive checks used the clean export of that commit.

### Cable-stop disposition

SNLS647I table 8-47 (PDF page 73) and SNLS783A table 8-48 (page 74)
require a CDCR[14] clear immediately followed by PHYRCR[15] HARD. The
`calibration_recovery` procedure requires quiesced diagnostics, a stopped MAC,
explicit maintenance and HARD admission. Its implementation owns the adjacent
writes and the reset wait. The cable owner reads the same named calibration
mask. Two observations have different consequences.

| First high observation | Verified outcome |
| --- | --- |
| Cable preflight, before mutation | The failed capture retains `0x4102` and owes no cleanup. After take, the electrical owner admits recovery, proves HARD completion and leaves replay owed. A separately budgeted initialization restores the persistent settings. |
| Stop after cable mutation | Stop writes nothing and retains the cable session. Recovery reports `RESULT_PENDING` before take and `CLEANUP_REQUIRED` after take. Ordinary HARD is also refused. Both results keep their own evidence. Phase b allowed a later low read to release the stop gate. The [phase c review](#phase-c-independent-review-and-fixes) corrected that behavior. |

While the bit stays high, the active session has no in-driver transfer to
calibration recovery. The tests separately model a board reset followed by
`invalidateDeviceState(EXTERNAL_RESET)`. Notification performs no MDIO or
clock call. It invalidates the session and discards its saved tuning. A fresh
initialization verifies the persistent profile while the modeled cable tuning
retains its reset default. This is external disposition, with physical reset,
calibration accuracy and diagnostic quiescence still unmeasured.
[Cable stop contract](../../cable.md#stop-cancellation-and-restoration)

A fresh read-only reviewer independently traced the core admission, native
feature gate and saved-state lifetime against the ledger. This review used
the current model for the cross-owner state transition. The lead checked the
finding in `_admitElectrical`, `invalidateDeviceState` and `_finishOperation`,
and exercised the saved-tuning distinction in `test/cable.cpp`. The gates for
DP83825I calibration remain specific to that part.

### Ownership and maintained instructions

- `DP8382x.cpp` constructs one indirect batch, checks admission and accounts
  for its terminal callback. `Phy::execute` serializes the whole batch and
  releases controller ownership before a hardware wait. The core anchors
  the wait to the post-callback observation with the declared clock lag.
  `PhyControl.cpp` reconciles stopped SDK state through public controls.
  SDK raw hooks reject, and `Phy::startFeature` reserves shared silence for
  calibration recovery and releases the reservation on rejected admission.
- The portable core uses fixed storage and borrowed callbacks. `Phy::create`
  uses nonthrowing allocation, a FreeRTOS mutex and an ESP timer. The actual
  P4 compilation database shows `-fno-exceptions` on the core, cable, native
  PHY and SDK reconciliation units. The host fixture and native examples
  build the same `examples/common/Dp8382xCli.cpp` via their CMake inputs.
  No duplicate chip procedure or abandoned layer was identified on these paths.
- Removed numbered implementation references from shipped source, public
  headers and the portable EEE example. The root README already points to
  contributor checks. Updated the cable, electrical, initialization and
  package guides, the wrapper help example, the procedure ledger and the
  changelog. The prompt index now matches the actual first-execution CI policy.
  Vendor files, workflow triggers, maintainer accounts and version outputs
  have no changes.
- Reopened the live peer paths in the source table above, including the
  three version generators, MB85RC Doxyfile, TUSB32x consumer instructions,
  TMP1x2 checker/tests and the relevant transport, CLI, runner and agent
  sources. All three peer revisions and tracked trees still match the table.

### Focused receipts

| Layer | Result |
| --- | --- |
| Host core | **PASS.** GCC 15.1, Ninja 1.12.1, CMake 4.0.1. Debug and Release each passed 14/14, including two intentional failure probes. Additional Release runs of the cable binary with `admission --dp83826e` and `lifecycle --dp83826e` passed 4,620 and 21,961 checks. |
| Pinned SDK host | **PASS.** Ten real-driver host cases covered feature admission, shared silence, reconciliation, raw rejection and factory behavior. The initial build stopped at SDK Git ownership verification. The retry used a process-local safe-directory entry for the exact pinned SDK. |
| Portable checkout | **PASS.** Tests-OFF Release with `-fno-exceptions` linked and executed both standalone consumers, 2/2. |
| Checkout SDK link | **PASS.** Both board-disabled ESP32-P4 apps linked through `scripts\idf.cmd` on ESP-IDF v6.1 `fff9895c82d744c7237be8847347bdd1b07c6643`. Both identity headers report `d1bb07c / dirty`. Basic BIN 800,048 bytes, SHA-256 `e8940600d1a6b4ad06d06ba38f5baaf148ba190e571ce05c97937c554885cc49`. Owner BIN 674,992 bytes, SHA-256 `62003cdaf906fe7c6e333d7be419931b43c3b89cfe80606af7bc1c8b741bd1aa`. |
| Clean package consumers | **PASS on d1bb07c.** All 174 archive files matched. Extracted portable and relocated installed consumers each built and ran. The extracted, board-disabled basic P4 link compiled 20 component units with `unknown / unknown` identity. BIN SHA-256 `d32c46cc980a94bb719e89ed6e9d0abcdb9966aed238b7786db44cf80006c862`. The initial clangd activation failed with permission denied. Setting the caller's temporary directory under the workspace for the verified archive resolved it. |
| Documentation | **PASS.** Doxygen 1.13.2 verified 328 pages and rejected five negative source fixtures. The checker regression suite passed 8/8. |
| Reference, ledger and version tools | **PASS.** `python -B tools/verify_references.py` checked 29 payloads, 27 extracts and 2,783 local links. `python -B tools/verify_ledger.py` checked the primary 97 registers, 52 procedures, 35 features and the variant ledgers. `python -B scripts/generate_version.py check` confirmed three outputs. Version-tool tests passed 19/19. `git diff --check` passed. |
| Remote CI and physical | **NOT RUN** for prompt 77. Prompt 71's six hosted jobs cover `9dbea9972dc41058bcfbad81177cd6cb1544c27b`. Zero fixture cases were run. The identified board, instrument, authorization and open source gates remain as recorded in prompt 76. |

For the focused core checks, configure Debug with
`cmake -S . -B build/p77-b-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug -DDP8382X_BUILD_TESTS=ON`.
Use `build/p76-b2-tests` for the existing Release configuration. In each, run
`cmake --build <dir> --parallel 4 --target dp8382x_cable_tests dp8382x_electrical_tests`
and `ctest --test-dir <dir> -R "(cable_(admission|lifecycle)|electrical_(calibration|lifecycle)|dp8382x_(cable|electrical)_tests_failure_path)" --output-on-failure --no-tests=error`.
For the pinned host build, use `build/p76-b2-tests/pinned`, targets
`dp8382x_native_host_tests dp8382x_native_cli_tests` and the CTest expression
`^(native_(cli_(features|feature_admission|reconciliation|shared_silence)|factory|hard_reset_silence|rejected_raw_reads)|(ai|ae|e)_native_cli_feature_admission)$`.
Rebuild `build/p77-b-noexceptions` and run
`python -B test/check_ci_consumers.py test/consumer build/p77-b-noexceptions`.

The checkout SDK commands used `scripts\idf.cmd -C examples/esp_idf/<app> -B <dir> --no-ccache -D IDF_TARGET=esp32p4 -D SDKCONFIG=<dir>/sdkconfig build`
with `C:/esp/build/dp8382x-loop/76bb` for basic and `76bo` under the same root
for owner. The archive commands in the package guide used
`build/p77-b-export/DP8382x.tar.gz`, the same directory for portable scratch,
`C:/esp/build/dp8382x-loop` for SDK scratch and
`build/p77-b-export/tool-temp` for the caller's temporary directory.
The clean archive SHA-256 is `538b4114edb7435d46214784978952dab1eae4ed3493e54758958ab5e4c7c54c`.
[Package commands](../../packaging.md#source-archive-and-version)

## Phase c independent review and fixes

On 11 December 2026 two fresh read-only reviewers examined the integrated
diff from `f417752` through `3cba73495fa6503412bd903cfa40845cbdca4d62`.
The 00:15:54 wrapper receipt verified equality with `origin/main`.
The 656/656 native receipt `local-checks/20261211-001148-native-2364/receipt.json`
tested the preceding working tree on `d1bb07c` before that commit. The reviewers
used the current model in parallel for the chip state transition and for the
maintainer and runner commands. The lead checked both against source and the
actual diff. The three peer revisions still matched the phase b table.

- **DP83826 calibration.** SNLS647I table 8-47 (p. 73) and SNLS783A table
  8-48 (p. 74) require the deasserting write followed immediately by HARD
  once bit 14 has been read high. A subsequent low read used to clear that
  obligation in both the electrical and cable owners. The recovery operation
  now retains the high observation, uses the latest word for its clear, and
  submits both writes in the same terminal callback. The shared reset path also
  blocks standalone HARD from another feature before its command. A retried
  cable stop can deliver a new low sample while retaining the cleanup barrier.
  Reporting a modeled external reset discards the cable session and its saved
  tuning. The DP83825I high/low stop test follows its separate live gate in
  SNLS638C table 7-32 (p. 58). Its calibration recovery remains unsupported.
- **Offline verdicts.** The PowerShell walkthrough now checks each native
  exit before advancing. Replaying stdout alone cannot establish that the
  original child exited successfully. A fresh Release fixture run and its
  replay each passed five host protocol cases. A collision exited 2, kept
  the original pair intact and created no replay. An empty CTest selection
  exited 8 before the fixture ran. The SDK wrapper guide now links the
  actual board-disabled project commands with build-local SDK configuration.

### Phase c checks

The following checks ran on Windows x64, GCC 15.1, Ninja 1.12.1, CMake 4.0.1
and Python 3.12.10, on the phase c working tree based on `3cba734`.

| Layer | Result |
| --- | --- |
| Host behavior | **PASS.** Before the production fix, `cable_admission`, `cable_lifecycle` and `electrical_calibration` each failed at the expected transition. After the fix, Debug and Release each passed 49/49. The three explicit DP83826E Release cases passed 4,625, 21,007 and 4,029 checks respectively. |
| Host CLI and SDK | **PASS.** `cli_hil_runner` and `cli_diagnostic_transcript` passed. The ten pinned real-driver host cases passed with the phase b filter on ESP-IDF v6.1 `fff9895c`. |
| Portable checkout | **PASS.** Both Release tests-OFF consumers linked and ran with `-fno-exceptions`. |
| Documentation and source | **PASS.** Doxygen 1.13.2 verified 328 pages and rejected five fixtures. All eight checker tests and 41 primary ledger tests passed. The reference and ledger validators and Git whitespace checks passed. |
| Clean package consumers and checkout SDK links | **NOT RUN** on the phase c diff. Phase d must use the new synchronized revision for the source archive, relocated consumers, both checkout P4 links and the extracted basic P4 link. |
| Remote CI and physical | **NOT RUN** for prompt 77. The six historical CI jobs cover `9dbea9972dc41058bcfbad81177cd6cb1544c27b`. Zero physical cases ran. Fixture and qualification gates remain open. |

Use the phase b build directories `build/p77-b-debug` and `build/p76-b2-tests`.
In each, build `dp8382x_cable_tests dp8382x_electrical_tests dp8382x_interface_tests`
and run the following selection. Run the Release cable binary with `admission`
and `lifecycle` and the electrical binary with `calibration`, each followed
by `--dp83826e`. The two non-chip walkthrough failure cases used the
documented PowerShell block with a pre-existing run name and with a CTest
filter matching zero registrations. Logs and receipts are under `build/p77-c`.

```sh
ctest --test-dir <dir> -R '^((ai_|ae_)?(cable_|electrical_)|p25_diagnostics$|p22_cable$|dp8382x_(cable|electrical)_tests_failure_path$)' --output-on-failure --no-tests=error
```

The wrapper committed the reviewed fixes at `7405573`. Phase d verified
that commit from a clean checkout.

## Phase d acceptance

Prompt 77 is **COMPLETE**. On 11 December 2026 the wrapper verified that
`main` and `origin/main` both pointed to
`7405573053c30f0aa66950841221770bb8b543d5`. The clean acceptance receipt is
`local-checks/20261211-003118-acceptance-55452/receipt.json`. Its source and
working-tree fingerprints match. The two independent reviews and their
regressions are recorded above. The closeout changes only this report and the
progress row.

| Layer | Acceptance at `7405573` |
| --- | --- |
| Host | **PASS.** The wrapper configured and built Release with tests ON in `C:/esp/build/dp8382x-loop/local-verification/host`. All 656 CTests and the whitespace check passed. The separate pinned SDK host build passed all ten phase c cases. |
| Portable checkout | **PASS, 2/2.** Both tests-OFF Release consumers ran with exceptions disabled in `build/p77-b-noexceptions`. |
| Clean package consumers | **PASS.** All 174 archive files matched the commit. The extracted portable application and the relocated installed `find_package` consumer both built and ran with GCC 15.1.0, CMake 4.0.1 and Ninja 1.12.1 on Windows x64. The 988,233-byte archive has SHA-256 `c5a412d7dbcf2ef9fd567036b1d778af901143831d4bfcc4eeef1a82e6fd99aa`. |
| ESP32-P4 SDK link | **PASS, 3/3.** Both checkout images embed the full tested SHA and have clean identity headers. The archive checker verified all 20 component compilation units and the extracted basic image with `unknown / unknown` Git identity. All three builds disabled `CONFIG_DP8382X_BOARD_READY` and used ESP-IDF v6.1 at `fff9895c82d744c7237be8847347bdd1b07c6643`. |
| Documentation and tools | **PASS.** Doxygen 1.13.2 verified 328 pages and rejected five negative source fixtures. The checker, version and primary ledger regression suites passed 8/8, 19/19 and 41/41 with Python 3.12.10. Version drift, reference integrity, ledger and local link checks passed. |
| Remote CI | **NOT RUN** for prompt 77. The six successful prompt 71 jobs cover `9dbea9972dc41058bcfbad81177cd6cb1544c27b`. |
| Physical | **NOT RUN, 0 cases.** The identified, electrically verified DP83826IRHBR assembly, matched firmware/console and cold-boot grant remain prerequisites for prompt 72. Prompt 73 Q4 also needs released LED outputs, replayable acquisition, decoded MDIO and restoration authorization. All thirteen decisions remain open, alongside the exact-part SFD clarification, optical and RMII measurements, and native RX quiescence evidence. |

| Board-disabled image | BIN bytes | BIN SHA-256 | ELF SHA-256 |
| --- | ---: | --- | --- |
| Checkout basic | 800,128 | `1d3640ae1841dc76a2ea27ddd589c3e1536179bfe32dd61210794a01c5354a0a` | `803568c2cdb8441334cf98e49cfe6dd4104171d95eab6588340011a1a6ff2c4e` |
| Checkout owner | 675,072 | `19fc68e4f20401ed2a3c4b9c50eee36a0523fdcc34344b01b762331b70fb7307` | `3648f7a408ef0663ebca1d7a7b1029d75788f749d14af5c710c7ea0970552af1` |
| Extracted basic | 800,064 | `d2c33c0e836a24c94a6851321db2ceb09d609d6e2bd9183dcf0b064a00f6c367` | `fb2b14dfb409500d614132e20a50004a6f6973bdcf2a3182b657aed65575dce4` |

The first checkout links reported unknown identity and the first archive SDK
check stopped at Git exit 128. The process-local Git configuration for the SDK
had replaced the checkout's existing safe-directory entries. A further wrapper
attempt stopped at its SDK revision check. The successful runs preserved the
inherited entries and appended the exact SDK checkout path in the child
environment. The final image checks verified the project name, ESP32-P4 chip ID,
ROM checksum, validation hash, embedded source SHA and matching ELF digest
for both checkout images. `readelf -h` confirmed both were 32-bit RISC-V
executables.

The phase d logs are in `build/p77-d`. The two checkout links used the phase b
`scripts\idf.cmd` commands and short build directories. The exported SDK build
used `build/p77-d/tool-temp` for `TMPDIR`, `TEMP` and `TMP`. The pinned host
cases and tests-OFF consumers used the phase c targets and selection.

```text
git archive --format=tar.gz -o build/p77-d/DP8382x.tar.gz 7405573053c30f0aa66950841221770bb8b543d5
python -B tools/check_package.py build/p77-d/DP8382x.tar.gz --consumers --work-dir build/p77-d
python -B tools/check_package.py build/p77-d/DP8382x.tar.gz --sdk --windows-clangd-archive C:/esp/v6.1/tools/dist/clangd-esp-21.1.3_20260408-x86_64-w64-mingw32.tar.xz --work-dir C:/esp/build/dp8382x-loop
```
