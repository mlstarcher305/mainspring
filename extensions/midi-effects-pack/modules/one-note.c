// One note: of all the keys held, only one sounds: the lowest, the highest
// or the latest. Put it in front of a bass and play full chords with the
// left hand, and the bass gets only the root; or in front of a lead to take
// the top line off a chord track. When the sounding key is let go, the next
// one still held takes over.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o one-note.wasm one-note.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

static int which = 0, octaves = 0, takes_over = 1;
// Per channel: how hard each held key was played (0 = not held), when it was
// pressed, the key whose note sounds (-1 = none) and the note sent for it.
static unsigned char held[16][128];
static unsigned int pressed[16][128], stamp;
static int key[16], sent_note[16];
static int started;

static void start(void) {
    if (started) return;
    started = 1;
    for (int ch = 0; ch < 16; ++ch) key[ch] = -1;
}

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"One note\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"which\",\"name\":\"Which\",\"min\":0,\"max\":2,\"default\":0,\"choices\":[\"Lowest\",\"Highest\",\"Latest\"]},"
           "{\"id\":\"octaves\",\"name\":\"Octaves\",\"min\":-3,\"max\":3,\"default\":0},"
           "{\"id\":\"takesOver\",\"name\":\"When it is let go\",\"min\":0,\"max\":1,\"default\":1,"
           "\"choices\":[\"Silence\",\"The next key takes over\"]}]}";
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    int v = (int)(value < 0 ? value - 0.5f : value + 0.5f);
    if (index == 0) which = sb_clampi(v, 0, 2);
    if (index == 1) octaves = sb_clampi(v, -3, 3);
    if (index == 2) takes_over = v != 0;
}

// The held key that should sound on a channel, or -1.
static int chosen(int ch) {
    int best = -1;
    for (int k = 0; k < 128; ++k) {
        if (!held[ch][k]) continue;
        if (best < 0 || which == 1 || (which == 2 && pressed[ch][k] > pressed[ch][best])) best = k;
        if (which == 0) break;
    }
    return best;
}

// The note a key plays: moved by whole octaves, as far as fits on the keyboard.
static int note_of(int k) {
    int n = k + 12 * octaves;
    while (n > 127) n -= 12;
    while (n < 0) n += 12;
    return n;
}

static void stop(int ch, int frame) {
    if (key[ch] < 0) return;
    sb_send(0x80 | ch, sent_note[ch], 0, frame);
    key[ch] = -1;
}

static void play(int ch, int k, int frame) {
    key[ch] = k;
    sent_note[ch] = note_of(k);
    sb_send(0x90 | ch, sent_note[ch], held[ch][k], frame);
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    int ch = status & 15, k = data1 & 127;
    start();
    if (sb_is_note_on(status, data2)) {
        held[ch][k] = (unsigned char)data2;
        pressed[ch][k] = ++stamp;
        // The new key sounds if it is now the chosen one (or the same key played again).
        if (chosen(ch) == k) {
            stop(ch, frame);
            play(ch, k, frame);
        }
    } else if (sb_is_note_off(status, data2)) {
        held[ch][k] = 0;
        if (key[ch] == k) {
            stop(ch, frame);
            int next = takes_over ? chosen(ch) : -1;
            if (next >= 0) play(ch, next, frame);
        }
    } else if ((status & 0xF0) == 0xA0) {
        // One key's pressure goes with its note.
        if (key[ch] == k) sb_send(status, sent_note[ch], data2, frame);
    } else {
        // All notes off ends everything downstream, so nothing is owed a note-off after it.
        if ((status & 0xF0) == 0xB0 && data1 == 123) {
            for (int n = 0; n < 128; ++n) held[ch][n] = 0;
            key[ch] = -1;
        }
        sb_send(status, data1, data2, frame);  // controllers, bends and the rest pass
    }
}

SB_EXPORT("sb_process_midi") int sb_process_midi(int frames) {
    (void)frames;
    return sb_sent();
}
