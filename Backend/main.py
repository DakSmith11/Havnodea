"""Start the Backend:  pixi run --environment shared python Backend/main.py
Add --no-ble to run without the remote (handy for UI/Audio development)."""
import asyncio
import sys

import server


async def main():
    srv = await server.start()
    if "--no-ble" in sys.argv:
        print("[main] running without Bluetooth")
        await asyncio.Event().wait()
    else:
        import control_bridge
        await control_bridge.run()
    srv.close()


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        print("\n[main] stopped")
