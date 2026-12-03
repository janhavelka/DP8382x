"""Run verification commands with bounded time, output and descendants."""

from __future__ import annotations

import argparse
import ctypes
import os
from pathlib import Path
import signal
import subprocess
import sys
from threading import Condition, Thread
import time


OUTPUT_LIMIT = 2 * 1024 * 1024
STOP_TIMEOUT = 5

# The Windows relay must wait for job assignment before it can create a child.
WINDOWS_RELAY = """
import subprocess, sys
if sys.stdin.buffer.read(1) != b"1":
    sys.exit(1)
sys.exit(subprocess.call(sys.argv[1:], stdin=subprocess.DEVNULL))
"""


class WindowsJob:
    """Contain a relay and its descendants without a launch/assignment race."""

    def __init__(self):
        from ctypes import wintypes

        class BasicLimit(ctypes.Structure):
            _fields_ = [
                ("process_time", ctypes.c_longlong), ("job_time", ctypes.c_longlong),
                ("flags", wintypes.DWORD), ("min_working_set", ctypes.c_size_t),
                ("max_working_set", ctypes.c_size_t), ("active_processes", wintypes.DWORD),
                ("affinity", ctypes.c_size_t), ("priority", wintypes.DWORD),
                ("scheduling", wintypes.DWORD),
            ]

        class ExtendedLimit(ctypes.Structure):
            _fields_ = [
                ("basic", BasicLimit), ("io_counters", ctypes.c_ulonglong * 6),
                ("process_memory", ctypes.c_size_t), ("job_memory", ctypes.c_size_t),
                ("peak_process_memory", ctypes.c_size_t), ("peak_job_memory", ctypes.c_size_t),
            ]

        kernel = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel.CreateJobObjectW.argtypes = [ctypes.c_void_p, wintypes.LPCWSTR]
        kernel.CreateJobObjectW.restype = wintypes.HANDLE
        kernel.SetInformationJobObject.argtypes = [
            wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, wintypes.DWORD,
        ]
        kernel.SetInformationJobObject.restype = wintypes.BOOL
        kernel.AssignProcessToJobObject.argtypes = [wintypes.HANDLE, wintypes.HANDLE]
        kernel.AssignProcessToJobObject.restype = wintypes.BOOL
        kernel.CloseHandle.argtypes = [wintypes.HANDLE]
        kernel.CloseHandle.restype = wintypes.BOOL
        self.kernel = kernel
        self.handle = kernel.CreateJobObjectW(None, None)
        if not self.handle:
            raise ctypes.WinError(ctypes.get_last_error())
        limits = ExtendedLimit()
        limits.basic.flags = 0x2000  # JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
        if not kernel.SetInformationJobObject(self.handle, 9, ctypes.byref(limits), ctypes.sizeof(limits)):
            error = ctypes.WinError(ctypes.get_last_error())
            self.close()
            raise error

    def assign(self, process: subprocess.Popen) -> None:
        # Popen retains the original process handle even if the relay exits.
        if not self.kernel.AssignProcessToJobObject(self.handle, int(process._handle)):
            raise ctypes.WinError(ctypes.get_last_error())

    def close(self) -> None:
        self.kernel.CloseHandle(self.handle)


def run_command(
    label: str, command: list[str], cwd: Path, env: dict[str, str] | None = None,
    *, timeout: float, output_limit: int = OUTPUT_LIMIT, expected_exit: int = 0,
    stderr_only: bool = False, stderr_output: bytearray | None = None,
    parent_owns_group: bool = False,
) -> bytes:
    """Return bounded output after the expected exit and stop any remaining children.

    By default the command must exit zero and both streams share the byte cap.
    In stderr-only mode stdout goes to the null device and the cap applies to stderr.
    With stderr_output, each stream has its own cap. On the expected exit
    replace that buffer with stderr and return stdout for machine parsing.
    On an unexpected exit, include the last 4 KiB of each nonempty stream.
    A verifier launched by this runner can set parent_owns_group for nested
    POSIX commands. The outer runner then stops the group even if it times out.
    """
    if stderr_output is not None and stderr_only:
        raise ValueError("choose one output stream")
    deadline = time.monotonic() + timeout
    windows = os.name == "nt"
    job = WindowsJob() if windows else None
    process = None
    assigned = False
    readers = []
    output = bytearray()
    diagnostics = bytearray()
    ready = Condition()
    finished = 0
    errors = []

    def read_output(stream, buffer):
        nonlocal finished
        try:
            while len(buffer) <= output_limit:
                data = stream.read(min(65536, output_limit + 1 - len(buffer)))
                if not data:
                    break
                buffer.extend(data)
            if len(buffer) > output_limit:
                raise ValueError(f"{label} exceeded output limit ({output_limit} bytes)")
        except (OSError, ValueError) as error:
            with ready:
                errors.append(error)
        finally:
            with ready:
                finished += 1
                ready.notify_all()

    try:
        process = subprocess.Popen(
            [sys.executable, "-BIS", "-c", WINDOWS_RELAY, *command] if windows else command,
            cwd=cwd, env=env, stdin=subprocess.PIPE if windows else subprocess.DEVNULL,
            stdout=subprocess.DEVNULL if stderr_only else subprocess.PIPE,
            stderr=subprocess.PIPE if stderr_only or stderr_output is not None else subprocess.STDOUT, bufsize=0,
            start_new_session=not windows and not parent_owns_group,
        )
        if job:
            job.assign(process)
            assigned = True
            process.stdin.write(b"1")
            process.stdin.close()
        streams = [(process.stderr if stderr_only else process.stdout, output)]
        if stderr_output is not None:
            streams.append((process.stderr, diagnostics))
        for stream, buffer in streams:
            reader = Thread(target=read_output, args=(stream, buffer), daemon=True)
            reader.start()
            readers.append(reader)
        with ready:
            if not ready.wait_for(lambda: errors or finished == len(streams),
                                  timeout=max(0, deadline - time.monotonic())):
                raise subprocess.TimeoutExpired(command, timeout)
            if errors:
                raise errors[0]
        status = process.wait(timeout=max(0, deadline - time.monotonic()))
        if status != expected_exit:
            tail = (diagnostics or output)[-4096:].decode("utf-8", errors="replace").strip()
            if diagnostics and output:
                # CTest writes its summary to stderr and the failed assertion to stdout.
                stdout_tail = output[-4096:].decode("utf-8", errors="replace").strip()
                tail += f"\nstdout:\n{stdout_tail}"
            raise ValueError(f"{label} exited {status}\n{tail}")
        if stderr_output is not None:
            stderr_output[:] = diagnostics
        return bytes(output)
    except subprocess.TimeoutExpired as error:
        raise ValueError(f"{label} timed out after {timeout} seconds") from error
    finally:
        if job:
            job.close()
        if process is not None:
            if windows:
                if not assigned:
                    process.kill()
                process.stdin.close()
            elif parent_owns_group:
                process.kill()
            else:
                try:
                    os.killpg(process.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
            process.wait(timeout=STOP_TIMEOUT)
            for reader in readers:
                reader.join(timeout=STOP_TIMEOUT)
            for stream in (process.stdout, process.stderr):
                if stream is not None:
                    stream.close()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(
        description="Run a verification command in this directory with a deadline and a byte cap per stream."
    )
    parser.add_argument("--timeout", type=int, required=True, help="command deadline in seconds")
    parser.add_argument("--output-limit", type=int, default=OUTPUT_LIMIT, help="maximum bytes per stream")
    parser.add_argument("command", nargs=argparse.REMAINDER, help="executable and its arguments")
    args = parser.parse_args()
    if not args.command or args.timeout <= 0 or args.output_limit <= 0:
        parser.error("supply a command and positive timeout and output limit")
    stderr = bytearray()
    try:
        stdout = run_command(args.command[0], args.command, Path.cwd(), timeout=args.timeout,
                             output_limit=args.output_limit, stderr_output=stderr)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        sys.exit(str(error))
    sys.stderr.buffer.write(stderr)
    sys.stdout.buffer.write(stdout)
