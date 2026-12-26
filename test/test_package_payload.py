"""Verify bounded Git archive validation and isolated package child processes."""

import gzip
import hashlib
import io
import json
import os
from pathlib import Path
import sqlite3
import subprocess
import sys
import tarfile
import tempfile
import unittest
from contextlib import redirect_stdout
from unittest.mock import patch

from tools import check_package as package
from tools.package_process import run_command


REVISION = "a" * 40
END = b"\0" * 1024


def object_id(data):
    return hashlib.sha1(f"blob {len(data)}\0".encode("ascii") + data).hexdigest(), len(data)


def member(name, data=b"", kind=tarfile.REGTYPE, declared_size=None, *, mode=None):
    info = tarfile.TarInfo(name)
    info.type = kind
    if kind == tarfile.DIRTYPE:
        info.mode = 0o755
    if mode is not None:
        info.mode = mode
    info.size = len(data) if declared_size is None else declared_size
    if kind in (tarfile.SYMTYPE, tarfile.LNKTYPE):
        info.linkname = "outside"
    padding = b"\0" * (-len(data) % 512)
    return info.tobuf(tarfile.USTAR_FORMAT) + data + padding


PAX = member("pax_global_header", f"52 comment={REVISION}\n".encode(), tarfile.XGLTYPE)


class PackagePayloadTests(unittest.TestCase):
    def test_git_diagnostics_stay_out_of_metadata(self):
        # hash-object reads empty stdin and works outside a Git checkout.
        with (tempfile.TemporaryDirectory() as directory,
              patch.dict(os.environ, {"GIT_TRACE": "1"}),
              patch.object(sys, "stderr") as stderr):
            output = package.git("hash-object", "--stdin", cwd=Path(directory))
        self.assertEqual(output.splitlines(), [object_id(b"")[0].encode("ascii")])
        diagnostics, = stderr.buffer.write.call_args.args
        self.assertIn(b"hash-object", diagnostics)

    def test_command_cli_bounds_build_logs_and_keeps_image_info_separate(self):
        script = Path(package.__file__).with_name("package_process.py")
        command = [sys.executable, "-B", str(script), "--timeout", "10",
                   "--output-limit", "32", sys.executable, "-c"]
        for out_size, err_size, exit_code in [(32, 32, 0), (33, 0, 0), (0, 33, 0), (1, 1, 7)]:
            with self.subTest(out=out_size, err=err_size, child_exit=exit_code):
                child = (f"import sys; sys.stdout.write('o' * {out_size}); "
                         f"sys.stderr.write('e' * {err_size}); sys.exit({exit_code})")
                result = subprocess.run(command + [child], capture_output=True, timeout=20)
                if max(out_size, err_size) > 32:
                    self.assertEqual(result.returncode, 1)
                    self.assertEqual(result.stdout, b"")
                    self.assertIn(b"exceeded output limit (32 bytes)", result.stderr)
                elif exit_code:
                    self.assertEqual(result.returncode, 1)
                    self.assertIn(b"exited 7", result.stderr)
                else:
                    self.assertEqual(result.returncode, 0)
                    self.assertEqual(result.stdout, b"o" * out_size)
                    self.assertEqual(result.stderr, b"e" * err_size)

    def check_member(self, name, blob, contents):
        return package.read_payload(PAX + member(name, contents) + END, REVISION,
                                    {name: object_id(blob)})

    def test_command_file_requires_crlf_for_every_line_break(self):
        blob = b"@echo off\nexit /b 0\n"
        correct = b"@echo off\r\nexit /b 0\r\n"
        self.assertEqual(self.check_member("run.cmd", blob, correct), {"run.cmd": correct})
        for contents in (b"@echo off\r\nexit /b 0\n", blob):
            with self.subTest(contents=contents), self.assertRaisesRegex(ValueError, "CRLF.*run.cmd"):
                self.check_member("run.cmd", blob, contents)

    def test_json_escaped_windows_user_path_is_rejected(self):
        blob = rb'{"prefix":"C:\\Users\\sample\\project"}'
        with self.assertRaisesRegex(ValueError, "local user path.*settings.json"):
            self.check_member("settings.json", blob, blob)

    def test_unsafe_names_fail_before_membership(self):
        for name in ("/root", "C:/file", "//server/share", r"\\server\share",
                     r"directory\file", "file:stream", "a//b", "a/./b", "a/../b", "/",
                     "a\x01b", "a\x7fb", "a\x85b", "NUL.txt", "a/COM1", "a/LPT².h",
                     "conin$", "a./b", "a /b", "a/b.", "a/b ", "a?", "file/"):
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, "unsafe archive path"):
                package.read_payload(PAX + member(name) + END, REVISION, {name: object_id(b"")})
        # A Git directory member ends with a slash. A second slash creates an empty segment.
        with self.assertRaisesRegex(ValueError, "unsafe archive path"):
            package.read_payload(PAX + member("a//", kind=tarfile.DIRTYPE) + END, REVISION, {})

    def test_rejects_duplicate_and_case_colliding_names(self):
        for name in ("path/header.h", "Path/Header.h"):
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, "duplicate or case-colliding"):
                body = member("path", kind=tarfile.DIRTYPE) + member("path/header.h") + member(name)
                package.read_payload(PAX + body + END, REVISION, {"path/header.h": object_id(b"")})

    def test_rejects_links_sparse_and_other_special_types(self):
        for kind in (tarfile.SYMTYPE, tarfile.LNKTYPE, tarfile.GNUTYPE_SPARSE,
                     tarfile.FIFOTYPE, tarfile.CHRTYPE, tarfile.BLKTYPE,
                     tarfile.XHDTYPE, tarfile.XGLTYPE, tarfile.GNUTYPE_LONGNAME):
            with self.subTest(kind=kind), self.assertRaisesRegex(ValueError, "type|link target"):
                package.read_payload(PAX + member("file", kind=kind) + END,
                                     REVISION, {"file": object_id(b"")})

    def test_rejects_legacy_directory_type_before_tarfile_normalization(self):
        body = member("src/", kind=tarfile.AREGTYPE) + member("src/file")
        with self.assertRaisesRegex(ValueError, "unexpected archive member type"):
            package.read_payload(PAX + body + END, REVISION, {"src/file": object_id(b"")})

    def test_owner_can_read_files_and_list_and_traverse_directories(self):
        files = {"src/file": object_id(b"x")}

        def payload(directory_mode, file_mode):
            return (PAX + member("src/", kind=tarfile.DIRTYPE, mode=directory_mode)
                    + member("src/file", b"x", mode=file_mode) + END)

        self.assertEqual(package.read_payload(payload(0o500, 0o400), REVISION, files),
                         {"src/file": b"x"})
        for directory_mode, file_mode, error in (
            (0o755, 0o044, "cannot read: src/file"),
            (0o155, 0o644, "cannot read: src$"),
            (0o655, 0o644, "cannot traverse directory: src$"),
        ):
            with self.subTest(directory=directory_mode, file=file_mode), self.assertRaisesRegex(ValueError, error):
                package.read_payload(payload(directory_mode, file_mode), REVISION, files)

    def test_rejects_unexpected_and_missing_members(self):
        allowed = {"src/Driver.cpp": object_id(b"abc")}
        parent = member("src", kind=tarfile.DIRTYPE)
        source = member("src/Driver.cpp", b"abc")
        for extra in ("pkg", "build", "docs/reference/source", ".github", "hil_logs"):
            with self.subTest(extra=extra), self.assertRaisesRegex(ValueError, "unexpected archive directory"):
                package.read_payload(PAX + parent + source + member(extra, kind=tarfile.DIRTYPE) + END,
                                     REVISION, allowed)
        with self.assertRaisesRegex(ValueError, "unexpected archive directory"):
            package.read_payload(PAX + member("src", b"x", tarfile.DIRTYPE) + source + END,
                                 REVISION, allowed)
        with self.assertRaisesRegex(ValueError, "unexpected archive member"):
            package.read_payload(PAX + parent + source + member("firmware.elf") + END, REVISION, allowed)
        for body in (parent, source):
            with self.subTest(body=body[:20]), self.assertRaisesRegex(ValueError, "missing archive members"):
                package.read_payload(PAX + body + END, REVISION, allowed)
        for changed in (b"abd", b"abcd"):
            with self.subTest(changed=changed), self.assertRaisesRegex(ValueError, "differs from tree"):
                package.read_payload(PAX + parent + member("src/Driver.cpp", changed) + END, REVISION, allowed)

    def test_rejects_private_or_generated_entries_in_git_tree(self):
        for path in ("build-old/anything", "other/managed_components/main.c", "local/hil_logs/data.txt",
                     "img.bin", "member.zip", "sdkconfig", "sdkconfig.old", "dependencies.lock"):
            with self.subTest(path=path), patch.object(package, "git", return_value=(
                f"100644 blob {'a' * 40} 0\t{path}\0".encode()
            )), self.assertRaisesRegex(ValueError, "private or generated path"):
                package.expected_files(REVISION)
        with patch.object(package, "git", return_value=(
            f"100644 blob {'a' * 40} 0\tREADME.md\0".encode()
        )), self.assertRaisesRegex(ValueError, "required package files missing.*LICENSE"):
            package.expected_files(REVISION)

    def test_workflow_file_is_excluded_from_the_expected_export(self):
        names = package.REQUIRED | {".github/workflows/ci.yml"}
        tree = b"".join(f"100644 blob {'a' * 40} 0\t{name}\0".encode() for name in sorted(names))
        with patch.object(package, "git", return_value=tree):
            self.assertEqual(set(package.expected_files(REVISION)), package.REQUIRED)

    def test_checks_header_checksum_size_padding_commit_and_end(self):
        source = member("file", b"x")
        allowed = {"file": object_id(b"x")}
        for body, error in (
            (PAX + source[:100], "header"), (PAX + source[:512], "size"),
            (PAX + b"x" + source[1:] + END, "checksum"),
            (PAX + source[:513] + b"x" + source[514:] + END, "padding"),
            (PAX + member("file", declared_size=10**8) + END, "size"),
            (PAX + source + END[:512], "end records"),
            (PAX + source + END + source, "end records"),
            (PAX + source + END + b"\0", "end records"),
            (source + END, "commit"),
            (PAX + source + END, "commit"),
        ):
            revision = "b" * 40 if body == PAX + source + END else REVISION
            with self.subTest(error=error, size=len(body)), self.assertRaisesRegex(
                (ValueError, tarfile.HeaderError), error
            ):
                package.read_payload(body, revision, allowed)

    def test_member_count_bound(self):
        with patch.object(package, "MAX_MEMBERS", 1), self.assertRaisesRegex(ValueError, "member limit"):
            package.read_payload(PAX + member("first") + member("second") + END, REVISION,
                                 {"first": object_id(b""), "second": object_id(b"")})

    def test_compressed_and_actual_expanded_limits(self):
        compressed = gzip.compress(b"\0" * 10000)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "package.tar.gz"
            path.write_bytes(compressed)
            with patch.object(package, "MAX_COMPRESSED", len(compressed) - 1):
                with self.assertRaisesRegex(ValueError, "compressed byte limit"):
                    package.archive_snapshot(path)
            with patch.object(package, "MAX_EXPANDED", 10000):
                self.assertEqual(len(package.archive_snapshot(path)[0]), 10000)
            with patch.object(package, "MAX_EXPANDED", 9999):
                with self.assertRaisesRegex(ValueError, "expanded byte limit"):
                    package.archive_snapshot(path)

    def test_rejects_bad_gzip_trailer_extra_members_and_trailing_data(self):
        compressed = gzip.compress(PAX + END)
        for data in (b"", b"not-gzip", compressed[:-1], compressed + b"x",
                     compressed + compressed, compressed[:-8] + bytes(8)):
            with self.subTest(size=len(data)), tempfile.TemporaryDirectory() as directory:
                path = Path(directory) / "package.tar.gz"
                path.write_bytes(data)
                with self.assertRaisesRegex(ValueError, "gzip|compressed"):
                    package.archive_snapshot(path)

    def test_extracts_the_validated_snapshot_after_input_replacement(self):
        with tempfile.TemporaryDirectory() as directory:
            work = Path(directory)
            archive = work / "package.tar.gz"
            archive.write_bytes(gzip.compress(PAX + member("file", b"valid") + END))
            data, digest, measured = package.archive_snapshot(archive)
            self.assertEqual(digest, hashlib.sha256(archive.read_bytes()).hexdigest())
            self.assertEqual(measured, archive.stat().st_size)
            archive.unlink()
            archive.write_bytes(gzip.compress(PAX + member("file", b"other") + END))
            files = package.read_payload(data, REVISION, {"file": object_id(b"valid")})
            root = work / "renamed"
            package.extract_payload(files, root)
            self.assertEqual((root / "file").read_bytes(), b"valid")
            with self.assertRaises(FileExistsError):
                package.extract_payload(files, root)


def copy_inputs():
    """Check the working guide against the tree even before creating a Git archive."""
    root = package.ROOT
    files = {path.relative_to(root).as_posix(): path.read_bytes()
             for folder in ("include", "src") for path in (root / folder).rglob("*") if path.is_file()}
    files["LICENSE"] = (root / "LICENSE").read_bytes()
    files["docs/packaging.md"] = (root / "docs/packaging.md").read_text(encoding="utf-8").encode()
    return files


class CopiedComponentTests(unittest.TestCase):
    def test_inventory_matches_guide_and_independent_component(self):
        inputs = copy_inputs()
        project = package.copied_project(inputs)
        prefix = "components/dp8382x/"
        expected = {name: data for name, data in inputs.items()
                    if name not in ("src/README.md", "docs/packaging.md")}
        self.assertEqual(set(project), {prefix + name for name in expected} | {
            "CMakeLists.txt", "main/CMakeLists.txt", "main/main.cpp", prefix + "CMakeLists.txt"})
        cmake = project[prefix + "CMakeLists.txt"].decode()
        for name, data in expected.items():
            self.assertEqual(project[prefix + name], data)
            self.assertEqual(cmake.split().count(name), int(name.endswith(".cpp")))
        self.assertIn("INCLUDE_DIRS include REQUIRES esp_eth esp_timer freertos PRIV_REQUIRES esp_event", cmake)
        self.assertIn("PUBLIC cxx_std_17", cmake)
        for path in ("src/unused.h", "src/esp_idf/unused.cpp"):
            with self.subTest(path=path), self.assertRaisesRegex(ValueError, "documented copy list.*missing=.*unused"):
                package.copied_project({**inputs, path: b""})
        guide = inputs["docs/packaging.md"]
        for replacement in (b"", b"src/PartTable.h\nsrc/PartTable.h\n", b"src/wrong.h\n"):
            with self.subTest(replacement=replacement), self.assertRaisesRegex(ValueError, "documented copy list"):
                package.copied_project({**inputs, "docs/packaging.md": guide.replace(b"src/PartTable.h\n", replacement)})

    def test_missing_private_header(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory) / "copy"
            files = package.copied_project(copy_inputs())
            package.extract_payload(files, root)
            (root / "components/dp8382x/src/DP8382xHealth.h").unlink()
            with self.assertRaisesRegex(ValueError, "copied project files differ: missing=.*src/DP8382xHealth[.]h"):
                package.check_file_tree(root, files, "copied project")

    def test_changed_file(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory) / "copy"
            files = package.copied_project(copy_inputs())
            package.extract_payload(files, root)
            for name in ("src/esp_idf/Phy.cpp", "include/DP8382x/Config.h", "LICENSE"):
                path = root / "components/dp8382x" / name
                data = path.read_bytes()
                path.write_bytes(bytes([data[0] ^ 1]) + data[1:])
                with self.subTest(name=name), self.assertRaisesRegex(
                        ValueError, f"copied project differs from the verified snapshot: components/dp8382x/{name}"):
                    package.check_file_tree(root, files, "copied project")
                path.write_bytes(data)
            package.check_file_tree(root, files, "copied project")

    def test_compile_path_into_another_checkout(self):
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory).resolve()
            root, sdk, out = base / "copy", base / "sdk", base / "build"
            files = package.copied_project(copy_inputs())
            sources = [root / name for name in files if name.endswith(".cpp")]
            entries = [dict(directory=str(out), file=str(source)) for source in
                       [*sources, sdk / "esp_eth.c", "generated.c"]]
            args = files, root, out, sdk
            self.assertEqual(package.check_copy_compile_units(entries, *args), len(sources) - 1)
            for foreign in (package.ROOT / "src/esp_idf/Phy.cpp", "../copy-other/src/esp_idf/Phy.cpp"):
                bad = dict(directory=str(out), file=str(foreign))
                with self.subTest(path=foreign), self.assertRaisesRegex(
                        ValueError, "SDK compile source outside the verified package, SDK and build: .*Phy[.]cpp"):
                    package.check_copy_compile_units([*entries, bad], *args)
            with self.assertRaisesRegex(ValueError, "copied compile units differ: missing="):
                package.check_copy_compile_units(entries[1:], *args)


class PackageChildTests(unittest.TestCase):
    def test_relocated_include_tree_preserves_portable_headers_only(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "source"
            installed = Path(directory) / "installed"
            portable = Path("DP8382x/detail/Register.h")
            adapter = Path("DP8382x/esp_idf/Phy.h")
            for tree in (source, installed):
                (tree / portable).parent.mkdir(parents=True)
                (tree / portable).write_bytes(b"portable")
            (source / adapter).parent.mkdir()
            (source / adapter).write_bytes(b"sdk")
            package.check_installed_headers(source, installed)

            (installed / adapter).parent.mkdir()
            (installed / adapter).write_bytes(b"sdk")
            with self.assertRaisesRegex(ValueError, "unexpected=.*DP8382x/esp_idf/Phy[.]h"):
                package.check_installed_headers(source, installed)
            (installed / adapter).unlink()
            for contents in (b"Portable", b"portabl", b"portable!"):
                (installed / portable).write_bytes(contents)
                with self.subTest(contents=contents), self.assertRaisesRegex(ValueError, "header differs.*Register[.]h"):
                    package.check_installed_headers(source, installed)
            (installed / portable).unlink()
            with self.assertRaisesRegex(ValueError, "missing=.*DP8382x/detail/Register[.]h"):
                package.check_installed_headers(source, installed)

    def test_relocated_include_cannot_link_back_to_exported_headers(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "source"
            installed = Path(directory) / "installed"
            headers = source / "DP8382x"
            headers.mkdir(parents=True)
            (headers / "Config.h").write_bytes(b"portable")
            installed.mkdir()
            link = installed / "DP8382x"
            if os.name == "nt":
                subprocess.run([os.environ["ComSpec"], "/d", "/c", "mklink", "/J", str(link), str(headers)],
                               check=True, capture_output=True, timeout=10)
            else:
                link.symlink_to(headers, target_is_directory=True)
            with self.assertRaisesRegex(ValueError, "linked entry.*DP8382x"):
                package.check_installed_headers(source, installed)

    def test_portable_receipt_requires_stdout_from_each_selected_tool(self):
        names = ["cmake", "ninja", "g++" if os.name == "nt" else "c++"]
        with tempfile.TemporaryDirectory() as directory:
            work = Path(directory)
            commands = []

            def version(label, command, cwd, env, *, timeout, output_limit, stderr_output):
                commands.append(command)
                self.assertEqual((cwd, env["HOME"], timeout, output_limit),
                                 (work, str(work / "home"), 10, 16384))
                stderr_output.extend(b"tool diagnostic\n")
                return [b"cmake version 4.0.1\n\nmore details\n", b"1.12.1\n", b""][len(commands) - 1]

            receipt = io.StringIO()
            with patch.object(package.shutil, "which", side_effect=lambda name: str(work / name)), \
                    patch.object(package, "run_command", side_effect=version), redirect_stdout(receipt):
                with self.assertRaisesRegex(ValueError, "C[+][+] compiler returned an empty version"):
                    package.portable_consumers(work, work)
            self.assertEqual(commands, [[str(work / name), "--version"] for name in names])
            self.assertEqual(receipt.getvalue().splitlines(), [
                f"portable CMake: {work / 'cmake'} (cmake version 4.0.1)",
                f"portable Ninja: {work / 'ninja'} (1.12.1)",
            ])

    def test_sdk_images_require_both_basic_application_outputs(self):
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory)
            binary = output / "dp8382x_basic.bin"
            elf = output / "dp8382x_basic.elf"
            (output / "bootloader.bin").write_bytes(b"other image")
            for contents in (None, b""):
                if contents is not None:
                    binary.write_bytes(contents)
                with self.subTest(contents=contents), self.assertRaisesRegex(ValueError, "missing or empty"):
                    package.check_sdk_images(output, "esp32p4", 18, "dp8382x_basic")
            binary.write_bytes(b"x")
            with self.assertRaises(FileNotFoundError):
                package.check_sdk_images(output, "esp32p4", 18, "dp8382x_basic")
            elf.write_bytes(b"\x7fELF")
            with self.assertRaisesRegex(ValueError, "RISC-V executable ELF"):
                package.check_sdk_images(output, "esp32p4", 18, "dp8382x_basic")

    def test_sdk_image_descriptor_and_trailer_bind_the_basic_elf(self):
        # Literal ELF32 identity and P4 image fields exercise the package
        # check without requiring an installed target SDK for host tests.
        elf = bytearray(70000)
        elf[:7] = b"\x7fELF\x01\x01\x01"
        elf[16:24] = bytes.fromhex("02 00 f3 00 01 00 00 00")
        elf_hash = hashlib.sha256(elf)
        image = bytearray(70016)
        image[:2] = bytes.fromhex("e9 01")
        image[12] = 18
        image[23] = 1
        image[24:28] = (0x40090020).to_bytes(4, "little")  # First DROM segment of p69b-basic.
        image[28:32] = (69980).to_bytes(4, "little")
        image[32:36] = bytes.fromhex("32 54 cd ab")
        image[80:112] = b"dp8382x_basic".ljust(32, b"\0")
        image[176:208] = elf_hash.digest()
        checksum = 0xef
        for value in image[32:32 + 69980]:
            checksum ^= value
        image[-1] = checksum
        packed = image + hashlib.sha256(image).digest()
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory)
            binary = output / "dp8382x_basic.bin"
            executable = output / "dp8382x_basic.elf"
            executable.write_bytes(elf)
            binary.write_bytes(packed)
            self.assertEqual(package.check_sdk_images(output, "esp32p4", 18, "dp8382x_basic"),
                             (len(packed), hashlib.sha256(packed).hexdigest(), elf_hash.hexdigest()))
            with self.assertRaisesRegex(ValueError, "esp32s31 application image header"):
                package.check_sdk_images(output, "esp32s31", 32, "dp8382x_basic")
            # A different chip ID in the header changes the trailer but leaves the
            # segment checksum unchanged. Both files are individually valid.
            s31 = bytearray(image)
            s31[12] = 32
            s31.extend(hashlib.sha256(s31).digest())
            binary.write_bytes(s31)
            self.assertEqual(package.check_sdk_images(output, "esp32s31", 32, "dp8382x_basic"),
                             (len(s31), hashlib.sha256(s31).hexdigest(), elf_hash.hexdigest()))
            with self.assertRaisesRegex(ValueError, "esp32p4 application image header"):
                package.check_sdk_images(output, "esp32p4", 18, "dp8382x_basic")
            # A second segment contributes just its four data bytes to XOR.
            second_header = 32 + 69980
            two_segments = image[:second_header] + bytes.fromhex(
                "20 00 09 40 04 00 00 00 01 04 10 40")
            two_segments[1] = 2
            two_segments.extend(bytes(7) + bytes([checksum ^ 0x55]))
            binary.write_bytes(two_segments + hashlib.sha256(two_segments).digest())
            self.assertEqual(package.check_sdk_images(output, "esp32p4", 18, "dp8382x_basic")[0],
                             len(two_segments) + 32)
            for offset, error in (
                (-1, "segment checksum"), (second_header + 8, "segment checksum"),
                (second_header + 4, "segment length"), (second_header + 7, "segment length"),
            ):
                damaged = bytearray(two_segments)
                damaged[offset] ^= 1
                with self.subTest(rehashed_offset=offset), self.assertRaisesRegex(ValueError, error):
                    binary.write_bytes(damaged + hashlib.sha256(damaged).digest())
                    package.check_sdk_images(output, "esp32p4", 18, "dp8382x_basic")
            for name, payload, error in (
                ("one byte", b"x", "header or first segment"),
                ("short descriptor", image[:207], "header or first segment"),
                ("cut trailer", packed[:-1], "SHA-256 trailer"),
                ("extra bytes", packed + b"x", "SHA-256 trailer"),
            ):
                with self.subTest(name=name), self.assertRaisesRegex(ValueError, error):
                    binary.write_bytes(payload)
                    package.check_sdk_images(output, "esp32p4", 18, "dp8382x_basic")
            for offset, error in (
                (0, "header or first segment"), (12, "header or first segment"),
                (23, "header or first segment"), (31, "header or first segment"),
                (32, "descriptor"), (80, "descriptor"), (176, "ELF SHA-256"),
                (65536, "SHA-256 trailer"),
            ):
                damaged = bytearray(packed)
                damaged[offset] ^= 1
                with self.subTest(offset=offset), self.assertRaisesRegex(ValueError, error):
                    binary.write_bytes(damaged)
                    package.check_sdk_images(output, "esp32p4", 18, "dp8382x_basic")
            binary.write_bytes(packed)
            for contents, error in ((elf[:-1], "ELF SHA-256"), (elf + b"x", "ELF SHA-256"),
                                    (elf[:18] + b"\x3e" + elf[19:], "RISC-V executable ELF")):
                executable.write_bytes(contents)
                with self.subTest(error=error), self.assertRaisesRegex(ValueError, error):
                    package.check_sdk_images(output, "esp32p4", 18, "dp8382x_basic")

    def test_sdk_description_must_identify_the_selected_sdk_and_extracted_project(self):
        with tempfile.TemporaryDirectory() as directory:
            work = Path(directory).resolve()
            sdk = work / "sdk"
            root = work / "export"
            output = root / "p4-build"
            project = root / "examples/esp_idf/basic"
            metadata = dict(target="esp32p4", project_name="dp8382x_basic", idf_path=str(sdk),
                            build_dir=str(output),
                            project_path=str(project), config_file=str(output / "sdkconfig"),
                            build_component_paths=[str(project / "main"), str(sdk / "components/esp_eth"),
                                                   str(root), ""])
            expected = root, project, output, sdk, "esp32p4", "dp8382x_basic"
            package.check_sdk_project(metadata, *expected)
            with self.assertRaisesRegex(ValueError, "target"):
                package.check_sdk_project({**metadata, "target": "esp32s31"}, *expected)
            with self.assertRaisesRegex(ValueError, "config_file"):
                package.check_sdk_project({**metadata, "config_file": str(project / "sdkconfig")}, *expected)
            for key in metadata:
                for value in (None, "relative", str(work / "other")):
                    with self.subTest(key=key, value=value), self.assertRaisesRegex(ValueError, key):
                        package.check_sdk_project({**metadata, key: value}, *expected)
            for paths in ([], [str(work / "other")], [str(project)], [root.name], [None]):
                with self.subTest(paths=paths), self.assertRaisesRegex(ValueError, "build_component_paths"):
                    package.check_sdk_project({**metadata, "build_component_paths": paths}, *expected)
            valid = metadata["build_component_paths"][:-1]
            for extra in (str(package.ROOT), str(work / "sibling"), str(sdk / "../foreign"),
                          "relative", None, ""):
                paths = [extra, *valid]
                with self.subTest(extra=extra), self.assertRaisesRegex(ValueError, "build_component_paths"):
                    package.check_sdk_project({**metadata, "build_component_paths": paths}, *expected)
            package.check_sdk_project({**metadata, "build_component_paths": valid}, *expected)

    def test_sdk_config_requires_the_selected_board(self):
        usb = ["CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y", "CONFIG_ESP_CONSOLE_SECONDARY_NONE=y",
               "# CONFIG_DP8382X_BOARD_READY is not set"]
        p4 = ['CONFIG_IDF_TARGET="esp32p4"', "CONFIG_IDF_TARGET_ESP32P4=y",
              "CONFIG_ESP32P4_REV_MIN_300=y", "CONFIG_ESP_REV_MIN_FULL=300", *usb]
        s31 = ['CONFIG_IDF_TARGET="esp32s31"', "CONFIG_IDF_TARGET_ESP32S31=y", *usb]
        for target, config, other in (("esp32p4", p4, s31), ("esp32s31", s31, p4)):
            package.check_sdk_config(config, target)
            for wrong in (other, [other[0], *config[1:]], [*config, other[1]], [*config, other[0]]):
                with self.subTest(wrong=wrong), self.assertRaisesRegex(ValueError, "target"):
                    package.check_sdk_config(wrong, target)
            for line in config:
                with self.subTest(missing=line), self.assertRaises(ValueError):
                    package.check_sdk_config([item for item in config if item != line], target)
            for extra in ("CONFIG_DP8382X_BOARD_READY=y", "CONFIG_ESP_CONSOLE_UART=y", "CONFIG_ESP_CONSOLE_UART_DEFAULT=y",
                          "CONFIG_ESP_CONSOLE_SECONDARY_USB_SERIAL_JTAG=y"):
                with self.subTest(extra=extra), self.assertRaises(ValueError):
                    package.check_sdk_config([*config, extra], target)

    def test_sdk_compile_database_requires_isolated_sources_and_build_directories(self):
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory).resolve()
            root, sdk = base / "export", base / "sdk"
            out = root / "p4-build"
            files = dict.fromkeys(("src/core.cpp", "examples/esp_idf/basic/main/main.cpp",
                                   "examples/common/Dp8382xCli.cpp",
                                   "examples/esp_idf/common/Dp8382xConsolePump.cpp",
                                   "examples/esp_idf/common/Dp8382xUartConsole.cpp"), b"")
            uart = ["CONFIG_ESP_CONSOLE_SECONDARY_NONE=y", "CONFIG_ESP_CONSOLE_UART_DEFAULT=y"]
            usb = [uart[0], "CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y"]
            inputs = [*(root / name for name in files), sdk / "components/esp_eth/eth.c",
                      "project_elf_src_esp32p4.c"]
            entries = [dict(directory=str(out), file=str(source)) for source in inputs]
            self.assertEqual(package.check_sdk_compile_units(entries, files, root, out, sdk, uart), 1)
            for bad in (dict(directory=str(out), file=str(package.ROOT / "src/DP8382x.cpp")),
                        dict(directory=str(out), file=str(root / "unpacked-extra.cpp")),
                        dict(directory=str(out), file="../../sibling/extra.cpp"),
                        dict(directory=str(base / "foreign"), file=str(root / "src/core.cpp")),
                        dict(directory="relative", file="core.cpp"), {}, {"file": None}):
                with self.subTest(bad=bad), self.assertRaisesRegex(ValueError, "compile"):
                    package.check_sdk_compile_units([*entries, bad], files, root, out, sdk, uart)
            for index in range(len(files)):
                with self.subTest(missing=inputs[index]), self.assertRaisesRegex(ValueError, "missing"):
                    package.check_sdk_compile_units(entries[:index] + entries[index + 1:], files, root, out, sdk, uart)

            usb_file = "examples/esp_idf/common/Dp8382xUsbConsole.cpp"
            files[usb_file] = b""
            usb_entry = dict(directory=str(out), file=str(root / usb_file))
            switched = [entry for entry in entries if not entry["file"].endswith("Dp8382xUartConsole.cpp")]
            switched.append(usb_entry)
            self.assertEqual(package.check_sdk_compile_units(switched, files, root, out, sdk, usb), 1)
            for db, config in ((entries, usb), (switched, uart), ([*entries, usb_entry], usb),
                               (entries, uart[1:]), (entries, uart + usb), (entries, uart[:1])):
                with self.subTest(config=config), self.assertRaisesRegex(ValueError, "console"):
                    package.check_sdk_compile_units(db, files, root, out, sdk, config)

    def test_windows_clangd_checks_snapshot_before_extracting_outside_export(self):
        contents = b"pinned archive fixture"
        with (tempfile.TemporaryDirectory() as directory,
              patch.object(package, "CLANGD_ARCHIVE_SIZE", len(contents)),
              patch.object(package, "CLANGD_ARCHIVE_SHA256", hashlib.sha256(contents).hexdigest()),
              patch.dict(os.environ, {"SystemRoot": directory}),
              patch.object(package, "run_command") as extract):
            work = Path(directory)
            archive = work / "download.tar.xz"
            for invalid in (contents[:-1], contents + b"x", contents[::-1]):
                archive.write_bytes(invalid)
                with self.subTest(data=invalid), self.assertRaisesRegex(ValueError, "pinned ESP-IDF Win64"):
                    package.windows_clangd_bin(archive, work, {})
                extract.assert_not_called()
                self.assertFalse((work / "clangd-tool").exists())

            archive.write_bytes(contents)
            env = {"PATH": "isolated"}
            bindir = package.windows_clangd_bin(archive, work, env)
            private = work / "clangd-tool"
            snapshot = private / "tool.tar.xz"
            self.assertEqual(bindir, private / "esp-clangd/bin")
            self.assertEqual(snapshot.read_bytes(), contents)
            extract.assert_called_once_with("extract pinned esp-clangd", [
                str(work / "System32/tar.exe"), "-xf", str(snapshot),
            ], private, env, timeout=60, output_limit=65536)

    def test_sdk_uses_separate_tool_temp_until_build_exits(self):
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory).resolve()
            package_work = base / "esp/build/pkg"
            root = package_work / "renamed-source"
            root.mkdir(parents=True)
            sdk = base / "esp/idf"
            launcher = "windows_sdk_launcher" if os.name == "nt" else "posix_sdk_launcher"
            env = {"PATH": "isolated-tools"}
            archive = base / "cached-clangd.tar.xz"

            def child(label, *args, **kwargs):
                if label == "Git rev-parse":
                    return f"{sdk}\n{package.SDK_REVISION}\n".encode()
                if label in ("pinned ESP-IDF activation", "extracted esp32p4 link"):
                    bindir, original_path = env["PATH"].split(os.pathsep)
                    self.assertEqual(original_path, "isolated-tools")
                    self.assertTrue(Path(bindir).is_dir())
                    self.assertFalse(Path(bindir).is_relative_to(base / "esp"))
                    self.assertEqual(env["TMP"], str(package_work))
                if label == "extracted esp32p4 link":
                    raise ValueError("fixture build failure")
                return b""

            with (patch.object(tempfile, "tempdir", str(base)),
                  patch.object(package, launcher, return_value=(sdk, ["idf"], env)),
                  patch.object(package, "windows_clangd_bin", side_effect=lambda arc, work, env: work) as unpack,
                  patch.object(package, "run_command", side_effect=child)):
                with self.assertRaisesRegex(ValueError, "fixture build failure"):
                    package.sdk_consumer(root, copy_inputs(), archive)
            unpack.assert_called_once()
            self.assertEqual(unpack.call_args.args[0], archive)
            self.assertFalse(unpack.call_args.args[1].exists())

    def test_sdk_builds_have_private_directories_and_target_specific_expectations(self):
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory).resolve()
            sdk, root = base / "idf", base / "export"
            root.mkdir()
            launcher = "windows_sdk_launcher" if os.name == "nt" else "posix_sdk_launcher"
            expected = {"esp32p4": 18, "esp32s31": 32}

            def child(label, command, *args, **kwargs):
                if label == "Git rev-parse":
                    return f"{sdk}\n{package.SDK_REVISION}\n".encode()
                if command[-1] != "build":
                    return b""
                output = Path(command[command.index("-B") + 1])
                copied = label.startswith("copied ")
                target = output.name.removeprefix("build-") if copied else output.name
                self.assertIn(target, expected)
                self.assertEqual(output.parent, base)
                self.assertEqual(list(output.iterdir()), [])
                self.assertIn(f"IDF_TARGET={target}", command)
                config = output / "sdkconfig"
                self.assertIn(f"SDKCONFIG={config.as_posix()}", command)
                project = Path(command[command.index("-C") + 1])
                if copied:
                    self.assertEqual(project, base / f"copy-{target}")
                    self.assertIn('set(ENV{IDF_COMPONENT_MANAGER} "0")', (project / "CMakeLists.txt").read_text())
                    component = project / "components/dp8382x"
                    self.assertFalse((component / "idf_component.yml").exists())
                else:
                    self.assertIn("DP8382X_OFFLINE_PACKAGE_CHECK=ON", command)
                    self.assertEqual(project, root / "examples/esp_idf/basic")
                    component = root
                metadata = dict(target=target, project_name="dp8382x_copy" if copied else "dp8382x_basic", idf_path=str(sdk),
                                build_dir=str(output), project_path=str(project), config_file=str(config),
                                build_component_paths=[str(project / "main"), str(component)])
                (output / "project_description.json").write_text(json.dumps(metadata), encoding="utf-8")
                (output / "basic_identity").mkdir()
                (output / "basic_identity/ExampleIdentity.h").write_text(
                    '#pragma once\n#define EXAMPLE_GIT_COMMIT "unknown"\n#define EXAMPLE_GIT_TREE "unknown"\n',
                    encoding="utf-8")
                config.write_text(
                    f'CONFIG_IDF_TARGET="{target}"\nCONFIG_IDF_TARGET_{target.upper()}=y\n'
                    'CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y\nCONFIG_ESP_CONSOLE_SECONDARY_NONE=y\n'
                    '# CONFIG_DP8382X_BOARD_READY is not set\n' +
                    ('CONFIG_ESP32P4_REV_MIN_300=y\nCONFIG_ESP_REV_MIN_FULL=300\n' if target == "esp32p4" else ""),
                    encoding="utf-8")
                entries = [dict(directory=str(output), file=str(path)) for path in project.rglob("*.cpp")]
                (output / "compile_commands.json").write_text(json.dumps(entries), encoding="utf-8")
                return b""

            with (patch.object(package, launcher, return_value=(sdk, ["idf"], {})),
                  patch.object(package, "run_command", side_effect=child),
                  patch.object(package, "check_sdk_compile_units", return_value=1) as units,
                  patch.object(package, "check_sdk_images", return_value=(1, "bin", "elf")) as images,
                  redirect_stdout(io.StringIO())):
                package.sdk_consumer(root, copy_inputs())
            self.assertEqual(units.call_count, 2)
            self.assertEqual([call.args for call in images.call_args_list], [
                (base / (prefix + target), target, chip, name)
                for target, chip in expected.items()
                for prefix, name in (("", "dp8382x_basic"), ("build-", "dp8382x_copy"))])

    def test_posix_sdk_launcher_requires_activation_and_uses_its_own_driver(self):
        with tempfile.TemporaryDirectory() as directory:
            sdk = Path(directory).resolve()
            driver = sdk / "tools/idf.py"
            venv = sdk / "venv"
            python = venv / "bin/python"
            with patch.dict(os.environ, {"PATH": "unrelated", "CMAKE_PREFIX_PATH": "checkout",
                                         "ESP_ROM_ELF_DIR": "activated-roms"}, clear=True):
                with self.assertRaisesRegex(ValueError, "absolute IDF_PATH"):
                    package.posix_sdk_launcher()
                os.environ["IDF_PATH"] = str(sdk)
                os.environ["IDF_PYTHON_ENV_PATH"] = "relative"
                with self.assertRaisesRegex(ValueError, "absolute IDF_PYTHON_ENV_PATH"):
                    package.posix_sdk_launcher()
                os.environ["IDF_PYTHON_ENV_PATH"] = str(venv)
                with self.assertRaisesRegex(ValueError, "tools/idf.py"):
                    package.posix_sdk_launcher()
                driver.parent.mkdir()
                driver.touch()
                python.parent.mkdir(parents=True)
                python.touch()
                selected, command, env = package.posix_sdk_launcher()
                self.assertEqual(selected, sdk)
                self.assertEqual(command, [str(python), str(driver)])
                self.assertEqual(env["ESP_ROM_ELF_DIR"], "activated-roms")
                self.assertNotIn("CMAKE_PREFIX_PATH", env)

    def test_sdk_pin_mismatch_stops_before_running_idf(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            launcher = "windows_sdk_launcher" if os.name == "nt" else "posix_sdk_launcher"
            cases = ((root, "other", "revision other differs"),
                     (root.parent, package.SDK_REVISION, "checkout root"))
            for checkout, revision, error in cases:
                reply = f"{checkout}\n{revision}\n".encode()
                with (self.subTest(error=error),
                      patch.object(package, launcher, return_value=(root, [], {})),
                      patch.object(package, "run_command", return_value=reply) as run):
                    with self.assertRaisesRegex(ValueError, error):
                        package.sdk_consumer(root, {})
                    self.assertEqual(run.call_count, 1)
                    self.assertEqual(run.call_args.args[1][1:], ["rev-parse", "--show-toplevel", "HEAD"])
                    self.assertEqual(run.call_args.args[2], root)

    def test_sdk_tracked_changes_at_pinned_head_stop_before_activation(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            sdk = root / "sdk"
            launcher = "windows_sdk_launcher" if os.name == "nt" else "posix_sdk_launcher"
            identity = f"{sdk}\n{package.SDK_REVISION}\n".encode()
            failure = ValueError("pinned SDK tracked sources exited 1\nM\tcomponents/esp_eth")
            with (patch.object(package, launcher, return_value=(sdk, [], {})),
                  patch.object(package, "run_command", side_effect=[identity, failure]) as run):
                with self.assertRaisesRegex(ValueError, "tracked sources exited 1"):
                    package.sdk_consumer(root, {})
                self.assertEqual(run.call_count, 2)
                self.assertEqual(run.call_args.args[1][1:], [
                    "--no-optional-locks", "-C", str(sdk), "diff", "--exit-code",
                    "--name-status", "--ignore-submodules=untracked", "HEAD", "--",
                ])

    def test_child_exit_and_stderr_are_reported_for_each_phase(self):
        with tempfile.TemporaryDirectory() as directory:
            for phase in ("configure", "build", "run"):
                with self.subTest(phase=phase), self.assertRaisesRegex(
                    ValueError, f"{phase} exited 7\nchild failed"
                ):
                    run_command(phase, [sys.executable, "-c",
                                       "import sys; sys.stderr.write('child failed'); sys.exit(7)"],
                                Path(directory), timeout=5)

    def test_stderr_only_for_documentation_diagnostics(self):
        with tempfile.TemporaryDirectory() as directory:
            command = [sys.executable, "-c",
                       "import sys; print('progress' * 1000); sys.stderr.write('warning'); sys.exit(1)"]
            work = Path(directory)
            settings = dict(timeout=5, expected_exit=1, stderr_only=True)
            self.assertEqual(run_command("Doxygen", command, work, output_limit=7, **settings), b"warning")
            with self.assertRaisesRegex(ValueError, "exceeded output limit"):
                run_command("Doxygen", command, work, output_limit=6, **settings)
            with self.assertRaisesRegex(ValueError, "Doxygen exited 0"):
                run_command("Doxygen", [sys.executable, "-c", "pass"], work, **settings)

    def test_child_combined_output_cap(self):
        with tempfile.TemporaryDirectory() as directory:
            work = Path(directory)
            command = [sys.executable, "-c", "import os; os.write(1, b'x'*512); os.write(2, b'y'*513)"]
            with self.assertRaisesRegex(ValueError, "output limit"):
                run_command("build", command, work, timeout=5, output_limit=1024)
            self.assertEqual(len(run_command("build", command, work, timeout=5, output_limit=1025)), 1025)

    def test_dependency_stdout_and_stderr_have_independent_bounds(self):
        with tempfile.TemporaryDirectory() as directory:
            work = Path(directory)
            diagnostics = bytearray()
            settings = dict(timeout=5, output_limit=7, stderr_output=diagnostics)
            write = "import os; os.write(1, b'closure'); os.write(2, b'warning')"
            data = run_command("scan", [sys.executable, "-c", write], work, **settings)
            self.assertEqual(data, b"closure")
            self.assertEqual(diagnostics, b"warning")
            for stream in (1, 2):
                with self.subTest(stream=stream), self.assertRaisesRegex(ValueError, "exceeded output limit"):
                    run_command("scan", [sys.executable, "-c", write + f"; os.write({stream}, b'x')"],
                                work, **settings)
            with self.assertRaisesRegex(ValueError, r"^scan exited 7\nwarning\nstdout:\nclosure$"):
                run_command("scan", [sys.executable, "-c", write + "; raise SystemExit(7)"],
                            work, **settings)

    def test_timing_out_supervisor_releases_nested_command_lock(self):
        with tempfile.TemporaryDirectory() as directory:
            work = Path(directory)
            script = work / "nested.py"
            script.write_text(
                "import sqlite3, time\n"
                "from pathlib import Path\n"
                "db = sqlite3.connect('nested.db')\n"
                "db.execute('BEGIN EXCLUSIVE')\n"
                "Path('acquired').touch()\n"
                "time.sleep(30)\n", encoding="utf-8")
            supervise = (
                "import sys\nfrom pathlib import Path\n"
                "sys.path.insert(0, sys.argv[1])\n"
                "from tools.package_process import run_command\n"
                "run_command('inner scan', [sys.executable, 'nested.py'], Path.cwd(), "
                "timeout=20, stderr_output=bytearray(), parent_owns_group=True)\n")
            with self.assertRaisesRegex(ValueError, "supervisor timed out"):
                run_command("supervisor", [sys.executable, "-c", supervise,
                                           str(Path(__file__).resolve().parents[1])], work, timeout=3)
            self.assertTrue((work / "acquired").is_file())
            connection = sqlite3.connect(work / "nested.db", timeout=1)
            try:
                connection.execute("BEGIN EXCLUSIVE")
            finally:
                connection.close()

    def test_captured_diagnostics_do_not_wait_for_callers_stderr(self):
        supervisor = """
import sys
from pathlib import Path
from tools.package_process import run_command
diagnostics = bytearray()
run_command("scan", [sys.executable, "-c", "import sys; sys.stderr.buffer.write(b'x' * 262144)"],
            Path.cwd(), timeout=3, stderr_output=diagnostics)
raise SystemExit(0 if diagnostics == b'x' * 262144 else 1)
"""
        # Leave the caller's pipe unread until it exits. Forwarding diagnostics
        # into this pipe would block the runner after the child has finished.
        with subprocess.Popen([sys.executable, "-B", "-c", supervisor],
                              cwd=Path(__file__).resolve().parents[1], stderr=subprocess.PIPE) as process:
            try:
                status = process.wait(timeout=8)
            finally:
                process.kill()
                _, diagnostics = process.communicate(timeout=5)
        self.assertEqual(status, 0, diagnostics[-4096:])
        self.assertEqual(diagnostics, b"")

    def test_timeout_releases_locks_held_by_child_and_grandchild(self):
        # Each process holds its own OS-backed database lock until it exits.
        # Confirm both acquired it before checking that termination released it.
        program = """
import os, sqlite3, subprocess, sys, time
from pathlib import Path
role = sys.argv[1]
db = sqlite3.connect(role + ".db")
db.execute("BEGIN EXCLUSIVE")
Path(role + ".pid").write_text(str(os.getpid()))
if role == "child":
    subprocess.Popen([sys.executable, __file__, "grandchild"])
time.sleep(30)
"""
        with tempfile.TemporaryDirectory() as directory:
            work = Path(directory)
            script = work / "hold_lock.py"
            script.write_text(program, encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "timed out"):
                run_command("run", [sys.executable, str(script), "child"], work, timeout=3)
            for role in ("child", "grandchild"):
                pid = int((work / f"{role}.pid").read_text())
                with self.subTest(role=role, pid=pid):
                    db = sqlite3.connect(work / f"{role}.db", timeout=1)
                    try:
                        db.execute("BEGIN EXCLUSIVE")
                    finally:
                        db.close()

    def test_failure_cleanup_preserves_outside_sentinel(self):
        with tempfile.TemporaryDirectory() as directory:
            parent = Path(directory)
            outside = parent / "outside"
            outside.mkdir()
            sentinel = outside / "sentinel"
            sentinel.write_bytes(b"keep")
            with self.assertRaisesRegex(ValueError, "configure exited 7"):
                with tempfile.TemporaryDirectory(dir=parent) as temp:
                    work = Path(temp)
                    link = work / "outside-link"
                    if os.name == "nt":
                        subprocess.run([os.environ["ComSpec"], "/d", "/c", "mklink", "/J",
                                        str(link), str(outside)], check=True, capture_output=True, timeout=10)
                    else:
                        link.symlink_to(outside, target_is_directory=True)
                    run_command("configure", [sys.executable, "-c", "raise SystemExit(7)"], work, timeout=5)
            self.assertFalse(work.exists())
            self.assertEqual(sentinel.read_bytes(), b"keep")
