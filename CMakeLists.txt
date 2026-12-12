# Signalbox - a time-based platform for sending and receiving signals.
# SPDX-License-Identifier: AGPL-3.0-or-later
cmake_minimum_required(VERSION 3.24)

if(APPLE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Oldest macOS Signalbox runs on")
endif()

project(Signalbox VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(SIGNALBOX_BUILD_APP "Build the desktop app, plugin host and test plugins (needs JUCE)" ON)
option(SIGNALBOX_BUILD_TESTS "Build the automated tests" ON)
option(SIGNALBOX_WITH_FAUST "Build Faust live-coded module support (M3)" ON)
option(SIGNALBOX_WITH_WASM "Build WebAssembly audio modules (WAMR, fetched from GitHub)" ON)
option(SIGNALBOX_WITH_LINK "Build Ableton Link sync (GPL-2.0-or-later, fetched from GitHub)" ON)
option(SIGNALBOX_WITH_CLAP "Build CLAP plugin hosting (MIT headers, fetched from GitHub)" ON)
option(SIGNALBOX_BREAK_ENGINE_FOR_TEST "Deliberately break event timing so CI can prove the render tests catch it" OFF)

include(FetchContent)
set(FETCHCONTENT_QUIET ON)

FetchContent_Declare(nlohmann_json
  URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
  DOWNLOAD_EXTRACT_TIMESTAMP ON)
FetchContent_MakeAvailable(nlohmann_json)

# Time stretching for audio clips that follow their track's tempo (MIT).
# linear is declared first so Stretch uses this pinned copy, and both are
# SYSTEM so their headers don't trip our warnings.
FetchContent_Declare(signalsmith-linear
  GIT_REPOSITORY https://github.com/Signalsmith-Audio/linear.git
  GIT_TAG 0.6.4
  GIT_SHALLOW ON
  SYSTEM)
FetchContent_Declare(signalsmith-stretch
  GIT_REPOSITORY https://github.com/Signalsmith-Audio/signalsmith-stretch.git
  GIT_TAG 1.4.0
  GIT_SHALLOW ON
  SYSTEM)
FetchContent_MakeAvailable(signalsmith-linear signalsmith-stretch)

add_subdirectory(engine)
if(SIGNALBOX_WITH_LINK)
  # Header-only; only its CMake config is used (its own CMakeLists builds
  # examples and tests we do not want).
  FetchContent_Declare(abletonlink
    GIT_REPOSITORY https://github.com/Ableton/link.git
    GIT_TAG Link-4.1.1
    GIT_SHALLOW ON
    GIT_SUBMODULES modules/asio-standalone
    SOURCE_SUBDIR no-cmake-here)
  FetchContent_MakeAvailable(abletonlink)
  include(${abletonlink_SOURCE_DIR}/AbletonLinkConfig.cmake)
  set(CMAKE_CXX_STANDARD 20)  # Link's config sets 17
  add_subdirectory(sync)
endif()
if(SIGNALBOX_WITH_CLAP)
  add_subdirectory(clap)
endif()
add_subdirectory(server)
add_subdirectory(tools)
if(SIGNALBOX_WITH_FAUST)
  add_subdirectory(faust)
endif()
if(SIGNALBOX_WITH_WASM)
  add_subdirectory(wasm)
endif()

if(SIGNALBOX_BUILD_TESTS)
  enable_testing()
  FetchContent_Declare(doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG v2.5.3
    GIT_SHALLOW ON)
  FetchContent_MakeAvailable(doctest)
  add_subdirectory(tests)
endif()

if(SIGNALBOX_BUILD_APP)
  FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.7
    GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
  add_subdirectory(testplugins)
  add_subdirectory(app)
endif()
