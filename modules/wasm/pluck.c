// A plucked-string instrument (Karplus-Strong), polyphonic, MIDI driven.
// Build: clang --target=wasm32 -O2 -nostdlib -Wl,--no-entry -o pluck.wasm pluck.c
// SPDX-License-Identifier: MIT
#include "signalbox.h"

#define VOICES 8
#define MAXLEN 4096

static double rate = 48000.0;
static float damping = 0.996f, brightness = 0.5f, level = 0.5f;
static unsigned seed = 22222;

struct voice { int len, pos, note; float line[MAXLEN]; float last; int age; };
static struct voice v[VOICES];

static float noise(void) { seed = seed * 1664525u + 1013904223u; return (float)(seed >> 9) / 4194304.0f - 1.0f; }

static double hz(int note) {  // 440 * 2^((note-69)/12) without libm
    double f = 440.0; int n = note - 69;
    const double up = 1.0594630943592953;
    while (n > 0) { f *= up; n--; }
    while (n < 0) { f /= up; n++; }
    return f;
}

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Wasm pluck\",\"instrument\":true,\"params\":["
           "{\"id\":\"damping\",\"name\":\"Sustain\",\"min\":0.9,\"max\":0.9999,\"default\":0.996},"
           "{\"id\":\"brightness\",\"name\":\"Brightness\",\"min\":0,\"max\":1,\"default\":0.5},"
           "{\"id\":\"level\",\"name\":\"Level\",\"min\":0,\"max\":1,\"default\":0.5}]}";
}

SB_EXPORT("sb_init") int sb_init(double sampleRate, int maxBlock) {
    rate = sampleRate;
    return maxBlock <= SB_MAX_BLOCK ? 0 : 1;
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    if (index == 0) damping = value;
    if (index == 1) brightness = value;
    if (index == 2) level = value;
}

static void pluck(int note, float velocity) {
    int pick = 0;
    for (int i = 1; i < VOICES; i++) if (v[i].age > v[pick].age) pick = i;
    struct voice* p = &v[pick];
    int len = (int)(rate / hz(note));
    p->len = len < 2 ? 2 : len > MAXLEN ? MAXLEN : len;
    p->pos = 0; p->note = note; p->age = 0; p->last = 0;
    for (int i = 0; i < p->len; i++) p->line[i] = noise() * velocity;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    (void)frame;  // a finer module would start the note at this frame
    if ((status & 0xF0) == 0x90 && data2 > 0) pluck(data1, data2 / 127.0f);
}

SB_EXPORT("sb_process") void sb_process(int frames) {
    for (int i = 0; i < frames; i++) {
        float out = 0;
        for (int k = 0; k < VOICES; k++) {
            struct voice* p = &v[k];
            if (!p->len) continue;
            float x = p->line[p->pos];
            float y = damping * (x * (0.5f + 0.5f * brightness) + p->last * (0.5f - 0.5f * brightness));
            p->last = x;
            p->line[p->pos] = y;
            if (++p->pos >= p->len) p->pos = 0;
            out += x;
            p->age++;
        }
        sb_io[0][i] = sb_io[1][i] = out * level;
    }
}
