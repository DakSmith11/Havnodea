"""Runs homr when the Backend asks for it.

Start it (with the Backend already running):
    pixi run --environment shared python Visual/omr_worker.py

What it does:
  1. Waits for a "work_request" event with step == "omr".
  2. Copies the image into the piece's own output folder (homr saves its MusicXML
     NEXT TO the image it is given, so this keeps the user's folders clean).
  3. Runs `homr <image>`.
  4. Tells the Backend "omr_done" (with the MusicXML path) or "work_failed".
"""
import os
import queue
import shutil
import subprocess
import sys
from pathlib import Path

# backend_client.py lives in the Backend folder
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "Backend"))
from backend_client import BackendClient

IMAGE_TYPES = {".png", ".jpg", ".jpeg"}
TIMEOUT_SECONDS = 600


def find_homr():
    """Locate the homr command installed in this Pixi environment."""
    override = os.environ.get("HOMR_COMMAND")          # handy for testing
    if override:
        return override
    found = shutil.which("homr")
    if found:
        return found
    exe_dir = Path(sys.executable).parent
    for folder in (exe_dir, exe_dir / "Scripts", exe_dir / "bin"):
        for name in ("homr.exe", "homr"):
            if (folder / name).exists():
                return str(folder / name)
    return None


def run_omr(job, client):
    piece_id = job["piece_id"]

    def fail(message):
        print(f"[omr] FAILED: {message}")
        client.request("work_failed", {"piece_id": piece_id, "step": "omr", "message": message})

    src = Path(job["input_path"])
    out_dir = Path(job["output_dir"])

    if not src.is_file():
        return fail(f"File not found: {src}")
    if src.suffix.lower() not in IMAGE_TYPES:
        return fail("Only PNG and JPG images are supported so far (PDF support is not built yet)")
    homr = find_homr()
    if not homr:
        return fail("homr is not installed in this environment")

    out_dir.mkdir(parents=True, exist_ok=True)
    image = out_dir / ("score" + src.suffix.lower())
    shutil.copyfile(src, image)
    for old in out_dir.glob("*.musicxml"):             # clear results from an earlier attempt
        old.unlink()

    try:
        result = subprocess.run([homr, str(image)], capture_output=True, text=True,
                                timeout=TIMEOUT_SECONDS)
    except subprocess.TimeoutExpired:
        return fail("homr took too long and was stopped")
    if result.returncode != 0:
        tail = (result.stderr or result.stdout or "unknown error").strip().splitlines()[-1]
        return fail(f"homr failed: {tail}")

    outputs = sorted(out_dir.glob("*.musicxml"), key=lambda p: p.stat().st_mtime)
    if not outputs:
        return fail("homr finished but produced no MusicXML file")

    print(f"[omr] done: {outputs[-1]}")
    client.request("omr_done", {"piece_id": piece_id, "path": str(outputs[-1])})


def main():
    jobs = queue.Queue()

    def on_event(msg):
        name, data = msg.get("name"), msg.get("data", {})
        if name == "work_request" and data.get("step") == "omr":
            jobs.put(data)
        elif name == "snapshot" and data.get("piece_id") and not data.get("omr_done"):
            # a piece was waiting before this worker started
            jobs.put({"piece_id": data["piece_id"], "input_path": data["input_path"],
                      "output_dir": data["piece_dir"]})
        elif name == "backend_lost":
            jobs.put(None)

    client = BackendClient(on_event)
    print("[omr] connected, waiting for work")
    while True:
        job = jobs.get()
        if job is None:
            print("[omr] lost the Backend, stopping")
            break
        print(f"[omr] reading {job['input_path']}")
        try:
            run_omr(job, client)
        except Exception as error:                      # never let one bad file kill the worker
            client.request("work_failed", {"piece_id": job["piece_id"], "step": "omr",
                                           "message": f"unexpected error: {error}"})


if __name__ == "__main__":
    main()
