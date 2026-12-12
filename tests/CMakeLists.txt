# SPDX-License-Identifier: AGPL-3.0-or-later
add_executable(signalbox-engine-tests
  main.cpp
  clock_tests.cpp
  timing_tests.cpp
  render_tests.cpp
  slot_tests.cpp
  session_tests.cpp
  mixer_tests.cpp
  sync_tests.cpp
  signal_tests.cpp
  show_tests.cpp
  controls_tests.cpp
  looper_tests.cpp
  ltc_tests.cpp
  spectrum_tests.cpp
  audio_to_midi_tests.cpp
  pattern_tests.cpp
  modulation_tests.cpp
  kinds_tests.cpp
  groups_tests.cpp
  freeze_tests.cpp
  clip_ops_tests.cpp
  lane_tests.cpp
  samples_tests.cpp
  robust_tests.cpp
  sampler_tests.cpp
  drums_tests.cpp
  swing_tests.cpp
  midi_out_tests.cpp
  midi_fx_tests.cpp
  slots_tests.cpp
  rack_tests.cpp
  automation_tests.cpp
  cue_tests.cpp)
target_link_libraries(signalbox-engine-tests PRIVATE signalbox::engine doctest::doctest)
target_compile_definitions(signalbox-engine-tests PRIVATE
  SIGNALBOX_SCENES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/scenes"
  SIGNALBOX_KINDS_DIR="${PROJECT_SOURCE_DIR}/kinds"
  SIGNALBOX_REFERENCES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/references")
find_package(Threads REQUIRED)
target_link_libraries(signalbox-engine-tests PRIVATE Threads::Threads)

# Public API server (M5).
add_executable(signalbox-api-tests main.cpp api_tests.cpp)
target_link_libraries(signalbox-api-tests PRIVATE signalbox::api doctest::doctest Threads::Threads)
target_compile_definitions(signalbox-api-tests PRIVATE SIGNALBOX_EXAMPLES_DIR="${PROJECT_SOURCE_DIR}/examples")
add_test(NAME api.server COMMAND signalbox-api-tests)

# Each doctest test suite becomes its own CTest entry so failures are easy to read.
foreach(suite clock timing render slot session mixer sync signal show controls kinds groups freeze clipops samples sampler drums swing midiout robust slots midifx rack automation cues)
  add_test(NAME engine.${suite} COMMAND signalbox-engine-tests --test-suite=${suite})
endforeach()

if(SIGNALBOX_WITH_FAUST)
  add_executable(signalbox-faust-tests main.cpp faust_tests.cpp module_tests.cpp)
  target_link_libraries(signalbox-faust-tests PRIVATE signalbox::faust doctest::doctest Threads::Threads)
  target_compile_definitions(signalbox-faust-tests PRIVATE
    SIGNALBOX_EXAMPLES_DIR="${PROJECT_SOURCE_DIR}/examples"
    SIGNALBOX_MODULES_DIR="${PROJECT_SOURCE_DIR}/modules"
    SIGNALBOX_EXTENSIONS_DIR="${PROJECT_SOURCE_DIR}/extensions"
    SIGNALBOX_REFERENCES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/references")
  add_test(NAME faust.hotswap COMMAND signalbox-faust-tests --test-suite=faust)
  set_tests_properties(faust.hotswap PROPERTIES TIMEOUT 600)
  # The starter instruments and effects in modules/ (see docs/faust-modules.md).
  add_test(NAME faust.modules COMMAND signalbox-faust-tests --test-suite=modules)
  set_tests_properties(faust.modules PROPERTIES TIMEOUT 900)
endif()

if(SIGNALBOX_WITH_LINK)
  add_executable(signalbox-link-tests main.cpp link_tests.cpp)
  target_link_libraries(signalbox-link-tests PRIVATE signalbox::link doctest::doctest Threads::Threads)
  add_test(NAME sync.link COMMAND signalbox-link-tests)
endif()

if(SIGNALBOX_WITH_WASM)
  add_executable(signalbox-wasm-tests main.cpp wasm_tests.cpp)
  target_link_libraries(signalbox-wasm-tests PRIVATE signalbox::wasm doctest::doctest Threads::Threads)
  target_compile_definitions(signalbox-wasm-tests PRIVATE SIGNALBOX_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
  add_test(NAME wasm.modules COMMAND signalbox-wasm-tests)
endif()
