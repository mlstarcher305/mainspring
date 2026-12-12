// Two parameters that say their unit, one with a middle: for the host's tests.
// SPDX-License-Identifier: MIT
// Build: clang --target=wasm32 -O2 -nostdlib -Wl,--no-entry -o units.wasm units.c
#include "../../modules/wasm/signalbox.h"
SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Units\",\"params\":["
           "{\"id\":\"cutoff\",\"name\":\"Cutoff\",\"min\":20,\"max\":20000,\"default\":1000,\"unit\":\"Hz\",\"mid\":632},"
           "{\"id\":\"time\",\"name\":\"Time\",\"min\":0,\"max\":100,\"default\":25,\"unit\":\"ms\"},"
           "{\"id\":\"plain\",\"name\":\"Plain\",\"min\":-60,\"max\":0,\"default\":-18}]}";
}
SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) { (void)index; (void)value; }
SB_EXPORT("sb_process") void sb_process(int frames) { (void)frames; }
