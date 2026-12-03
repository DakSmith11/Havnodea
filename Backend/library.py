"""The piece library: one SQLite file that remembers every sheet music file
the app has seen, where its outputs live, and how far processing got.

The database file is created automatically the first time anything is saved:
    <your home folder>/MusicReader/library.db
Each piece also gets its own output folder:
    <your home folder>/MusicReader/pieces/<piece_id>/
"""
import hashlib
import os
import sqlite3
from contextlib import contextmanager
from pathlib import Path

DATA_DIR = Path(os.environ.get("MUSIC_READER_DATA", Path.home() / "MusicReader"))
DB_PATH = DATA_DIR / "library.db"

_SCHEMA = """
CREATE TABLE IF NOT EXISTS pieces (
    piece_id        TEXT PRIMARY KEY,           -- hash of the file's contents
    display_name    TEXT NOT NULL,
    input_path      TEXT NOT NULL,              -- image/PDF the user picked
    omr_output_path TEXT,                       -- written by hOMR
    parse_path      TEXT,                       -- written by the Parser
    synth_path      TEXT,                       -- written by the Synthesizer
    omr_done        INTEGER NOT NULL DEFAULT 0,
    parsing_done    INTEGER NOT NULL DEFAULT 0,
    synth_done      INTEGER NOT NULL DEFAULT 0,
    added           TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
);
"""

_EDITABLE = ("display_name", "input_path", "omr_output_path", "parse_path",
             "synth_path", "omr_done", "parsing_done", "synth_done")


@contextmanager
def _db():
    DATA_DIR.mkdir(parents=True, exist_ok=True)
    conn = sqlite3.connect(DB_PATH)
    conn.row_factory = sqlite3.Row
    try:
        conn.execute(_SCHEMA)          # does nothing if the table already exists
        yield conn
        conn.commit()
    finally:
        conn.close()


def _to_dict(row):
    d = dict(row)
    for key in ("omr_done", "parsing_done", "synth_done"):
        d[key] = bool(d[key])
    d["piece_dir"] = str(piece_dir(d["piece_id"]))
    return d


def file_hash(path):
    """Same file contents -> same id, even if it is renamed or moved."""
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()[:16]


def piece_dir(piece_id):
    folder = DATA_DIR / "pieces" / piece_id
    folder.mkdir(parents=True, exist_ok=True)
    return folder


def get_piece(piece_id):
    with _db() as conn:
        row = conn.execute("SELECT * FROM pieces WHERE piece_id = ?", (piece_id,)).fetchone()
    return _to_dict(row) if row else None


def add_piece(piece_id, display_name, input_path):
    with _db() as conn:
        conn.execute("INSERT INTO pieces (piece_id, display_name, input_path) VALUES (?, ?, ?)",
                     (piece_id, display_name, str(input_path)))
    return get_piece(piece_id)


def update_piece(piece_id, **fields):
    fields = {k: (int(v) if isinstance(v, bool) else v)
              for k, v in fields.items() if k in _EDITABLE}
    if not fields:
        return
    sets = ", ".join(f"{k} = ?" for k in fields)
    with _db() as conn:
        conn.execute(f"UPDATE pieces SET {sets} WHERE piece_id = ?", (*fields.values(), piece_id))


def search(text=""):
    with _db() as conn:
        rows = conn.execute(
            "SELECT * FROM pieces WHERE display_name LIKE ? ORDER BY added DESC",
            (f"%{text}%",)).fetchall()
    return [_to_dict(r) for r in rows]
