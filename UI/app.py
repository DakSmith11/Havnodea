"""The Havnodea desktop app. Run it with:  pixi run app

One window, one command. This starts everything the app needs:
  - the Backend (state, library, Bluetooth remote, local link for the HTML)
  - the OMR worker (homr), as a background process
  - a native window showing UI/1020/1020.html (no web browser involved)

Options:  --no-ble (no Bluetooth remote)   --verbose / --quiet (debug output, see Backend/main.py)
"""
import asyncio
import logging
import subprocess
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "Backend"))

import main as backend_main   # noqa: E402  (Backend/main.py)
import web_gateway            # noqa: E402

log = logging.getLogger("app")
FILE_TYPES = ("Sheet music (*.png;*.jpg;*.jpeg;*.pdf)",)


class Api:
    """Python functions the page can call as window.pywebview.api.<name>()."""
    window = None

    def choose_file(self):
        import webview
        kind = getattr(getattr(webview, "FileDialog", None), "OPEN", None) or webview.OPEN_DIALOG
        picked = self.window.create_file_dialog(kind, allow_multiple=False, file_types=FILE_TYPES)
        return picked[0] if picked else None


def start_backend(ble):
    """Run the Backend on its own thread; returns once its port is open."""
    threading.Thread(target=lambda: asyncio.run(backend_main.main(ble=ble, web=True)), daemon=True).start()
    import socket
    for _ in range(100):
        try:
            socket.create_connection((web_gateway.HOST, web_gateway.WEB_PORT), 0.2).close()
            return
        except OSError:
            time.sleep(0.1)
    raise RuntimeError("the Backend did not start")


def start_omr_worker():
    return subprocess.Popen([sys.executable, str(ROOT / "Visual" / "omr_worker.py")], cwd=ROOT)


def main():
    backend_main.setup_logging()
    import webview
    start_backend(ble="--no-ble" not in sys.argv)
    worker = start_omr_worker()
    api = Api()
    api.window = webview.create_window(
        "Havnodea", f"http://{web_gateway.HOST}:{web_gateway.WEB_PORT}/",
        js_api=api, width=1040, height=780, min_size=(900, 680))
    try:
        webview.start()                    # blocks until the window is closed
    finally:
        log.info("window closed, stopping")
        worker.terminate()


if __name__ == "__main__":
    main()
