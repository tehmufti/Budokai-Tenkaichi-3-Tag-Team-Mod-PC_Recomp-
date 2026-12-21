"""Build the optional x64 reactions module from MuJoCo 3.3.7 development files."""
import argparse
from importlib.metadata import distribution
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
WINDOWS = os.name == "nt"
PLATFORM = "windows" if WINDOWS else "linux"
LIBRARY = "mujoco.dll" if WINDOWS else "libmujoco.so.3.3.7"
MODULE = "ImpactPhysics.dll" if WINDOWS else "libImpactPhysics.so"


def build(package, library, target):
    include = package / "include"
    header = (include / "mujoco/mujoco.h").read_text(encoding="utf-8")
    if not re.search(r"#define\s+mjVERSION_HEADER\s+337\b", header):
        raise SystemExit("Active ragdolls require MuJoCo 3.3.7 headers.")
    if library.name != LIBRARY or not library.is_file():
        raise SystemExit(f"Missing the matching runtime library at {library}")
    source = ROOT / "game/physics.cpp"
    with tempfile.TemporaryDirectory(prefix="active-ragdolls-") as tmp:
        cwd = Path(tmp)
        if WINDOWS:
            exports = subprocess.check_output(["dumpbin", "/nologo", "/exports", library],
                                              cwd=cwd, text=True, errors="replace")
            names = re.findall(r"^\s+\d+\s+[\da-fA-F]+\s+[\da-fA-F]{8}\s+(\w+)", exports, re.M)
            if "mj_step" not in names:
                raise SystemExit("No MuJoCo API found in the DLL.")
            (cwd / "mujoco.def").write_text("LIBRARY mujoco.dll\nEXPORTS\n" +
                                             "\n".join(names) + "\n", encoding="ascii")
            subprocess.run(["lib", "/nologo", "/def:mujoco.def", "/machine:x64",
                            "/out:mujoco.lib"], cwd=cwd, check=True)
            command = ["cl", "/std:c++20", "/EHsc", "/nologo", "/O2", "/fp:precise",
                       "/MT", "/utf-8", "/W3", "/DNOMINMAX", f"/I{include}", "/LD",
                       source, "/Fe:" + MODULE, "/link", "/INCREMENTAL:NO", "mujoco.lib"]
        else:
            command = ["g++", "-std=c++20", "-fvisibility=hidden", "-fvisibility-inlines-hidden",
                       "-ffp-contract=off", "-O2", f"-I{include}", "-fPIC", "-shared", source,
                       "-o", MODULE, library, "-Wl,-rpath,$ORIGIN", "-static-libstdc++",
                       "-static-libgcc", "-Wl,-z,defs"]
        subprocess.run(command, cwd=cwd, check=True)
        target.mkdir(parents=True, exist_ok=True)
        if library != (target / LIBRARY).resolve():
            shutil.copy2(library, target / LIBRARY)
        shutil.copy2(cwd / MODULE, target / MODULE)


if __name__ == "__main__":
    if not (WINDOWS or sys.platform.startswith("linux")):
        raise SystemExit("Build on Windows or Linux.")
    opt = argparse.ArgumentParser(description=__doc__)
    opt.add_argument("--mujoco", type=Path, help="Directory containing include/mujoco and the runtime library")
    opt.add_argument("--library", type=Path, help="Use a separate path to the runtime library")
    opt.add_argument("--output", type=Path, default=ROOT / PLATFORM)
    args = opt.parse_args()
    package = args.mujoco or Path(distribution("mujoco").locate_file("mujoco"))
    build(package.resolve(), (args.library or package / LIBRARY).resolve(), args.output.resolve())
