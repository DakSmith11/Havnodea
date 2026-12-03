"""Single source of truth for the application state.

Only the Backend process changes this. Every other module sends a REQUEST
(by name) and receives the resulting change as an EVENT.
"""
import copy

PARTS = ("S", "A", "T", "B", "P")

state = {
    # Linked info for the selected piece
    "piece_id": None,
    "input_path": None,        # image/PDF the user picked
    "omr_output_path": None,   # where homr wrote its output
    "parse_path": None,        # where the parser wrote its structure
    "synth_path": None,        # where the synthesizer wrote its audio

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


def snapshot():
    """A full copy of the state, sent to every module when it connects."""
    return copy.deepcopy(state)


def _to_measure(value):
    try:
        n = int(value)
    except (TypeError, ValueError):
        return None
    return n if n >= 0 else None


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
        # partial updates allowed, e.g. {"S": false}
        for part, value in data.items():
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
        # User asked to jump: remember it AND move the playhead there.
        m = _to_measure(data.get("measure"))
        if m is not None:
            state["selected_measure"] = m
            state["current_measure"] = m
            changes["selected_measure"] = m
            changes["current_measure"] = m

    elif name == "set_current_measure":
        # Audio reports progress while playing
        m = _to_measure(data.get("measure"))
        if m is not None:
            state["current_measure"] = m
            changes["current_measure"] = m

    elif name == "set_piece":
        state.update(
            piece_id=data.get("piece_id"),
            input_path=data.get("input_path"),
            omr_output_path=None, parse_path=None, synth_path=None,
            omr_done=False, parsing_done=False, synth_done=False,
            current_measure=0, selected_measure=0,
        )
        for key in ("piece_id", "input_path", "omr_output_path", "parse_path",
                    "synth_path", "omr_done", "parsing_done", "synth_done",
                    "current_measure", "selected_measure"):
            changes[key] = state[key]

    elif name in ("omr_done", "parsing_done", "synth_done"):
        path_key = {"omr_done": "omr_output_path",
                    "parsing_done": "parse_path",
                    "synth_done": "synth_path"}[name]
        state[name] = True
        changes[name] = True
        if data.get("path"):
            state[path_key] = data["path"]
            changes[path_key] = data["path"]

    elif name == "set_bluetooth":
        state["bluetooth"] = data.get("status", "disconnected")
        changes["bluetooth"] = state["bluetooth"]

    else:
        print(f"[state] unknown request: {name}")

    return changes
