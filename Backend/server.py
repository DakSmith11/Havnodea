"""Local message server. Modules (UI, Audio, ...) connect over localhost TCP.

Every message is ONE line of JSON ending in a newline:
  request (module -> backend): {"type":"request","name":"toggle_playing","data":{}}
  event   (backend -> modules): {"type":"event","name":"state_changed","data":{"is_playing":true}}
"""
import asyncio
import json

import library
import state

HOST = "127.0.0.1"
PORT = 8765

clients = set()   # connected StreamWriters

# Requests that can move the pipeline to its next step
_PIPELINE_TRIGGERS = ("set_piece", "open_piece", "omr_done", "parsing_done")


def _encode(name, data):
    return (json.dumps({"type": "event", "name": name, "data": data}) + "\n").encode()


async def broadcast(name, data):
    line = _encode(name, data)
    for writer in list(clients):
        try:
            writer.write(line)
            await writer.drain()
        except (ConnectionError, OSError):
            clients.discard(writer)


def _next_work():
    """What does the current piece still need? None if nothing."""
    s = state.state
    if not s["piece_id"]:
        return None
    if not s["omr_done"]:
        return {"step": "omr", "piece_id": s["piece_id"],
                "input_path": s["input_path"], "output_dir": s["piece_dir"]}
    if not s["parsing_done"]:
        return {"step": "parse", "piece_id": s["piece_id"],
                "omr_output_path": s["omr_output_path"], "output_dir": s["piece_dir"]}
    return None   # synthesis depends on the filters, so Audio decides when to run it


async def submit(name, data=None):
    """Single entry point for ALL requests (from sockets or the Bluetooth bridge)."""
    data = data or {}

    if name == "next":                       # remote's skip button, nothing attached yet
        await broadcast("next", {})
        return

    if name == "work_failed":                # a worker (hOMR, Parser) reports an error
        await broadcast("work_failed", data)
        return

    if name == "get_library":                # not a state change, just a lookup
        await broadcast("library", {"pieces": library.search(data.get("query", ""))})
        return

    changes = state.apply(name, data)
    if not changes:
        return
    print(f"[backend] {name} -> {changes}")
    await broadcast("state_changed", changes)

    if name in _PIPELINE_TRIGGERS:           # tell hOMR / Parser to start, if needed
        work = _next_work()
        if work:
            await broadcast("work_request", work)


async def _handle_client(reader, writer):
    clients.add(writer)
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
                print(f"[server] ignoring bad JSON: {line!r}")
                continue
            if msg.get("type") == "request":
                await submit(msg.get("name"), msg.get("data"))
    except (ConnectionError, OSError):
        pass
    finally:
        clients.discard(writer)
        writer.close()


async def start(host=HOST, port=PORT):
    srv = await asyncio.start_server(_handle_client, host, port)
    print(f"[server] listening on {host}:{port}")
    return srv
