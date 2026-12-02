cmake_minimum_required(VERSION 3.18)
project(music_engine LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Install pybind11 into the same Python environment as the backend.
find_package(Python COMPONENTS Interpreter Development.Module REQUIRED)
find_package(pybind11 CONFIG REQUIRED)

pybind11_add_module(music_engine
  python_bridge.cpp parser.cpp synth.cpp playback.cpp filter.cpp tinyxml2.cpp)
target_include_directories(music_engine PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
if(MSVC)
  target_compile_options(music_engine PRIVATE /W4)
else()
  target_compile_options(music_engine PRIVATE -Wall -Wextra -Wpedantic)
endif()
