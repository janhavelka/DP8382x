# Release version generation

`library.json` is the sole release-version source. The tool updates the committed
`include/DP8382x/Version.h`, the root CMake project version and the top-level
ESP-IDF component version. Ordinary consumers use those committed values.
For an intended release-version change, edit `library.json` and run the
commands below from the repository root. Commit the metadata and generated
outputs together.
See the [packaging guide](../docs/packaging.md) for supported build paths.

```sh
python scripts/generate_version.py sync
python scripts/generate_version.py check
```

`sync` validates the inputs and writes all changed outputs to temporary files
in their destination directories before replacing the first file. A preparation
failure preserves the previous outputs. Each replacement is atomic. If a later
replacement fails, fix the reported I/O error, rerun `sync` and verify all three
outputs with `check`. Repeating `sync` on current outputs preserves bytes and
modification times.
`check` only reads and returns nonzero for stale, missing or invalid output.
Both return nonzero on input or I/O errors. Generate the version fields through
`sync`. The maintained component manifest uses unindented, simple top-level
keys and a single-line version. Nested dependency versions and trailing
comments are preserved.

The JSON root must contain exactly `name`, `version`, `description`, `license`,
`repository` and `authors`. The first five are nonblank strings; `authors` must
equal the owner entries in the script (THYMOS Solution s.r.o. and maintainer
Jan Havelka, both `info@thymos.cz`). `name` is `DP8382x`; duplicate keys,
unknown/missing keys, malformed UTF-8/JSON and wrong types fail. Version syntax
is `MAJOR.MINOR.PATCH`: each ASCII decimal component is 0 through 65535 and has
no leading zero except `0`. Prerelease/build suffixes and `v` prefixes are not
accepted. Output is UTF-8 with LF line endings. Increment the version as part
of a release-version change.

Run `python -B -m unittest discover -s test -p test_version_tool.py -v` from
the repository root to exercise the generator in temporary project copies.
The CLI test checks the exit code and diagnostic for a missing header and an
invalid version. Each invocation has 20 seconds and 4 KiB per output stream.

The ESP-IDF examples refresh their own build-directory source identity at build
time. A source tree without its own Git metadata reports the commit and tree
state as `unknown`. The release version remains available through `Version.h`.

## ESP-IDF builds

`scripts\idf.cmd` (which runs `scripts/idf.ps1`) runs `idf.py` with the pinned
ESP-IDF tag v6.1.1 (commit `051e4c4e`). It uses the side-by-side installation in
`C:\esp\v6.1.1` through `C:\esp\idf.ps1`, which works in a child process and
changes no user or machine setting, so PlatformIO's own ESP-IDF 5.5 in `C:\pio`
stays untouched. The script refuses to run if the checkout is not at the pinned
commit. All arguments go to `idf.py`. Use the
[example commands](../examples/esp_idf/README.md) to build the basic
or owner application for ESP32-P4 or ESP32-S31. Give each application and
target its own short build path and SDK configuration file.

Follow the [RMII fixture commands](../test/esp_idf/adapter_link/README.md)
for ESP32-P4 and ESP32-S31 with the board guard closed. Give each target and
part its own short build path and `SDKCONFIG`. Git identity refreshes on every
build. Both [hosted firmware jobs](../test/README.md#hosted-ci) check manifest
admission and retain target-specific BIN/ELF artifacts. Each job links both
examples and the DP83826E, DP83826I, DP83825I, DP83822I and DP83822IF fixtures.
Each also checks the basic example and an independent
[copied component](../docs/packaging.md#copying-the-native-component)
from the Git archive on its own target.
The component's `idf_component.yml` pins ESP-IDF
6.1.1 and lists both targets. Its component release version comes from `library.json`
through the generator above. Ordinary portable consumers do not load the
component or these SDK tools.

The native ordinary Ethernet application is
[`examples/esp_idf/basic`](../examples/esp_idf/basic/README.md). Build its
default-closed image with the command in that guide. Its board gate stays off
until the PHY supply and final board wiring are physically qualified; this
stage does not flash it.

The `.cmd` launcher works from `cmd`, PowerShell and Git Bash and applies
`-ExecutionPolicy Bypass` to its own PowerShell process only.

If the installation is missing, run `C:\esp\install-idf.ps1 6.1.1`. Never install
ESP-IDF globally or set `IDF_PATH`/`IDF_TOOLS_PATH` in Windows settings.

### Windows activation with an unreadable esp-clangd installation

If `scripts\idf.cmd --version` reports that esp-clangd has no installed
versions, check whether the v6.1.1 download cache contains the pinned Win64
archive. ESP-IDF accepts that version of clangd on the process `PATH`.
From the repository root in a fresh PowerShell session, verify the archive
against the SHA-256 in the pinned SDK's `tools/tools.json` before extracting it.

```powershell
$archive = 'C:\esp\v6.1.1\tools\dist\clangd-esp-21.1.3_20260408-x86_64-w64-mingw32.tar.xz'
$expected = '1a91c04bb570e0740eede529b20c98c2dd0be6750eb7d91a7226e19f3d88d490'
if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256 -ErrorAction Stop).Hash -ne $expected) {
    throw 'Cached esp-clangd differs from the ESP-IDF v6.1.1 tool manifest'
}
$toolsDir = New-Item -ItemType Directory -Path "build/clangd-$(New-Guid)" -ErrorAction Stop
tar.exe -xf $archive -C $toolsDir.FullName
if ($LASTEXITCODE -ne 0) { throw 'Could not extract esp-clangd' }
$env:PATH = (Join-Path $toolsDir.FullName 'esp-clangd/bin') + ';' + $env:PATH
.\scripts\idf.cmd --version
```

After the launcher reports `ESP-IDF v6.1.1`, run the usual checkout build in
that session. Closing the shell restores the original environment. The
extracted-package checker constructs its own Windows `PATH`. Pass the same
verified archive with `--windows-clangd-archive` when running its SDK check.
See the [package verification commands](../docs/packaging.md).
