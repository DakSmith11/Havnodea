# Havnodea
A collection of code for Havnodea's project on taking choral work and producing sound. 

# Audio Playback Device and Music Reader

## Folder Structure
- Audio/ — Audio synthesis and playback (FluidSynth, SoundFont)
- Visual/ — Image processing and OMR pipeline (OpenCV, oemer) -> MIDI (?)
- Control/ — Wireless remote communication (pyserial, Teensy HID)
- Backend/ — Interworking of files, UART Band, etc
- UI/ — Application interface (Tkinter)

## Setup
# Environment Management
pixi.dev
https://pixi.prefix.dev/latest/#__tabbed_1_2

Download Pixi from their site



Branch strategy recommendation since have five people working on separate folders, a simple branch-per-feature approach works well:
    main — stable, working code only
    dev — integration branch where everyone merges their work before it goes to main
Each person works on their own branch, for example feature/audio-synthesis or feature/ui-dropdown, and opens a pull request into dev when their piece is ready



# Project Issues:
Quality of Sound (Accurate Synthesis)
Missing Small Notation
Time Table
Correction of Score (?) [Just make a good program]
