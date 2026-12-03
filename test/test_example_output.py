"""Require both a successful example process and its expected stdout record."""

from pathlib import Path
import re
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from package_process import run_command


def check_output(expected, command):
    """Require one matching stdout line and exit zero within 20 s and 4 KiB per pipe."""
    diagnostics = bytearray()
    try:
        output = run_command("example output", command, Path.cwd(), timeout=20,
                             output_limit=4096, stderr_output=diagnostics)
    except (OSError, ValueError) as error:
        raise SystemExit(str(error)) from error
    pattern = ".*?".join(r"(?<!\S)" + re.escape(field) + r"(?!\S)" for field in expected)
    stdout = output.decode("utf-8", errors="replace")
    if not expected or not any(re.search(pattern, line) for line in stdout.splitlines()):
        raise SystemExit(f"{command!r} expected {expected!r} on stdout.\n"
                         f"stdout:\n{stdout}\nstderr:\n{diagnostics.decode('utf-8', errors='replace')}")


def check_usage(binary):
    """Malformed suite selections must exit 2 without producing application output."""
    for args in ([], ["profile_match", "extra"], ["profile_typo"], ["profile_match_extra"],
                 ["glue_registration_"], ["glue_registration_1typo"], ["glue_registration_01"],
                 ["glue_registration_0"], ["glue_registration_6"], ["app_registration_5"],
                 ["app_registration_9"], ["app_registration_6typo"], ["app_registration_+6"]):
        diagnostics = bytearray()
        label = f"example suite arguments {args!r}"
        output = run_command(label, [binary, *args], Path.cwd(), timeout=5,
                             output_limit=4096, expected_exit=2, stderr_output=diagnostics)
        if output or diagnostics:
            raise SystemExit(f"{label} produced stdout={output!r}, stderr={bytes(diagnostics)!r}")


class ExampleOutputTests(unittest.TestCase):
    def test_requires_success_and_matching_stdout(self):
        expected = ["linkEvidence=CURRENT", "profile100full=yes"]
        record = " ".join(expected)
        check_output(expected, [sys.executable, "-c", f"print({record!r})"])
        for code in (f"print({record!r}); raise SystemExit(1)",
                     f"import sys; print({record!r}, file=sys.stderr)",
                     "print('linkEvidence=CURRENT\\nprofile100full=yes')",
                     "print('linkEvidence=CURRENT profile100full=yesterday')"):
            with self.subTest(code=code), self.assertRaises(SystemExit):
                check_output(expected, [sys.executable, "-c", code])

    def test_bounds_both_streams_even_with_a_matching_record(self):
        for stream in (1, 2):
            with self.subTest(stream=stream), self.assertRaisesRegex(SystemExit, "exceeded output limit"):
                check_output(["ok"], [sys.executable, "-c",
                             f"import os; os.write(1, b'ok\\n'); os.write({stream}, b'x'*4097)"])


if __name__ == "__main__":
    if sys.argv[1:2] == ["--check-usage"] and len(sys.argv) == 3:
        check_usage(sys.argv[2])
    elif sys.argv[1:2] == ["--check"]:
        check_output(sys.argv[4:], sys.argv[2:4])
    else:
        unittest.main()
