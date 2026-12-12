// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "signalbox/ClapModule.h"

#include <clap/clap.h>
#include <dlfcn.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <mutex>
#include <set>

namespace signalbox {

namespace fs = std::filesystem;

namespace {

// ------------------------------------------------------------------ the file

// On macOS a .clap is a bundle folder with the library in Contents/MacOS.
std::string libraryFile(const std::string& path) {
    std::error_code ec;
    if (!fs::is_directory(path, ec)) return path;
    const fs::path dir = fs::path(path) / "Contents" / "MacOS";
    const fs::path named = dir / fs::path(path).stem();
    if (fs::is_regular_file(named, ec)) return named.string();
    for (const auto& e : fs::directory_iterator(dir, ec))
        if (e.is_regular_file(ec)) return e.path().string();
    return path;
}

// One loaded .clap, shared by every plugin made from it and closed with the last.
struct Library {
    void* handle = nullptr;
    const clap_plugin_entry* entry = nullptr;
    const clap_plugin_factory* factory = nullptr;
    std::string path;

    ~Library() {
        if (entry && entry->deinit) entry->deinit();
        if (handle) ::dlclose(handle);
    }
};

std::mutex gLibraries;
std::map<std::string, std::weak_ptr<Library>>& libraries() {
    static std::map<std::string, std::weak_ptr<Library>> m;
    return m;
}

std::shared_ptr<Library> openLibrary(const std::string& path, std::string& error) {
    std::lock_guard lock(gLibraries);
    if (auto it = libraries().find(path); it != libraries().end())
        if (auto lib = it->second.lock()) return lib;
    std::error_code ec;
    if (!fs::exists(path, ec)) {
        error = "no such file: " + path;
        return nullptr;
    }
    auto lib = std::make_shared<Library>();
    lib->path = path;
    lib->handle = ::dlopen(libraryFile(path).c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!lib->handle) {
        const char* why = ::dlerror();
        error = "could not open " + path + (why ? std::string(": ") + why : std::string());
        return nullptr;
    }
    auto* entry = static_cast<const clap_plugin_entry*>(::dlsym(lib->handle, "clap_entry"));
    if (!entry || !entry->init || !entry->get_factory) {
        error = path + " is not a CLAP plugin (no clap_entry)";
        return nullptr;
    }
    if (!clap_version_is_compatible(entry->clap_version)) {
        error = path + " was built for a CLAP version this host does not speak";
        return nullptr;
    }
    if (!entry->init(path.c_str())) {
        error = path + " refused to start";
        return nullptr;
    }
    lib->entry = entry;
    lib->factory = static_cast<const clap_plugin_factory*>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
    if (!lib->factory) {
        error = path + " has no plugins in it";
        return nullptr;
    }
    libraries()[path] = lib;
    return lib;
}

ClapPluginInfo describe(const clap_plugin_descriptor* d) {
    ClapPluginInfo info;
    auto text = [](const char* s) { return s ? std::string(s) : std::string(); };
    info.id = text(d->id);
    info.name = text(d->name);
    info.vendor = text(d->vendor);
    info.version = text(d->version);
    info.description = text(d->description);
    for (const char* const* f = d->features; f && *f; ++f) info.features.emplace_back(*f);
    info.instrument = std::find(info.features.begin(), info.features.end(), CLAP_PLUGIN_FEATURE_INSTRUMENT) != info.features.end();
    return info;
}

// ------------------------------------------------------------------ state as text

const char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string toBase64(const std::string& in) {
    std::string out;
    out.reserve((in.size() + 2) / 3 * 4);
    for (size_t i = 0; i < in.size(); i += 3) {
        const uint32_t a = static_cast<uint8_t>(in[i]);
        const uint32_t b = i + 1 < in.size() ? static_cast<uint8_t>(in[i + 1]) : 0;
        const uint32_t c = i + 2 < in.size() ? static_cast<uint8_t>(in[i + 2]) : 0;
        const uint32_t n = (a << 16) | (b << 8) | c;
        out += kB64[(n >> 18) & 63];
        out += kB64[(n >> 12) & 63];
        out += i + 1 < in.size() ? kB64[(n >> 6) & 63] : '=';
        out += i + 2 < in.size() ? kB64[n & 63] : '=';
    }
    return out;
}

std::string fromBase64(const std::string& in) {
    std::string out;
    uint32_t acc = 0;
    int bits = 0;
    for (char ch : in) {
        const char* at = std::strchr(kB64, ch);
        if (!at || ch == '\0') continue;  // padding and anything else
        acc = (acc << 6) | static_cast<uint32_t>(at - kB64);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out += static_cast<char>((acc >> bits) & 0xFF);
        }
    }
    return out;
}

// ------------------------------------------------------------------ one plugin

// The role this thread plays for plugins that ask (thread-check extension).
thread_local bool tAudioThread = false;

class ClapModule;
std::mutex gInstances;
std::set<ClapModule*>& instances() {
    static std::set<ClapModule*> s;
    return s;
}

union Event {
    clap_event_header header;
    clap_event_note note;
    clap_event_midi midi;
    clap_event_param_value param;
    clap_event_transport transport;
};

class ClapModule final : public Processor {
public:
    ClapModule(std::shared_ptr<Library> lib, ClapPluginInfo info) : lib_(std::move(lib)), info_(std::move(info)) {
        host_.clap_version = CLAP_VERSION;
        host_.host_data = this;
        host_.name = "Signalbox";
        host_.vendor = "Signalbox contributors";
        host_.url = "https://github.com/mlstarcher305/mainspring";
        host_.version = "0.1";
        host_.get_extension = [](const clap_host* h, const char* id) -> const void* { return self(h)->extension(id); };
        host_.request_restart = [](const clap_host*) {};  // not while it runs (see ClapModule.h)
        host_.request_process = [](const clap_host*) {};  // it is processed all the time
        host_.request_callback = [](const clap_host* h) { self(h)->wantsCallback_.store(true, std::memory_order_release); };
        events_.reserve(kMaxEvents);
        pendingParams_.reserve(256);
        {
            std::lock_guard lock(gInstances);
            instances().insert(this);
        }
    }

    ~ClapModule() override {
        {
            std::lock_guard lock(gInstances);
            instances().erase(this);
        }
        if (plugin_) {
            if (processing_) {
                tAudioThread = true;
                plugin_->stop_processing(plugin_);
                tAudioThread = false;
            }
            if (active_) plugin_->deactivate(plugin_);
            plugin_->destroy(plugin_);
        }
    }

    bool create(double sampleRate, int maxBlock, std::string& error) {
        plugin_ = lib_->factory->create_plugin(lib_->factory, &host_, info_.id.c_str());
        if (!plugin_) {
            error = info_.name + " could not be made";
            return false;
        }
        if (!plugin_->init(plugin_)) {
            error = info_.name + " failed to start";
            return false;
        }
        params_ = ext<clap_plugin_params>(CLAP_EXT_PARAMS);
        state_ = ext<clap_plugin_state>(CLAP_EXT_STATE);
        latency_ = ext<clap_plugin_latency>(CLAP_EXT_LATENCY);
        readPorts();
        readParams();
        prepare(sampleRate, maxBlock);
        if (!active_) {
            error = info_.name + " would not run at " + std::to_string(static_cast<int>(sampleRate)) + " Hz";
            return false;
        }
        return true;
    }

    // ---- Processor

    void prepare(double sampleRate, int maxBlockSize) override {
        if (!plugin_) return;
        if (active_ && sampleRate == sampleRate_ && maxBlockSize == maxBlock_) return;
        if (processing_) {
            tAudioThread = true;
            plugin_->stop_processing(plugin_);
            tAudioThread = false;
            processing_ = false;
        }
        if (active_) plugin_->deactivate(plugin_);
        sampleRate_ = sampleRate;
        maxBlock_ = std::max(1, maxBlockSize);
        for (auto* ports : {&inPorts_, &outPorts_})
            for (auto& p : *ports) {
                p.samples.assign(static_cast<size_t>(p.channels) * static_cast<size_t>(maxBlock_), 0.0f);
                p.pointers.resize(static_cast<size_t>(p.channels));
                for (int c = 0; c < p.channels; ++c) p.pointers[static_cast<size_t>(c)] = p.samples.data() + static_cast<size_t>(c) * static_cast<size_t>(maxBlock_);
            }
        inBuffers_.assign(inPorts_.size(), clap_audio_buffer{});
        outBuffers_.assign(outPorts_.size(), clap_audio_buffer{});
        for (size_t i = 0; i < inPorts_.size(); ++i) {
            inBuffers_[i].data32 = inPorts_[i].pointers.data();
            inBuffers_[i].channel_count = static_cast<uint32_t>(inPorts_[i].channels);
        }
        for (size_t i = 0; i < outPorts_.size(); ++i) {
            outBuffers_[i].data32 = outPorts_[i].pointers.data();
            outBuffers_[i].channel_count = static_cast<uint32_t>(outPorts_[i].channels);
        }
        active_ = plugin_->activate(plugin_, sampleRate_, 1, static_cast<uint32_t>(maxBlock_));
        latencySamples_ = active_ && latency_ && latency_->get ? static_cast<int>(latency_->get(plugin_)) : 0;
    }

    void process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi, const TimeInfo& time) override {
        if (!active_ || numFrames <= 0 || numFrames > maxBlock_) return;
        tAudioThread = true;
        if (!processing_) {
            processing_ = plugin_->start_processing(plugin_);
            if (!processing_) {
                tAudioThread = false;
                return;
            }
        }
        if (resetWanted_.exchange(false, std::memory_order_acq_rel)) plugin_->reset(plugin_);

        // Events, in time order: parameter changes first, then the block's notes.
        events_.clear();
        for (const auto& [index, value] : pendingParams_) {
            if (events_.size() >= kMaxEvents) break;
            Event e{};
            e.param.header = header(sizeof(clap_event_param_value), 0, CLAP_EVENT_PARAM_VALUE);
            e.param.param_id = paramIds_[static_cast<size_t>(index)];
            e.param.cookie = paramCookies_[static_cast<size_t>(index)];
            e.param.note_id = -1;
            e.param.port_index = e.param.channel = e.param.key = -1;
            e.param.value = value;
            events_.push_back(e);
        }
        pendingParams_.clear();
        if (takesNotes_)
            for (const auto& m : midi) {
                if (events_.size() >= kMaxEvents) break;
                const uint32_t at = static_cast<uint32_t>(std::clamp(m.offset, 0, numFrames - 1));
                const uint8_t kind = m.status & 0xF0;
                Event e{};
                if (noteEvents_ && (kind == 0x90 || kind == 0x80)) {
                    const bool on = kind == 0x90 && m.data2 > 0;
                    e.note.header = header(sizeof(clap_event_note), at, on ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF);
                    e.note.note_id = -1;
                    e.note.port_index = 0;
                    e.note.channel = static_cast<int16_t>(m.status & 0x0F);
                    e.note.key = static_cast<int16_t>(m.data1 & 0x7F);
                    e.note.velocity = m.data2 / 127.0;
                } else if (midiEvents_ && m.status < 0xF0) {
                    e.midi.header = header(sizeof(clap_event_midi), at, CLAP_EVENT_MIDI);
                    e.midi.port_index = 0;
                    e.midi.data[0] = m.status;
                    e.midi.data[1] = m.data1;
                    e.midi.data[2] = m.data2;
                } else {
                    continue;
                }
                events_.push_back(e);
            }

        // The main input takes the track's audio; other inputs hear silence.
        for (size_t p = 0; p < inPorts_.size(); ++p)
            for (int c = 0; c < inPorts_[p].channels; ++c) {
                float* dst = inPorts_[p].pointers[static_cast<size_t>(c)];
                if (p == 0 && numChannels > 0)
                    std::copy_n(audio[std::min(c, numChannels - 1)], numFrames, dst);
                else
                    std::fill_n(dst, numFrames, 0.0f);
            }
        for (auto& p : outPorts_)
            for (auto* ch : p.pointers) std::fill_n(ch, numFrames, 0.0f);
        for (auto& b : inBuffers_) b.constant_mask = 0;
        for (auto& b : outBuffers_) b.constant_mask = 0;

        clap_event_transport transport{};
        transport.header = header(sizeof(clap_event_transport), 0, CLAP_EVENT_TRANSPORT);
        transport.flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_HAS_BEATS_TIMELINE | CLAP_TRANSPORT_HAS_SECONDS_TIMELINE |
                          CLAP_TRANSPORT_HAS_TIME_SIGNATURE | (time.playing ? CLAP_TRANSPORT_IS_PLAYING : 0u) |
                          (time.loopEndQuarter > time.loopStartQuarter ? CLAP_TRANSPORT_IS_LOOP_ACTIVE : 0u);
        auto beats = [](double q) { return static_cast<clap_beattime>(std::llround(q * static_cast<double>(CLAP_BEATTIME_FACTOR))); };
        transport.song_pos_beats = beats(time.quarterPosition);
        transport.song_pos_seconds = static_cast<clap_sectime>(
            std::llround(static_cast<double>(time.timelineSample) / time.sampleRate * static_cast<double>(CLAP_SECTIME_FACTOR)));
        transport.tempo = time.bpm;
        transport.bar_start = beats(time.barStartQuarter);
        const double barQuarters = time.meter.numerator * 4.0 / std::max(1, time.meter.denominator);
        transport.bar_number = barQuarters > 0 ? static_cast<int32_t>(std::floor(time.barStartQuarter / barQuarters + 1e-9)) : 0;
        transport.loop_start_beats = beats(time.loopStartQuarter);
        transport.loop_end_beats = beats(time.loopEndQuarter);
        transport.tsig_num = static_cast<uint16_t>(time.meter.numerator);
        transport.tsig_denom = static_cast<uint16_t>(time.meter.denominator);

        clap_input_events in{};
        in.ctx = this;
        in.size = [](const clap_input_events* l) { return static_cast<uint32_t>(static_cast<ClapModule*>(l->ctx)->events_.size()); };
        in.get = [](const clap_input_events* l, uint32_t i) -> const clap_event_header* {
            auto& ev = static_cast<ClapModule*>(l->ctx)->events_;
            return i < ev.size() ? &ev[i].header : nullptr;
        };
        clap_output_events out{};
        out.ctx = this;
        out.try_push = [](const clap_output_events*, const clap_event_header*) { return true; };  // heard, not used yet

        clap_process proc{};
        proc.steady_time = -1;
        proc.frames_count = static_cast<uint32_t>(numFrames);
        proc.transport = &transport;
        proc.audio_inputs = inBuffers_.empty() ? nullptr : inBuffers_.data();
        proc.audio_outputs = outBuffers_.empty() ? nullptr : outBuffers_.data();
        proc.audio_inputs_count = static_cast<uint32_t>(inBuffers_.size());
        proc.audio_outputs_count = static_cast<uint32_t>(outBuffers_.size());
        proc.in_events = &in;
        proc.out_events = &out;
        const clap_process_status status = plugin_->process(plugin_, &proc);
        tAudioThread = false;
        if (status == CLAP_PROCESS_ERROR || outPorts_.empty()) return;  // the input passes through untouched

        // An instrument adds to the track; an effect replaces what came in.
        const auto& main = outPorts_[0];
        for (int c = 0; c < numChannels; ++c) {
            const float* src = main.pointers[static_cast<size_t>(std::min(c, main.channels - 1))];
            if (info_.instrument)
                for (int i = 0; i < numFrames; ++i) audio[c][i] += src[i];
            else
                std::copy_n(src, numFrames, audio[c]);
        }
    }

    void reset() override { resetWanted_.store(true, std::memory_order_release); }
    bool isInstrument() const override { return info_.instrument; }
    const char* name() const override { return info_.name.c_str(); }
    std::vector<ParameterInfo> parameters() const override { return paramInfos_; }
    int latencySamples() const override { return latencySamples_; }

    std::string parameterText(int index, float value) const override {
        if (index < 0 || index >= static_cast<int>(paramIds_.size()) || !params_ || !params_->value_to_text) return {};
        char text[128] = {};
        if (!params_->value_to_text(plugin_, paramIds_[static_cast<size_t>(index)], value, text, sizeof text)) return {};
        return text;
    }

    void setParameter(int index, float value) override {
        if (index < 0 || index >= static_cast<int>(paramIds_.size())) return;
        // The latest value of a parameter within one block wins.
        for (auto& p : pendingParams_)
            if (p.first == index) {
                p.second = value;
                return;
            }
        if (pendingParams_.size() < pendingParams_.capacity()) pendingParams_.emplace_back(index, value);
    }

    std::string saveState() const override {
        if (!state_ || !state_->save) return {};
        std::string bytes;
        clap_ostream stream{};
        stream.ctx = &bytes;
        stream.write = [](const clap_ostream* s, const void* data, uint64_t size) -> int64_t {
            static_cast<std::string*>(s->ctx)->append(static_cast<const char*>(data), static_cast<size_t>(size));
            return static_cast<int64_t>(size);
        };
        if (!state_->save(plugin_, &stream)) return {};
        return toBase64(bytes);
    }

    void loadState(const std::string& state) override {
        if (!state_ || !state_->load || state.empty()) return;
        struct Reader {
            std::string bytes;
            size_t at = 0;
        } reader{fromBase64(state), 0};
        clap_istream stream{};
        stream.ctx = &reader;
        stream.read = [](const clap_istream* s, void* buffer, uint64_t size) -> int64_t {
            auto* r = static_cast<Reader*>(s->ctx);
            const size_t n = std::min(static_cast<size_t>(size), r->bytes.size() - r->at);
            std::memcpy(buffer, r->bytes.data() + r->at, n);
            r->at += n;
            return static_cast<int64_t>(n);
        };
        state_->load(plugin_, &stream);
    }

    void idle() {
        if (plugin_ && wantsCallback_.exchange(false, std::memory_order_acq_rel) && plugin_->on_main_thread) plugin_->on_main_thread(plugin_);
    }

private:
    static constexpr size_t kMaxEvents = 2048;

    struct Port {
        int channels = 0;
        std::vector<float> samples;
        std::vector<float*> pointers;
    };

    static ClapModule* self(const clap_host* h) { return static_cast<ClapModule*>(h->host_data); }

    template <typename T>
    const T* ext(const char* id) const {
        return static_cast<const T*>(plugin_->get_extension(plugin_, id));
    }

    static clap_event_header header(size_t size, uint32_t time, uint16_t type) {
        clap_event_header h{};
        h.size = static_cast<uint32_t>(size);
        h.time = time;
        h.space_id = CLAP_CORE_EVENT_SPACE_ID;
        h.type = type;
        h.flags = 0;
        return h;
    }

    // What the host offers a plugin that asks.
    const void* extension(const char* id) const {
        static const clap_host_thread_check threadCheck = {
            [](const clap_host*) { return !tAudioThread; },
            [](const clap_host*) { return tAudioThread; },
        };
        static const clap_host_params params = {
            [](const clap_host*, clap_param_rescan_flags) {},
            [](const clap_host*, clap_id, clap_param_clear_flags) {},
            [](const clap_host*) {},
        };
        static const clap_host_state state = {[](const clap_host*) {}};
        static const clap_host_latency latency = {[](const clap_host*) {}};
        static const clap_host_log log = {[](const clap_host*, clap_log_severity, const char*) {}};
        if (!std::strcmp(id, CLAP_EXT_THREAD_CHECK)) return &threadCheck;
        if (!std::strcmp(id, CLAP_EXT_PARAMS)) return &params;
        if (!std::strcmp(id, CLAP_EXT_STATE)) return &state;
        if (!std::strcmp(id, CLAP_EXT_LATENCY)) return &latency;
        if (!std::strcmp(id, CLAP_EXT_LOG)) return &log;
        return nullptr;
    }

    void readPorts() {
        const auto* audio = ext<clap_plugin_audio_ports>(CLAP_EXT_AUDIO_PORTS);
        auto read = [&](bool input, std::vector<Port>& ports) {
            const uint32_t n = audio && audio->count ? audio->count(plugin_, input) : 0;
            for (uint32_t i = 0; i < n && i < 16; ++i) {
                clap_audio_port_info info{};
                Port p;
                p.channels = audio->get(plugin_, i, input, &info) ? static_cast<int>(std::clamp<uint32_t>(info.channel_count, 1, 16)) : 2;
                ports.push_back(std::move(p));
            }
        };
        read(true, inPorts_);
        read(false, outPorts_);
        // A plugin that names no ports: stereo out, and stereo in for an effect.
        if (!audio) {
            outPorts_.push_back({2, {}, {}});
            if (!info_.instrument) inPorts_.push_back({2, {}, {}});
        }
        const auto* notes = ext<clap_plugin_note_ports>(CLAP_EXT_NOTE_PORTS);
        if (notes && notes->count && notes->count(plugin_, true) > 0) {
            clap_note_port_info info{};
            if (notes->get(plugin_, 0, true, &info)) {
                takesNotes_ = true;
                noteEvents_ = (info.supported_dialects & CLAP_NOTE_DIALECT_CLAP) != 0;
                midiEvents_ = (info.supported_dialects & CLAP_NOTE_DIALECT_MIDI) != 0;
            }
        }
    }

    void readParams() {
        if (!params_ || !params_->count || !params_->get_info) return;
        const uint32_t n = params_->count(plugin_);
        for (uint32_t i = 0; i < n && paramInfos_.size() < 1024; ++i) {
            clap_param_info info{};
            if (!params_->get_info(plugin_, i, &info)) continue;
            if (info.flags & (CLAP_PARAM_IS_HIDDEN | CLAP_PARAM_IS_READONLY)) continue;
            ParameterInfo p;
            p.id = std::to_string(info.id);
            p.name = info.name;
            p.min = static_cast<float>(info.min_value);
            p.max = static_cast<float>(info.max_value);
            p.defaultValue = static_cast<float>(info.default_value);
            // A stepped parameter with a few steps is a choice: ask the plugin what each is called.
            const double steps = info.max_value - info.min_value;
            if ((info.flags & CLAP_PARAM_IS_STEPPED) && info.min_value == 0 && steps >= 1 && steps <= 31 && params_->value_to_text) {
                std::vector<std::string> names;
                for (int v = 0; v <= static_cast<int>(steps); ++v) {
                    char text[128] = {};
                    if (!params_->value_to_text(plugin_, info.id, v, text, sizeof text) || !text[0]) break;
                    names.emplace_back(text);
                }
                if (names.size() == static_cast<size_t>(steps) + 1) p.choices = std::move(names);
            }
            paramInfos_.push_back(std::move(p));
            paramIds_.push_back(info.id);
            paramCookies_.push_back(info.cookie);
        }
    }

    std::shared_ptr<Library> lib_;
    ClapPluginInfo info_;
    clap_host host_{};
    const clap_plugin* plugin_ = nullptr;
    const clap_plugin_params* params_ = nullptr;
    const clap_plugin_state* state_ = nullptr;
    const clap_plugin_latency* latency_ = nullptr;

    double sampleRate_ = 0.0;
    int maxBlock_ = 0;
    bool active_ = false;
    bool processing_ = false;  // audio thread
    int latencySamples_ = 0;
    std::atomic<bool> resetWanted_{false};
    std::atomic<bool> wantsCallback_{false};

    std::vector<Port> inPorts_, outPorts_;
    std::vector<clap_audio_buffer> inBuffers_, outBuffers_;
    bool takesNotes_ = false, noteEvents_ = false, midiEvents_ = false;

    std::vector<ParameterInfo> paramInfos_;
    std::vector<clap_id> paramIds_;
    std::vector<void*> paramCookies_;
    std::vector<std::pair<int, float>> pendingParams_;  // audio thread
    std::vector<Event> events_;                         // audio thread
};

}  // namespace

// ------------------------------------------------------------------ public

ClapScan scanClapFile(const std::string& path) {
    ClapScan scan;
    auto lib = openLibrary(path, scan.error);
    if (!lib) return scan;
    const uint32_t n = lib->factory->get_plugin_count(lib->factory);
    for (uint32_t i = 0; i < n; ++i)
        if (const auto* d = lib->factory->get_plugin_descriptor(lib->factory, i); d && d->id && d->name) scan.plugins.push_back(describe(d));
    return scan;
}

std::vector<std::string> clapFolders() {
    std::vector<std::string> out;
    auto add = [&](const fs::path& p) {
        std::error_code ec;
        if (!p.empty() && fs::is_directory(p, ec) && std::find(out.begin(), out.end(), p.string()) == out.end()) out.push_back(p.string());
    };
    const char* home = std::getenv("HOME");
#if defined(__APPLE__)
    if (home) add(fs::path(home) / "Library/Audio/Plug-Ins/CLAP");
    add("/Library/Audio/Plug-Ins/CLAP");
#else
    if (home) add(fs::path(home) / ".clap");
    add("/usr/lib/clap");
    add("/usr/local/lib/clap");
#endif
    if (const char* extra = std::getenv("CLAP_PATH")) {
        std::string all = extra;
        size_t from = 0;
        while (from <= all.size()) {
            const size_t to = std::min(all.find(':', from), all.size());
            add(all.substr(from, to - from));
            from = to + 1;
        }
    }
    return out;
}

std::vector<std::string> findClapFiles(const std::vector<std::string>& folders) {
    std::vector<std::string> out;
    std::error_code ec;
    for (const auto& folder : folders) {
        fs::recursive_directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec), end;
        for (; !ec && it != end; it.increment(ec)) {
            if (it->path().extension() != ".clap") continue;
            out.push_back(it->path().string());
            if (it->is_directory(ec)) it.disable_recursion_pending();  // a macOS bundle: do not look inside
        }
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

ClapLoadResult loadClapPlugin(const std::string& path, const std::string& pluginId, double sampleRate, int maxBlockSize) {
    ClapLoadResult r;
    auto lib = openLibrary(path, r.error);
    if (!lib) return r;
    const uint32_t n = lib->factory->get_plugin_count(lib->factory);
    for (uint32_t i = 0; i < n; ++i) {
        const auto* d = lib->factory->get_plugin_descriptor(lib->factory, i);
        if (!d || !d->id || !d->name) continue;
        if (!pluginId.empty() && pluginId != d->id) continue;
        auto module = std::make_unique<ClapModule>(lib, describe(d));
        if (module->create(sampleRate, maxBlockSize, r.error)) r.processor = std::move(module);
        return r;
    }
    r.error = pluginId.empty() ? path + " has no plugins in it" : "no plugin \"" + pluginId + "\" in " + path;
    return r;
}

void clapIdle() {
    std::lock_guard lock(gInstances);
    for (auto* m : instances()) m->idle();
}

}  // namespace signalbox
