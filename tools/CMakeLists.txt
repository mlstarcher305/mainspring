# SPDX-License-Identifier: AGPL-3.0-or-later
add_executable(signalbox-render render.cpp)
target_link_libraries(signalbox-render PRIVATE signalbox::engine)

add_executable(signalboxd signalboxd.cpp)
target_link_libraries(signalboxd PRIVATE signalbox::api)
target_compile_definitions(signalboxd PRIVATE SIGNALBOX_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
if(SIGNALBOX_WITH_FAUST)
  target_link_libraries(signalboxd PRIVATE signalbox::faust)
  target_compile_definitions(signalboxd PRIVATE SIGNALBOX_WITH_FAUST=1)
else()
  target_compile_definitions(signalboxd PRIVATE SIGNALBOX_WITH_FAUST=0)
endif()
