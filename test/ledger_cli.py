"""Shared assertions for the standalone register-ledger verifier."""

from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import verify_ledger as ledger
from package_process import run_command


class LedgerCliCase(unittest.TestCase):
    def assert_cli(self, contents: str, message: str, *, exit_code: int) -> None:
        """Check the exit and diagnostic with 20 seconds and 4 KiB per pipe."""
        stderr = bytearray()
        with tempfile.TemporaryDirectory(prefix="dp83826-ledger-") as directory:
            path = Path(directory) / "ledger.json"
            path.write_text(contents, encoding="utf-8")
            stdout = run_command(
                "ledger verifier", [sys.executable, "-B", ledger.__file__, str(path)],
                ledger.ROOT, timeout=20, output_limit=4096, expected_exit=exit_code,
                stderr_output=stderr,
            )
        if exit_code == 0:
            self.assertEqual(stderr, b"")
            self.assertIn(message, stdout.decode("utf-8"))
        else:
            self.assertEqual(stdout, b"")
            diagnostic = stderr.decode("utf-8")
            self.assertTrue(diagnostic.startswith("FAIL:"), diagnostic)
            self.assertIn(message, diagnostic)
            self.assertNotIn("Traceback", diagnostic)
