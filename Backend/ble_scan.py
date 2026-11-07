
import asyncio
from bleak import BleakScanner

async def main():
    print("Scanning for Bluetooth devices...")

    devices = await BleakScanner.discover(timeout=10.0)

    for device in devices:
        print(f"Device: {device.name} | Address: {device.address}")

    print("Scan complete.")

asyncio.run(main())
