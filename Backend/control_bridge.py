"""Reads the HM-10 Bluetooth remote and turns its text lines into requests.

The remote can only SEND, so every message is treated as a TOGGLE:
  VOICE:S:ON               -> flip soprano   (same for A, T, B, P). The voice buttons send ON when
                              pressed and OFF when released, so only ON counts; OFF is ignored
                              (otherwise one press would flip twice and change nothing).
  PIANO                    -> flip piano (same as VOICE:P:ON)
  PLAY / PAUSE             -> flip play/pause
  MEASURE:122              -> go to measure 122
  NEXT                     -> skip forward one measure ("next_measure")

The remote connecting or reconnecting never changes the app state by itself. Anything it sends in
its first moments after connecting is ignored (start-up messages), and the app's state is only
changed by real button presses. The UI keeps working the same whether or not the remote is there.

In the other direction, every state change is also written to the remote as one text line
(see state_line). The current remote ignores it; a future remote can use it to drive its LEDs.
"""
import asyncio
import logging

import server
from state import PARTS

log = logging.getLogger("control")

STARTUP_GRACE = 1.5      # seconds after connecting during which button messages are ignored
SEND_STATE_TO_REMOTE = True
DEVICE_NAME = "DSD TECH"
HM10_CHARACTERISTIC = "0000ffe1-0000-1000-8000-00805f9b34fb"


def parse_line(line):
    """Return (request_name, data) or None if the line should be ignored."""
    line = line.strip()
    if line in ("PLAY", "PAUSE"):
        return "toggle_playing", {}
    if line == "NEXT":
        return "next_measure", {}
    if line == "PIANO":
        return "toggle_filter", {"part": "P"}
    if line.startswith("VOICE:"):
        pieces = line.split(":")
        if len(pieces) >= 3 and pieces[1] in PARTS and pieces[2].strip().upper() == "ON":
            return "toggle_filter", {"part": pieces[1]}
    if line.startswith("MEASURE:"):          # note: "MEASURE INPUT: 12" does NOT match
        try:
            return "go_to_measure", {"measure": int(line.split(":", 1)[1])}
        except ValueError:
            pass
    return None


def state_line():
    """The whole state the remote might show, as one short line, e.g. 'STATE:S=1,A=1,T=0,B=1,P=1,PLAY=0'."""
    import state
    s = state.state
    flags = ",".join(f"{p}={int(bool(s['filters'][p]))}" for p in PARTS)
    return f"STATE:{flags},PLAY={int(bool(s['is_playing']))}\n"


def make_sender(client):
    """Returns a listener for server.listeners that writes state_line() to the remote."""
    last = {"line": None, "failed": False}

    async def send(_name=None, _data=None):
        line = state_line()
        if last["failed"] or line == last["line"]:
            return
        last["line"] = line
        raw = line.encode()
        try:
            for i in range(0, len(raw), 20):            # the HM-10 takes 20 bytes at a time
                await client.write_gatt_char(HM10_CHARACTERISTIC, raw[i:i + 20], response=False)
            log.debug("sent to remote: %s", line.strip())
        except Exception as error:                      # remote can't receive: stop trying until reconnect
            last["failed"] = True
            log.info("remote did not accept state updates (%s); not sending any more", error)

    return send


async def _wait_or_retry(event, timeout=None):
    """Wait for `event` (or the timeout), but wake up at once if Settings asked to reconnect."""
    waiters = [asyncio.ensure_future(event.wait()), asyncio.ensure_future(server.retry_remote.wait())]
    done, pending = await asyncio.wait(waiters, timeout=timeout, return_when=asyncio.FIRST_COMPLETED)
    for task in pending:
        task.cancel()
    server.retry_remote.clear()


async def run():
    from bleak import BleakScanner, BleakClient   # imported here so --no-ble works without it

    loop = asyncio.get_running_loop()
    tasks = set()

    def spawn(coro):
        task = loop.create_task(coro)
        tasks.add(task)
        task.add_done_callback(tasks.discard)

    bluetooth_off = False
    while True:
        if not bluetooth_off:                    # keep showing "Bluetooth is off" until a scan works
            await server.submit("set_bluetooth", {"status": "scanning"})
        print(f"[control] searching for {DEVICE_NAME}...")
        try:
            device = await BleakScanner.find_device_by_name(DEVICE_NAME, timeout=15.0)
        except Exception as error:               # Bluetooth turned off, no adapter, permission, ...
            reason = getattr(error, "args", [str(error)])[0]
            log.warning("cannot scan for the remote: %s", reason)
            bluetooth_off = True
            await server.submit("set_bluetooth", {"status": "off"})
            await _wait_or_retry(asyncio.Event(), 5)     # the app keeps running; try again shortly
            continue
        if bluetooth_off:
            bluetooth_off = False
        if device is None:
            print("[control] remote not found, retrying")
            await _wait_or_retry(asyncio.Event(), 2)
            continue

        buffer = bytearray()
        lost = asyncio.Event()
        connected_at = loop.time()

        def on_data(_sender, data):
            buffer.extend(data)
            while b"\n" in buffer:                      # messages can arrive in pieces
                i = buffer.index(b"\n")
                text = bytes(buffer[:i]).decode("utf-8", errors="replace")
                del buffer[:i + 1]
                parsed = parse_line(text)
                if parsed and loop.time() - connected_at < STARTUP_GRACE:
                    log.info("ignoring %r: remote just connected (start-up messages)", text.strip())
                    continue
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
                sender = make_sender(client) if SEND_STATE_TO_REMOTE else None
                if sender:
                    server.listeners.append(sender)
                    await sender()               # tell the remote what the app currently shows
                try:
                    await _wait_or_retry(lost)   # leaving the block disconnects
                finally:
                    if sender in server.listeners:
                        server.listeners.remove(sender)
        except Exception as error:
            print(f"[control] bluetooth error: {error}")

        await server.submit("set_bluetooth", {"status": "disconnected"})
        await _wait_or_retry(asyncio.Event(), 2)
