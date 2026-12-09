# SPDX-License-Identifier: AGPL-3.0-or-later
# The public API server: JSON-RPC over WebSocket, OSC over UDP and a small
# static file server, all driven by api/mainspring.openrpc.json. Plain C++20
# and POSIX sockets, no JUCE, so the headless host and the tests build anywhere.

# Compile the schema into the library so the server always enforces exactly
# the schema it was built with.
set(schema_json "${PROJECT_SOURCE_DIR}/api/mainspring.openrpc.json")
set(schema_header "${CMAKE_CURRENT_BINARY_DIR}/generated/MainspringApiSchema.h")
add_custom_command(
  OUTPUT "${schema_header}"
  COMMAND ${CMAKE_COMMAND} -DIN=${schema_json} -DOUT=${schema_header} -P "${CMAKE_CURRENT_SOURCE_DIR}/embed-schema.cmake"
  DEPENDS "${schema_json}" "${CMAKE_CURRENT_SOURCE_DIR}/embed-schema.cmake"
  COMMENT "Embedding the API schema")

add_library(mainspring_api STATIC
  src/Api.cpp
  src/Schema.cpp
  src/Protocol.cpp
  src/Server.cpp
  src/SessionApi.cpp
  src/ExtensionHost.cpp
  src/ApiHost.cpp
  "${schema_header}")
add_library(mainspring::api ALIAS mainspring_api)
target_include_directories(mainspring_api
  PUBLIC include
  PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
find_package(Threads REQUIRED)
target_link_libraries(mainspring_api PUBLIC mainspring::engine nlohmann_json::nlohmann_json Threads::Threads)
set_target_properties(mainspring_api PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(NOT MSVC)
  target_compile_options(mainspring_api PRIVATE -Wall -Wextra -Wpedantic)
endif()
