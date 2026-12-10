"""Quick self-test for a computer you are about to demo on:  Havnodea.bat --check
Also usable inside the project:  pixi run -e shared python tools/portable_check.py"""
import importlib
import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "Backend"))
bad = 0


def step(label, fn):
    global bad
    try:
        detail = fn()
        print(f"  OK    {label}" + (f"  ({detail})" if detail else ""))
    except Exception as error:
        bad += 1
        print(f"  FAIL  {label}: {error}")


def module(name):
    return lambda: importlib.import_module(name) and None


def engine():
    import music_engine
    return Path(music_engine.__file__).name


def models():
    import homr
    count = len(list(Path(homr.__file__).parent.rglob("*.onnx")))
    if count < 5:
        raise RuntimeError(f"only {count} model files; run prepare-homr")
    return f"{count} model files"


def sound():
    import sounddevice
    device = sounddevice.query_devices(kind="output")
    return device["name"]


def webview2():
    if sys.platform != "win32":
        return "not Windows, skipped"
    import winreg
    key = r"SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}"
    for root in (winreg.HKEY_LOCAL_MACHINE, winreg.HKEY_CURRENT_USER):
        try:
            with winreg.OpenKey(root, key) as k:
                return "WebView2 " + winreg.QueryValueEx(k, "pv")[0]
        except OSError:
            continue
    raise RuntimeError("Microsoft Edge WebView2 runtime not found (Windows 10/11 normally has it)")


def data_folder():
    d = Path(os.environ.get("MUSIC_READER_DATA", Path.home() / "MusicReader"))
    d.mkdir(parents=True, exist_ok=True)
    probe = d / ".write_test"
    probe.write_text("ok")
    probe.unlink()
    return str(d)


print("Havnodea self-test")
step("Python", lambda: sys.version.split()[0])
for name in ("webview", "bleak", "sounddevice", "homr", "numpy", "cv2", "onnxruntime"):
    step(name, module(name))
step("audio engine", engine)
step("homr models", models)
step("window (WebView2)", webview2)
step("sound output", sound)
step("data folder is writable", data_folder)
print("\nAll good." if not bad else f"\n{bad} problem(s) above.")
sys.exit(1 if bad else 0)
