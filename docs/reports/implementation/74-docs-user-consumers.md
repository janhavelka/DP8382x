# Prompt 74 quick starts and consumer journeys

## Phase b delivery

Started on clean `main` at `f046513c7eb28eada59ac5f056b9b3676bc6973d`.
The wrapper verified equality with `origin/main` on 5 December 2026 at 02:51
Prague time. The prompt owns documentation and verification. No silicon
ledger procedures are assigned to stage 74.

Inputs include the running [portable owner](../../../examples/portable/basic/README.md)
from 68, the [CMake and component exports](../../packaging.md) from 69,
and [clean consumer acceptance](70-package-export-consumers.md#phase-d-final-verification)
from 70. [Cold-boot readiness](72-hw-link-campaign.md) and
[feature campaign readiness](73-hw-feature-campaign.md#phase-d-acceptance-5-december-2026)
still require actual measurements and grants. This stage uses offline input,
real linked SDK images and local archive evidence.

### Current source audit

| Read-only reference | Revision and current convention |
| --- | --- |
| MB85RC | Clean `a9a83cafd6cd84cd41e7233332e854d9c32cde47`. Reopened `AGENTS.md`, `CONTRIBUTING.md`, `docs/DEVICE_REFERENCE.md`, `docs/IDF_PORT.md`, `docs/RELEASE_CHECKLIST.md`, `include/MB85RC/Config.h`, `src/MB85RC.cpp`, `examples/espidf_basic/main/main.cpp` and `tools/hil_runner.py`. Adopt the split between device evidence, SDK build, and qualification. Adapt terminal callback and lifetime guidance to complete shared MDIO batches and explicit restoration. S2/S3 targets and per-I2C-call timing do not transfer. |
| TMP1x2 | Clean `0791429f8fce1170e2082f1b011456fc461318b8`. Reopened `AGENTS.md`, `Doxyfile`, `tools/check_doxygen.py`, `tools/test_check_doxygen.py`, `include/TMP1x2/Config.h`, `src/TMP1x2.cpp` and `tools/hil_tmp1x2_runner.py`. Adopt generated API visibility and negative input checks. Keep the existing DP8382x public-header-only inputs and separate Markdown link coverage. |
| TCA9548A | Clean `63b356afd6cb90642628e407548cacea3851aa96`. Reopened `AGENTS.md`, `include/TCA9548A/Config.h`, `src/TCA9548A.cpp`, `examples/espidf_basic/main/main.cpp`, `tools/tca9548a_hil.py` and `tools/test_hil_artifacts.py`. Adopt the separation between dry plan success and executed verdict. The DP8382x dry plan reports `executed: false`. An incomplete execution can be INCONCLUSIVE. |
| FieldCore-node | Clean `b5ab02a9a0246bd258a9c61031bf96f216e3163e`. Reopened `AGENTS.md` and `src/devices/i2c/Ina228Module.cpp` around status mapping, uncertain effects and copied observations. Keep the instance owner and copied evidence pattern. Use the actual DP8382x operation and result calls. |
| DP8382x and ESP-IDF | Checked `src/PartTable.h`, `include/DP8382x/{Config,DP8382x}.h`, `include/DP8382x/esp_idf/Phy.h`, `examples/portable/basic/{main,SimulatedMdio}.cpp`, `examples/esp_idf/{basic,owner}/main/main.cpp`, example CMake settings, shared CLI, runner, package checker and `.github/workflows/ci.yml`. Native links use ESP-IDF v6.1 at `fff9895c82d744c7237be8847347bdd1b07c6643`. |

The root and native example index now lead with the actual tests-OFF C++ and
board-disabled P4 builds. The root support table lists software-admitted parts
and links exact-part feature restrictions. Configuration, observed values,
trust, health, resolved link and application readiness have separate uses.
The portable owner and firmware integration guides show recovery after an
uncertain configuration write and distinguish its result from restoration.
The packaging guide points to the real SDK component wiring. CLI and runner
guides give a safe offline entry and keep fixture actions opt-in.

Reviewed the public comments for binding, live link, snapshots, polling, result
delivery and native reconciliation. The shipped declarations and generated pages
already describe those contracts, so the changes are in the maintained guides.
The changelog already records software and physical boundaries. This checkpoint
changes guidance and adds verification evidence without a version, API, package
behavior or workflow change.

### Focused checks on phase b

| Layer | Result |
| --- | --- |
| Portable archive and installed consumers | **PASS.** `git archive --format=tar.gz -o build/p74-b/DP8382x.tar.gz HEAD` and `python -B tools/check_package.py build/p74-b/DP8382x.tar.gz --consumers --work-dir build/p74-b` verified 174 files and ran both clean consumers. Archive SHA-256 `441ab41fc062a92d36001f6c15a26f124b0b116dc3af88f3d9189c03093ccecc`. The checker disabled package registries and Git discovery. The separate documented Release/Ninja quick start ran with tests OFF from `build/p74-b/portable-extracted`, with CTest **1/1**. The intentionally lost acknowledgement reported `MDIO_TIMEOUT/-37`, possible mutation, cleanup owed and successful release. Token 5 restored the profile. Windows x64, CMake 4.0.1, Ninja 1.12.1 and GCC 15.1.0. |
| Console and runner | **PASS for host protocol.** Submitted `help`, `help configuration`, `session p74-help`, `application status`, `cached link` and invalid `configuration apply an invalid` to the compiled host fixture. Request 6 returned `INVALID_PARAM` with `reason=arity`. The runner's help and both host and placeholder serial dry plans executed no cases and opened no serial port. A fresh `run-fixture` with suite `fixture-operations`, host/sim-mdio, DP83826I, RMII, address 1 and nonce `p74-fixture` passed and replayed from `build/p74-b/quickstart-fixture.json` (13 commands, 5,531 transcript bytes). The accepted prompt 73 simulated WoL artifact also replayed PASS, including restoration. Python 3.12.10. |
| Documentation | **PASS.** `python -B tools/check_doxygen.py` with Doxygen 1.13.2 verified 326 HTML pages and two negative fixtures. Independently generated HTML with `doxygen Doxyfile` and inspected portable `DP8382x`, `Config` and native `Phy` pages for operation/result names, borrowed lifetime and reconciliation. `python -B tools/verify_references.py`, `python -B tools/verify_ledger.py`, `python -B scripts/generate_version.py check` and `git diff --check` cover archived evidence, local paths and metadata. The reference check passed for 29 payloads, 27 extracts and 2,720 local links in 297 Markdown files. A separate local heading check resolved all 51 fragment links in the changed documents. Online freshness was not assessed. |
| Native host | **NOT RUN for this edit.** The wrapper owns standard native acceptance. The prerequisite receipt `local-checks/20261205-023527-acceptance-97332/receipt.json` passed 656/656 at `3e6ccfb`. Only reports/progress changed from that receipt to the phase b base. |
| Remote CI | **NOT RUN for stage 74.** Prompt 71 recorded six passing jobs at `9dbea9972dc41058bcfbad81177cd6cb1544c27b`, run `47338367682` attempt 1. |
| Physical | **NOT RUN (0 cases).** The first instrumented cold boot still needs an identified, electrically verified DP83826IRHBR assembly, a matched image and console, and an exact grant. All thirteen subsequent feature decisions remain open, including Q4 and the exact-part SFD clarification. |

### Native SDK links

Checkout basic and raw owner built with GPIO/PHY startup disabled and UART0
at 115200 baud. Logs and offline evidence are under `build/p74-b`. The build
command was `scripts\idf.cmd -C examples/esp_idf/<app> -B <dir> --no-ccache -D IDF_TARGET=esp32p4 -D SDKCONFIG=<dir>/sdkconfig build`.
The short build directories were `C:/esp/build/dp8382x-loop/74bb` and
`C:/esp/build/dp8382x-loop/74bo`. No images were flashed.

| SDK link | ELF SHA-256 |
| --- | --- |
| Checkout basic PASS | `bb4f06cd7a0871d6fbec2f006e09efa236b0c423e6011fa767e7a948a60d8ae7` |
| Checkout raw owner PASS | `1ef7eb83dd0e7f82b19c21d4b123c0101379404a4e3e539f887065426fed88d2` |
| Extracted basic PASS | `99b0258656899500551c66f731d9f8ef39b3bdc6ffa17d78df11f5ce245269d1` |

Both checkout identity headers report `f046513c7eb28eada59ac5f056b9b3676bc6973d`
and `dirty` for the working tree. The owner was rebuilt after correcting the
process-local Git ownership setting so identity could be read.

The extracted check used
`python -B tools/check_package.py build/p74-b/DP8382x.tar.gz --sdk --windows-clangd-archive <pinned-archive> --work-dir C:/esp/build/dp8382x-loop`.
Use the reviewed archive named in the [package guide](../../packaging.md#source-archive-and-version).
Initial attempts hit Git ownership and activation errors. The successful retry
used process-local Git ownership entries for the repository and SDK and set
`TEMP`, `TMP` and `TMPDIR` to `build/p74-b/sdk-temp` outside `C:/esp`.
`sdk-package-scoped.log` records 20 compiled library units, a 799,216-byte
BIN, SHA-256 `6dfa2e2d47ada5017c345d90df08a4b736dab7ac9e61c937b9b5107e2b8d5c25`,
closed board gate, verified image/ELF linkage and Git identity `unknown` /
`unknown`. These links establish local SDK build evidence only.

## Phase c independent review

Two fresh read-only reviewers used the current model in parallel. One traced
the quick starts, API and ownership against the implementations. The other
checked package consumption, console, runner and evidence. Both reviewed the
phase b change from `f046513` to `e2eac55a949c63825fe55b4ad8169f5518440728`,
which the wrapper verified equal to `origin/main` at 03:23 on 5 December.

| Finding | Checked disposition |
| --- | --- |
| Windows SDK prerequisites and board gate | The root and example quick starts now identify the external launcher and pinned checkout checked by `scripts/idf.ps1`. Each example puts `SDKCONFIG` in its own initially empty build directory. The phase b basic and owner configure logs show this setting. Both resulting configs disable `DP8382X_BOARD_READY` and select UART0 at 115200. The basic application requests DHCP only on an enabled board. |
| Revision-4 diagnostics | Corrected the API guide against `src/DP8382xDiagnostics.cpp` and the A-grade procedure map. Both grades have typed loopback and BIST sessions. The phase b native log records passes for `ai_loopback_matrix`, `ae_loopback_matrix`, `ai_bist_measurements` and `ae_bist_measurements`. |
| Extracted documentation | Compared tar members with the landing guides. The root, portable example, firmware integration and CLI now identify links to development-only tests, reports and prompts. The SDK setup guide, wrappers and portable example source are present in the archive. |
| Console synchronization | Corrected the first-use sequence against the sender contract. In `build/p74-c/session.log`, the compiled fixture echoed the fresh nonce and expected identity at request 1 before the sender issued either help command. All six responses matched boot and request. The host returned `UNSUPPORTED` for `application status`, `OK` for `cached link` and `INVALID_PARAM` with `reason=arity` for the malformed configuration command. |
| Runner variants | Checked all nine grades in the protocol's `VARIANTS` and added directions for DP83825I RMII roles and DP83822 media. The documented `dry-run --suite fixture-operations` command with the applicable grade, role and medium wrote nine plans to stdout, each with `executed: false`. Copies are in `build/p74-c`. |

On Windows, `python -B tools/dp8382x_hil_runner.py verify-artifacts` passed
for both `build/p74-b/quickstart-fixture.json` (13 commands) and
`build/p73-d/accepted-wol.json` (simulated restoration). Recomputed SHA-256
matched the phase b archive and both checkout ELFs. The archive consumer and
three SDK link results above apply to their listed inputs. The wrapper's
precommit native receipt `20261205-031913-native-31876` passed 656/656 on
the phase b working tree based on `f046513`.

The phase c working tree passed `python -B tools/verify_references.py`
(29 vendor artifacts, 27 extracts and 2,723 local links in 297 Markdown
files). A local heading check resolved all 58 fragment links across the 11
prompt documents, and `git diff --check f046513 --` passed. Online
freshness was outside this local check.

## Phase d acceptance

Accepted on Windows x64 on 5 December 2026 at
`8f521bccc3ae038a36f0d771f10371d8cf127113`. The wrapper verified `main`
equal to `origin/main` at 03:55:39 Prague time. Its clean-source acceptance
receipt `local-checks/20261205-040204-acceptance-36092/receipt.json` identifies
this exact revision. Two fresh read-only reviewers using the current model
checked the accepted diff in parallel. One traced portable API, ownership and
recovery against shipped source. The other traced SDK setup, package wiring,
CLI correlation and runner input. Both found the documented journeys usable.
The standalone package build command uses the example-local SDK configuration.
The root and native example quick starts give an explicit build-local
`SDKCONFIG` for repeated checkout builds.

| Layer | Acceptance |
| --- | --- |
| Native host | **PASS.** Wrapper Git whitespace, Release configure, build and CTest all exited 0. CMake used Ninja with `DP8382X_BUILD_TESTS=ON` under `C:/esp/build/dp8382x-loop/local-verification/host`. CTest passed **656/656** in 252.61 seconds. |
| Portable and package consumers | **PASS.** `git archive --format=tar.gz -o build/p74-d/DP8382x.tar.gz HEAD` and `python -B tools/check_package.py build/p74-d/DP8382x.tar.gz --consumers --work-dir build/p74-d` checked 174 files and built and ran both the extracted and relocated consumers. Archive SHA-256 `57bee34ec54672849e8126f056c4d748f2ff676e57661c5511bc19976f483385`. The documented tests-OFF Release quick start also passed **1/1** from the separate `build/p74-d/portable-extracted` tree. It retained the simulated timeout and restored the profile. CMake 4.0.1, Ninja 1.12.1 and GCC 15.1.0. See `consumers.log` and `portable-quickstart.log` under `build/p74-d`. |
| Archived SDK component | **PASS.** Ran `python -B tools/check_package.py build/p74-d/DP8382x.tar.gz --sdk --windows-clangd-archive <pinned-archive> --work-dir C:/esp/build/dp8382x-loop` with the same pinned Win64 clangd archive used in phase b, process-local Git ownership and a temporary directory at `build/p74-d/sdk-temp`. The archived `scripts/idf.cmd` linked the basic project and 20 component units on ESP-IDF v6.1 at `fff9895c82d744c7237be8847347bdd1b07c6643`. The board gate was closed and firmware Git identity was `unknown / unknown`. The checker verified the 799,216-byte image and ELF linkage. BIN SHA-256 `7f09821303756ddb17cc9e5cc31e91ec0c5543bf5a49318901ddc6fbfd5dce55`. ELF SHA-256 `4a9f53ad576512bcf780fb31b95abf6ff6decfbbd179e7953ff47a4e33b0e9ad`. See `build/p74-d/sdk.log`. Checkout basic and owner links retain their phase b identities. |
| Console and runner | **PASS for offline checks.** Runner `--help` and the documented host `fixture-operations` dry plan exited 0. The dry plan reported `executed: false`. `verify-artifacts` replayed the phase b CLI fixture and prompt 73 simulated WoL evidence, both PASS for host protocol. See `build/p74-d/runner.log` and the phase c session and variant matrix above. |
| Documentation | **PASS.** `python -B tools/check_doxygen.py` checked 326 generated pages and two negative fixtures. `python -B tools/verify_references.py` checked 29 payloads, 27 extracts and 2,723 local links. `python -B tools/verify_ledger.py`, `python -B scripts/generate_version.py check` and `git diff --check f046513 HEAD` passed. The phase b generated-page inspection and phase c fragment review also apply. Online freshness was outside the local checks. |
| Remote CI | **NOT RUN for prompt 74.** Prompt 71 recorded six passing jobs at `9dbea9972dc41058bcfbad81177cd6cb1544c27b`, run `47338367682` attempt 1. |
| Physical | **NOT RUN (0 cases).** Prompt 72 still needs an identified, electrically verified DP83826IRHBR assembly, matched image and console, and an exact cold-boot grant. Prompt 73 Q4 follows that boot and also requires released LED outputs, a qualified replayable acquisition plan, decoded MDIO and restoration authorization. All thirteen measurements remain open. SFD detection configuration needs exact-part TI clarification. |

Phase d closes the user-guide and consumer acceptance. The closeout changes
this report and the progress row. The wrapper owns the closeout commit and
remote equality check.
