// Run: the gap between one note and the next is filled with a quick run
// through the notes of the key between them, as a harpist sweeps up to a
// note or a pianist runs down to one. The run starts the moment the key
// goes down, in time with the track's tempo, and the note played arrives
// at the end of it, held as long as the key was. Notes played together as
// a chord do not run into each other.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o run.wasm run.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

#define MAX_IN 256
#define MAX_LATER 256
#define MAX_RUN 12

static double rate = 48000.0, bpm = 120.0;
static int division = 2;     // how long each note of the run is
static int most = 6;         // the most notes in a run; a wider gap gets the ones nearest the note played
static float level = 0.7f;   // how hard the run plays beside the note it leads to
static int heldOnly = 0;     // 1: only from a note whose key is still down
static int keyRoot, keyMask;

// The last note played, and when, counted in samples since the start.
static int last = -1;
static double lastAt = -1e12, now;

// What came in during this block, in the order it came.
static int in[MAX_IN][4];
static int inCount;

// What is still to be sent, and how many samples from the start of this
// block. `order` keeps things due at the same moment in the order they
// were put here.
struct later { int status, data1, data2, order; double due; };
static struct later queue[MAX_LATER];
static int queued, order;

// How late each sounding key's note began, so it can end as late.
static int late[16][128];
static unsigned char held[16][128];
static int heldCount;

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Run\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"rate\",\"name\":\"Rate\",\"min\":0,\"max\":3,\"default\":2,"
           "\"choices\":[\"1/16\",\"1/16 triplet\",\"1/32\",\"1/64\"]},"
           "{\"id\":\"most\",\"name\":\"Most notes\",\"min\":1,\"max\":12,\"default\":6},"
           "{\"id\":\"level\",\"name\":\"Level\",\"min\":0.2,\"max\":1,\"default\":0.7},"
           "{\"id\":\"on\",\"name\":\"On\",\"min\":0,\"max\":1,\"default\":0,\"choices\":[\"Every note\",\"Notes joined to the last\"]}]}";
}

SB_EXPORT("sb_init") int sb_init(double sampleRate, int maxBlock) {
    (void)maxBlock;
    rate = sampleRate;
    return 0;
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    int v = (int)(value + 0.5f);
    if (index == 0) division = sb_clampi(v, 0, 3);
    if (index == 1) most = sb_clampi(v, 1, MAX_RUN);
    if (index == 2) level = value < 0.2f ? 0.2f : value > 1.0f ? 1.0f : value;
    if (index == 3) heldOnly = v != 0;
}

SB_EXPORT("sb_time") void sb_time(double tempo, double quarter, int playing) {
    (void)quarter; (void)playing;
    if (tempo > 1.0) bpm = tempo;
}

static double stepSamples(void) {
    static const double d[] = {0.25, 1.0 / 6.0, 0.125, 0.0625};
    return d[sb_clampi(division, 0, 3)] * rate * 60.0 / bpm;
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

static void sendLater(int status, int data1, int data2, double due) {
    if (queued >= MAX_LATER) return;
    struct later* q = &queue[queued++];
    q->status = status; q->data1 = data1; q->data2 = data2; q->due = due; q->order = order++;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    if (inCount >= MAX_IN) return;
    in[inCount][0] = status; in[inCount][1] = data1; in[inCount][2] = data2; in[inCount][3] = frame;
    inCount++;
}

static void arrived(int status, int data1, int data2, int frame) {
    int ch = status & 15, key = data1 & 127;
    if (sb_is_note_on(status, data2)) {
        int joined = heldCount > 0;
        if (!held[ch][key]) heldCount++;
        held[ch][key] = 1;
        // The notes of the key between the last note and this one, nearest this one first.
        int run[MAX_RUN], n = 0;
        // Notes within three hundredths of a second of each other are a chord, not a tune.
        int tune = last >= 0 && now + frame - lastAt > 0.03 * rate;
        if (tune && last != key && !(heldOnly && !joined) && !late[ch][key]) {
            int dir = last < key ? -1 : 1;
            for (int p = away(key, dir); p >= 0 && n < most && (dir < 0 ? p > last : p < last); p = away(p, dir)) run[n++] = p;
        }
        last = key;
        lastAt = now + frame;
        if (n == 0 || queued + 2 * n + 2 > MAX_LATER) {
            sb_send(status, key, data2, frame);
            return;
        }
        double step = stepSamples();
        int soft = sb_clampi((int)(data2 * level + 0.5f), 1, 127);
        for (int i = 0; i < n; i++) {
            int pitch = run[n - 1 - i];
            if (i == 0) sb_send(0x90 | ch, pitch, soft, frame);
            else sendLater(0x90 | ch, pitch, soft, frame + i * step);
            sendLater(0x80 | ch, pitch, 0, frame + (i + 1) * step);
        }
        sendLater(status, key, data2, frame + n * step);
        late[ch][key] = (int)(n * step + 0.5);
    } else if (sb_is_note_off(status, data2)) {
        if (held[ch][key]) heldCount--;
        held[ch][key] = 0;
        if (late[ch][key]) {
            sendLater(status, key, data2, frame + late[ch][key]);
            late[ch][key] = 0;
        } else {
            sb_send(status, key, data2, frame);
        }
    } else {
        if ((status & 0xF0) == 0xB0 && data1 == 123) {
            // All notes off: the notes still waiting to start never do, so
            // their ends are not needed either. The one that is sounding
            // (the earliest end waiting) still ends.
            int sounding = -1;
            for (int i = 0; i < queued; i++) {
                if ((queue[i].status & 15) != ch || sb_is_note_on(queue[i].status, queue[i].data2)) continue;
                if (sounding < 0 || queue[i].due < queue[sounding].due) sounding = i;
            }
            struct later end = queue[sounding < 0 ? 0 : sounding];
            int n = 0;
            for (int i = 0; i < queued; i++)
                if ((queue[i].status & 15) != ch) queue[n++] = queue[i];
            queued = n;
            if (sounding >= 0) queue[queued++] = end;
            for (int k = 0; k < 128; k++) {
                if (held[ch][k]) heldCount--;
                held[ch][k] = 0;
                late[ch][k] = 0;
            }
        }
        sb_send(status, data1, data2, frame);
    }
}

SB_EXPORT("sb_process_midi") int sb_process_midi(int frames) {
    // Walk through the block in the order things happen: what was waiting
    // and what came in. At the same moment what was waiting goes first.
    int at = 0;
    for (;;) {
        int next = -1;
        for (int i = 0; i < queued; i++) {
            if (queue[i].due >= frames) continue;
            if (next < 0 || queue[i].due < queue[next].due || (queue[i].due == queue[next].due && queue[i].order < queue[next].order)) next = i;
        }
        if (next >= 0 && (at >= inCount || (int)queue[next].due <= in[at][3])) {
            struct later q = queue[next];
            queue[next] = queue[--queued];
            sb_send(q.status, q.data1, q.data2, q.due < 0 ? 0 : (int)q.due);
        } else if (at < inCount) {
            arrived(in[at][0], in[at][1], in[at][2], in[at][3]);
            at++;
        } else break;
    }
    inCount = 0;
    for (int i = 0; i < queued; i++) queue[i].due -= frames;
    now += frames;
    return sb_sent();
}
