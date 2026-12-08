"""Builds the C++ audio engine (Audio/*.cpp) into Backend/music_engine*.pyd (or .so).

Run it with:  pixi run -e shared build-audio
It is a script instead of a long command line so that folder names with spaces work.
"""
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build" / "audio"
OUT = ROOT / "Backend"


def run(cmd):
    print(">", " ".join(f'"{c}"' if " " in c else c for c in cmd), flush=True)
    subprocess.run(cmd, check=True)


def main():
    prefix = os.environ.get("CONDA_PREFIX") or sys.prefix        # the Pixi environment
    run(["cmake", "-S", str(ROOT / "Audio"), "-B", str(BUILD), "-G", "Ninja",
         "-DCMAKE_BUILD_TYPE=Release",
         f"-DPython_ROOT_DIR={prefix}",
         f"-DPython_EXECUTABLE={sys.executable}",
         f"-DCMAKE_LIBRARY_OUTPUT_DIRECTORY={OUT}",
         f"-DCMAKE_LIBRARY_OUTPUT_DIRECTORY_RELEASE={OUT}",
         f"-DCMAKE_RUNTIME_OUTPUT_DIRECTORY={OUT}",           # Windows puts .pyd files here
         f"-DCMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE={OUT}"])
    run(["cmake", "--build", str(BUILD)])
    built = sorted(p.name for p in OUT.glob("music_engine*") if p.suffix in (".pyd", ".so"))
    if not built:
        sys.exit("Build finished but no music_engine file appeared in Backend/")
    print("Built:", ", ".join(built))


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        sys.exit(f"Build failed (exit code {error.returncode})")
