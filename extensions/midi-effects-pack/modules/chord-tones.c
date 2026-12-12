// Chord tones: moves every note to the nearest note of the chord playing on
// the track's clock (or of the clock's key), so anything played fits the song.
// It shows how a module reads the key and chords: export sb_harmony.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o chord-tones.wasm chord-tones.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

static int follow = 0;  // 0 the chord (the key where there is none), 1 the key only
static int keyRoot, keyMask, chordRoot, chordMask;
// What each held note was moved to, so its note-off follows (per channel).
static signed char moved[16][128];
static unsigned char held[16][128];

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Chord tones\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"follow\",\"name\":\"Follow\",\"min\":0,\"max\":1,\"default\":0,\"choices\":[\"Chord\",\"Key\"]}]}";
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    if (index == 0) follow = value >= 0.5f;
}

SB_EXPORT("sb_harmony") void sb_harmony(int kRoot, int kMask, int cRoot, int cMask) {
    keyRoot = kRoot; keyMask = kMask; chordRoot = cRoot; chordMask = cMask;
}

static int in_mask(int pitch, int root, int mask) { return (mask >> ((((pitch - root) % 12) + 12) % 12)) & 1; }

// The nearest pitch inside the mask; a tie goes down.
static int nearest(int pitch, int root, int mask) {
    for (int d = 0; d < 12; ++d) {
        if (pitch - d >= 0 && in_mask(pitch - d, root, mask)) return pitch - d;
        if (pitch + d <= 127 && in_mask(pitch + d, root, mask)) return pitch + d;
    }
    return pitch;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    int ch = status & 15;
    if (sb_is_note_on(status, data2)) {
        int to = data1;
        if (!follow && chordMask) to = nearest(data1, chordRoot, chordMask);
        else if (keyMask) to = nearest(data1, keyRoot, keyMask);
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
