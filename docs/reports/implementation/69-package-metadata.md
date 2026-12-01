# Prompt 69 — Version and package metadata

## Phase (a) assessment

The wrapper verified `main` equal to `origin/main` at
`23306788678efaff0e948b38f808b1757cd835dc` on 2026-12-01 at 10:09 Prague
time. The closing prompt 68 change matches `commit_20261201-095008.json`,
its parent `3debb0ba2ce697c4d37639523e2892d683ac3708` and its two documentation
paths. The parent passed 651/651 native tests in its exact-revision receipt.
Prompt 10 provides the strict release generator and fixtures. All 14 version
tests and the release check passed before implementation. Prompt 69 owns no
silicon ledger procedures. [Prompt 10](10-version-tooling.md) ·
[Prompt 68](68-portable-owner-consumer.md#phase-d-final-verification)

| Reference | Audit and decision |
| --- | --- |
| TMP1x2 `0791429f8fce1170e2082f1b011456fc461318b8`, clean | Reopened `scripts/generate_version.py` (`_expected_outputs`, `_sync_outputs`, `main`), `tools/test_version_sync.py`, CMake, manifests and `AGENTS.md`. Adopted one expected-output pass and conditional component selection. Reviewed `include/TMP1x2/Config.h`, `src/TMP1x2.cpp`, `examples/esp_idf/basic/main/main.cpp` and `tools/hil_tmp1x2_runner.py` for framework boundaries. The root has no portable install/export. |
| MB85RC `a9a83cafd6cd84cd41e7233332e854d9c32cde47`, clean | Reopened `tools/check_metadata_consistency.py`, CMake, manifests, `AGENTS.md`, `CONTRIBUTING.md` and `CODEOWNERS`. Reviewed `include/MB85RC/Config.h`, `src/MB85RC.cpp`, `examples/espidf_basic/main/main.cpp` and `tools/hil_runner.py`. Adapted check diagnostics and contributor guidance. The root registers an IDF component. The DP8382x six-field manifest, strict generator, maintainer and P4 support remain project-owned. |
| ESP-IDF v6.1 `fff9895c82d744c7237be8847347bdd1b07c6643` | `tools/cmake/component.cmake` and `tools/cmake/scripts/component_get_requirements.cmake` both provide `idf_component_register`. `components/esp_eth/CMakeLists.txt` exposes `esp_event`, which `Phy.cpp` also calls directly. The adapter's public headers use `esp_eth`, `esp_timer` and FreeRTOS. |
| DP8382x `2330678` | The Git remote is `https://github.com/janhavelka/DP8382x.git`. `LICENSE` records the copyright and MIT terms. The author entries in `library.json` match `scripts/generate_version.py::AUTHORS` and identify Jan Havelka as maintainer. `src/PartTable.h`, `docs/identity.md`, `docs/variants.md` and `docs/esp-idf.md` supply exact software admission. Core and SDK source membership are separate. The project has no CI workflow at this stage. |

## Phase (b) implementation

The lead extended the version generator and its named tests, declared the SDK dependencies, added the
portable install and export, and documented the package contract. The release
version is still `0.1.0`. The generator prepares all three outputs before
replacing changed files. The portable install exports `DP8382x::DP8382x`, seven
headers, the static library and its MIT license. Its config uses relative
installation paths and exact version matching on request. The source archive
keeps the adapter, examples and reference notices. Its checker compares exact
file and directory membership and blob contents with the committed tree, and
rejects local user paths. [Packaging](../../packaging.md) ·
[Contributor guide](../../../CONTRIBUTING.md)

| Evidence on the phase (b) edits based on `2330678` | Result |
| --- | --- |
| Version and source documentation | **PASS.** `python scripts/generate_version.py sync` and `check`, 17/17 version tests and Python discovery (319 tests, 75 skipped). Doxygen generated 326 pages and rejected both negative fixtures. Reference integrity, ledger and whitespace checks passed. Logs are under `build/p69-b`. |
| Portable build-tree and installation | **PASS.** Windows x64, GCC 15.1.0, Release/Ninja. Built the tests-OFF library in `build/p69-b/portable/lib`, installed to `portable/prefix`, then built and ran `test/consumer` (2/2). A separate CMake 3.16 project using only the installed headers and library passed 2/2 in `portable/probe`. Its sources exercise `healthSnapshot` and `decodeDp83822Peak`, and check the release string. Git, Python, Doxygen and idf.py were absent from the process PATH. The inventories show 18 portable units, seven installed headers, C++17 propagation and no checkout paths in the package config. |
| SDK link | **PASS, 2/2.** The board-disabled basic and owner examples linked using `scripts/idf.cmd`, ESP32-P4 and the pinned SDK above. Builds in `C:/esp/build/dp8382x-loop/p69b-{basic,owner}` contain both native and all 18 core units. Their identity headers record `2330678` and `dirty`. See `build/p69-b/p4-{basic,owner}.log` and `source-selection.txt` for inventories and ELF hashes. |
| Source archive | **PASS for preview.** A real `git archive --worktree-attributes --format=tar.gz` of the base revision produced 190 members and omitted all eight excluded paths. A separate 194-member preview with the edited and added package files passed the payload checker. The checker rejected the base payload against the projected objects. Exact `git archive --format=tar.gz` of the reviewed commit remains pending in phase (d). |
| Native acceptance, remote CI and physical | **NOT RUN for this revision.** The wrapper owns native acceptance. First-execution remote CI belongs to 71. The P4 links supply SDK build evidence. |

## Phase (c) independent review and fixes

The wrapper verified `main` equal to `origin/main` at
`19be234de61191f224beac35657be0a3ec5b94da`. The parent and all 17 changed
paths matched the implementation request. Two fresh read-only reviewers used
the session model in parallel for the generator failure paths and the separate
CMake, SDK and source archive contracts. The lead reproduced their findings.

| Finding on the implementation checkpoint | Fix and verification on the phase (c) edits |
| --- | --- |
| A quoted duplicate top-level component version passed `check`. | Both commands reject the duplicate. A version bump preserves nested keys and trailing CMake and YAML comments. All three committed release outputs still match `0.1.0`. |
| Failure creating the second temporary file updated only the header. | All changed temporary files are written and closed before replacement begins. Injected preparation failure preserved all three files. Injected failure during the second replacement left a detectable partial update. A subsequent sync repaired it and both failure paths cleaned up the temporary files. |
| The checker accepted changed line endings in the shipped command wrapper. The lead also found that JSON-escaped Windows user paths passed its path check. | The checker now requires CRLF at every line break in a command file and recognizes escaped user paths. It accepted all 194 members of the genuine `19be234` archive and rejected a copy with one changed newline. |
| The assessment cited a root `AUTHORS` file. | Corrected the citation to the generator constant, manifest and license. The authors, remote and MIT license agree. |

Windows, Python 3.12.10. Focused discovery of `test_version_tool.py` and
`test_package_payload.py` passed **19/19** and **2/2** respectively.
The portable install/export and SDK source inventories agreed with the phase (b)
build receipts. The wrapper's edited-tree native receipt on parent `2330678`
passed 651/651 tests.

## Phase (d) final verification

The wrapper verified `main` equal to `origin/main` on 2026-12-01 at 10:48 Prague
time at `86666f0a4a4af030def47cd907aa5527c6515b7d`. Its parent `19be234` and
the seven changed paths match `commit_20261201-103204.json`. The working tree
was clean at acceptance. The phase (c) diff changes Python tools, tests and
documentation. Core, adapter, example, version output and CMake build inputs
retain the phase (b) evidence.

| Evidence layer | Result |
| --- | --- |
| Native host | **PASS, 651/651.** Exact clean checkpoint on Windows x64, GCC 15.1.0, CMake 4.0.1, Ninja 1.12.1, Python 3.12.10 and Release. Whitespace, configure, build and registered CTest all exited 0 in `local-checks/20261201-110203-acceptance-18196/receipt.json`. |
| Version and source documentation | **PASS.** `python -B scripts/generate_version.py check` matched the three `0.1.0` outputs. Focused Python discovery passed 19/19 version and 2/2 package payload tests. `tools/check_doxygen.py` checked 326 generated pages and rejected both negative fixtures. Reference and ledger checks passed. |
| Portable/package consumers | **PASS.** The phase (b) Release build-tree tests and installed `find_package` tests each passed 2/2. Their source and build inputs are unchanged. The retained `build/p69-b/portable` receipts show 18 portable units, seven installed headers, the installed MIT license and a prefix-relative C++17 target. |
| Source archive | **PASS.** `git archive --format=tar.gz -o build/p69-c/DP8382x.tar.gz HEAD` and `python -B tools/check_package.py build/p69-c/DP8382x.tar.gz` verified all 194 members at `86666f0`. `Get-FileHash -Algorithm SHA256` returned `97b03060ee865055ae5d66d61f745523f138ddbe4b575349f7ee243bb537d63d`. Git export attributes excluded all eight contract paths. |
| SDK link | **PASS, 2/2 for phase (b) build inputs.** Both board-disabled ESP32-P4 examples linked using ESP-IDF v6.1 at `fff9895c82d744c7237be8847347bdd1b07c6643`. Both generated identity headers still record dirty `2330678`. Clean-identity refresh at `86666f0` was **BLOCKED** before configure by SDK activation under the sandbox account. After a process-local Git ownership exception, activation reported `esp-clangd` unavailable and the sandbox denied access to its directory. See `build/p69-c/p4-{basic,owner}-acceptance.log`. |
| Remote CI | **NOT RUN.** The first-execution checkpoint belongs to prompt 71. |
| Physical | **NOT RUN.** Fixture qualification remains separate from build and package evidence. |

Prompt 69 is complete. Prompt 70 owns bounded extraction, negative archive
fixtures, extracted and relocated consumers, and the missing-Git identity test.
