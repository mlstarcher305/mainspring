// A plucked-string instrument (Karplus-Strong), polyphonic, MIDI driven. Each
// string follows the pitch bend of the channel its note came on, so it plays
// tunings and notes with their own bends (see signalbox-bends.h).
// Build: clang --target=wasm32 -O2 -nostdlib -Wl,--no-entry -o pluck.wasm pluck.c
// SPDX-License-Identifier: MIT
#include "signalbox.h"
#include "signalbox-bends.h"

#define VOICES 8
#define MAXLEN 4096  // a power of two

static double rate = 48000.0;
static float damping = 0.996f, brightness = 0.5f, level = 0.5f;
static unsigned seed = 22222;
static float dc_in, dc_out;

// A string is a delay line read `len` samples behind where it is written; `len` may have a fraction.
struct voice { float len; int w, note, channel, on; float line[MAXLEN]; float last; int age; };
static struct voice v[VOICES];

static float noise(void) { seed = seed * 1664525u + 1013904223u; return (float)(seed >> 9) / 4194304.0f - 1.0f; }

// The length of the string for a note and its channel's bend. The loop's own
// filter delays by part of a sample, which comes off the line.
static float length(int note, int channel) {
    const double hz = 440.0 * sb_pitch_ratio((double)(note - 69) + sb_bend_semitones(channel));
    const float len = (float)(rate / hz) - (0.5f - 0.5f * brightness);
    return len < 2.0f ? 2.0f : len > MAXLEN - 2 ? MAXLEN - 2 : len;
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

static void pluck(int note, int channel, float velocity) {
    // A string that has not been played yet, or else the one plucked longest ago.
    int pick = 0;
    for (int i = 0; i < VOICES; i++) {
        if (!v[i].on) { pick = i; break; }
        if (v[i].age > v[pick].age) pick = i;
    }
    struct voice* p = &v[pick];
    p->len = length(note, channel);
    p->note = note; p->channel = channel; p->age = 0; p->last = 0; p->on = 1;
    // One round of noise sits behind the write point; the rest of the line is silent.
    const int n = (int)p->len + 2;
    float mean = 0;
    for (int i = 0; i < MAXLEN; i++) { p->line[i] = i < n ? noise() * velocity : 0.0f; mean += p->line[i]; }
    // Without its average the burst has nothing below the note, which would outlast the string as a thump.
    mean /= (float)n;
    for (int i = 0; i < n; i++) p->line[i] -= mean;
    p->w = n;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    (void)frame;  // a finer module would start the note at this frame
    if ((status & 0xF0) == 0x90 && data2 > 0) { pluck(data1, status & 0x0F, data2 / 127.0f); return; }
    // A bend moves the strings that are sounding on its channel (channel 1: all of them).
    const int bent = sb_bends_midi(status, data1, data2);
    if (bent < 0) return;
    for (int k = 0; k < VOICES; k++)
        if (v[k].on && (bent == 0 || v[k].channel == bent)) v[k].len = length(v[k].note, v[k].channel);
}

SB_EXPORT("sb_process") void sb_process(int frames) {
    const float a = 0.5f + 0.5f * brightness, b = 0.5f - 0.5f * brightness;
    for (int i = 0; i < frames; i++) {
        float out = 0;
        for (int k = 0; k < VOICES; k++) {
            struct voice* p = &v[k];
            if (!p->on) continue;
            float at = (float)p->w - p->len;
            if (at < 0) at += MAXLEN;
            const int i0 = (int)at;
            const float f = at - (float)i0;
            const float x = p->line[i0 & (MAXLEN - 1)] * (1.0f - f) + p->line[(i0 + 1) & (MAXLEN - 1)] * f;
            p->line[p->w] = damping * (x * a + p->last * b);
            p->last = x;
            p->w = (p->w + 1) & (MAXLEN - 1);
            out += x;
            p->age++;
        }
        // Anything left under the notes (a string's burst never sums to exactly nothing) is kept out.
        const float clean = out - dc_in + 0.995f * dc_out;
        dc_in = out; dc_out = clean;
        sb_io[0][i] = sb_io[1][i] = clean * level;
    }
}
