# SPDX-License-Identifier: AGPL-3.0-or-later
# The engine is plain C++20 with no JUCE dependency, so it can be tested and
# rendered offline anywhere, and reused by other front ends.
# The bundled track kinds (audio, midi, signal) are packages in kinds/, the
# same format anyone writes. They are compiled in, so every front end and
# test has them without finding files at run time.
file(GLOB SIGNALBOX_BUNDLED_KINDS CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/kinds/*/signalbox-kind.json)
list(SORT SIGNALBOX_BUNDLED_KINDS)
set(_kinds_header "// Generated from kinds/*/signalbox-kind.json by engine/CMakeLists.txt.\n#pragma once\nnamespace signalbox {\ninline const char* const bundledKinds[] = {\n")
foreach(_kind_file ${SIGNALBOX_BUNDLED_KINDS})
  file(READ ${_kind_file} _kind_text)
  string(APPEND _kinds_header "R\"sbkind(${_kind_text})sbkind\",\n")
endforeach()
string(APPEND _kinds_header "};\n}  // namespace signalbox\n")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/generated/BundledKinds.h.tmp "${_kinds_header}")
file(COPY_FILE ${CMAKE_CURRENT_BINARY_DIR}/generated/BundledKinds.h.tmp
  ${CMAKE_CURRENT_BINARY_DIR}/generated/BundledKinds.h ONLY_IF_DIFFERENT)

add_library(signalbox_engine STATIC
  src/Engine.cpp
  src/Instruments.cpp
  src/Looper.cpp
  src/Ltc.cpp
  src/Tuner.cpp
    src/ChordText.cpp
    src/Tuning.cpp
  src/MidiEffects.cpp
  src/Modulator.cpp
  src/Sampler.cpp
  src/DrumSynth.cpp
  src/DrumRack.cpp
  src/SessionDrums.cpp
  src/Scene.cpp
  src/PatternText.cpp
  src/Quantize.cpp
  src/Session.cpp
  src/Rack.cpp
  src/Slot.cpp
  src/Stretch.cpp
  src/Wav.cpp
  src/Flac.cpp
  src/Mixer.cpp
  src/Loudness.cpp
  src/Spectrum.cpp
  src/SessionControls.cpp
  src/SessionMixing.cpp
  src/SessionCapture.cpp
  src/SessionLinks.cpp
  src/SessionPatterns.cpp
  src/SessionModulation.cpp
  src/SessionRacks.cpp
  src/SessionAutomation.cpp
  src/SessionMarkers.cpp
  src/SessionTemplates.cpp
  src/SessionCues.cpp
  src/SessionExport.cpp
  src/SessionFreeze.cpp
  src/SessionChordClip.cpp
  src/SessionClipOps.cpp
  src/SessionTimeEdit.cpp
  src/SessionTranspose.cpp
  src/SessionAudioEdit.cpp
  src/SessionTakes.cpp
  src/SessionMidiFx.cpp
  src/Transients.cpp
  src/AudioToMidi.cpp
  src/Sync.cpp
  src/SessionSignals.cpp
  src/TrackKinds.cpp
  src/SampleAnalysis.cpp
  src/SampleLibrary.cpp
  src/Preview.cpp
  src/SessionRelink.cpp
  ${CMAKE_CURRENT_BINARY_DIR}/generated/BundledKinds.h)
add_library(signalbox::engine ALIAS signalbox_engine)
target_include_directories(signalbox_engine PUBLIC include PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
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
