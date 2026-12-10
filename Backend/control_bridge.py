"""Reads the HM-10 Bluetooth remote and turns its text lines into requests.

The remote can only SEND, so every message is treated as a TOGGLE:
  VOICE:S:ON               -> flip soprano   (same for A, T, B). The voice buttons send ON when
                              pressed and OFF when released, so only ON counts; OFF is ignored
                              (otherwise one press would flip twice and change nothing).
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
SILENCE_HINT = 20        # seconds connected without a single byte before we print a troubleshooting hint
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
    """The whole state the remote might show, as one short line, e.g. 'STATE:S=1,A=1,T=0,B=1,PLAY=0'."""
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


def _find_channel(client):
    """The HM-10's data characteristic (ffe1). If it is missing or can't notify, say so and pick one that can."""
    try:
        services = client.services
        wanted = services.get_characteristic(HM10_CHARACTERISTIC)
        if wanted is not None and ("notify" in wanted.properties or "indicate" in wanted.properties):
            return HM10_CHARACTERISTIC
        for service in services:
            for char in service.characteristics:
                if "notify" in char.properties or "indicate" in char.properties:
                    if char.uuid != "00002a05-0000-1000-8000-00805f9b34fb":     # skip "Service Changed"
                        log.warning("characteristic %s cannot notify; listening on %s instead",
                                    HM10_CHARACTERISTIC, char.uuid)
                        return char.uuid
    except Exception as error:
        log.warning("could not inspect the remote's services (%s)", error)
    return HM10_CHARACTERISTIC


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
        heard = {"chunks": 0, "bytes": 0}

        def handle_text(text):
            parsed = parse_line(text)
            if parsed and loop.time() - connected_at < STARTUP_GRACE:
                log.info("ignoring %r: remote just connected (start-up messages)", text.strip())
                return
            print(f"[control] {ascii(text.strip())} -> {parsed}")
            if parsed:
                asyncio.run_coroutine_threadsafe(server.submit(*parsed), loop)

        def on_data(_sender, data):
            # Bleak may call this from another thread and swallows any error raised in here, so keep
            # everything inside try/except and always show what arrived BEFORE interpreting it.
            try:
                heard["chunks"] += 1
                heard["bytes"] += len(data)
                shown = ascii(bytes(data[:80])) + (" ..." if len(data) > 80 else "")
                print(f"[control] received {len(data)} bytes: {shown}")
                buffer.extend(data)
                if len(buffer) > 4096:                  # no newline ever arrives (wrong baud rate?): don't grow forever
                    log.warning("remote sent 4096 bytes without a line break; dropping them "
                                "(check the HM-10 / Teensy baud rate, both 9600)")
                    buffer.clear()
                while b"\n" in buffer:                  # messages can arrive in pieces
                    i = buffer.index(b"\n")
                    text = bytes(buffer[:i]).decode("utf-8", errors="replace")
                    del buffer[:i + 1]
                    handle_text(text)
            except Exception:
                log.exception("could not handle data from the remote")

        async def silence_watch():
            await asyncio.sleep(SILENCE_HINT)
            if heard["chunks"] == 0:
                print(f"[control] connected for {SILENCE_HINT}s but NOTHING has arrived from the remote. "
                      "The app is listening correctly; check the remote side (Teensy -> HM-10 wiring, "
                      "baud rate, firmware). Run  pixi run -e shared ble-check  to test the link on its own.")

        try:
            async with BleakClient(
                device,
                disconnected_callback=lambda _c: loop.call_soon_threadsafe(lost.set),
                winrt={"use_cached_services": False},
            ) as client:
                channel = _find_channel(client)
                await client.start_notify(channel, on_data)
                await server.submit("set_bluetooth", {"status": "connected"})
                print(f"[control] connected (listening on {channel})")
                watcher = loop.create_task(silence_watch())
                sender = make_sender(client) if SEND_STATE_TO_REMOTE else None
                if sender:
                    server.listeners.append(sender)
                    await sender()               # tell the remote what the app currently shows
                try:
                    await _wait_or_retry(lost)   # leaving the block disconnects
                finally:
                    watcher.cancel()
                    if sender in server.listeners:
                        server.listeners.remove(sender)
                    print(f"[control] remote link ended; received {heard['chunks']} message(s), "
                          f"{heard['bytes']} byte(s) this time")
        except Exception as error:
            print(f"[control] bluetooth error: {error!r}")

        await server.submit("set_bluetooth", {"status": "disconnected"})
        await _wait_or_retry(asyncio.Event(), 2)
