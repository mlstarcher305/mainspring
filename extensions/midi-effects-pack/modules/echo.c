// Note echo: repeats each note a few times after it, synced to the track's
// clock, each repeat quieter than the last. Like a delay, but in notes, so
// the instrument plays the echoes (and they can go to a hardware synth).
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o echo.wasm echo.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

#define MAX_PENDING 256

static double rate = 48000.0, bpm = 120.0;
static int division = 1, repeats = 3, transposeEach = 0;
static float feedback = 0.6f;
static double length = 0.25;  // how long each echo sounds, in quarters

// An echo waiting to start or stop, counted down in samples.
struct pending { double wait; int status, pitch, velocity; };
static struct pending queue[MAX_PENDING];
static int queued;

static double quartersPerDivision(void) {
    static const double d[] = {1.0, 0.5, 1.0 / 3.0, 0.25, 0.75};
    return d[division < 0 ? 0 : division > 4 ? 4 : division];
}

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Note echo\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"time\",\"name\":\"Time\",\"min\":0,\"max\":4,\"default\":1,"
           "\"choices\":[\"1/4\",\"1/8\",\"1/8 triplet\",\"1/16\",\"dotted 1/8\"]},"
           "{\"id\":\"repeats\",\"name\":\"Repeats\",\"min\":1,\"max\":8,\"default\":3},"
           "{\"id\":\"feedback\",\"name\":\"Feedback\",\"min\":0.1,\"max\":1,\"default\":0.6},"
           "{\"id\":\"pitch\",\"name\":\"Pitch per echo\",\"min\":-12,\"max\":12,\"default\":0}]}";
}

SB_EXPORT("sb_init") int sb_init(double sampleRate, int maxBlock) {
    (void)maxBlock;
    rate = sampleRate;
    return 0;
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    int v = (int)(value < 0 ? value - 0.5f : value + 0.5f);
    if (index == 0) division = v;
    if (index == 1) repeats = v;
    if (index == 2) feedback = value;
    if (index == 3) transposeEach = v;
}

SB_EXPORT("sb_time") void sb_time(double tempo, double quarter, int playing) {
    (void)quarter;
    (void)playing;
    if (tempo > 1.0) bpm = tempo;
}

static void later(double wait, int status, int pitch, int velocity) {
    if (queued >= MAX_PENDING || pitch < 0 || pitch > 127) return;
    struct pending* p = &queue[queued++];
    p->wait = wait; p->status = status; p->pitch = pitch; p->velocity = velocity;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    sb_send(status, data1, data2, frame);  // the note itself plays as it is
    if (!sb_is_note_on(status, data2)) return;
    const double samplesPerQuarter = rate * 60.0 / bpm;
    const double step = quartersPerDivision() * samplesPerQuarter;
    const double hold = (length < quartersPerDivision() ? length : quartersPerDivision() * 0.9) * samplesPerQuarter;
    float velocity = (float)data2;
    int ch = status & 15;
    for (int r = 1; r <= repeats; r++) {
        velocity *= feedback;
        if (velocity < 1.0f) break;
        int pitch = data1 + transposeEach * r;
        later(frame + step * r, 0x90 | ch, pitch, (int)velocity);
        later(frame + step * r + hold, 0x80 | ch, pitch, 0);
    }
}

SB_EXPORT("sb_process_midi") int sb_process_midi(int frames) {
    // Play what falls in this block (note-offs first at the same moment),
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
