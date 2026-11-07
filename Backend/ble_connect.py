
import asyncio
from bleak import BleakScanner, BleakClient

async def main():
    print("Searching for DSD TECH...")

    device = await BleakScanner.find_device_by_name(
        "DSD TECH",
        timeout=15.0
    )

    if device is None:
        print("HM-10 not found.")
        return

    print("HM-10 found!")
    print("Connecting...")

    try:
        async with BleakClient(device) as client:
            print("Bluetooth connected!")
            print("Connected:", client.is_connected)

            print("\nAvailable Bluetooth services:")

            for service in client.services:
                print(f"Service: {service.uuid}")

                for characteristic in service.characteristics:
                    print(
                        f"  Characteristic: {characteristic.uuid}"
                    )
                    print(
                        f"  Properties: {characteristic.properties}"
                    )

            print("\nKeeping connection open for 15 seconds...")
            await asyncio.sleep(15)

        print("\nBluetooth disconnected after test.")

    except Exception as error:
        print("Bluetooth connection failed:", error)

asyncio.run(main())
