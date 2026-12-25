"""Compile/run a finite research probe against an exact externally supplied SDK header.

No download, SDK mutation or production-driver test occurs. Temporary compiler
outputs are isolated; a mismatched source is rejected before compilation.
"""

from __future__ import annotations

import argparse
import hashlib
import os
from pathlib import Path
import sys
import tempfile

if __package__:
    from .package_process import run_command
else:
    from package_process import run_command


HEADER_BLOB = "a600daa2ab39126465f2614feaf5be940be0c488"
ROOT = Path(__file__).resolve().parents[1]


def main() -> int:
    """Verify the canonical SDK header, compile the C11 vectors and require their summary."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk_header", type=Path,
                        help="v6.1.1 eth_phy_802_3_regs.h at the documented commit")
    parser.add_argument("--compiler", default="gcc", help="GCC-compatible C compiler")
    args = parser.parse_args()
    try:
        # Match the SDK Git blob on both LF and CRLF checkouts.
        payload = args.sdk_header.read_bytes().replace(b"\r\n", b"\n")
        blob = hashlib.sha1(b"blob " + str(len(payload)).encode("ascii") + b"\0" + payload).hexdigest()
        if blob != HEADER_BLOB:
            print(f"FAIL: SDK header blob {blob}; expected {HEADER_BLOB}", file=sys.stderr)
            return 1
        with tempfile.TemporaryDirectory(prefix="dp8382x-mmd-probe-") as directory:
            temporary = Path(directory)
            (temporary / "eth_phy_802_3_regs.h").write_bytes(payload)
            executable = temporary / ("probe.exe" if os.name == "nt" else "probe")
            diagnostics = run_command("C11 MMD probe compile", [
                args.compiler, "-std=c11", "-Wall", "-Wextra", "-Werror", "-O2", "-DNDEBUG",
                "-I", str(temporary), str(ROOT / "test/sdk_mmd_poison.c"), "-o", str(executable),
            ], Path.cwd(), timeout=30, output_limit=65536)
            if diagnostics:
                sys.stderr.buffer.write(diagnostics)
            output = run_command("C11 MMD probe", [str(executable)], temporary,
                                 timeout=10, output_limit=4096)
            sys.stdout.buffer.write(output)
            sys.stdout.buffer.flush()
            summary = (b"PASS: 256 control and 16 data vectors; 192 poisoned partial-control "
                       b"hazards reproduced; complete words zero reserved/upper bits")
            if summary not in output.splitlines():
                raise ValueError("missing MMD encoding vector counts")
        print(f"PASS: exact SDK header blob {blob}")
        return 0
    except (OSError, ValueError) as exc:
        print(f"FAIL: probe could not complete: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
