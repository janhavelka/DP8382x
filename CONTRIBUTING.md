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
- Run the repository checks in [README](README.md) and review the
  [architecture](docs/architecture.md). For version or build changes, follow
  the [packaging guide](docs/packaging.md).
- Configure host verification with `-DDP8382X_BUILD_TESTS=ON` and Python 3.10
  or newer. Run `cmake --build build/host`, then `ctest --test-dir build/host --output-on-failure --no-tests=error`.
  The [test guide](test/README.md) lists the compiled CLI and SDK-host suites.
- For the dedicated CI checkpoint, use the push run for the synchronized
  commit. Record the six job conclusions, run and job URLs, tool versions
  and firmware artifact inventory in the stage report. Keep that SHA with
  its results when committing the report. [CI checks](test/README.md#hosted-ci)
- Preserve the [MIT license](LICENSE) and the original terms for vendor
  references. See the [third-party notices](docs/reference/THIRD_PARTY_NOTICES.md).
