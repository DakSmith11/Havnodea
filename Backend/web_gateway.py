"""Web gateway: lets the HTML UI (UI/1020/1020.html) talk to the Backend.

A browser cannot open a raw TCP socket or hand over file paths, so this module sits between:

    browser  <--HTTP-->  web_gateway  <--TCP, same JSON lines-->  server.py

It is just another Backend module (it shows up in the log as "ui#N"). It uses only the
Python standard library, so there is nothing extra to install.

    GET  /                 the HTML page (UI/1020/1020.html)
    GET  /ui_link.js, /vendor/...   the page's script and local copies of libraries (PDF.js), so the app works offline
    GET  /events           live event stream (Server-Sent Events): snapshot, state_changed, ...
    POST /request          body {"name": "...", "data": {...}} -> forwarded to the Backend
    POST /upload?name=x.png  raw file bytes -> saved to <data folder>/uploads, returns {"path": ...}
    GET  /sheet            the current piece's original image/PDF (for the preview)

Only this computer can reach it (127.0.0.1), and requests from other websites are refused.
"""
import asyncio
import hashlib
import json
import logging
import mimetypes
import os
import re
from pathlib import Path
from urllib.parse import parse_qs, urlsplit

import library

log = logging.getLogger("web")

HOST = "127.0.0.1"
WEB_PORT = int(os.environ.get("WEB_PORT", 8766))
BACKEND_PORT = int(os.environ.get("BACKEND_PORT", 8765))

UI_DIR = Path(__file__).resolve().parent.parent / "UI" / "1020"
INDEX_FILE = "1020.html"
UPLOAD_DIR_NAME = "uploads"
MAX_UPLOAD = 60 * 1024 * 1024
ALLOWED_UPLOADS = {".png", ".jpg", ".jpeg", ".pdf"}

_pages: dict[asyncio.StreamWriter, bool] = {}          # stream writers of browsers listening on /events
_backend: dict[str, asyncio.StreamWriter | None] = {"writer": None}
_state: dict = {}          # merged copy of the Backend state, replayed to newly opened pages


# ---------------------------------------------------------------- Backend side
async def _backend_loop(port):
    """Stay connected to the Backend; forward every event to every open browser page."""
    while True:
        try:
            reader, writer = await asyncio.open_connection(HOST, port)
        except OSError:
            await asyncio.sleep(1)
            continue
        _backend["writer"] = writer
        writer.write((json.dumps({"type": "request", "name": "hello", "data": {"module": "ui"}}) + "\n").encode())
        await writer.drain()
        log.info("connected to the Backend")
        try:
            while True:
                line = await reader.readline()
                if not line:
                    break
                _track(line)
                await _fan_out("data: " + line.decode().strip() + "\n\n")
        except (ConnectionError, OSError):
            pass
        _backend["writer"] = None
        log.warning("lost the Backend, retrying")
        await _fan_out('data: {"type":"event","name":"backend_lost","data":{}}\n\n')
        await asyncio.sleep(1)


def _track(line):
    try:
        msg = json.loads(line)
    except json.JSONDecodeError:
        return
    data = msg.get("data") or {}
    if msg.get("name") == "snapshot":
        _state.clear()
        _state.update(data)
    elif msg.get("name") == "state_changed":
        for key, value in data.items():
            if isinstance(value, dict) and isinstance(_state.get(key), dict):
                _state[key].update(value)
            else:
                _state[key] = value


async def _fan_out(text):
    for w in list(_pages):
        try:
            w.write(text.encode())
            await w.drain()
        except (ConnectionError, OSError):
            _pages.pop(w, None)


async def _send_to_backend(name, data):
    w = _backend["writer"]
    if w is None:
        return False
    w.write((json.dumps({"type": "request", "name": name, "data": data}) + "\n").encode())
    await w.drain()
    return True


# ------------------------------------------------------------------- HTTP side
def _reply(writer, status: str, body: "bytes | str" = b"", ctype: str = "text/plain; charset=utf-8", extra: str = ""):
    if isinstance(body, str):
        body = body.encode()
    head = (f"HTTP/1.1 {status}\r\nContent-Type: {ctype}\r\nContent-Length: {len(body)}\r\n"
            f"Cache-Control: no-store\r\nConnection: close\r\n{extra}\r\n")
    writer.write(head.encode() + body)


def _safe_name(name):
    name = re.sub(r"[^A-Za-z0-9._ -]", "_", os.path.basename(name or "")).strip(" .") or "upload"
    return name[:80]


def _origin_ok(headers):
    """Refuse browser requests that come from some other website."""
    origin = headers.get("origin")
    if not origin:
        return True
    return origin in (f"http://127.0.0.1:{WEB_PORT}", f"http://localhost:{WEB_PORT}")


def _serve_file(writer, path):
    try:
        data = path.read_bytes()
    except OSError:
        _reply(writer, "404 Not Found", "not found")
        return
    ctype = mimetypes.guess_type(str(path))[0] or "application/octet-stream"
    _reply(writer, "200 OK", data, ctype)


async def _handle(reader, writer):
    try:
        request_line = await reader.readline()
        if not request_line:
            return
        try:
            method, target, _ = request_line.decode().split(" ", 2)
        except ValueError:
            return
        headers = {}
        while True:
            line = await reader.readline()
            if line in (b"\r\n", b"\n", b""):
                break
            k, _, v = line.decode().partition(":")
            headers[k.strip().lower()] = v.strip()
        url = urlsplit(target)
        path, query = url.path, parse_qs(url.query)

        if not _origin_ok(headers):
            log.warning("refused request from origin %s", headers.get("origin"))
            _reply(writer, "403 Forbidden", "forbidden")
        elif method == "GET" and path in ("/", "/index.html"):
            _serve_file(writer, UI_DIR / INDEX_FILE)
        elif method == "GET" and path.startswith("/") and path not in ("/sheet", "/events"):
            file = (UI_DIR / path.lstrip("/")).resolve()      # page script, vendor/ libraries
            if UI_DIR.resolve() in file.parents and file.is_file():
                _serve_file(writer, file)
            else:
                _reply(writer, "404 Not Found", "not found")
        elif method == "GET" and path == "/sheet":
            p = _state.get("input_path")
            if p and Path(p).is_file():
                _serve_file(writer, Path(p))
            else:
                _reply(writer, "404 Not Found", "no sheet music for this piece")
        elif method == "GET" and path == "/events":
            writer.write(b"HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\n"
                         b"Cache-Control: no-store\r\nConnection: keep-alive\r\n\r\n")
            await writer.drain()
            _pages[writer] = True
            await _send_snapshot(writer)
            while not reader.at_eof():
                await asyncio.sleep(15)
                writer.write(b": keepalive\n\n")
                await writer.drain()
            _pages.pop(writer, None)
            return
        elif method == "POST" and path == "/request":
            body = await reader.readexactly(int(headers.get("content-length", 0)))
            try:
                msg = json.loads(body)
                ok = await _send_to_backend(str(msg["name"]), msg.get("data") or {})
            except (ValueError, KeyError):
                _reply(writer, "400 Bad Request", "bad request")
            else:
                _reply(writer, "200 OK" if ok else "503 Service Unavailable",
                       json.dumps({"ok": ok}), "application/json")
        elif method == "POST" and path == "/upload":
            size = int(headers.get("content-length", 0))
            name = _safe_name((query.get("name") or [""])[0])
            if size <= 0 or size > MAX_UPLOAD:
                _reply(writer, "413 Payload Too Large", f"files must be under {MAX_UPLOAD // 1_000_000} MB")
            elif Path(name).suffix.lower() not in ALLOWED_UPLOADS:
                _reply(writer, "415 Unsupported Media Type", "use a PNG, JPG or PDF")
            else:
                data = await reader.readexactly(size)
                folder = library.DATA_DIR / UPLOAD_DIR_NAME / hashlib.sha256(data).hexdigest()[:12]
                folder.mkdir(parents=True, exist_ok=True)        # same name, new content = different folder
                dest = folder / name
                dest.write_bytes(data)
                log.info("saved upload %s (%d bytes)", dest, size)
                _reply(writer, "200 OK", json.dumps({"path": str(dest)}), "application/json")
        else:
            _reply(writer, "404 Not Found", "not found")
        await writer.drain()
    except (ConnectionError, OSError, asyncio.IncompleteReadError):
        pass
    finally:
        _pages.pop(writer, None)
        writer.close()


async def _send_snapshot(writer):
    """A page that just opened gets the full current state; if the Backend is down it hears backend_lost."""
    name = "snapshot" if _backend["writer"] else "backend_lost"
    msg = {"type": "event", "name": name, "data": dict(_state) if _backend["writer"] else {}}
    writer.write(("data: " + json.dumps(msg) + "\n\n").encode())
    await writer.drain()


async def start(host=HOST, port=WEB_PORT, backend_port=BACKEND_PORT):
    """Start the gateway. Returns the HTTP server."""
    asyncio.get_running_loop().create_task(_backend_loop(backend_port))
    srv = await asyncio.start_server(_handle, host, port)
    log.info("UI available at http://%s:%s/", host, port)
    return srv
