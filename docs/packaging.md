# Packaging and consumption

## Portable CMake

The portable library requires CMake 3.16 or newer and a compiler with C++17
support. Link `DP8382x::DP8382x` from `add_subdirectory` or from an installed
package. The target supplies the public include directory and C++17 requirement.
Tests are off by default. Configuration and linking need only CMake, the build
tool and compiler.

```sh
cmake -S . -B build/package -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/package
cmake --install build/package --prefix build/package-prefix
```

Configure a separate application with
`-DCMAKE_PREFIX_PATH=<absolute-install-prefix>`. Replace the placeholder with
the directory passed to `cmake --install --prefix`. A downstream application
can consume that prefix after relocation.

```cmake
find_package(DP8382x CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE DP8382x::DP8382x)
```

The prefix contains portable headers in `include/DP8382x`, the static library
in `lib`, CMake config, version and target files in `lib/cmake/DP8382x`, and the
MIT license in `share/doc/DP8382x`. Use a matching compiler ABI and architecture.
If the consumer requests a version, the config requires an exact match.

## Native ESP-IDF component

Use the source tree as an ESP-IDF component. The component manifest specifies
`idf: "==6.1.1"` and targets `esp32p4` and `esp32s31` (RMII). Build evidence uses v6.1.1 at
`051e4c4eb20346e043cdd47bc388fde75ff8af63`. The
[basic project](../examples/esp_idf/basic/CMakeLists.txt) puts the library root in
`EXTRA_COMPONENT_DIRS` before including the SDK project file. Its
[main component](../examples/esp_idf/basic/main/CMakeLists.txt) lists the
library directory's basename in `REQUIRES` and builds against the native
public headers. The library component builds the portable and native sources
with `esp_eth`, `esp_timer`, FreeRTOS and private `esp_event` dependencies.

```powershell
scripts\idf.cmd -C examples/esp_idf/basic -B C:\esp\build\dp8382x-package -D IDF_TARGET=esp32p4 -D SDKCONFIG=C:/esp/build/dp8382x-package/sdkconfig build
```

Start with an empty build directory. Use `IDF_TARGET=esp32s31` and a separate
output directory and `SDKCONFIG` for S31. The basic example keeps the board
disabled with the shipped defaults. An application supplies the MAC, board
wiring, clock and PHY declaration. See [software admission](variants.md#software-admission)
for exact profiles and the [ESP-IDF guide](esp-idf.md) for board requirements
and adapter limits.

## Copying the native component

SensorCore copies reviewed sources and supplies its own `esp_netif` and
lifecycle code. Without `idf_component.yml`, the component manager cannot
enforce the SDK or target. Pin **ESP-IDF v6.1.1** at
`051e4c4eb20346e043cdd47bc388fde75ff8af63` and select `esp32p4` or
`esp32s31` (RMII). Keep the driver revision separate from the SDK pin.
Use the full driver commit from the handoff after its CI passes. Record it
with the copy and repeat the check on each update.

From that commit's verified Git archive, copy the following paths unchanged
into an empty `components/dp8382x/`. Preserve relative paths, the entire
`include/` tree (including `Version.h` and the native headers) and the MIT
license. The three headers under `src/` are private build inputs.

<!-- dp8382x-copy -->
```text
include/
LICENSE
src/DP83822ClockOutput.cpp
src/DP83822Fiber.cpp
src/DP83822InterfaceMode.cpp
src/DP83822Sfd.cpp
src/DP8382x.cpp
src/DP8382xAnalog.cpp
src/DP8382xCable.cpp
src/DP8382xConfiguration.cpp
src/DP8382xDiagnostics.cpp
src/DP8382xEee.cpp
src/DP8382xElectrical.cpp
src/DP8382xEvidence.h
src/DP8382xHealth.h
src/DP8382xInterface.cpp
src/DP8382xInterrupts.cpp
src/DP8382xLink.cpp
src/DP8382xPins.cpp
src/DP8382xPower.cpp
src/DP8382xQuality.cpp
src/DP8382xWake.cpp
src/PartTable.h
src/esp_idf/Phy.cpp
src/esp_idf/PhyControl.cpp
```

Add your own component `CMakeLists.txt`. Set `driver_sources` to the 20
`.cpp` paths above. Require C++17 and expose `include`, `esp_eth`,
`esp_timer` and `freertos`. Keep `esp_event` private.

```cmake
idf_component_register(SRCS ${driver_sources}
  INCLUDE_DIRS include REQUIRES esp_eth esp_timer freertos PRIV_REQUIRES esp_event)
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
```

The application depends on `dp8382x` and the SDK services it calls directly.
Include `<DP8382x/esp_idf/Phy.h>` and follow the
[application sequence](esp-idf.md#consumer-checklist). No example, CLI,
top-level build script or manifest is needed in the component.

## Source archive and version

From a project checkout, create and check the archive for the current commit.
Create the `build` directory first if needed. The checker uses Python 3.10 or
newer. The portable check also needs CMake, Ninja and a C++ compiler (`g++`
on Windows or `c++` on POSIX).

```sh
git archive --format=tar.gz -o build/DP8382x.tar.gz HEAD
python tools/check_package.py build/DP8382x.tar.gz
python tools/check_package.py build/DP8382x.tar.gz --consumers --work-dir build
```

The checker verifies the exact exported paths, Git blob contents and commit
against HEAD. For the package tree and SDK identity queries, it reads Git's
stdout and forwards warnings and trace output to stderr. It validates one gzip
stream with limits of 8 MiB each for compressed and expanded data and 512
file/directory members. Before extraction
it checks that the archive owner can read each file and list and traverse each
directory using the permissions in the tar headers. The consumer mode
writes the validated snapshot into a new temporary directory under the given
existing parent. It builds and runs the tests-OFF portable example from a
renamed source root, installs and moves its library, and builds and runs a
separate C++17 `find_package` consumer using the relocated prefix. The checker
compares every installed include file by relative path and contents against the
portable headers in the archive. An SDK-only header or a link back to the
source tree fails the install check. The checker also verifies the exported
version and the firmware identity script with Git disabled. The
receipt lists the CMake, Ninja and C++ compiler paths and their reported versions.
Each version query runs in the consumer environment with a 10-second deadline
and a 16 KiB cap per stream. Build and execution commands have time limits
and a combined output cap of 2 MiB per command.
The standalone `tools/package_process.py` command caps stdout and stderr
separately. On an unexpected exit it reports the exit code and the last
4 KiB from each stream, so CTest's assertion output accompanies its error summary.
The checker stops the Windows job or the POSIX process group on exit. On POSIX
the build tools and their children must stay in the group started by the checker.

From the development checkout, `python -B test/check_ci_python.py` runs the
Python discovery checks. It inventories the unittest methods declared in
`test/test_*.py` before discovery. Each method must pass or produce its
documented fixture or platform skip. This covers archive and child-process
tests, wire-protocol decoding and runner artifact verdicts. If discovery omits
a suite or an individual method, the checker names the missing tests and exits
with an error.

On Windows, link the archive's board-disabled `dp8382x_basic` and the
independent `dp8382x_copy` project for ESP32-P4 and ESP32-S31 using the same
checker and the pinned side-by-side SDK. Choose an existing short work
parent outside the checkout.

```powershell
python tools/check_package.py build/DP8382x.tar.gz --sdk --work-dir C:\esp\build\dp-ac
```

If activation reports that esp-clangd has no installed versions, the checker
can use the pinned Win64 download from the SDK cache. It verifies the size and
SHA-256 before extracting a private copy in the caller's temporary directory.
Use a temporary directory outside `C:\esp` for the tool because the launcher
removes that prefix from its process `PATH`. Choose a directory where the shell
can execute the extracted tool. For a checkout outside `C:\esp`, run the
following in a new PowerShell session. All builds still use the short work
directory under `C:\esp`.

```powershell
$clangd = 'C:\esp\v6.1.1\tools\dist\clangd-esp-21.1.3_20260408-x86_64-w64-mingw32.tar.xz'
$pkgTemp = (New-Item -ItemType Directory -Force build/package-tool-temp).FullName
$env:TMPDIR = $pkgTemp
$env:TEMP = $pkgTemp
$env:TMP = $pkgTemp
python tools/check_package.py build/DP8382x.tar.gz --sdk --windows-clangd-archive $clangd --work-dir C:\esp\build\dp-ac
```

On Linux, set `IDF_PATH` to the absolute path of the installed ESP-IDF v6.1.1
checkout, activate it in the build shell and use an external work directory.

```sh
. "$IDF_PATH/export.sh"
python tools/check_package.py build/DP8382x.tar.gz --sdk --work-dir /tmp
```

By default `--sdk` builds both targets. Supply `--target esp32p4` or
`--target esp32s31` to check just one, as each hosted firmware job does.
The targets have separate, newly created build directories and each writes its
own `sdkconfig` there. Windows invokes the exported `scripts\idf.cmd`. Linux invokes the selected
checkout's `tools/idf.py` with its activated virtual environment's Python.
Before running either launcher, the checker verifies the checkout root and
full SDK commit. The tracked SDK files must match that commit, including the
revisions and tracked files of initialized submodules. Untracked files are
outside this comparison. Both projects disable the component manager.

The checker reads the [copy list](#copying-the-native-component) from
the verified archive. It checks every path under `src/` except the
implementation note `src/README.md`, including private headers that the
linker cannot check. It creates a separate project for each target with
only that component, its own CMake files and a small `app_main` that
references `Phy::create` and `Phy::reconcileSdkState` without executing
board operations. Before and after the build it compares all paths and
bytes against the verified inputs and generated project files. Each
compilation database entry must resolve to a file in that copy, the pinned
SDK or the private build directory. The extracted library, the development
checkout and other projects are outside the copy. Require the probe and all
20 component translation units. Run the independent negative tests with
`python -B -m unittest discover -s test -p test_package_payload.py -k CopiedComponentTests -v`.
They exercise a missing private header, changed bytes, a compile path into
another checkout and drift between this list and the working source tree.

The checker verifies the SDK checkout, target, extracted project name and path,
configuration file and build directory in the generated project description.
It checks the target in each `sdkconfig` independently. For the basic example,
it also checks USB Serial/JTAG
as the only console, the closed board gate and P4 minimum revision 3.0. The component
list must include the extracted library and basic application's main component.
Every other component must come from the pinned SDK. The compilation database
must include every library source, the example's main, CLI and shared pump,
and only the selected USB Serial/JTAG backend.
Each entry must compile an archived source, an SDK source or a generated build
source from a working directory inside the temporary build. The checker prints
the project and component paths before removing that tree.
For each default unsigned build, it checks the image header including chip ID
(P4 18, S31 32), the application's descriptor, the declared segment lengths
and the ROM checksum over their payloads. It verifies the SHA-256 trailer over
the image through the checksum byte. The descriptor must contain the SHA-256 of the
linked 32-bit RISC-V executable. Each receipt records the build exit code,
application binary size and whole-file SHA-256 digests for both the BIN and ELF.
The basic receipt also records the closed board gate and unknown firmware
Git identity. The copied project has no board setup. The BIN digest includes
the verified trailer. Activation, build or image verification failure exits nonzero.

The archive has the portable and SDK sources and headers, example projects,
committed version output, build metadata and MIT license at the corresponding
checkout paths. Export rules exclude vendor PDFs and ZIPs, derived text and
source audits, hosted workflows, and development tests and tools. Use the
[development repository](https://github.com/janhavelka/DP8382x) for those files.
See the [third-party notices](reference/THIRD_PARTY_NOTICES.md) for vendor terms.

Maintainers change the release version in `library.json`, run
`python scripts/generate_version.py sync`, and verify it with `check`. Commit
the changed version fields in `Version.h`, `CMakeLists.txt` and
`idf_component.yml` together. The release version describes the library.
Firmware source SHA, dirty state, SDK and build identity are separate. A source
archive without its own Git metadata reports its source SHA and tree state as
`unknown`.
