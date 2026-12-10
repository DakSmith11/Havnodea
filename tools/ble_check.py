"""Tests the Bluetooth remote ON ITS OWN, without the app. Close the Havnodea app first
(the HM-10 only allows one connection at a time).

Run it with:  pixi run -e shared ble-check
Then press buttons on the remote. Everything that arrives is printed exactly as received.

Reading the result:
  - Lines such as  VOICE:S:ON  appear            -> the remote works; the problem is in the app.
  - Connects, but nothing ever appears           -> the remote is not transmitting: check the Teensy -> HM-10
                                                    wiring (Teensy TX1 -> HM-10 RX), 9600 baud on both, and
                                                    that the Teensy runs the Serial1.println(...) firmware.
  - Odd characters / question marks              -> baud rate mismatch between the Teensy and the HM-10.
  - Cannot find "DSD TECH"                       -> the remote is off, already connected to a phone, or
                                                    out of range.
Options:  --seconds 60   how long to listen        --name "DSD TECH"   device name
          --write        also send one test line to the remote (it shows up in the Teensy's USB serial monitor)
"""
import argparse
import asyncio
import time

HM10_CHARACTERISTIC = "0000ffe1-0000-1000-8000-00805f9b34fb"


async def main(name, seconds, write):
    from bleak import BleakClient, BleakScanner

    print(f"Searching for {name!r} (15 s)...")
    device = await BleakScanner.find_device_by_name(name, timeout=15.0)
    if device is None:
        print("NOT FOUND. Is the remote powered, in range, and not connected to a phone or the app?")
        return
    print(f"Found {device.name} ({device.address}). Connecting...")
    started = time.monotonic()
    total = {"chunks": 0, "bytes": 0}

    def on_data(_sender, data):
        total["chunks"] += 1
        total["bytes"] += len(data)
        print(f"  +{time.monotonic() - started:6.1f}s  {len(data):2d} bytes  {ascii(bytes(data))}")

    async with BleakClient(device) as client:
        print("Connected. Services and characteristics:")
        channel = None
        for service in client.services:
            for char in service.characteristics:
                print(f"  {char.uuid}  {','.join(char.properties)}")
                if char.uuid == HM10_CHARACTERISTIC:
                    channel = char
        if channel is None:
            print("This device has no ffe1 characteristic, so it does not look like an HM-10.")
            return
        if "notify" not in channel.properties:
            print("ffe1 cannot notify; the app would never hear anything from it.")
        await client.start_notify(HM10_CHARACTERISTIC, on_data)
        print(f"Listening for {seconds} s. Press buttons on the remote now...")
        if write:
            await client.write_gatt_char(HM10_CHARACTERISTIC, b"STATE:S=1,A=1,T=1,B=1,PLAY=0\n", response=False)
            print("Sent a test STATE line to the remote.")
        await asyncio.sleep(seconds)
    print(f"\nDone. Received {total['chunks']} message chunk(s), {total['bytes']} byte(s).")
    if total["chunks"] == 0:
        print("Nothing arrived: the Bluetooth link works but the remote is not sending (see the notes at the top of this file).")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--name", default="DSD TECH")
    parser.add_argument("--seconds", type=int, default=60)
    parser.add_argument("--write", action="store_true")
    args = parser.parse_args()
    asyncio.run(main(args.name, args.seconds, args.write))
