// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/WasmModule.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <nlohmann/json.hpp>

#include "wasm_export.h"

namespace signalbox {
namespace {

using json = nlohmann::json;

constexpr uint32_t kStackSize = 64 * 1024;  // operand and call stack per instance
constexpr uint32_t kHeapSize = 0;           // modules bring their own memory

std::once_flag runtimeOnce;
bool runtimeOk = false;

bool ensureRuntime() {
    std::call_once(runtimeOnce, [] {
        RuntimeInitArgs args;
        std::memset(&args, 0, sizeof(args));
        args.mem_alloc_type = Alloc_With_System_Allocator;
        runtimeOk = wasm_runtime_full_init(&args);
    });
    return runtimeOk;
}

// WAMR wants each thread that runs wasm to be set up once.
void ensureThread() {
    thread_local bool ready = false;
    if (!ready) {
        if (!wasm_runtime_thread_env_inited()) wasm_runtime_init_thread_env();
        ready = true;
    }
}

uint32_t f32bits(float f) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

void putF64(uint32_t* argv, double d) { std::memcpy(argv, &d, 8); }

class WasmProcessor final : public Processor {
public:
    ~WasmProcessor() override {
        if (env_) wasm_runtime_destroy_exec_env(env_);
        if (inst_) wasm_runtime_deinstantiate(inst_);
        if (module_) wasm_runtime_unload(module_);
    }

    std::string load(std::vector<uint8_t> bytes, const std::string& name, double sampleRate, int maxBlock) {
        name_ = name;
        bytes_ = std::move(bytes);  // WAMR keeps pointers into the bytes
        char err[256] = {0};
        module_ = wasm_runtime_load(bytes_.data(), static_cast<uint32_t>(bytes_.size()), err, sizeof(err));
        if (!module_) return std::string("not a usable WebAssembly module: ") + err;
        // A module must not need anything from the host: every import fails.
        int32_t n = wasm_runtime_get_import_count(module_);
        for (int32_t i = 0; i < n; ++i) {
            wasm_import_t imp;
            wasm_runtime_get_import_type(module_, i, &imp);
            if (imp.kind == WASM_IMPORT_EXPORT_KIND_FUNC)
                return std::string("the module imports ") + imp.module_name + "." + imp.name +
                       "; Signalbox modules may not import functions (build with -nostdlib or no WASI)";
        }
        inst_ = wasm_runtime_instantiate(module_, kStackSize, kHeapSize, err, sizeof(err));
        if (!inst_) return std::string("could not start the module: ") + err;
        env_ = wasm_runtime_create_exec_env(inst_, kStackSize);
        if (!env_) return "could not create an execution environment";

        auto find = [&](const char* f) { return wasm_runtime_lookup_function(inst_, f); };
        fBuffer_ = find("sb_buffer");
        fProcess_ = find("sb_process");
        fProcessMidi_ = find("sb_process_midi");
        fMidiOut_ = find("sb_midi_out");
        fInit_ = find("sb_init");
        fMeta_ = find("sb_meta");
        fSetParam_ = find("sb_set_param");
        fMidi_ = find("sb_midi");
        fTime_ = find("sb_time");
        fHarmony_ = find("sb_harmony");
        fLatency_ = find("sb_latency");

        if (fMeta_) {
            uint32_t argv[1] = {0};
            if (!call(fMeta_, 0, argv)) return "sb_meta failed: " + lastError_;
            if (const char* text = string(argv[0])) {
                json meta = json::parse(text, nullptr, false);
                if (meta.is_discarded()) return "sb_meta did not return valid JSON";
                if (meta.contains("name") && meta["name"].is_string()) name_ = meta["name"].get<std::string>();
                instrument_ = meta.value("instrument", false);
                midiEffect_ = meta.value("midiEffect", false);
                for (const auto& p : meta.value("params", json::array())) {
                    ParameterInfo info;
                    info.id = p.value("id", std::string());
                    if (info.id.empty()) continue;
                    info.name = p.value("name", info.id);
                    info.min = p.value("min", 0.0f);
                    info.max = p.value("max", 1.0f);
                    info.defaultValue = p.value("default", info.min);
                    if (p.contains("choices") && p["choices"].is_array())
                        for (const auto& c : p["choices"])
                            if (c.is_string()) info.choices.push_back(c.get<std::string>());
                    if (p.contains("unit") && p["unit"].is_string()) info.unit = p["unit"].get<std::string>();
                    if (p.contains("mid") && p["mid"].is_number()) info.mid = p["mid"].get<float>();
                    params_.push_back(info);
                }
            }
        }
        if (midiEffect_) {
            if (!fProcessMidi_ || !fMidiOut_ || !find("sb_midi"))
                return "a MIDI effect must export sb_midi, sb_process_midi and sb_midi_out (see docs/WASM.md)";
            instrument_ = false;
        } else if (!fBuffer_ || !fProcess_) {
            return "the module must export sb_buffer and sb_process";
        }
        prepare(sampleRate, maxBlock);
        if (!lastError_.empty()) return lastError_;
        for (size_t i = 0; i < params_.size(); ++i) setParameter(static_cast<int>(i), params_[i].defaultValue);
        if (fLatency_) {
            uint32_t argv[1] = {0};
            if (call(fLatency_, 0, argv)) latency_ = std::max(0, static_cast<int32_t>(argv[0]));
        }
        failed_ = false;
        return {};
    }

    void prepare(double sampleRate, int maxBlockSize) override {
        ensureThread();
        maxBlock_ = std::max(1, maxBlockSize);
        if (fInit_) {
            uint32_t argv[3] = {0, 0, 0};
            putF64(argv, sampleRate);
            argv[2] = static_cast<uint32_t>(maxBlock_);
            if (!call(fInit_, 3, argv)) return;
            if (argv[0] != 0) {
                lastError_ = "sb_init returned " + std::to_string(static_cast<int32_t>(argv[0]));
                return;
            }
        }
        if (midiEffect_) {
            // Where the module writes the notes it plays, checked once.
            uint32_t argv[1] = {0};
            if (!call(fMidiOut_, 0, argv)) return;
            if (!wasm_runtime_validate_app_addr(inst_, argv[0], kMidiOutMax * 4 * sizeof(int32_t))) {
                lastError_ = "sb_midi_out() does not hold " + std::to_string(kMidiOutMax) + " events inside the module's memory";
                return;
            }
            midiOut_ = static_cast<int32_t*>(wasm_runtime_addr_app_to_native(inst_, argv[0]));
            return;
        }
        // Where the module wants its audio, checked once: a block must fit.
        for (int ch = 0; ch < 2; ++ch) {
            uint32_t argv[1] = {static_cast<uint32_t>(ch)};
            if (!call(fBuffer_, 1, argv)) return;
            const uint64_t addr = argv[0];
            if (!wasm_runtime_validate_app_addr(inst_, addr, static_cast<uint64_t>(maxBlock_) * sizeof(float))) {
                lastError_ = "sb_buffer(" + std::to_string(ch) + ") does not hold " + std::to_string(maxBlock_) +
                             " samples inside the module's memory";
                return;
            }
            buffers_[ch] = static_cast<float*>(wasm_runtime_addr_app_to_native(inst_, addr));
        }
    }

    void process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                 const TimeInfo& time) override {
        if (failed_.load(std::memory_order_relaxed) || !buffers_[0] || !buffers_[1]) {
            if (instrument_)
                for (int c = 0; c < numChannels; ++c) std::fill(audio[c], audio[c] + numFrames, 0.0f);
            return;
        }
        ensureThread();
        if (fTime_) {
            uint32_t argv[5];
            putF64(argv, time.bpm);
            putF64(argv + 2, time.quarterPosition);
            argv[4] = time.playing ? 1u : 0u;
            if (!call(fTime_, 5, argv)) return fail(audio, numChannels, numFrames);
        }
        if (fHarmony_) {
            uint32_t argv[4] = {static_cast<uint32_t>(time.keyRoot), time.keyMask, static_cast<uint32_t>(time.chordRoot), time.chordMask};
            if (!call(fHarmony_, 4, argv)) return fail(audio, numChannels, numFrames);
        }
        for (int start = 0; start < numFrames; start += maxBlock_) {
            const int n = std::min(maxBlock_, numFrames - start);
            if (fMidi_)
                for (const auto& e : midi) {
                    if (e.offset < start || e.offset >= start + n) continue;
                    uint32_t argv[4] = {e.status, e.data1, e.data2, static_cast<uint32_t>(e.offset - start)};
                    if (!call(fMidi_, 4, argv)) return fail(audio, numChannels, numFrames);
                }
            for (int c = 0; c < 2; ++c) {
                const float* src = audio[std::min(c, numChannels - 1)] + start;
                std::memcpy(buffers_[c], src, static_cast<size_t>(n) * sizeof(float));
            }
            uint32_t argv[1] = {static_cast<uint32_t>(n)};
            if (!call(fProcess_, 1, argv)) return fail(audio, numChannels, numFrames);
            for (int c = 0; c < numChannels; ++c)
                std::memcpy(audio[c] + start, buffers_[std::min(c, 1)], static_cast<size_t>(n) * sizeof(float));
        }
    }

    void processMidi(std::span<const MidiEvent> in, MidiSink& out, int numFrames, const TimeInfo& time) override {
        if (failed_.load(std::memory_order_relaxed) || !midiOut_) {
            for (const auto& e : in) out.push(e);  // a stopped MIDI effect passes notes through
            return;
        }
        ensureThread();
        if (fTime_) {
            uint32_t argv[5];
            putF64(argv, time.bpm);
            putF64(argv + 2, time.quarterPosition);
            argv[4] = time.playing ? 1u : 0u;
            if (!call(fTime_, 5, argv)) return passThrough(in, out);
        }
        if (fHarmony_) {
            uint32_t argv[4] = {static_cast<uint32_t>(time.keyRoot), time.keyMask, static_cast<uint32_t>(time.chordRoot), time.chordMask};
            if (!call(fHarmony_, 4, argv)) return passThrough(in, out);
        }
        for (const auto& e : in) {
            uint32_t argv[4] = {e.status, e.data1, e.data2, static_cast<uint32_t>(e.offset)};
            if (!call(fMidi_, 4, argv)) return passThrough(in, out);
        }
        uint32_t argv[1] = {static_cast<uint32_t>(numFrames)};
        if (!call(fProcessMidi_, 1, argv)) return passThrough(in, out);
        const int count = std::clamp(static_cast<int32_t>(argv[0]), 0, kMidiOutMax);
        for (int i = 0; i < count; ++i) {
            const int32_t* ev = midiOut_ + i * 4;
            const int status = ev[0];
            if (status < 0x80 || status > 0xEF) continue;  // channel messages only
            out.push(std::clamp(ev[3], 0, std::max(0, numFrames - 1)), static_cast<uint8_t>(status),
                     static_cast<uint8_t>(ev[1] & 0x7F), static_cast<uint8_t>(ev[2] & 0x7F));
        }
    }

    void reset() override {}
    bool isInstrument() const override { return instrument_; }
    bool isMidiEffect() const override { return midiEffect_; }
    const char* name() const override { return name_.c_str(); }
    std::vector<ParameterInfo> parameters() const override { return params_; }
    void setParameter(int index, float value) override {
        if (!fSetParam_ || failed_.load(std::memory_order_relaxed)) return;
        ensureThread();
        uint32_t argv[2] = {static_cast<uint32_t>(index), f32bits(value)};
        if (!call(fSetParam_, 2, argv)) failed_ = true;
    }
    int latencySamples() const override { return latency_; }

    // A trap (out-of-bounds access, unreachable, stack overflow) stops the
    // module for good: it goes silent (instrument) or passes audio through.
    bool failed() const { return failed_; }
    const std::string& error() const { return lastError_; }

private:
    bool call(wasm_function_inst_t f, uint32_t argc, uint32_t* argv) {
        if (wasm_runtime_call_wasm(env_, f, argc, argv)) return true;
        const char* e = wasm_runtime_get_exception(inst_);
        lastError_ = e ? e : "trap";
        wasm_runtime_clear_exception(inst_);
        failed_ = true;
        return false;
    }

    static void passThrough(std::span<const MidiEvent> in, MidiSink& out) {
        for (const auto& e : in) out.push(e);
    }

    void fail(float* const* audio, int numChannels, int numFrames) {
        if (instrument_)
            for (int c = 0; c < numChannels; ++c) std::fill(audio[c], audio[c] + numFrames, 0.0f);
    }

    const char* string(uint32_t addr) {
        if (!addr || !wasm_runtime_validate_app_str_addr(inst_, addr)) return nullptr;
        return static_cast<const char*>(wasm_runtime_addr_app_to_native(inst_, addr));
    }

    std::vector<uint8_t> bytes_;
    wasm_module_t module_ = nullptr;
    wasm_module_inst_t inst_ = nullptr;
    wasm_exec_env_t env_ = nullptr;
    wasm_function_inst_t fBuffer_ = nullptr, fProcess_ = nullptr, fInit_ = nullptr, fMeta_ = nullptr,
                         fSetParam_ = nullptr, fMidi_ = nullptr, fTime_ = nullptr, fHarmony_ = nullptr, fLatency_ = nullptr,
                         fProcessMidi_ = nullptr, fMidiOut_ = nullptr;
    static constexpr int kMidiOutMax = 512;
    int32_t* midiOut_ = nullptr;
    bool midiEffect_ = false;
    float* buffers_[2] = {nullptr, nullptr};
    int maxBlock_ = 512;
    int latency_ = 0;
    bool instrument_ = false;
    std::string name_;
    std::vector<ParameterInfo> params_;
    std::string lastError_;
    std::atomic<bool> failed_{false};
};

}  // namespace

WasmLoadResult loadWasm(const std::vector<uint8_t>& bytes, const std::string& name, double sampleRate,
                        int maxBlockSize) {
    WasmLoadResult r;
    if (!ensureRuntime()) {
        r.error = "the WebAssembly runtime did not start";
        return r;
    }
    ensureThread();
    auto p = std::make_unique<WasmProcessor>();
    r.error = p->load(bytes, name, sampleRate, maxBlockSize);
    if (r.error.empty()) r.processor = std::move(p);
    return r;
}

WasmLoadResult loadWasmFile(const std::string& path, double sampleRate, int maxBlockSize) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return {nullptr, "cannot read " + path};
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return loadWasm(bytes, std::filesystem::path(path).stem().string(), sampleRate, maxBlockSize);
}

WasmLoadResult loadWasmSlot(const std::string& path, const std::string& base64, const std::string& name,
                            double sampleRate, int maxBlockSize) {
    if (!path.empty()) return loadWasmFile(path, sampleRate, maxBlockSize);
    std::vector<uint8_t> bytes;
    uint32_t acc = 0;
    int bits = 0;
    for (char c : base64) {
        int v;
        if (c >= 'A' && c <= 'Z') v = c - 'A';
        else if (c >= 'a' && c <= 'z') v = c - 'a' + 26;
        else if (c >= '0' && c <= '9') v = c - '0' + 52;
        else if (c == '+' || c == '-') v = 62;
        else if (c == '/' || c == '_') v = 63;
        else if (c == '=' || c == '\n' || c == '\r' || c == ' ') continue;
        else return {nullptr, "the module's code is not base64"};
        acc = (acc << 6) | static_cast<uint32_t>(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            bytes.push_back(static_cast<uint8_t>((acc >> bits) & 0xFF));
        }
    }
    return loadWasm(bytes, name.empty() ? "wasm" : name, sampleRate, maxBlockSize);
}

}  // namespace signalbox
