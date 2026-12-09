# SPDX-License-Identifier: AGPL-3.0-or-later
add_executable(mainspring-engine-tests
  main.cpp
  clock_tests.cpp
  timing_tests.cpp
  render_tests.cpp
  slot_tests.cpp
  session_tests.cpp
  mixer_tests.cpp)
target_link_libraries(mainspring-engine-tests PRIVATE mainspring::engine doctest::doctest)
target_compile_definitions(mainspring-engine-tests PRIVATE
  MAINSPRING_SCENES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/scenes"
  MAINSPRING_REFERENCES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/references")
find_package(Threads REQUIRED)
target_link_libraries(mainspring-engine-tests PRIVATE Threads::Threads)

# Public API server (M5).
add_executable(mainspring-api-tests main.cpp api_tests.cpp)
target_link_libraries(mainspring-api-tests PRIVATE mainspring::api doctest::doctest Threads::Threads)
target_compile_definitions(mainspring-api-tests PRIVATE MAINSPRING_EXAMPLES_DIR="${PROJECT_SOURCE_DIR}/examples")
add_test(NAME api.server COMMAND mainspring-api-tests)

# Each doctest test suite becomes its own CTest entry so failures are easy to read.
foreach(suite clock timing render slot session mixer)
  add_test(NAME engine.${suite} COMMAND mainspring-engine-tests --test-suite=${suite})
endforeach()

if(MAINSPRING_WITH_FAUST)
  add_executable(mainspring-faust-tests main.cpp faust_tests.cpp module_tests.cpp)
  target_link_libraries(mainspring-faust-tests PRIVATE mainspring::faust doctest::doctest Threads::Threads)
  target_compile_definitions(mainspring-faust-tests PRIVATE
    MAINSPRING_EXAMPLES_DIR="${PROJECT_SOURCE_DIR}/examples"
    MAINSPRING_MODULES_DIR="${PROJECT_SOURCE_DIR}/modules"
    MAINSPRING_REFERENCES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/references")
  add_test(NAME faust.hotswap COMMAND mainspring-faust-tests --test-suite=faust)
  set_tests_properties(faust.hotswap PROPERTIES TIMEOUT 600)
  # The starter instruments and effects in modules/ (see docs/faust-modules.md).
  add_test(NAME faust.modules COMMAND mainspring-faust-tests --test-suite=modules)
  set_tests_properties(faust.modules PROPERTIES TIMEOUT 900)
endif()
