// Key range: lets through only the notes between two keys and between two
// velocities. Put one on each of two tracks that listen to the same keyboard
// and the keyboard is split between them, or layered by how hard it is played.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o range.wasm range.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

static int low = 0, high = 127, soft = 1, hard = 127;
// The notes that were let through, so each one's note-off follows even if the range has moved since (per channel).
static unsigned char passed[16][128];

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Key range\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"low\",\"name\":\"Lowest key\",\"min\":0,\"max\":127,\"default\":0},"
           "{\"id\":\"high\",\"name\":\"Highest key\",\"min\":0,\"max\":127,\"default\":127},"
           "{\"id\":\"soft\",\"name\":\"Softest velocity\",\"min\":1,\"max\":127,\"default\":1},"
           "{\"id\":\"hard\",\"name\":\"Hardest velocity\",\"min\":1,\"max\":127,\"default\":127}]}";
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    int v = (int)(value + 0.5f);
    if (v < 0) v = 0;
    if (v > 127) v = 127;
    if (index == 0) low = v;
    if (index == 1) high = v;
    if (index == 2) soft = v < 1 ? 1 : v;
    if (index == 3) hard = v < 1 ? 1 : v;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    int ch = status & 15;
    if (sb_is_note_on(status, data2)) {
        if (data1 < low || data1 > high || data2 < soft || data2 > hard) return;
        passed[ch][data1 & 127] = 1;
        sb_send(status, data1, data2, frame);
    } else if (sb_is_note_off(status, data2)) {
        // A note-off for a key that was kept out has nothing to end.
        if (!passed[ch][data1 & 127]) return;
        passed[ch][data1 & 127] = 0;
        sb_send(status, data1, data2, frame);
    } else if ((status & 0xF0) == 0xA0) {
        // One key's pressure goes with its note.
        if (passed[ch][data1 & 127]) sb_send(status, data1, data2, frame);
    } else {
        // All notes off ends everything downstream, so nothing is owed a note-off after it.
        if ((status & 0xF0) == 0xB0 && data1 == 123)
            for (int k = 0; k < 128; ++k) passed[ch][k] = 0;
        sb_send(status, data1, data2, frame);  // controllers, bends and the rest pass
    }
}

SB_EXPORT("sb_process_midi") int sb_process_midi(int frames) {
    (void)frames;
    return sb_sent();
}
