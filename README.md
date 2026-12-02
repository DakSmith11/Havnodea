# Havnodea
A collection of code for Havnodea's project on taking choral work and producing sound. 

# Audio Playback Device and Music Reader

## Folder Structure
- Audio/ — Audio synthesis and playback (FluidSynth, SoundFont)
- Visual/ — Image processing and OMR pipeline (OpenCV, oemer) -> MIDI (?)
- Control/ — Wireless remote communication (pyserial, Teensy HID)
- Backend/ — Interworking of files, UART Band, etc
- UI/ — Application interface (Tkinter),html(mostlikely)

## Environment Setup

This project uses [Pixi](https://pixi.prefix.dev) for dependency and environment management.
Pixi ensures everyone on the team uses the same versions of every package.

---

### 1. Install Pixi

Download and install Pixi from their site:
- **Windows:** https://pixi.prefix.dev/latest/#__tabbed_1_2
- **Mac/Linux:** https://pixi.prefix.dev/latest/

Restart your terminal after installing.

---

### 2. Clone the Repo and Install Dependencies

After cloning, navigate to the root of the repo and run:

```bash
pixi install --environment shared   # Python environment (Visual, UI, Backend)
pixi install --environment audio    # C/C++ environment (Audio)
pixi install --environment control  # C/C++ environment (Control/Remote)
```

Only install the environments relevant to what you are working on.
Pixi will create the environment automatically — do not manually create anything inside `.pixi/`.

This will create python, verify with:

```bash
pixi run --environment shared python --version
```

The shared environment also installs HOMR from the upstream GitHub project.
It is resolved during `pixi install` and therefore available to every team machine
through the shared environment without a separate local clone:

```bash
pixi run --environment shared homr <image-or-pdf>
```

Apple Silicon requires macOS 14 or newer. On macOS, Windows, or Linux, keep
`pixi.lock` committed so Pixi installs the same pinned HOMR revision and
dependencies for the whole team.

---

### 3. Set Up VSCode Interpreter (Python only)

After installing, point VSCode at the shared Python interpreter:
1. Open the Command Palette (`Ctrl+Shift+P`)
2. Select `Python: Select Interpreter`
3. Choose the interpreter at:
   - **Windows:** `.pixi\envs\shared\python.exe`
   - **Mac/Linux:** `.pixi/envs/shared/bin/python`

---

### 4. Adding a Dependency

When you need to add a new package, run:

```bash
pixi add --feature <environment> <package>
```

Examples:
```bash
pixi add --feature shared opencv    # adds opencv to the Python environment
pixi add --feature shared pygame    # adds pygame to the Python environment
```

After adding, commit the updated `pixi.toml` and `pixi.lock` to GitHub.
Everyone else then runs `pixi install --environment shared` to get the update.

---

### 5. Running Code

To run a file inside a specific environment:

```bash
pixi run --environment <environment> <language> <filepath>
```

Examples:
```bash
pixi run --environment shared python Visual/main.py
pixi run --environment shared python UI/main.py
pixi run --environment shared python Backend/main.py
```

---

### Environment Reference

| Environment | Folder(s)             | Language | Purpose                        |
|-------------|-----------------------|----------|--------------------------------|
| shared      | Visual, UI, Backend   | Python   | Image processing, UI, routing  |
| audio       | Audio                 | C/C++    | Audio synthesis and playback   |
| control     | Control               | C/C++    | Teensy remote firmware         |

---

### Important Rules
- Never manually create or edit anything inside `.pixi/`
- Always commit both `pixi.toml` and `pixi.lock` after adding a dependency
- Never commit the `.pixi/` folder itself — it is in `.gitignore` for a reason


Branch strategy recommendation since have five people working on separate folders, a simple branch-per-feature approach works well:
    main — stable, working code only
    dev — integration branch where everyone merges their work before it goes to main
Each person works on their own branch, for example feature/audio-synthesis or feature/ui-dropdown, and opens a pull request into dev when their piece is ready



# Project Issues:
Quality of Sound (Accurate Synthesis)
Missing Small Notation
Time Table
Correction of Score (?) [Just make a good program]
