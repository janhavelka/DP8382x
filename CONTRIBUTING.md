# Contributing to DP8382x

Jan Havelka maintains DP8382x for THYMOS Solution s.r.o. Contact the maintainer
at `info@thymos.cz` or open an issue in the project repository.
[DP8382x issues](https://github.com/janhavelka/DP8382x/issues)

During version-zero development, changes land directly on `main`. Keep each
change focused and credit the people who contributed. Include the exact command,
revision, toolchain and result for each check you report.

- Keep the portable core independent of the SDK and the application owner.
  Add public Doxygen and update the affected guides and examples with each
  changed contract.
- Identify the exact PHY, interface, register access and timing source when
  changing behavior. Include independent tests for the changed procedure and
  report simulation, firmware links and physical measurements separately.
- Review the [architecture](docs/architecture.md) and use the checks below for
  the inputs you change.
- Preserve the [MIT license](LICENSE) and the original terms for vendor
  references. See the [third-party notices](docs/reference/THIRD_PARTY_NOTICES.md).

## Local verification

Run maintenance checks from the development checkout. The portable core
requires only CMake, a build tool and a C++17 compiler. Tests default to OFF.
Git, Python, Doxygen and sibling projects are optional for ordinary consumers.
The supported paths are portable CMake and native ESP-IDF on ESP32-P4
and ESP32-S31 (RMII link evidence only, hardware unmeasured).

| Changed inputs | Check from the repository root |
| --- | --- |
| Portable behavior or public build inputs | Run the [Debug and Release host suites and separate tests-OFF consumer](test/README.md#local-host-and-consumer-commands). |
| Public source documentation | Run the [strict Doxygen check](test/README.md#local-source-documentation) and inspect affected generated pages. |
| Reference payloads, ledgers or guide links | Run the [reference and ledger checks](test/README.md#current-workspace). |
| Release metadata | Follow the [version workflow](scripts/README.md) for all generated outputs and the read-only drift check. |
| SDK adapter, examples or native build inputs | Use the [pinned wrapper](scripts/README.md#esp-idf-builds) for the [P4 examples](examples/esp_idf/README.md) and [RMII links and manifest checks](test/esp_idf/adapter_link/README.md) on both targets. Run the [pinned host tests](test/esp_idf/host/README.md). Keep board gates closed. |
| Exported files or install rules | Run the [source archive and relocated install checks](docs/packaging.md#source-archive-and-version). |
| Console protocol, runners or artifacts | Use the [runner guide](docs/hil-runner.md) for offline preparation and replay. Fixture activity requires authorization for the identified equipment and action. |

Follow the [CI policy](AGENTS.md#verification-and-ci) and check the
[hosted workflow](https://github.com/janhavelka/DP8382x/actions/workflows/ci.yml)
for the exact tested commit. Track source and physical gates in the
[qualification record](docs/qualification.md).
