"""Single source of truth for the application state.

Only the Backend process changes this. Every other module sends a REQUEST
(by name) and receives the resulting change as an EVENT.
"""
import copy
from pathlib import Path

import library

PARTS = ("S", "A", "T", "B", "P")

state = {
    # Linked info for the selected piece (mirrors one row of the library database)
    "piece_id": None,
    "display_name": None,
    "input_path": None,        # image/PDF the user picked
    "piece_dir": None,         # folder where ALL outputs for this piece go
    "omr_output_path": None,   # written by hOMR
    "parse_path": None,        # written by the Parser
    "synth_path": None,        # written by the Synthesizer

    # Done bits
    "omr_done": False,
    "parsing_done": False,
    "synth_done": False,

    # Live controls
    "filters": {p: True for p in PARTS},
    "is_playing": False,
    "current_measure": 0,      # advances as the piece plays (Audio writes this)
    "selected_measure": 0,     # last measure the user asked to go to ("go-back" target)

    # Remote
    "bluetooth": "disconnected",   # disconnected / scanning / connected
}

_PIECE_KEYS = ("piece_id", "display_name", "input_path", "piece_dir", "omr_output_path",
               "parse_path", "synth_path", "omr_done", "parsing_done", "synth_done",
               "current_measure", "selected_measure")


def snapshot():
    """A full copy of the state, sent to every module when it connects."""
    return copy.deepcopy(state)


def _to_measure(value):
    try:
        n = int(value)
    except (TypeError, ValueError):
        return None
    return n if n >= 0 else None


def _load_piece(record):
    """Make a library record the current piece. Returns the changed fields."""
    state.update(
        piece_id=record["piece_id"], display_name=record["display_name"],
        input_path=record["input_path"], piece_dir=record["piece_dir"],
        omr_output_path=record["omr_output_path"], parse_path=record["parse_path"],
        synth_path=record["synth_path"], omr_done=record["omr_done"],
        parsing_done=record["parsing_done"], synth_done=record["synth_done"],
        current_measure=0, selected_measure=0,
    )
    return {k: state[k] for k in _PIECE_KEYS}


def apply(name, data=None):
    """Apply one request. Returns a dict of ONLY the fields that changed."""
    data = data or {}
    changes = {}

    if name == "toggle_filter":
        part = data.get("part")
        if part in PARTS:
            state["filters"][part] = not state["filters"][part]
            changes["filters"] = dict(state["filters"])

    elif name == "set_filters":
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
        if m is not None:
            state["selected_measure"] = m
            state["current_measure"] = m
            changes["selected_measure"] = m
            changes["current_measure"] = m

    elif name == "set_current_measure":
        m = _to_measure(data.get("measure"))
        if m is not None:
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
                library.update_piece(piece_id, input_path=str(path))
                record["input_path"] = str(path)
            changes = _load_piece(record)
        else:
            print(f"[state] set_piece: file not found: {path}")

    elif name == "open_piece":
        # UI picked an entry from the library list
        record = library.get_piece(data.get("piece_id"))
        if record:
            changes = _load_piece(record)

    elif name in ("omr_done", "parsing_done", "synth_done"):
        path_key = {"omr_done": "omr_output_path",
                    "parsing_done": "parse_path",
                    "synth_done": "synth_path"}[name]
        pid = data.get("piece_id") or state["piece_id"]     # always save to the database...
        fields = {name: True}
        if data.get("path"):
            fields[path_key] = data["path"]
        if pid:
            library.update_piece(pid, **fields)
        if pid == state["piece_id"]:                        # ...but only touch live state if it's current
            for key, value in fields.items():
                state[key] = value
                changes[key] = value

    elif name == "set_bluetooth":
        state["bluetooth"] = data.get("status", "disconnected")
        changes["bluetooth"] = state["bluetooth"]

    else:
        print(f"[state] unknown request: {name}")

    return changes
