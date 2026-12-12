// Hold: keys keep sounding after you let go. Play a chord, take your hands
// away, and it stays until you play the next one; or build a chord up a key
// at a time and press a key again to end it. Good in front of a pad, a drone
// or an arpeggiator, and for playing with one hand while the other turns knobs.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o hold.wasm hold.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

static int on = 1, adds = 0;
static int release_all;  // set when Hold is switched off: let go of what no finger is on
// Per channel: the notes sounding downstream, and the keys a finger is on.
static unsigned char sounding[16][128], down[16][128];
static int fingers;

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Hold\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"hold\",\"name\":\"Hold\",\"min\":0,\"max\":1,\"default\":1,\"choices\":[\"Off\",\"On\"]},"
           "{\"id\":\"mode\",\"name\":\"Mode\",\"min\":0,\"max\":1,\"default\":0,"
           "\"choices\":[\"The next chord takes over\",\"Keys add up, a key again ends it\"]}]}";
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    int v = value >= 0.5f;
    if (index == 0) {
        if (on && !v) release_all = 1;
        on = v;
    }
    if (index == 1) adds = v;
}

// Ends every held note no finger is on (all of them with `all`).
static void let_go(int frame, int all) {
    for (int ch = 0; ch < 16; ++ch)
        for (int k = 0; k < 128; ++k)
            if (sounding[ch][k] && (all || !down[ch][k])) {
                sounding[ch][k] = 0;
                sb_send(0x80 | ch, k, 0, frame);
            }
}

static void settle(int frame) {
    if (!release_all) return;
    release_all = 0;
    let_go(frame, 0);
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    int ch = status & 15, k = data1 & 127;
    settle(frame);
    if (sb_is_note_on(status, data2)) {
        if (on && adds && sounding[ch][k] && !down[ch][k]) {
            // The same key again: that note ends, and this press plays nothing.
            sounding[ch][k] = 0;
            sb_send(0x80 | ch, k, 0, frame);
        } else {
            // The first key after all fingers were off starts a new chord.
            if (on && !adds && fingers == 0) let_go(frame, 1);
            if (sounding[ch][k]) sb_send(0x80 | ch, k, 0, frame);  // played again: start it afresh
            sounding[ch][k] = 1;
            sb_send(status, data1, data2, frame);
        }
        if (!down[ch][k]) {
            down[ch][k] = 1;
            fingers++;
        }
    } else if (sb_is_note_off(status, data2)) {
        if (down[ch][k]) {
            down[ch][k] = 0;
            fingers--;
        }
        // With Hold off a key's end is its note's end, as usual. With it on, the note stays.
        if (!on && sounding[ch][k]) {
            sounding[ch][k] = 0;
            sb_send(status, data1, data2, frame);
        }
    } else if ((status & 0xF0) == 0xA0) {
        // One key's pressure goes with its note.
        if (sounding[ch][k]) sb_send(status, data1, data2, frame);
    } else {
        // All notes off ends everything downstream, so nothing is owed a note-off after it.
        if ((status & 0xF0) == 0xB0 && data1 == 123)
            for (int n = 0; n < 128; ++n) sounding[ch][n] = 0;
        sb_send(status, data1, data2, frame);  // controllers, bends and the rest pass
    }
}

SB_EXPORT("sb_process_midi") int sb_process_midi(int frames) {
    (void)frames;
    settle(0);
    return sb_sent();
}
