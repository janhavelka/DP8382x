# Prompt 70 — Bounded archives and extracted consumers

## Assessment and ownership

The wrapper verified `main` equal to `origin/main` at
`7dd5e55e620dcda2dff6f01bd60fc58878b9c0af` on 2026-12-01 at 11:22:22 Prague
time. Its parent `86666f0` passed the 651-case native acceptance for prompt
69. The two-path closing commit matches `commit_20261201-110203.json`.
Prompt 68 supplies the two-instance portable application and prompt 69 supplies
the committed source membership, SDK manifest and portable CMake install/export.
Prompt 70 owns no ledger procedures.

| Reference | Audit and decision |
| --- | --- |
| TCA9548A `63b356afd6cb90642628e407548cacea3851aa96`, clean | `tools/check_package.py:61–205` and `.github/workflows/ci.yml:94–97` show expected membership, a private snapshot, bounded commands and a separate consumer. No dedicated checker negatives were registered in the audited tree. |
| SCD41 `de7d79754970a6853f6f935493e30937d05f867d`, clean | `tools/check_clean_consumer_compile.py` (`safe_extract`, `compile_link_run`), `tools/check_package_contents.py`, `tools/test_audit_guards.py:33–96` and workflow lines 63–64 and 168–177 show membership, containment and negative tests. The DP8382x checker writes validated regular files individually and uses the committed Git export. |

Both sibling audits reopened `AGENTS.md`, `include/<peer>/Config.h`,
`src/<peer>.cpp`, `examples/01_basic_bringup_cli/main.cpp` and the respective
`tools/tca9548a_hil.py` and `tools/scd41_hil_runner.py`. The builds and evidence
stay separate from checkout and fixtures. PlatformIO is outside the supported
package paths. The lead implemented and checked the package changes.

## Phase (b) implementation

`tools/check_package.py` bounds one compressed snapshot and its actual expanded
tar bytes. It checks framing, the global PAX commit record, exact tracked
file and directory membership, path safety and contents before extraction.
The host build runs the exported tests-OFF application and a separate
`find_package` probe from a relocated installation. Build environments are
isolated, and the checker keeps workspace files in a temporary directory.
`tools/package_process.py` limits combined child output and elapsed time and
terminates the Windows Job Object or POSIX process group. The fixtures cover
archive rejection, snapshot replacement, child failure, output cap, timeout
and cleanup. The README's packaging link still applies. The packaging and test
guides and the changelog describe the new checks.

| Evidence at the phase (b) base | Result |
| --- | --- |
| Source archive | **PASS.** `git archive --format=tar.gz -o build/p70-b/DP8382x.tar.gz HEAD` exported 174 files and 20 directories. SHA256 `bdbe719fefa48ebcb11b7ddbf6395c8a3abca902cb279f22fbc97ee417a1e1bd`. It measured 971355 compressed bytes, 4167680 expanded bytes and 4019308 file bytes. The exact blob checks include the MIT license and reference notices. Vendor archives and derived text, fixtures, development tools and build outputs are absent. |
| Portable/package consumers | **PASS, 2/2.** `python -B tools/check_package.py build/p70-b/DP8382x.tar.gz --consumers --work-dir build/p70-b` checked the exported version and generated `unknown` for both Git identity fields with Git disabled. The renamed portable application and the relocated `find_package` executable both built and ran. The installed portable headers and MIT license matched the export. Windows x64, GCC 15.1.0, CMake 4.0.1, Ninja 1.12.1, Release and Python 3.12.10. See `build/p70-b/portable.log`. |
| Tool fixtures and documentation | **PASS.** Python discovery ran 337 cases with 75 skips, including 16 package cases and 19 version cases. Generated version, reference integrity, ledger and whitespace checks passed. Doxygen generated 326 pages and rejected two negative cases. Logs are under `build/p70-b`. |
| Extracted SDK link | **BLOCKED before configure.** `python -B tools/check_package.py build/p70-b/DP8382x.tar.gz --sdk --work-dir C:/esp/build/dp8382x-loop` reached the exported wrapper for ESP-IDF v6.1 at `fff9895c82d744c7237be8847347bdd1b07c6643`. Activation exited 1 because the local sandbox could not discover the `esp-clangd` executable. See `C:/esp/build/dp8382x-loop/p70-sdk.log`. No ELF or native archive provenance was obtained. |
| Native host, remote CI and physical | **NOT RUN for the phase (b) edit.** The wrapper owns native acceptance. First-execution remote CI belongs to prompt 71. |

Phase (c) reviews the committed diff in two fresh read-only threads, one for
archive framing and containment, and one for child processes and consumers.
Phase (d) needs exact-revision archive runs and a matching native receipt.
The extracted SDK link remains an open gate.
