"""The piece library: one SQLite file that remembers every sheet music file
the app has seen, where its homr output lives, and whether OMR finished.

The database file is created automatically the first time anything is saved:
    <MUSIC_READER_DATA or your home folder/MusicReader>/library.db
Each piece also gets its own folder for outputs:
    .../pieces/<piece_id>/
"""
import hashlib
import logging
import os
import sqlite3
from contextlib import contextmanager
from pathlib import Path

log = logging.getLogger("library")

DATA_DIR = Path(os.environ.get("MUSIC_READER_DATA", Path.home() / "MusicReader"))
DB_PATH = DATA_DIR / "library.db"

_SCHEMA = """
CREATE TABLE IF NOT EXISTS pieces (
    piece_id        TEXT PRIMARY KEY,           -- hash of the file's contents
    display_name    TEXT NOT NULL,
    input_path      TEXT NOT NULL,              -- image the user picked
    omr_output_path TEXT,                       -- MusicXML written by homr
    omr_done        INTEGER NOT NULL DEFAULT 0,
    added           TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
);
"""
# Older databases may still have parse/synth columns. They are harmless and ignored.

_EDITABLE = ("display_name", "input_path", "omr_output_path", "omr_done")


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
    d = {k: row[k] for k in ("piece_id", "display_name", "input_path", "omr_output_path", "omr_done")}
    d["omr_done"] = bool(d["omr_done"])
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
    log.info("added piece %s (%s)", piece_id, display_name)
    return get_piece(piece_id)


def update_piece(piece_id, **fields):
    fields = {k: (int(v) if isinstance(v, bool) else v)
              for k, v in fields.items() if k in _EDITABLE}
    if not fields:
        return
    sets = ", ".join(f"{k} = ?" for k in fields)
    with _db() as conn:
        conn.execute(f"UPDATE pieces SET {sets} WHERE piece_id = ?", (*fields.values(), piece_id))
    log.info("saved piece %s: %s", piece_id, fields)


def search(text=""):
    with _db() as conn:
        rows = conn.execute(
            "SELECT * FROM pieces WHERE display_name LIKE ? ORDER BY added DESC",
            (f"%{text}%",)).fetchall()
    return [_to_dict(r) for r in rows]
