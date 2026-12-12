// Two small CLAP plugins for the host tests, in one .clap file: a gain effect
// (a continuous and a stepped parameter, saved state, 32 samples of reported
// latency) and a sine instrument played with CLAP note events.
// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include <clap/clap.h>

#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

const char* const kGainFeatures[] = {CLAP_PLUGIN_FEATURE_AUDIO_EFFECT, CLAP_PLUGIN_FEATURE_STEREO, nullptr};
const char* const kSineFeatures[] = {CLAP_PLUGIN_FEATURE_INSTRUMENT, CLAP_PLUGIN_FEATURE_SYNTHESIZER, nullptr};

const clap_plugin_descriptor kGain = {CLAP_VERSION, "org.signalbox.test.gain", "Test Gain", "Signalbox tests", "", "", "",
                                      "1.0.0",      "Turns audio up and down", kGainFeatures};
const clap_plugin_descriptor kSine = {CLAP_VERSION, "org.signalbox.test.sine", "Test Sine", "Signalbox tests", "", "", "",
                                      "1.0.0",      "One sine wave per note",  kSineFeatures};

const char* const kModes[] = {"Normal", "Invert", "Mute"};

struct Plugin {
    clap_plugin plugin{};
    bool sine = false;
    double rate = 48000.0;
    // gain
    double gain = 1.0;
    int mode = 0;
    // sine
    double level = 0.5;
    int note = -1;
    double velocity = 0.0;
    double phase = 0.0;
    bool sawTransport = false;
    double tempo = 0.0;
};

Plugin* self(const clap_plugin* p) { return static_cast<Plugin*>(p->plugin_data); }

void take(Plugin* s, const clap_event_header* h) {
    if (h->space_id != CLAP_CORE_EVENT_SPACE_ID) return;
    if (h->type == CLAP_EVENT_PARAM_VALUE) {
        const auto* e = reinterpret_cast<const clap_event_param_value*>(h);
        if (s->sine) {
            if (e->param_id == 1) s->level = e->value;
        } else {
            if (e->param_id == 10) s->gain = e->value;
            if (e->param_id == 20) s->mode = static_cast<int>(std::lround(e->value));
        }
    } else if (h->type == CLAP_EVENT_NOTE_ON) {
        const auto* e = reinterpret_cast<const clap_event_note*>(h);
        s->note = e->key;
        s->velocity = e->velocity;
        s->phase = 0.0;
    } else if (h->type == CLAP_EVENT_NOTE_OFF) {
        const auto* e = reinterpret_cast<const clap_event_note*>(h);
        if (e->key == s->note) s->note = -1;
    }
}

clap_process_status process(const clap_plugin* p, const clap_process* pr) {
    Plugin* s = self(p);
    if (pr->transport) {
        s->sawTransport = true;
        s->tempo = pr->transport->tempo;
    }
    const uint32_t count = pr->in_events ? pr->in_events->size(pr->in_events) : 0;
    uint32_t next = 0;
    for (uint32_t i = 0; i < pr->frames_count; ++i) {
        while (next < count) {
            const clap_event_header* h = pr->in_events->get(pr->in_events, next);
            if (h->time > i) break;
            take(s, h);
            ++next;
        }
        if (s->sine) {
            float v = 0.0f;
            if (s->note >= 0) {
                const double hz = 440.0 * std::pow(2.0, (s->note - 69) / 12.0);
                v = static_cast<float>(std::sin(s->phase * 6.283185307179586) * s->level * s->velocity);
                s->phase += hz / s->rate;
                if (s->phase >= 1.0) s->phase -= 1.0;
            }
            for (uint32_t c = 0; c < pr->audio_outputs[0].channel_count; ++c) pr->audio_outputs[0].data32[c][i] = v;
        } else {
            const double g = s->mode == 2 ? 0.0 : s->mode == 1 ? -s->gain : s->gain;
            for (uint32_t c = 0; c < pr->audio_outputs[0].channel_count; ++c)
                pr->audio_outputs[0].data32[c][i] = static_cast<float>(pr->audio_inputs[0].data32[c][i] * g);
        }
    }
    for (; next < count; ++next) take(s, pr->in_events->get(pr->in_events, next));
    return CLAP_PROCESS_CONTINUE;
}

// ---- audio and note ports

uint32_t audioPortCount(const clap_plugin* p, bool input) { return input && self(p)->sine ? 0 : 1; }
bool audioPortGet(const clap_plugin*, uint32_t index, bool, clap_audio_port_info* info) {
    if (index != 0) return false;
    info->id = 0;
    std::snprintf(info->name, sizeof info->name, "Main");
    info->flags = CLAP_AUDIO_PORT_IS_MAIN;
    info->channel_count = 2;
    info->port_type = CLAP_PORT_STEREO;
    info->in_place_pair = CLAP_INVALID_ID;
    return true;
}
const clap_plugin_audio_ports kAudioPorts = {audioPortCount, audioPortGet};

uint32_t notePortCount(const clap_plugin* p, bool input) { return input && self(p)->sine ? 1 : 0; }
bool notePortGet(const clap_plugin*, uint32_t index, bool, clap_note_port_info* info) {
    if (index != 0) return false;
    info->id = 0;
    info->supported_dialects = CLAP_NOTE_DIALECT_CLAP;
    info->preferred_dialect = CLAP_NOTE_DIALECT_CLAP;
    std::snprintf(info->name, sizeof info->name, "Notes");
    return true;
}
const clap_plugin_note_ports kNotePorts = {notePortCount, notePortGet};

// ---- parameters

uint32_t paramCount(const clap_plugin* p) { return self(p)->sine ? 1 : 2; }
bool paramInfo(const clap_plugin* p, uint32_t index, clap_param_info* info) {
    std::memset(info, 0, sizeof *info);
    if (self(p)->sine) {
        if (index != 0) return false;
        info->id = 1;
        info->flags = CLAP_PARAM_IS_AUTOMATABLE;
        std::snprintf(info->name, sizeof info->name, "Level");
        info->min_value = 0;
        info->max_value = 1;
        info->default_value = 0.5;
        return true;
    }
    if (index == 0) {
        info->id = 10;
        info->flags = CLAP_PARAM_IS_AUTOMATABLE;
        std::snprintf(info->name, sizeof info->name, "Gain");
        info->min_value = 0;
        info->max_value = 2;
        info->default_value = 1;
        return true;
    }
    if (index == 1) {
        info->id = 20;
        info->flags = CLAP_PARAM_IS_AUTOMATABLE | CLAP_PARAM_IS_STEPPED;
        std::snprintf(info->name, sizeof info->name, "Mode");
        info->min_value = 0;
        info->max_value = 2;
        info->default_value = 0;
        return true;
    }
    return false;
}
bool paramValue(const clap_plugin* p, clap_id id, double* value) {
    Plugin* s = self(p);
    if (s->sine && id == 1) return *value = s->level, true;
    if (!s->sine && id == 10) return *value = s->gain, true;
    if (!s->sine && id == 20) return *value = s->mode, true;
    return false;
}
bool paramText(const clap_plugin*, clap_id id, double value, char* out, uint32_t size) {
    if (id == 20) {
        const int v = static_cast<int>(std::lround(value));
        if (v < 0 || v > 2) return false;
        std::snprintf(out, size, "%s", kModes[v]);
    } else {
        std::snprintf(out, size, "%.2f", value);
    }
    return true;
}
bool paramFromText(const clap_plugin*, clap_id, const char*, double*) { return false; }
void paramFlush(const clap_plugin* p, const clap_input_events* in, const clap_output_events*) {
    for (uint32_t i = 0, n = in->size(in); i < n; ++i) take(self(p), in->get(in, i));
}
const clap_plugin_params kParams = {paramCount, paramInfo, paramValue, paramText, paramFromText, paramFlush};

// ---- state: the gain plugin saves gain and mode as text

bool stateSave(const clap_plugin* p, const clap_ostream* stream) {
    char text[64];
    const int n = std::snprintf(text, sizeof text, "gain=%.6f mode=%d", self(p)->gain, self(p)->mode);
    return stream->write(stream, text, static_cast<uint64_t>(n)) == n;
}
bool stateLoad(const clap_plugin* p, const clap_istream* stream) {
    char text[64] = {};
    size_t got = 0;
    for (;;) {
        const int64_t n = stream->read(stream, text + got, sizeof text - 1 - got);
        if (n <= 0) break;
        got += static_cast<size_t>(n);
    }
    double gain = 1;
    int mode = 0;
    if (std::sscanf(text, "gain=%lf mode=%d", &gain, &mode) != 2) return false;
    self(p)->gain = gain;
    self(p)->mode = mode;
    return true;
}
const clap_plugin_state kState = {stateSave, stateLoad};

uint32_t latencyGet(const clap_plugin*) { return 32; }
const clap_plugin_latency kLatency = {latencyGet};

const void* extension(const clap_plugin* p, const char* id) {
    if (!std::strcmp(id, CLAP_EXT_AUDIO_PORTS)) return &kAudioPorts;
    if (!std::strcmp(id, CLAP_EXT_NOTE_PORTS)) return &kNotePorts;
    if (!std::strcmp(id, CLAP_EXT_PARAMS)) return &kParams;
    if (!self(p)->sine && !std::strcmp(id, CLAP_EXT_STATE)) return &kState;
    if (!self(p)->sine && !std::strcmp(id, CLAP_EXT_LATENCY)) return &kLatency;
    return nullptr;
}

const clap_plugin* create(const clap_plugin_factory*, const clap_host*, const char* id) {
    const bool sine = !std::strcmp(id, kSine.id);
    if (!sine && std::strcmp(id, kGain.id)) return nullptr;
    auto* s = new Plugin;
    s->sine = sine;
    s->plugin.desc = sine ? &kSine : &kGain;
    s->plugin.plugin_data = s;
    s->plugin.init = [](const clap_plugin*) { return true; };
    s->plugin.destroy = [](const clap_plugin* p) { delete self(p); };
    s->plugin.activate = [](const clap_plugin* p, double rate, uint32_t, uint32_t) {
        self(p)->rate = rate;
        return rate >= 8000.0;
    };
    s->plugin.deactivate = [](const clap_plugin*) {};
    s->plugin.start_processing = [](const clap_plugin*) { return true; };
    s->plugin.stop_processing = [](const clap_plugin*) {};
    s->plugin.reset = [](const clap_plugin* p) { self(p)->note = -1; };
    s->plugin.process = process;
    s->plugin.get_extension = extension;
    s->plugin.on_main_thread = [](const clap_plugin*) {};
    return &s->plugin;
}

const clap_plugin_factory kFactory = {
    [](const clap_plugin_factory*) -> uint32_t { return 2; },
    [](const clap_plugin_factory*, uint32_t i) -> const clap_plugin_descriptor* { return i == 0 ? &kGain : i == 1 ? &kSine : nullptr; },
    create,
};

}  // namespace

extern "C" CLAP_EXPORT const clap_plugin_entry clap_entry = {
    CLAP_VERSION,
    [](const char*) { return true; },
    [] {},
    [](const char* id) -> const void* { return std::strcmp(id, CLAP_PLUGIN_FACTORY_ID) ? nullptr : &kFactory; },
};
