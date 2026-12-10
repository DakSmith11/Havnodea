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
import traceback
from pathlib import Path

# backend_client.py lives in the Backend folder
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "Backend"))
from backend_client import BackendClient

IMAGE_TYPES = {".png", ".jpg", ".jpeg"}
TIMEOUT_SECONDS = 600


def homr_command():
    """The command that runs homr, as a list.

    It runs homr through this same Python (python -m homr.main) instead of the homr.exe launcher,
    because pip-made launchers have the install folder written into them and break when the
    whole folder is copied somewhere else (the portable flash-drive copy).
    """
    override = os.environ.get("HOMR_COMMAND")          # handy for testing
    if override:
        return [override]
    try:
        import importlib.util
        if importlib.util.find_spec("homr") is not None:
            return [sys.executable, "-m", "homr.main"]
    except (ImportError, ValueError):
        pass
    found = shutil.which("homr")
    return [found] if found else None


def prepare_image(src, dst):
    """Save the picture for homr as a plain white-background RGB PNG.

    Screenshots and exported scores are often PNGs with a TRANSPARENT background. homr ignores the
    transparency and sees a black page, so it finds no music at all (and exits without an error).
    Flattening onto white first fixes that. Falls back to a plain copy if the picture can't be opened.
    """
    try:
        from PIL import Image, ImageOps
        with Image.open(src) as opened:
            picture = ImageOps.exif_transpose(opened)          # honour phone-camera rotation
            if picture.mode in ("RGBA", "LA") or (picture.mode == "P" and "transparency" in picture.info):
                picture = picture.convert("RGBA")
                page = Image.new("RGB", picture.size, "white")
                page.paste(picture, mask=picture.getchannel("A"))
            else:
                page = picture.convert("RGB")
            page.save(dst, "PNG")
        return dst
    except Exception as error:
        print(f"[omr] could not clean up the picture ({error}); using it as it is")
        fallback = dst.with_suffix(src.suffix.lower())
        shutil.copyfile(src, fallback)
        return fallback


def friendly_reason(output):
    """Turn homr's last messages into something a person can act on."""
    text = output.lower()
    if "no noteheads or clefs found" in text or "no staffs found" in text:
        return ("No sheet music was found in the picture. Use a straight, sharp image of the printed "
                "staves on a white background.")
    if "recursion" in text:
        return "homr ran out of room analysing this picture (recursion limit). Try a cleaner or cropped image."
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
    homr = homr_command()
    if not homr:
        return fail("homr is not installed in this environment")

    out_dir.mkdir(parents=True, exist_ok=True)
    image = prepare_image(src, out_dir / "score.png")
    for old in out_dir.glob("*.musicxml"):             # clear results from an earlier attempt
        old.unlink()

    try:
        result = subprocess.run([*homr, str(image)], capture_output=True, text=True,
                                timeout=TIMEOUT_SECONDS)
    except subprocess.TimeoutExpired:
        return fail("homr took too long and was stopped")
    everything = (result.stdout or "") + "\n" + (result.stderr or "")
    try:                                               # keep homr's full output for troubleshooting
        (out_dir / "homr_log.txt").write_text(everything, encoding="utf-8")
    except OSError:
        pass
    if result.returncode != 0:
        lines = [l for l in everything.strip().splitlines() if l.strip()]
        return fail(friendly_reason(everything) or f"homr failed: {lines[-1] if lines else 'unknown error'}")

    outputs = sorted(out_dir.glob("*.musicxml"), key=lambda p: p.stat().st_mtime)
    if not outputs:
        return fail(friendly_reason(everything) or "homr finished but produced no MusicXML file")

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
            traceback.print_exc()
            client.request("work_failed", {"piece_id": job["piece_id"], "step": "omr",
                                           "message": f"unexpected error: {error}"})


if __name__ == "__main__":
    main()
