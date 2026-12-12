# SPDX-License-Identifier: AGPL-3.0-or-later
# CLAP plugin hosting. CLAP (MIT) is a set of C headers; the host code here
# needs nothing else, so it works in signalboxd as well as in the app. Kept
# out of the engine library like Faust, WebAssembly and Link.
include(FetchContent)
FetchContent_Declare(clap
  GIT_REPOSITORY https://github.com/free-audio/clap.git
  GIT_TAG 1.2.2
  GIT_SHALLOW ON
  SOURCE_SUBDIR no-cmake-here)
FetchContent_MakeAvailable(clap)

add_library(signalbox_clap STATIC src/ClapModule.cpp)
add_library(signalbox::clap ALIAS signalbox_clap)
target_include_directories(signalbox_clap PUBLIC include)
target_include_directories(signalbox_clap SYSTEM PUBLIC ${clap_SOURCE_DIR}/include)
target_link_libraries(signalbox_clap PUBLIC signalbox::engine PRIVATE ${CMAKE_DL_LIBS})
target_compile_definitions(signalbox_clap PUBLIC SIGNALBOX_WITH_CLAP=1)
set(SIGNALBOX_CLAP_INCLUDE ${clap_SOURCE_DIR}/include PARENT_SCOPE)  # for the test plugins
