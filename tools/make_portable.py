"""Builds a portable copy of Havnodea that runs from a flash drive (or any folder) on Windows.

Run it on the Windows machine where the app already works, after these one-time steps:
    pixi install
    pixi run -e shared build-audio        (builds the C++ engine into Backend/)
    pixi run -e shared prepare-homr       (downloads homr's models, needs internet)

Then:
    pixi run -e shared python tools/make_portable.py  E:\\          (or any folder)

It creates <folder>\\Havnodea\\ containing:
    Havnodea.bat   double-click this to start the app
    Havnodea-no-remote.bat   the same, without searching for the Bluetooth remote
    app\\           the project files
    env\\           a full copy of the Python environment (nothing is installed on the PC you plug into)
    MusicData\\     the library, saved on the drive so pieces added on one PC are there on the next

Needs about 3 GB free and a USB 3 drive (a USB 2 drive works but starts slowly).
Use --check-only to test the current environment without copying anything.
"""
import argparse
import os
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

LAUNCHER = r'''@echo off
setlocal
rem Starts Havnodea from this folder. Nothing is installed on the computer; the library stays on the drive.
set "HERE=%~dp0"
set "ENV=%HERE%env"
set "PATH=%ENV%;%ENV%\Library\bin;%ENV%\Library\mingw-w64\bin;%ENV%\Library\usr\bin;%ENV%\Scripts;%PATH%"
set "MUSIC_READER_DATA=%HERE%MusicData"
set "PYTHONNOUSERSITE=1"
set "PYTHONDONTWRITEBYTECODE=1"
set "PYTHONPATH="
set "PYTHONHOME="
cd /d "%HERE%app"
if /i "%~1"=="--check" (
    "%ENV%\python.exe" -I tools\portable_check.py
    pause
    exit /b
)
"%ENV%\python.exe" UI\app.py %*
if errorlevel 1 (
    echo.
    echo Havnodea stopped with an error. The text above says why. A copy is in MusicData\backend.log
    pause
)
'''

SKIP_APP = shutil.ignore_patterns(".git", ".pixi", "build", "dist", "MusicData", "__pycache__", "*.pyc",
                                  ".vscode", ".idea", ".pio", ".venv", "*.zip")
SKIP_ENV = shutil.ignore_patterns("__pycache__", "*.pyc", "pkgs")


def find_env():
    for candidate in (ROOT / ".pixi" / "envs" / "shared",):
        if (candidate / "python.exe").exists() or (candidate / "bin" / "python").exists():
            return candidate
    return None


def problems(env):
    found = []
    if env is None:
        return ["The Pixi environment was not found. Run:  pixi install"]
    engine = [p for p in (ROOT / "Backend").glob("music_engine*") if p.suffix in (".pyd", ".so")]
    if not engine:
        found.append("The audio engine is not built. Run:  pixi run -e shared build-audio")
    models = list(env.rglob("homr/**/*.onnx"))
    if len(models) < 5:
        found.append(f"homr's models are missing (found {len(models)}). Run once, with internet:  "
                     "pixi run -e shared prepare-homr")
    return found


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("target", nargs="?", help="folder or drive to put Havnodea in (for example E:\\)")
    parser.add_argument("--check-only", action="store_true")
    args = parser.parse_args()

    env = find_env()
    issues = problems(env)
    if issues:
        sys.exit("Not ready yet:\n  - " + "\n  - ".join(issues))
    print("Environment, audio engine and homr models are all in place.")
    if args.check_only:
        return
    if not args.target:
        sys.exit("Say where to put it, for example:  pixi run -e shared python tools/make_portable.py E:\\")

    out = Path(args.target).resolve() / "Havnodea"
    if out.exists():
        print(f"Replacing the program files in {out} (your MusicData folder is kept)...")
        for name in ("app", "env"):
            shutil.rmtree(out / name, ignore_errors=True)
    out.mkdir(parents=True, exist_ok=True)

    print("Copying the project files...")
    shutil.copytree(ROOT, out / "app", ignore=SKIP_APP)
    print("Copying the Python environment (a few GB; this takes a few minutes)...")
    shutil.copytree(env, out / "env", ignore=SKIP_ENV, symlinks=False)
    (out / "MusicData").mkdir(exist_ok=True)
    (out / "Havnodea.bat").write_text(LAUNCHER, encoding="utf-8", newline="\r\n")
    no_remote = LAUNCHER.replace(r'UI\app.py %*', r'UI\app.py --no-ble %*')      # skips the Bluetooth search entirely
    (out / "Havnodea-no-remote.bat").write_text(no_remote, encoding="utf-8", newline="\r\n")
    print(f"\nDone: {out}\nStart it with Havnodea.bat. To test a computer first, run:  Havnodea.bat --check")


if __name__ == "__main__":
    main()
