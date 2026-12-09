# SPDX-License-Identifier: AGPL-3.0-or-later
# Ableton Link (GPL-2.0-or-later, used here under GPLv3+, which is compatible
# with the AGPLv3) as an external clock for the engine. Kept out of the engine
# library so the engine stays dependency-free.
add_library(signalbox_link STATIC src/LinkClock.cpp)
add_library(signalbox::link ALIAS signalbox_link)
target_include_directories(signalbox_link PUBLIC include)
target_link_libraries(signalbox_link PUBLIC signalbox::engine PRIVATE Ableton::Link)
set_target_properties(signalbox_link PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_definitions(signalbox_link PUBLIC SIGNALBOX_WITH_LINK=1)
