
import asyncio
from bleak import BleakScanner, BleakClient

# HM-10 Bluetooth UART characteristic
HM10_CHARACTERISTIC = "0000ffe1-0000-1000-8000-00805f9b34fb"

# Stores incomplete messages between Bluetooth notifications
message_buffer = bytearray()


def receive_data(sender, data):
    message_buffer.extend(data)

    # Each Teensy command ends with a newline
    while b"\n" in message_buffer:
        newline_index = message_buffer.index(b"\n")

        message = bytes(message_buffer[:newline_index])
        del message_buffer[:newline_index + 1]

        command = message.decode("utf-8", errors="replace").strip()

        if command:
            print(f"BLUETOOTH RECEIVED: {command}")


async def main():
    print("Searching for DSD TECH...")

    device = await BleakScanner.find_device_by_name(
        "DSD TECH",
        timeout=15.0
    )

    if device is None:
        print("HM-10 not found.")
        return

    print("HM-10 found! Connecting...")

    try:
        async with BleakClient(
            device,
            winrt={"use_cached_services": False}
        ) as client:
            print("Bluetooth connected!")

            await client.start_notify(
                HM10_CHARACTERISTIC,
                receive_data
            )

            print("Listening for Teensy commands...")
            print("Press your physical buttons.")
            print("Press Ctrl+C to stop.")

            await asyncio.Event().wait()

    except Exception as error:
        print("Bluetooth error:", error)


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        print("\nBluetooth receiver stopped.")
