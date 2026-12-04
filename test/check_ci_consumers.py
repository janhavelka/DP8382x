"""Run a standalone tests-OFF project and require its named consumers to pass."""

import argparse
from pathlib import Path
import sys
import tempfile
import xml.etree.ElementTree as ET

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from package_process import run_command


CONSUMERS = {
    "test/consumer": ("portable_consumer", "portable_cable_consumer"),
    "examples/portable/basic": ("portable_two_instance_owner",),
}
REPORT_LIMIT = 1024 * 1024


def check_results(data, required):
    """Require one executed, successful CTest JUnit case for each named consumer."""
    suite = ET.fromstring(data)
    if suite.tag != "testsuite":
        raise ValueError("expected a CTest JUnit testsuite")
    passed = set()
    for case in suite.findall("testcase"):
        name = case.get("name")
        if not name or name in passed:
            raise ValueError(f"unnamed or duplicate CTest result: {name!r}")
        if case.get("status") != "run" or any(child.tag in ("failure", "error", "skipped") for child in case):
            raise ValueError(f"{name}: consumer did not pass")
        passed.add(name)
    if missing := set(required) - passed:
        raise ValueError(f"missing standalone consumers: {', '.join(sorted(missing))}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", choices=CONSUMERS)
    parser.add_argument("build_dir", type=Path)
    args = parser.parse_args()
    # A fresh report ties the result to this invocation, including on a local rerun.
    with tempfile.TemporaryDirectory(dir=args.build_dir.resolve()) as directory:
        report = Path(directory) / "ctest.xml"
        diagnostics = bytearray()
        output = run_command("standalone CTest", [
            "ctest", "--test-dir", str(args.build_dir), "--output-on-failure",
            "--no-tests=error", "--output-junit", str(report),
        ], Path.cwd(), timeout=1200, stderr_output=diagnostics)
        sys.stderr.buffer.write(diagnostics)
        sys.stdout.buffer.write(output)
        with report.open("rb") as stream:
            data = stream.read(REPORT_LIMIT + 1)
        if len(data) > REPORT_LIMIT:
            raise ValueError("standalone CTest report exceeds 1 MiB")
        check_results(data, CONSUMERS[args.project])
    print("Verified standalone consumers:", ", ".join(CONSUMERS[args.project]))


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, ET.ParseError) as error:
        sys.exit(str(error))
