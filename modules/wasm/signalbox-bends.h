// Pitch bends for Signalbox WebAssembly instruments, in C. Copy this file
// beside signalbox.h; it has no dependencies. See docs/WASM.md.
//
// Signalbox plays tunings and notes with their own bends the way MPE does:
// each such note comes on a MIDI channel of its own (2 to 16) with a pitch
// bend for that channel. An instrument that keeps a bend per channel plays
// them in tune. Call sb_bends_midi() with every message, and ask
// sb_bend_semitones(channel) how far a note on that channel is moved.
//
// Channel 1 bends every note, by two semitones at full throw. The other
// channels bend 48 semitones unless the host says otherwise (RPN 0).
// SPDX-License-Identifier: MIT
#pragma once

static float sb_bend_raw[16];  // -1..1 per channel
static unsigned char sb_bend_rpn[16][2] = {{127, 127}, {127, 127}, {127, 127}, {127, 127}, {127, 127}, {127, 127},
                                           {127, 127}, {127, 127}, {127, 127}, {127, 127}, {127, 127}, {127, 127},
                                           {127, 127}, {127, 127}, {127, 127}, {127, 127}};
static float sb_bend_range = 48.0f;

// Takes any MIDI message. Returns the channel (0 to 15) whose notes changed
// pitch, where 0 means every note, or -1 when no pitch changed.
static inline int sb_bends_midi(int status, int data1, int data2) {
    const int ch = status & 0x0F, type = status & 0xF0;
    if (type == 0xE0) {
        sb_bend_raw[ch] = (float)((data1 | (data2 << 7)) - 8192) / 8192.0f;
        return ch;
    }
    if (type != 0xB0) return -1;
    if (data1 == 101) sb_bend_rpn[ch][0] = (unsigned char)data2;
    else if (data1 == 100) sb_bend_rpn[ch][1] = (unsigned char)data2;
    else if (data1 == 6 && ch != 0 && sb_bend_rpn[ch][0] == 0 && sb_bend_rpn[ch][1] == 0 && data2 >= 1 && data2 <= 96 &&
             sb_bend_range != (float)data2) {
        sb_bend_range = (float)data2;
        return 0;
    }
    return -1;
}

// Semitones to add to a note that came on `channel` (0 to 15).
static inline float sb_bend_semitones(int channel) {
    const float all = sb_bend_raw[0] * 2.0f;
    return (channel & 0x0F) == 0 ? all : all + sb_bend_raw[channel & 0x0F] * sb_bend_range;
}

// 2^(semitones/12): what to multiply a frequency by. No libm needed.
static inline double sb_pitch_ratio(double semitones) {
    double x = semitones / 12.0, r = 1.0;
    while (x >= 1.0) { r *= 2.0; x -= 1.0; }
    while (x < 0.0) { r *= 0.5; x += 1.0; }
    // 2^x for x in [0, 1) as e^(x ln 2), by its series.
    const double y = x * 0.6931471805599453;
    double term = 1.0, sum = 1.0;
    for (int i = 1; i < 12; i++) { term *= y / i; sum += term; }
    return r * sum;
}
