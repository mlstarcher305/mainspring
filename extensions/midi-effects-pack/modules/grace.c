// Grace: every note is led into by a quick grace note, a note of the key
// just below or above it, as a singer scoops up to a note or a piper cuts
// one. The grace note sounds the moment the key goes down and the note
// played follows a few hundredths of a second later, held as long as the
// key was. It can ornament every note or only the first of a phrase.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o grace.wasm grace.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

#define MAX_IN 256
#define MAX_LATER 256

static double rate = 48000.0;
static int steps = -1;       // how many notes of the key away the grace note is
static float lengthMs = 60;  // how long the grace note lasts
static float level = 0.7f;   // how hard it plays beside the note it leads to
static int firstOnly = 0;    // 1: only a note played with no other key down
static int keyRoot, keyMask;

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
    return "{\"name\":\"Grace\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"from\",\"name\":\"From\",\"min\":-3,\"max\":3,\"default\":-1},"
           "{\"id\":\"length\",\"name\":\"Length\",\"min\":20,\"max\":200,\"default\":60,\"unit\":\"ms\"},"
           "{\"id\":\"level\",\"name\":\"Level\",\"min\":0.2,\"max\":1,\"default\":0.7},"
           "{\"id\":\"on\",\"name\":\"On\",\"min\":0,\"max\":1,\"default\":0,\"choices\":[\"Every note\",\"The first of a phrase\"]}]}";
}

SB_EXPORT("sb_init") int sb_init(double sampleRate, int maxBlock) {
    (void)maxBlock;
    rate = sampleRate;
    return 0;
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    int v = (int)(value < 0 ? value - 0.5f : value + 0.5f);
    if (index == 0) steps = sb_clampi(v, -3, 3);
    if (index == 1) lengthMs = value < 20 ? 20 : value > 200 ? 200 : value;
    if (index == 2) level = value < 0.2f ? 0.2f : value > 1.0f ? 1.0f : value;
    if (index == 3) firstOnly = v != 0;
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
        int alone = heldCount == 0;
        if (!held[ch][key]) heldCount++;
        held[ch][key] = 1;
        int grace = away(key, steps);
        int wait = (int)(lengthMs * 0.001 * rate + 0.5);
        // No neighbour, no room, or not the start of a phrase: the note plays as it is.
        if (grace < 0 || queued + 3 > MAX_LATER || (firstOnly && !alone) || late[ch][key]) {
            sb_send(status, key, data2, frame);
            return;
        }
        sb_send(0x90 | ch, grace, sb_clampi((int)(data2 * level + 0.5f), 1, 127), frame);
        sendLater(0x80 | ch, grace, 0, frame + wait);
        sendLater(status, key, data2, frame + wait);
        late[ch][key] = wait;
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
            // All notes off: the notes still waiting to start never do.
            for (int i = queued - 1; i >= 0; i--)
                if ((queue[i].status & 15) == ch && sb_is_note_on(queue[i].status, queue[i].data2)) queue[i] = queue[--queued];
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
    return sb_sent();
}
