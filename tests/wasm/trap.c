// Traps on its third block: the host must stop it without crashing.
// SPDX-License-Identifier: MIT
#include "../../modules/wasm/signalbox.h"
static int blocks;
SB_EXPORT("sb_process") void sb_process(int frames) {
    if (++blocks == 3) __builtin_trap();
    for (int i = 0; i < frames; i++) { sb_io[0][i] *= 0.5f; sb_io[1][i] *= 0.5f; }
}
