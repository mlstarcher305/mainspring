// Imports a host function, which Signalbox refuses.
// SPDX-License-Identifier: MIT
#include "../../modules/wasm/signalbox.h"
__attribute__((import_module("env"), import_name("printf"))) int host_print(const char*);
SB_EXPORT("sb_process") void sb_process(int frames) { (void)frames; host_print("hi"); }
