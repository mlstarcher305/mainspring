// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// WebAssembly audio modules. A module is a .wasm file written in any
// language that compiles to WebAssembly (C, C++, Rust, Zig, AssemblyScript).
// It runs in a sandbox: it can touch only its own memory and calls nothing
// in the host, so a broken module cannot crash Signalbox. docs/WASM.md has
// the contract; in short, a module exports:
//
//   memory                              its linear memory
//   sb_buffer(i32 channel) -> i32       where the host writes and reads
//                                       channel 0 and 1 of a block (float32)
//   sb_process(i32 frames)              process that many frames in place
// and optionally:
//   sb_init(f64 sampleRate, i32 maxBlock) -> i32   0 = ok
//   sb_meta() -> i32                    address of a NUL-terminated JSON text:
//                                       {"name", "instrument", "params": [{"id",
//                                       "name", "min", "max", "default"}]}
//   sb_set_param(i32 index, f32 value)
//   sb_midi(i32 status, i32 data1, i32 data2, i32 frame)   before sb_process
//   sb_time(f64 bpm, f64 quarter, i32 playing)              before sb_process
//   sb_latency() -> i32                 samples of delay it adds
// A MIDI effect ("midiEffect": true in its meta) needs no audio exports;
// instead it gets sb_time and sb_midi for the block, then:
//   sb_process_midi(i32 frames) -> i32  how many events it wrote
//   sb_midi_out() -> i32                address of up to 512 events of four
//                                       i32 each: status, data1, data2, frame
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "signalbox/Processor.h"

namespace signalbox {

struct WasmLoadResult {
    std::unique_ptr<Processor> processor;  // null on error
    std::string error;
};

// Loads and starts a module from its bytes. Call off the audio thread.
WasmLoadResult loadWasm(const std::vector<uint8_t>& bytes, const std::string& name, double sampleRate,
                        int maxBlockSize);
WasmLoadResult loadWasmFile(const std::string& path, double sampleRate, int maxBlockSize);
// A slot's spec: path (a .wasm file) or code (the module's bytes in base64).
WasmLoadResult loadWasmSlot(const std::string& path, const std::string& base64, const std::string& name,
                            double sampleRate, int maxBlockSize);

}  // namespace signalbox
