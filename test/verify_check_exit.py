"""Verify the CHECK runner distinguishes a failed assertion from a usage error."""

import argparse
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from dp8382x_hil_fixture import FixtureError, FixtureProcess


def verify(binary, argument, code, summary, diagnostic):
    """Give each Release probe 15 seconds and 4 KiB across both output pipes."""
    stdout = bytearray()
    process = FixtureProcess([binary, argument], timeout=15, limit=4096, on_stdout=stdout.extend)
    try:
        with process:
            while process.read():
                pass
            stderr = process.finish(closure=5, expected_exit=code)
    except FixtureError as error:
        cleanup = f", cleanup={process.cleanup_issue!r}" if process.cleanup_issue else ""
        sys.exit(f"{argument}: {error}; stdout={bytes(stdout)!r}, stderr={process.stderr!r}{cleanup}")
    summary_ok = stdout.strip() == summary.encode() if summary else not stdout
    diagnostic_ok = diagnostic.encode() in stderr if diagnostic else not stderr
    if not summary_ok or not diagnostic_ok:
        sys.exit(f"{argument} exited {code}, stdout={bytes(stdout)!r}, stderr={stderr!r}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary")
    parser.add_argument("--empty-suite", action="store_true")
    parser.add_argument("--incomplete-log", action="store_true")
    args = parser.parse_args()
    verify(args.binary, "--verify-failure-path", 1, "1 checks; 1 failures",
           "Intentional Release failure probe")
    verify(args.binary, "--unknown-suite", 2, "", "")
    if args.empty_suite:
        verify(args.binary, "--verify-empty-suite", 1, "0 checks; 0 failures",
               "Suite --verify-empty-suite executed zero checks")
    if args.incomplete_log:
        verify(args.binary, "--verify-incomplete-log", 1, "1 checks; 1 failures",
               "end != std::string_view::npos")
