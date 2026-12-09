"""Single source of truth for the application state.

Only the Backend process changes this. Every other module sends a REQUEST
(by name) and receives the resulting change as an EVENT.
"""
import copy
import logging
import xml.etree.ElementTree as ET
from pathlib import Path

import library

log = logging.getLogger("state")

PARTS = ("S", "A", "T", "B")


class Rejected(Exception):
    """A request that is valid but not allowed right now. The message is shown to the user."""


# Nothing here may happen until the current piece has finished reading (OMR)
_NEEDS_PIECE = {"toggle_filter", "set_filters", "toggle_playing", "set_playing",
                "go_to_measure", "next_measure", "set_current_measure"}

state = {
    # Piece info (mirrors one row of the library database)
    "piece_id": None,
    "display_name": None,
    "input_path": None,        # image the user picked
    "piece_dir": None,         # folder where ALL outputs for this piece go
    "omr_output_path": None,   # MusicXML written by homr (Audio loads this directly)
    "omr_done": False,
    "measure_count": 0,        # how many measures the piece has (0 = not known yet)

    # Live controls
    "filters": {p: True for p in PARTS},
    "is_playing": False,
    "audio": "off",            # "off" (no engine) | "loading" | "ready" | "failed"  (set by audio_service)
    "volume": 80,              # 0-100, set from Settings (Audio applies it)
    "current_measure": 0,      # advances as the piece plays (Audio writes this)
    "selected_measure": 0,     # last measure the user asked to go to ("go-back" target)

    # Remote
    "bluetooth": "disconnected",   # disconnected / scanning / connected
}

_PIECE_KEYS = ("piece_id", "display_name", "input_path", "piece_dir", "omr_output_path",
               "omr_done", "measure_count", "current_measure", "selected_measure")


def snapshot():
    """A full copy of the state, sent to every module when it connects."""
    return copy.deepcopy(state)


def _to_measure(value):
    try:
        n = int(value)
    except (TypeError, ValueError):
        return None
    return n if n >= 0 else None


def count_measures(path):
    """Number of measures in a MusicXML file (taken from its first part). 0 if it can't be read."""
    try:
        root = ET.parse(path).getroot()
        part = next(el for el in root.iter() if el.tag.split("}")[-1] == "part")
        return sum(1 for el in part if el.tag.split("}")[-1] == "measure")
    except (OSError, ET.ParseError, StopIteration) as error:
        log.warning("could not count measures in %r: %s", path, error)
        return 0


def _load_piece(record):
    """Make a library record the current piece. Returns the changed fields."""
    state.update(
        piece_id=record["piece_id"], display_name=record["display_name"],
        input_path=record["input_path"], piece_dir=record["piece_dir"],
        omr_output_path=record["omr_output_path"], omr_done=record["omr_done"],
        measure_count=count_measures(record["omr_output_path"]) if record["omr_done"] else 0,
        current_measure=0, selected_measure=0, is_playing=False, audio="off",
    )
    return {k: state[k] for k in _PIECE_KEYS}


def apply(name, data=None):
    """Apply one request. Returns a dict of ONLY the fields that changed.
    Bad input is logged as a warning and changes nothing."""
    data = data or {}
    changes = {}

    if name in _NEEDS_PIECE and not state["omr_done"]:
        raise Rejected("Add sheet music and wait for it to finish reading first.")

    if name == "toggle_filter":
        part = data.get("part")
        if part in PARTS:
            state["filters"][part] = not state["filters"][part]
            changes["filters"] = dict(state["filters"])
        else:
            log.warning("toggle_filter rejected: unknown part %r (use one of %s)", part, PARTS)

    elif name == "set_filters":
        unknown = [p for p in data if p not in PARTS]
        if unknown:
            log.warning("set_filters: ignoring unknown parts %s", unknown)
        for part, value in data.items():          # partial updates allowed
            if part in PARTS:
                state["filters"][part] = bool(value)
        changes["filters"] = dict(state["filters"])

    elif name == "toggle_playing":
        state["is_playing"] = not state["is_playing"]
        changes["is_playing"] = state["is_playing"]

    elif name == "set_playing":
        state["is_playing"] = bool(data.get("value"))
        changes["is_playing"] = state["is_playing"]

    elif name == "go_to_measure":
        m = _to_measure(data.get("measure"))
        count = state["measure_count"]
        if m is None or m < 1:
            raise Rejected(f"{data.get('measure')!r} is not a measure number.")
        elif count and m > count:
            raise Rejected(f"Measure {m} does not exist. This piece has measures 1 to {count}.")
        else:
            state["selected_measure"] = m
            state["current_measure"] = m
            changes["selected_measure"] = m
            changes["current_measure"] = m

    elif name == "next_measure":                 # skip button (UI or remote): one measure forward
        m = state["current_measure"] + 1
        if state["measure_count"] and m > state["measure_count"]:
            raise Rejected(f"Already at the last measure ({state['measure_count']}).")
        state["selected_measure"] = m
        state["current_measure"] = m
        changes["selected_measure"] = m
        changes["current_measure"] = m

    elif name == "set_current_measure":
        m = _to_measure(data.get("measure"))
        if m is None:
            log.warning("set_current_measure rejected: %r", data.get("measure"))
        else:
            state["current_measure"] = m
            changes["current_measure"] = m

    elif name == "set_piece":
        # UI picked a file. Same contents as a file we already know -> reuse its saved work.
        path = data.get("input_path")
        if path and Path(path).is_file():
            piece_id = library.file_hash(path)
            record = library.get_piece(piece_id)
            if record is None:
                record = library.add_piece(piece_id, Path(path).stem, path)
            else:
                log.info("piece %s is already in the library (omr_done=%s)", piece_id, record["omr_done"])
                library.update_piece(piece_id, input_path=str(path))
                record["input_path"] = str(path)
            changes = _load_piece(record)
        else:
            log.warning("set_piece rejected: file not found: %r", path)

    elif name == "open_piece":
        # UI picked an entry from the library list
        record = library.get_piece(data.get("piece_id"))
        if record:
            changes = _load_piece(record)
        else:
            log.warning("open_piece rejected: unknown piece_id %r", data.get("piece_id"))

    elif name == "omr_done":
        pid = data.get("piece_id") or state["piece_id"]
        if not pid:
            log.warning("omr_done ignored: no piece_id given and no piece is selected")
        else:
            fields = {"omr_done": True}
            if data.get("path"):
                fields["omr_output_path"] = data["path"]
                fields["measure_count"] = count_measures(data["path"])
            library.update_piece(pid, **{k: v for k, v in fields.items() if k != "measure_count"})   # always saved...
            if pid == state["piece_id"]:                   # ...live state only if it is the current piece
                for key, value in fields.items():
                    state[key] = value
                    changes[key] = value
            else:
                log.info("omr_done saved for %s (not the current piece, live state untouched)", pid)

    elif name == "set_volume":
        try:
            volume = max(0, min(100, int(data.get("volume"))))
        except (TypeError, ValueError):
            raise Rejected("Volume must be a number from 0 to 100.")
        state["volume"] = volume
        changes["volume"] = volume

    elif name == "set_audio":                  # only audio_service sends this
        status = data.get("status")
        if status in ("off", "loading", "ready", "failed"):
            state["audio"] = status
            changes["audio"] = status

    elif name == "set_bluetooth":
        state["bluetooth"] = data.get("status", "disconnected")
        changes["bluetooth"] = state["bluetooth"]

    else:
        log.warning("unknown request %r", name)

    return changes
