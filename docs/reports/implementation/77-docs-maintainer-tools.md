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
