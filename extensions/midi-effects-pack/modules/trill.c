// Trill: while a key is held, its note and the next note of the key above
// it take turns, quickly, in time with the track's tempo. It starts on the
// note played, the moment it is played, and ends with the key. Chords
// trill together, each key with its own neighbour.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o trill.wasm trill.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

#define MAX_KEYS 32
#define MAX_IN 256

static double rate = 48000.0, bpm = 120.0;
static int steps = 1;        // how many notes of the key away the other note is
static int division = 2;     // how fast the two take turns
static float level = 0.9f;   // how hard the other note plays beside the one played
static int startsOther = 0;  // 1: the other note comes first
static int keyRoot, keyMask;

// A held key: the two notes that take turns, which one sounds now, and how
// many samples until the turn passes.
struct trilling { int channel, key, other, velocity, onOther; double next; };
static struct trilling keys[MAX_KEYS];
static int count;

// What came in during this block, in the order it came.
static int in[MAX_IN][4];
static int inCount;

static double quartersPerTurn(void) {
    static const double d[] = {0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125};
    return d[sb_clampi(division, 0, 4)];
}

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Trill\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"steps\",\"name\":\"Other note\",\"min\":-7,\"max\":7,\"default\":1},"
           "{\"id\":\"rate\",\"name\":\"Rate\",\"min\":0,\"max\":4,\"default\":2,"
           "\"choices\":[\"1/8\",\"1/8 triplet\",\"1/16\",\"1/16 triplet\",\"1/32\"]},"
           "{\"id\":\"level\",\"name\":\"Other note level\",\"min\":0.3,\"max\":1,\"default\":0.9},"
           "{\"id\":\"starts\",\"name\":\"Starts on\",\"min\":0,\"max\":1,\"default\":0,\"choices\":[\"The note played\",\"The other note\"]}]}";
}

SB_EXPORT("sb_init") int sb_init(double sampleRate, int maxBlock) {
    (void)maxBlock;
    rate = sampleRate;
    return 0;
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    int v = (int)(value < 0 ? value - 0.5f : value + 0.5f);
    if (index == 0) steps = sb_clampi(v, -7, 7);
    if (index == 1) division = sb_clampi(v, 0, 4);
    if (index == 2) level = value < 0.3f ? 0.3f : value > 1.0f ? 1.0f : value;
    if (index == 3) startsOther = v != 0;
}

SB_EXPORT("sb_time") void sb_time(double tempo, double quarter, int playing) {
    (void)quarter; (void)playing;
    if (tempo > 1.0) bpm = tempo;
}

SB_EXPORT("sb_harmony") void sb_harmony(int kRoot, int kMask, int cRoot, int cMask) {
    (void)cRoot; (void)cMask;
    keyRoot = kRoot; keyMask = kMask;
}

// The mask has one bit per semitone above the key's root. No key here: C major.
static int inKey(int pitch) {
    int root = keyMask ? keyRoot : 0, mask = keyMask ? keyMask : 0xAB5;
    return (mask >> ((((pitch - root) % 12) + 12) % 12)) & 1;
}

// The pitch so many notes of the key above (or below) this one, or -1
// where that is off the keyboard or there is none to go to.
static int away(int pitch, int by) {
    int dir = by < 0 ? -1 : 1;
    if (by == 0) return -1;
    for (int left = by * dir; left > 0;) {
        pitch += dir;
        if (pitch < 0 || pitch > 127) return -1;
        if (inKey(pitch)) left--;
    }
    return pitch;
}

static int sounding(const struct trilling* t) { return t->onOther ? t->other : t->key; }
static int loudness(const struct trilling* t) {
    return t->onOther ? sb_clampi((int)(t->velocity * level + 0.5f), 1, 127) : t->velocity;
}

static void end(int i, int frame) {
    sb_send(0x80 | keys[i].channel, sounding(&keys[i]), 0, frame);
    keys[i] = keys[--count];
}

static int find(int ch, int key) {
    for (int i = 0; i < count; i++)
        if (keys[i].channel == ch && keys[i].key == key) return i;
    return -1;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    if (inCount >= MAX_IN) return;
    in[inCount][0] = status; in[inCount][1] = data1; in[inCount][2] = data2; in[inCount][3] = frame;
    inCount++;
}

static void arrived(int status, int data1, int data2, int frame) {
    int ch = status & 15, key = data1 & 127;
    if (sb_is_note_on(status, data2)) {
        int i = find(ch, key);
        if (i >= 0) end(i, frame);  // struck again before it came up
        int other = away(key, steps);
        if (count >= MAX_KEYS || other < 0) {
            // No room or no neighbour: the note plays as it is.
            sb_send(status, key, data2, frame);
            return;
        }
        struct trilling* t = &keys[count++];
        t->channel = ch; t->key = key; t->other = other; t->velocity = data2;
        t->onOther = startsOther;
        t->next = frame + quartersPerTurn() * rate * 60.0 / bpm;
        sb_send(0x90 | ch, sounding(t), loudness(t), frame);
    } else if (sb_is_note_off(status, data2)) {
        int i = find(ch, key);
        if (i >= 0) end(i, frame);
        else sb_send(status, key, data2, frame);
    } else {
        if ((status & 0xF0) == 0xB0 && data1 == 123) {
            for (int i = count - 1; i >= 0; i--)
                if (keys[i].channel == ch) end(i, frame);
        }
        sb_send(status, data1, data2, frame);
    }
}

SB_EXPORT("sb_process_midi") int sb_process_midi(int frames) {
    // Walk through the block in the order things happen: what came in, and
    // the turns of the keys that are held. At the same moment what came in
    // goes first, so a key that comes up on a turn does not take it.
    int at = 0;
    for (;;) {
        int turn = -1;
        for (int i = 0; i < count; i++)
            if (keys[i].next < frames && (turn < 0 || keys[i].next < keys[turn].next)) turn = i;
        if (at < inCount && (turn < 0 || in[at][3] <= (int)keys[turn].next)) {
            arrived(in[at][0], in[at][1], in[at][2], in[at][3]);
            at++;
        } else if (turn >= 0) {
            struct trilling* t = &keys[turn];
            int frame = t->next < 0 ? 0 : (int)t->next;
            sb_send(0x80 | t->channel, sounding(t), 0, frame);
            t->onOther = !t->onOther;
            sb_send(0x90 | t->channel, sounding(t), loudness(t), frame);
            t->next += quartersPerTurn() * rate * 60.0 / bpm;
        } else break;
    }
    inCount = 0;
    for (int i = 0; i < count; i++) keys[i].next -= frames;
    return sb_sent();
}
