// Voices: no more than so many notes sound at once. When one more key goes
// down, a note that is already sounding gives way to it: the oldest, the
// lowest or the highest, or the new note is left out. It keeps a heavy
// instrument from being asked for more notes than the computer can play,
// and gives a part the feel of an old synth with four or six voices.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o voices.wasm voices.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

#define MAX_NOTES 64

static int most = 4;    // how many notes may sound at once
static int gives = 0;   // 0 the oldest gives way, 1 the lowest, 2 the highest, 3 the new note is left out

// The notes that are sounding, oldest first.
static struct { int channel, key; } notes[MAX_NOTES];
static int count;

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Voices\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"voices\",\"name\":\"Voices\",\"min\":1,\"max\":32,\"default\":4},"
           "{\"id\":\"gives\",\"name\":\"Gives way\",\"min\":0,\"max\":3,\"default\":0,"
           "\"choices\":[\"The oldest note\",\"The lowest note\",\"The highest note\",\"The new note\"]}]}";
}

SB_EXPORT("sb_init") int sb_init(double sampleRate, int maxBlock) {
    (void)sampleRate; (void)maxBlock;
    return 0;
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    int v = (int)(value + 0.5f);
    if (index == 0) most = sb_clampi(v, 1, 32);
    if (index == 1) gives = sb_clampi(v, 0, 3);
}

static int find(int ch, int key) {
    for (int i = 0; i < count; i++)
        if (notes[i].channel == ch && notes[i].key == key) return i;
    return -1;
}

static void forget(int i) {
    for (; i + 1 < count; i++) notes[i] = notes[i + 1];
    count--;
}

// Which sounding note gives way to a new one.
static int victim(void) {
    int at = 0;
    for (int i = 1; i < count; i++) {
        if (gives == 1 && notes[i].key < notes[at].key) at = i;
        if (gives == 2 && notes[i].key > notes[at].key) at = i;
    }
    return at;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    int ch = status & 15, key = data1 & 127;
    if (sb_is_note_on(status, data2)) {
        int i = find(ch, key);
        if (i >= 0) {
            // Struck again while it sounds: it stays one note, now the newest.
            forget(i);
        } else {
            // Left out: its key-up will find nothing to end.
            if (gives == 3 && count >= most) return;
            // After `voices` is turned down more than one may have to go.
            while (count >= most || count >= MAX_NOTES) {
                int v = victim();
                sb_send(0x80 | notes[v].channel, notes[v].key, 0, frame);
                forget(v);
            }
        }
        notes[count].channel = ch; notes[count].key = key;
        count++;
        sb_send(status, key, data2, frame);
    } else if (sb_is_note_off(status, data2)) {
        // A note that gave way has ended already, and one left out never began.
        int i = find(ch, key);
        if (i < 0) return;
        forget(i);
        sb_send(status, key, data2, frame);
    } else {
        if ((status & 0xF0) == 0xB0 && data1 == 123)
            for (int i = count - 1; i >= 0; i--)
                if (notes[i].channel == ch) forget(i);
        sb_send(status, data1, data2, frame);
    }
}

SB_EXPORT("sb_process_midi") int sb_process_midi(int frames) {
    (void)frames;
    return sb_sent();
}
