# SPDX-License-Identifier: AGPL-3.0-or-later
# The engine is plain C++20 with no JUCE dependency, so it can be tested and
# rendered offline anywhere, and reused by other front ends.
add_library(signalbox_engine STATIC
  src/Engine.cpp
  src/Instruments.cpp
  src/Scene.cpp
  src/Session.cpp
  src/Slot.cpp
  src/Stretch.cpp
  src/Wav.cpp
  src/Flac.cpp
  src/Mixer.cpp
  src/Loudness.cpp
  src/SessionControls.cpp
  src/SessionMixing.cpp
  src/SessionExport.cpp
  src/SessionAudioEdit.cpp
  src/Transients.cpp
  src/Sync.cpp
  src/SessionSignals.cpp)
add_library(signalbox::engine ALIAS signalbox_engine)
target_include_directories(signalbox_engine PUBLIC include)
target_link_libraries(signalbox_engine PUBLIC nlohmann_json::nlohmann_json PRIVATE signalsmith-stretch)
set_target_properties(signalbox_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
  target_compile_options(signalbox_engine PRIVATE /W4)
else()
  target_compile_options(signalbox_engine PRIVATE -Wall -Wextra -Wpedantic)
  # Keep floating point results identical across machines.
  target_compile_options(signalbox_engine PRIVATE -ffp-contract=off)
endif()
if(SIGNALBOX_BREAK_ENGINE_FOR_TEST)
  target_compile_definitions(signalbox_engine PRIVATE SIGNALBOX_BREAK_ENGINE_FOR_TEST=1)
endif()
