# SPDX-License-Identifier: AGPL-3.0-or-later
# The public API server: JSON-RPC over WebSocket, OSC over UDP and a small
# static file server, all driven by api/signalbox.openrpc.json. Plain C++20
# and POSIX sockets, no JUCE, so the headless host and the tests build anywhere.

# Compile the schema into the library so the server always enforces exactly
# the schema it was built with.
set(schema_json "${PROJECT_SOURCE_DIR}/api/signalbox.openrpc.json")
set(schema_header "${CMAKE_CURRENT_BINARY_DIR}/generated/SignalboxApiSchema.h")
add_custom_command(
  OUTPUT "${schema_header}"
  COMMAND ${CMAKE_COMMAND} -DIN=${schema_json} -DOUT=${schema_header} -P "${CMAKE_CURRENT_SOURCE_DIR}/embed-schema.cmake"
  DEPENDS "${schema_json}" "${CMAKE_CURRENT_SOURCE_DIR}/embed-schema.cmake"
  COMMENT "Embedding the API schema")

# The built-in themes, compiled in the same way.
file(GLOB theme_files CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/themes/*.json")
set(themes_header "${CMAKE_CURRENT_BINARY_DIR}/generated/SignalboxThemes.h")
add_custom_command(
  OUTPUT "${themes_header}"
  COMMAND ${CMAKE_COMMAND} -DDIR=${PROJECT_SOURCE_DIR}/themes -DOUT=${themes_header} -P "${CMAKE_CURRENT_SOURCE_DIR}/embed-themes.cmake"
  DEPENDS ${theme_files} "${CMAKE_CURRENT_SOURCE_DIR}/embed-themes.cmake"
  COMMENT "Embedding the built-in themes")

# The built-in layouts, the same way.
file(GLOB layout_files CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/layouts/*.json")
set(layouts_header "${CMAKE_CURRENT_BINARY_DIR}/generated/SignalboxLayouts.h")
add_custom_command(
  OUTPUT "${layouts_header}"
  COMMAND ${CMAKE_COMMAND} -DDIR=${PROJECT_SOURCE_DIR}/layouts -DOUT=${layouts_header} -DKIND=Layout -DFOLDER=layouts
          -P "${CMAKE_CURRENT_SOURCE_DIR}/embed-themes.cmake"
  DEPENDS ${layout_files} "${CMAKE_CURRENT_SOURCE_DIR}/embed-themes.cmake"
  COMMENT "Embedding the built-in layouts")

# The built-in project templates, the same way.
file(GLOB template_files CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/templates/*.json")
set(templates_header "${CMAKE_CURRENT_BINARY_DIR}/generated/SignalboxTemplates.h")
add_custom_command(
  OUTPUT "${templates_header}"
  COMMAND ${CMAKE_COMMAND} -DDIR=${PROJECT_SOURCE_DIR}/templates -DOUT=${templates_header} -DKIND=Template -DFOLDER=templates
          -P "${CMAKE_CURRENT_SOURCE_DIR}/embed-themes.cmake"
  DEPENDS ${template_files} "${CMAKE_CURRENT_SOURCE_DIR}/embed-themes.cmake"
  COMMENT "Embedding the built-in project templates")

# The rack presets that come with Signalbox, the same way.
file(GLOB rack_files CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/racks/*.json")
set(racks_header "${CMAKE_CURRENT_BINARY_DIR}/generated/SignalboxRacks.h")
add_custom_command(
  OUTPUT "${racks_header}"
  COMMAND ${CMAKE_COMMAND} -DDIR=${PROJECT_SOURCE_DIR}/racks -DOUT=${racks_header} -DKIND=RackPreset -DFOLDER=racks
          -P "${CMAKE_CURRENT_SOURCE_DIR}/embed-themes.cmake"
  DEPENDS ${rack_files} "${CMAKE_CURRENT_SOURCE_DIR}/embed-themes.cmake"
  COMMENT "Embedding the built-in rack presets")

add_library(signalbox_api STATIC
  src/Api.cpp
  src/Schema.cpp
  src/Protocol.cpp
  src/Server.cpp
  src/SessionApi.cpp
  src/SessionApiKinds.cpp
  src/SessionApiMarkers.cpp
  src/SessionApiCues.cpp
  src/SessionApiMidiFx.cpp
  src/SessionApiDrums.cpp
  src/SessionApiControls.cpp
  src/SessionApiClips.cpp
  src/ExtensionHost.cpp
  src/ApiHost.cpp
  src/ApiHostLibrary.cpp
  src/ApiHostPresets.cpp
  src/ApiHostSamples.cpp
  src/Themes.cpp
  src/Layouts.cpp
  "${schema_header}"
  "${themes_header}"
  "${layouts_header}"
  "${templates_header}"
  "${racks_header}")
add_library(signalbox::api ALIAS signalbox_api)
target_include_directories(signalbox_api
  PUBLIC include
  PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
find_package(Threads REQUIRED)
target_link_libraries(signalbox_api PUBLIC signalbox::engine nlohmann_json::nlohmann_json Threads::Threads)
set_target_properties(signalbox_api PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(NOT MSVC)
  target_compile_options(signalbox_api PRIVATE -Wall -Wextra -Wpedantic)
endif()
