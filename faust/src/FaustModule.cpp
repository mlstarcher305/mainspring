// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/FaustModule.h"

#include <bitset>
#include <array>
#include "signalbox/ChannelBends.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <mutex>
#include <vector>

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

#include "faust/dsp/interpreter-dsp.h"
#include "faust/dsp/poly-dsp.h"
#include "faust/gui/MapUI.h"
#include "faust/gui/MidiUI.h"
#include "faust/gui/Soundfile.h"

#include "signalbox/Wav.h"

// Faust's GUI base class keeps a global list of live GUIs; the program that
// uses it must define it once. Only touched under faustMutex() here.
std::list<GUI*> GUI::fGuiList;
ztimedmap GUI::gTimedZoneMap;

namespace signalbox {

namespace {

namespace fs = std::filesystem;

// [signalbox:bpm] and friends; [mainspring:...] is the name from before the rename.
bool isClockKey(const char* key) {
    return std::strcmp(key, "signalbox") == 0 || std::strcmp(key, "mainspring") == 0;
}

// libfaust's compiler and factory cache are not thread safe.
std::mutex& faustMutex() {
    static std::mutex m;
    return m;
}

std::string& librariesPath() {
    static std::string p = SIGNALBOX_FAUST_LIBRARIES_DIR;
    return p;
}

fs::path executableDir() {
    std::error_code ec;
#if defined(__APPLE__)
    char buf[4096];
    uint32_t size = sizeof(buf);
    if (_NSGetExecutablePath(buf, &size) == 0) return fs::weakly_canonical(buf, ec).parent_path();
#elif defined(__linux__)
    if (auto p = fs::read_symlink("/proc/self/exe", ec); !ec) return p.parent_path();
#endif
    return {};
}

// Where samples are looked for when the .dsp file's own folder does not have
// them: the modules/samples folder that ships next to the app (in the Mac
// download, beside Signalbox.app), then the source tree's copy.
std::vector<std::string> defaultSoundfilePaths() {
    std::vector<std::string> dirs;
    const fs::path exe = executableDir();
    if (!exe.empty()) {
        // Signalbox.app/Contents/MacOS -> the folder holding Signalbox.app
        dirs.push_back((exe / "../../../modules/samples").lexically_normal().string());
        dirs.push_back((exe / "modules/samples").lexically_normal().string());
    }
    dirs.push_back(SIGNALBOX_FAUST_SOUNDS_DIR);
    return dirs;
}

std::vector<std::string>& soundfilePaths() {
    static std::vector<std::string> p = defaultSoundfilePaths();
    return p;
}

// What a [signalbox:...] parameter is fed from.
enum class TimeSource { bpm, playing, beat, barBeat, key, chord, a4 };

// A voice's control fed from its note's channel: [signalbox:pressure]
// (channel pressure, 0 to 1) or [signalbox:timbre] (controller 74, 0 to 1,
// 0.5 at rest).
struct ExpressionBinding {
    FAUSTFLOAT* zone;
    int voice;
    bool timbre;
};

struct TimeBinding {
    FAUSTFLOAT* zone;
    TimeSource source;
};

// Walks a DSP's controls once, after compiling: finds the parameters fed from
// the track's clock and loads the sample files named in soundfile().
class BindingUI final : public SoundUIInterface {
public:
    // Which voice is being scanned, or -1 for anything that is not a voice.
    int voice = -1;
    std::vector<ExpressionBinding>* expression = nullptr;

    BindingUI(std::vector<TimeBinding>& bindings, std::vector<std::unique_ptr<Soundfile>>& sounds,
              std::map<std::string, Soundfile*>& loaded, std::vector<std::string>& warnings,
              std::vector<std::string> searchDirs)
        : bindings_(bindings), sounds_(sounds), loaded_(loaded), warnings_(warnings), dirs_(std::move(searchDirs)) {}

    void declare(FAUSTFLOAT* zone, const char* key, const char* value) override {
        if (!zone || !isClockKey(key)) return;
        const std::string v = value;
        if (v == "bpm") bindings_.push_back({zone, TimeSource::bpm});
        else if (v == "playing") bindings_.push_back({zone, TimeSource::playing});
        else if (v == "beat") bindings_.push_back({zone, TimeSource::beat});
        else if (v == "barbeat") bindings_.push_back({zone, TimeSource::barBeat});
        else if (v == "key") bindings_.push_back({zone, TimeSource::key});
        else if (v == "chord") bindings_.push_back({zone, TimeSource::chord});
        else if (v == "a4") bindings_.push_back({zone, TimeSource::a4});
        else if (v == "pressure" || v == "timbre") {
            if (voice >= 0 && expression) expression->push_back({zone, voice, v == "timbre"});
            else warnings_.push_back("[signalbox:" + v + "] only does something in an instrument's voice");
        }
        else warnings_.push_back("unknown [signalbox:" + v + "] tag ignored");
    }

    void addSoundfile(const char* label, const char* url, Soundfile** zone) override {
        *zone = load(label, url ? url : "");
    }

private:
    Soundfile* load(const std::string& label, const std::string& url) {
        if (auto it = loaded_.find(url); it != loaded_.end()) return it->second;
        // url looks like {'a.wav';'b.wav'}: each file becomes one part.
        std::vector<std::string> names;
        for (size_t i = 0; (i = url.find('\'', i)) != std::string::npos;) {
            const size_t end = url.find('\'', i + 1);
            if (end == std::string::npos) break;
            names.push_back(url.substr(i + 1, end - i - 1));
            i = end + 1;
        }
        if (names.empty()) warnings_.push_back("soundfile \"" + label + "\" names no file; it plays silence");
        std::vector<AudioData> audio(names.size());
        std::vector<SoundfilePart> parts(names.size());
        for (size_t p = 0; p < names.size(); ++p) {
            const std::string path = resolve(names[p]);
            std::string err;
            if (path.empty()) {
                warnings_.push_back("sample \"" + names[p] + "\" not found; it plays silence");
            } else if (!readWav(path, audio[p], err)) {
                warnings_.push_back("could not read sample " + path + ": " + err);
                audio[p] = {};
            }
            parts[p].fLength = static_cast<int>(audio[p].numFrames());
            parts[p].fSampleRate = static_cast<int>(audio[p].sampleRate);
            for (const auto& ch : audio[p].channels) parts[p].fChannels.push_back(ch.data());
            // A mono file plays on both sides of a stereo soundfile().
            if (parts[p].fChannels.size() == 1) parts[p].fChannels.push_back(parts[p].fChannels[0]);
        }
        sounds_.emplace_back(createSoundfileFromParts(parts));
        return loaded_[url] = sounds_.back().get();
    }

    std::string resolve(const std::string& name) const {
        const fs::path p(name);
        std::error_code ec;
        if (p.is_absolute()) return fs::is_regular_file(p, ec) ? name : std::string();
        for (const auto& dir : dirs_) {
            const fs::path candidate = fs::path(dir) / p;
            if (fs::is_regular_file(candidate, ec)) return candidate.string();
        }
        return {};
    }

    std::vector<TimeBinding>& bindings_;
    std::vector<std::unique_ptr<Soundfile>>& sounds_;
    std::map<std::string, Soundfile*>& loaded_;
    std::vector<std::string>& warnings_;
    std::vector<std::string> dirs_;
};

// A parameter of a compiled module and every copy of it (one per voice).
struct ModuleParam {
    ParameterInfo info;
    std::vector<FAUSTFLOAT*> zones;
};

// A bargraph of a compiled module: a value the module writes for people to see.
struct ModuleReadout {
    ReadoutInfo info;
    FAUSTFLOAT* zone;
};

// Collects a module's sliders, number entries and buttons as parameters.
// Controls fed from the clock ([signalbox:...]) and, in an instrument's
// voices, freq/gain/gate (driven by notes) are left out.
class ParamUI final : public SoundUIInterface {
public:
    ParamUI(std::vector<ModuleParam>& params) : params_(params) {}
    bool voice = false;
    // Where bargraphs go (hbargraph / vbargraph). Left null for an
    // instrument's voices: a meter per voice says nothing useful.
    std::vector<ModuleReadout>* readouts = nullptr;

    void declare(FAUSTFLOAT* zone, const char* key, const char* value) override {
        if (zone && key && std::string(key) == "unit") units_[zone] = value ? value : "";
        // Faust's own way to name the settings of a control that picks one
        // of a few things: [style:menu{'Low':0;'High':1}] (or radio{...}).
        if (zone && key && value && std::string(key) == "style") {
            auto names = choiceNames(value);
            if (!names.empty()) choices_[zone] = std::move(names);
        }
        // [scale:log]: a knob whose middle is the geometric middle of its range.
        if (zone && key && value && std::string(key) == "scale" && std::string(value) == "log") log_.push_back(zone);
        if (zone && isClockKey(key)) skip_.push_back(zone);
    }
    void addHorizontalBargraph(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT min, FAUSTFLOAT max) override {
        addReadout(label, zone, min, max);
    }
    void addVerticalBargraph(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT min, FAUSTFLOAT max) override {
        addReadout(label, zone, min, max);
    }
    void addButton(const char* label, FAUSTFLOAT* zone) override { add(label, zone, 0, 0, 1); }
    void addCheckButton(const char* label, FAUSTFLOAT* zone) override {
        if (zone && !choices_.count(zone)) choices_[zone] = {"Off", "On"};
        add(label, zone, 0, 0, 1);
    }
    void addVerticalSlider(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT init, FAUSTFLOAT min, FAUSTFLOAT max,
                           FAUSTFLOAT) override {
        add(label, zone, init, min, max);
    }
    void addHorizontalSlider(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT init, FAUSTFLOAT min, FAUSTFLOAT max,
                             FAUSTFLOAT) override {
        add(label, zone, init, min, max);
    }
    void addNumEntry(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT init, FAUSTFLOAT min, FAUSTFLOAT max,
                     FAUSTFLOAT) override {
        add(label, zone, init, min, max);
    }

private:
    void addReadout(const char* labelIn, FAUSTFLOAT* zone, float min, float max) {
        const std::string label = labelIn ? labelIn : "";
        if (!readouts || !zone || label.empty()) return;
        for (const auto& r : *readouts)
            if (r.info.id == label) return;
        const auto unit = units_.find(zone);
        readouts->push_back({{label, label, min, max, unit != units_.end() ? unit->second : std::string()}, zone});
    }
    void add(const char* labelIn, FAUSTFLOAT* zone, float init, float min, float max) {
        if (std::find(skip_.begin(), skip_.end(), zone) != skip_.end()) return;
        const std::string label = labelIn ? labelIn : "";
        if (label.empty()) return;
        if (voice && (label == "freq" || label == "gain" || label == "gate")) return;
        for (auto& p : params_)
            if (p.info.id == label) {
                p.zones.push_back(zone);
                return;
            }
        ParameterInfo info{label, label, min, max, init, {}};
        // Names count only when there is one for every whole number from 0 to the top.
        if (const auto named = choices_.find(zone); named != choices_.end() && std::abs(min) < 1e-6f &&
                                                    std::abs(static_cast<float>(named->second.size()) - (max + 1.0f)) < 1e-6f)
            info.choices = named->second;
        if (const auto unit = units_.find(zone); unit != units_.end()) info.unit = unit->second;
        if (std::find(log_.begin(), log_.end(), zone) != log_.end() && min > 0.0f && max > min)
            info.mid = std::sqrt(min * max);
        params_.push_back({std::move(info), {zone}});
    }
    // The names in "menu{'A':0;'B':1}", in the order of their numbers; empty
    // unless the numbers are exactly 0, 1, 2... once each.
    static std::vector<std::string> choiceNames(const std::string& style) {
        const auto open = style.find('{');
        const auto close = style.rfind('}');
        if (open == std::string::npos || close == std::string::npos || close < open) return {};
        const std::string kind = style.substr(0, open);
        if (kind != "menu" && kind != "radio") return {};
        std::map<int, std::string> byNumber;
        size_t at = open + 1;
        while (at < close) {
            const auto q1 = style.find('\'', at);
            if (q1 == std::string::npos || q1 >= close) break;
            const auto q2 = style.find('\'', q1 + 1);
            if (q2 == std::string::npos || q2 >= close) return {};
            const auto colon = style.find(':', q2);
            if (colon == std::string::npos || colon >= close) return {};
            auto end = style.find(';', colon);
            if (end == std::string::npos || end > close) end = close;
            char* rest = nullptr;
            const std::string number = style.substr(colon + 1, end - colon - 1);
            const double v = std::strtod(number.c_str(), &rest);
            if (rest == number.c_str() || std::abs(v - std::round(v)) > 1e-9 || v < 0 || v > 127) return {};
            if (!byNumber.emplace(static_cast<int>(v), style.substr(q1 + 1, q2 - q1 - 1)).second) return {};
            at = end + 1;
        }
        std::vector<std::string> names;
        for (const auto& [number, name] : byNumber) {
            if (number != static_cast<int>(names.size()) || name.empty()) return {};
            names.push_back(name);
        }
        return names;
    }

    std::vector<ModuleParam>& params_;
    std::map<FAUSTFLOAT*, std::vector<std::string>> choices_;
    std::vector<FAUSTFLOAT*> skip_;
    std::vector<FAUSTFLOAT*> log_;
    std::map<FAUSTFLOAT*, std::string> units_;
};

// Owns everything one compiled module needs and runs it on the audio thread.
class FaustModule final : public Processor {
public:
    // `top` is what gets computed: the plain DSP, or for an instrument the
    // voice mixer, possibly followed by the module's effect. `poly` points at
    // the voice mixer inside it (null for a plain module).
    FaustModule(std::vector<interpreter_dsp_factory*> factories, std::unique_ptr<::dsp> top, mydsp_poly* poly,
                std::string name)
        : factories_(std::move(factories)), dsp_(std::move(top)), poly_(poly), name_(std::move(name)) {
        inputs_ = dsp_->getNumInputs();
        outputs_ = dsp_->getNumOutputs();
    }

    ~FaustModule() override {
        std::lock_guard<std::mutex> lock(faustMutex());
        dsp_.reset();
        for (auto* f : factories_) deleteInterpreterDSPFactory(f);
    }

    // Each DSP whose controls should be scanned: every voice and the effect
    // for an instrument, otherwise the DSP itself.
    template <typename Fn>
    void forEachControlOwner(::dsp* effect, Fn fn) {
        if (poly_) {
            for (auto* v : poly_->fVoiceTable) fn(static_cast<::dsp*>(v));
            if (effect) fn(effect);
        } else {
            fn(dsp_.get());
        }
    }

    std::vector<TimeBinding> bindings;
    std::vector<ExpressionBinding> expression;
    std::vector<ModuleParam> params;
    std::vector<ModuleReadout> meters;
    std::vector<std::unique_ptr<Soundfile>> sounds;
    std::map<std::string, Soundfile*> loadedSounds;

    void prepare(double sampleRate, int maxBlockSize) override {
        if (sampleRate != sampleRate_) {
            dsp_->init(static_cast<int>(sampleRate));
            sampleRate_ = sampleRate;
            // A tagged control starts at rest whatever its slider says.
            for (const auto& b : expression) *b.zone = b.timbre ? FAUSTFLOAT(0.5) : FAUSTFLOAT(0);
        }
        const int n = std::max(1, maxBlockSize);
        inBufs_.assign(static_cast<size_t>(std::max(inputs_, 1)), std::vector<float>(n, 0.0f));
        outBufs_.assign(static_cast<size_t>(std::max(outputs_, 1)), std::vector<float>(n, 0.0f));
        inPtrs_.assign(inBufs_.size(), nullptr);
        outPtrs_.assign(outBufs_.size(), nullptr);
        maxBlock_ = n;
    }

    void process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                 const TimeInfo& time) override {
        const int n = std::min(numFrames, maxBlock_);
        applyTime(time);
        if (!poly_) {
            computeRange(audio, numChannels, 0, n);
            return;
        }
        // Instruments: split the block at each MIDI event so notes start on
        // the exact sample they were scheduled for.
        int pos = 0;
        for (const auto& e : midi) {
            const int at = std::clamp(e.offset, 0, n);
            if (at > pos) {
                computeRange(audio, numChannels, pos, at - pos);
                pos = at;
            }
            handleMidi(e);
        }
        if (pos < n) computeRange(audio, numChannels, pos, n - pos);
    }

    void reset() override {
        if (poly_) poly_->allNotesOff(true);
        pedal_.fill(false);
        for (auto& held : sustained_) held.reset();
        bends_.reset();
        pressure_.fill(0.0f);
        timbre_.fill(0.5f);
        dsp_->instanceClear();
    }
    bool isInstrument() const override { return poly_ != nullptr; }
    // An effect with more than two inputs takes a sidechain key on inputs 3
    // and up (process(l, r, keyL, keyR) = ...).
    bool takesSidechain() const override { return !poly_ && inputs_ > 2; }
    void setSidechain(const float* const* key, int channels) override {
        key_ = channels > 0 ? key : nullptr;
        keyChannels_ = channels;
    }
    const char* name() const override { return name_.c_str(); }

    // `declare latency_sec "0.005";` or `declare latency_frames "240";` in a
    // module says how late its output is (a look-ahead), so the mixer can
    // line the other strips up with it.
    int latencySamples() const override {
        return latencyFrames_ + static_cast<int>(std::lround(latencySeconds_ * sampleRate_));
    }
    // `declare name "Tempo Delay";` is what the module is called on its device
    // card and in the log. A module that does not say keeps the name it was
    // loaded under (its file's name).
    void readName() {
        struct Reader final : Meta {
            void declare(const char* key, const char* value) override {
                if (key && value && std::string(key) == "name" && *value) name = value;
            }
            std::string name;
        } reader;
        dsp_->metadata(&reader);
        if (!reader.name.empty()) name_ = reader.name;
    }
    void readLatency() {
        struct Reader final : Meta {
            void declare(const char* key, const char* value) override {
                const std::string k = key ? key : "";
                if (k != "latency_sec" && k != "latency_frames") return;
                char* end = nullptr;
                const double v = std::strtod(value ? value : "", &end);
                if (end == value || !std::isfinite(v) || v < 0.0) return;
                if (k == "latency_sec") seconds = std::min(v, 2.0);
                else frames = static_cast<int>(std::min(v, 192000.0));
            }
            double seconds = 0.0;
            int frames = 0;
        } reader;
        dsp_->metadata(&reader);
        latencySeconds_ = reader.seconds;
        latencyFrames_ = reader.frames;
    }

    std::vector<ParameterInfo> parameters() const override {
        std::vector<ParameterInfo> out;
        for (const auto& p : params) out.push_back(p.info);
        return out;
    }
    std::vector<ReadoutInfo> readouts() const override {
        std::vector<ReadoutInfo> out;
        for (const auto& m : meters) out.push_back(m.info);
        return out;
    }
    float readout(int index) const override {
        if (index < 0 || index >= static_cast<int>(meters.size())) return 0.0f;
        return static_cast<float>(*meters[static_cast<size_t>(index)].zone);
    }
    void setParameter(int index, float value) override {
        if (index < 0 || index >= static_cast<int>(params.size())) return;
        for (FAUSTFLOAT* z : params[static_cast<size_t>(index)].zones) *z = static_cast<FAUSTFLOAT>(value);
    }

private:
    // A key or chord as the notes it holds, whatever the octave: bit 0 is C,
    // bit 1 C sharp ... bit 11 B. (The clock keeps them as steps above a root.)
    static int notesOf(int root, uint16_t stepsAboveRoot) {
        int notes = 0;
        for (int step = 0; step < 12; ++step)
            if (stepsAboveRoot & (1u << step)) notes |= 1 << ((((root % 12) + 12) % 12 + step) % 12);
        return notes;
    }

    void applyTime(const TimeInfo& t) {
        for (const auto& b : bindings) {
            switch (b.source) {
                case TimeSource::bpm: *b.zone = static_cast<FAUSTFLOAT>(t.bpm); break;
                case TimeSource::playing: *b.zone = t.playing ? 1.0f : 0.0f; break;
                case TimeSource::beat: *b.zone = static_cast<FAUSTFLOAT>(t.quarterPosition); break;
                case TimeSource::barBeat:
                    *b.zone = static_cast<FAUSTFLOAT>(t.quarterPosition - t.barStartQuarter);
                    break;
                case TimeSource::key: {
                    int root = 0;
                    uint16_t mask = 0;
                    *b.zone = t.keyAtOffset(0, root, mask) ? static_cast<FAUSTFLOAT>(notesOf(root, mask)) : 0.0f;
                    break;
                }
                case TimeSource::chord: *b.zone = static_cast<FAUSTFLOAT>(notesOf(t.chordRoot, t.chordMask)); break;
                case TimeSource::a4: *b.zone = static_cast<FAUSTFLOAT>(t.a4); break;
            }
        }
    }

    void handleMidi(const MidiEvent& e) {
        const int channel = e.status & 0x0F;
        const auto ch = static_cast<size_t>(channel);
        if (e.isNoteOn()) {
            // A key the pedal was still holding is struck again: its old note ends first.
            if (sustained_[ch].test(e.data1 & 127)) {
                sustained_[ch].reset(e.data1 & 127);
                poly_->keyOff(channel, e.data1, 0);
            }
            poly_->keyOn(channel, e.data1, e.data2);
            if (bends_.semitones(channel) != 0.0f) bendVoices(channel);
            if (!expression.empty()) expressVoices(channel);
        } else if (e.isNoteOff()) {
            // With the sustain pedal down a note rings on until the pedal comes up.
            if (pedal_[ch] || pedal_[0])
                sustained_[ch].set(e.data1 & 127);
            else
                poly_->keyOff(channel, e.data1, e.data2);
        } else if ((e.status & 0xF0) == 0xB0 && e.data1 == 64) {
            pedal_[ch] = e.data2 >= 64;
            // The pedal of channel 1 holds the notes of every channel (an MPE controller sends it there).
            if (!pedal_[ch])
                for (size_t c = 0; c < 16; ++c) {
                    if ((c != ch && ch != 0) || pedal_[c] || pedal_[0] || sustained_[c].none()) continue;
                    for (int key = 0; key < 128; ++key)
                        if (sustained_[c].test(static_cast<size_t>(key))) poly_->keyOff(static_cast<int>(c), key, 0);
                    sustained_[c].reset();
                }
        } else if ((e.status & 0xF0) == 0xB0 && (e.data1 == 120 || e.data1 == 123)) {
            poly_->allNotesOff(e.data1 == 120);
            for (auto& held : sustained_) held.reset();
        } else if ((e.status & 0xF0) == 0xD0) {
            pressure_[static_cast<size_t>(channel)] = static_cast<float>(e.data1) / 127.0f;
            if (!expression.empty()) expressVoices(channel);
        } else if ((e.status & 0xF0) == 0xB0 && e.data1 == 74) {
            timbre_[static_cast<size_t>(channel)] = static_cast<float>(e.data2) / 127.0f;
            if (!expression.empty()) expressVoices(channel);
        } else if (const int bent = bends_.handle(e); bent >= 0) {
            bendVoices(bent);
        }
    }

    // Feeds the held notes of a channel (0: of every channel) their
    // channel's pressure and timbre. Pressure on channel 1 presses them all.
    void expressVoices(int channel) {
        for (const auto& b : expression) {
            const auto* v = poly_->fVoiceTable[static_cast<size_t>(b.voice)];
            if (v->fCurNote < 0 || (channel != 0 && v->fChannel != channel)) continue;
            const auto ch = static_cast<size_t>(v->fChannel & 0x0F);
            *b.zone = static_cast<FAUSTFLOAT>(b.timbre ? timbre_[ch] : std::max(pressure_[0], pressure_[ch]));
        }
    }

    // Gives the held notes of a channel (0: of every channel) the pitch
    // their bends ask for. This is what lets a tuning and MPE note bends
    // reach a Faust instrument: each voice gets its own frequency.
    void bendVoices(int channel) {
        for (auto* v : poly_->fVoiceTable) {
            if (v->fCurNote < 0 || (channel != 0 && v->fChannel != channel)) continue;
            const double key = static_cast<double>(v->fCurNote) + static_cast<double>(bends_.semitones(v->fChannel));
            for (const auto& path : v->fFreqPath) {
                const bool asKey = path.size() >= 4 && path.compare(path.size() - 4, 4, "/key") == 0;
                v->setParamValue(path, static_cast<FAUSTFLOAT>(asKey ? key : dsp_voice::midiToFreq(key)));
            }
        }
    }

    void computeRange(float* const* audio, int numChannels, int start, int count) {
        if (count <= 0 || numChannels <= 0) return;
        // Faust's voice mixer works on at most MIX_BUFFER_SIZE frames at once.
        if (poly_ && count > MIX_BUFFER_SIZE) {
            for (int done = 0; done < count; done += MIX_BUFFER_SIZE)
                computeRange(audio, numChannels, start + done, std::min(MIX_BUFFER_SIZE, count - done));
            return;
        }
        // Feed inputs: channel by channel, or a mono mix for a mono module.
        for (int i = 0; i < inputs_; ++i) {
            float* dst = inBufs_[static_cast<size_t>(i)].data();
            if (inputs_ == 1 && numChannels >= 2) {
                for (int s = 0; s < count; ++s) dst[s] = 0.5f * (audio[0][start + s] + audio[1][start + s]);
            } else if (i >= 2 && key_) {
                // Inputs after the first two hear the sidechain key.
                std::memcpy(dst, key_[std::min(i - 2, keyChannels_ - 1)] + start, sizeof(float) * static_cast<size_t>(count));
            } else if (i >= 2) {
                // No key connected: the module listens to its own input.
                std::memcpy(dst, audio[std::min(i - 2, numChannels - 1)] + start, sizeof(float) * static_cast<size_t>(count));
            } else {
                std::memcpy(dst, audio[std::min(i, numChannels - 1)] + start, sizeof(float) * static_cast<size_t>(count));
            }
        }
        for (size_t i = 0; i < inBufs_.size(); ++i) inPtrs_[i] = inBufs_[i].data();
        for (size_t i = 0; i < outBufs_.size(); ++i) outPtrs_[i] = outBufs_[i].data();
        dsp_->compute(count, inPtrs_.data(), outPtrs_.data());
        if (outputs_ == 0) return;
        for (int c = 0; c < numChannels; ++c) {
            const float* src = outBufs_[static_cast<size_t>(std::min(c, outputs_ - 1))].data();
            float* dst = audio[c] + start;
            if (inputs_ == 0) {
                for (int s = 0; s < count; ++s) dst[s] += src[s];
            } else {
                std::memcpy(dst, src, sizeof(float) * static_cast<size_t>(count));
            }
        }
    }

    std::vector<interpreter_dsp_factory*> factories_;
    std::unique_ptr<::dsp> dsp_;
    mydsp_poly* poly_;
    ChannelBends bends_;
    // The sustain pedal (controller 64) of each channel, and the keys let go while it was down.
    std::array<bool, 16> pedal_{};
    std::array<std::bitset<128>, 16> sustained_{};
    std::array<float, 16> pressure_{};
    std::array<float, 16> timbre_ = [] {
        std::array<float, 16> a;
        a.fill(0.5f);
        return a;
    }();
    std::string name_;
    double latencySeconds_ = 0.0;
    int latencyFrames_ = 0;
    int inputs_ = 0, outputs_ = 0;
    const float* const* key_ = nullptr;  // audio thread, set before each process()
    int keyChannels_ = 0;
    double sampleRate_ = 0.0;
    int maxBlock_ = 0;
    std::vector<std::vector<float>> inBufs_, outBufs_;
    std::vector<float*> inPtrs_, outPtrs_;
};

// The code Faust's own architectures use to run `effect` after the voices.
std::string effectCode(const std::string& code) {
    return "adaptor(F,G) = adapt(outputs(F),inputs(G));\n"
           "adapt(1,2) = _ <: _,_;\n"
           "adapt(2,1) = _,_ :> _;\n"
           "adapt(a,b) = par(i, a, _);\n"
           "dsp_code = environment{\n" + code + "\n};\n"
           "process = adaptor(dsp_code.process, dsp_code.effect) : dsp_code.effect;\n";
}

// True when a line of the code starts a definition of `effect`.
bool definesEffect(const std::string& code) {
    size_t at = 0;
    while ((at = code.find("effect", at)) != std::string::npos) {
        size_t before = at;
        while (before > 0 && (code[before - 1] == ' ' || code[before - 1] == '\t')) --before;
        size_t after = at + 6;
        while (after < code.size() && (code[after] == ' ' || code[after] == '\t')) ++after;
        if ((before == 0 || code[before - 1] == '\n') && after < code.size() && code[after] == '=') return true;
        at += 6;
    }
    return false;
}

}  // namespace

void setFaustLibrariesPath(const std::string& path) {
    std::lock_guard<std::mutex> lock(faustMutex());
    librariesPath() = path;
}

void setFaustSoundfilePaths(const std::vector<std::string>& paths) {
    std::lock_guard<std::mutex> lock(faustMutex());
    soundfilePaths() = paths;
}

FaustCompileResult compileFaust(const std::string& code, const std::string& name, double sampleRate) {
    return compileFaust(code, name, sampleRate, {});
}

FaustCompileResult compileFaust(const std::string& code, const std::string& name, double sampleRate,
                                const FaustCompileOptions& options) {
    FaustCompileResult r;
    const auto t0 = std::chrono::steady_clock::now();
    std::lock_guard<std::mutex> lock(faustMutex());
    const std::string lib = librariesPath();
    const char* argv[] = {"-I", lib.c_str()};
    std::string error;
    interpreter_dsp_factory* factory = createInterpreterDSPFactoryFromString(name, code, 2, argv, error);
    if (!factory) {
        r.error = error.empty() ? "Faust compile failed" : error;
        return r;
    }
    std::unique_ptr<::dsp> voice(factory->createDSPInstance());
    if (!voice) {
        deleteInterpreterDSPFactory(factory);
        r.error = "could not create a Faust DSP instance";
        return r;
    }

    // An instrument declares how many voices it wants.
    bool midiOn = false, midiSync = false;
    int nvoices = 0;
    MidiMeta::analyse(voice.get(), midiOn, midiSync, nvoices);
    nvoices = std::min(nvoices, 64);

    std::vector<interpreter_dsp_factory*> factories{factory};
    std::unique_ptr<::dsp> top;
    mydsp_poly* poly = nullptr;
    ::dsp* effect = nullptr;
    if (nvoices > 0) {
        if (voice->getNumInputs() != 0) {
            deleteInterpreterDSPFactory(factory);
            r.error = "an instrument (nvoices > 0) must have no audio inputs";
            return r;
        }
        poly = new mydsp_poly(voice.release(), nvoices, true, true);
        top.reset(poly);
        // `effect = ...;` is optional; Faust's own architectures treat a
        // failed compile of it as "no effect", and so do we.
        if (code.find("effect") != std::string::npos) {
            std::string effectError;
            if (auto* ef = createInterpreterDSPFactoryFromString(name + "-effect", effectCode(code), 2, argv, effectError)) {
                factories.push_back(ef);
                effect = ef->createDSPInstance();
                if (effect) top.reset(new dsp_sequencer(top.release(), effect));
            } else if (definesEffect(code)) {
                // The word alone may be in a comment; a module that defines `effect` and
                // loses it would play without its last stage and nobody would know why.
                r.warnings.push_back("the instrument's `effect` did not compile and is left out: " + effectError);
            }
        }
    } else {
        top = std::move(voice);
    }

    auto module = std::make_unique<FaustModule>(factories, std::move(top), poly, name);

    std::vector<std::string> dirs;
    if (!options.sourcePath.empty()) dirs.push_back(fs::path(options.sourcePath).parent_path().string());
    for (const auto& d : soundfilePaths()) dirs.push_back(d);
    BindingUI binder(module->bindings, module->sounds, module->loadedSounds, r.warnings, dirs);
    binder.expression = &module->expression;
    int scanned = 0;
    module->forEachControlOwner(effect, [&](::dsp* d) {
        binder.voice = poly != nullptr && d != effect ? scanned++ : -1;
        d->buildUserInterface(&binder);
    });
    ParamUI paramUI(module->params);
    module->forEachControlOwner(effect, [&](::dsp* d) {
        paramUI.voice = poly != nullptr && d != effect;
        paramUI.readouts = paramUI.voice ? nullptr : &module->meters;
        d->buildUserInterface(&paramUI);
    });
    // init() resets every parameter to its default, so it runs before
    // starting values are applied (and after samples are in place).
    module->prepare(sampleRate, 512);

    // Starting parameter values go to every voice.
    if (!options.parameterValues.empty()) {
        std::map<std::string, bool> found;
        module->forEachControlOwner(effect, [&](::dsp* d) {
            MapUI map;
            d->buildUserInterface(&map);
            for (const auto& [label, value] : options.parameterValues) {
                if (FAUSTFLOAT* zone = map.getParamZone(label)) {
                    *zone = value;
                    found[label] = true;
                }
            }
        });
        for (const auto& [label, value] : options.parameterValues)
            if (!found.count(label)) r.warnings.push_back("no parameter named \"" + label + "\"");
    }

    module->readName();
    if (!poly) module->readLatency();
    r.voices = nvoices;
    r.processor = std::move(module);
    r.compileSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    return r;
}

}  // namespace signalbox
