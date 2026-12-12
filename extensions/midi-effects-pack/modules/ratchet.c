// Ratchet: plays each note as a quick run of repeats on the track's clock,
// the roll of a drum machine or the stutter of a sequencer step. Every note,
// or only some by chance.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o ratchet.wasm ratchet.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

#define MAX_PENDING 256

static double rate = 48000.0, bpm = 120.0;
static int division = 1, repeats = 2;
static float chance = 100.0f, fade = 0.85f;
static unsigned seed = 88172645u;

// A repeat waiting to start or stop, counted down in samples.
struct pending { double wait; int status, pitch, velocity; };
static struct pending queue[MAX_PENDING];
static int queued;
// Notes this module ends by itself: the key's own release is not passed on.
static unsigned char ratcheted[16][128];

static float rnd(void) {  // 0 .. 1
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return (float)(seed >> 8) / 16777216.0f;
}

static double quartersPerStep(void) {
    static const double d[] = {0.5, 0.25, 1.0 / 6.0, 0.125};
    return d[division < 0 ? 0 : division > 3 ? 3 : division];
}

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Ratchet\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"repeats\",\"name\":\"Repeats\",\"min\":1,\"max\":8,\"default\":2},"
           "{\"id\":\"time\",\"name\":\"Time\",\"min\":0,\"max\":3,\"default\":1,"
           "\"choices\":[\"1/8\",\"1/16\",\"1/16 triplet\",\"1/32\"]},"
           "{\"id\":\"chance\",\"name\":\"How often\",\"min\":0,\"max\":100,\"default\":100,\"unit\":\"%\"},"
           "{\"id\":\"fade\",\"name\":\"Fade\",\"min\":0.3,\"max\":1,\"default\":0.85}]}";
}

SB_EXPORT("sb_init") int sb_init(double sampleRate, int maxBlock) {
    (void)maxBlock;
    rate = sampleRate;
    return 0;
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    int v = (int)(value + 0.5f);
    if (index == 0) repeats = v;
    if (index == 1) division = v;
    if (index == 2) chance = value;
    if (index == 3) fade = value;
}

SB_EXPORT("sb_time") void sb_time(double tempo, double quarter, int playing) {
    (void)quarter;
    (void)playing;
    if (tempo > 1.0) bpm = tempo;
}

static void later(double wait, int status, int pitch, int velocity) {
    if (queued >= MAX_PENDING) return;
    struct pending* p = &queue[queued++];
    p->wait = wait; p->status = status; p->pitch = pitch; p->velocity = velocity;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    int ch = status & 15, key = data1 & 127;
    if (sb_is_note_on(status, data2)) {
        // Room for every start and stop of the run, or the note plays as it is.
        if (repeats < 2 || rnd() * 100.0f >= chance || queued + repeats * 2 > MAX_PENDING) {
            ratcheted[ch][key] = 0;
            sb_send(status, key, data2, frame);
            return;
        }
        const double step = quartersPerStep() * rate * 60.0 / bpm;
        float velocity = (float)data2;
        ratcheted[ch][key] = 1;
        sb_send(status, key, data2, frame);
        later(frame + step * 0.5, 0x80 | ch, key, 0);
        for (int r = 1; r < repeats; r++) {
            velocity *= fade;
            later(frame + step * r, 0x90 | ch, key, velocity < 1.0f ? 1 : (int)velocity);
            later(frame + step * (r + 0.5), 0x80 | ch, key, 0);
        }
    } else if (sb_is_note_off(status, data2)) {
        if (ratcheted[ch][key]) return;  // its run ends by itself
        sb_send(status, key, data2, frame);
    } else if ((status & 0xF0) == 0xB0 && (data1 == 120 || data1 == 123)) {
        // All notes off: end what sounds now and forget the repeats still to come.
        for (int i = 0; i < queued; i++)
            if ((queue[i].status & 0xF0) == 0x80 && (queue[i].status & 15) == ch) sb_send(queue[i].status, queue[i].pitch, 0, frame);
        int kept = 0;
        for (int i = 0; i < queued; i++)
            if ((queue[i].status & 15) != ch) queue[kept++] = queue[i];
        queued = kept;
        for (int k = 0; k < 128; k++) ratcheted[ch][k] = 0;
        sb_send(status, data1, data2, frame);
    } else {
        sb_send(status, data1, data2, frame);
    }
}

SB_EXPORT("sb_process_midi") int sb_process_midi(int frames) {
    // Play what falls in this block (stops before starts at the same moment),
    // then count the rest down.
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < queued; i++) {
            struct pending* p = &queue[i];
            int isOff = (p->status & 0xF0) == 0x80;
            if (p->wait < frames && isOff == (pass == 0)) {
                int at = p->wait < 0 ? 0 : (int)p->wait;
                sb_send(p->status, p->pitch, p->velocity, at);
                p->wait = -1e18;  // sent
            }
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
