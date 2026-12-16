# Havnodea

An offline desktop app for choral music. You give it a picture of sheet music, it reads the score,
and it plays the vocal parts back. You choose which parts you hear (Soprano, Alto, Tenor, Bass),
either on screen or with a small Bluetooth remote.

Everything runs on the computer. After the first install, it should not need Wi-Fi.

## Where the project ended (December 2026)

This was a senior design project. It works as a desktop app on its own; the remote did not make it to a
working state. Anyone picking it up should also read **[CARRY_ON.md](CARRY_ON.md)**, which lists the open
problems, what we tried, and ideas.

| Piece | Status at hand-off |
|---|---|
| Window and buttons (UI) | Working. Buttons, library search, measure box, settings, error messages. |
| Backend (state, library, logging) | Working. Prints every request and every state change. |
| Reading sheet music (homr) | Working for PNG and JPG pictures of a clear, two-staff hymn layout. No PDFs, one page only. Busy or unusual scores can fail. |
| Audio (C++ engine + `Backend/audio_service.py`) | Working. Plays through the computer's default sound output. Play, pause, jump to a measure, the S/A/T/B buttons and volume all act on the real sound. The sound itself is basic (see Known gaps). |
| Splitting voices (`Backend/voices.py`) | Working on the pieces we tried. Splits each vocal staff into two voices by pitch (see below). Struggles with chords of three or more notes. |
| Bluetooth remote | **Not working end to end.** The Backend finds and connects to the remote, but no button presses arrive. The team believes the cause is the button wiring or soldering (hardware). The app works without the remote. |
| Flash-drive copy | Built by `tools/make_portable.py` (Windows only). |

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
pixi run -e shared app --no-audio    # do not load the audio engine (no sound)
pixi run -e shared app --verbose     # show even the very frequent messages in the terminal
pixi run -e shared app --quiet       # only warnings and errors
```

**Offline use of homr.** homr downloads its models the first time it runs. To get that out of the way
once, with internet on, run:

```bash
pixi run -e shared prepare-homr
```

The models are saved inside the Pixi environment, so after that (and after `pixi install`) reading
pictures should work with Wi-Fi off. Do this on every machine that will be used offline, and again if
the homr version in `pixi.toml` changes. We have not yet tested a fully offline run end to end.

**Sound.** The app plays on whatever your computer's default sound output is (change it in the
Windows or macOS sound settings). If no sound device or sound library is found, the app keeps running
silently and the terminal says why.

## How it fits together

```
 App window (UI/1020/1020.html, shown by pywebview)
        |   (local link, never leaves the computer)
 Backend/web_gateway.py ----+
                            |
                  Backend/server.py  <-- the Backend: the ONE owner of the app state
                   |        |      |
   Visual/omr_worker.py  Backend/control_bridge.py   Backend/audio_service.py -> music_engine (C++)
   (runs homr on the image)  (Bluetooth remote)      (splits voices, plays the sound)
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
| `Backend/` | The Backend (Python). `server.py` (requests and events), `state.py` (what is true right now), `library.py` (saved pieces, SQLite), `web_gateway.py` (link to the window), `control_bridge.py` (Bluetooth remote), `audio_service.py` (drives the audio engine and the sound output), `voices.py` (splits the score into S/A/T/B and writes the report), `backend_client.py` (helper other programs use to talk to the Backend), `main.py` (starts the Backend). `ble_*.py` are the early Bluetooth experiments. |
| `Visual/` | `omr_worker.py`: waits for a "read this picture" request, runs homr, and reports back. |
| `UI/` | `app.py` starts the whole app. `1020/1020.html` and `1020/ui_link.js` are the real interface. `uimain_test_be.py` is an older Tkinter test window. Other files in here (`uimain.py`, `uimain09`, `0930.html`, ...) are earlier design drafts. |
| `Audio/` | The C++ audio engine (parser, synthesizer, playback, filters) and its interface notes (`*_interface.txt`). Built into a Python module called `music_engine`. Start with `Audio/README.txt` and `backend_integration.txt`. |
| `tools/` | `build_audio.py` (the script behind `build-audio`), `ble_check.py` (tests the remote without the app), `make_portable.py` and `portable_check.py` (the flash-drive copy). |
| `CARRY_ON.md` | Hand-off notes for whoever continues the project: the open problems and ideas. |
| `teensy.cpp`, `platformio.ini` | Firmware for the Teensy 4.1 remote. Built with PlatformIO, not Pixi. |
| `HOMR_Tests/` | A sample picture and the MusicXML homr made from it. |
| `pixi.toml`, `pixi.lock` | The exact package versions for everyone. |
| `pyrightconfig.json` | Tells VS Code where the Backend files are, so imports are not shown as errors. |
| `MusicData/` | Created when you run the app. Your library, uploaded files, results and `backend.log`. Not committed. |

## Where your data goes

Everything the app saves lives in one folder, `MusicData/` in the repo root (Pixi sets this for you).
If `MUSIC_READER_DATA` is not set (for example when running the Python files directly), it falls back to
`MusicReader` in your home folder. The flash-drive copy keeps it in a `MusicData` folder on the drive.

```
MusicData/
  library.db          the list of pieces
  pieces/<id>/        one folder per piece: the picture and homr's MusicXML
  uploads/            files added through the browser-style upload (rarely used)
  backend.log         everything the terminal showed
```

If the library structure changes between versions and the app complains, delete `MusicData/library.db`
(you will just re-add your pieces).

## How the parts are split (S, A, T, B)

homr does not say who sings what, and its voice labels are not reliable. So the app assumes a normal
hymn layout: the **top staff holds Soprano and Alto, the second staff holds Tenor and Bass**. Any staves
after those two (for example a piano accompaniment) are ignored. `Backend/voices.py` then splits each
staff by reading it left to right:

| What the staff shows | What the app does |
|---|---|
| Two or more notes start together | The highest is the upper voice (S or T), the rest are the lower voice (A or B). |
| Two notes with the same pitch | A unison. The note plays in both voices. |
| One note starts while the other voice is still holding a note | The new note belongs to the free voice. |
| A short stretch of single notes (fewer than 4 in a row) | A unison. Plays in both voices. This is how a final chord looks. |
| A long stretch of single notes (4 or more in a row) | A solo. The whole stretch goes to the voice whose previous note is closest to the first note. |
| A solo that is about equally close to both voices | Plays in both voices, so no note is ever lost. |
| A tied note | Keeps the voice of the note it continues. |

The rule that guides every choice is: **an extra note in a part is better than a missing one.**

Every time a piece is loaded, the app lists its guesses in the terminal and in `voices_report.txt`
next to the piece, for example:

```
S/A staff: 63 notes, 9 play in both voices
   solo for A: measures 3 to 6 (19 single notes in a row)
   short single-note stretch, treated as a unison: measures 10 to 11
```

Check that list against the printed score before a demo. The two numbers `SOLO_MIN_NOTES` (4) and
`CLOSE_ENOUGH` (3 semitones) at the top of `voices.py` are the knobs to change if a piece guesses wrong.

With all four buttons on, the result sounds identical to the unsplit score (we checked this on the homr
sample). The split file is saved next to the piece as `voices.musicxml`. This was tuned on one piece, so
test more hymns. Scores with one voice per staff (four vocal staves) are not supported yet, and a score
with fewer than two staves is refused with a message.

## Debugging

The terminal shows every request and every state change, with who sent it:

```
10:21:07.412 server   ui#1 request toggle_filter {'part': 'S'}
10:21:07.413 server             state: filters.S: True -> False
10:21:09.001 server   ui#1 request toggle_playing
10:21:09.001 server             REJECTED: Add sheet music and wait for it to finish reading first.
```

Sources you will see: `ui#1` (the window), `remote` (Bluetooth), `audio` (the audio service), `backend` (the Backend itself), and `client#1` (the OMR worker).
The same lines are saved to `MusicData/backend.log`.
If the remote sends something the Backend does not understand, the line shows `-> None`.

## The Bluetooth remote

**Status at hand-off:** the app finds the remote (Bluetooth name `DSD TECH`) and connects, but button presses
never arrive. The team believes the problem is the button wiring or soldering on the remote, so that part
needs to be redone and retested. The Backend side was tested with simulated remotes (split messages, line
endings, data arriving from another thread) and behaved correctly, but it has never received a real button
press. The notes below describe how it is meant to work.

- The Backend looks for a Bluetooth device named **DSD TECH** (the HM-10 chip on the remote).
- No remote, or Bluetooth turned off? The app still works. The status badge says so, and
  **Settings > Reconnect remote** tries again right away.
- Messages the Backend understands (one per line):

| Remote sends | What happens |
|---|---|
| `VOICE:S:ON` (also A, T, B) | Flips that part on or off. Only `ON` counts; `OFF` is ignored. |
| `PLAY` or `PAUSE` | Flips play/pause. |
| `NEXT` | Skips forward one measure. |
| `MEASURE:12` | Jumps to measure 12. |

- Every message is a **toggle**, because the remote can only send. The Backend keeps the real state.
- When the remote connects or reconnects, it never changes the state by itself. Anything it sends in
  the first 1.5 seconds is ignored.
- The Backend also writes the current state to the remote as one line, for example
  `STATE:S=1,A=1,T=0,B=1,PLAY=0`. The current firmware ignores it. A future remote with LEDs can use it.
- Remote pins (Teensy 4.1): voice buttons S, A, T, B on pins 2, 3, 4, 5; play/pause 6; next 18;
  number pad digits 1 to 5 on pins 7 to 11 and digits 6, 7, 8, 9, 0 on pins 13, 14, 15, 16, 17;
  Submit on pin 12. There are no LEDs. (Pin 13 is also the Teensy's built-in LED, so that LED may glow dimly.)
- **Connects but buttons do nothing?** The terminal prints `[control] received N bytes: ...` for everything
  the remote sends, before the app interprets it. If those lines never appear, nothing is reaching the
  app. Close the app and run `pixi run -e shared ble-check`: it connects to the remote on its own, lists
  the Bluetooth characteristics and prints every message as it arrives (add `--write` to also send a test
  line that should show up in the Teensy's USB serial monitor). Messages shown there but not in the app
  point at the app; nothing shown there points at the remote (Teensy TX1 to HM-10 RX wiring, 9600 baud on
  both, firmware). A phone app such as nRF Connect or LightBlue (subscribe to `FFE1`) is a good second check.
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
- homr is AGPL-3.0, and the flash-drive copy includes it. Check what that means for you before sharing
  or publishing the app. This repo does not yet have a license file of its own.

## Demo copy on a flash drive (Windows)

A portable copy carries its own Python, homr models and sound engine, so nothing is installed on the
computer you plug it into, and the library (`MusicData`) stays on the drive. It is Windows-only because
it is a copy of the Windows environment, and it needs the Microsoft Edge WebView2 runtime (Windows 10/11
normally has it). Plan for about 3 GB and a USB 3 drive.

Build it on a Windows machine where the app already runs:

1. `pixi install`
2. `pixi run -e shared build-audio` (builds the sound engine)
3. `pixi run -e shared prepare-homr` (once, with internet; downloads homr's models)
4. `pixi run -e shared python tools/make_portable.py E:\` (use your drive letter; add `--check-only` to just test steps 1 to 3)

On the drive, open `Havnodea` and double-click `Havnodea.bat` (or `Havnodea-no-remote.bat` to skip the
Bluetooth search). `Havnodea.bat --check` from a terminal in that folder runs a self-test of the computer
(window, sound output, models, engine). Do this on a different computer BEFORE the demo day.
Run step 4 again after any code change; your `MusicData` folder is kept.

## Troubleshooting

| Problem | Fix |
|---|---|
| No sound | Check the terminal for `sound output:` or `no sound output`. Make sure the engine was built (`build-audio`) and your default output device works. |
| `No module named 'webview'` (or other missing modules) | Run tasks with `-e shared`, then `pixi install`. |
| Build fails at the linking step | Check the folder path first. The build script handles spaces, so also confirm Visual Studio Build Tools are installed. Delete the `build/` folder and try again. |
| "Remote: Bluetooth is off" | Turn Bluetooth on in Windows, then Settings > Reconnect remote. Or run with `--no-ble`. |
| Added a picture and nothing happens | The red message in the app says why (it is also in the terminal as `[omr] FAILED`). Only PNG and JPG work right now. homr's full output is saved as `homr_log.txt` in the piece's folder. Transparent-background PNGs are handled (flattened onto white). If it says no sheet music was found, use a straight, sharp image on a white background. |
| An unexpected error such as "maximum recursion depth exceeded" | Send `backend.log` (in the data folder). Every uncaught error is written there with its full traceback. |
| The app crashes or will not open at start-up, with a lot of text in the terminal | Close every window and end leftover `python.exe` processes in Task Manager (a previous run may still hold ports 8765 or 8766), then start again. The first lines of `MusicData/backend.log` and the last error in the terminal are what to look at. We saw this often and did not find the cause (see CARRY_ON.md). |
| Red error on imports in VS Code | Confirm `pyrightconfig.json` is in the repo root and the interpreter is the Pixi one. |

## Known gaps

The full list, with what we tried, is in [CARRY_ON.md](CARRY_ON.md). In short:

- **Remote:** connects but sends nothing the app can see (probably hardware). No status lights on it.
- **Sound quality:** the notes are synthesized and sound thin and plucked, closer to a harpsichord than a
  piano. Notes do not sustain across a barline the way a played hymn would.
- **Input:** PNG and JPG only, one page. PDFs and multi-page scores are refused by our worker, although homr itself can read both. Busy pictures can fail to read, and
  homr is assumed to miss no notes. If it does, the affected part will sound wrong.
- **Voices:** only the two top staves are used (S/A and T/B). Chords of three notes in one staff, and
  more complex layouts, are not handled well. The rules were tuned on a small number of pieces. Check `voices_report.txt`.
- **Piano:** the accompaniment is ignored. A piano button was planned and removed.
- **Start-up:** the app sometimes crashed at launch and printed a lot of messages first.
- Filter buttons change the sound as soon as they are pressed (about a 5 ms fade).
- The library cannot delete pieces from inside the app.
- homr needs internet once (`prepare-homr`). A fully offline run was not tested end to end.

## Team workflow

Branch strategy: five people working on separate folders, so branch per feature works well.
- `main`: stable, working code only
- `dev`: integration branch where everyone merges before it goes to `main`

Each person works on their own branch, for example `feature/audio-synthesis` or `feature/ui-dropdown`,
and opens a pull request into `dev` when their piece is ready.

## Hand-off

See [CARRY_ON.md](CARRY_ON.md).
