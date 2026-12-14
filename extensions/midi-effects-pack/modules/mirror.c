// Mirror: turns the keyboard upside down around one note. A key so far
// above the middle note plays the note as far below it, so a rising tune
// falls and a major chord comes out as its minor reflection. The mirrored
// notes can be moved onto the clock's key, and can sound together with the
// ones played.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o mirror.wasm mirror.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

static int middle = 62;  // the note that stays where it is (D4: the white keys mirror onto white keys)
static int inKey = 0;    // 1: mirrored notes move to the nearest note of the clock's key
static int both = 0;     // 1: the note played sounds as well
static int keyRoot, keyMask;  // the mask has one bit per semitone above the root

// What each held key was turned into, so its note-off ends the same note
// whatever has changed since: 0 nothing, otherwise the note + 1. And
// whether the played note went out beside it.
static unsigned char became[16][128];
static unsigned char passed[16][128];

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Mirror\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"middle\",\"name\":\"Middle note\",\"min\":24,\"max\":96,\"default\":62},"
           "{\"id\":\"inKey\",\"name\":\"Keep to the key\",\"min\":0,\"max\":1,\"default\":0,\"choices\":[\"Off\",\"On\"]},"
           "{\"id\":\"plays\",\"name\":\"Plays\",\"min\":0,\"max\":1,\"default\":0,\"choices\":[\"The mirrored note\",\"Both\"]}]}";
}

SB_EXPORT("sb_init") int sb_init(double sampleRate, int maxBlock) {
    (void)sampleRate; (void)maxBlock;
    return 0;
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    int v = (int)(value + 0.5f);
    if (index == 0) middle = sb_clampi(v, 24, 96);
    if (index == 1) inKey = v != 0;
    if (index == 2) both = v != 0;
}

SB_EXPORT("sb_harmony") void sb_harmony(int kRoot, int kMask, int cRoot, int cMask) {
    (void)cRoot; (void)cMask;
    keyRoot = kRoot;
    keyMask = kMask & 0xfff;
}

static int inMask(int note) { return (keyMask >> ((((note - keyRoot) % 12) + 12) % 12)) & 1; }

// The mirrored note for a key, or -1 where it would fall off the keyboard.
static int mirrored(int key) {
    int note = 2 * middle - key;
    if (note < 0 || note > 127) return -1;
    if (inKey && keyMask && !inMask(note)) {
        // The nearest note of the key, the lower one when two are as near.
        for (int away = 1; away < 12; away++) {
            if (note - away >= 0 && inMask(note - away)) return note - away;
            if (note + away <= 127 && inMask(note + away)) return note + away;
        }
    }
    return note;
}

static void end(int ch, int key, int velocity, int frame) {
    if (passed[ch][key]) sb_send(0x80 | ch, key, velocity, frame);
    if (became[ch][key]) sb_send(0x80 | ch, became[ch][key] - 1, velocity, frame);
    passed[ch][key] = 0;
    became[ch][key] = 0;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    int ch = status & 15, key = data1 & 127;
    if (sb_is_note_on(status, data2)) {
        // A key struck again before it came up ends what it started first.
        end(ch, key, 0, frame);
        int note = mirrored(key);
        // With both sounding, the middle note itself is one note, not two.
        if (both && note != key) {
            passed[ch][key] = 1;
            sb_send(status, key, data2, frame);
        }
        if (note >= 0) {
            became[ch][key] = (unsigned char)(note + 1);
            sb_send(status, note, data2, frame);
        }
    } else if (sb_is_note_off(status, data2)) {
        end(ch, key, (status & 0xF0) == 0x80 ? data2 : 0, frame);
    } else if ((status & 0xF0) == 0xA0) {
        // Pressure on a key follows its note to where it went.
        if (passed[ch][key]) sb_send(status, key, data2, frame);
        if (became[ch][key]) sb_send(status, became[ch][key] - 1, data2, frame);
    } else {
        if ((status & 0xF0) == 0xB0 && data1 == 123) {
            for (int k = 0; k < 128; k++) end(ch, k, 0, frame);
        }
        sb_send(status, data1, data2, frame);
    }
}

SB_EXPORT("sb_process_midi") int sb_process_midi(int frames) {
    (void)frames;
    return sb_sent();
}
