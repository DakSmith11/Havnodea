AUDIO C++ MODULE DOCUMENTATION -- 2026-11-19
storage.h/storage.cpp: optional binary Rendered_Song cache serializer.
Core modules: parser, synth, playback, filter.
Optional reference module: python_bridge.cpp (pybind11).
Documentation: parser_interface.txt, synth_interface.txt, playback_interface.txt,
filter_interface.txt, storage_interface.txt, python_bridge_interface.txt,
backend_integration.txt, development_roadmap.txt.
test_storage.cpp: standalone small testing harness.
storage_interface.txt: native API and Python integration responsibilities.
development_roadmap.txt: current roadmap and deferred scope.

Test (Linux):
g++ -std=c++17 -O1 -g -Wall -Wextra -Wpedantic \
  -fsanitize=address,undefined -fno-omit-frame-pointer \
  test_storage.cpp storage.cpp -o test_storage
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 ./test_storage

Use your latest synth.h, parser.h, and tinyxml2.h when incorporating.
These documentation files are updated copies, not edits to your original
Audio.zip source. Replace them in your repository after review.
The existing testA.txt is a scratch note and is NOT revised as documentation.
The empty requirements.txt is not a documentation file.

CMake remains unmodified and its current Python/pybind11 requirement is
documented in the roadmap and optional bridge interface.
No absolute memory-leak guarantee is possible from finite tests.
