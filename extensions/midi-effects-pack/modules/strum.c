// Strum: notes that start together are spread out a few milliseconds apart,
// lowest first or highest first, the way a hand crosses the strings of a
// guitar or a harp. Block chords in a clip become strummed chords.
// Build: clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o strum.wasm strum.c
// SPDX-License-Identifier: MIT
#include "signalbox-midi.h"

#define MAX_PENDING 256
#define MAX_CHORD 32

static double rate = 48000.0;
static float gapMs = 25.0f;
static int direction = 0;  // 0 up, 1 down, 2 up then down in turn
static int turn;

// A message waiting for its moment, counted down in samples.
struct pending { double wait; int status, pitch, velocity; };
static struct pending queue[MAX_PENDING];
static int queued;
// The notes of this block that start together, until the block is processed.
struct start { int status, pitch, velocity, frame; };
static struct start chord[MAX_CHORD];
static int chordSize;
// How late each held note started, in samples, so its end is as late.
static float lateBy[16][128];

SB_EXPORT("sb_meta") const char* sb_meta(void) {
    return "{\"name\":\"Strum\",\"midiEffect\":true,\"params\":["
           "{\"id\":\"time\",\"name\":\"Time\",\"min\":0,\"max\":100,\"default\":25,\"unit\":\"ms\"},"
           "{\"id\":\"direction\",\"name\":\"Direction\",\"min\":0,\"max\":2,\"default\":0,"
           "\"choices\":[\"Up\",\"Down\",\"Up, then down\"]}]}";
}

SB_EXPORT("sb_init") int sb_init(double sampleRate, int maxBlock) {
    (void)maxBlock;
    rate = sampleRate;
    return 0;
}

SB_EXPORT("sb_set_param") void sb_set_param(int index, float value) {
    if (index == 0) gapMs = value;
    if (index == 1) direction = (int)(value + 0.5f);
}

static void later(double wait, int status, int pitch, int velocity) {
    if (queued >= MAX_PENDING) return;
    struct pending* p = &queue[queued++];
    p->wait = wait; p->status = status; p->pitch = pitch; p->velocity = velocity;
}

// Sends the notes gathered at one moment, each a gap after the one before.
static void strumChord(void) {
    if (chordSize == 0) return;
    const int down = direction == 1 || (direction == 2 && (turn & 1));
    if (chordSize > 1) turn++;
    for (int i = 1; i < chordSize; i++) {  // by pitch, in the order the hand crosses them
        struct start s = chord[i];
        int j = i - 1;
        while (j >= 0 && (down ? chord[j].pitch < s.pitch : chord[j].pitch > s.pitch)) {
            chord[j + 1] = chord[j];
            j--;
        }
        chord[j + 1] = s;
    }
    const double gap = gapMs * 0.001 * rate;
    for (int i = 0; i < chordSize; i++) {
        const double late = gap * i;
        lateBy[chord[i].status & 15][chord[i].pitch] = (float)late;
        later(chord[i].frame + late, chord[i].status, chord[i].pitch, chord[i].velocity);
    }
    chordSize = 0;
}

SB_EXPORT("sb_midi") void sb_midi(int status, int data1, int data2, int frame) {
    int ch = status & 15, key = data1 & 127;
    if (sb_is_note_on(status, data2)) {
        // Another moment, or no room: what was gathered is one chord.
        if (chordSize > 0 && (chord[0].frame != frame || chordSize >= MAX_CHORD)) strumChord();
        struct start* s = &chord[chordSize++];
        s->status = status; s->pitch = key; s->velocity = data2; s->frame = frame;
        return;
    }
    strumChord();  // keeps what came before this message before it
    if (sb_is_note_off(status, data2)) {
        later(frame + lateBy[ch][key], status, key, data2);
        lateBy[ch][key] = 0.0f;
    } else if ((status & 0xF0) == 0xB0 && (data1 == 120 || data1 == 123)) {
        // All notes off: the notes still waiting to start are forgotten, the ends go out now.
        for (int i = 0; i < queued; i++)
            if ((queue[i].status & 15) == ch && sb_is_note_off(queue[i].status, queue[i].velocity))
                sb_send(queue[i].status, queue[i].pitch, queue[i].velocity, frame);
        int kept = 0;
        for (int i = 0; i < queued; i++)
            if ((queue[i].status & 15) != ch) queue[kept++] = queue[i];
        queued = kept;
        for (int k = 0; k < 128; k++) lateBy[ch][k] = 0.0f;
        sb_send(status, data1, data2, frame);
    } else {
        sb_send(status, data1, data2, frame);
    }
}

SB_EXPORT("sb_process_midi") int sb_process_midi(int frames) {
    strumChord();
    // Send what falls in this block in the order it is due (ends before starts at the same moment).
    for (;;) {
        int best = -1;
        for (int i = 0; i < queued; i++) {
            struct pending* p = &queue[i];
            if (p->wait >= frames || p->wait < -1e17) continue;
            if (best < 0 || p->wait < queue[best].wait ||
                (p->wait == queue[best].wait && sb_is_note_off(p->status, p->velocity) && !sb_is_note_off(queue[best].status, queue[best].velocity)))
                best = i;
        }
        if (best < 0) break;
        sb_send(queue[best].status, queue[best].pitch, queue[best].velocity, queue[best].wait < 0 ? 0 : (int)queue[best].wait);
        queue[best].wait = -1e18;  // sent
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
