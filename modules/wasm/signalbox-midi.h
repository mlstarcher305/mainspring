// Signalbox WebAssembly MIDI effect helpers for C and C++. Copy this file
// into your module; it has no dependencies. See docs/WASM.md ("MIDI effects").
// A MIDI effect sits in a track's MIDI-effect chain in front of the
// instrument. Each block the host calls sb_time, then sb_midi once for each
// message coming in, then sb_process_midi(frames): write what should play
// with sb_send() and return sb_sent(). Anything you don't send is gone, so
// pass on what you leave alone.
// SPDX-License-Identifier: MIT
#pragma once

#define SB_EXPORT(name) __attribute__((export_name(name)))
#define SB_MIDI_OUT_MAX 512

static int sb_out[SB_MIDI_OUT_MAX * 4];
static int sb_out_count;

SB_EXPORT("sb_midi_out") int* sb_midi_out(void) { return sb_out; }

// Queue a message to play `frame` samples into the current block.
static inline void sb_send(int status, int data1, int data2, int frame) {
    if (sb_out_count >= SB_MIDI_OUT_MAX) return;
    int* e = sb_out + sb_out_count * 4;
    e[0] = status; e[1] = data1 & 127; e[2] = data2 & 127; e[3] = frame;
    sb_out_count++;
}

// Call at the end of sb_process_midi: returns the count and starts a new block.
static inline int sb_sent(void) {
    int n = sb_out_count;
    sb_out_count = 0;
    return n;
}

static inline int sb_is_note_on(int status, int velocity) { return (status & 0xF0) == 0x90 && velocity > 0; }
static inline int sb_is_note_off(int status, int velocity) {
    return (status & 0xF0) == 0x80 || ((status & 0xF0) == 0x90 && velocity == 0);
}
static inline int sb_clampi(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }
