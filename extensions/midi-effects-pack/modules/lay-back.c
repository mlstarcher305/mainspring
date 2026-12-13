// Lay back: every note comes a little late. A fixed amount sits a part
// behind the beat, the way a drummer drags a backbeat or a bass player
// leans back; a loose amount is different for every note, so a part that was
// drawn on the grid stops sounding like a machine. A note ends as late as it
// started, so its length stays what it was.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o lay-back.wasm lay-back.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

#define MAX_PENDING 384

static double rate = 48000.0;
static float lateMs = 12.0f, looseMs = 0.0f;
static int together = 1;

// A note waiting to start or stop, counted down in samples.
struct pending { double wait; int status, pitch, velocity; };
static struct pending queue[MAX_PENDING];
static int queued;

// How late each sounding key started, so that its note-off comes as late.
static float lateness[16][128];
// When the last note started (in samples since loading) and how loose it
// was: the notes of a chord, played together, stay together.
static double now, lastOn = -1e9;
static float lastLoose;

static unsigned int seed = 0x2545F491u;
static float chance(void) {
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return (float)(seed >> 8) / 16777216.0f;
}

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Lay back\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"late\",\"name\":\"Late\",\"min\":0,\"max\":120,\"default\":12,\"unit\":\"ms\"},"
           "{\"id\":\"loose\",\"name\":\"Loose\",\"min\":0,\"max\":60,\"default\":0,\"unit\":\"ms\"},"
           "{\"id\":\"chords\",\"name\":\"Chords\",\"min\":0,\"max\":1,\"default\":1,"
           "\"choices\":[\"Every note for itself\",\"Stay together\"]}]}";
}

SB_EXPORT("sb_init") int sb_init(double sampleRate, int maxBlock) {
    (void)maxBlock;
    rate = sampleRate;
    return 0;
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    if (index == 0) lateMs = value < 0 ? 0 : value;
    if (index == 1) looseMs = value < 0 ? 0 : value;
    if (index == 2) together = value >= 0.5f;
}

static void later(double wait, int status, int pitch, int velocity) {
    if (queued >= MAX_PENDING) {
        // No room: better on time than lost.
        sb_send(status, pitch, velocity, 0);
        return;
    }
    struct pending* p = &queue[queued++];
    p->wait = wait; p->status = status; p->pitch = pitch; p->velocity = velocity;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    int ch = status & 15, key = data1 & 127;
    if (sb_is_note_on(status, data2)) {
        double at = now + frame;
        float loose = chance() * looseMs;
        // Within five milliseconds of the last note: part of the same chord.
        if (together && at - lastOn < rate * 0.005) loose = lastLoose;
        else lastOn = at;
        lastLoose = loose;
        lateness[ch][key] = (lateMs + loose) * 0.001f * (float)rate;
        later(frame + lateness[ch][key], status, key, data2);
    } else if (sb_is_note_off(status, data2)) {
        later(frame + lateness[ch][key], status, key, data2);
    } else {
        // Everything else passes as it comes. All notes off also takes back
        // the notes that have not started yet.
        if ((status & 0xF0) == 0xB0 && data1 == 123) {
            int kept = 0;
            for (int i = 0; i < queued; i++)
                if (!((queue[i].status & 15) == ch && sb_is_note_on(queue[i].status, queue[i].velocity))) queue[kept++] = queue[i];
            queued = kept;
        }
        sb_send(status, data1, data2, frame);
    }
}

SB_EXPORT("sb_process_midi") int sb_process_midi(int frames) {
    // Play what falls in this block, earliest first, and in the order it
    // came where two fall on the same sample, so a note never ends before
    // it starts.
    for (;;) {
        int next = -1;
        for (int i = 0; i < queued; i++)
            if (queue[i].wait < frames && queue[i].wait > -1e17 && (next < 0 || queue[i].wait < queue[next].wait)) next = i;
        if (next < 0) break;
        struct pending* p = &queue[next];
        sb_send(p->status, p->pitch, p->velocity, p->wait < 0 ? 0 : (int)p->wait);
        p->wait = -1e18;  // sent
    }
    int kept = 0;
    for (int i = 0; i < queued; i++)
        if (queue[i].wait > -1e17) {
            queue[kept] = queue[i];
            queue[kept].wait -= frames;
            kept++;
        }
    queued = kept;
    now += frames;
    return sb_sent();
}
