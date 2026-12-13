// Euclid: while keys are held, plays them in a Euclidean rhythm on the
// track's clock: some number of hits spread as evenly as they will go over
// some number of steps. 3 over 8 is the tresillo, 5 over 8 the cinquillo, 5
// over 16 a bossa nova, 7 over 12 a West African bell. Hold a chord and it
// plays the chord on every hit.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o euclid.wasm euclid.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

#define MAX_SOUNDING 64

static double rate = 48000.0, bpm = 120.0;
static int steps = 8, hits = 3, rotate = 0, division = 3;
static float gate = 0.5f;

// The clock's place at the start of this block, in quarters, and whether
// it runs. While it is stopped the rhythm keeps its own time, from the
// first key.
static double quarterNow, own;
static int playing, ownRunning;

// Keys held: how hard each was pressed (0 = not held) and where in this
// block it went down, so a hit earlier in the block does not play it.
static unsigned char held[16][128];
static int heldFrom[16][128];
static int heldCount;

// Notes that were sent and wait for their end, counted down in samples.
struct sounding { double wait; int channel, key; };
static struct sounding out[MAX_SOUNDING];
static int sounding;

static double quartersPerStep(void) {
    static const double d[] = {1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125};
    return d[sb_clampi(division, 0, 5)];
}

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Euclid\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"hits\",\"name\":\"Hits\",\"min\":1,\"max\":16,\"default\":3},"
           "{\"id\":\"steps\",\"name\":\"Steps\",\"min\":2,\"max\":16,\"default\":8},"
           "{\"id\":\"rotate\",\"name\":\"Rotate\",\"min\":0,\"max\":15,\"default\":0},"
           "{\"id\":\"rate\",\"name\":\"Step\",\"min\":0,\"max\":5,\"default\":3,"
           "\"choices\":[\"1/4\",\"1/8\",\"1/8 triplet\",\"1/16\",\"1/16 triplet\",\"1/32\"]},"
           "{\"id\":\"gate\",\"name\":\"Gate\",\"min\":0.05,\"max\":1,\"default\":0.5}]}";
}

SB_EXPORT("sb_init") int sb_init(double sampleRate, int maxBlock) {
    (void)maxBlock;
    rate = sampleRate;
    return 0;
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    int v = (int)(value + 0.5f);
    if (index == 0) hits = sb_clampi(v, 1, 16);
    if (index == 1) steps = sb_clampi(v, 2, 16);
    if (index == 2) rotate = sb_clampi(v, 0, 15);
    if (index == 3) division = sb_clampi(v, 0, 5);
    if (index == 4) gate = value < 0.05f ? 0.05f : value > 1.0f ? 1.0f : value;
}

SB_EXPORT("sb_time") void sb_time(double tempo, double quarter, int isPlaying) {
    if (tempo > 1.0) bpm = tempo;
    quarterNow = quarter;
    playing = isPlaying;
}

// Whether step `i` of the rhythm is a hit: the hits fall where a line
// drawn from corner to corner of a hits-by-steps grid crosses a row.
static int isHit(long long i) {
    int n = hits < steps ? hits : steps;
    int at = (int)(((i % steps) + steps + rotate) % steps);
    return (at * n) % steps < n;
}

static void endAll(int frame) {
    for (int i = 0; i < sounding; i++) sb_send(0x80 | out[i].channel, out[i].key, 0, frame);
    sounding = 0;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    int ch = status & 15, key = data1 & 127;
    if (sb_is_note_on(status, data2)) {
        if (!held[ch][key]) heldCount++;
        held[ch][key] = (unsigned char)data2;
        heldFrom[ch][key] = frame;
        // With the clock stopped, the first key starts the rhythm on a hit.
        if (!playing && heldCount == 1 && !ownRunning) {
            own = -frame * bpm / (60.0 * rate);
            ownRunning = 1;
        }
    } else if (sb_is_note_off(status, data2)) {
        if (held[ch][key]) heldCount--;
        held[ch][key] = 0;
        if (heldCount == 0) ownRunning = 0;
    } else {
        // Everything else passes. All notes off lets go of every key.
        if ((status & 0xF0) == 0xB0 && data1 == 123) {
            for (int k = 0; k < 128; k++) {
                if (held[ch][k]) heldCount--;
                held[ch][k] = 0;
            }
            if (heldCount == 0) ownRunning = 0;
            endAll(frame);
        }
        sb_send(status, data1, data2, frame);
    }
}

SB_EXPORT("sb_process_midi") int sb_process_midi(int frames) {
    const double samplesPerQuarter = rate * 60.0 / bpm;
    const double step = quartersPerStep();
    const double from = playing ? quarterNow : own;
    const double to = from + frames / samplesPerQuarter;
    int ended = 0;  // how far into the block the notes' ends have been sent

    // The steps that begin in this block.
    long long i = (long long)(from / step);
    while (i * step < from) i++;
    for (; i * step < to; i++) {
        if (!isHit(i) || heldCount == 0 || (!playing && !ownRunning)) continue;
        int frame = (int)((i * step - from) * samplesPerQuarter);
        if (frame >= frames) break;
        // Ends that fall before this hit go out first, then whatever still sounds makes room.
        for (int s = 0; s < sounding;) {
            if (out[s].wait <= frame) {
                sb_send(0x80 | out[s].channel, out[s].key, 0, out[s].wait < ended ? ended : (int)out[s].wait);
                out[s] = out[--sounding];
            } else s++;
        }
        endAll(frame);
        ended = frame;
        for (int ch = 0; ch < 16; ch++)
            for (int key = 0; key < 128; key++) {
                if (!held[ch][key] || heldFrom[ch][key] > frame || sounding >= MAX_SOUNDING) continue;
                sb_send(0x90 | ch, key, held[ch][key], frame);
                out[sounding].wait = frame + gate * step * samplesPerQuarter;
                out[sounding].channel = ch;
                out[sounding].key = key;
                sounding++;
            }
    }
    // Ends that fall in the rest of this block; the others wait.
    for (int s = 0; s < sounding;) {
        if (out[s].wait < frames) {
            sb_send(0x80 | out[s].channel, out[s].key, 0, out[s].wait < ended ? ended : (int)out[s].wait);
            out[s] = out[--sounding];
        } else {
            out[s].wait -= frames;
            s++;
        }
    }
    for (int ch = 0; ch < 16; ch++)
        for (int key = 0; key < 128; key++) heldFrom[ch][key] = 0;
    if (!playing && ownRunning) own = to;
    return sb_sent();
}
