# Carry-on notes for the next team

This is for whoever picks Havnodea up after us. It is not a to-do list or a plan. It describes where
the project stopped, the problems we ran into, what we learned about each one, and some directions you
could take. How you continue is up to you.

For how to install, run and understand the code, read [README.md](README.md) first.

## Where we stopped

The desktop app works on its own. You add a picture of a hymn, the app reads it with homr, splits it into
Soprano, Alto, Tenor and Bass, and plays it with the S/A/T/B filters on screen. The Bluetooth remote
never worked end to end, so every demo ran from the screen. The sound is functional but plain.

## Open problems

Each one below says what we saw, what we know, what we tried, and some ideas. "Seen" means one of us
saw it happen. "Not confirmed" means we have a belief but no test that proves it.

### 1. The remote does not reach the app

**Seen.** The Backend finds the Bluetooth device (`DSD TECH`) and reports it as connected. Pressing
buttons and toggling the voice switches does nothing, and the terminal never prints an incoming message.

**What we know.**
- The Bluetooth link itself comes up. That rules out the Backend's scanning and connecting code.
- The firmware (`teensy.cpp`) is meant to send one text line per press, such as `VOICE:S:ON`, at 9600 baud
  on Serial1 to the HM-10.
- We tested the Backend side with simulated remotes: messages split across several packets, different
  line endings, garbage bytes, data arriving from another thread, and a remote that stays silent. It handled
  all of them. It has never received a real button press.
- The team's belief is that the button wiring or soldering is at fault and needs to be redone. This is
  not confirmed by a measurement we recorded.

**What we tried.** We added raw-byte logging (`[control] received N bytes`) before any interpretation, a
hint printed when nothing arrives for 20 seconds, and `tools/ble_check.py` (`pixi run -e shared ble-check`),
which talks to the remote without the app and prints everything that arrives. Checking the Teensy's USB
serial monitor to see whether presses print there at all is the quickest way to tell whether the problem is
before or after the HM-10.

**Ideas.**
- Redo the button wiring and retest with `ble-check` before involving the app at all.
- Test the HM-10 link both ways. The app also writes a `STATE:...` line to the remote, and the firmware
  echoes whatever the HM-10 gives it to USB serial, so you can see the other direction working too.
- Check the Teensy to HM-10 connection (TX1 to RX, RX1 to TX, shared ground, 3.3 V logic) and that both
  sides use the same baud rate.
- A phone app such as nRF Connect or LightBlue, subscribed to characteristic `FFE1`, can stand in for the
  app while you debug the hardware.
- A wired USB serial connection to the app would avoid Bluetooth entirely if the HM-10 stays unreliable.

### 2. Audio quality and music interpolation

**Seen.** The output sounds clunky and sharp, closer to a harpsichord than a piano. Notes do not sustain
across the end of a measure the way a played hymn does.

**What we know.** The C++ engine in `Audio/` builds every note from a mathematical piano model (harmonic
profiles with fixed decay, described in `Audio/synth_interface.txt`) and mixes the notes. As far as we know it does not use
recorded piano samples or a sustain pedal, and each note lasts for its written length. The audio
owner marked the sound models as approved and not to be recalibrated, so the sound was treated as a
settled part of the engine. `Audio/development_roadmap.txt` lists engine checks (stress tests, sanitizers,
Windows diagnostics) that were never signed off.

**Ideas.**
- Add a sustain or release stage so notes ring into the next measure, or lengthen notes slightly when the
  same voice continues.
- Soften the attack and adjust the harmonic mix and decay, which are the main reasons it sounds plucked.
- Use recorded or sampled instrument sounds instead of the mathematical model. A choir-like timbre could
  suit a hymn app better than piano.
- Use a ready-made synthesizer with a soundfont (for example FluidSynth) and keep the engine only for
  parsing, filtering and timing.
- Add light dynamics or phrasing. As far as we know every note is played at the same strength.

### 3. Input: PDFs, multi-page scores, and files it cannot read

**Seen.** PDFs are not accepted and only one page works. Some pictures contain too much and cannot be
read. Teammates also saw the app say it did not have access to files it needed. We did not capture the
exact messages.

**What we know.**
- Only PNG and JPG pass through `Visual/omr_worker.py`. The file picker offers PDF, but the reading step
  refuses it. This limit is ours, not homr's: homr's own program accepts PDFs (it renders them to images
  itself) and accepts several images in one run.
- We fixed one real cause of failure: PNGs with a transparent background looked entirely black to homr,
  so it found no music and exited quietly. The worker now flattens them onto white. A blank or unreadable
  picture now gives a plain message, and homr's full output is saved as `homr_log.txt` in the piece's folder.
- homr is a machine-learning reader. Skewed photos, low resolution, shadows and cluttered pages reduce
  what it finds, and our code assumes it misses no notes.
- The "no access to files" message could come from several places (the file dialog, files being written
  to the data folder, antivirus or folder permissions). We never traced it.

**Ideas.**
- Let the worker pass PDFs and several images through to homr, which already knows how to handle both.
  The work is mostly on our side: the worker, the library (one piece from several pages), and how the
  pages are combined into one score.
- Clean pictures before homr sees them: straighten, crop to the staves, raise contrast, enlarge small ones.
- Show homr's real error text in the app, and log file-access errors with the exact path and the reason.
- Let the user crop the picture to one hymn when the page has extra text or other music.

### 4. Note structure and voice separation

**Seen.** The app copes with a simple hymn layout and struggles when more is going on. For example, three
notes on the treble staff instead of two (S and A) confuse it, and so do more complex arrangements.

**What we know.** homr does not say who sings what, and its voice labels were not reliable enough to use.
`Backend/voices.py` therefore assumes a standard hymn layout: the top staff is S and A, the second staff
is T and B, and any further staves are ignored. It then decides each note's voice from pitch and timing
(the rules are in the README). Its guiding rule is that an extra note is better than a missing one. The
rule values (`SOLO_MIN_NOTES`, `CLOSE_ENOUGH`) were tuned on a small number of pieces, so other pieces may
need different ones.

Things it does not handle: chords of three or more notes in one staff, divisi passages, scores with one
voice per staff (four vocal staves), and pieces where voices cross for a long stretch. If homr misses or misreads a note, the split can go wrong with no warning.

**Ideas.**
- Support the other common layout, with four staves for four voices, by detecting which one is present.
- Handle three or more simultaneous notes by choosing which to give to each voice, or by playing extras
  in the nearest voice.
- Follow each voice through the piece (its recent pitches) instead of deciding note by note.
- Let the user fix a wrong guess. We considered a small overrides file and skipped it to avoid more UI
  work; the idea is still sound.
- Check how reliable homr's own voice or part information is on more pieces before ruling it out.

### 5. App start-up

**Seen.** The app often crashed at start-up, and the terminal printed a large amount of text before the
window finally opened. Relaunching usually fixed it. We saw one unexplained "maximum recursion depth
exceeded" error that disappeared on relaunch.

**What we know.** We did not find a single cause and could not reproduce the recursion error, so treat
the list below as suspects, not findings. Every uncaught error now goes into `MusicData/backend.log` with
a full traceback, so the next occurrence can be traced.

Things in the start-up code that could plausibly be involved:
- The Backend and the web link use fixed ports (8765 and 8766). If a previous run is still alive (a leftover
  `python.exe`, the OMR worker, or homr), a new start can collide with it, and the start-up check can end up
  talking to the old instance.
- The window, the Backend thread, the OMR worker and Bluetooth all start at once, with the app waiting only
  for the web port. A part that is not ready yet is not noticed.
- Bluetooth turned off used to crash the Backend. That was fixed, but it shows how a failure in an optional
  part can take the whole start-up down.
- Much of the text in the terminal comes from libraries (homr and its machine-learning runtime, the
  window layer, Bluetooth), not from our own logging.

**Ideas.**
- Pick a free port at start-up and pass it to every part, instead of fixed numbers.
- Allow one running copy only, and clean up child processes (the OMR worker and anything it started) when
  the window closes.
- Wait for each part to report ready, show a loading screen, and fail with a short readable message.
- Quiet the third-party libraries and keep the full detail in the log file.

### 6. Piano button

**Seen and decided.** A piano filter was planned and then removed from the Backend, window and remote
during the project because the team disagreed about how it should work (which staves count as piano,
and what a piano button should do on a four-staff versus a three-staff piece). The engine's filter module
still has a notion of a Piano group.

**Ideas.** It would be nice but is not important. A clean version needs a decision first on how the app
recognises the accompaniment staves (they are usually the bottom one or two staves) and what the button
means when there is none.

### 7. Remote feedback (lights)

**Seen and decided.** The remote has no lights, so the person holding it cannot tell which voices are on.

**What we know.** The Backend already sends the current state to the remote as one line whenever it
changes, for example `STATE:S=1,A=1,T=0,B=1,PLAY=0`. The firmware ignores it. The remote's pin plan
(voice buttons on pins 2 to 5, play/pause on 6, next on 18, number pad on 7 to 17) leaves free pins on the
Teensy 4.1, although pin 13 is the built-in LED and is in use by a digit key.

**Ideas.** Add one LED per voice and one for play, and have the firmware turn them on or off from that line.
This depends on the remote receiving data from the app, which uses the same Bluetooth path as problem 1, so
fix that first. Because every press is a toggle, the lights are also the only way to show the true state when
the screen and the remote disagree.

## Other things worth knowing

**Design choices that held up.**
- The Backend is the only place state changes. The window, remote, OMR worker and audio send requests;
  the Backend accepts or refuses them and tells everyone the result. This made bugs easy to find
  (the terminal shows every request and every change).
- Remote presses are toggles that the Backend interprets, because the remote can only send. Reconnecting
  never changes the state.
- The app must work without the remote and without sound hardware. Both are optional.
- Nothing should be lost: when the voice split is unsure, the note plays in both voices.

**Things never verified.**
- A real remote, end to end.
- A full offline run with Wi-Fi off (homr needs a one-time download of its models, `prepare-homr`).
- The flash-drive copy on a computer other than a development machine, and on school or locked-down computers
  (some block running programs from a USB drive).
- Many different hymns. Most testing used a handful of pieces.
- The audio engine's remaining checks listed in `Audio/development_roadmap.txt`.

**Setup problems we hit (all solved, but they come back).**
- The C++ build needs Visual Studio Build Tools on Windows. A space in the folder path broke the build
  until `tools/build_audio.py` replaced the direct command.
- Pixi tasks must be run with `-e shared`, or you get missing-module errors.
- Bluetooth switched off in Windows used to stop the Backend. It is now handled and shown as a status.

**Housekeeping you may want to do.**
- `UI/` holds old design drafts next to the real interface (`UI/1020/`). `Backend/ble_*.py` are early
  Bluetooth experiments from before `control_bridge.py`.
- There is no license file. homr is AGPL-3.0 and the flash-drive copy includes it, so decide how you want
  to license and share the combined app.
- Everything the app saves lives in `MusicData/` (or the folder named by `MUSIC_READER_DATA`). `backend.log`,
  `voices_report.txt` and `homr_log.txt` are the first things to read when something goes wrong.

## Tools we left for you

| Tool | What it does |
|---|---|
| `pixi run -e shared ble-check` | Tests the remote without the app and prints everything it sends. |
| `MusicData/backend.log` | Every request and state change, plus full tracebacks for uncaught errors. |
| `voices_report.txt` (next to each piece) | Lists where the voice split guessed a solo or a unison. |
| `homr_log.txt` (next to each piece) | homr's full output for that picture. |
| `tools/make_portable.py`, `tools/portable_check.py` | Build the Windows flash-drive copy and self-test a computer. |
| `app --verbose` / `--quiet` / `--no-ble` / `--no-audio` | Turn the terminal's detail up or down, or switch off the remote or sound. |
