// Transpose: moves every note up or down by semitones (and octaves).
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o transpose.wasm transpose.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

static int semitones = 0, octaves = 0;
// What each held note was moved to, so its note-off follows (per channel).
static signed char moved[16][128];
static unsigned char held[16][128];

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Transpose\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"semitones\",\"name\":\"Semitones\",\"min\":-12,\"max\":12,\"default\":0},"
           "{\"id\":\"octaves\",\"name\":\"Octaves\",\"min\":-3,\"max\":3,\"default\":0}]}";
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    int v = (int)(value < 0 ? value - 0.5f : value + 0.5f);
    if (index == 0) semitones = v;
    if (index == 1) octaves = v;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    int ch = status & 15;
    if (sb_is_note_on(status, data2)) {
        int to = data1 + semitones + 12 * octaves;
        if (to < 0 || to > 127) return;  // off the keyboard: dropped
        moved[ch][data1] = (signed char)(to - data1);
        held[ch][data1] = 1;
        sb_send(status, to, data2, frame);
    } else if (sb_is_note_off(status, data2)) {
        if (!held[ch][data1]) { sb_send(status, data1, data2, frame); return; }
        held[ch][data1] = 0;
        sb_send(status, data1 + moved[ch][data1], data2, frame);
    } else {
        sb_send(status, data1, data2, frame);
    }
}

SB_EXPORT("sb_process_midi") int sb_process_midi(int frames) {
    (void)frames;
    return sb_sent();
}
