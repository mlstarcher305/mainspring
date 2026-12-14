// Legato: every note is held until the next one starts, so a line drawn or
// played with gaps comes out joined up. With a little overlap the old note
// is still down when the new one begins, which is what makes a mono synth
// such as Bass or Lead glide from one to the other and not start afresh.
// A note with nothing after it ends by itself after a while.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o legato.wasm legato.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

static double rate = 48000.0;
static float overlapMs = 20.0f, longest = 2.0f;

// Each key: 0 = silent, 1 = down and sounding, 2 = let go but kept
// sounding, with so many samples until it ends.
static unsigned char state[16][128];
static double left[16][128];
static int kept;  // how many keys are in state 2

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Legato\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"overlap\",\"name\":\"Overlap\",\"min\":0,\"max\":200,\"default\":20,\"unit\":\"ms\"},"
           "{\"id\":\"longest\",\"name\":\"Longest wait\",\"min\":0.1,\"max\":10,\"default\":2,\"unit\":\"s\"}]}";
}

SB_EXPORT("sb_init") int sb_init(double sampleRate, int maxBlock) {
    (void)maxBlock;
    rate = sampleRate;
    return 0;
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    if (index == 0) overlapMs = value < 0 ? 0 : value > 200 ? 200 : value;
    if (index == 1) longest = value < 0.1f ? 0.1f : value > 10 ? 10 : value;
}

static void end(int ch, int key, int frame) {
    sb_send(0x80 | ch, key, 0, frame);
    if (state[ch][key] == 2) kept--;
    state[ch][key] = 0;
}

// Ends the kept notes whose time comes before `upto` in this block, so
// what is sent stays in the order it sounds.
static void endDue(int upto) {
    if (kept <= 0) return;
    for (int ch = 0; ch < 16; ch++)
        for (int k = 0; k < 128; k++)
            if (state[ch][k] == 2 && left[ch][k] < upto) end(ch, k, left[ch][k] < 0 ? 0 : (int)left[ch][k]);
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    int ch = status & 15, key = data1 & 127;
    endDue(frame);
    if (sb_is_note_on(status, data2)) {
        // The same key again: its old note ends first.
        if (state[ch][key]) end(ch, key, frame);
        // The notes that were being kept can go now, after the overlap.
        if (kept > 0) {
            double soon = frame + overlapMs * 0.001 * rate;
            for (int k = 0; k < 128; k++)
                if (state[ch][k] == 2 && left[ch][k] > soon) left[ch][k] = soon;
        }
        state[ch][key] = 1;
        sb_send(status, key, data2, frame);
    } else if (sb_is_note_off(status, data2)) {
        if (state[ch][key] == 1) {
            state[ch][key] = 2;
            left[ch][key] = frame + longest * rate;
            kept++;
        }
    } else {
        // Everything else passes. All notes off ends what is being kept.
        if ((status & 0xF0) == 0xB0 && data1 == 123)
            for (int k = 0; k < 128; k++)
                if (state[ch][k]) end(ch, k, frame);
        sb_send(status, data1, data2, frame);
    }
}

SB_EXPORT("sb_process_midi") int sb_process_midi(int frames) {
    endDue(frames);
    if (kept > 0)
        for (int ch = 0; ch < 16; ch++)
            for (int k = 0; k < 128; k++)
                if (state[ch][k] == 2) left[ch][k] -= frames;
    return sb_sent();
}
