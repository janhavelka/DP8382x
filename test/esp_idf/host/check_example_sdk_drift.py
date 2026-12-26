"""Exercise the SDK host assertion guard and example header dependency checks."""
import json
import os
from pathlib import Path
import shutil
import sys
import tempfile

from verify_sdk import command_text, run_command


def main():
    command = sys.argv[1:]
    sdk_index = command.index("--sdk") + 1
    sdk = Path(command[sdk_index]).resolve()
    manifest = Path(command[command.index("--manifest") + 1])
    files = json.loads(manifest.read_text(encoding="utf-8"))["files"]
    driver_files = json.loads(manifest.with_name("sdk-files.json").read_text(encoding="utf-8"))["files"]
    header = "components/esp_driver_gpio/include/driver/gpio.h"
    if header not in files or header in driver_files:
        raise SystemExit(f"Expected an example-only SDK dependency: {header}")

    # Preprocess a fake backend input separately from the example. Both need
    # their lifetime checks even when the SDK host tools use Release flags.
    disabled = command + ["--supervised", "--option=-DNDEBUG"]
    disabled[disabled.index("--source") + 1] = str(Path(__file__).with_name("Fakes.cpp"))
    messages = run_command("disabled SDK host assertions", disabled, Path.cwd(),
                           timeout=10, output_limit=65536, expected_exit=1, stderr_only=True)
    if b"The SDK host fixtures require active assertions" not in messages:
        raise SystemExit(f"Missing SDK host assertion diagnostic: {messages!r}")

    # Exercise board policy with the actual application preprocessor inputs.
    # Neither a closed board gate nor conflicting enabled symbols may let
    # UART logging or a second console through.
    for flags in (("-UCONFIG_ESP_CONSOLE_USB_SERIAL_JTAG", "-DCONFIG_ESP_CONSOLE_UART_DEFAULT=1"),
                  ("-UCONFIG_ESP_CONSOLE_SECONDARY_NONE",),
                  ("-DCONFIG_ESP_CONSOLE_UART=1",),
                  ("-DCONFIG_ESP_CONSOLE_SECONDARY_USB_SERIAL_JTAG=1",)):
        invalid = command + ["--supervised", *(f"--option={flag}" for flag in flags)]
        messages = run_command("invalid board console", invalid, Path.cwd(),
                               timeout=10, output_limit=65536, expected_exit=1, stderr_only=True)
        if b"Board profiles require primary USB Serial/JTAG and no secondary console" not in messages:
            raise SystemExit(f"Missing board console diagnostic for {flags}: {messages!r}")

    # Git reads the original commit and blobs. The compiler and working-file
    # hasher see only independent copies of the selected SDK inputs.
    git_dir = command_text("SDK Git directory", ["git", "-C", str(sdk), "rev-parse",
                                                 "--absolute-git-dir"]).strip()
    with tempfile.TemporaryDirectory(prefix="example sdk-", dir=Path.cwd()) as temporary:
        checkout = Path(temporary)
        env = dict(os.environ, GIT_DIR=git_dir, GIT_WORK_TREE=str(checkout))
        for name in files:
            target = checkout / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(sdk / name, target)
        command[sdk_index] = checkout.as_posix()
        for index, argument in enumerate(command[:-1]):
            if argument == "--include":
                include = Path(command[index + 1]).resolve()
                if include.is_relative_to(sdk):
                    command[index + 1] = (checkout / include.relative_to(sdk)).as_posix()

        # The outer runner owns the verifier and all compiler/Git descendants.
        command.append("--supervised")
        clean = run_command("clean SDK scan", command, Path.cwd(), env,
                            timeout=10, output_limit=65536)
        print(clean.decode("utf-8", errors="replace").strip())
        # A compiler flag can select SDK headers outside the target's -I list.
        # This pinned header has no dependencies of its own.
        extra = "components/bootloader_support/include/bootloader_clock.h"
        extra_header = checkout / extra
        extra_header.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(sdk / extra, extra_header)
        system_scan = command + ["--option=-isystem", f"--option={extra_header.parent.relative_to(Path.cwd())}",
                                 "--option=-include", f"--option={extra_header.name}"]
        messages = run_command("unlisted SDK header", system_scan, Path.cwd(), env,
                               timeout=10, output_limit=65536, expected_exit=1, stderr_only=True)
        if f"unrecorded={[extra]}, unused=[]".encode() not in messages:
            raise SystemExit(f"Unexpected system header verdict: {messages!r}")

        with (checkout / header).open("ab") as changed:
            changed.write(b"\n/* Example-only SDK drift fixture. */\n")
        messages = run_command("modified SDK header", command, Path.cwd(), env,
                               timeout=10, output_limit=65536, expected_exit=1, stderr_only=True)
        if not messages.startswith(f"SDK working file differs from pin: {header} (".encode()):
            raise SystemExit(f"Unexpected header drift verdict: {messages!r}")
        print(messages.decode("utf-8", errors="replace").strip())


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as error:
        sys.exit(str(error))
