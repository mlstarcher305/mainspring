# SPDX-License-Identifier: AGPL-3.0-or-later
add_executable(mainspring-render render.cpp)
target_link_libraries(mainspring-render PRIVATE mainspring::engine)
