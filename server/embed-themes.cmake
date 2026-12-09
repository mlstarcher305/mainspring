# SPDX-License-Identifier: AGPL-3.0-or-later
# Writes the built-in themes (themes/*.json) into a C++ header, so every
# Signalbox (the app and signalboxd) has them without looking for files.
file(GLOB files "${DIR}/*.json")
list(SORT files)
set(out "// Generated from themes/*.json. Do not edit.\n#pragma once\nstruct BuiltinTheme { const char* file; const char* text; };\nstatic const BuiltinTheme kBuiltinThemes[] = {\n")
foreach(f IN LISTS files)
  file(READ "${f}" text)
  get_filename_component(name "${f}" NAME)
  string(APPEND out "  {\"themes/${name}\", R\"SBTHEME(${text})SBTHEME\"},\n")
endforeach()
string(APPEND out "};\n")
file(WRITE "${OUT}" "${out}")
