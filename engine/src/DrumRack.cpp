// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The drum rack: pads that play synthesized drums or samples, its kit
// format, and the built-in kits.

#include "signalbox/DrumRack.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

#include "signalbox/Sampler.h"

namespace signalbox {

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

constexpr double kPi = 3.141592653589793;

float dbToGain(float db) { return db <= -59.9f ? 0.0f : std::pow(10.0f, db / 20.0f); }

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool isWav(const fs::path& p) { return lower(p.extension().string()) == ".wav"; }

int characterIndex(const std::string& c) {
    const auto& all = drumCharacters();
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i] == c) return static_cast<int>(i);
    return 0;
}

inline float readAt(const std::vector<float>& x, double pos) {
    const auto n = static_cast<int64_t>(x.size());
    const double fl = std::floor(pos);
    const auto i = static_cast<int64_t>(fl);
    const auto f = static_cast<float>(pos - fl);
    auto at = [&](int64_t k) { return k < 0 || k >= n ? 0.0f : x[static_cast<size_t>(k)]; };
    const float xm1 = at(i - 1), x0 = at(i), x1 = at(i + 1), x2 = at(i + 2);
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * f + c2) * f + c1) * f + x0;
}

// A state-variable filter for a sample pad's tone (low- or high-pass).
struct Svf {
    float g = 0, k = 1.414f, ic1 = 0, ic2 = 0;
    void set(float hz, double sr) {
        hz = std::clamp(hz, 20.0f, static_cast<float>(sr * 0.45));
        g = static_cast<float>(std::tan(kPi * hz / sr));
    }
    float run(float x, bool high) {
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return high ? x - k * v1 - v2 : v2;
    }
};

const char* kParamNames[] = {"tune", "decay", "tone", "snap", "noise", "drive", "pan", "level", "velocity", "start"};

// A pad set up for a synth voice with the numbers that suit it.
DrumPad synthPad(const std::string& model, const std::string& character) {
    DrumPad p;
    const DrumModelInfo* m = drumModel(model);
    if (!m) m = &drumModels().front();
    p.source = "synth";
    p.model = m->id;
    p.character = character;
    p.note = m->note;
    p.snap = 0.4f;
    p.noise = 0.25f;
    switch (m->model) {
        case DrumModel::Kick: p.noise = 0.05f; p.tone = 0.4f; break;
        case DrumModel::Snare: p.noise = 0.6f; break;
        case DrumModel::ClosedHat:
        case DrumModel::PedalHat:
        case DrumModel::OpenHat:
            p.choke = 1;
            p.noise = 0.2f;
            p.level = -3.0f;
            break;
        case DrumModel::Crash:
        case DrumModel::Ride: p.level = -6.0f; break;
        case DrumModel::Shaker:
        case DrumModel::Tambourine: p.level = -4.0f; break;
        case DrumModel::Cowbell:
        case DrumModel::Clave: p.level = -5.0f; break;
        default: break;
    }
    return p;
}

// The layout of the built-in synth kits, pad 1 (bottom-left) first, so the
// grid reads kick-snare along the bottom and cymbals at the top.
const char* kLayout[16] = {"kick",    "rim",      "snare",    "clap",  "closed-hat", "pedal-hat", "open-hat", "cowbell",
                           "low-tom", "mid-tom",  "high-tom", "crash", "shaker",     "clave",     "conga",    "ride"};

DrumKit synthKit(const std::string& name, const std::string& character) {
    DrumKit k;
    k.name = name;
    k.banks = 1;
    for (const char* m : kLayout) k.pads.push_back(synthPad(m, character));
    return k;
}

DrumPad* padOf(DrumKit& k, const std::string& model) {
    for (auto& p : k.pads)
        if (p.model == model && p.source == "synth") return &p;
    return nullptr;
}

}  // namespace

// ------------------------------------------------------------------ DrumPad

std::string DrumPad::displayName() const {
    if (!name.empty()) return name;
    if (source == "synth")
        if (const DrumModelInfo* m = drumModel(model)) return m->name;
    if (source == "sample" && !path.empty()) return fs::path(path).stem().string();
    return "";
}

std::string DrumPad::displayColour() const {
    if (!colour.empty()) return colour;
    if (source == "synth")
        if (const DrumModelInfo* m = drumModel(model)) return m->colour;
    if (source == "sample") return "#64748b";
    return "#334155";
}

// ------------------------------------------------------------------ DrumKit

const std::vector<std::string>& DrumKit::padParams() {
    static const std::vector<std::string> p(std::begin(kParamNames), std::end(kParamNames));
    return p;
}

float DrumKit::padValue(const DrumPad& p, const std::string& n) {
    if (n == "tune") return p.tune;
    if (n == "decay") return p.decay;
    if (n == "tone") return p.tone;
    if (n == "snap") return p.snap;
    if (n == "noise") return p.noise;
    if (n == "drive") return p.drive;
    if (n == "pan") return p.pan;
    if (n == "level") return p.level;
    if (n == "velocity") return p.velocity;
    if (n == "start") return p.start;
    return 0.0f;
}

bool DrumKit::setPadValue(DrumPad& p, const std::string& n, float v) {
    if (!std::isfinite(v)) return false;
    if (n == "tune") p.tune = std::clamp(v, -24.0f, 24.0f);
    else if (n == "decay") p.decay = std::clamp(v, 0.0f, 1.0f);
    else if (n == "tone") p.tone = std::clamp(v, 0.0f, 1.0f);
    else if (n == "snap") p.snap = std::clamp(v, 0.0f, 1.0f);
    else if (n == "noise") p.noise = std::clamp(v, 0.0f, 1.0f);
    else if (n == "drive") p.drive = std::clamp(v, 0.0f, 1.0f);
    else if (n == "pan") p.pan = std::clamp(v, -1.0f, 1.0f);
    else if (n == "level") p.level = std::clamp(v, -60.0f, 6.0f);
    else if (n == "velocity") p.velocity = std::clamp(v, 0.0f, 1.0f);
    else if (n == "start") p.start = std::clamp(v, 0.0f, 0.95f);
    else return false;
    return true;
}

DrumPad DrumKit::voicePad(const std::string& model, const std::string& character) { return synthPad(model, character); }

DrumPad DrumKit::samplePad(const std::string& path) {
    DrumPad p;
    p.source = "sample";
    p.path = path;
    p.decay = 1.0f;
    p.noise = 0.0f;
    p.snap = 0.5f;
    p.tone = 0.5f;
    return p;
}

DrumKit DrumKit::empty(int banks) {
    DrumKit k;
    k.name = "Drum Rack";
    k.banks = std::clamp(banks, 1, kMaxBanks);
    k.fit();
    return k;
}

void DrumKit::fit() {
    banks = std::clamp(banks, 1, kMaxBanks);
    const size_t want = static_cast<size_t>(banks * kPadsPerBank);
    if (pads.size() > want) pads.resize(want);
    std::array<bool, 128> used{};
    for (const auto& p : pads)
        if (p.note >= 0 && p.note < 128) used[static_cast<size_t>(p.note)] = true;
    int next = 36;
    while (pads.size() < want) {
        while (next < 127 && used[static_cast<size_t>(next)]) ++next;
        DrumPad p;
        p.note = std::min(next, 127);
        used[static_cast<size_t>(p.note)] = true;
        pads.push_back(p);
    }
}

int DrumKit::padForNote(int note) const {
    for (size_t i = 0; i < pads.size(); ++i)
        if (pads[i].note == note) return static_cast<int>(i);
    return -1;
}

bool DrumKit::fromFolder(const std::string& folder, DrumKit& out, std::string& error) {
    std::error_code ec;
    std::vector<fs::path> files;
    for (const auto& e : fs::directory_iterator(folder, ec))
        if (e.is_regular_file(ec) && isWav(e.path()) && e.path().filename().string()[0] != '.') files.push_back(e.path());
    if (files.empty()) {
        error = "no WAV files in " + folder;
        return false;
    }
    std::sort(files.begin(), files.end(),
              [](const fs::path& a, const fs::path& b) { return lower(a.filename().string()) < lower(b.filename().string()); });
    if (files.size() > static_cast<size_t>(kMaxPads)) files.resize(static_cast<size_t>(kMaxPads));
    DrumKit k;
    k.name = fs::path(folder).filename().string();
    k.banks = static_cast<int>((files.size() + kPadsPerBank - 1) / kPadsPerBank);
    std::array<bool, 128> used{};
    std::vector<DrumPad> named, rest;
    for (const auto& f : files) {
        DrumPad p = samplePad(f.string());
        const int note = Sampler::noteFromName(f.stem().string());
        if (note >= 0 && !used[static_cast<size_t>(note)]) {
            p.note = note;
            used[static_cast<size_t>(note)] = true;
            named.push_back(p);
        } else {
            p.note = -1;
            rest.push_back(p);
        }
    }
    int next = 36;
    for (auto& p : rest) {
        while (next < 127 && used[static_cast<size_t>(next)]) ++next;
        p.note = next;
        used[static_cast<size_t>(next)] = true;
    }
    for (auto& p : named) k.pads.push_back(p);
    for (auto& p : rest) k.pads.push_back(p);
    std::stable_sort(k.pads.begin(), k.pads.end(), [](const DrumPad& a, const DrumPad& b) { return a.note < b.note; });
    k.fit();
    out = std::move(k);
    return true;
}

const std::vector<DrumKit::Preset>& DrumKit::presets() {
    static const std::vector<Preset> p = {
        {"boom", "Boom", "Deep analog drums with a long, booming kick: the sound of the classic early-80s analog drum machine."},
        {"punch", "Punch", "Harder analog drums with a clicky, punchy kick and bright snare: classic late-80s house and techno."},
        {"tiny", "Tiny", "A small, snappy analog box: short kick, thin hats, tight claps."},
        {"pixel", "Pixel", "Early digital drums: short, clean hits with an 8-bit edge, like the first sampling drum machines."},
        {"parlour", "Parlour", "A 1970s preset rhythm box: soft round kick, woody rim and clave, hissy hats, congas."},
        {"hybrid", "Hybrid", "A mix: punchy kick, analog snare and clap, digital hats, a zap."},
        {"pads", "Empty pads", "Sixteen empty pads to drop samples on."},
    };
    return p;
}

bool DrumKit::preset(const std::string& id, DrumKit& out) {
    if (id == "boom") {
        out = synthKit("Boom", "analog");
        if (auto* k = padOf(out, "kick")) k->decay = 0.65f, k->tone = 0.3f;
        if (auto* s = padOf(out, "snare")) s->tone = 0.45f;
        return true;
    }
    if (id == "punch") {
        out = synthKit("Punch", "punch");
        if (auto* k = padOf(out, "kick")) k->snap = 0.7f, k->drive = 0.25f, k->tone = 0.45f;
        if (auto* s = padOf(out, "snare")) s->tone = 0.65f, s->snap = 0.6f;
        if (auto* h = padOf(out, "open-hat")) h->decay = 0.45f;
        return true;
    }
    if (id == "tiny") {
        out = synthKit("Tiny", "tight");
        if (auto* k = padOf(out, "kick")) k->decay = 0.45f;
        return true;
    }
    if (id == "pixel") {
        out = synthKit("Pixel", "digital");
        if (auto* p = padOf(out, "shaker")) *p = synthPad("tambourine", "digital");
        return true;
    }
    if (id == "parlour") {
        out = synthKit("Parlour", "vintage");
        if (auto* k = padOf(out, "kick")) k->tone = 0.2f, k->snap = 0.2f;
        if (auto* s = padOf(out, "snare")) s->noise = 0.5f, s->tone = 0.35f;
        if (auto* c = padOf(out, "crash")) *c = synthPad("tambourine", "vintage");
        return true;
    }
    if (id == "hybrid") {
        out = synthKit("Hybrid", "analog");
        if (auto* k = padOf(out, "kick")) k->character = "punch", k->snap = 0.65f, k->drive = 0.15f;
        for (const char* h : {"closed-hat", "pedal-hat", "open-hat", "ride", "crash"})
            if (auto* p = padOf(out, h)) p->character = "digital";
        if (auto* c = padOf(out, "conga")) *c = synthPad("zap", "analog");
        return true;
    }
    if (id == "pads" || id == "empty") {
        out = empty(1);
        out.name = "Drum Rack";
        return true;
    }
    return false;
}

bool DrumKit::parse(const std::string& text, DrumKit& out, std::string& error) {
    json j = json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object()) {
        error = "a drum kit is a JSON object";
        return false;
    }
    if (j.contains("format") && j["format"] != "signalbox-drums") {
        error = "not a drum kit (format is not \"signalbox-drums\")";
        return false;
    }
    DrumKit k;
    k.name = j.value("name", std::string());
    k.banks = std::clamp(j.value("banks", 1), 1, kMaxBanks);
    k.volume = std::clamp(j.value("volume", 0.0f), -60.0f, 6.0f);
    if (j.contains("pads")) {
        if (!j["pads"].is_array()) {
            error = "pads must be a list";
            return false;
        }
        if (j["pads"].size() > static_cast<size_t>(kMaxPads)) {
            error = "a kit holds at most " + std::to_string(kMaxPads) + " pads";
            return false;
        }
        for (const auto& pj : j["pads"]) {
            if (!pj.is_object()) {
                error = "each pad is an object";
                return false;
            }
            DrumPad p;
            p.note = std::clamp(pj.value("note", 36), 0, 127);
            p.name = pj.value("name", std::string());
            p.colour = pj.value("colour", std::string());
            p.source = pj.value("source", std::string("empty"));
            if (p.source != "empty" && p.source != "synth" && p.source != "sample") {
                error = "a pad's source is empty, synth or sample, not " + p.source;
                return false;
            }
            p.model = pj.value("model", std::string("kick"));
            if (p.source == "synth" && !drumModel(p.model)) {
                error = "no drum voice called " + p.model;
                return false;
            }
            p.character = pj.value("character", std::string("analog"));
            if (characterIndex(p.character) == 0 && p.character != "analog") {
                error = "no character called " + p.character;
                return false;
            }
            p.path = pj.value("path", std::string());
            p.choke = std::clamp(pj.value("choke", 0), 0, 16);
            p.mode = pj.value("mode", std::string("oneshot"));
            if (p.mode != "oneshot" && p.mode != "gate") p.mode = "oneshot";
            p.mute = pj.value("mute", false);
            for (const auto& n : padParams())
                if (pj.contains(n) && pj[n].is_number()) setPadValue(p, n, pj[n].get<float>());
            k.pads.push_back(p);
        }
    }
    if (k.pads.size() > static_cast<size_t>(k.banks * kPadsPerBank))
        k.banks = static_cast<int>((k.pads.size() + kPadsPerBank - 1) / kPadsPerBank);
    k.fit();
    out = std::move(k);
    return true;
}

std::string DrumKit::toJson() const {
    json pads = json::array();
    for (const auto& p : this->pads) {
        json pj = {{"note", p.note}, {"source", p.source}};
        if (!p.name.empty()) pj["name"] = p.name;
        if (!p.colour.empty()) pj["colour"] = p.colour;
        if (p.source == "synth") {
            pj["model"] = p.model;
            pj["character"] = p.character;
        }
        if (p.source == "sample") pj["path"] = p.path;
        if (p.choke) pj["choke"] = p.choke;
        if (p.mode != "oneshot") pj["mode"] = p.mode;
        if (p.mute) pj["mute"] = true;
        for (const auto& n : padParams()) pj[n] = std::round(padValue(p, n) * 10000.0f) / 10000.0f;
        pads.push_back(pj);
    }
    json j = {{"format", "signalbox-drums"}, {"name", name}, {"banks", banks}, {"volume", volume}, {"pads", pads}};
    return j.dump();
}

// ------------------------------------------------------------------ DrumRack

struct DrumRack::Live {
    DrumKit kit;
    std::vector<std::shared_ptr<const AudioData>> audio;  // per pad, null if none
    std::vector<DrumSound> sounds;                        // per pad
    std::array<int16_t, 128> padByNote{};
    int numPads = 0;
};

struct DrumRack::Voice {
    bool on = false;
    int pad = -1;
    const Live* live = nullptr;
    bool sample = false;
    uint32_t age = 0;
    DrumSynthVoice synth;
    // samples
    const AudioData* audio = nullptr;
    double pos = 0.0, inc = 1.0;
    float env = 1.0f, envMul = 1.0f;
    float trans = 0.0f, transMul = 0.0f, snap = 0.0f;
    float attack = 1.0f, attackStep = 1.0f;
    float noiseEnv = 0.0f, noiseMul = 0.0f;
    float drive = 0.0f;
    int toneMode = 0;  // 0 none, 1 low-pass, 2 high-pass
    Svf fl, fr;
    uint32_t rng = 1;
    // both
    float gl = 1.0f, gr = 1.0f;
    bool releasing = false;
    float fade = 1.0f, fadeStep = 0.0f;
};

DrumRack::DrumRack()
    : voices_(new Voice[kVoices]),
      values_(new std::array<std::atomic<float>, kParams>[DrumKit::kMaxPads]),
      hits_(new std::atomic<uint32_t>[DrumKit::kMaxPads]),
      playing_(new std::atomic<int>[DrumKit::kMaxPads]),
      peaks_(new std::atomic<float>[DrumKit::kMaxPads]) {
    for (int i = 0; i < DrumKit::kMaxPads; ++i) {
        for (auto& v : values_[i]) v.store(0.0f);
        hits_[i].store(0);
        playing_[i].store(0);
        peaks_[i].store(0.0f);
    }
    apply(DrumKit::empty(1));
}

DrumRack::~DrumRack() {
    delete pending_.exchange(nullptr);
    delete live_;
    for (auto* o : old_) delete o;
    freeRetired();
}

void DrumRack::freeRetired() {
    while (auto r = retired_.pop()) delete *r;
}

void DrumRack::apply(const DrumKit& in) {
    freeRetired();
    DrumKit kit = in;
    kit.fit();
    auto live = std::make_unique<Live>();
    live->padByNote.fill(-1);
    live->numPads = static_cast<int>(kit.pads.size());
    errors_.clear();
    std::map<std::string, std::shared_ptr<const AudioData>> cache;
    for (size_t i = 0; i < kit.pads.size(); ++i) {
        const DrumPad& p = kit.pads[i];
        std::shared_ptr<const AudioData> audio;
        if (p.source == "sample" && !p.path.empty()) {
            auto it = cache_.find(p.path);
            if (it != cache_.end()) {
                audio = it->second;
            } else {
                auto a = std::make_shared<AudioData>();
                std::string e;
                if (readWav(p.path, *a, e) && a->numFrames() > 0) audio = std::move(a);
                else errors_[static_cast<int>(i)] = e.empty() ? std::string("the file is empty") : e;
            }
            if (audio) cache[p.path] = audio;
        } else if (p.source == "sample") {
            errors_[static_cast<int>(i)] = "no sample on this pad";
        }
        live->audio.push_back(audio);
        DrumSound s;
        if (const DrumModelInfo* m = drumModel(p.model)) s.model = m->model;
        s.character = characterIndex(p.character);
        live->sounds.push_back(s);
        if (p.note >= 0 && p.note < 128 && live->padByNote[static_cast<size_t>(p.note)] < 0)
            live->padByNote[static_cast<size_t>(p.note)] = static_cast<int16_t>(i);
    }
    cache_ = std::move(cache);
    live->kit = kit;

    // Parameter values start where the kit says.
    volume_.store(dbToGain(kit.volume));
    const auto& names = DrumKit::padParams();
    for (size_t i = 0; i < kit.pads.size(); ++i)
        for (int k = 0; k < kParams; ++k)
            values_[i][static_cast<size_t>(k)].store(DrumKit::padValue(kit.pads[i], names[static_cast<size_t>(k)]),
                                                     std::memory_order_relaxed);
    std::vector<ParameterInfo> infos;
    infos.push_back({"volume", "Volume (dB)", -60.0f, 6.0f, kit.volume, {}});
    for (size_t i = 0; i < kit.pads.size(); ++i) {
        const std::string id = "p" + std::to_string(i + 1);
        const std::string nm = kit.pads[i].displayName().empty() ? "Pad " + std::to_string(i + 1)
                                                                  : std::to_string(i + 1) + " " + kit.pads[i].displayName();
        const DrumPad& p = kit.pads[i];
        infos.push_back({id + ".tune", nm + " tune", -24.0f, 24.0f, p.tune, {}});
        infos.push_back({id + ".decay", nm + " decay", 0.0f, 1.0f, p.decay, {}});
        infos.push_back({id + ".tone", nm + " tone", 0.0f, 1.0f, p.tone, {}});
        infos.push_back({id + ".snap", nm + " snap", 0.0f, 1.0f, p.snap, {}});
        infos.push_back({id + ".noise", nm + " noise", 0.0f, 1.0f, p.noise, {}});
        infos.push_back({id + ".drive", nm + " drive", 0.0f, 1.0f, p.drive, {}});
        infos.push_back({id + ".pan", nm + " pan", -1.0f, 1.0f, p.pan, {}});
        infos.push_back({id + ".level", nm + " level (dB)", -60.0f, 6.0f, p.level, {}});
        infos.push_back({id + ".velocity", nm + " velocity", 0.0f, 1.0f, p.velocity, {}});
        infos.push_back({id + ".start", nm + " start", 0.0f, 0.95f, p.start, {}});
    }
    infos_ = std::move(infos);
    numPads_ = live->numPads;
    kit_ = std::move(kit);
    // Not yet taken by the audio thread: it was never seen there, so it is ours to free.
    delete pending_.exchange(live.release(), std::memory_order_acq_rel);
}

std::vector<ParameterInfo> DrumRack::parameters() const { return infos_; }

void DrumRack::setParameter(int index, float value) {
    if (index == 0) {
        volume_.store(dbToGain(std::clamp(value, -60.0f, 6.0f)), std::memory_order_relaxed);
        return;
    }
    const int i = index - 1;
    if (i < 0) return;
    const int pad = i / kParams;
    const int k = i % kParams;
    if (pad >= DrumKit::kMaxPads) return;
    values_[pad][static_cast<size_t>(k)].store(value, std::memory_order_relaxed);
}

void DrumRack::hit(int pad, float velocity) {
    if (pad < 0 || pad >= DrumKit::kMaxPads) return;
    commands_.push({pad, std::clamp(velocity, 0.01f, 1.0f)});
}

void DrumRack::release(int pad) {
    if (pad < 0 || pad >= DrumKit::kMaxPads) return;
    commands_.push({pad, 0.0f});
}

DrumRack::PadActivity DrumRack::activity(int pad) {
    PadActivity a;
    if (pad < 0 || pad >= DrumKit::kMaxPads) return a;
    a.hits = hits_[pad].load(std::memory_order_relaxed);
    a.playing = playing_[pad].load(std::memory_order_relaxed);
    a.peak = peaks_[pad].exchange(0.0f, std::memory_order_relaxed);
    return a;
}

void DrumRack::prepare(double sampleRate, int) {
    sampleRate_ = sampleRate;
    reset();
}

void DrumRack::reset() {
    for (int i = 0; i < kVoices; ++i) voices_[i].on = false;
}

void DrumRack::adopt() {
    if (Live* next = pending_.exchange(nullptr, std::memory_order_acq_rel)) {
        if (live_) {
            bool kept = false;
            for (auto& o : old_)
                if (!o) {
                    o = live_;
                    kept = true;
                    break;
                }
            if (!kept) {
                // Too many changes while sounds ring: the oldest kit's sounds stop.
                for (int v = 0; v < kVoices; ++v)
                    if (voices_[v].live == old_[0]) voices_[v].on = false;
                retired_.push(old_[0]);
                for (size_t i = 0; i + 1 < old_.size(); ++i) old_[i] = old_[i + 1];
                old_.back() = live_;
            }
        }
        live_ = next;
    }
    for (auto& o : old_) {
        if (!o) continue;
        bool used = false;
        for (int v = 0; v < kVoices && !used; ++v) used = voices_[v].on && voices_[v].live == o;
        if (!used && retired_.push(o)) o = nullptr;
    }
}

void DrumRack::startPad(int pad, float velocity) {
    if (!live_ || pad < 0 || pad >= live_->numPads) return;
    const DrumPad& p = live_->kit.pads[static_cast<size_t>(pad)];
    if (p.mute || p.source == "empty") return;
    const AudioData* audio = live_->audio[static_cast<size_t>(pad)].get();
    if (p.source == "sample" && !audio) return;
    const auto& v = values_[pad];
    auto val = [&](int k) { return v[static_cast<size_t>(k)].load(std::memory_order_relaxed); };
    const float tune = std::clamp(val(0), -24.0f, 24.0f), decay = std::clamp(val(1), 0.0f, 1.0f),
                tone = std::clamp(val(2), 0.0f, 1.0f), snap = std::clamp(val(3), 0.0f, 1.0f),
                noise = std::clamp(val(4), 0.0f, 1.0f), drive = std::clamp(val(5), 0.0f, 1.0f),
                pan = std::clamp(val(6), -1.0f, 1.0f), level = std::clamp(val(7), -60.0f, 6.0f),
                vsens = std::clamp(val(8), 0.0f, 1.0f), start = std::clamp(val(9), 0.0f, 0.95f);

    // Choke: this pad and its group stop what they are playing.
    for (int i = 0; i < kVoices; ++i) {
        Voice& o = voices_[i];
        if (!o.on || o.releasing) continue;
        bool cut = o.pad == pad;
        if (!cut && p.choke > 0 && o.live && o.pad >= 0 && o.pad < o.live->numPads)
            cut = o.live->kit.pads[static_cast<size_t>(o.pad)].choke == p.choke;
        if (cut) {
            o.releasing = true;
            o.fadeStep = static_cast<float>(1.0 / (0.004 * sampleRate_));
        }
    }
    // A free voice, or the oldest.
    Voice* slot = &voices_[0];
    for (int i = 0; i < kVoices; ++i) {
        if (!voices_[i].on) {
            slot = &voices_[i];
            break;
        }
        if (voices_[i].age < slot->age) slot = &voices_[i];
    }
    Voice& n = *slot;
    n = Voice{};
    n.on = true;
    n.pad = pad;
    n.live = live_;
    n.age = ++ageCounter_;
    seed_ = seed_ * 1664525u + 1013904223u;
    n.rng = seed_ | 1u;
    const float curve = std::pow(std::clamp(velocity, 0.0f, 1.0f), 1.4f);
    const float g = dbToGain(level) * (1.0f - vsens + vsens * curve);
    const float angle = static_cast<float>((pan + 1.0) * 0.25 * kPi);
    n.gl = g * std::cos(angle) * 1.41421356f;
    n.gr = g * std::sin(angle) * 1.41421356f;
    if (p.source == "synth") {
        DrumSound s = live_->sounds[static_cast<size_t>(pad)];
        s.tune = tune;
        s.decay = decay;
        s.tone = tone;
        s.snap = snap;
        s.noise = noise;
        s.drive = drive;
        n.synth.start(s, velocity, sampleRate_, n.rng);
    } else {
        n.sample = true;
        n.audio = audio;
        n.inc = std::pow(2.0, tune / 12.0) * audio->sampleRate / sampleRate_;
        n.pos = static_cast<double>(start) * static_cast<double>(audio->numFrames());
        n.envMul = decay >= 0.99f ? 1.0f : static_cast<float>(std::exp(-1.0 / (0.02 * std::pow(250.0, decay) * sampleRate_)));
        // Snap: above the middle a louder transient, below it a softer attack.
        if (snap > 0.5f) {
            n.snap = (snap - 0.5f) * 6.0f;
            n.trans = 1.0f;
            n.transMul = static_cast<float>(std::exp(-1.0 / (0.012 * sampleRate_)));
        } else if (snap < 0.5f) {
            n.attack = 0.0f;
            n.attackStep = static_cast<float>(1.0 / std::max(1.0, (0.5 - snap) * 0.06 * sampleRate_));
        }
        n.noiseEnv = noise * 0.4f;
        n.noiseMul = static_cast<float>(std::exp(-1.0 / (0.03 * sampleRate_)));
        n.drive = drive;
        if (tone < 0.48f) {
            n.toneMode = 1;
            const float hz = 20000.0f * std::pow(0.01f, (0.5f - tone) * 2.0f);
            n.fl.set(hz, sampleRate_);
            n.fr.set(hz, sampleRate_);
        } else if (tone > 0.52f) {
            n.toneMode = 2;
            const float hz = 20.0f * std::pow(250.0f, (tone - 0.5f) * 2.0f);
            n.fl.set(hz, sampleRate_);
            n.fr.set(hz, sampleRate_);
        }
    }
    hits_[pad].fetch_add(1, std::memory_order_relaxed);
}

void DrumRack::stopPad(int pad) {
    if (!live_ || pad < 0 || pad >= live_->numPads) return;
    if (live_->kit.pads[static_cast<size_t>(pad)].mode != "gate") return;
    for (int i = 0; i < kVoices; ++i) {
        Voice& v = voices_[i];
        if (v.on && v.pad == pad && !v.releasing) {
            v.releasing = true;
            v.fadeStep = static_cast<float>(1.0 / (0.03 * sampleRate_));
        }
    }
}

void DrumRack::render(float* const* audio, int numChannels, int from, int to) {
    if (from >= to) return;
    const float vol = volume_.load(std::memory_order_relaxed);
    for (int vi = 0; vi < kVoices; ++vi) {
        Voice& v = voices_[vi];
        if (!v.on) continue;
        float peak = 0.0f;
        for (int i = from; i < to; ++i) {
            float l = 0.0f, r = 0.0f;
            if (!v.sample) {
                const float x = v.synth.next();
                if (!v.synth.active()) {
                    v.on = false;
                    break;
                }
                l = x * v.gl;
                r = x * v.gr;
            } else {
                const AudioData& a = *v.audio;
                if (v.pos >= static_cast<double>(a.numFrames())) {
                    v.on = false;
                    break;
                }
                float xl = readAt(a.channels[0], v.pos);
                float xr = a.channels.size() > 1 ? readAt(a.channels[1], v.pos) : xl;
                v.pos += v.inc;
                if (v.toneMode) {
                    xl = v.fl.run(xl, v.toneMode == 2);
                    xr = v.fr.run(xr, v.toneMode == 2);
                }
                float g = v.env * v.attack * (1.0f + v.snap * v.trans);
                v.env *= v.envMul;
                v.trans *= v.transMul;
                if (v.attack < 1.0f) v.attack = std::min(1.0f, v.attack + v.attackStep);
                if (v.noiseEnv > 0.0001f) {
                    v.rng ^= v.rng << 13;
                    v.rng ^= v.rng >> 17;
                    v.rng ^= v.rng << 5;
                    const float n = static_cast<float>(static_cast<int32_t>(v.rng)) * (1.0f / 2147483648.0f) * v.noiseEnv;
                    v.noiseEnv *= v.noiseMul;
                    xl += n;
                    xr += n;
                }
                xl *= g;
                xr *= g;
                if (v.drive > 0.001f) {
                    const float d = 1.0f + v.drive * 9.0f;
                    const float norm = 1.0f / std::tanh(d);
                    xl = std::tanh(xl * d) * norm;
                    xr = std::tanh(xr * d) * norm;
                }
                if (v.env < 0.0002f) {
                    v.on = false;
                    break;
                }
                l = xl * v.gl;
                r = xr * v.gr;
            }
            if (v.releasing) {
                v.fade -= v.fadeStep;
                if (v.fade <= 0.0f) {
                    v.on = false;
                    break;
                }
                l *= v.fade;
                r *= v.fade;
            }
            l *= vol;
            r *= vol;
            if (numChannels > 1) {
                audio[0][i] += l;
                audio[1][i] += r;
            } else if (numChannels == 1) {
                audio[0][i] += 0.5f * (l + r);
            }
            peak = std::max(peak, std::max(std::fabs(l), std::fabs(r)));
        }
        if (v.pad >= 0 && v.pad < DrumKit::kMaxPads && peak > peaks_[v.pad].load(std::memory_order_relaxed))
            peaks_[v.pad].store(peak, std::memory_order_relaxed);
    }
}

void DrumRack::process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                       const TimeInfo&) {
    adopt();
    while (auto c = commands_.pop()) {
        if (c->velocity > 0.0f) startPad(c->pad, c->velocity);
        else stopPad(c->pad);
    }
    int cursor = 0;
    for (const auto& e : midi) {
        const int at = std::clamp(e.offset, 0, numFrames);
        render(audio, numChannels, cursor, at);
        cursor = at;
        if (!live_) continue;
        if (e.isNoteOn()) {
            const int pad = live_->padByNote[e.data1 & 0x7F];
            if (pad >= 0) startPad(pad, static_cast<float>(e.data2) / 127.0f);
        } else if (e.isNoteOff()) {
            const int pad = live_->padByNote[e.data1 & 0x7F];
            if (pad >= 0) stopPad(pad);
        } else if ((e.status & 0xF0) == 0xB0 && (e.data1 == 120 || e.data1 == 123)) {
            for (int i = 0; i < kVoices; ++i)
                if (voices_[i].on) {
                    voices_[i].releasing = true;
                    voices_[i].fadeStep = static_cast<float>(1.0 / (0.01 * sampleRate_));
                }
        }
    }
    render(audio, numChannels, cursor, numFrames);
    // How many sounds each pad has ringing, for lights.
    std::array<int, DrumKit::kMaxPads> count{};
    for (int i = 0; i < kVoices; ++i)
        if (voices_[i].on && voices_[i].pad >= 0 && voices_[i].pad < DrumKit::kMaxPads) ++count[static_cast<size_t>(voices_[i].pad)];
    const int n = live_ ? live_->numPads : 0;
    for (int p = 0; p < n; ++p) playing_[p].store(count[static_cast<size_t>(p)], std::memory_order_relaxed);
}

}  // namespace signalbox
