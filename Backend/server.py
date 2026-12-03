"""Local message server. Modules (UI, Audio, ...) connect over localhost TCP.

Every message is ONE line of JSON ending in a newline:
  request (module -> backend): {"type":"request","name":"toggle_playing","data":{}}
  event   (backend -> modules): {"type":"event","name":"state_changed","data":{"is_playing":true}}
"""
import asyncio
import json

import state

HOST = "127.0.0.1"
PORT = 8765

clients = set()   # connected StreamWriters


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


async def submit(name, data=None):
    """Single entry point for ALL requests (from sockets or the Bluetooth bridge)."""
    if name == "next":                      # remote's skip button, no state attached yet
        await broadcast("next", {})
        return
    changes = state.apply(name, data)
    if changes:
        print(f"[backend] {name} -> {changes}")
        await broadcast("state_changed", changes)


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
