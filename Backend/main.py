"""Start the Backend:  pixi run --environment shared python Backend/main.py

Options:
  --no-ble    run without the Bluetooth remote (handy for UI/Audio development)
  --no-audio  do not load the audio engine (no sound; the counter and buttons still follow the state)
  --no-web    do not start the HTML UI's local link (only for Tkinter testing)
  --verbose   also show raw events and high-frequency requests (measure updates)
  --quiet     only show warnings and errors

Everything is also written to  <data folder>/backend.log  (default: MusicData/backend.log
when started through Pixi).
"""
import asyncio
import logging
import logging.handlers
import sys
import threading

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

    # Anything that goes wrong without being caught (any thread, any background task) is written to the
    # log with its full traceback, so a one-off error such as "maximum recursion depth exceeded" can be traced.
    crash = logging.getLogger("crash")
    sys.excepthook = lambda kind, value, tb: crash.error("uncaught error", exc_info=(kind, value, tb))
    threading.excepthook = lambda a: crash.error("uncaught error in thread %s", getattr(a.thread, "name", "?"),
                                                 exc_info=(a.exc_type, a.exc_value, a.exc_traceback))


async def main(ble=None, web=None):
    """Run the Backend. The desktop app (UI/app.py) calls this in a background thread."""
    ble = ("--no-ble" not in sys.argv) if ble is None else ble
    web = ("--no-web" not in sys.argv) if web is None else web
    log = logging.getLogger("main")
    asyncio.get_running_loop().set_exception_handler(
        lambda _loop, ctx: logging.getLogger("crash").error(
            "%s", ctx.get("message", "error in a background task"), exc_info=ctx.get("exception")))
    srv = await server.start()
    if "--no-audio" not in sys.argv:
        try:
            import audio_service
            audio_service.start()
        except Exception:                        # never let audio problems stop the app from opening
            log.exception("audio could not start; running without sound")
    if web:
        import web_gateway
        await web_gateway.start()
    if ble:
        try:
            import control_bridge
            await control_bridge.run()
        except Exception:                        # the remote is optional: never take the app down
            log.exception("the Bluetooth remote stopped working; the app keeps running without it")
            await asyncio.Event().wait()
    else:
        log.info("running without Bluetooth")
        await asyncio.Event().wait()
    srv.close()


if __name__ == "__main__":
    setup_logging()
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        logging.getLogger("main").info("stopped")
