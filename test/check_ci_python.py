"""Check unbuilt discovery and the verbose compiled CTest run for the same revision."""

import argparse
from importlib import import_module
from pathlib import Path
import re
import sys
import unittest


# Each selector names a fixture-dependent class or a single method of a mixed suite.
# The compiled job must execute these methods in the specified CTest registration.
FIXTURE = "run with the compiled CLI fixture"
INTERRUPTION = "requires the compiled CLI fixture"
REGISTRATIONS = {
    "cli_matrix_registrations": (
        "run cli_matrix_registrations in the combined portable and pinned host build",
        "test_cli_coverage.CliCoverageTests.test_configured_ctest_registrations",
    ),
    "cli_hil_runner": (
        "compiled fixture supplied by cli_hil_runner CTest",
        "test_hil_runner.RunnerTests.test_compiled_fixture_and_full_identity",
        "test_hil_runner.RunnerTests.test_dp83822_compiled_identity_and_copper_replay",
        "test_hil_runner.RunnerTests.test_dp83825_restoration_requires_the_declared_clock_role",
        "test_hil_runner.RunnerTests.test_port_mirror_expectation_binds_the_recorded_declaration",
        "test_hil_runner.RunnerTests.test_selftest_generation_matches_firmware_grade",
    ),
    "cli_hil_serial": (
        "compiled fixture supplied by cli_hil_serial CTest",
        "test_hil_serial.SerialTests.test_compiled_producer_through_serial_owner",
    ),
    "cli_hil_campaign": (FIXTURE, "test_hil_campaign.CompiledCampaignTests"),
    "cli_hil_features": (FIXTURE, "test_hil_features.CompiledFeatureTests"),
    "cli_hil_features_p22_p25": (FIXTURE, "test_hil_features.Dp83822And25Tests"),
    "cli_hil_features_p26_grades": (FIXTURE, "test_hil_features.Dp83826GradeTests"),
    "cli_hil_soak": (FIXTURE, "test_hil_soak.CompiledSoakTests"),
    "cli_hil_interruptions": (
        INTERRUPTION, "test_hil_interruptions.Interruptions",
        "test_hil_interruptions.InterruptionMatrix.test_campaign_boundaries",
    ),
    "cli_hil_interruptions_diagnostics": (
        INTERRUPTION, "test_hil_interruptions.InterruptionMatrix.test_diagnostics_boundaries",
    ),
    "cli_hil_interruptions_controls": (
        INTERRUPTION, "test_hil_interruptions.InterruptionMatrix.test_controls_boundaries",
    ),
}
PDF_METHODS = {
    "test_p22_ledger.P22LedgerTests.test_original_pdf_field_cells",
    "test_p25_ledger.P25LedgerTests.test_original_pdf_cells",
}
WINDOWS_PIPE = "test_hil_fixture_process.FixtureProcessTest.test_closure_with_retained_pipe_setup_frame"


def fixture_methods():
    """Resolve the maintained selectors against the checked-out Python suites."""
    loader = unittest.TestLoader()
    methods = {}
    seen = set()
    for name, (_, *selectors) in REGISTRATIONS.items():
        methods[name] = set()
        for selector in selectors:
            ids = {case.id() for case in loader.loadTestsFromName(selector)}
            if loader.errors or not ids or seen.intersection(ids):
                raise ValueError(f"invalid or duplicated fixture selector {selector}: {loader.errors}")
            methods[name].update(ids)
            seen.update(ids)
    return methods


def discovery_requirements():
    """Inventory locally declared unittest methods before any module's load_tests hook runs."""
    required = PDF_METHODS.copy()
    required_classes = {
        "test_hil_artifacts.EvidenceTests",
        "test_package_payload.PackageChildTests",
        "test_package_payload.PackagePayloadTests",
    }
    loader = unittest.TestLoader()
    for path in sorted(Path(__file__).parent.glob("test_*.py")):
        module = import_module(path.stem)
        module_methods = set()
        for case in vars(module).values():
            if not (isinstance(case, type) and issubclass(case, unittest.TestCase)
                    and case.__module__ == module.__name__):
                continue
            names = loader.getTestCaseNames(case)
            if names:
                required_classes.discard(f"{module.__name__}.{case.__qualname__}")
                module_methods.update(case(name).id() for name in names)
        if not module_methods:
            raise ValueError(f"no declared unittest methods in {path.name}")
        required.update(module_methods)
    if required_classes:
        raise ValueError(f"missing or empty required test classes: {sorted(required_classes)}")
    return required


class DiscoveryResult(unittest.TextTestResult):
    """Keep method IDs for tests that discovery actually ran successfully."""

    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        self.passed = set()

    def addSuccess(self, test):
        super().addSuccess(test)
        self.passed.add(test.id())


def check_discovery(result, expected_skips, requirements):
    """Require a passing outcome for each named check and account for every skip."""
    if not result.wasSuccessful() or result.expectedFailures:
        raise ValueError("unbuilt discovery contained failing tests")
    skips = {test.id(): reason for test, reason in result.skipped}
    if skips != expected_skips or len(skips) != len(result.skipped):
        raise ValueError(f"unexpected skips: {sorted(skips.items() - expected_skips.items())}; "
                         f"missing skips: {sorted(expected_skips.items() - skips.items())}")
    if missing := requirements - skips.keys() - result.passed:
        raise ValueError(f"missing passing tests: {sorted(missing)}")
    if overlap := result.passed.intersection(skips):
        raise ValueError(f"tests both passed and skipped: {sorted(overlap)}")


def check_compiled(log, methods):
    """Require the method outcomes, completed unittest suite and passing CTest registration."""
    summaries = re.findall(r"^100% tests passed, 0 tests failed out of (\d+)$", log, re.M)
    if summaries != [str(len(methods))]:
        raise ValueError(f"expected a successful CTest summary for {len(methods)} registrations")
    for name, required in methods.items():
        starts = re.findall(r"^\s*Start\s+(\d+): " + re.escape(name) + "$", log, re.M)
        if len(starts) != 1:
            raise ValueError(f"{name}: expected one CTest start")
        terminal = re.findall(r"^\s*\d+/\d+ Test\s+#" + starts[0] + ": " + re.escape(name)
                              + r" \.+\s+(\S+)", log, re.M)
        if terminal != ["Passed"]:
            raise ValueError(f"{name}: expected one passing CTest result, got {terminal}")
        passed = set()
        pending = None
        summary = []
        for line in re.findall("^" + starts[0] + r": (.*)$", log, re.M):
            if line.startswith(("Ran ", "OK (", "FAILED (")) or line in ("OK", "FAILED"):
                summary.append(line)
                continue
            method = re.fullmatch(r"test_\w+ \(__main__\.([\w.]+)\) \.\.\. (.*)", line)
            if method:
                if summary:
                    raise ValueError(f"{name}: method after unittest summary: {method[1]}")
                if pending or method[1] in passed:
                    raise ValueError(f"{name}: incomplete or duplicate method {pending or method[1]}")
                pending, line = method.groups()
            # Some interruption tests print progress before unittest writes 'ok'.
            if line == "ok" and pending and not summary:
                passed.add(pending)
                pending = None
        missing = {case.split(".", 1)[1] for case in required} - passed
        if missing or pending:
            raise ValueError(f"{name}: missing passing method(s) {sorted(missing)}; pending {pending}")
        # A child can exit zero during teardown after printing every method's ok.
        # Count all completed methods, including those also run during discovery.
        if (len(summary) != 2 or summary[1] != "OK"
                or not passed or not re.fullmatch(rf"Ran {len(passed)} tests? in \d+(?:\.\d+)?s", summary[0])):
            raise ValueError(f"{name}: incomplete unittest summary for {len(passed)} passing methods: {summary!r}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiled-log", type=Path,
                        help="check the successful verbose compiled CTest output instead of running discovery")
    args = parser.parse_args()
    # Match the repository-root import path of "python -m unittest discover -s test".
    test_dir = Path(__file__).resolve().parent
    sys.path.insert(0, str(test_dir.parent))
    methods = fixture_methods()
    if args.compiled_log:
        # The producing command in CI has a 2 MiB limit on each output stream.
        with args.compiled_log.open("rb") as stream:
            data = stream.read(4 * 1024 * 1024 + 1)
        if len(data) > 4 * 1024 * 1024:
            raise ValueError("compiled CTest log exceeds 4 MiB")
        check_compiled(data.decode("utf-8").replace("\r\n", "\n"), methods)
        print(f"Verified {sum(map(len, methods.values()))} required methods in {len(methods)} CTest registrations.")
    else:
        skips = {case: REGISTRATIONS[name][0] for name, cases in methods.items() for case in cases}
        if sys.platform != "win32" or sys.implementation.name != "cpython":
            skips[WINDOWS_PIPE] = "exercises CPython's Windows child pipe handles"
        requirements = discovery_requirements()
        suite = unittest.defaultTestLoader.discover(str(test_dir))
        result = unittest.TextTestRunner(verbosity=2, resultclass=DiscoveryResult).run(suite)
        check_discovery(result, skips, requirements)
        print(f"Verified {len(requirements - skips.keys())} required passes and "
              f"{len(skips)} expected discovery skips.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as error:
        sys.exit(str(error))
