"""Reads the HM-10 Bluetooth remote and turns its text lines into requests.

The remote can only SEND, so every message is treated as a TOGGLE:
  VOICE:S:ON / VOICE:S:OFF -> flip soprano   (same for A, T, B)
  PLAY / PAUSE             -> flip play/pause
  MEASURE:122              -> go to measure 122
  NEXT                     -> forwarded as a "next" event
"""
import asyncio

import server
from state import PARTS

DEVICE_NAME = "DSD TECH"
HM10_CHARACTERISTIC = "0000ffe1-0000-1000-8000-00805f9b34fb"


def parse_line(line):
    """Return (request_name, data) or None if the line should be ignored."""
    line = line.strip()
    if line in ("PLAY", "PAUSE"):
        return "toggle_playing", {}
    if line == "NEXT":
        return "next", {}
    if line.startswith("VOICE:"):
        pieces = line.split(":")
        if len(pieces) >= 2 and pieces[1] in PARTS:
            return "toggle_filter", {"part": pieces[1]}
    if line.startswith("MEASURE:"):          # note: "MEASURE INPUT: 12" does NOT match
        try:
            return "go_to_measure", {"measure": int(line.split(":", 1)[1])}
        except ValueError:
            pass
    return None


async def run():
    from bleak import BleakScanner, BleakClient   # imported here so --no-ble works without it

    loop = asyncio.get_running_loop()
    tasks = set()

    def spawn(coro):
        task = loop.create_task(coro)
        tasks.add(task)
        task.add_done_callback(tasks.discard)

    while True:
        spawn(server.submit("set_bluetooth", {"status": "scanning"}))
        print(f"[control] searching for {DEVICE_NAME}...")
        device = await BleakScanner.find_device_by_name(DEVICE_NAME, timeout=15.0)
        if device is None:
            print("[control] remote not found, retrying")
            await asyncio.sleep(2)
            continue

        buffer = bytearray()
        lost = asyncio.Event()

        def on_data(_sender, data):
            buffer.extend(data)
            while b"\n" in buffer:                      # messages can arrive in pieces
                i = buffer.index(b"\n")
                text = bytes(buffer[:i]).decode("utf-8", errors="replace")
                del buffer[:i + 1]
                parsed = parse_line(text)
                print(f"[control] {text.strip()!r} -> {parsed}")
                if parsed:
                    spawn(server.submit(*parsed))

        try:
            async with BleakClient(
                device,
                disconnected_callback=lambda _c: loop.call_soon_threadsafe(lost.set),
                winrt={"use_cached_services": False},
            ) as client:
                await client.start_notify(HM10_CHARACTERISTIC, on_data)
                await server.submit("set_bluetooth", {"status": "connected"})
                print("[control] connected")
                await lost.wait()
        except Exception as error:
            print(f"[control] bluetooth error: {error}")

        await server.submit("set_bluetooth", {"status": "disconnected"})
        await asyncio.sleep(2)
