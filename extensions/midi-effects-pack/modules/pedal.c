// Pedal: while any key is held, one low note sounds under the playing, as
// an organist holds a pedal or a piper a drone. The note is the root of
// the clock's key, so it follows key changes in the arrangement, or a note
// you choose. It starts with the first key and ends when the last one
// comes up.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o pedal.wasm pedal.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

static int which = 0;   // 0 the key's root, 1..12 C..B
static int octave = 2;  // MIDI octave: C2 is 36
static float level = 0.8f;
static int keyRoot, keyMask;

static unsigned char held[16][128];
static int heldCount;
// The pedal that is sounding, or -1, and the channel it is on.
static int sounding = -1, soundingCh;

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Pedal\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"note\",\"name\":\"Note\",\"min\":0,\"max\":12,\"default\":0,"
           "\"choices\":[\"Root of the key\",\"C\",\"C#\",\"D\",\"D#\",\"E\",\"F\",\"F#\",\"G\",\"G#\",\"A\",\"A#\",\"B\"]},"
           "{\"id\":\"octave\",\"name\":\"Octave\",\"min\":0,\"max\":6,\"default\":2},"
           "{\"id\":\"level\",\"name\":\"Level\",\"min\":0.1,\"max\":1,\"default\":0.8}]}";
}

SB_EXPORT("sb_init") int sb_init(double sampleRate, int maxBlock) {
    (void)sampleRate; (void)maxBlock;
    return 0;
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    int v = (int)(value + 0.5f);
    if (index == 0) which = sb_clampi(v, 0, 12);
    if (index == 1) octave = sb_clampi(v, 0, 6);
    if (index == 2) level = value < 0.1f ? 0.1f : value > 1.0f ? 1.0f : value;
}

SB_EXPORT("sb_harmony") void sb_harmony(int kRoot, int kMask, int cRoot, int cMask) {
    (void)cRoot; (void)cMask;
    keyRoot = kRoot; keyMask = kMask;
}

// The pedal's pitch now. Where the clock has no key its root counts as C.
static int pitch(void) {
    int pc = which ? which - 1 : (keyMask ? ((keyRoot % 12) + 12) % 12 : 0);
    return sb_clampi(12 * (octave + 1) + pc, 0, 127);
}

static void stop(int frame) {
    if (sounding >= 0) sb_send(0x80 | soundingCh, sounding, 0, frame);
    sounding = -1;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    int ch = status & 15, key = data1 & 127;
    if (sb_is_note_on(status, data2)) {
        if (!held[ch][key]) heldCount++;
        held[ch][key] = 1;
        // The first key starts the pedal; a later one moves it if the key
        // of the music has changed since.
        if (sounding != pitch()) {
            stop(frame);
            sounding = pitch();
            soundingCh = ch;
            sb_send(0x90 | ch, sounding, sb_clampi((int)(data2 * level + 0.5f), 1, 127), frame);
        }
        sb_send(status, key, data2, frame);
    } else if (sb_is_note_off(status, data2)) {
        if (held[ch][key]) heldCount--;
        held[ch][key] = 0;
        sb_send(status, key, data2, frame);
        if (heldCount == 0) stop(frame);
    } else {
        // Everything else passes. All notes off lets go of the pedal too.
        if ((status & 0xF0) == 0xB0 && data1 == 123) {
            for (int k = 0; k < 128; k++) {
                if (held[ch][k]) heldCount--;
                held[ch][k] = 0;
            }
            if (heldCount == 0) stop(frame);
        }
        sb_send(status, data1, data2, frame);
    }
}

SB_EXPORT("sb_process_midi") int sb_process_midi(int frames) {
    (void)frames;
    return sb_sent();
}
