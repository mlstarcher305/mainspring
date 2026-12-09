// Signalbox WebAssembly module helpers for C and C++. Copy this file into
// your module; it has no dependencies. See docs/WASM.md.
// SPDX-License-Identifier: MIT
#pragma once

#define SB_EXPORT(name) __attribute__((export_name(name)))
#define SB_MAX_BLOCK 4096

// The host writes a block into these, calls sb_process, and reads them back.
static float sb_io[2][SB_MAX_BLOCK];

SB_EXPORT("sb_buffer") float* sb_buffer(int channel) { return sb_io[channel & 1]; }

static inline float sb_clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
