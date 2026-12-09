"""Local message server. Modules (UI, Audio, ...) connect over localhost TCP.

Every message is ONE line of JSON ending in a newline:
  request (module -> backend): {"type":"request","name":"toggle_playing","data":{}}
  event   (backend -> modules): {"type":"event","name":"state_changed","data":{"is_playing":true}}

EVERY request goes through submit(), which is also where all debug output happens.
"""
import asyncio
import json
import logging
import os

import library
import state

log = logging.getLogger("server")

HOST = "127.0.0.1"
PORT = int(os.environ.get("BACKEND_PORT", 8765))

request_listeners = []   # async functions called as fn(name, data, changes) after every accepted request (audio_service)
listeners = []   # async functions called after every state_changed (the Bluetooth bridge uses this)
retry_remote = asyncio.Event()   # set by the Settings "Reconnect remote" button
clients = {}        # StreamWriter -> label such as "ui#1"
_module_counts = {}
_anonymous = 0

# Sent many times per second during playback; only shown with --verbose
_NOISY = {"set_current_measure"}


def _encode(name, data):
    return (json.dumps({"type": "event", "name": name, "data": data}) + "\n").encode()


async def broadcast(name, data):
    log.debug("event %s -> %d client(s): %s", name, len(clients), data)
    line = _encode(name, data)
    for writer in list(clients):
        try:
            writer.write(line)
            await writer.drain()
        except (ConnectionError, OSError):
            clients.pop(writer, None)
    if name in ("state_changed", "snapshot"):
        for listener in list(listeners):
            try:
                await listener(name, data)
            except Exception:
                log.exception("a state listener failed")


def _describe(before, changes):
    """Turn a change dict into readable 'old -> new' lines."""
    lines = []
    for key, new in changes.items():
        old = before.get(key)
        if isinstance(new, dict) and isinstance(old, dict):
            for sub in new:
                if old.get(sub) != new[sub]:
                    lines.append(f"{key}.{sub}: {old.get(sub)} -> {new[sub]}")
        elif old != new:
            lines.append(f"{key}: {old} -> {new}")
    return lines


def _next_work():
    """What does the current piece still need? None if nothing."""
    s = state.state
    if s["piece_id"] and not s["omr_done"]:
        return {"step": "omr", "piece_id": s["piece_id"],
                "input_path": s["input_path"], "output_dir": s["piece_dir"]}
    return None   # after OMR, Audio loads omr_output_path directly


async def submit(name, data=None, source="backend"):
    """Single entry point for ALL requests (from sockets or the Bluetooth bridge)."""
    data = data or {}
    level = logging.DEBUG if name in _NOISY else logging.INFO
    log.log(level, "%-9s request %s %s", source, name, data)

    if name == "next":                       # remote's skip button, nothing attached yet
        await broadcast("next", {})
        return

    if name == "work_failed":                # a worker (hOMR) reports an error
        log.warning("%s reports FAILURE: %s", source, data.get("message"))
        await broadcast("work_failed", data)
        return

    if name == "get_library":                # not a state change, just a lookup
        pieces = library.search(data.get("query", ""))
        log.log(level, "          library lookup %r -> %d piece(s)", data.get("query", ""), len(pieces))
        await broadcast("library", {"pieces": pieces})
        return

    if name == "reconnect_remote":           # not a state change: wakes up control_bridge
        log.info("          asking the remote to reconnect")
        retry_remote.set()
        return

    before = state.snapshot()
    try:
        changes = state.apply(name, data)
    except state.Rejected as why:            # allowed in general, but not right now
        log.warning("          REJECTED: %s", why)
        await broadcast("request_rejected", {"name": name, "reason": str(why)})
        return
    for listener in list(request_listeners):          # runs even when nothing changed (e.g. same measure again)
        try:
            await listener(name, data or {}, changes)
        except Exception:
            log.exception("a request listener failed")
    if not changes:
        log.log(level, "          (no state change)")
        return

    lines = _describe(before, changes)
    for line in lines or ["(request accepted, values unchanged)"]:
        log.log(level, "          state: %s", line)
    await broadcast("state_changed", changes)

    if name in ("set_piece", "open_piece"):  # tell the OMR worker to start, if needed
        work = _next_work()
        if work:
            log.info("          asking for work: %s", work)
            await broadcast("work_request", work)
        else:
            log.info("          nothing to process, using saved results")


async def _handle_client(reader, writer):
    global _anonymous
    _anonymous += 1
    label = f"client#{_anonymous}"
    clients[writer] = label
    log.info("%s connected (%d connected)", label, len(clients))
    try:
        writer.write(_encode("snapshot", state.snapshot()))   # new module gets the full state
        await writer.drain()
        while True:
            line = await reader.readline()
            if not line:
                break
            try:
                msg = json.loads(line)
            except json.JSONDecodeError:
                log.warning("%s sent bad JSON, ignoring: %r", label, line)
                continue
            if msg.get("type") != "request":
                continue
            if msg.get("name") == "hello":                    # module introduces itself
                module = str((msg.get("data") or {}).get("module", "client"))
                _module_counts[module] = _module_counts.get(module, 0) + 1
                new_label = f"{module}#{_module_counts[module]}"
                log.info("%s is %s", label, new_label)
                label = clients[writer] = new_label
                continue
            await submit(msg.get("name"), msg.get("data"), source=label)
    except (ConnectionError, OSError):
        pass
    finally:
        clients.pop(writer, None)
        log.info("%s disconnected (%d connected)", label, len(clients))
        writer.close()


async def start(host=HOST, port=PORT):
    srv = await asyncio.start_server(_handle_client, host, port)
    log.info("listening on %s:%s", host, port)
    return srv
