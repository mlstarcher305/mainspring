# SPDX-License-Identifier: AGPL-3.0-or-later
add_executable(mainspring-render render.cpp)
target_link_libraries(mainspring-render PRIVATE mainspring::engine)

add_executable(mainspringd mainspringd.cpp)
target_link_libraries(mainspringd PRIVATE mainspring::api)
target_compile_definitions(mainspringd PRIVATE MAINSPRING_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
if(MAINSPRING_WITH_FAUST)
  target_link_libraries(mainspringd PRIVATE mainspring::faust)
  target_compile_definitions(mainspringd PRIVATE MAINSPRING_WITH_FAUST=1)
else()
  target_compile_definitions(mainspringd PRIVATE MAINSPRING_WITH_FAUST=0)
endif()
