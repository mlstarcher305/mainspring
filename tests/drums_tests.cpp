// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The drum synth voices, drum kits and the drum rack instrument.

#include <thread>
#include <chrono>
#include <doctest/doctest.h>

#include <cmath>
#include <filesystem>
#include <random>

#include "signalbox/DrumRack.h"
#include "signalbox/LaneOrder.h"
#include "signalbox/Session.h"

using namespace signalbox;
namespace fs = std::filesystem;

namespace {

constexpr double kRate = 48000.0;

struct Rendered {
    float peak = 0.0f;
    int lastLoud = -1;  // last sample above -60 dB
    bool finite = true;
};

Rendered renderVoice(const DrumSound& s, float velocity = 1.0f, int frames = 48000 * 4) {
    DrumSynthVoice v;
    v.start(s, velocity, kRate, 77);
    Rendered r;
    for (int i = 0; i < frames && v.active(); ++i) {
        const float x = v.next();
        if (!std::isfinite(x)) r.finite = false;
        r.peak = std::max(r.peak, std::fabs(x));
        if (std::fabs(x) > 0.001f) r.lastLoud = i;
    }
    return r;
}

// Plays rack `r` for `frames` with `midi` at the start; returns the left channel.
std::vector<float> play(DrumRack& r, std::vector<MidiEvent> midi, int frames = 4800) {
    std::vector<float> l(static_cast<size_t>(frames)), rr(static_cast<size_t>(frames));
    float* out[2] = {l.data(), rr.data()};
    r.process(out, 2, frames, midi, TimeInfo{});
    return l;
}

float peakOf(const std::vector<float>& x, size_t from = 0, size_t to = SIZE_MAX) {
    float p = 0.0f;
    for (size_t i = from; i < std::min(to, x.size()); ++i) p = std::max(p, std::fabs(x[i]));
    return p;
}

fs::path tempDir() {
    const fs::path dir = fs::temp_directory_path() / ("signalbox-drums-" + std::to_string(std::random_device{}()));
    fs::create_directories(dir);
    return dir;
}

void writeFlat(const fs::path& p, int frames, float level) {
    AudioData a;
    a.sampleRate = kRate;
    a.channels = {std::vector<float>(static_cast<size_t>(frames), level)};
    REQUIRE(writeWav(p.string(), a));
}

// A test effect: a gain with one parameter, that also counts how often it was made.
struct PadGain final : Processor {
    explicit PadGain(float g) : gain(g) { ++made; }
    void prepare(double, int) override {}
    void process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent>, const TimeInfo&) override {
        for (int c = 0; c < numChannels; ++c)
            for (int i = 0; i < numFrames; ++i) audio[c][i] *= gain;
    }
    const char* name() const override { return "Gain"; }
    std::vector<ParameterInfo> parameters() const override { return {{"gain", "Gain", 0.0f, 4.0f, 1.0f, {}}}; }
    void setParameter(int index, float value) override {
        if (index == 0) gain = value;
    }
    float gain;
    static inline int made = 0;
};

// An echo of one second, to hear a pad's effects ring on after its sound ends.
struct PadEcho final : Processor {
    void prepare(double sampleRate, int) override { line.assign(static_cast<size_t>(sampleRate), 0.0f); }
    void process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent>, const TimeInfo&) override {
        for (int i = 0; i < numFrames; ++i) {
            const float in = audio[0][i];
            const float out = line[at];
            line[at] = in;
            at = (at + 1) % line.size();
            for (int c = 0; c < numChannels; ++c) audio[c][i] += out;
        }
    }
    std::vector<float> line;
    size_t at = 0;
};

DrumRack::LoadEffect testEffects() {
    return [](const PadEffect& e, std::string& error) -> std::unique_ptr<Processor> {
        if (e.kind == "gain") return std::make_unique<PadGain>(static_cast<float>(std::atof(e.name.c_str())));
        if (e.kind == "echo") return std::make_unique<PadEcho>();
        if (e.kind == "synth") {
            struct Synth final : Processor {
                void prepare(double, int) override {}
                void process(float* const*, int, int, std::span<const MidiEvent>, const TimeInfo&) override {}
                bool isInstrument() const override { return true; }
            };
            return std::make_unique<Synth>();
        }
        error = "no such effect";
        return nullptr;
    };
}

}  // namespace

TEST_SUITE("drums") {

TEST_CASE("every voice in every character sounds, stays finite and dies away") {
    for (const auto& m : drumModels())
        for (int c = 0; c < static_cast<int>(drumCharacters().size()); ++c) {
            const std::string id = m.id;
            CAPTURE(id);
            CAPTURE(drumCharacters()[static_cast<size_t>(c)]);
            DrumSound s;
            s.model = m.model;
            s.character = c;
            const Rendered r = renderVoice(s);
            CHECK(r.finite);
            CHECK(r.peak > 0.05f);
            CHECK(r.peak < 4.0f);
            CHECK(r.lastLoud < static_cast<int>(kRate * 3.5));
        }
}

TEST_CASE("the controls change the sound the way they say") {
    DrumSound kick;
    kick.decay = 0.1f;
    const int shortTail = renderVoice(kick).lastLoud;
    kick.decay = 0.9f;
    const int longTail = renderVoice(kick).lastLoud;
    CHECK(longTail > shortTail * 2);

    DrumSound hat;
    hat.model = DrumModel::OpenHat;
    hat.drive = 0.0f;
    const float clean = renderVoice(hat).peak;
    hat.drive = 1.0f;
    CHECK(renderVoice(hat).peak > clean);  // drive pushes it up
}

TEST_CASE("kits round-trip through JSON and every built-in kit loads") {
    for (const auto& p : DrumKit::presets()) {
        CAPTURE(p.id);
        DrumKit k;
        REQUIRE(DrumKit::preset(p.id, k));
        CHECK(k.pads.size() == 16);
        DrumKit back;
        std::string error;
        REQUIRE_MESSAGE(DrumKit::parse(k.toJson(), back, error), error);
        CHECK(back.toJson() == k.toJson());
    }
    DrumKit boom;
    REQUIRE(DrumKit::preset("boom", boom));
    CHECK(boom.pads[0].model == "kick");
    CHECK(boom.pads[0].note == 36);
    CHECK(boom.pads[2].note == 38);  // snare on the General MIDI snare
    CHECK(boom.padForNote(42) == 4);

    DrumKit two;
    std::string error;
    REQUIRE(DrumKit::parse(R"({"banks": 2, "pads": [{"note": 40, "source": "synth", "model": "clap", "choke": 3}]})", two, error));
    CHECK(two.pads.size() == 32);
    CHECK(two.pads[0].choke == 3);
    CHECK(two.pads[1].note == 36);  // fill-ins take free notes
    CHECK_FALSE(DrumKit::parse(R"({"pads": [{"source": "synth", "model": "theremin"}]})", two, error));
    CHECK(error.find("theremin") != std::string::npos);
    CHECK_FALSE(DrumKit::parse(R"({"format": "something-else"})", two, error));
}

TEST_CASE("notes play their pads; choke groups cut each other off") {
    DrumRack r;
    r.prepare(kRate, 48000);
    DrumKit k;
    REQUIRE(DrumKit::preset("boom", k));
    r.apply(k);
    auto kick = play(r, {{0, 0x90, 36, 127}});
    CHECK(peakOf(kick) > 0.2f);
    r.reset();
    CHECK(peakOf(play(r, {{0, 0x90, 99, 127}})) == 0.0f);  // no pad on 99

    // Open hat, then the closed hat (same choke group) 100 ms later: the open
    // hat is gone soon after, so the end is quieter than with it alone.
    r.reset();
    auto alone = play(r, {{0, 0x90, 46, 127}}, 24000);
    r.reset();
    auto choked = play(r, {{0, 0x90, 46, 127}, {4800, 0x90, 42, 127}}, 24000);
    CHECK(peakOf(choked, 12000) < peakOf(alone, 12000) * 0.1f);
    CHECK(r.activity(6).hits == 2);
}

TEST_CASE("velocity response follows the pad's velocity amount") {
    DrumRack r;
    r.prepare(kRate, 48000);
    DrumKit k;
    REQUIRE(DrumKit::preset("tiny", k));
    k.pads[0].velocity = 1.0f;
    r.apply(k);
    const float loud = peakOf(play(r, {{0, 0x90, 36, 127}}));
    r.reset();
    const float soft = peakOf(play(r, {{0, 0x90, 36, 40}}));
    CHECK(soft < loud * 0.5f);
    k.pads[0].velocity = 0.0f;
    r.apply(k);
    r.reset();
    CHECK(peakOf(play(r, {{0, 0x90, 36, 40}})) == doctest::Approx(loud).epsilon(0.05));
}

TEST_CASE("sample pads play their file; gate pads stop at note off; folders are kits") {
    const fs::path dir = tempDir();
    writeFlat(dir / "38 snare.wav", 2000, 0.5f);
    writeFlat(dir / "kick.wav", 1000, 0.25f);
    writeFlat(dir / "long.wav", 48000, 0.5f);
    DrumKit k;
    std::string error;
    REQUIRE_MESSAGE(DrumKit::fromFolder(dir.string(), k, error), error);
    REQUIRE(k.pads.size() == 16);
    CHECK(k.pads[0].note == 36);
    CHECK(k.pads[0].source == "sample");
    const int snare = k.padForNote(38);
    REQUIRE(snare >= 0);
    CHECK(k.pads[static_cast<size_t>(snare)].displayName() == "38 snare");
    const int lng = k.padForNote(37);
    REQUIRE(lng >= 0);
    k.pads[static_cast<size_t>(lng)].mode = "gate";

    DrumRack r;
    r.prepare(kRate, 48000);
    r.apply(k);
    CHECK(r.padErrors().empty());
    auto s = play(r, {{0, 0x90, 38, 127}});
    CHECK(peakOf(s) == doctest::Approx(0.5f).epsilon(0.02));
    CHECK(peakOf(s, 2100) == 0.0f);  // the file is 2000 frames long
    r.reset();
    auto g = play(r, {{0, 0x90, 37, 127}, {1000, 0x80, 37, 0}}, 6000);
    CHECK(peakOf(g, 0, 900) > 0.4f);
    CHECK(peakOf(g, 3000) == 0.0f);  // 30 ms fade after the note off

    k.pads[0].path = (dir / "gone.wav").string();
    r.apply(k);
    CHECK(r.padErrors().count(0) == 1);
    fs::remove_all(dir);
}

TEST_CASE("a drum rack in a track: kits change in place, pad sounds are parameters") {
    Session s;
    s.prepare(kRate, 256, 0, 2);
    const std::string t = s.addTrack(TrackKind::Midi, "Drums");
    SlotSpec spec;
    spec.kind = "drums";
    spec.code = "boom";
    REQUIRE(s.setSlot(t, 0, spec));
    CHECK(s.drumSlot(t) == 0);
    DrumKit k;
    REQUIRE(s.drumKit(t, 0, k));
    CHECK(k.name == "Boom");

    // Hit a pad and hear it.
    REQUIRE(s.hitPad(t, 0, 2, 1.0f));
    std::vector<float> l(256), r(256);
    float* out[2] = {l.data(), r.data()};
    float peak = 0.0f;
    for (int b = 0; b < 20; ++b) {
        std::fill(l.begin(), l.end(), 0.0f);
        std::fill(r.begin(), r.end(), 0.0f);
        s.process(nullptr, 0, out, 2, 256);
        peak = std::max(peak, peakOf(l));
    }
    CHECK(peak > 0.05f);
    CHECK(s.pads(t, 0)[2].hits == 1);

    // A pad's sound is a parameter: set it, and the kit reports it.
    std::string error;
    REQUIRE_MESSAGE(s.setParameter(t, 0, "p1.tune", 5.0f, error), error);
    REQUIRE(s.drumKit(t, 0, k));
    CHECK(k.pads[0].tune == doctest::Approx(5.0f));

    // A new kit keeps the rack loaded (the hit count goes on) and keeps
    // hand-set values unless asked to drop them.
    k.pads[3].name = "Big clap";
    REQUIRE_MESSAGE(s.setDrumKit(t, 0, k, false, error), error);
    CHECK(s.pads(t, 0)[2].hits == 1);
    REQUIRE(s.drumKit(t, 0, k));
    CHECK(k.pads[3].displayName() == "Big clap");
    CHECK(k.pads[0].tune == doctest::Approx(5.0f));
    DrumKit punch;
    REQUIRE(DrumKit::preset("punch", punch));
    REQUIRE(s.setDrumKit(t, 0, punch, true, error));
    REQUIRE(s.drumKit(t, 0, k));
    CHECK(k.pads[0].tune == doctest::Approx(0.0f));
    CHECK(k.name == "Punch");

    // Undo goes back to the earlier kit.
    REQUIRE(s.undo());
    REQUIRE(s.drumKit(t, 0, k));
    CHECK(k.pads[3].displayName() == "Big clap");
}

}  // TEST_SUITE

TEST_SUITE("drums") {

TEST_CASE("a preset applied while a device is still loading is there when it arrives") {
    // A device with two knobs that takes a moment to load, on a thread of its own.
    struct Knobs final : Processor {
        void prepare(double, int) override {}
        void process(float* const*, int, int, std::span<const MidiEvent>, const TimeInfo&) override {}
        std::vector<ParameterInfo> parameters() const override {
            return {{"a", "A", 0.0f, 1.0f, 0.25f, {}}, {"b", "B", 0.0f, 1.0f, 0.5f, {}}};
        }
        void setParameter(int, float) override {}
    };
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    s.registerSlotLoader("knobs", [](const SlotSpec&, double, int) {
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        SlotLoadResult r;
        r.processor = std::make_unique<Knobs>();
        return r;
    });
    const std::string t = s.addTrack("audio", "Audio");
    SlotSpec spec;
    spec.kind = "knobs";
    s.setSlot(t, 1, spec);
    // Straight away, before the device is there.
    REQUIRE(s.parameters(t, 1).empty());
    std::string error;
    CHECK(s.setParameters(t, 1, {{"a", 0.9f}}, true, error) == 1);
    auto wait = [&] {
        for (int i = 0; i < 400 && s.parameters(t, 1).empty(); ++i) {
            s.idle();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    };
    wait();
    REQUIRE(s.parameters(t, 1).size() == 2);
    CHECK(s.parameters(t, 1)[0].value == doctest::Approx(0.9f));
    CHECK(s.parameters(t, 1)[1].value == doctest::Approx(0.5f));
    // One undo takes the preset back and leaves the device.
    REQUIRE(s.undo());
    wait();
    REQUIRE(s.parameters(t, 1).size() == 2);
    CHECK(s.parameters(t, 1)[0].value == doctest::Approx(0.25f));
}

TEST_CASE("varied parameters move within the amount, along the knob's curve, and leave switches and loudness alone") {
    auto one = [](std::string id, float min, float max, float value) {
        ParameterValueInfo p;
        p.info.id = id;
        p.info.name = id;
        p.info.min = min;
        p.info.max = max;
        p.value = value;
        return p;
    };
    std::vector<ParameterValueInfo> now{one("cutoff", 20.0f, 20000.0f, 632.4555f), one("tune", -12.0f, 12.0f, 0.0f), one("wave", 0.0f, 3.0f, 1.0f),
                                        one("volume", 0.0f, 1.0f, 0.5f), one("Output Level", -60.0f, 12.0f, 0.0f), one("dry wet mix", 0.0f, 1.0f, 0.3f),
                                        one("edge", 0.0f, 1.0f, 0.98f)};
    now[0].info.mid = 632.4555f;
    now[2].info.choices = {"Sine", "Saw", "Square", "Noise"};

    bool cutoffMoved = false, tuneMoved = false;
    for (std::uint32_t seed = 0; seed < 200; ++seed) {
        const auto v = variedParameters(now, 0.1f, seed);
        REQUIRE(v.size() == 3);  // the list and the three loudness knobs are not there
        CHECK(v.count("cutoff") == 1);
        CHECK(v.count("tune") == 1);
        CHECK(v.count("edge") == 1);
        // A tenth of the travel: 2.4 semitones, and for the curved knob what a
        // tenth of a turn does in the app (from the middle, down to 219 Hz or up to 1.55 kHz).
        CHECK(std::abs(v.at("tune")) <= 2.4f + 1e-3f);
        CHECK(v.at("cutoff") >= 215.0f);
        CHECK(v.at("cutoff") <= 1560.0f);
        CHECK(v.at("edge") <= 1.0f);
        CHECK(v.at("edge") >= 0.88f - 1e-4f);
        cutoffMoved = cutoffMoved || std::abs(v.at("cutoff") - 632.4555f) > 100.0f;
        tuneMoved = tuneMoved || std::abs(v.at("tune")) > 1.0f;
        CHECK(v == variedParameters(now, 0.1f, seed));  // the same seed, the same moves
    }
    CHECK(cutoffMoved);
    CHECK(tuneMoved);
    CHECK(variedParameters(now, 0.5f, 1) != variedParameters(now, 0.5f, 2));
    CHECK(variedParameters(now, 0.0f, 1).empty());

    // Part of the way to a preset: halfway along each knob's travel, a list changes over at a half,
    // and what the preset does not name heads for its default.
    now[1].info.defaultValue = 0.0f;
    now[1].value = 6.0f;
    now[3].info.defaultValue = 0.8f;
    const std::map<std::string, float> preset{{"cutoff", 20000.0f}, {"wave", 3.0f}, {"edge", 0.0f}, {"gone", 1.0f}};
    const auto half = blendedParameters(now, preset, 0.5f);
    CHECK(half.size() == now.size());
    CHECK(half.at("cutoff") == doctest::Approx(4721.0f).epsilon(0.02));  // three quarters of the way round the knob
    CHECK(half.at("tune") == doctest::Approx(3.0f));
    CHECK(half.at("wave") == 3.0f);
    CHECK(half.at("volume") == doctest::Approx(0.65f));
    CHECK(half.at("edge") == doctest::Approx(0.49f));
    const auto quarter = blendedParameters(now, preset, 0.25f);
    CHECK(quarter.at("wave") == 1.0f);
    CHECK(quarter.at("tune") == doctest::Approx(4.5f));
    CHECK(blendedParameters(now, preset, 0.0f).at("cutoff") == doctest::Approx(632.4555f).epsilon(0.001));
    const auto all = blendedParameters(now, preset, 1.0f);
    CHECK(all.at("cutoff") == 20000.0f);
    CHECK(all.at("tune") == 0.0f);
    CHECK(all.at("edge") == 0.0f);

    // On a device: one undo step, and an error for a slot that is not there.
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    const std::string t = s.addTrack("midi", "Drums");
    SlotSpec spec;
    spec.kind = "drums";
    s.setSlot(t, 0, spec);
    for (int i = 0; i < 50 && s.parameters(t, 0).empty(); ++i) s.idle();
    REQUIRE_FALSE(s.parameters(t, 0).empty());
    auto values = [&] {
        std::vector<float> out;
        for (const auto& v : s.parameters(t, 0)) out.push_back(v.value);
        return out;
    };
    const auto before = values();
    std::string error;
    const auto steps = s.history().undo.size();
    CHECK(s.varyParameters(t, 0, 1.0f, 3, error) > 0);
    CHECK(values() != before);
    CHECK(s.history().undo.size() == steps + 1);
    REQUIRE(s.undo());
    CHECK(values() == before);
    CHECK(s.varyParameters(t, 9, 0.5f, 3, error) == -1);
    CHECK(s.varyParameters("nobody", 0, 0.5f, 3, error) == -1);
}

TEST_CASE("a preset sets several parameters as one undo step, and can put the rest back") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    const std::string t = s.addTrack("midi", "Drums");
    SlotSpec spec;
    spec.kind = "drums";
    s.setSlot(t, 0, spec);
    for (int i = 0; i < 50 && s.parameters(t, 0).empty(); ++i) s.idle();
    REQUIRE_FALSE(s.parameters(t, 0).empty());
    auto value = [&](const std::string& id) {
        for (const auto& v : s.parameters(t, 0))
            if (v.info.id == id) return v.value;
        return -999.0f;
    };
    auto startOf = [&](const std::string& id) {
        for (const auto& v : s.parameters(t, 0))
            if (v.info.id == id) return v.info.defaultValue;
        return -999.0f;
    };
    std::string error;
    REQUIRE(s.setParameter(t, 0, "p3.tune", 7.0f, error));

    // Named ones are set, unknown ids are skipped, the rest stay.
    CHECK(s.setParameters(t, 0, {{"p1.tune", 5.0f}, {"p2.tune", -3.0f}, {"no such thing", 1.0f}}, false, error) == 2);
    CHECK(value("p1.tune") == doctest::Approx(5.0f));
    CHECK(value("p2.tune") == doctest::Approx(-3.0f));
    CHECK(value("p3.tune") == doctest::Approx(7.0f));
    // One undo takes the whole preset back and nothing more.
    REQUIRE(s.undo());
    CHECK(value("p1.tune") == doctest::Approx(startOf("p1.tune")));
    CHECK(value("p2.tune") == doctest::Approx(startOf("p2.tune")));
    CHECK(value("p3.tune") == doctest::Approx(7.0f));

    // With the rest put back, what was set by hand before returns to where the device starts.
    CHECK(s.setParameters(t, 0, {{"p1.tune", 2.0f}}, true, error) == 1);
    CHECK(value("p1.tune") == doctest::Approx(2.0f));
    CHECK(value("p3.tune") == doctest::Approx(startOf("p3.tune")));
    // Values are kept inside the parameter's range.
    CHECK(s.setParameters(t, 0, {{"p1.tune", 1e9f}}, false, error) == 1);
    for (const auto& v : s.parameters(t, 0))
        if (v.info.id == "p1.tune") CHECK(v.value == doctest::Approx(v.info.max));

    // Setting nothing is no edit: the last undo step is still the preset before it.
    const auto steps = s.history().undo.size();
    CHECK(s.setParameters(t, 0, {}, false, error) == 0);
    CHECK(s.history().undo.size() == steps);
    CHECK(s.setParameters(t, 9, {}, false, error) == -1);
    CHECK(s.setParameters("nobody", 0, {}, false, error) == -1);
}

TEST_CASE("effects on a pad change that pad only, and are its parameters") {
    DrumRack r;
    r.prepare(kRate, 48000);
    DrumKit k;
    REQUIRE(DrumKit::preset("boom", k));
    r.apply(k, testEffects());
    const float kick = peakOf(play(r, {{0, 0x90, 36, 127}}));
    r.reset();
    const float snare = peakOf(play(r, {{0, 0x90, 38, 127}}));
    const size_t plain = r.parameters().size();

    // Half as loud through a gain of 0.5, twice over: a quarter.
    const int kickPad = k.padForNote(36);
    k.pads[static_cast<size_t>(kickPad)].effects = {{"gain", "0.5", "", "", "", false}, {"gain", "0.50", "", "", "", false}};
    PadGain::made = 0;
    r.apply(k, testEffects());
    CHECK(PadGain::made == 2);
    r.reset();
    CHECK(peakOf(play(r, {{0, 0x90, 36, 127}})) == doctest::Approx(kick * 0.25f).epsilon(0.06));
    r.reset();
    CHECK(peakOf(play(r, {{0, 0x90, 38, 127}})) == doctest::Approx(snare).epsilon(0.06));

    // Their parameters come after the pads' own, named by pad and place.
    const auto params = r.parameters();
    REQUIRE(params.size() == plain + 2);
    const std::string pad = "p" + std::to_string(kickPad + 1);
    CHECK(params[plain].id == pad + ".fx1.gain");
    CHECK(params[plain + 1].id == pad + ".fx2.gain");
    r.setParameter(static_cast<int>(plain) + 1, 2.0f);
    r.reset();
    CHECK(peakOf(play(r, {{0, 0x90, 36, 127}})) == doctest::Approx(kick).epsilon(0.06));

    // A kit change keeps the effects that stay: nothing is made again, and
    // the second gain is still where it was set.
    k.pads[static_cast<size_t>(kickPad)].name = "Boom";
    r.apply(k, testEffects());
    CHECK(PadGain::made == 2);
    r.reset();
    CHECK(peakOf(play(r, {{0, 0x90, 36, 127}})) == doctest::Approx(kick).epsilon(0.06));
    // Taking the first one away keeps the one that moves up.
    k.pads[static_cast<size_t>(kickPad)].effects.erase(k.pads[static_cast<size_t>(kickPad)].effects.begin());
    r.apply(k, testEffects());
    CHECK(PadGain::made == 2);
    CHECK(r.parameters().size() == plain + 1);
    r.reset();
    CHECK(peakOf(play(r, {{0, 0x90, 36, 127}})) == doctest::Approx(kick * 2.0f).epsilon(0.06));

    // The kit carries them through JSON.
    DrumKit back;
    std::string error;
    REQUIRE_MESSAGE(DrumKit::parse(k.toJson(), back, error), error);
    REQUIRE(back.pads[static_cast<size_t>(kickPad)].effects.size() == 1);
    CHECK(back.pads[static_cast<size_t>(kickPad)].effects[0] == k.pads[static_cast<size_t>(kickPad)].effects[0]);
}

TEST_CASE("a pad's effects ring on after its sound; what can't load says why") {
    DrumRack r;
    r.prepare(kRate, 4800);
    DrumKit k;
    REQUIRE(DrumKit::preset("tiny", k));
    const int hat = k.padForNote(42);
    REQUIRE(hat >= 0);
    k.pads[static_cast<size_t>(hat)].effects = {{"echo", "", "", "", "", false}};
    r.apply(k, testEffects());
    // The closed hat is over within half a second; its echo comes a second after the hit.
    std::vector<float> all;
    for (int b = 0; b < 15; ++b) {
        auto part = play(r, b == 0 ? std::vector<MidiEvent>{{0, 0x90, 42, 127}} : std::vector<MidiEvent>{}, 4800);
        all.insert(all.end(), part.begin(), part.end());
    }
    CHECK(peakOf(all, 0, 4800) > 0.02f);
    CHECK(peakOf(all, 36000, 47000) < 0.001f);
    CHECK(peakOf(all, 48000, 52800) == doctest::Approx(peakOf(all, 0, 4800)).epsilon(0.01));

    // An instrument is no effect; an unknown kind neither. The pad still plays.
    k.pads[static_cast<size_t>(hat)].effects = {{"synth", "", "", "", "", false}, {"nothing", "", "", "", "", false}};
    r.apply(k, testEffects());
    const std::string id = "p" + std::to_string(hat + 1);
    REQUIRE(r.effectErrors().count(id + ".fx1") == 1);
    CHECK(r.effectErrors().at(id + ".fx1") == "only audio effects go on a pad");
    CHECK(r.effectErrors().at(id + ".fx2") == "no such effect");
    r.reset();
    CHECK(peakOf(play(r, {{0, 0x90, 42, 127}})) > 0.02f);

    // More than eight, or a drum rack on a pad, is no kit.
    DrumKit bad;
    std::string error;
    CHECK_FALSE(DrumKit::parse(R"({"pads":[{"note":36,"effects":[{"kind":"drums"}]}]})", bad, error));
    CHECK_FALSE(DrumKit::parse(R"({"pads":[{"note":36,"effects":[{}]}]})", bad, error));
}

TEST_CASE("pad effects in a track load like slots, keep their values and undo") {
    Session s;
    s.prepare(kRate, 256, 0, 2);
    s.registerSlotLoader("gain", [](const SlotSpec& spec, double, int) {
        SlotLoadResult r;
        r.processor = std::make_unique<PadGain>(static_cast<float>(std::atof(spec.name.c_str())));
        return r;
    }, true);
    const std::string t = s.addTrack(TrackKind::Midi, "Drums");
    SlotSpec spec;
    spec.kind = "drums";
    spec.code = "boom";
    REQUIRE(s.setSlot(t, 0, spec));
    auto hear = [&](int pad) {
        REQUIRE(s.hitPad(t, 0, pad, 1.0f));
        std::vector<float> l(256), r(256);
        float* out[2] = {l.data(), r.data()};
        float peak = 0.0f;
        for (int b = 0; b < 400; ++b) {
            std::fill(l.begin(), l.end(), 0.0f);
            std::fill(r.begin(), r.end(), 0.0f);
            s.process(nullptr, 0, out, 2, 256);
            peak = std::max(peak, peakOf(l));
        }
        return peak;
    };
    const float plain = hear(0);
    REQUIRE(plain > 0.05f);

    DrumKit k;
    REQUIRE(s.drumKit(t, 0, k));
    DrumPad pad = k.pads[0];
    pad.effects = {{"gain", "0.5", "", "", "", false}};
    std::string error;
    REQUIRE_MESSAGE(s.setDrumPad(t, 0, 0, pad, error), error);
    CHECK(s.pads(t, 0)[0].error.empty());
    const float half = hear(0);
    CHECK(half < plain * 0.7f);

    // The effect's knob is a parameter of the slot, and another kit edit leaves it where it was set.
    REQUIRE_MESSAGE(s.setParameter(t, 0, "p1.fx1.gain", 0.25f, error), error);
    CHECK(hear(0) == doctest::Approx(half * 0.5f).epsilon(0.08));
    REQUIRE(s.drumKit(t, 0, k));
    REQUIRE(k.pads[0].effects.size() == 1);
    pad = k.pads[1];
    pad.name = "Other";
    REQUIRE_MESSAGE(s.setDrumPad(t, 0, 1, pad, error), error);
    CHECK(hear(0) == doctest::Approx(half * 0.5f).epsilon(0.08));

    // An effect nothing can load is the pad's error.
    REQUIRE(s.drumKit(t, 0, k));
    pad = k.pads[2];
    pad.effects = {{"nowhere", "", "", "", "", false}};
    REQUIRE_MESSAGE(s.setDrumPad(t, 0, 2, pad, error), error);
    CHECK(s.pads(t, 0)[2].error.find("effect 1") == 0);
    REQUIRE(s.undo());
    CHECK(s.pads(t, 0)[2].error.empty());

    // Saved and opened again, the pad still goes through its effect at the value set.
    const std::string saved = s.toJson();
    Session again;
    again.prepare(kRate, 256, 0, 2);
    again.registerSlotLoader("gain", [](const SlotSpec& spec2, double, int) {
        SlotLoadResult r;
        r.processor = std::make_unique<PadGain>(static_cast<float>(std::atof(spec2.name.c_str())));
        return r;
    }, true);
    REQUIRE_MESSAGE(again.loadJson(saved, "", error), error);
    DrumKit k2;
    REQUIRE(again.drumKit(again.state().tracks.back().id, 0, k2));
    CHECK(k2.pads[0].effects.size() == 1);
}

TEST_CASE("notes with a chance play some of the time, and their note offs go with them") {
    Clip c;
    c.length = 64.0;
    for (int i = 0; i < 64; ++i) c.notes.push_back({static_cast<double>(i), 0.25, 36, 0.8f, 0.5f});
    c.notes.push_back({0.5, 0.25, 38, 0.8f, 1.0f});
    auto set = ClipSet::build({c}, Groove{});
    int chanced = 0;
    for (const auto& e : set->events)
        if (e.status == 0x90 && e.chance < 255) ++chanced;
    CHECK(chanced == 64);
    CHECK(set->events.size() == 130);
}

}  // TEST_SUITE

TEST_SUITE("drums") {

TEST_CASE("a clip on a drum rack plays its pads; chance 0 never plays") {
    Session s;
    s.prepare(kRate, 512, 0, 2);
    const std::string t = s.addTrack(TrackKind::Midi, "Beat");
    SlotSpec spec;
    spec.kind = "drums";
    spec.code = "tiny";
    REQUIRE(s.setSlot(t, 0, spec));
    std::vector<ClipNote> notes;
    for (int i = 0; i < 4; ++i) notes.push_back({static_cast<double>(i), 0.25, 36, 0.9f, 1.0f});
    for (int i = 0; i < 4; ++i) notes.push_back({i + 0.5, 0.25, 38, 0.9f, 0.0f});
    REQUIRE_FALSE(s.addMidiClip(t, 0.0, 4.0, notes).empty());
    std::vector<float> l(512), r(512);
    float* out[2] = {l.data(), r.data()};
    for (int b = 0; b < 10; ++b) {  // the synth the track started with fades out
        s.process(nullptr, 0, out, 2, 512);
        s.idle();
    }
    s.play();
    for (int b = 0; b < 300; ++b) {  // over 3 seconds: four beats at any starting tempo
        s.process(nullptr, 0, out, 2, 512);
        s.idle();
    }
    const auto pads = s.pads(t, 0);
    CHECK(pads[0].hits == 4);
    CHECK(pads[2].hits == 0);
}

}  // TEST_SUITE

TEST_SUITE("drums") {
TEST_CASE("saved drum tracks open as trigger tracks with the Drum Machine") {
    Session s;
    std::string error;
    const std::string project = R"({
      "format": "signalbox-project", "version": 1,
      "clocks": [{"id": "A", "bpm": 120, "meter": [4, 4]}],
      "tracks": [
        {"id": "d1", "name": "Old drums", "kind": "midi", "clock": "A",
         "slots": [{"slot": 0, "kind": "faust", "name": "Drums", "path": "/Applications/Signalbox.app/modules/instruments/drums.dsp"}]},
        {"id": "d2", "name": "Rack drums", "kind": "drums", "clock": "A",
         "slots": [{"slot": 0, "kind": "drums", "name": "Drum Machine", "code": "punch"}]},
        {"id": "m1", "name": "Lead", "kind": "midi", "clock": "A",
         "slots": [{"slot": 0, "kind": "faust", "name": "Pluck", "path": "/x/modules/instruments/pluck.dsp"}]}
      ]})";
    REQUIRE_MESSAGE(s.loadJson(project, {}, error), error);
    const auto& tracks = s.state().tracks;
    REQUIRE(tracks.size() == 3);
    CHECK(tracks[0].kind == "trigger");
    CHECK(tracks[0].slots[0].spec.kind == "drums");
    CHECK(tracks[0].slots[0].spec.code == "boom");
    CHECK(tracks[0].editor == "triggers");
    CHECK(tracks[1].kind == "trigger");
    CHECK(tracks[1].slots[0].spec.code == "punch");  // its kit stays
    CHECK(tracks[2].kind == "midi");  // other instruments are left alone
    CHECK(tracks[2].slots[0].spec.kind == "faust");
}
}  // TEST_SUITE

TEST_SUITE("drums") {
TEST_CASE("trigger lanes run low to high unless the track keeps its own order") {
    using signalbox::orderLanes;
    // The screenshot's case: pads in pad order put Cowbell (G#3) before Low tom (A2).
    const std::vector<int> pads = {36, 37, 38, 39, 42, 46, 49, 56, 45, 47, 50};
    CHECK(orderLanes(pads, {}) == std::vector<int>{36, 37, 38, 39, 42, 45, 46, 47, 49, 50, 56});
    CHECK(orderLanes({40, 36, 40, 38}, {}) == std::vector<int>{36, 38, 40});  // each note once

    // A saved order wins; notes it lists that are not lanes are dropped.
    CHECK(orderLanes({36, 38, 42}, {42, 36, 99, 38}) == std::vector<int>{42, 36, 38});
    // A lane the saved order doesn't know goes in by note.
    CHECK(orderLanes({36, 38, 42, 40}, {36, 42, 38}) == std::vector<int>{36, 40, 42, 38});
    CHECK(orderLanes({36, 38, 50}, {38, 36}) == std::vector<int>{38, 36, 50});
    CHECK(orderLanes({30, 36, 38}, {38, 36}) == std::vector<int>{30, 38, 36});
}

TEST_CASE("moving a lane") {
    using signalbox::moveLane;
    const std::vector<int> order = {36, 38, 42, 46};
    CHECK(moveLane(order, 3, 0) == std::vector<int>{46, 36, 38, 42});
    CHECK(moveLane(order, 0, 2) == std::vector<int>{38, 42, 36, 46});
    CHECK(moveLane(order, 1, 9) == std::vector<int>{36, 42, 46, 38});  // past the end: last
    CHECK(moveLane(order, 5, 0) == order);
    CHECK(signalbox::isNoteOrder(order));
    CHECK_FALSE(signalbox::isNoteOrder(moveLane(order, 3, 0)));
}
}  // TEST_SUITE
