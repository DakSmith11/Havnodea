"""Plays the music. The Backend owns the state; this module makes the audio engine follow it.

What it does
  * When a piece has been read (OMR done) it splits the MusicXML into S/A/T/B parts (voices.py),
    loads that into the C++ engine (music_engine), and tells the engine which parts belong to
    which button.
  * It then follows the state: play/pause, jump to a measure, filter buttons, volume.
  * It sends the sound to the computer's DEFAULT output device (whatever Windows/macOS is set to).
    If there is no sound library or no output device it still keeps time (silently), so the
    measure counter and play/pause keep working. The terminal says so.
  * It reports the measure that is playing back to the Backend ("set_current_measure").

How the sound flows
  engine.read_audio()  ->  a small queue  ->  the sound card
  A feeder thread fills the queue a little ahead of time. The sound card callback only takes from
  the queue, so it never waits on the engine (the engine docs ask for this).

Everything about the engine is guarded: if music_engine is not built, the app still runs
(state "audio": "off") and says how to build it.
"""
import asyncio
import bisect
import logging
import queue
import threading
import time
from pathlib import Path

import server
import state
import voices

log = logging.getLogger("audio")

BLOCK = 1024                  # frames per block (about 23 ms at 44.1 kHz)
QUEUE_BLOCKS = 8              # about 0.2 s of sound is kept ready
GROUP_OF = {"S": "Soprano", "A": "Alto", "T": "Tenor", "B": "Bass"}

try:
    import music_engine
except ImportError as error:                              # not built yet
    music_engine = None
    _engine_problem = f"{error}. Run:  pixi run -e shared build-audio"
else:
    _engine_problem = None

try:
    import numpy as np
except ImportError:                                       # numpy ships with homr, so this is rare
    np = None


# ------------------------------------------------------------------ sound output
class SoundCardOutput:
    """Sends blocks to the system default output device through the 'sounddevice' library."""

    def __init__(self, source, samplerate):
        import sounddevice
        self.stream = sounddevice.OutputStream(
            samplerate=samplerate, channels=1, dtype="float32", blocksize=BLOCK,
            callback=self._callback)                       # device=None means the system default
        self.source = source
        self.name = sounddevice.query_devices(kind="output")["name"]

    def _callback(self, outdata, frames, _time, _status):
        data = self.source.take(frames)
        outdata[:, 0] = data

    def start(self):
        self.stream.start()

    def close(self):
        self.stream.stop()
        self.stream.close()


class SilentOutput:
    """Keeps real-time pace without making sound (no sound library or no output device)."""
    speed = 1.0                                           # tests raise this to run faster

    def __init__(self, source, samplerate):
        self.source, self.rate, self.name = source, samplerate, "none (silent)"
        self._run = False

    def start(self):
        self._run = True
        threading.Thread(target=self._loop, daemon=True, name="silent-output").start()

    def _loop(self):
        step = BLOCK / self.rate / self.speed
        next_time = time.monotonic()
        while self._run:
            self.source.take(BLOCK)
            next_time += step
            time.sleep(max(0.0, next_time - time.monotonic()))

    def close(self):
        self._run = False


# ------------------------------------------------------------------ the service
class AudioService:
    def __init__(self, loop, output_factory=None):
        self.loop = loop
        self.session = music_engine.NativeSession()
        self.rate = 44100
        self.loaded_piece = None                          # piece_id that is in the engine
        self.cue_starts = []                              # start sample of each performed measure
        self.cue_numbers = []                             # written measure number of each
        self.output = None
        self.output_factory = output_factory
        self.lock = threading.RLock()                     # protects calls into the engine (can be held for seconds)
        self.qlock = threading.Lock()                     # protects only the queue; held for microseconds,
                                                          # so the sound card callback never waits on the engine
        # lock order, when both are needed: self.lock first, then self.qlock
        self.blocks = queue.Queue(maxsize=QUEUE_BLOCKS)
        self.queued_frames = 0
        self.leftover = np.zeros(0, dtype="float32")
        self.playing = threading.Event()                  # set while the engine should be producing sound
        self.last_measure = None
        self.ended = False
        self.generation = 0                               # bumped by every load so old jobs can be dropped
        self.stop = False
        threading.Thread(target=self._feeder, daemon=True, name="audio-feeder").start()

    # ---------------------------------------------------------- hooked into the Backend
    async def on_request(self, name, data, changes):
        if name in ("set_piece", "open_piece", "omr_done"):
            await self._piece_may_have_changed()
        elif name in ("toggle_playing", "set_playing"):
            self._apply_playing()
        elif name in ("go_to_measure", "next_measure"):
            self._seek(state.state["selected_measure"])
        elif name in ("toggle_filter", "set_filters"):
            self._apply_filters()
        elif name == "set_volume":
            self._apply_volume()

    async def _piece_may_have_changed(self):
        s = state.state
        if s["piece_id"] != self.loaded_piece:
            self._unload()
        if s["omr_done"] and s["omr_output_path"] and s["piece_id"] != self.loaded_piece \
                and s["audio"] != "loading":
            self.generation += 1
            await server.submit("set_audio", {"status": "loading"}, source="audio")   # before anyone sees "ready"
            asyncio.ensure_future(self._load(s["piece_id"], s["omr_output_path"], s["piece_dir"],
                                             self.generation))

    # ---------------------------------------------------------- loading a piece
    async def _load(self, piece_id, xml_path, piece_dir, generation):
        try:
            result = await self.loop.run_in_executor(None, self._load_blocking, xml_path, piece_dir)
        except Exception as error:
            message = str(error) or error.__class__.__name__
            log.error("could not prepare %s for playback: %s", piece_id, message)
            await server.submit("set_audio", {"status": "failed"}, source="audio")
            await server.broadcast("request_rejected", {
                "name": "audio", "reason": f"Could not prepare this piece for playback: {message}"})
            return
        if generation != self.generation or state.state["piece_id"] != piece_id:
            log.info("piece changed while loading, dropping the result")
            return
        self.loaded_piece = piece_id
        self.cue_starts, self.cue_numbers = result
        self._apply_filters()
        self._apply_volume()
        self.last_measure = None
        self._ensure_output()
        await server.submit("set_audio", {"status": "ready"}, source="audio")
        if state.state["is_playing"]:                     # the user pressed play while it was loading
            self._apply_playing()

    def _load_blocking(self, xml_path, piece_dir):
        """Runs in a worker thread (loading can take a few seconds)."""
        out = Path(piece_dir) / "voices.musicxml"
        mapping, report = voices.split_voices(xml_path, out)
        try:                                              # a plain-text copy next to the piece, easy to read
            (Path(piece_dir) / "voices_report.txt").write_text("\n".join(report) + "\n", encoding="utf-8")
        except OSError:
            pass
        with self.lock:
            self._clear_queue()
            self.session.load_musicxml(str(out))
            assignments = []
            for key in self.session.channels():
                if key.part_id not in mapping:
                    raise RuntimeError(f"unexpected channel {key.part_id}")
                item = music_engine.ChannelAssignment()
                item.key = key
                item.groups = [getattr(music_engine.ChoirGroup, GROUP_OF[g]) for g in mapping[key.part_id]]
                assignments.append(item)
            self.session.configure_filters(assignments)
            status = self.session.status()
            self.rate = int(status["sample_rate"])
            cues = self.session.measure_cues()
            log.info("loaded %s: %d channels, %.1f s, %d measures", Path(xml_path).name,
                     len(assignments), status["total_samples"] / self.rate, len(cues))
            return [c.start_sample for c in cues], [c.measure_number for c in cues]

    def _unload(self):
        with self.lock:
            self.playing.clear()
            self._clear_queue()
            if self.loaded_piece is not None:
                self.session.unload()
            self.loaded_piece = None
            self.cue_starts, self.cue_numbers, self.last_measure = [], [], None

    def _ensure_output(self):
        if self.output:
            return
        factory = self.output_factory
        try:
            self.output = (factory or SoundCardOutput)(self, self.rate)
            self.output.start()
            log.info("sound output: %s at %d Hz", self.output.name, self.rate)
        except Exception as error:
            log.warning("no sound output (%s). Continuing silently; the counter and buttons still work.", error)
            self.output = SilentOutput(self, self.rate)
            self.output.start()

    # ---------------------------------------------------------- following the state
    def _ready(self):
        return self.loaded_piece is not None and self.loaded_piece == state.state["piece_id"]

    def _apply_playing(self):
        if not self._ready():
            return                                        # still loading: _load will call us again
        with self.lock:
            if state.state["is_playing"]:
                self.ended = False
                self.session.play()
                self.playing.set()
                log.info("playing")
            else:
                self._pause_exactly()
                log.info("paused")

    def _pause_exactly(self):
        """Stop now, and rewind by whatever was queued but never heard so nothing is skipped."""
        self.playing.clear()
        if self.ended:                                    # the piece finished by itself: let the tail play out
            return
        self.session.pause()
        position = int(self.session.status()["position_samples"])
        with self.qlock:
            unheard = self.queued_frames + len(self.leftover)
        self._clear_queue()
        self.session.seek_sample(max(0, position - unheard))

    def _seek(self, measure):
        if not self._ready() or not measure:
            return
        with self.lock:
            self._clear_queue()
            try:
                self.session.seek_measure(int(measure))
            except (ValueError, RuntimeError) as error:
                log.warning("cannot go to measure %s: %s", measure, error)
                return
            self.ended = False
            self.last_measure = measure
            log.info("moved to measure %s", measure)

    def _apply_filters(self):
        if not self._ready():
            return
        with self.lock:
            for letter, on in state.state["filters"].items():
                self.session.enable_group(getattr(music_engine.ChoirGroup, GROUP_OF[letter]), bool(on))

    def _apply_volume(self):
        if not self._ready():
            return
        with self.lock:
            self.session.set_master_gain(state.state["volume"] / 100.0)

    # ---------------------------------------------------------- the queue between engine and sound card
    def _clear_queue(self):
        with self.qlock:
            while True:
                try:
                    self.blocks.get_nowait()
                except queue.Empty:
                    break
            self.queued_frames = 0
            self.leftover = np.zeros(0, dtype="float32")

    def take(self, frames):
        """Called by the sound card (or the silent clock). Never waits."""
        out = np.zeros(frames, dtype="float32")
        filled = 0
        with self.qlock:
            while filled < frames:
                if len(self.leftover) == 0:
                    try:
                        self.leftover = self.blocks.get_nowait()
                        self.queued_frames -= len(self.leftover)
                    except queue.Empty:
                        break
                n = min(frames - filled, len(self.leftover))
                out[filled:filled + n] = self.leftover[:n]
                self.leftover = self.leftover[n:]
                filled += n
        return out

    def _feeder(self):
        """Keeps the queue full while playing, and reports the measure that is being heard."""
        while not self.stop:
            if not self.playing.wait(0.1) or self.blocks.full():
                time.sleep(0.005)
                continue
            with self.lock:
                if not self.playing.is_set():
                    continue
                consumed, audio = self.session.read_audio(BLOCK)
                status = self.session.status()
                with self.qlock:
                    if len(audio):
                        self.blocks.put_nowait(audio)
                        self.queued_frames += len(audio)
                    unheard = self.queued_frames + len(self.leftover)
                heard = int(status["position_samples"]) - unheard
                finished = status["state"] != 1 and not self.ended
            self._report_measure(heard)
            if finished:
                self.ended = True
                self.playing.clear()
                log.info("reached the end of the piece")
                asyncio.run_coroutine_threadsafe(
                    server.submit("set_playing", {"value": False}, source="audio"), self.loop)

    def _report_measure(self, heard_sample):
        if not self.cue_starts:
            return
        i = bisect.bisect_right(self.cue_starts, max(0, heard_sample)) - 1
        measure = self.cue_numbers[max(0, i)]
        if measure != self.last_measure:
            self.last_measure = measure
            asyncio.run_coroutine_threadsafe(
                server.submit("set_current_measure", {"measure": measure}, source="audio"), self.loop)

    def close(self):
        self.stop = True
        if self.output:
            self.output.close()


# ------------------------------------------------------------------ used by Backend/main.py
_service = None


def start(loop=None, output_factory=None):
    """Create the service and hook it into the Backend. Safe to call when the engine is missing."""
    global _service
    if music_engine is None or np is None:
        log.warning("audio is OFF: %s", _engine_problem or "numpy is missing")
        return None
    loop = loop or asyncio.get_running_loop()
    _service = AudioService(loop, output_factory)
    server.request_listeners.append(_service.on_request)
    log.info("audio engine ready")
    return _service
