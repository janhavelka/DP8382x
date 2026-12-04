"""Exercise CI verdicts that ordinary unittest and CTest can report as successful."""

import io
import unittest

from unittest.mock import patch

from check_ci_python import DiscoveryResult, PDF_METHODS, check_compiled, check_discovery, package_methods
import test_package_payload


class CiPythonTests(unittest.TestCase):
    def test_equal_skip_counts_with_different_dispositions(self):
        result = DiscoveryResult(io.StringIO(), True, 0)
        expected = CiPythonTests("test_both_original_pdf_methods_must_pass")
        packages = package_methods()
        result.passed.update(PDF_METHODS | packages)
        skips = {expected.id(): "requires fixture"}
        result.addSkip(expected, "requires fixture")
        check_discovery(result, skips, packages)
        for case, reason in [(self, "requires fixture"), (expected, "missing dependency")]:
            with self.subTest(case=case.id(), reason=reason):
                result.skipped = [(case, reason)]
                with self.assertRaisesRegex(ValueError, "unexpected skips"):
                    check_discovery(result, skips, packages)

    def test_both_original_pdf_methods_must_pass(self):
        result = DiscoveryResult(io.StringIO(), True, 0)
        for omitted in PDF_METHODS:
            with self.subTest(omitted=omitted):
                result.passed = PDF_METHODS - {omitted}
                with self.assertRaisesRegex(ValueError, omitted):
                    check_discovery(result, {}, package_methods())

    def test_discovery_omitting_package_cases_fails(self):
        loader = unittest.TestLoader()
        single = test_package_payload.PackagePayloadTests("test_member_count_bound")
        # A module can return a successful empty or partial suite from load_tests.
        for selected in ([], [single]):
            with self.subTest(selected=selected), patch.object(
                test_package_payload, "load_tests", return_value=unittest.TestSuite(selected), create=True
            ):
                required = package_methods()
                self.assertIn(single.id(), required)
                self.assertIn("test_package_payload.PackageChildTests.test_child_combined_output_cap", required)
                result = DiscoveryResult(io.StringIO(), True, 0)
                result.passed.update(PDF_METHODS)
                for case in loader.loadTestsFromModule(test_package_payload):
                    result.addSuccess(case)
                with self.assertRaisesRegex(ValueError, "missing passing package checks"):
                    check_discovery(result, {}, required)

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
