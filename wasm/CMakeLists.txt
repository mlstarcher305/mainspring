# SPDX-License-Identifier: AGPL-3.0-or-later
# WebAssembly audio modules (M11), run by the WebAssembly Micro Runtime
# (WAMR, Apache-2.0 WITH LLVM-exception) in its fast interpreter. Kept out
# of the engine library like Faust and Link.
include(FetchContent)
FetchContent_Declare(wamr
  GIT_REPOSITORY https://github.com/bytecodealliance/wasm-micro-runtime.git
  GIT_TAG WAMR-2.4.6
  GIT_SHALLOW ON
  SOURCE_SUBDIR no-cmake-here)
FetchContent_MakeAvailable(wamr)

if(APPLE)
  set(WAMR_BUILD_PLATFORM "darwin")
elseif(WIN32)
  set(WAMR_BUILD_PLATFORM "windows")
else()
  set(WAMR_BUILD_PLATFORM "linux")
endif()
set(signalbox_wamr_universal OFF)
if(APPLE AND CMAKE_OSX_ARCHITECTURES MATCHES "arm64" AND CMAKE_OSX_ARCHITECTURES MATCHES "x86_64")
  set(signalbox_wamr_universal ON)
endif()
if(signalbox_wamr_universal)
  set(WAMR_BUILD_TARGET "X86_64")  # replaced per architecture below
elseif(CMAKE_OSX_ARCHITECTURES MATCHES "arm64" OR CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64|AARCH64)$")
  set(WAMR_BUILD_TARGET "AARCH64")
else()
  set(WAMR_BUILD_TARGET "X86_64")
endif()

# A small, predictable runtime: the fast interpreter only, no WASI, no libc,
# no threads, and bounds checked in software (no signal handlers in the host).
set(WAMR_BUILD_INTERP 1)
set(WAMR_BUILD_FAST_INTERP 1)
set(WAMR_BUILD_AOT 0)
set(WAMR_BUILD_JIT 0)
set(WAMR_BUILD_FAST_JIT 0)
set(WAMR_BUILD_LIBC_BUILTIN 0)
set(WAMR_BUILD_LIBC_WASI 0)
set(WAMR_BUILD_LIB_PTHREAD 0)
set(WAMR_BUILD_THREAD_MGR 0)
set(WAMR_BUILD_SIMD 0)
set(WAMR_BUILD_REF_TYPES 1)  # current Rust and clang emit it by default
set(WAMR_BUILD_BULK_MEMORY 1)
set(WAMR_DISABLE_HW_BOUND_CHECK 1)
set(WAMR_DISABLE_STACK_HW_BOUND_CHECK 1)
set(WAMR_BUILD_MEMORY_PROFILING 0)
# Modules may not import functions, so the native-call trampoline is never
# used: the portable C one avoids per-architecture assembly (and universal
# macOS builds need no special case for it).
set(WAMR_BUILD_INVOKE_NATIVE_GENERAL 1)
set(WAMR_ROOT_DIR ${wamr_SOURCE_DIR})
include(${wamr_SOURCE_DIR}/build-scripts/runtime_lib.cmake)

add_library(signalbox_wamr STATIC ${WAMR_RUNTIME_LIB_SOURCE})
set_target_properties(signalbox_wamr PROPERTIES POSITION_INDEPENDENT_CODE ON C_STANDARD 99)
target_include_directories(signalbox_wamr PUBLIC ${wamr_SOURCE_DIR}/core/iwasm/include)
if(signalbox_wamr_universal)
  remove_definitions(-DBUILD_TARGET_X86_64)
  target_compile_options(signalbox_wamr PRIVATE
    "SHELL:-Xarch_x86_64 -DBUILD_TARGET_X86_64" "SHELL:-Xarch_arm64 -DBUILD_TARGET_AARCH64")
endif()
# Third-party code: keep our warnings out of it.
target_compile_options(signalbox_wamr PRIVATE -w)
find_package(Threads REQUIRED)
target_link_libraries(signalbox_wamr PUBLIC Threads::Threads ${CMAKE_DL_LIBS} m)

add_library(signalbox_wasm STATIC src/WasmModule.cpp)
add_library(signalbox::wasm ALIAS signalbox_wasm)
target_include_directories(signalbox_wasm PUBLIC include)
target_link_libraries(signalbox_wasm PUBLIC signalbox::engine PRIVATE signalbox_wamr nlohmann_json::nlohmann_json)
set_target_properties(signalbox_wasm PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_definitions(signalbox_wasm PUBLIC SIGNALBOX_WITH_WASM=1)
