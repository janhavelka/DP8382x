"""Exercise source archive content and local user path checks without extraction."""

import hashlib
import io
from pathlib import Path
import tarfile
import tempfile
import unittest

from tools.check_package import check_archive


class PackagePayloadTests(unittest.TestCase):
    def check_member(self, name, blob, contents):
        """Check one real tar member against its independent Git blob identity."""
        oid = hashlib.sha1(f"blob {len(blob)}\0".encode("ascii") + blob).hexdigest()
        revision = "a" * 40
        with tempfile.TemporaryDirectory() as directory:
            archive = Path(directory) / "source.tar.gz"
            with tarfile.open(archive, "w:gz", pax_headers={"comment": revision}) as payload:
                member = tarfile.TarInfo(name)
                member.size = len(contents)
                payload.addfile(member, io.BytesIO(contents))
            return check_archive(archive, revision, {name: (oid, len(blob))})

    def test_command_file_requires_crlf_for_every_line_break(self):
        blob = b"@echo off\nexit /b 0\n"
        self.assertEqual(self.check_member("run.cmd", blob, b"@echo off\r\nexit /b 0\r\n"), 1)
        for contents in (b"@echo off\r\nexit /b 0\n", blob):
            with self.subTest(contents=contents), self.assertRaisesRegex(ValueError, "CRLF.*run.cmd"):
                self.check_member("run.cmd", blob, contents)

    def test_json_escaped_windows_user_path_is_rejected(self):
        blob = rb'{"prefix":"C:\\Users\\sample\\project"}'
        with self.assertRaisesRegex(ValueError, "local user path.*settings.json"):
            self.check_member("settings.json", blob, blob)
