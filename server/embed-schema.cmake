# SPDX-License-Identifier: AGPL-3.0-or-later
# Writes the API schema into a C++ header as a string constant. The text is
# split into chunks so no single string literal hits compiler limits.
file(READ "${IN}" text)
string(LENGTH "${text}" len)
set(out "// Generated from api/mainspring.openrpc.json. Do not edit.\n#pragma once\nstatic const char kMainspringApiSchema[] =\n")
set(pos 0)
while(pos LESS len)
  string(SUBSTRING "${text}" ${pos} 2000 chunk)
  string(APPEND out "R\"MSAPI(${chunk})MSAPI\"\n")
  math(EXPR pos "${pos} + 2000")
endwhile()
string(APPEND out ";\n")
file(WRITE "${OUT}" "${out}")
