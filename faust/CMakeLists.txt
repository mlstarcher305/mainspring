# SPDX-License-Identifier: AGPL-3.0-or-later
# Faust support (M3): compile Faust code at runtime into audio modules.
#
# libfaust (GPL-2.0-or-later with exceptions; compatible with Signalbox's
# AGPLv3) is built from source with only its interpreter backend, so no extra
# installs are needed. Set SIGNALBOX_FAUST_SOURCE_DIR to a Faust checkout whose
# build/lib/libfaust.a is already built to skip that step.
include(ExternalProject)

set(SIGNALBOX_FAUST_VERSION "2.95.5" CACHE STRING "Faust release to build")
set(SIGNALBOX_FAUST_SOURCE_DIR "" CACHE PATH "Prebuilt Faust checkout (optional)")
# The faustlibraries commit pinned by that Faust release.
set(SIGNALBOX_FAUST_LIBRARIES_COMMIT "d02cd2479fa657bf25e0fe714efb01a26e33d811")

if(SIGNALBOX_FAUST_SOURCE_DIR)
  set(faust_src "${SIGNALBOX_FAUST_SOURCE_DIR}")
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
    GIT_TAG ${SIGNALBOX_FAUST_VERSION}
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
  GIT_TAG ${SIGNALBOX_FAUST_LIBRARIES_COMMIT})
FetchContent_MakeAvailable(faustlibraries)
set(SIGNALBOX_FAUST_LIBRARIES_DIR "${faustlibraries_SOURCE_DIR}" CACHE INTERNAL "")

add_library(libfaust_static STATIC IMPORTED GLOBAL)
set_target_properties(libfaust_static PROPERTIES IMPORTED_LOCATION "${faust_src}/build/lib/libfaust.a")
add_dependencies(libfaust_static faust_ext)

add_library(signalbox_faust STATIC src/FaustModule.cpp)
add_library(signalbox::faust ALIAS signalbox_faust)
add_dependencies(signalbox_faust faust_ext)
target_include_directories(signalbox_faust PUBLIC include PRIVATE "${faust_src}/architecture")
target_link_libraries(signalbox_faust PUBLIC signalbox::engine PRIVATE libfaust_static)
find_package(Threads REQUIRED)
target_link_libraries(signalbox_faust PRIVATE Threads::Threads)
target_compile_definitions(signalbox_faust PRIVATE SIGNALBOX_FAUST_LIBRARIES_DIR="${faustlibraries_SOURCE_DIR}"
  SIGNALBOX_FAUST_SOUNDS_DIR="${PROJECT_SOURCE_DIR}/modules/samples")
set_target_properties(signalbox_faust PROPERTIES POSITION_INDEPENDENT_CODE ON)
