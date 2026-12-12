// Chance: lets each note through only some of the time, and can move the
// ones that play by a random interval or an octave. A steady line of
// sixteenths becomes a part that never repeats itself.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o chance.wasm chance.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

static float chance = 100.0f, octaveChance = 0.0f;
static int spread = 0;
static unsigned seed = 2463534242u;
// What became of each held note: 0 not seen (pass its end on), -1 left out,
// otherwise the pitch it plays at plus one.
static signed short held[16][128];

static float rnd(void) {  // 0 .. 1
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return (float)(seed >> 8) / 16777216.0f;
}

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Chance\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"chance\",\"name\":\"Plays\",\"min\":0,\"max\":100,\"default\":100,\"unit\":\"%\"},"
           "{\"id\":\"spread\",\"name\":\"Random pitch\",\"min\":0,\"max\":24,\"default\":0,\"unit\":\"st\"},"
           "{\"id\":\"octave\",\"name\":\"Octave up\",\"min\":0,\"max\":100,\"default\":0,\"unit\":\"%\"}]}";
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    if (index == 0) chance = value;
    if (index == 1) spread = (int)(value + 0.5f);
    if (index == 2) octaveChance = value;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    int ch = status & 15, key = data1 & 127;
    if (sb_is_note_on(status, data2)) {
        // A key struck again while it sounds: end what it was playing first.
        if (held[ch][key] > 0) sb_send(0x80 | ch, held[ch][key] - 1, 0, frame);
        if (rnd() * 100.0f >= chance) {
            held[ch][key] = -1;
            return;
        }
        int pitch = key;
        if (spread > 0) pitch += (int)(rnd() * (float)(2 * spread + 1)) - spread;
        if (rnd() * 100.0f < octaveChance) pitch += 12;
        while (pitch > 127) pitch -= 12;
        while (pitch < 0) pitch += 12;
        held[ch][key] = (signed short)(pitch + 1);
        sb_send(status, pitch, data2, frame);
    } else if (sb_is_note_off(status, data2)) {
        int was = held[ch][key];
        held[ch][key] = 0;
        if (was < 0) return;  // it never played
        sb_send(status, was > 0 ? was - 1 : key, data2, frame);
    } else {
        // All notes off: nothing is held any more.
        if ((status & 0xF0) == 0xB0 && (data1 == 120 || data1 == 123))
            for (int k = 0; k < 128; k++) held[ch][k] = 0;
        sb_send(status, data1, data2, frame);
    }
}

SB_EXPORT("sb_process_midi") int sb_process_midi(int frames) {
    (void)frames;
    return sb_sent();
}
