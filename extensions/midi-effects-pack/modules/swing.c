// Swing: the notes on every second step of the clock come late, so even
// eighths or sixteenths get a lilt. At 50 the two notes of a pair are the
// same length (straight); at 67 the first is twice the second (triplet
// swing); higher is harder. Only notes that sit on the off step are moved,
// and a note ends as late as it started, so its length stays what it was.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o swing.wasm swing.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

#define MAX_PENDING 384

static double rate = 48000.0, bpm = 120.0;
static int division = 0;
static float amount = 60.0f;

// The clock's place at the start of this block, in quarters, and whether
// it runs. With the clock stopped there is no beat to swing against, so
// notes pass as they were played.
static double quarterNow;
static int playing;

// A note waiting to start or stop, counted down in samples.
struct pending { double wait; int status, pitch, velocity; };
static struct pending queue[MAX_PENDING];
static int queued;

// How late each sounding key started, in samples, so that its note-off
// comes as late.
static float lateness[16][128];

static double quartersPerStep(void) { return division == 0 ? 0.5 : 0.25; }

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Swing\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"rate\",\"name\":\"Swing the\",\"min\":0,\"max\":1,\"default\":0,"
           "\"choices\":[\"1/8 notes\",\"1/16 notes\"]},"
           "{\"id\":\"amount\",\"name\":\"Amount\",\"min\":50,\"max\":80,\"default\":60,\"unit\":\"%\"}]}";
}

SB_EXPORT("sb_init") int sb_init(double sampleRate, int maxBlock) {
    (void)maxBlock;
    rate = sampleRate;
    return 0;
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    if (index == 0) division = value >= 0.5f;
    if (index == 1) amount = value < 50 ? 50 : value > 80 ? 80 : value;
}

SB_EXPORT("sb_time") void sb_time(double tempo, double quarter, int isPlaying) {
    if (tempo > 1.0) bpm = tempo;
    quarterNow = quarter;
    playing = isPlaying;
}

static void later(double wait, int status, int pitch, int velocity, int frame) {
    if (queued >= MAX_PENDING) {
        // No room: better on time than lost.
        sb_send(status, pitch, velocity, frame);
        return;
    }
    struct pending* p = &queue[queued++];
    p->wait = wait; p->status = status; p->pitch = pitch; p->velocity = velocity;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    int ch = status & 15, key = data1 & 127;
    if (sb_is_note_on(status, data2)) {
        float late = 0.0f;
        if (playing) {
            // The step this note is nearest to. It is on the off step when
            // that is an odd one and the note is within a quarter of a
            // step of it.
            double samplesPerStep = quartersPerStep() * rate * 60.0 / bpm;
            double at = (quarterNow + frame * bpm / (60.0 * rate)) / quartersPerStep();
            long long step = (long long)(at + (at < 0 ? -0.5 : 0.5));
            double off = at - (double)step;
            if ((step & 1) && off > -0.25 && off < 0.25)
                late = (float)((amount - 50.0f) / 50.0 * samplesPerStep);
        }
        lateness[ch][key] = late;
        later(frame + late, status, key, data2, frame);
    } else if (sb_is_note_off(status, data2)) {
        later(frame + lateness[ch][key], status, key, data2, frame);
    } else {
        // Everything else passes as it comes. All notes off also takes
        // back the notes that have not started yet.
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
    return sb_sent();
}
