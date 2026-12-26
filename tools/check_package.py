#!/usr/bin/env python3
"""Validate a Git tar.gz of HEAD and optionally run isolated package consumers."""

from __future__ import annotations

import argparse
from contextlib import ExitStack
from functools import reduce
import hashlib
import json
import os
from operator import xor
from pathlib import Path, PurePosixPath
import re
import shutil
import stat
import subprocess
import sys
import tarfile
import tempfile
import unicodedata
import zlib

if __package__:
    from .package_process import run_command
else:
    from package_process import run_command


ROOT = Path(__file__).resolve().parents[1]
MAX_COMPRESSED = 8 * 1024 * 1024
MAX_EXPANDED = 8 * 1024 * 1024
MAX_MEMBERS = 512
BLOCK = tarfile.BLOCKSIZE
ZERO_BLOCK = bytes(BLOCK)
SDK_REVISION = "051e4c4eb20346e043cdd47bc388fde75ff8af63"
SDK_CHECKOUT = Path("C:/esp/v6.1.1/esp-idf")
# ESP-IDF v6.1.1 bootloader_support/include/esp_app_format.h, esp_chip_id_t.
SDK_CHIP_IDS = {"esp32p4": 18, "esp32s31": 32}
SDK_PROJECT = "dp8382x_basic"
COPY_PROJECT = "dp8382x_copy"
COPY_COMPONENT = "components/dp8382x"
# Win64 esp-clangd archive in tools/tools.json at SDK_REVISION.
CLANGD_ARCHIVE_SIZE = 14144936
CLANGD_ARCHIVE_SHA256 = "1a91c04bb570e0740eede529b20c98c2dd0be6750eb7d91a7226e19f3d88d490"
EXCLUDED = {
    PurePosixPath(name) for name in (
        "docs/reference/source", "docs/reference/text", "docs/reference/analysis",
        "docs/prompts", ".github", "test", "tools",
    )
}
REQUIRED = {
    "CMakeLists.txt", "cmake/DP8382xConfig.cmake.in", "CONTRIBUTING.md", "LICENSE",
    "docs/packaging.md", "docs/reference/THIRD_PARTY_NOTICES.md", "library.json",
    "idf_component.yml", "include/DP8382x/DP8382x.h", "include/DP8382x/Version.h",
    "include/DP8382x/esp_idf/Phy.h", "src/DP8382x.cpp", "src/esp_idf/Phy.cpp",
    "src/esp_idf/PhyControl.cpp", "examples/portable/basic/CMakeLists.txt",
    "examples/esp_idf/basic/CMakeLists.txt", "examples/esp_idf/owner/CMakeLists.txt",
    "examples/esp_idf/basic/main/BuildIdentity.cmake", "scripts/generate_version.py",
    "scripts/idf.cmd", "scripts/idf.ps1",
}
LOCAL_PATH = re.compile(rb"(?:[a-z]:[/\\]+(?:users|documents and settings)[/\\]+|/(?:home|Users)/)[^/\\\s]+",
                        re.IGNORECASE)
DEVICE_NAME = re.compile(r"(?:CON|PRN|AUX|NUL|CONIN\$|CONOUT\$|(?:COM|LPT)[1-9¹²³])",
                         re.IGNORECASE)
PRIVATE_DIRECTORIES = {".git", ".pio", ".vscode", "__pycache__", "hil_logs", "managed_components"}
PRIVATE_SUFFIXES = {
    ".a", ".bin", ".dll", ".elf", ".exe", ".gz", ".jsonl", ".log", ".map", ".o",
    ".obj", ".pdf", ".pyc", ".so", ".zip",
}


def git(*args: str, cwd: Path = ROOT, executable: str = "git",
        env: dict[str, str] | None = None) -> bytes:
    """Return Git metadata bytes and forward bounded diagnostics to stderr."""
    diagnostics = bytearray()
    data = run_command(f"Git {args[0]}", [executable, *args], cwd, env,
                       timeout=15, stderr_output=diagnostics)
    if diagnostics:
        sys.stderr.buffer.write(diagnostics)
    return data


def validate_path(name: str) -> None:
    """Reject ambiguous paths before interpreting any components on the host."""
    for part in name.split("/"):
        if (not part or part in {".", ".."} or part.endswith((".", " "))
                or any(char in '\\:<>"|?*' or unicodedata.category(char) == "Cc" for char in part)
                or DEVICE_NAME.fullmatch(part.split(".", 1)[0].rstrip(" "))):
            raise ValueError(f"unsafe archive path: {name!r}")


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
        validate_path(name)
        if (any(part.casefold() in PRIVATE_DIRECTORIES or part.casefold().startswith("build")
                for part in path.parts[:-1])
                or path.suffix.casefold() in PRIVATE_SUFFIXES
                or path.name.casefold() in {"sdkconfig", "dependencies.lock", "compile_commands.json"}
                or (path.name.casefold().startswith("sdkconfig.")
                    and not path.name.casefold().startswith("sdkconfig.defaults"))):
            raise ValueError(f"private or generated path in package tree: {name}")
        if kind != "blob" or mode not in {"100644", "100755"}:
            raise ValueError(f"unsupported tracked package entry: {name}")
        files[name] = (object_id, int(size))
    if missing := REQUIRED.difference(files):
        raise ValueError(f"required package files missing from {revision}: {', '.join(sorted(missing))}")
    return files


def archive_snapshot(archive: Path) -> tuple[bytes, str, int]:
    """Read once, bound actual decompression and verify the single gzip trailer."""
    with archive.open("rb") as source:
        packed = source.read(MAX_COMPRESSED + 1)
    if len(packed) > MAX_COMPRESSED:
        raise ValueError("archive exceeds compressed byte limit")
    stream = zlib.decompressobj(wbits=31)
    try:
        data = stream.decompress(packed, MAX_EXPANDED + 1)
    except zlib.error as error:
        raise ValueError(f"invalid gzip archive: {error}") from error
    if len(data) > MAX_EXPANDED:
        raise ValueError("archive exceeds expanded byte limit")
    if not stream.eof or stream.unused_data:
        raise ValueError("incomplete gzip stream or trailing compressed data")
    return data, hashlib.sha256(packed).hexdigest(), len(packed)


def read_payload(data: bytes, revision: str, files: dict[str, tuple[str, int]]) -> dict[str, bytes]:
    """Validate the Git USTAR/PAX subset completely and retain only file contents."""
    directories = {parent.as_posix() for name in files for parent in PurePosixPath(name).parents
                   if parent != PurePosixPath(".")}
    seen = {}
    contents_by_name = {}
    algorithm = "sha256" if len(revision) == 64 else "sha1"
    comment = f"comment={revision}\n".encode("ascii")
    pax_record = str(len(comment) + 3).encode("ascii") + b" " + comment
    offset = 0
    while True:
        header = data[offset:offset + BLOCK]
        if header == ZERO_BLOCK:
            trailer = data[offset:]
            if len(trailer) < 2 * BLOCK or len(trailer) % BLOCK or any(trailer):
                raise ValueError("invalid tar end records")
            break
        if len(header) != BLOCK or header[257:265] != tarfile.POSIX_MAGIC:
            raise ValueError("missing or malformed USTAR header")
        # TarInfo checks the checksum but normalizes legacy directory types and
        # trailing slashes. Validate the original type and name from the header.
        info = tarfile.TarInfo.frombuf(header, "utf-8", "strict")
        kind = header[156:157]
        if any(header[157:257]) or any(header[345:500]):
            raise ValueError("unexpected link target or extended USTAR name")
        raw_name, _, padding = header[:100].partition(b"\0")
        if any(padding):
            raise ValueError("malformed tar name field")
        name = raw_name.decode("utf-8")
        start = offset + BLOCK
        end = start + info.size
        following = (end + BLOCK - 1) // BLOCK * BLOCK
        if info.size < 0 or following > len(data):
            raise ValueError(f"invalid declared tar member size: {name!r}")
        if any(data[end:following]):
            raise ValueError(f"nonzero tar member padding: {name!r}")
        contents = data[start:end]
        first = offset == 0
        offset = following
        if first:
            if kind != tarfile.XGLTYPE or name != "pax_global_header" or contents != pax_record:
                raise ValueError("archive commit does not match the requested checkout revision")
            continue
        if len(seen) >= MAX_MEMBERS:
            raise ValueError("archive exceeds member limit")
        if kind not in {tarfile.REGTYPE, tarfile.DIRTYPE}:
            raise ValueError(f"unexpected archive member type: {name!r}")
        directory = kind == tarfile.DIRTYPE
        if directory:
            name = name.removesuffix("/")
        validate_path(name)
        # The private extraction creates fresh files with local permissions.
        # Check the owner's access in the archive before those modes are lost.
        if not info.mode & stat.S_IRUSR:
            raise ValueError(f"archive owner cannot read: {name}")
        if directory and not info.mode & stat.S_IXUSR:
            raise ValueError(f"archive owner cannot traverse directory: {name}")
        key = name.casefold()
        if key in seen:
            raise ValueError(f"duplicate or case-colliding archive member: {name}")
        seen[key] = name
        if directory:
            if name not in directories or info.size != 0:
                raise ValueError(f"unexpected archive directory: {name}")
            continue
        if name not in files:
            raise ValueError(f"unexpected archive member: {name}")
        object_id, size = files[name]
        canonical = contents
        if name.endswith(".cmd"):  # Git exports these files with CRLF.
            canonical = contents.replace(b"\r\n", b"\n")
            if canonical.replace(b"\n", b"\r\n") != contents:
                raise ValueError(f"expected CRLF in archive member: {name}")
        if LOCAL_PATH.search(contents):
            raise ValueError(f"local user path in archive member: {name}")
        blob = f"blob {len(canonical)}\0".encode("ascii") + canonical
        if len(canonical) != size or hashlib.new(algorithm, blob).hexdigest() != object_id:
            raise ValueError(f"archive content differs from tree: {name}")
        contents_by_name[name] = contents

    if missing := (files.keys() | directories) - set(seen.values()):
        raise ValueError(f"missing archive members: {', '.join(sorted(missing))}")
    if offset == 0:
        raise ValueError("missing archive commit")
    return contents_by_name


def extract_payload(files: dict[str, bytes], root: Path) -> None:
    """Write validated files beneath a new directory in the private work tree."""
    root.mkdir()
    for name, contents in files.items():
        target = root.joinpath(*name.split("/"))
        target.parent.mkdir(parents=True, exist_ok=True)
        with target.open("xb") as stream:
            stream.write(contents)


def check_unknown_identity(header: Path) -> None:
    """Require the archive's Git provenance to stay unknown."""
    expected = ('#pragma once\n#define EXAMPLE_GIT_COMMIT "unknown"\n'
                '#define EXAMPLE_GIT_TREE "unknown"\n')
    if header.read_text(encoding="utf-8") != expected:
        raise ValueError(f"unexpected archive firmware identity in {header.name}")


INSTALLED_PROJECT = """\
cmake_minimum_required(VERSION 3.16)
project(RelocatedConsumer LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(DP8382x CONFIG REQUIRED PATHS "${PACKAGE_PREFIX}" NO_DEFAULT_PATH)
get_target_property(headers DP8382x::DP8382x INTERFACE_INCLUDE_DIRECTORIES)
get_target_property(library DP8382x::DP8382x IMPORTED_LOCATION_RELEASE)
get_filename_component(library_dir "${library}" DIRECTORY)
if(NOT headers STREQUAL "${PACKAGE_PREFIX}/include"
   OR NOT library_dir STREQUAL "${PACKAGE_PREFIX}/lib")
  message(FATAL_ERROR "Imported usage requirements left the relocated prefix")
endif()
add_executable(relocated_probe main.cpp)
target_link_libraries(relocated_probe PRIVATE DP8382x::DP8382x)
"""
INSTALLED_SOURCE = """\
#include <DP8382x/DP8382x.h>
#include <DP8382x/Version.h>
#include <string_view>

#ifdef _MSVC_LANG
static_assert(_MSVC_LANG >= 201703L, "C++17 must propagate");
#else
static_assert(__cplusplus >= 201703L, "C++17 must propagate");
#endif
static_assert(!std::string_view(DP8382x::VERSION_STRING).empty());

int main() {
    DP8382x::DP8382x phy;
    return phy.healthSnapshot().state == DP8382x::DriverState::UNINIT ? 0 : 1;
}
"""


def check_file_tree(root: Path, expected: dict[str, bytes], label: str) -> None:
    """Compare every regular file to its snapshot without following links or junctions."""
    actual = {}
    pending = [root]
    while pending:
        entry = pending.pop()
        info = entry.lstat()
        name = entry.relative_to(root).as_posix()
        if stat.S_ISLNK(info.st_mode) or getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT:
            raise ValueError(f"linked entry in {label} tree: {name}")
        if stat.S_ISDIR(info.st_mode):
            pending.extend(entry.iterdir())
        elif stat.S_ISREG(info.st_mode):
            actual[name] = entry
        else:
            raise ValueError(f"unexpected file type in {label} tree: {name}")
    if expected.keys() != actual.keys():
        raise ValueError(f"{label} files differ: missing={sorted(expected.keys() - actual.keys())}, "
                         f"unexpected={sorted(actual.keys() - expected.keys())}")
    for name, contents in expected.items():
        with actual[name].open("rb") as stream:
            if stream.read(len(contents) + 1) != contents:
                raise ValueError(f"{label} differs from the verified snapshot: {name}")


def check_installed_headers(source_include: Path, installed_include: Path) -> None:
    """Verify relative paths and bytes of the portable install, including nested headers."""
    expected = {
        header.relative_to(source_include).as_posix(): header.read_bytes()
        for header in source_include.rglob("*.h")
        if header.is_file() and "esp_idf" not in header.relative_to(source_include).parts[:-1]
    }
    check_file_tree(installed_include, expected, "relocated header")


def portable_consumers(root: Path, work: Path) -> None:
    """Report the selected tools, run the archived example and exercise its relocated install."""
    cmake = shutil.which("cmake")
    ninja = shutil.which("ninja")
    compiler = shutil.which("g++" if os.name == "nt" else "c++")
    if not all((cmake, ninja, compiler)):
        raise ValueError("portable verification requires CMake, Ninja and a C++ compiler")
    tool_dirs = [str(Path(compiler).parent)]
    env = {}
    if os.name == "nt":
        env = {key: os.environ[key] for key in ("SystemRoot", "SystemDrive", "ComSpec")
               if key in os.environ}
        tool_dirs += [str(Path(env["SystemRoot"]) / "System32"), env["SystemRoot"]]
    home = work / "home"
    home.mkdir()
    env.update(PATH=os.pathsep.join(tool_dirs), HOME=str(home), USERPROFILE=str(home),
               TEMP=str(home), TMP=str(home), TMPDIR=str(home))
    for label, executable in (("CMake", cmake), ("Ninja", ninja), ("C++ compiler", compiler)):
        output = run_command(f"{label} version", [executable, "--version"], work, env,
                             timeout=10, output_limit=16384, stderr_output=bytearray())
        first_line = output.decode("utf-8", errors="replace").strip().partition("\n")[0].strip()
        if not first_line:
            raise ValueError(f"{label} returned an empty version for {executable}")
        print(f"portable {label}: {executable} ({first_line})", flush=True)
    configure = [
        cmake, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", f"-DCMAKE_MAKE_PROGRAM={ninja}",
        f"-DCMAKE_CXX_COMPILER={compiler}", "-DCMAKE_FIND_USE_PACKAGE_REGISTRY=FALSE",
        "-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=FALSE", "-DCMAKE_DISABLE_FIND_PACKAGE_Git=TRUE",
        "-DCMAKE_DISABLE_FIND_PACKAGE_Python=TRUE", "-DCMAKE_DISABLE_FIND_PACKAGE_Python3=TRUE",
        "-DCMAKE_DISABLE_FIND_PACKAGE_PythonInterp=TRUE", "-DCMAKE_DISABLE_FIND_PACKAGE_Doxygen=TRUE",
    ]
    identity = work / "ExampleIdentity.h"
    run_command("missing-Git identity", [
        cmake, "-DCMAKE_DISABLE_FIND_PACKAGE_Git=TRUE", f"-DSOURCE_DIR={root}",
        f"-DOUTPUT_FILE={identity}", "-P", "examples/esp_idf/basic/main/BuildIdentity.cmake",
    ], root, env, timeout=30)
    check_unknown_identity(identity)
    print("archive firmware Git identity: unknown / unknown")

    example_build = work / "example-build"
    run_command("extracted consumer configure", configure + [
        "-S", str(root / "examples/portable/basic"), "-B", str(example_build),
        "-DDP8382X_BUILD_TESTS=OFF", "-DDP8382X_BUILD_PINNED_IDF_TESTS=OFF",
    ], work, env, timeout=90)
    run_command("extracted consumer build", [cmake, "--build", str(example_build), "--parallel", "4"],
                work, env, timeout=180)
    suffix = ".exe" if os.name == "nt" else ""
    run_command("extracted consumer run", [str(example_build / f"portable_phy_owner{suffix}")],
                work, env, timeout=15)
    print("extracted portable consumer: build and run PASS")
    prefix = work / "prefix"
    run_command("portable install", [
        cmake, "--install", str(example_build / "dp8382x"), "--prefix", str(prefix),
    ], work, env, timeout=30)
    relocated = prefix.rename(work / "relocated")
    if (relocated / "share/doc/DP8382x/LICENSE").read_bytes() != (root / "LICENSE").read_bytes():
        raise ValueError("relocated license differs from the exported license")
    check_installed_headers(root / "include", relocated / "include")

    project = work / "installed-consumer"
    project.mkdir()
    (project / "CMakeLists.txt").write_text(INSTALLED_PROJECT, encoding="utf-8")
    (project / "main.cpp").write_text(INSTALLED_SOURCE, encoding="utf-8")
    installed_build = work / "installed-build"
    run_command("relocated consumer configure", configure + [
        "-S", str(project), "-B", str(installed_build), f"-DPACKAGE_PREFIX={relocated.as_posix()}",
    ], work, env, timeout=90)
    run_command("relocated consumer build", [cmake, "--build", str(installed_build), "--parallel", "4"],
                work, env, timeout=90)
    run_command("relocated consumer run", [str(installed_build / f"relocated_probe{suffix}")],
                work, env, timeout=15)
    print("relocated find_package consumer: build and run PASS")


def copied_project(files: dict[str, bytes]) -> dict[str, bytes]:
    """Build the consumer from the reviewed copy list, independent of the library's CMake."""
    guide = files["docs/packaging.md"].decode("utf-8")
    blocks = re.findall(r"^<!-- dp8382x-copy -->\n```text\n(.*?)^```$", guide, re.M | re.S)
    if len(blocks) != 1:
        raise ValueError("expected one dp8382x-copy list in docs/packaging.md")
    listed = blocks[0].splitlines()
    expected = {"include/", "LICENSE"} | {
        name for name in files if name.startswith("src/") and name != "src/README.md"
    }
    if len(listed) != len(set(listed)) or set(listed) != expected:
        raise ValueError(f"documented copy list differs from package or has duplicates: "
                         f"missing={sorted(expected - set(listed))}, unexpected={sorted(set(listed) - expected)}")
    sources = []
    project = {}
    for name in listed:
        if name == "include/":
            for path, data in files.items():
                if path.startswith(name):
                    project[f"{COPY_COMPONENT}/{path}"] = data
            continue
        if name != "LICENSE" and not re.fullmatch(r"src/(?:esp_idf/)?[\w.-]+\.(?:cpp|h)", name):
            raise ValueError(f"unrecognized component input: {name}")
        if name.endswith(".cpp"):
            sources.append(name)
        project[f"{COPY_COMPONENT}/{name}"] = files[name]
    project[f"{COPY_COMPONENT}/CMakeLists.txt"] = (
        "idf_component_register(SRCS\n  " + "\n  ".join(sources) +
        "\n  INCLUDE_DIRS include REQUIRES esp_eth esp_timer freertos PRIV_REQUIRES esp_event)\n"
        "target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)\n"
    ).encode("utf-8")
    project["CMakeLists.txt"] = (
        'cmake_minimum_required(VERSION 3.16)\n'
        'set(ENV{IDF_COMPONENT_MANAGER} "0")\n'
        'include($ENV{IDF_PATH}/tools/cmake/project.cmake)\n'
        'idf_build_set_property(MINIMAL_BUILD ON)\n'
        f'project({COPY_PROJECT})\n'
    ).encode("ascii")
    project["main/CMakeLists.txt"] = b'idf_component_register(SRCS "main.cpp" REQUIRES dp8382x)\n'
    project["main/main.cpp"] = b"""\
#include <DP8382x/esp_idf/Phy.h>
static_assert(__cplusplus >= 201703L);
extern "C" void app_main() {
    // Keep references to both adapter translation units without running any board code.
    using DP8382x::EspIdf::Phy;
    auto volatile factory = &Phy::create;
    auto volatile reconcile = &Phy::reconcileSdkState;
    (void)factory;
    (void)reconcile;
}
"""
    return project


def check_sdk_project(description: dict, component_dir: Path, project_dir: Path, output: Path, sdk: Path,
                      target: str, project: str) -> None:
    """Match the SDK-generated project description to the intended project and component."""
    expected = {
        "idf_path": sdk, "project_path": project_dir,
        "build_dir": output, "config_file": output / "sdkconfig",
    }
    if not isinstance(description, dict) or description.get("target") != target:
        raise ValueError(f"configured SDK target differs from {target}")
    if description.get("project_name") != project:
        raise ValueError(f"configured SDK project_name differs from {project}")
    for key, path in expected.items():
        value = description.get(key)
        if not isinstance(value, str) or not Path(value).is_absolute() or Path(value).resolve() != path:
            raise ValueError(f"configured SDK {key} differs from {path}")
    paths = description.get("build_component_paths")
    if not isinstance(paths, list):
        raise ValueError("invalid SDK build_component_paths")
    # v6.1.1 project.cmake appends the test component list, even when it is empty.
    required = {component_dir, project_dir / "main"}
    components = set()
    for value in (paths[:-1] if paths[-1:] == [""] else paths):
        if not isinstance(value, str) or not Path(value).is_absolute():
            raise ValueError(f"invalid SDK build_component_paths entry: {value!r}")
        component = Path(value).resolve()
        if component not in required and not component.is_relative_to(sdk):
            raise ValueError(f"external component in SDK build_component_paths: {component}")
        components.add(component)
    if not required <= components:
        raise ValueError("SDK build_component_paths omits the component or application")


def check_sdk_target(config: list[str], target: str) -> None:
    """Check the generated settings separately from SDK project metadata."""
    targets = [line for line in config if line.startswith("CONFIG_IDF_TARGET=")]
    selected = [line for line in config if re.fullmatch(r"CONFIG_IDF_TARGET_ESP[0-9A-Z]+=y", line)]
    if targets != [f'CONFIG_IDF_TARGET="{target}"'] or selected != [f"CONFIG_IDF_TARGET_{target.upper()}=y"]:
        raise ValueError(f"sdkconfig target differs from {target}")


def check_sdk_config(config: list[str], target: str) -> None:
    """Require the basic example's board gate, console and chip revision settings."""
    check_sdk_target(config, target)
    if ("# CONFIG_DP8382X_BOARD_READY is not set" not in config
            or "CONFIG_DP8382X_BOARD_READY=y" in config):
        raise ValueError(f"extracted {target} example did not keep its board gate closed")
    if ("CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y" not in config
            or "CONFIG_ESP_CONSOLE_SECONDARY_NONE=y" not in config
            or any(line in config for line in (
                "CONFIG_ESP_CONSOLE_UART=y", "CONFIG_ESP_CONSOLE_UART_DEFAULT=y", "CONFIG_ESP_CONSOLE_UART_CUSTOM=y",
                "CONFIG_ESP_CONSOLE_USB_CDC=y", "CONFIG_ESP_CONSOLE_NONE=y",
                "CONFIG_ESP_CONSOLE_SECONDARY_USB_SERIAL_JTAG=y"))):
        raise ValueError(f"extracted {target} example requires USB Serial/JTAG as its only console")
    if target == "esp32p4" and ("CONFIG_ESP32P4_REV_MIN_300=y" not in config
                                or "CONFIG_ESP_REV_MIN_FULL=300" not in config):
        raise ValueError("extracted esp32p4 example must support revision 3.0")


def check_sdk_compile_units(database: list, files: dict[str, bytes], root: Path, output: Path, sdk: Path,
                            config: list[str]) -> int:
    """Require the exported library and example sources and reject foreign compilation inputs."""
    library = {root / name for name in files if name.startswith("src/") and name.endswith(".cpp")}
    example = {root / name for name in ("examples/esp_idf/basic/main/main.cpp", "examples/common/Dp8382xCli.cpp",
                                        "examples/esp_idf/common/Dp8382xConsolePump.cpp")}
    backends = {
        "CONFIG_ESP_CONSOLE_UART_DEFAULT=y": root / "examples/esp_idf/common/Dp8382xUartConsole.cpp",
        "CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y": root / "examples/esp_idf/common/Dp8382xUsbConsole.cpp",
    }
    selected = {path for setting, path in backends.items() if setting in config}
    if len(selected) != 1 or "CONFIG_ESP_CONSOLE_SECONDARY_NONE=y" not in config:
        raise ValueError("expected one primary SDK console and no secondary console")
    example.update(selected)
    compiled = sdk_compile_sources(database, files, root, output, sdk)
    if (compiled & set(backends.values())) - selected:
        raise ValueError("SDK compiled an unselected console backend")
    missing = (library | example) - compiled
    if not library or missing:
        raise ValueError(f"missing extracted component or example compile units: {sorted(missing)}")
    return len(library)


def sdk_compile_sources(database: list, files: dict[str, bytes], root: Path, output: Path, sdk: Path) -> set[Path]:
    """Resolve each entry relative to its actual build directory, including generated units."""
    if not isinstance(database, list):
        raise ValueError("invalid SDK compile database")
    compiled = set()
    for item in database:
        if not isinstance(item, dict):
            raise ValueError("invalid SDK compile entry")
        directory, filename = item.get("directory"), item.get("file")
        if not isinstance(directory, str) or not Path(directory).is_absolute() or not (
            Path(directory).resolve().is_relative_to(output)
        ):
            raise ValueError(f"invalid SDK compile directory: {directory!r}")
        if not isinstance(filename, str) or not filename:
            raise ValueError(f"invalid SDK compile source: {filename!r}")
        unit = (Path(directory) / filename).resolve()
        if unit.is_relative_to(sdk) or unit.is_relative_to(output):
            continue
        if not unit.is_relative_to(root) or unit.relative_to(root).as_posix() not in files:
            raise ValueError(f"SDK compile source outside the verified package, SDK and build: {unit}")
        compiled.add(unit)
    return compiled


def check_copy_compile_units(database: list, files: dict[str, bytes], root: Path, output: Path, sdk: Path) -> int:
    """Require the probe and all copied translation units, even if the linker drops unused code."""
    compiled = sdk_compile_sources(database, files, root, output, sdk)
    units = {root / name for name in files if name.startswith(f"{COPY_COMPONENT}/src/") and name.endswith(".cpp")}
    expected = units | {root / "main/main.cpp"}
    if not units or compiled != expected:
        raise ValueError(f"copied compile units differ: missing={sorted(expected - compiled)}, "
                         f"unexpected={sorted(compiled - expected)}")
    return len(units)


def windows_sdk_launcher(git_executable: str) -> tuple[Path, list[str], dict[str, str]]:
    """Run the exported side-by-side wrapper with its documented Windows inputs."""
    command = [os.environ["ComSpec"], "/d", "/v:off", "/c", r"scripts\idf.cmd"]
    # Keep SDK launcher inputs and the caller's process-local Git configuration.
    # CMake and compiler customization from the checkout must not reach this build.
    env = {key: value for key, value in os.environ.items()
           if key.upper() in {"SYSTEMROOT", "SYSTEMDRIVE", "WINDIR", "COMSPEC",
                              "PATHEXT", "USERPROFILE", "APPDATA", "LOCALAPPDATA",
                              "PROCESSOR_ARCHITECTURE", "PROCESSOR_ARCHITEW6432"}
           or key.upper().startswith("GIT_CONFIG_")}
    system_root = Path(os.environ["SystemRoot"])
    env["PATH"] = os.pathsep.join(map(str, (
        Path(git_executable).parent, Path(sys.executable).parent,
        system_root / "System32", system_root,
    )))
    return SDK_CHECKOUT, command, env


def posix_sdk_launcher() -> tuple[Path, list[str], dict[str, str]]:
    """Select idf.py and Python from a locally activated ESP-IDF installation."""
    for key in ("IDF_PATH", "IDF_PYTHON_ENV_PATH"):
        if not Path(os.environ.get(key, "")).is_absolute():
            raise ValueError(f"source the pinned SDK's export.sh first (missing absolute {key})")
    sdk = Path(os.environ["IDF_PATH"]).resolve(strict=True)
    python = Path(os.environ["IDF_PYTHON_ENV_PATH"]) / "bin/python"
    driver = sdk / "tools/idf.py"
    if not python.is_file() or not driver.is_file():
        raise ValueError("the activated SDK requires its virtual environment Python and tools/idf.py")
    env = {key: os.environ[key] for key in (
        "HOME", "PATH", "LANG", "LC_ALL", "IDF_PATH", "IDF_PYTHON_ENV_PATH",
        "IDF_TOOLS_PATH", "ESP_IDF_VERSION", "ESP_ROM_ELF_DIR", "OPENOCD_SCRIPTS",
    ) if key in os.environ}
    return sdk, [str(python), str(driver)], env


def windows_clangd_bin(archive: Path, work: Path, env: dict[str, str]) -> Path:
    """Unpack the pinned Win64 tool into the package check's private temporary tree."""
    with archive.open("rb") as stream:
        contents = stream.read(CLANGD_ARCHIVE_SIZE + 1)
    if len(contents) != CLANGD_ARCHIVE_SIZE or hashlib.sha256(contents).hexdigest() != CLANGD_ARCHIVE_SHA256:
        raise ValueError("esp-clangd archive differs from the pinned ESP-IDF Win64 download")
    # Give tar the exact bytes that passed the manifest check, outside the export.
    directory = work / "clangd-tool"
    directory.mkdir()
    snapshot = directory / "tool.tar.xz"
    snapshot.write_bytes(contents)
    tar = Path(os.environ["SystemRoot"]) / "System32/tar.exe"
    run_command("extract pinned esp-clangd", [str(tar), "-xf", str(snapshot)],
                directory, env, timeout=60, output_limit=65536)
    return directory / "esp-clangd/bin"


def check_sdk_images(output: Path, target: str, chip_id: int, project: str) -> tuple[int, str, str]:
    """Validate the unsigned target image and return BIN size, BIN SHA-256 and ELF SHA-256."""
    binary = output / f"{project}.bin"
    if not binary.is_file() or (size := binary.stat().st_size) == 0:
        raise ValueError(f"missing or empty {target} application image: {binary.name}")
    with (output / f"{project}.elf").open("rb") as elf:
        header = elf.read(52)
        # ELF32, little-endian, current version, ET_EXEC, EM_RISCV.
        if (len(header) != 52 or header[:7] != b"\x7fELF\x01\x01\x01"
                or header[16:20] != b"\x02\x00\xf3\x00"):
            raise ValueError("extracted application requires a 32-bit RISC-V executable ELF")
        elf_digest = hashlib.sha256(header)
        for block in iter(lambda: elf.read(65536), b""):
            elf_digest.update(block)

    with binary.open("rb") as image:
        # ESP-IDF v6.1.1 esp_app_format.h and esp_app_desc.h. The first segment
        # starts after the 24-byte image header and its 8-byte segment header.
        header = image.read(32)
        desc = image.read(256)
        first_length = int.from_bytes(header[28:32], "little")
        if (len(desc) != 256 or header[0] != 0xe9 or not 1 <= header[1] <= 16
                or int.from_bytes(header[12:14], "little") != chip_id or header[23] != 1
                or not len(desc) <= first_length <= size - len(header) - 32):
            raise ValueError(f"invalid {target} application image header or first segment")
        if (int.from_bytes(desc[:4], "little") != 0xabcd5432
                or desc[48:80].partition(b"\0")[0] != project.encode("ascii")):
            raise ValueError(f"image descriptor does not identify {project}")
        if desc[144:176] != elf_digest.digest():
            raise ValueError("application image and ELF SHA-256 differ")

        # ESP-IDF v6.1.1 esp_image_format.c starts the ROM checksum at 0xef.
        # Only segment payload contributes to XOR. Headers and alignment bytes
        # are covered by the SHA-256 trailer along with the payload and checksum.
        image_digest = hashlib.sha256(header + desc)
        checksum = reduce(xor, desc, 0xef)
        remaining = first_length - len(desc)
        for segment in range(header[1]):
            if segment:
                segment_header = image.read(8)
                if len(segment_header) != 8:
                    raise ValueError(f"truncated {target} segment header")
                image_digest.update(segment_header)
                remaining = int.from_bytes(segment_header[4:], "little")
            if remaining % 4 or remaining > size - image.tell() - 33:
                raise ValueError(f"invalid {target} segment length")
            while remaining:
                block = image.read(min(65536, remaining))
                if not block:
                    raise ValueError(f"truncated {target} segment payload")
                image_digest.update(block)
                checksum = reduce(xor, block, checksum)
                remaining -= len(block)

        # The checksum occupies the last byte of the next 16-byte boundary.
        padding_size = 16 - image.tell() % 16
        padding = image.read(padding_size)
        if len(padding) != padding_size:
            raise ValueError(f"truncated {target} image checksum")
        image_digest.update(padding)
        trailer = image.read(image_digest.digest_size + 1)
        if trailer != image_digest.digest():
            raise ValueError(f"invalid {target} application image SHA-256 trailer")
        if padding[-1] != checksum:
            raise ValueError(f"invalid {target} segment checksum")
        # The whole-file digest in the CI receipt also covers the verified trailer.
        image_digest.update(trailer)
    return size, image_digest.hexdigest(), elf_digest.hexdigest()


def sdk_consumer(root: Path, files: dict[str, bytes], clangd_archive: Path | None = None,
                 target: str | None = None) -> None:
    """Verify SDK provenance once, then build each requested target separately."""
    git_executable = shutil.which("git")
    if not git_executable:
        raise ValueError("the pinned SDK check requires Git")
    sdk, command, env = (windows_sdk_launcher(git_executable) if os.name == "nt"
                         else posix_sdk_launcher())
    # The side-by-side launcher clears inherited IDF_* settings during activation.
    # Supply the offline configure switch and ccache choice on the command line.
    env["GIT_CEILING_DIRECTORIES"] = str(root.parent)
    env["TEMP"] = env["TMP"] = str(root.parent)
    env["TMPDIR"] = str(root.parent)
    checkout_identity = git("rev-parse", "--show-toplevel", "HEAD", cwd=sdk,
                            executable=git_executable, env=env).decode("utf-8").splitlines()
    if len(checkout_identity) != 2 or Path(checkout_identity[0]).resolve() != sdk:
        raise ValueError(f"selected SDK directory is not the Git checkout root: {sdk}")
    revision = checkout_identity[1]
    if revision != SDK_REVISION:
        raise ValueError(f"configured SDK revision {revision} differs from {SDK_REVISION}")
    # HEAD alone does not identify the files the compiler will read. Include
    # tracked edits in initialized submodules and changes to their pinned commits.
    run_command("pinned SDK tracked sources", [
        git_executable, "--no-optional-locks", "-C", str(sdk), "diff", "--exit-code",
        "--name-status", "--ignore-submodules=untracked", "HEAD", "--",
    ], root, env, timeout=30)
    with ExitStack() as cleanup:
        if clangd_archive is not None:
            # The Windows launcher drops PATH entries under C:\esp, including
            # the usual short package build tree. Use the caller's temp area.
            temporary = cleanup.enter_context(tempfile.TemporaryDirectory(prefix="pkg-clangd-"))
            clangd = windows_clangd_bin(clangd_archive, Path(temporary).resolve(), env)
            env["PATH"] = str(clangd) + os.pathsep + env["PATH"]
        run_command("pinned ESP-IDF activation", command + ["--version"], root, env, timeout=45)
        copy_files = copied_project(files)
        for name in (SDK_CHIP_IDS if target is None else (target,)):
            sdk_build(root, files, sdk, command, env, name, SDK_CHIP_IDS[name], SDK_PROJECT)
            sdk_build(root, copy_files, sdk, command, env, name, SDK_CHIP_IDS[name], COPY_PROJECT)


def sdk_build(root: Path, files: dict[str, bytes], sdk: Path, command: list[str], env: dict[str, str],
              target: str, chip_id: int, project: str) -> None:
    """Link one project with the exported launcher and a private build directory."""
    copied = project == COPY_PROJECT
    if copied:
        project_dir = root.parent / f"copy-{target}"
        component = project_dir / COPY_COMPONENT
        extract_payload(files, project_dir)
        check_file_tree(project_dir, files, "copied project")
    else:
        project_dir = root / "examples/esp_idf/basic"
        component = root
    label = "copied" if copied else "extracted"
    output = root.parent / (f"build-{target}" if copied else target)
    output.mkdir()
    sdkconfig = output / "sdkconfig"
    options = [] if copied else ["-D", "DP8382X_OFFLINE_PACKAGE_CHECK=ON"]
    run_command(f"{label} {target} link", command + [
        "-C", project_dir.as_posix(), "-B", output.as_posix(), "--no-ccache",
        "-D", f"IDF_TARGET={target}", "-D", f"SDKCONFIG={sdkconfig.as_posix()}",
        *options, "build",
    ], root, env, timeout=600)
    description = json.loads((output / "project_description.json").read_text(encoding="utf-8"))
    check_sdk_project(description, component, project_dir, output, sdk, target, project)
    config = sdkconfig.read_text(encoding="utf-8").splitlines()
    database = json.loads((output / "compile_commands.json").read_text(encoding="utf-8"))
    if copied:
        check_file_tree(project_dir, files, "copied project")
        check_sdk_target(config, target)
        component_units = check_copy_compile_units(database, files, project_dir, output, sdk)
        evidence = "copy bytes verified, no board code, build exit 0"
    else:
        check_unknown_identity(output / "basic_identity/ExampleIdentity.h")
        check_sdk_config(config, target)
        component_units = check_sdk_compile_units(database, files, root, output, sdk, config)
        evidence = "USB Serial/JTAG only, CONFIG_DP8382X_BOARD_READY disabled, build exit 0, Git identity unknown / unknown"
    binary_size, binary_hash, elf_hash = check_sdk_images(output, target, chip_id, project)
    print(f"{label} project: {description['project_path']}")
    print(f"{label} component: {component}")
    print(f"{label} {target} link: PASS, SDK {SDK_REVISION}, {component_units} component units, "
          f"chip ID {chip_id}, {evidence}, {project}.bin {binary_size} bytes, "
          f"BIN SHA256 {binary_hash}, ELF SHA256 {elf_hash}", flush=True)


def main() -> int:
    """Return nonzero on any payload or archive error."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--consumers", action="store_true", help="build and run both portable consumers")
    parser.add_argument("--sdk", action="store_true", help="link the extracted basic example and copied component outside the checkout")
    parser.add_argument("--target", choices=SDK_CHIP_IDS, help="limit --sdk to one target")
    parser.add_argument("--windows-clangd-archive", type=Path, metavar="TAR.XZ",
                        help="use the pinned Win64 esp-clangd download for isolated SDK activation")
    parser.add_argument("--work-dir", type=Path, default=ROOT / "build",
                        help="existing parent for the private temporary tree (keep short for ESP-IDF)")
    args = parser.parse_args()
    if args.target is not None and not args.sdk:
        parser.error("--target requires --sdk")
    if args.windows_clangd_archive is not None and (not args.sdk or os.name != "nt"):
        parser.error("--windows-clangd-archive requires --sdk on Windows")
    try:
        revision = git("rev-parse", "--verify", "HEAD").decode("ascii").strip()
        data, digest, compressed = archive_snapshot(args.archive)
        files = read_payload(data, revision, expected_files(revision))
        print(f"package payload: {len(files)} files and exact parent directories match {revision}; "
              f"{compressed} compressed bytes, {len(data)} expanded bytes, SHA256 {digest}", flush=True)
        if args.consumers or args.sdk:
            parent = args.work_dir.resolve(strict=True)
            if args.sdk and parent.is_relative_to(ROOT):
                raise ValueError("--sdk requires --work-dir outside the checkout")
            with tempfile.TemporaryDirectory(prefix="pkg-", dir=parent) as temp:
                work = Path(temp).resolve(strict=True)
                root = work / "renamed-source"
                extract_payload(files, root)
                run_command("exported version check", [
                    sys.executable, "-BI", "scripts/generate_version.py", "check",
                ], root, timeout=30)
                if args.consumers:
                    portable_consumers(root, work)
                if args.sdk:
                    sdk_consumer(root, files, args.windows_clangd_archive, args.target)
    except (OSError, ValueError, tarfile.TarError, subprocess.SubprocessError) as error:
        parser.exit(1, f"package check failed: {error}\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
