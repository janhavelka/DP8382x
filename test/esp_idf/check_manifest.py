"""Verify component target admission in a clean fixture copy using the real SDK."""
import argparse
import os
from pathlib import Path
import shutil
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from package_process import run_command


def check(target: str, work: Path) -> None:
    """Use one source copy and separate empty build trees for the two configurations."""
    component = work / "DP8382x"
    component.mkdir(parents=True)
    for name in ("library.json", "idf_component.yml", "CMakeLists.txt"):
        shutil.copyfile(ROOT / name, component / name)
    for name in ("include", "src"):
        shutil.copytree(ROOT / name, component / name)
    fixture = Path("test/esp_idf/adapter_link")
    project = component / fixture
    project.mkdir(parents=True)
    board = Path("examples/esp_idf/basic/main/BoardConfig.h")
    (component / board).parent.mkdir(parents=True)
    shutil.copyfile(ROOT / board, component / board)
    for name in ("CMakeLists.txt", "sdkconfig.defaults", f"sdkconfig.defaults.{target}"):
        shutil.copyfile(ROOT / fixture / name, project / name)
    shutil.copytree(ROOT / fixture / "main", project / "main")

    manifest = component / "idf_component.yml"
    env = dict(os.environ, IDF_COMPONENT_MANAGER="1")
    launcher = str(ROOT / "scripts/idf.cmd") if os.name == "nt" else "idf.py"
    for case in ("allowed", "removed"):
        out = work / case
        out.mkdir()
        if case == "removed":
            source = manifest.read_text(encoding="utf-8")
            entry = f"  - {target}\n"
            if source.count(entry) != 1:
                raise ValueError(f"expected one manifest entry for {target}")
            manifest.write_text(source.replace(entry, ""), encoding="utf-8")
        for name in ("sdkconfig", "dependencies.lock", "managed_components"):
            if (project / name).exists():
                raise ValueError(f"unexpected fixture input: {name}")
        command = [launcher, "-C", str(project), "-B", str(out), "-D", f"IDF_TARGET={target}",
                   "-D", f"SDKCONFIG={out.as_posix()}/sdkconfig", "reconfigure"]
        log = run_command(f"{target} {case}", command, ROOT, env, timeout=300,
                          expected_exit=0 if case == "allowed" else 2)
        (out / "configure.log").write_bytes(log)
        if case == "allowed":
            lock = (out / "dependencies.lock").read_text(encoding="utf-8")
            if f"target: {target}" not in lock.splitlines():
                raise ValueError(f"component manager did not resolve {target}")
        else:
            message = " ".join(log.decode(errors="replace").split())
            expected = f'is not compatible with target "{target}"'
            if 'Component "DP8382x" defined in manifest file' not in message or expected not in message:
                raise ValueError(f"missing component manager rejection: {message[-2048:]}")
        print(f"{target} manifest {case}: PASS")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", choices=("esp32p4", "esp32s31"))
    parser.add_argument("work", type=Path, help="fresh short work directory")
    args = parser.parse_args()
    check(args.target, args.work.resolve())
