# SPDX-License-Identifier: AGPL-3.0-or-later
# The engine is plain C++20 with no JUCE dependency, so it can be tested and
# rendered offline anywhere, and reused by other front ends.
add_library(mainspring_engine STATIC
  src/Engine.cpp
  src/Instruments.cpp
  src/Scene.cpp
  src/Session.cpp
  src/Slot.cpp
  src/Stretch.cpp
  src/Wav.cpp
  src/Flac.cpp
  src/Mixer.cpp
  src/SessionMixing.cpp
  src/SessionExport.cpp)
add_library(mainspring::engine ALIAS mainspring_engine)
target_include_directories(mainspring_engine PUBLIC include)
target_link_libraries(mainspring_engine PUBLIC nlohmann_json::nlohmann_json PRIVATE signalsmith-stretch)
set_target_properties(mainspring_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
  target_compile_options(mainspring_engine PRIVATE /W4)
else()
  target_compile_options(mainspring_engine PRIVATE -Wall -Wextra -Wpedantic)
  # Keep floating point results identical across machines.
  target_compile_options(mainspring_engine PRIVATE -ffp-contract=off)
endif()
if(MAINSPRING_BREAK_ENGINE_FOR_TEST)
  target_compile_definitions(mainspring_engine PRIVATE MAINSPRING_BREAK_ENGINE_FOR_TEST=1)
endif()
