#!/usr/bin/env python3
"""Check a locally produced git archive --format=tar.gz of HEAD without extracting it."""

from __future__ import annotations

import argparse
import hashlib
from pathlib import Path, PurePosixPath
import re
import subprocess
import tarfile


ROOT = Path(__file__).resolve().parents[1]
EXCLUDED = {
    PurePosixPath(name) for name in (
        "docs/reference/source", "docs/reference/text", "docs/reports", "docs/prompts",
        "docs/library-comparison.md", "docs/implementation-progress.md", "test", "tools",
    )
}
REQUIRED = {
    "CMakeLists.txt", "cmake/DP8382xConfig.cmake.in", "CONTRIBUTING.md", "LICENSE",
    "docs/packaging.md", "docs/reference/THIRD_PARTY_NOTICES.md", "library.json",
    "idf_component.yml", "include/DP8382x/DP8382x.h", "include/DP8382x/Version.h",
    "include/DP8382x/esp_idf/Phy.h", "src/DP8382x.cpp", "src/esp_idf/Phy.cpp",
    "src/esp_idf/PhyControl.cpp", "examples/portable/basic/CMakeLists.txt",
    "examples/esp_idf/basic/CMakeLists.txt", "examples/esp_idf/owner/CMakeLists.txt",
}
LOCAL_PATH = re.compile(rb"(?:[a-z]:[/\\]+(?:users|documents and settings)[/\\]+|/(?:home|Users)/)[^/\\\s]+",
                        re.IGNORECASE)


def git(*args: str) -> bytes:
    """Read commit or tree data from the project checkout."""
    return subprocess.check_output(["git", *args], cwd=ROOT, timeout=15)


def expected_files(revision: str) -> dict[str, tuple[str, int]]:
    """Derive exact path, object ID and size from the tree and export contract."""
    files = {}
    tree = git("ls-tree", "-rlz", "--full-tree", revision)
    for record in tree.rstrip(b"\0").split(b"\0"):
        metadata, raw_path = record.split(b"\t", 1)
        mode, kind, object_id, size = metadata.decode("ascii").split()
        name = raw_path.decode("utf-8")
        path = PurePosixPath(name)
        if path in EXCLUDED or EXCLUDED.intersection(path.parents):
            continue
        if kind != "blob" or mode not in {"100644", "100755"}:
            raise ValueError(f"unsupported tracked package entry: {name}")
        files[name] = (object_id, int(size))
    if missing := REQUIRED.difference(files):
        raise ValueError(f"required package files missing from {revision}: {', '.join(sorted(missing))}")
    return files


def check_archive(archive: Path, revision: str, files: dict[str, tuple[str, int]]) -> int:
    """Verify commit identity, file/directory membership and Git blob contents."""
    directories = {parent.as_posix() for name in files for parent in PurePosixPath(name).parents
                   if parent != PurePosixPath(".")}
    seen = set()
    algorithm = "sha256" if len(revision) == 64 else "sha1"
    with tarfile.open(archive, "r|gz") as payload:
        if payload.pax_headers.get("comment") != revision:
            raise ValueError("archive commit does not match the requested checkout revision")
        for member in payload:
            name = member.name
            if name in seen:
                raise ValueError(f"duplicate archive member: {name}")
            seen.add(name)
            if member.isdir() and name in directories and member.size == 0:
                continue
            if not member.isreg() or name not in files:
                raise ValueError(f"unexpected archive member: {name}")

            object_id, size = files[name]
            cmd = name.endswith(".cmd")  # The archive applies the tracked eol=crlf rule.
            if member.size > size * (2 if cmd else 1):
                raise ValueError(f"archive content too large: {name}")
            with payload.extractfile(member) as stream:
                contents = stream.read()
            if LOCAL_PATH.search(contents):
                raise ValueError(f"local user path in archive member: {name}")
            if cmd:
                if b"\n" in contents.replace(b"\r\n", b""):
                    raise ValueError(f"expected CRLF in archive member: {name}")
                contents = contents.replace(b"\r\n", b"\n")
            blob = f"blob {len(contents)}\0".encode("ascii") + contents
            if len(contents) != size or hashlib.new(algorithm, blob).hexdigest() != object_id:
                raise ValueError(f"archive content differs from tree: {name}")

    if missing := (files.keys() | directories) - seen:
        raise ValueError(f"missing archive members: {', '.join(sorted(missing))}")
    return len(seen)


def main() -> int:
    """Return nonzero on any payload or archive error."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    args = parser.parse_args()
    try:
        revision = git("rev-parse", "--verify", "HEAD").decode("ascii").strip()
        count = check_archive(args.archive, revision, expected_files(revision))
    except (OSError, EOFError, ValueError, tarfile.TarError, subprocess.SubprocessError) as error:
        parser.exit(1, f"package check failed: {error}\n")
    print(f"package payload: {count} members match {revision}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
