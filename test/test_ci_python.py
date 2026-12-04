"""Exercise CI verdicts that ordinary unittest and CTest can report as successful."""

import io
import unittest

from unittest.mock import patch

from check_ci_python import DiscoveryResult, PDF_METHODS, check_compiled, check_discovery, discovery_requirements
import test_hil_artifacts
import test_package_payload


class CiPythonTests(unittest.TestCase):
    def test_equal_skip_counts_with_different_dispositions(self):
        result = DiscoveryResult(io.StringIO(), True, 0)
        expected = CiPythonTests("test_both_original_pdf_methods_must_pass")
        requirements = discovery_requirements()
        result.passed.update(*requirements.values())
        skips = {expected.id(): "requires fixture"}
        result.addSkip(expected, "requires fixture")
        check_discovery(result, skips, requirements)
        for case, reason in [(self, "requires fixture"), (expected, "missing dependency")]:
            with self.subTest(case=case.id(), reason=reason):
                result.skipped = [(case, reason)]
                with self.assertRaisesRegex(ValueError, "unexpected skips"):
                    check_discovery(result, skips, requirements)

    def test_both_original_pdf_methods_must_pass(self):
        result = DiscoveryResult(io.StringIO(), True, 0)
        for omitted in PDF_METHODS:
            with self.subTest(omitted=omitted):
                result.passed = PDF_METHODS - {omitted}
                with self.assertRaisesRegex(ValueError, omitted):
                    check_discovery(result, {}, discovery_requirements())

    def test_discovery_omitting_package_cases_fails(self):
        self.check_filtered_discovery(test_package_payload, "package checks", [
            test_package_payload.PackagePayloadTests("test_member_count_bound"),
            test_package_payload.PackageChildTests("test_child_combined_output_cap"),
        ])

    def test_discovery_omitting_artifact_cases_fails(self):
        self.check_filtered_discovery(test_hil_artifacts, "HIL artifact checks", [
            test_hil_artifacts.EvidenceTests("test_failure_dominates_and_incomplete_cannot_pass"),
        ])

    def check_filtered_discovery(self, module, group, omitted):
        loader = unittest.TestLoader()
        cases = [case for suite in loader.loadTestsFromModule(module) for case in suite]
        # A load_tests hook can return an empty suite or silently omit just one method.
        selections = [[]] + [[case for case in cases if case.id() != missing.id()] for missing in omitted]
        for selected in selections:
            with self.subTest(group=group, selected=len(selected)), patch.object(
                module, "load_tests", return_value=unittest.TestSuite(selected), create=True
            ):
                requirements = discovery_requirements()
                self.assertEqual(requirements[group], {case.id() for case in cases})
                result = DiscoveryResult(io.StringIO(), True, 0)
                result.passed.update(*(ids for name, ids in requirements.items() if name != group))
                for case in loader.loadTestsFromModule(module):
                    result.addSuccess(case)
                with self.assertRaisesRegex(ValueError, f"missing passing {group}"):
                    check_discovery(result, {}, requirements)

    def test_compiled_method_must_finish_in_its_own_registration(self):
        methods = {"first": {"mod.Suite.test_first"}, "second": {"mod.Suite.test_second"}}
        log = (
            "  Start 7: first\n  Start 12: second\n"
            "7: test_shared (__main__.Suite.test_shared) ... ok\n"
            "7: test_first (__main__.Suite.test_first) ... progress output\n"
            "12: test_second (__main__.Suite.test_second) ... ok\n"
            "12: Ran 1 test in 0.001s\n12: \n12: OK\n"
            "7: ok\n"
            "7: Ran 2 tests in 0.003s\n7: \n7: OK\n"
            "1/2 Test  #12: second .....   Passed   0.02 sec\n"
            "2/2 Test   #7: first ......   Passed   0.04 sec\n"
            "100% tests passed, 0 tests failed out of 2\n"
        )
        check_compiled(log, methods)
        for changed in (
            log.replace("7: ok\n", ""),
            log.replace("Suite.test_second", "Suite.test_unrelated"),
            log.replace("7: test_first", "12: test_first"),
            log.replace("Start 12: second", "Start 12: other"),
            log.replace("second .....   Passed", "second .....   ***Skipped"),
            log.replace("out of 2", "out of 1"),
            log.replace("7: Ran 2 tests in 0.003s\n7: \n7: OK\n", ""),
            log.replace("7: Ran 2 tests", "7: Ran 1 test"),
            log.replace("7: OK\n", ""),
            log.replace("7: OK\n", "7: OK (expected failures=1)\n"),
            log.replace("7: OK\n", "7: OK\n7: OK\n"),
            log.replace("7: Ran 2 tests", "7: Ran 2 tests in 0.003s\n7: Ran 2 tests"),
            log.replace("7: Ran 2 tests in 0.003s\n7: \n7: OK", "7: OK\n7: Ran 2 tests in 0.003s"),
        ):
            with self.subTest(log=changed), self.assertRaises(ValueError):
                check_compiled(changed, methods)


if __name__ == "__main__":
    unittest.main()
