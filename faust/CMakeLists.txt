# SPDX-License-Identifier: AGPL-3.0-or-later
# Faust support (M3): compile Faust code at runtime into audio modules.
#
# libfaust (GPL-2.0-or-later with exceptions; compatible with Mainspring's
# AGPLv3) is built from source with only its interpreter backend, so no extra
# installs are needed. Set MAINSPRING_FAUST_SOURCE_DIR to a Faust checkout whose
# build/lib/libfaust.a is already built to skip that step.
include(ExternalProject)

set(MAINSPRING_FAUST_VERSION "2.95.5" CACHE STRING "Faust release to build")
set(MAINSPRING_FAUST_SOURCE_DIR "" CACHE PATH "Prebuilt Faust checkout (optional)")
# The faustlibraries commit pinned by that Faust release.
set(MAINSPRING_FAUST_LIBRARIES_COMMIT "d02cd2479fa657bf25e0fe714efb01a26e33d811")

if(MAINSPRING_FAUST_SOURCE_DIR)
  set(faust_src "${MAINSPRING_FAUST_SOURCE_DIR}")
  add_custom_target(faust_ext)
else()
  set(faust_src "${CMAKE_BINARY_DIR}/_deps/faust-src")
  set(faust_osx_args "")
  if(APPLE)
    list(JOIN CMAKE_OSX_ARCHITECTURES "|" faust_archs)
    set(faust_osx_args "-DCMAKE_OSX_ARCHITECTURES=${faust_archs}" "-DCMAKE_OSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}")
  endif()
  ExternalProject_Add(faust_ext
    GIT_REPOSITORY https://github.com/grame-cncm/faust.git
    GIT_TAG ${MAINSPRING_FAUST_VERSION}
    GIT_SHALLOW ON
    GIT_SUBMODULES ""
    GIT_PROGRESS OFF
    UPDATE_DISCONNECTED ON
    SOURCE_DIR "${faust_src}"
    BINARY_DIR "${CMAKE_BINARY_DIR}/_deps/faust-build"
    SOURCE_SUBDIR build
    LIST_SEPARATOR |
    CMAKE_ARGS
      -C ${CMAKE_CURRENT_SOURCE_DIR}/faust-interp-backends.cmake
      -DINCLUDE_EXECUTABLE=OFF -DINCLUDE_STATIC=ON -DINCLUDE_DYNAMIC=OFF
      -DINCLUDE_OSC=OFF -DINCLUDE_HTTP=OFF -DINCLUDE_ITP=OFF -DINCLUDE_LLVM=OFF -DUSE_LLVM_CONFIG=OFF
      -DCMAKE_BUILD_TYPE=Release -DCMAKE_POSITION_INDEPENDENT_CODE=ON
      ${faust_osx_args}
    BUILD_COMMAND ${CMAKE_COMMAND} --build <BINARY_DIR> --config Release --parallel
    INSTALL_COMMAND ""
    BUILD_BYPRODUCTS "${faust_src}/build/lib/libfaust.a")
endif()

FetchContent_Declare(faustlibraries
  GIT_REPOSITORY https://github.com/grame-cncm/faustlibraries.git
  GIT_TAG ${MAINSPRING_FAUST_LIBRARIES_COMMIT})
FetchContent_MakeAvailable(faustlibraries)
set(MAINSPRING_FAUST_LIBRARIES_DIR "${faustlibraries_SOURCE_DIR}" CACHE INTERNAL "")

add_library(libfaust_static STATIC IMPORTED GLOBAL)
set_target_properties(libfaust_static PROPERTIES IMPORTED_LOCATION "${faust_src}/build/lib/libfaust.a")
add_dependencies(libfaust_static faust_ext)

add_library(mainspring_faust STATIC src/FaustModule.cpp)
add_library(mainspring::faust ALIAS mainspring_faust)
add_dependencies(mainspring_faust faust_ext)
target_include_directories(mainspring_faust PUBLIC include PRIVATE "${faust_src}/architecture")
target_link_libraries(mainspring_faust PUBLIC mainspring::engine PRIVATE libfaust_static)
find_package(Threads REQUIRED)
target_link_libraries(mainspring_faust PRIVATE Threads::Threads)
target_compile_definitions(mainspring_faust PRIVATE MAINSPRING_FAUST_LIBRARIES_DIR="${faustlibraries_SOURCE_DIR}"
  MAINSPRING_FAUST_SOUNDS_DIR="${PROJECT_SOURCE_DIR}/modules/samples")
set_target_properties(mainspring_faust PROPERTIES POSITION_INDEPENDENT_CODE ON)
