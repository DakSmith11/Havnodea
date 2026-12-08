"""Start the Backend:  pixi run --environment shared python Backend/main.py

Options:
  --no-ble    run without the Bluetooth remote (handy for UI/Audio development)
  --verbose   also show raw events and high-frequency requests (measure updates)
  --quiet     only show warnings and errors

Everything is also written to  <data folder>/backend.log  (default: MusicData/backend.log
when started through Pixi).
"""
import asyncio
import logging
import logging.handlers
import sys

import library
import server


def setup_logging():
    level = logging.DEBUG if "--verbose" in sys.argv else (
        logging.WARNING if "--quiet" in sys.argv else logging.INFO)
    fmt = logging.Formatter("%(asctime)s.%(msecs)03d %(name)-8s %(message)s", "%H:%M:%S")

    console = logging.StreamHandler(sys.stdout)
    console.setFormatter(fmt)
    handlers = [console]
    try:
        library.DATA_DIR.mkdir(parents=True, exist_ok=True)
        file_handler = logging.handlers.RotatingFileHandler(
            library.DATA_DIR / "backend.log", maxBytes=1_000_000, backupCount=2, encoding="utf-8")
        file_handler.setFormatter(fmt)
        handlers.append(file_handler)
    except OSError as error:
        print(f"(could not open the log file: {error})")

    logging.basicConfig(level=level, handlers=handlers, force=True)


async def main():
    log = logging.getLogger("main")
    srv = await server.start()
    if "--no-ble" in sys.argv:
        log.info("running without Bluetooth")
        await asyncio.Event().wait()
    else:
        import control_bridge
        await control_bridge.run()
    srv.close()


if __name__ == "__main__":
    setup_logging()
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        logging.getLogger("main").info("stopped")
