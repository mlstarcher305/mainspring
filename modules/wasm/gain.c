// A gain and pan effect: the smallest useful Signalbox WebAssembly module.
// Build: clang --target=wasm32 -O2 -nostdlib -Wl,--no-entry -o gain.wasm gain.c
// SPDX-License-Identifier: MIT
#include "signalbox.h"

static float gain = 1.0f, pan = 0.0f;
static float lgain = 1.0f, rgain = 1.0f;  // smoothed

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Wasm gain\",\"params\":["
           "{\"id\":\"gain\",\"name\":\"Gain\",\"min\":0,\"max\":2,\"default\":1},"
           "{\"id\":\"pan\",\"name\":\"Pan\",\"min\":-1,\"max\":1,\"default\":0}]}";
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    if (index == 0) gain = value;
    if (index == 1) pan = value;
}

SB_EXPORT("sb_process") void sb_process(int frames) {
    const float lt = gain * (pan > 0 ? 1.0f - pan : 1.0f), rt = gain * (pan < 0 ? 1.0f + pan : 1.0f);
    for (int i = 0; i < frames; i++) {
        lgain += (lt - lgain) * 0.002f;
        rgain += (rt - rgain) * 0.002f;
        sb_io[0][i] *= lgain;
        sb_io[1][i] *= rgain;
    }
}
