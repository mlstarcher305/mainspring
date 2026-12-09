# SPDX-License-Identifier: AGPL-3.0-or-later
add_executable(mainspring-engine-tests
  main.cpp
  clock_tests.cpp
  timing_tests.cpp
  render_tests.cpp
  slot_tests.cpp)
target_link_libraries(mainspring-engine-tests PRIVATE mainspring::engine doctest::doctest)
target_compile_definitions(mainspring-engine-tests PRIVATE
  MAINSPRING_SCENES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/scenes"
  MAINSPRING_REFERENCES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/references")
find_package(Threads REQUIRED)
target_link_libraries(mainspring-engine-tests PRIVATE Threads::Threads)

# Each doctest test suite becomes its own CTest entry so failures are easy to read.
foreach(suite clock timing render slot)
  add_test(NAME engine.${suite} COMMAND mainspring-engine-tests --test-suite=${suite})
endforeach()
