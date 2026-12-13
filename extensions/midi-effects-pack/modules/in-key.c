// In key: every note gets one or two more beside it, so many steps of the
// clock's key above or below: play a melody and it comes out in thirds,
// sixths or tenths that stay in the key, the way two singers harmonize.
// Where the clock has no key the steps are those of C major.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o in-key.wasm in-key.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

static int steps[2] = {2, 0};
static float level = 0.8f;
static int keep = 1;
static int keyRoot, keyMask;

// The notes that were added to each held key (-1 = none), so they end
// with it wherever the key has gone since.
static signed char added[16][128][2];
static int ready;

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"In key\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"first\",\"name\":\"First voice\",\"min\":-9,\"max\":9,\"default\":2,\"unit\":\"steps\"},"
           "{\"id\":\"second\",\"name\":\"Second voice\",\"min\":-9,\"max\":9,\"default\":0,\"unit\":\"steps\"},"
           "{\"id\":\"level\",\"name\":\"Level\",\"min\":0.1,\"max\":1,\"default\":0.8},"
           "{\"id\":\"played\",\"name\":\"The note played\",\"min\":0,\"max\":1,\"default\":1,"
           "\"choices\":[\"Left out\",\"Sounds too\"]}]}";
}

SB_EXPORT("sb_init") int sb_init(double sampleRate, int maxBlock) {
    (void)sampleRate; (void)maxBlock;
    for (int c = 0; c < 16; c++)
        for (int k = 0; k < 128; k++) added[c][k][0] = added[c][k][1] = -1;
    ready = 1;
    return 0;
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    int v = (int)(value < 0 ? value - 0.5f : value + 0.5f);
    if (index == 0) steps[0] = sb_clampi(v, -9, 9);
    if (index == 1) steps[1] = sb_clampi(v, -9, 9);
    if (index == 2) level = value < 0.1f ? 0.1f : value > 1.0f ? 1.0f : value;
    if (index == 3) keep = value >= 0.5f;
}

SB_EXPORT("sb_harmony") void sb_harmony(int kRoot, int kMask, int cRoot, int cMask) {
    (void)cRoot; (void)cMask;
    keyRoot = kRoot; keyMask = kMask;
}

static int in_key(int pitch) {
    // No key here: C major.
    int root = keyMask ? keyRoot : 0, mask = keyMask ? keyMask : 0xAB5;
    return (mask >> ((((pitch - root) % 12) + 12) % 12)) & 1;
}

// The pitch so many notes of the key above (or below) this one, or -1
// where that is off the keyboard.
static int away(int pitch, int by) {
    int dir = by < 0 ? -1 : 1;
    for (int left = by * dir; left > 0;) {
        pitch += dir;
        if (pitch < 0 || pitch > 127) return -1;
        if (in_key(pitch)) left--;
    }
    return pitch;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    int ch = status & 15, key = data1 & 127;
    if (!ready) sb_init(48000.0, 0);
    if (sb_is_note_on(status, data2)) {
        if (keep) sb_send(status, key, data2, frame);
        int soft = sb_clampi((int)(data2 * level + 0.5f), 1, 127);
        for (int v = 0; v < 2; v++) {
            // A key pressed again before it was let go: its old voice ends first.
            if (added[ch][key][v] >= 0) sb_send(0x80 | ch, added[ch][key][v], 0, frame);
            int to = steps[v] ? away(key, steps[v]) : -1;
            // Two voices on the same note are one.
            if (v == 1 && to == added[ch][key][0]) to = -1;
            added[ch][key][v] = (signed char)to;
            if (to >= 0) sb_send(0x90 | ch, to, soft, frame);
        }
    } else if (sb_is_note_off(status, data2)) {
        // The played note's end always passes: it may have started before
        // "Left out" was chosen.
        sb_send(status, key, data2, frame);
        for (int v = 0; v < 2; v++) {
            if (added[ch][key][v] >= 0) sb_send(0x80 | ch, added[ch][key][v], 0, frame);
            added[ch][key][v] = -1;
        }
    } else {
        // Everything else passes. All notes off lets go of the added notes.
        if ((status & 0xF0) == 0xB0 && data1 == 123)
            for (int k = 0; k < 128; k++)
                for (int v = 0; v < 2; v++) {
                    if (added[ch][k][v] >= 0) sb_send(0x80 | ch, added[ch][k][v], 0, frame);
                    added[ch][k][v] = -1;
                }
        sb_send(status, data1, data2, frame);
    }
}

SB_EXPORT("sb_process_midi") int sb_process_midi(int frames) {
    (void)frames;
    return sb_sent();
}
