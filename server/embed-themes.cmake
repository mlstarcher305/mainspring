# SPDX-License-Identifier: AGPL-3.0-or-later
# Writes the built-in themes (themes/*.json) into a C++ header, so every
# Signalbox (the app and signalboxd) has them without looking for files.
# The built-in layouts (layouts/*.json) use the same script with
# -DKIND=Layout -DFOLDER=layouts.
if(NOT KIND)
  set(KIND Theme)
endif()
if(NOT FOLDER)
  set(FOLDER themes)
endif()
file(GLOB files "${DIR}/*.json")
list(SORT files)
set(out "// Generated from ${FOLDER}/*.json. Do not edit.\n#pragma once\nstruct Builtin${KIND} { const char* file; const char* text; };\nstatic const Builtin${KIND} kBuiltin${KIND}s[] = {\n")
foreach(f IN LISTS files)
  file(READ "${f}" text)
  get_filename_component(name "${f}" NAME)
  string(APPEND out "  {\"${FOLDER}/${name}\", R\"SBTHEME(${text})SBTHEME\"},\n")
endforeach()
string(APPEND out "};\n")
file(WRITE "${OUT}" "${out}")
