"""Exercise the standalone CTest verdicts used by the GCC and sanitizer jobs."""

import unittest

from check_ci_consumers import CONSUMERS, check_results


class ConsumerVerdictTests(unittest.TestCase):
    basic = '<testcase name="portable_consumer" status="run"/>'
    cable = '<testcase name="portable_cable_consumer" status="run"/>'

    def check_links(self, cases):
        check_results(f"<testsuite>{cases}</testsuite>", CONSUMERS["test/consumer"])

    def test_requires_each_standalone_consumer(self):
        self.check_links(self.basic + self.cable)
        for absent, remaining in (("portable_cable_consumer", self.basic), ("portable_consumer", self.cable)):
            with self.subTest(absent=absent), self.assertRaisesRegex(ValueError, absent):
                self.check_links(remaining)
        with self.assertRaisesRegex(ValueError, "duplicate"):
            self.check_links(self.basic + self.cable * 2)
        with self.assertRaisesRegex(ValueError, "portable_two_instance_owner"):
            check_results(f"<testsuite>{self.basic}{self.cable}</testsuite>", CONSUMERS["examples/portable/basic"])

    def test_requires_execution_and_success(self):
        for result in ('status="disabled"/>', 'status="notrun"><skipped/></testcase>',
                       'status="run"><failure/></testcase>', 'status="run"><error/></testcase>'):
            with self.subTest(result=result), self.assertRaisesRegex(ValueError, "portable_cable_consumer"):
                self.check_links(self.basic + '<testcase name="portable_cable_consumer" ' + result)
