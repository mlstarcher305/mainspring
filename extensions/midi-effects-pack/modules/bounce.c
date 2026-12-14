// Bounce: every note is played again and again like a dropped ball, each
// repeat sooner after the last and a little softer, until it comes to rest.
// Note echo repeats on the clock at even steps; this one keeps its own
// time, in milliseconds, and speeds up.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o bounce.wasm bounce.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

#define MAX_PENDING 400

static double rate = 48000.0;
static float first = 300.0f;   // ms from the note to its first bounce
static int bounces = 6;
static float springy = 0.75f;  // each gap is this much of the one before
static float fade = 0.8f;      // each bounce is this much as loud as the one before

// Everything goes through this queue, the notes played as well, so that
// what is sent is in the order it sounds. `wait` counts down in samples and
// `order` keeps things that fall on the same sample in the order they came.
struct pending { double wait; int status, data1, data2; unsigned order; };
static struct pending queue[MAX_PENDING];
static int queued;
static unsigned counter;

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Bounce\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"first\",\"name\":\"First bounce\",\"min\":40,\"max\":1000,\"default\":300,\"unit\":\"ms\",\"mid\":250},"
           "{\"id\":\"bounces\",\"name\":\"Bounces\",\"min\":1,\"max\":12,\"default\":6},"
           "{\"id\":\"springy\",\"name\":\"Springy\",\"min\":0.4,\"max\":0.95,\"default\":0.75},"
           "{\"id\":\"fade\",\"name\":\"Fade\",\"min\":0.3,\"max\":1,\"default\":0.8}]}";
}

SB_EXPORT("sb_init") int sb_init(double sampleRate, int maxBlock) {
    (void)maxBlock;
    rate = sampleRate;
    return 0;
}

static float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    if (index == 0) first = clampf(value, 40.0f, 1000.0f);
    if (index == 1) bounces = sb_clampi((int)(value + 0.5f), 1, 12);
    if (index == 2) springy = clampf(value, 0.4f, 0.95f);
    if (index == 3) fade = clampf(value, 0.3f, 1.0f);
}

static void later(double wait, int status, int data1, int data2) {
    if (queued >= MAX_PENDING) return;
    struct pending* p = &queue[queued++];
    p->wait = wait; p->status = status; p->data1 = data1; p->data2 = data2; p->order = counter++;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    later(frame, status, data1, data2);
    if (!sb_is_note_on(status, data2)) {
        // All notes off also stops the bounces that have not happened yet.
        if ((status & 0xF0) == 0xB0 && data1 == 123) {
            int kept = 0;
            for (int i = 0; i < queued; i++) {
                struct pending* p = &queue[i];
                int waitingOn = (p->status & 0xF0) == 0x90 && (p->status & 15) == (status & 15);
                if (!waitingOn) queue[kept++] = *p;
            }
            queued = kept;
        }
        return;
    }
    int ch = status & 15;
    double gap = first * 0.001 * rate, at = frame;
    float velocity = (float)data2;
    for (int b = 0; b < bounces; b++) {
        at += gap;
        velocity *= fade;
        if (velocity < 1.0f) break;
        gap *= springy;
        // Each bounce sounds for half the time to the next, and never long.
        double hold = gap * 0.5 < 0.12 * rate ? gap * 0.5 : 0.12 * rate;
        later(at, 0x90 | ch, data1, (int)velocity);
        later(at + hold, 0x80 | ch, data1, 0);
    }
}

SB_EXPORT("sb_process_midi") int sb_process_midi(int frames) {
    // Send what falls in this block, earliest first.
    for (;;) {
        int next = -1;
        for (int i = 0; i < queued; i++) {
            struct pending* p = &queue[i];
            if (p->wait >= frames) continue;
            if (next < 0 || (int)p->wait < (int)queue[next].wait
                || ((int)p->wait == (int)queue[next].wait && p->order < queue[next].order))
                next = i;
        }
        if (next < 0) break;
        struct pending* p = &queue[next];
        sb_send(p->status, p->data1, p->data2, p->wait < 0 ? 0 : (int)p->wait);
        queue[next] = queue[--queued];
    }
    for (int i = 0; i < queued; i++) queue[i].wait -= frames;
    return sb_sent();
}
