// Accent: notes that fall on the strong steps of the clock play harder and
// the ones between play softer, so a part played or drawn at one even
// loudness gets a pulse. Step and group say which steps are strong: every
// fourth sixteenth is the beat, every third eighth a 6/8 lilt, every second
// eighth from the second one the offbeat.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o accent.wasm accent.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

static double rate = 48000.0, bpm = 120.0;
static int division = 3, group = 4, first = 0;
static float harder = 0.5f, softer = 0.3f;

// The clock's place at the start of this block, in quarters, and whether
// it runs. With the clock stopped there is no beat to go by, so notes pass
// as they were played.
static double quarterNow;
static int playing;

static double quartersPerStep(void) {
    static const double d[] = {1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0};
    return d[sb_clampi(division, 0, 4)];
}

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Accent\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"rate\",\"name\":\"Step\",\"min\":0,\"max\":4,\"default\":3,"
           "\"choices\":[\"1/4\",\"1/8\",\"1/8 triplet\",\"1/16\",\"1/16 triplet\"]},"
           "{\"id\":\"group\",\"name\":\"Strong every\",\"min\":2,\"max\":8,\"default\":4},"
           "{\"id\":\"first\",\"name\":\"Starting at\",\"min\":0,\"max\":7,\"default\":0},"
           "{\"id\":\"harder\",\"name\":\"Harder\",\"min\":0,\"max\":1,\"default\":0.5},"
           "{\"id\":\"softer\",\"name\":\"Softer\",\"min\":0,\"max\":1,\"default\":0.3}]}";
}

SB_EXPORT("sb_init") int sb_init(double sampleRate, int maxBlock) {
    (void)maxBlock;
    rate = sampleRate;
    return 0;
}

static float unit(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    int v = (int)(value + 0.5f);
    if (index == 0) division = sb_clampi(v, 0, 4);
    if (index == 1) group = sb_clampi(v, 2, 8);
    if (index == 2) first = sb_clampi(v, 0, 7);
    if (index == 3) harder = unit(value);
    if (index == 4) softer = unit(value);
}

SB_EXPORT("sb_time") void sb_time(double tempo, double quarter, int isPlaying) {
    if (tempo > 1.0) bpm = tempo;
    quarterNow = quarter;
    playing = isPlaying;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    if (playing && sb_is_note_on(status, data2)) {
        // The step this note is nearest to. A note counts as on a step
        // when it is within a quarter of a step of it, early or late, so
        // loose playing and swing still land.
        double at = (quarterNow + frame * bpm / (60.0 * rate)) / quartersPerStep();
        long long step = (long long)(at + (at < 0 ? -0.5 : 0.5));
        double off = at - (double)step;
        int near = off > -0.25 && off < 0.25;
        int strong = near && (((step - first) % group) + group) % group == 0;
        float v = (float)data2;
        v = strong ? v + (127.0f - v) * harder : v * (1.0f - 0.8f * softer);
        data2 = sb_clampi((int)(v + 0.5f), 1, 127);
    }
    sb_send(status, data1, data2, frame);
}

SB_EXPORT("sb_process_midi") int sb_process_midi(int frames) {
    (void)frames;
    return sb_sent();
}
