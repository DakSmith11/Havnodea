# Havnodea

An offline desktop app for choral music. You give it a picture of sheet music, it reads the score,
and it plays the parts back. You choose which parts you hear (Soprano, Alto, Tenor, Bass, Piano),
either on screen or with a small Bluetooth remote.

Everything runs on the computer. After the first install, it should not need Wi-Fi.

## Where the project is right now

| Piece | Status |
|---|---|
| Window and buttons (UI) | Working. Buttons, library search, measure box, settings, error messages. |
| Backend (state, library, logging) | Working. Prints every request and every state change. |
| Reading sheet music (homr) | Working for PNG and JPG images. PDFs are not read yet (see Known gaps). |
| Bluetooth remote | Working on the Backend side. Optional: the app runs fine without it. |
| Audio engine (C++) | Builds and loads, but is **not connected to the Backend yet**, so the app makes no sound for now. Play/pause currently only changes the app's state. |

## Quick start (for teammates)

### What you need first
- **Pixi** (installs everything else for you): https://pixi.prefix.dev
- **Windows only:** Microsoft "Build Tools for Visual Studio 2022" with the *Desktop development with C++*
  workload. The C++ audio engine needs it. Pixi cannot install this part.
- **Windows only:** the Edge WebView2 runtime (already on most Windows 10 and 11 machines). The app window uses it.
- Bluetooth is optional. You only need it for the remote.

Restart your terminal after installing Pixi.

### Run it
From the root of the repo:

```bash
pixi install
pixi install -e shared
pixi run -e shared build-audio     # builds the C++ audio engine (do this once, and again if Audio/*.cpp changes)
pixi run -e shared app             # opens the app window
```

Always include `-e shared` when running tasks. Without it Pixi uses an empty default environment
and you will get errors like `No module named 'webview'`.

Useful options (add them after `app`):

```bash
pixi run -e shared app --no-ble      # do not look for the Bluetooth remote at all
pixi run -e shared app --verbose     # show even the very frequent messages in the terminal
pixi run -e shared app --quiet       # only warnings and errors
```

The first time homr reads a picture it may download its models, so do the first run with internet.
We have not yet confirmed that it works fully offline afterwards.

## How it fits together

```
 App window (UI/1020/1020.html, shown by pywebview)
        |   (local link, never leaves the computer)
 Backend/web_gateway.py ----+
                            |
                  Backend/server.py  <-- the Backend: the ONE owner of the app state
                   |        |      |
   Visual/omr_worker.py  Backend/control_bridge.py   Audio (music_engine, not connected yet)
   (runs homr on the image)  (Bluetooth remote)
```

The rule that keeps this simple: **only the Backend changes the state.** The window, the remote and
the OMR worker send *requests* ("toggle soprano", "go to measure 12", "reading finished"). The Backend
decides if the request is allowed, updates the state, and tells everyone what changed.

Requests the Backend refuses (for example, pressing play before the music has been read, or asking
for a measure that does not exist) come back as a red message in the window.

`pixi run -e shared app` starts all of this in one go: the Backend, the OMR worker and the window.

## Folder structure

| Folder / file | What is in it |
|---|---|
| `Backend/` | The Backend (Python). `server.py` (requests and events), `state.py` (what is true right now), `library.py` (saved pieces, SQLite), `web_gateway.py` (link to the window), `control_bridge.py` (Bluetooth remote), `backend_client.py` (helper other programs use to talk to the Backend), `main.py` (starts the Backend). `ble_*.py` are the early Bluetooth experiments. |
| `Visual/` | `omr_worker.py`: waits for a "read this picture" request, runs homr, and reports back. |
| `UI/` | `app.py` starts the whole app. `1020/1020.html` and `1020/ui_link.js` are the real interface. `uimain_test_be.py` is an older Tkinter test window. Other files in here (`uimain.py`, `uimain09`, `0930.html`, ...) are earlier design drafts. |
| `Audio/` | The C++ audio engine (parser, synthesizer, playback, filters) and its interface notes (`*_interface.txt`). Built into a Python module called `music_engine`. Start with `Audio/README.txt` and `backend_integration.txt`. |
| `tools/` | `build_audio.py`, the build script behind `build-audio`. |
| `teensy.cpp`, `platformio.ini` | Firmware for the Teensy 4.1 remote. Built with PlatformIO, not Pixi. |
| `HOMR_Tests/` | A sample picture and the MusicXML homr made from it. |
| `pixi.toml`, `pixi.lock` | The exact package versions for everyone. |
| `pyrightconfig.json` | Tells VS Code where the Backend files are, so imports are not shown as errors. |
| `MusicData/` | Created when you run the app. Your library, uploaded files, results and `backend.log`. Not committed. |

## Where your data goes

Everything the app saves lives in one folder, `MusicData/` in the repo root (Pixi sets this for you).
The packaged app will use `~/MusicReader` instead.

```
MusicData/
  library.db          the list of pieces
  pieces/<id>/        one folder per piece: the picture and homr's MusicXML
  uploads/            files added through the browser-style upload (rarely used)
  backend.log         everything the terminal showed
```

If the library structure changes between versions and the app complains, delete `MusicData/library.db`
(you will just re-add your pieces).

## Debugging

The terminal shows every request and every state change, with who sent it:

```
10:21:07.412 server   ui#1 request toggle_filter {'part': 'S'}
10:21:07.413 server             state: filters.S: True -> False
10:21:09.001 server   ui#1 request toggle_playing
10:21:09.001 server             REJECTED: Add sheet music and wait for it to finish reading first.
```

Sources you will see: `ui#1` (the window), `remote` (Bluetooth), `backend` (the Backend itself), and `client#1` (the OMR worker).
The same lines are saved to `MusicData/backend.log`.
If the remote sends something the Backend does not understand, the line shows `-> None`.

## The Bluetooth remote

- The Backend looks for a Bluetooth device named **DSD TECH** (the HM-10 chip on the remote).
- No remote, or Bluetooth turned off? The app still works. The status badge says so, and
  **Settings > Reconnect remote** tries again right away.
- Messages the Backend understands (one per line):

| Remote sends | What happens |
|---|---|
| `VOICE:S:ON` (also A, T, B, P) | Flips that part on or off. Only `ON` counts; `OFF` is ignored. |
| `PIANO` | Same as `VOICE:P:ON`. |
| `PLAY` or `PAUSE` | Flips play/pause. |
| `NEXT` | Skips forward one measure. |
| `MEASURE:12` | Jumps to measure 12. |

- Every message is a **toggle**, because the remote can only send. The Backend keeps the real state.
- When the remote connects or reconnects, it never changes the state by itself. Anything it sends in
  the first 1.5 seconds is ignored.
- The Backend also writes the current state to the remote as one line, for example
  `STATE:S=1,A=1,T=0,B=1,P=1,PLAY=0`. The current firmware ignores it. A future remote with LEDs can use it.
- Firmware: open the repo in PlatformIO and upload `teensy.cpp` (`platformio.ini` has the board and the
  serial monitor port, which you may need to change from `COM3`).

## Running the pieces separately

Useful when you are working on just one part. Start the Backend first, then the others in other terminals:

```bash
pixi run -e shared backend          # the Backend only
pixi run -e shared omr-worker       # the homr worker
pixi run -e shared ui               # the old Tkinter test window
```

## Everyday Pixi

```bash
pixi add --feature shared <package>      # add a Python package from conda-forge
pixi add --feature shared --pypi <package>   # add one from PyPI
pixi run -e shared python --version      # check the Python version (3.12)
```

After adding anything, commit both `pixi.toml` and `pixi.lock`. Everyone else then runs `pixi install`.

**VS Code:** run `Python: Select Interpreter` and pick `.pixi\envs\shared\python.exe`
(Mac/Linux: `.pixi/envs/shared/bin/python`).

**Rules**
- Never edit or commit anything inside `.pixi/`.
- Always commit `pixi.toml` and `pixi.lock` together.
- homr comes from Pixi (a pinned version from GitHub). You do not need to clone it.
  (The `HOMR` entry in `.gitmodules` is a leftover and is not used.)
- homr is AGPL-3.0. Keep that in mind before we ship.

## Troubleshooting

| Problem | Fix |
|---|---|
| `No module named 'webview'` (or other missing modules) | Run tasks with `-e shared`, then `pixi install`. |
| Build fails at the linking step | Check the folder path first. The build script handles spaces, so also confirm Visual Studio Build Tools are installed. Delete the `build/` folder and try again. |
| "Remote: Bluetooth is off" | Turn Bluetooth on in Windows, then Settings > Reconnect remote. Or run with `--no-ble`. |
| Added a picture and nothing happens | Check the terminal for `work_failed`. Only PNG and JPG work right now. |
| Red error on imports in VS Code | Confirm `pyrightconfig.json` is in the repo root and the interpreter is the Pixi one. |

## Known gaps

- The audio engine is not connected to the Backend, so there is no sound yet.
- Mapping homr's voices to Soprano, Alto, Tenor, Bass and Piano is still being decided.
- PDFs: the file picker allows them and the window can preview them, but the reading step only accepts
  PNG and JPG. One PDF page needs converting to an image first, and multi-page PDFs are not handled.
- Offline use of homr (its model download on first run) is not confirmed.
- The library cannot delete pieces from inside the app.

## Team workflow

Branch strategy: five people working on separate folders, so branch per feature works well.
- `main`: stable, working code only
- `dev`: integration branch where everyone merges before it goes to `main`

Each person works on their own branch, for example `feature/audio-synthesis` or `feature/ui-dropdown`,
and opens a pull request into `dev` when their piece is ready.

## Project issues
- Quality of sound (accurate synthesis)
- Missing small notation
- Time table
- Correction of score (just make a good program)
