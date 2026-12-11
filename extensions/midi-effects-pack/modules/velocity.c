// Velocity: sets how hard notes play. Scale and offset them, squeeze them
// into a range, or add a little random variation so repeated notes sound
// played by hand.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o velocity.wasm velocity.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

static float scale = 1.0f, lowest = 1.0f, highest = 127.0f, randomness = 0.0f;
static unsigned seed = 12345;

static float rnd(void) {  // -1 .. 1
    seed = seed * 1664525u + 1013904223u;
    return (float)(seed >> 9) / 4194304.0f - 1.0f;
}

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Velocity\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"scale\",\"name\":\"Scale\",\"min\":0,\"max\":2,\"default\":1},"
           "{\"id\":\"lowest\",\"name\":\"Lowest\",\"min\":1,\"max\":127,\"default\":1},"
           "{\"id\":\"highest\",\"name\":\"Highest\",\"min\":1,\"max\":127,\"default\":127},"
           "{\"id\":\"random\",\"name\":\"Humanize\",\"min\":0,\"max\":40,\"default\":0}]}";
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    if (index == 0) scale = value;
    if (index == 1) lowest = value;
    if (index == 2) highest = value;
    if (index == 3) randomness = value;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    if (sb_is_note_on(status, data2)) {
        float v = data2 * scale + rnd() * randomness;
        float lo = lowest < highest ? lowest : highest, hi = lowest < highest ? highest : lowest;
        if (v < lo) v = lo;
        if (v > hi) v = hi;
        sb_send(status, data1, sb_clampi((int)(v + 0.5f), 1, 127), frame);
    } else {
        sb_send(status, data1, data2, frame);
    }
}

SB_EXPORT("sb_process_midi") int sb_process_midi(int frames) {
    (void)frames;
    return sb_sent();
}
