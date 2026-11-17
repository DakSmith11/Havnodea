OPTIONAL pybind11 BRIDGE REFERENCE

This package demonstrates Python -> C++ interoperability, NOT a requirement.
Use only python_bridge.cpp, CMakeLists.txt and *.txt / python_example.py as
proposed additions. The bundled parser/synth/playback/filter/tinyxml2 source
files are TEST FIXTURES copied from previously supplied/verified versions.
DO NOT overwrite your finalized project modules with these copies.

BUILD ON THE PYTHON DEVELOPER'S MACHINE:
  python -m pip install pybind11 cmake
  cmake -S . -B build -Dpybind11_DIR="$(python -m pybind11 --cmakedir)"
  cmake --build build --config Release
Place music_engine extension in Python import path.

IN THIS SESSION:
- `python_bridge.cpp` compiled and imported using available vendored pybind11
  headers from the local environment (standalone pip pybind11 absent).
- End-to-end test loaded test_fixture.musicxml, created channel and measure
  metadata, configured one filter, performed play/read/seek/pause/unload.
- pybind11 macro emitted a pedantic warning in this environment; source code
  compiled successfully. This is framework/header-specific.
- Real-time audio callback, Windows build, and Python distribution are NOT
  verified by this smoke test.

NOTABLE LIMITATION OBSERVED:
- Disabling a filter immediately before playback still applies smoothing;
  first ~5ms may contain an audible tail from the initial channel gain.
  Resolve during playback/device integration if required.
