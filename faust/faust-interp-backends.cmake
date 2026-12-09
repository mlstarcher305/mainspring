# Builds libfaust with only the interpreter backend: no LLVM, no other
# languages. Used as an initial cache file for the Faust build.
foreach(b C CPP CMAJOR CSHARP DLANG FIR JAVA JULIA JSFX LINEN LLVM NNX OLDCPP RUST TEMPLATE WASM VHDL INTERP_COMP JAX SDF3 CODEBOX)
  set(${b}_BACKEND OFF CACHE STRING "" FORCE)
endforeach()
set(INTERP_BACKEND STATIC CACHE STRING "" FORCE)
