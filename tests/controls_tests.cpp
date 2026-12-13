// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Mixer strips as control surfaces: controls with units, VCA and link
// groups, MIDI learn, meters and loudness.

#include <cmath>
#include <doctest/doctest.h>
#include <vector>

#include "signalbox/Instruments.h"
#include "signalbox/Loudness.h"
#include "signalbox/Session.h"
#include "signalbox/Slot.h"

using namespace signalbox;

namespace {

const ControlInfo* find(const std::vector<ControlInfo>& list, const std::string& id) {
    for (const auto& c : list)
        if (c.spec.id == id) return &c;
    return nullptr;
}

// Runs a session for `seconds` with the transport playing.
void run(Session& s, double seconds) {
    std::vector<float> a(256), b(256);
    float* out[2] = {a.data(), b.data()};
    for (int done = 0; done < static_cast<int>(seconds * 48000.0); done += 256) {
        s.process(nullptr, 0, out, 2, 256);
        s.idle();
    }
}

std::vector<float> sine(double hz, double seconds, float amp) {
    std::vector<float> v(static_cast<size_t>(seconds * 48000.0));
    for (size_t i = 0; i < v.size(); ++i) v[i] = amp * static_cast<float>(std::sin(2.0 * 3.14159265358979 * hz * i / 48000.0));
    return v;
}

// An effect that multiplies by a constant, and counts its blocks.
struct Scale final : Processor {
    explicit Scale(float k) : k_(k) {}
    void prepare(double, int) override {}
    void process(float* const* audio, int channels, int frames, std::span<const MidiEvent>, const TimeInfo&) override {
        ++blocks;
        for (int c = 0; c < channels; ++c)
            for (int i = 0; i < frames; ++i) audio[c][i] *= k_;
    }
    const char* name() const override { return "scale"; }
    float k_;
    int blocks = 0;
};

// An instrument that remembers the MIDI it gets.
struct Spy final : Processor {
    void prepare(double, int) override {}
    void process(float* const*, int, int, std::span<const MidiEvent> midi, const TimeInfo&) override {
        for (const auto& m : midi) events.push_back(m);
    }
    bool isInstrument() const override { return true; }
    std::vector<MidiEvent> events;
};

void registerScale(Session& s) {
    s.registerSlotLoader("scale", [](const SlotSpec& spec, double, int) {
        SlotLoadResult r;
        r.processor = std::make_unique<Scale>(static_cast<float>(std::atof(spec.name.c_str())));
        return r;
    }, true);
}

}  // namespace

TEST_SUITE("controls") {

TEST_CASE("a slot can be bypassed and mixed wet/dry, gliding between") {
    Slot slot;
    slot.prepare(48000.0, 256, 2);
    auto owned = std::make_unique<Scale>(0.0f);
    Scale* scale = owned.get();
    REQUIRE(slot.requestSwap(std::move(owned), 0.0));
    std::vector<float> l(256), r(256);
    float* audio[2] = {l.data(), r.data()};
    auto block = [&] {
        std::fill(l.begin(), l.end(), 1.0f);
        std::fill(r.begin(), r.end(), 1.0f);
        slot.process(audio, 2, 256, {}, {});
        return l[255];
    };
    CHECK(block() == doctest::Approx(0.0f));  // fully wet: the effect's silence
    slot.setMix(0.25f);
    block();
    for (int i = 0; i < 4; ++i) block();  // 10 ms glide
    CHECK(block() == doctest::Approx(0.75f));
    // The glide has no steps: one block in, the output moves by at most ~1/480 a sample.
    slot.setMix(1.0f);
    block();
    float worst = 0.0f;
    for (int i = 1; i < 256; ++i) worst = std::max(worst, std::abs(l[static_cast<size_t>(i)] - l[static_cast<size_t>(i - 1)]));
    CHECK(worst < 0.003f);
    for (int i = 0; i < 4; ++i) block();
    slot.setBypass(true);
    for (int i = 0; i < 5; ++i) block();
    const int before = scale->blocks;
    CHECK(block() == doctest::Approx(1.0f));  // passes through untouched
    CHECK(scale->blocks == before);           // and the effect no longer runs
}

TEST_CASE("the device chain: bypass, mix and moving slots, saved and undoable") {
    Session s;
    registerScale(s);
    s.prepare(48000.0, 256, 0, 2);
    std::string error;
    REQUIRE(s.setSlot("t2", 1, {"scale", "0", "", "", ""}));
    REQUIRE(s.setSlot("t2", 2, {"scale", "0.5", "", "", ""}));
    REQUIRE(s.setSlotBypass("t2", 1, true, error));
    REQUIRE(s.setSlotMix("t2", 2, 0.25f, error));
    StripInfo info;
    REQUIRE(s.stripInfo("t2", info));
    REQUIRE(info.slotBypass.size() == 5);
    CHECK(info.slotBypass[1]);
    CHECK(info.slotMix[2] == doctest::Approx(0.25f));
    CHECK_FALSE(s.setSlotBypass("t2", 9, true, error));
    CHECK_FALSE(s.setSlotMix("nope", 1, 0.5f, error));

    // As controls: pin bypass and mix knobs; mix moves through setControl.
    ControlSpec by;
    by.target = "bypass:1";
    REQUIRE_MESSAGE(s.pinControl("t2", by, error), error);
    ControlSpec mx;
    mx.target = "mix:2";
    REQUIRE_MESSAGE(s.pinControl("t2", mx, error), error);
    CHECK(find(s.controls("t2"), "bypass:1")->spec.kind == "toggle");
    CHECK(find(s.controls("t2"), "bypass:1")->value == doctest::Approx(1.0f));
    CHECK(s.setControl("t2", "mix:2", 0.5f, error));
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.slotMix[2] == doctest::Approx(0.5f));
    REQUIRE(s.undo());
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.slotMix[2] == doctest::Approx(0.25f));

    // Move slot 1 after slot 2: contents, bypass, mix and pinned controls follow.
    REQUIRE_MESSAGE(s.moveSlot("t2", 1, 2, error), error);
    auto slots = s.state().tracks[1].slots;
    CHECK(slots[1].spec.name == "0.5");
    CHECK(slots[2].spec.name == "0");
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.slotBypass[2]);
    CHECK_FALSE(info.slotBypass[1]);
    CHECK(info.slotMix[1] == doctest::Approx(0.25f));
    CHECK(find(s.controls("t2"), "bypass:2"));
    CHECK(find(s.controls("t2"), "mix:1"));
    CHECK_FALSE(s.moveSlot("t2", 0, 2, error));  // the instrument stays first

    // Saved with the project.
    Session s2;
    registerScale(s2);
    s2.prepare(48000.0, 256, 0, 2);
    REQUIRE(s2.loadJson(s.toJson(), "", error));
    REQUIRE(s2.stripInfo("t2", info));
    CHECK(info.slotBypass[2]);
    CHECK(info.slotMix[1] == doctest::Approx(0.25f));

    // Undo puts the order back.
    REQUIRE(s.undo());
    slots = s.state().tracks[1].slots;
    CHECK(slots[1].spec.name == "0");
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.slotBypass[1]);
}

// An effect that listens to a sidechain key: it remembers every key sample it
// was handed, and turns its own audio down while the key is loud.
struct Ducker final : Processor {
    void prepare(double, int) override {}
    bool takesSidechain() const override { return true; }
    void setSidechain(const float* const* key, int channels) override {
        key_ = channels > 0 ? key : nullptr;
    }
    void process(float* const* audio, int channels, int frames, std::span<const MidiEvent>, const TimeInfo&) override {
        for (int i = 0; i < frames; ++i) {
            const float k = key_ ? key_[0][i] : 0.0f;
            heard.push_back(k);
            keyed = keyed || key_;
            for (int c = 0; c < channels; ++c) audio[c][i] *= std::abs(k) > 0.001f ? 0.0f : 1.0f;
        }
    }
    const char* name() const override { return "ducker"; }
    const float* const* key_ = nullptr;
    std::vector<float> heard;
    bool keyed = false;
};

// An effect that remembers the audio passing through it.
struct Tap final : Processor {
    void prepare(double, int) override {}
    void process(float* const* audio, int, int frames, std::span<const MidiEvent>, const TimeInfo&) override {
        for (int i = 0; i < frames; ++i) seen.push_back(audio[0][i]);
    }
    std::vector<float> seen;
};

TEST_CASE("sidechain: a device can listen to a hardware input, such as a talk microphone") {
    Session s;
    Ducker* ducker = nullptr;
    s.registerSlotLoader("ducker", [&](const SlotSpec&, double, int) {
        SlotLoadResult r;
        auto p = std::make_unique<Ducker>();
        ducker = p.get();
        r.processor = std::move(p);
        return r;
    }, true);
    s.prepare(48000.0, 256, 2, 2);
    std::string error;
    REQUIRE(s.setSlot("t1", 1, {"ducker", "", "", "", ""}));
    REQUIRE(ducker);
    REQUIRE_MESSAGE(s.setSlotSidechain("t1", 1, "in:2", error), error);
    StripInfo info;
    REQUIRE(s.stripInfo("t1", info));
    CHECK(info.slotSidechain[1] == "in:2");

    // Input 1 is silent, input 2 carries a ramp: the device hears input 2, sample for sample.
    std::vector<float> in1(256, 0.0f), in2(256), l(256), r(256);
    const float* ins[2] = {in1.data(), in2.data()};
    float* outs[2] = {l.data(), r.data()};
    std::vector<float> sent;
    for (int b = 0; b < 8; ++b) {
        for (int i = 0; i < 256; ++i) in2[static_cast<size_t>(i)] = static_cast<float>(b * 256 + i + 1) / 4096.0f;
        if (b >= 4) sent.insert(sent.end(), in2.begin(), in2.end());
        if (b == 4) ducker->heard.clear();
        s.process(ins, 2, outs, 2, 256);
    }
    CHECK(ducker->keyed);
    CHECK(ducker->heard == sent);

    // An input the device does not have is silence, not a crash.
    REQUIRE_MESSAGE(s.setSlotSidechain("t1", 1, "in:7", error), error);
    for (int b = 0; b < 4; ++b) s.process(ins, 2, outs, 2, 256);
    ducker->heard.clear();
    s.process(ins, 2, outs, 2, 256);
    REQUIRE(ducker->heard.size() == 256);
    CHECK(std::all_of(ducker->heard.begin(), ducker->heard.end(), [](float v) { return v == 0.0f; }));

    // Groups can listen to an input too; names that are not inputs are refused.
    REQUIRE_MESSAGE(s.setSlotSidechain("main", 0, "in:1", error), error);
    CHECK_FALSE(s.setSlotSidechain("t1", 1, "in:0", error));
    CHECK_FALSE(s.setSlotSidechain("t1", 1, "in:33", error));
    CHECK_FALSE(s.setSlotSidechain("t1", 1, "in:x", error));
    CHECK(error.find("in:1") != std::string::npos);
    CHECK(Session::keyInput("in:12") == 12);
    CHECK(Session::keyInput("t2") == 0);

    // It is saved with the project.
    Session s2;
    s2.registerSlotLoader("ducker", [](const SlotSpec&, double, int) {
        SlotLoadResult r;
        r.processor = std::make_unique<Ducker>();
        return r;
    }, true);
    s2.prepare(48000.0, 256, 2, 2);
    REQUIRE(s2.loadJson(s.toJson(), "", error));
    REQUIRE(s2.stripInfo("t1", info));
    CHECK(info.slotSidechain[1] == "in:7");
}

TEST_CASE("sidechain: a device can listen to a group, hearing it after the group's effects") {
    Session s;
    std::vector<Ducker*> duckers;
    s.registerSlotLoader("ducker", [&](const SlotSpec&, double, int) {
        SlotLoadResult r;
        auto p = std::make_unique<Ducker>();
        duckers.push_back(p.get());
        r.processor = std::move(p);
        return r;
    }, true);
    s.prepare(48000.0, 256, 2, 2);
    std::string error;
    // t1 plays its input into a group of its own; t2 and the Main group listen to that group.
    const std::string drums = s.addGroup("Drums", "sum", {"t1"}, error);
    REQUIRE(!drums.empty());
    REQUIRE(s.setSlot("t2", 1, {"ducker", "", "", "", ""}));
    REQUIRE(duckers.size() == 1);
    Ducker* onTrack = duckers[0];
    REQUIRE_MESSAGE(s.setSlotSidechain("t2", 1, drums, error), error);
    StripInfo info;
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.slotSidechain[1] == drums);

    REQUIRE(s.setInput("t1", 0, -1, false));
    REQUIRE(s.setMonitor("t1", MonitorMode::On));

    std::vector<float> in1(256), l(256), r(256);
    const float* ins[1] = {in1.data()};
    float* outs[2] = {l.data(), r.data()};
    std::vector<float> sent;
    for (int b = 0; b < 8; ++b) {
        for (int i = 0; i < 256; ++i) in1[static_cast<size_t>(i)] = static_cast<float>(b * 256 + i + 1) / 4096.0f;
        // The track hears the group's last block: one block late.
        if (b >= 3 && b < 7) sent.insert(sent.end(), in1.begin(), in1.end());
        if (b == 4) onTrack->heard.clear();
        s.process(ins, 1, outs, 2, 256);
    }
    CHECK(onTrack->keyed);
    REQUIRE(onTrack->heard.size() == sent.size());
    // What reaches the group has been through t1's fader and pan, so it is the
    // same ramp at one steady level.
    const float level = onTrack->heard[0] / sent[0];
    CHECK(level > 0.5f);
    float worst = 0.0f;
    for (size_t i = 0; i < sent.size(); ++i) worst = std::max(worst, std::abs(onTrack->heard[i] - sent[i] * level));
    CHECK(worst < 1e-5f);

    // A group cannot listen to itself, and a VCA group has no audio to offer.
    CHECK_FALSE(s.setSlotSidechain(drums, 0, drums, error));
    const std::string vca = s.addGroup("Faders", "vca", {}, error);
    REQUIRE(!vca.empty());
    CHECK_FALSE(s.setSlotSidechain("t2", 1, vca, error));
    CHECK(error.find("VCA") != std::string::npos);

    // Removing the group disconnects what listened to it; undo brings both back.
    REQUIRE(s.removeGroup(drums));
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.slotSidechain[1].empty());
    for (int b = 0; b < 4; ++b) s.process(ins, 1, outs, 2, 256);
    REQUIRE(s.undo());
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.slotSidechain[1] == drums);
    for (int b = 0; b < 4; ++b) s.process(ins, 1, outs, 2, 256);
}

TEST_CASE("sidechain: a device hears another track's signal, block for block, whatever the track order") {
    Session s;
    Ducker* ducker = nullptr;
    Tap* tap = nullptr;
    s.registerSlotLoader("ducker", [&](const SlotSpec&, double, int) {
        SlotLoadResult r;
        auto p = std::make_unique<Ducker>();
        ducker = p.get();
        r.processor = std::move(p);
        return r;
    }, true);
    s.registerSlotLoader("tap", [&](const SlotSpec&, double, int) {
        SlotLoadResult r;
        auto p = std::make_unique<Tap>();
        tap = p.get();
        r.processor = std::move(p);
        return r;
    }, true);
    registerScale(s);
    s.prepare(48000.0, 256, 0, 2);
    std::string error;
    // t1 comes first in the track list and listens to t2, which comes after it.
    REQUIRE(s.setSlot("t1", 1, {"ducker", "", "", "", ""}));
    REQUIRE(s.setSlot("t2", 1, {"tap", "", "", "", ""}));
    s.addMidiClip("t2", 0.0, 8.0, {{0.0, 8.0, 60, 1.0f}});
    REQUIRE(ducker);
    REQUIRE(tap);

    StripInfo info;
    REQUIRE(s.stripInfo("t1", info));
    REQUIRE(info.slotTakesSidechain.size() == 5);
    CHECK(info.slotTakesSidechain[1]);
    CHECK_FALSE(info.slotTakesSidechain[0]);
    CHECK(info.slotSidechain[1].empty());

    // No key connected: the device is told so and the track plays as before.
    s.play();
    run(s, 0.25);
    CHECK_FALSE(ducker->keyed);

    REQUIRE_MESSAGE(s.setSlotSidechain("t1", 1, "t2", error), error);
    REQUIRE(s.stripInfo("t1", info));
    CHECK(info.slotSidechain[1] == "t2");
    ducker->heard.clear();
    tap->seen.clear();
    run(s, 0.5);
    CHECK(ducker->keyed);
    // What the ducker heard is t2's audio of the very same blocks.
    REQUIRE(ducker->heard.size() == tap->seen.size());
    float loudest = 0.0f;
    bool same = true;
    for (size_t i = 0; i < tap->seen.size(); ++i) {
        loudest = std::max(loudest, std::abs(tap->seen[i]));
        same = same && ducker->heard[i] == tap->seen[i];
    }
    CHECK(loudest > 0.01f);
    CHECK(same);

    // The key is taken before the fader: a muted source still keys.
    REQUIRE(s.setControl("t2", "mute", 1.0f, error));
    ducker->heard.clear();
    run(s, 0.25);
    loudest = 0.0f;
    for (float v : ducker->heard) loudest = std::max(loudest, std::abs(v));
    CHECK(loudest > 0.01f);

    // Refused: itself, a track that is not there, and a loop.
    CHECK_FALSE(s.setSlotSidechain("t1", 1, "t1", error));
    CHECK_FALSE(s.setSlotSidechain("t1", 1, "nope", error));
    CHECK_FALSE(s.setSlotSidechain("t2", 2, "t1", error));
    CHECK(error.find("loop") != std::string::npos);

    // Groups can listen too.
    REQUIRE_MESSAGE(s.setSlotSidechain("main", 0, "t2", error), error);
    REQUIRE(s.stripInfo("main", info));
    CHECK(info.slotSidechain[0] == "t2");

    // The key follows its slot when slots move, and is saved with the project.
    REQUIRE(s.setSlot("t1", 2, {"scale", "1", "", "", ""}));
    REQUIRE_MESSAGE(s.moveSlot("t1", 1, 2, error), error);
    REQUIRE(s.stripInfo("t1", info));
    CHECK(info.slotSidechain[2] == "t2");
    CHECK(info.slotSidechain[1].empty());
    Session s2;
    s2.registerSlotLoader("ducker", [](const SlotSpec&, double, int) {
        SlotLoadResult r;
        r.processor = std::make_unique<Ducker>();
        return r;
    }, true);
    s2.registerSlotLoader("tap", [](const SlotSpec&, double, int) {
        SlotLoadResult r;
        r.processor = std::make_unique<Tap>();
        return r;
    }, true);
    registerScale(s2);
    s2.prepare(48000.0, 256, 0, 2);
    REQUIRE(s2.loadJson(s.toJson(), "", error));
    REQUIRE(s2.stripInfo("t1", info));
    CHECK(info.slotSidechain[2] == "t2");
    CHECK(info.slotTakesSidechain[2]);

    // Undo disconnects, redo connects again.
    REQUIRE(s.undo());  // the move
    REQUIRE(s.stripInfo("t1", info));
    CHECK(info.slotSidechain[1] == "t2");

    // Removing the source disconnects everything that listened to it.
    REQUIRE(s.removeTrack("t2"));
    REQUIRE(s.stripInfo("t1", info));
    CHECK(info.slotSidechain[1].empty());
    REQUIRE(s.stripInfo("main", info));
    CHECK(info.slotSidechain[0].empty());
    run(s, 0.1);  // and nothing reads the track that is gone
}

TEST_CASE("loudness matches the BS.1770 reference tones") {
    // A 997 Hz sine at 0 dBFS in one channel reads -3.01 LUFS.
    Loudness l;
    l.prepare(48000.0);
    const auto tone = sine(997.0, 5.0, 1.0f);
    const std::vector<float> silence(tone.size(), 0.0f);
    for (size_t i = 0; i < tone.size(); i += 512) {
        const int n = static_cast<int>(std::min<size_t>(512, tone.size() - i));
        l.process(tone.data() + i, silence.data() + i, n);
    }
    CHECK(l.momentary() == doctest::Approx(-3.01f).epsilon(0.005));
    CHECK(l.shortTerm() == doctest::Approx(-3.01f).epsilon(0.005));
    CHECK(l.integrated() == doctest::Approx(-3.01f).epsilon(0.01));
    CHECK(l.maxPeakDb() == doctest::Approx(0.0f).epsilon(0.01));

    // Integrated gating: 10 s at -20 LUFS then 10 s of near silence stays at -20.
    Loudness g;
    g.prepare(48000.0);
    // (Mono: the same buffer for both sides counts once.) A sine of peak A
    // reads -3.01 + 20 log10(A) LUFS, so 0.1 reads -23.01.
    const auto loud = sine(997.0, 10.0, 0.1f);
    const auto quiet = sine(997.0, 10.0, 0.0001f);
    for (const auto* part : {&loud, &quiet})
        for (size_t i = 0; i < part->size(); i += 480) g.process(part->data() + i, part->data() + i, 480);
    CHECK(std::abs(g.integrated() - (-23.01f)) < 0.15f);
    CHECK(g.shortTerm() < -60.0f);  // the last 3 s were quiet
}

namespace {
// Feeds two channels to a meter in 512-frame blocks.
void feed(Loudness& l, const std::vector<float>& left, const std::vector<float>& right) {
    for (size_t i = 0; i < left.size(); i += 512) {
        const int n = static_cast<int>(std::min<size_t>(512, left.size() - i));
        l.process(left.data() + i, right.data() + i, n);
    }
}
std::vector<float> sineAt(double hz, double seconds, float amp, double phase, double rate = 48000.0) {
    std::vector<float> v(static_cast<size_t>(seconds * rate));
    for (size_t i = 0; i < v.size(); ++i)
        v[i] = amp * static_cast<float>(std::sin(2.0 * 3.14159265358979323846 * hz * i / rate + phase));
    return v;
}
}  // namespace

TEST_CASE("true peak finds the peaks between samples") {
    // A sine at a quarter of the sample rate, 45 degrees off: every sample
    // lands at 0.707 of the real peak (-3.01 dB), the true peak is 0 dBTP.
    for (double rate : {44100.0, 48000.0, 96000.0}) {
        Loudness l;
        l.prepare(rate);
        const auto x = sineAt(rate / 4.0, 1.0, 1.0f, 3.14159265358979323846 / 4.0, rate);
        feed(l, x, x);
        CHECK(l.maxPeakDb() == doctest::Approx(-3.01f).epsilon(0.01));
        CHECK(std::abs(l.maxTruePeakDb()) < 0.3f);
        CHECK(l.truePeakDb() > -1.0f);  // held while it lasts
    }
    // An ordinary tone: true peak and sample peak agree.
    Loudness l;
    l.prepare(48000.0);
    const auto x = sineAt(997.0, 1.0, 0.5f, 0.3);
    feed(l, x, x);
    CHECK(l.oversampling() == 4);
    CHECK(std::abs(l.maxTruePeakDb() - l.maxPeakDb()) < 0.1f);
    // It falls once the signal stops.
    const std::vector<float> silence(48000, 0.0f);
    feed(l, silence, silence);
    CHECK(l.truePeakDb() < -20.0f);
    CHECK(l.maxTruePeakDb() > -7.0f);  // the maximum stays until a reset
    l.reset();
    feed(l, silence, silence);
    CHECK(l.maxTruePeakDb() == Loudness::kSilence);
}

TEST_CASE("loudness range follows EBU Tech 3342") {
    // 20 s at -20 LUFS then 20 s at -30 LUFS reads an LRA of 10 LU (test signal 1).
    // Mono (the same buffer for both sides) at peak A reads -3.01 + 20 log10(A).
    auto at = [](float lufs) { return static_cast<float>(std::pow(10.0, (lufs + 3.01) / 20.0)); };
    Loudness l;
    l.prepare(48000.0);
    const auto a = sine(1000.0, 20.0, at(-20.0f));
    const auto b = sine(1000.0, 20.0, at(-30.0f));
    for (const auto* part : {&a, &b})
        for (size_t i = 0; i < part->size(); i += 512) {
            const int n = static_cast<int>(std::min<size_t>(512, part->size() - i));
            l.process(part->data() + i, part->data() + i, n);
        }
    CHECK(std::abs(l.range() - 10.0f) < 1.0f);
    CHECK(l.maxShortTerm() == doctest::Approx(-20.0f).epsilon(0.01));
    CHECK(l.shortTerm() == doctest::Approx(-30.0f).epsilon(0.01));
    // A steady tone has no range.
    Loudness steady;
    steady.prepare(48000.0);
    feed(steady, a, a);
    CHECK(steady.range() < 0.5f);
}

TEST_CASE("correlation, width and balance describe the stereo image") {
    auto measure = [](const std::vector<float>& left, const std::vector<float>& right) {
        Loudness l;
        l.prepare(48000.0);
        feed(l, left, right);
        return std::array<float, 3>{l.correlation(), l.width(), l.balance()};
    };
    const auto x = sineAt(440.0, 1.0, 0.5f, 0.0);
    auto inverted = x;
    for (auto& v : inverted) v = -v;
    const auto other = sineAt(1234.5, 1.0, 0.5f, 0.0);
    const auto quieter = sineAt(440.0, 1.0, 0.25f, 0.0);
    const std::vector<float> silence(x.size(), 0.0f);

    auto same = measure(x, x);
    CHECK(same[0] == doctest::Approx(1.0f).epsilon(0.001));
    CHECK(same[1] == doctest::Approx(0.0f).epsilon(0.001));
    CHECK(same[2] == doctest::Approx(0.0f).epsilon(0.01));
    auto opposite = measure(x, inverted);
    CHECK(opposite[0] == doctest::Approx(-1.0f).epsilon(0.001));
    CHECK(opposite[1] == doctest::Approx(1.0f).epsilon(0.001));
    auto unrelated = measure(x, other);
    CHECK(std::abs(unrelated[0]) < 0.05f);
    CHECK(std::abs(unrelated[1] - 0.5f) < 0.05f);
    auto leftHeavy = measure(x, quieter);
    CHECK(leftHeavy[2] == doctest::Approx(6.02f).epsilon(0.01));
    auto nothing = measure(silence, silence);
    CHECK(nothing[0] == 0.0f);
}

TEST_CASE("tracks, buses and master have controls with units") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    auto c = s.controls("t2");
    REQUIRE(find(c, "gain"));
    CHECK(find(c, "gain")->spec.unit == "dB");
    CHECK(find(c, "gain")->spec.main);
    CHECK(find(c, "pan"));
    CHECK(find(c, "solo"));
    CHECK_FALSE(find(c, "send:0"));
    const std::string bus = s.addBus("Verb");
    REQUIRE(s.setSend("t2", 0, bus, 0.5f, false));
    c = s.controls("t2");
    REQUIRE(find(c, "send:0"));
    CHECK(find(c, "send:0")->spec.label == "Send Verb");
    CHECK(find(c, "send:0")->value == doctest::Approx(0.5f));
    CHECK_FALSE(find(s.controls("master"), "solo"));

    std::string error;
    CHECK(s.setControl("t2", "gain", 0.5f, error));
    CHECK(s.state().tracks[1].gain == doctest::Approx(0.5f));
    CHECK(s.setControl("t2", "gain", 99.0f, error));  // clamped
    CHECK(s.state().tracks[1].gain == doctest::Approx(4.0f));
    CHECK(s.setControl("t2", "mute", 0.7f, error));  // toggles snap
    CHECK(s.state().tracks[1].muted);
    CHECK(s.setControl(bus, "pan", -0.5f, error));
    CHECK(s.buses()[1].pan == doctest::Approx(-0.5f));
    CHECK_FALSE(s.setControl("t2", "wobble", 1.0f, error));
    CHECK_FALSE(s.setControl("nope", "gain", 1.0f, error));

    // Undo takes back one control move at a time.
    REQUIRE(s.undo());  // bus pan
    CHECK(s.buses()[1].pan == doctest::Approx(0.0f));
}

TEST_CASE("any parameter can be pinned to a strip as a knob") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    std::string error;
    ControlSpec spec;
    spec.target = "param:0:tone";
    REQUIRE_MESSAGE(s.pinControl("t2", spec, error), error);
    const auto c = s.controls("t2");
    const auto* tone = find(c, "param:0:tone");
    REQUIRE(tone);
    CHECK(tone->source == "pinned");
    CHECK(tone->spec.label == "Tone");
    CHECK(tone->value == doctest::Approx(0.25f));
    CHECK(s.setControl("t2", "param:0:tone", 0.9f, error));
    CHECK(s.parameters("t2", 0)[0].value == doctest::Approx(0.9f));
    spec.target = "param:0:nope";
    CHECK_FALSE(s.pinControl("t2", spec, error));

    // Pinned controls are saved with the project.
    Session s2;
    s2.prepare(48000.0, 256, 0, 2);
    REQUIRE(s2.loadJson(s.toJson(), "", error));
    CHECK(find(s2.controls("t2"), "param:0:tone"));
    CHECK(s2.unpinControl("t2", "param:0:tone"));
    CHECK_FALSE(find(s2.controls("t2"), "param:0:tone"));
}

TEST_CASE("an extension track declares its own controls and gets their values") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    std::vector<std::pair<std::string, float>> seen;
    s.setControlHook([&](const std::string& strip, const std::string& target, float v) {
        seen.emplace_back(strip + " " + target, v);
        return target != "port:dmx:locked";
    });
    ControlSpec intensity;
    intensity.id = "intensity";
    intensity.label = "Intensity";
    intensity.kind = "fader";
    intensity.unit = "%";
    intensity.min = 0;
    intensity.max = 100;
    intensity.target = "port:dmx:1";
    ControlSpec locked = intensity;
    locked.id = "locked";
    locked.kind = "knob";
    locked.target = "port:dmx:locked";
    std::string error;
    REQUIRE(s.declareControls("t1", {intensity, locked}, error));
    const auto c = s.controls("t1");
    REQUIRE(c.size() == 2);
    CHECK(c[0].spec.main);  // the first fader becomes the main one
    CHECK(c[0].source == "declared");
    CHECK(s.setControl("t1", "intensity", 75.0f, error));
    REQUIRE(seen.size() == 1);
    CHECK(seen[0].first == "t1 port:dmx:1");
    CHECK(seen[0].second == doctest::Approx(75.0f));
    CHECK(find(s.controls("t1"), "intensity")->value == doctest::Approx(75.0f));
    CHECK_FALSE(s.setControl("t1", "locked", 3.0f, error));  // the hook said no
    REQUIRE(s.undo());
    CHECK(find(s.controls("t1"), "intensity")->value == doctest::Approx(0.0f));
}

static GroupInfo groupOf(const Session& s, const std::string& id) {
    GroupInfo g;
    REQUIRE(s.group(id, g));
    return g;
}

TEST_CASE("VCA groups scale and mute their members; link groups move together") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    std::string error;
    const std::string vca = s.addGroup("Drums", "vca", {"t1", "t2"}, error);
    REQUIRE_MESSAGE(!vca.empty(), error);
    CHECK(s.groups().size() == 2);  // Main, and the new group inside it
    CHECK(groupOf(s, vca).output == "main");
    CHECK(groupOf(s, vca).members == std::vector<std::string>{"t1", "t2"});
    CHECK(find(s.controls(vca), "gain"));
    CHECK_FALSE(find(s.controls(vca), "pan"));
    CHECK(s.setControl(vca, "gain", 0.5f, error));
    CHECK(groupOf(s, vca).gain == doctest::Approx(0.5f));
    // The members keep their own faders.
    CHECK(s.state().tracks[0].gain == doctest::Approx(0.8f));

    // Audible: the synth through the VCA at 0 (muted) is silent.
    s.play();
    run(s, 0.2);
    CHECK(s.setControl(vca, "mute", 1.0f, error));
    run(s, 0.2);
    for (const auto& m : s.meters())
        if (m.id == "t2") CHECK(m.peak[0] < 0.05f);

    const std::string link = s.addGroup("", "link", {"t1", "t2"}, error);
    REQUIRE(!link.empty());
    CHECK(groupOf(s, link).output == vca);  // nested: where the members were
    CHECK(s.setControl("t1", "gain", 0.4f, error));  // half of 0.8
    CHECK(s.state().tracks[1].gain == doctest::Approx(0.4f));
    CHECK(s.setControl("t2", "solo", 1.0f, error));
    CHECK(s.state().tracks[0].solo);
    REQUIRE(s.undo());  // the solo, both tracks in one step
    CHECK_FALSE(s.state().tracks[0].solo);
    CHECK_FALSE(s.state().tracks[1].solo);

    // Saved and loaded.
    Session s2;
    s2.prepare(48000.0, 256, 0, 2);
    REQUIRE(s2.loadJson(s.toJson(), "", error));
    REQUIRE(s2.groups().size() == 3);
    CHECK(groupOf(s2, vca).muted);
    CHECK(groupOf(s2, link).link);
    CHECK(s2.removeGroup(vca));  // ungroups: the link group moves up into Main
    CHECK(s2.groups().size() == 2);
    CHECK(groupOf(s2, link).output == "main");
}

TEST_CASE("MIDI learn binds the next controller to a control") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    s.learnControl("t2", "gain");
    CHECK(s.learning().first == "t2");
    CHECK(s.handleMidiControl(1, 7, 10));  // learned, not moved
    CHECK(s.learning().first.empty());
    CHECK(find(s.controls("t2"), "gain")->learned == "ch1 cc7");
    CHECK(s.handleMidiControl(1, 7, 127));
    CHECK(s.state().tracks[1].gain == doctest::Approx(4.0f));
    CHECK(s.handleMidiControl(1, 7, 64));  // the middle of the travel is unity gain
    CHECK(s.state().tracks[1].gain == doctest::Approx(1.0f).epsilon(0.03));
    CHECK_FALSE(s.handleMidiControl(2, 7, 64));  // another channel
    CHECK(s.unlearnControl("t2", "gain"));
    CHECK_FALSE(s.handleMidiControl(1, 7, 0));
}

TEST_CASE("A pinned parameter takes its range, unit and middle, and a controller follows them") {
    struct Shaper final : Processor {
        float threshold = -18.0f, cutoff = 1000.0f;
        void prepare(double, int) override {}
        void process(float* const*, int, int, std::span<const MidiEvent>, const TimeInfo&) override {}
        std::vector<ParameterInfo> parameters() const override {
            ParameterInfo t{"threshold", "Threshold", -60.0f, 0.0f, -18.0f, {}};
            t.unit = "dB";
            ParameterInfo c{"cutoff", "Cutoff", 20.0f, 20000.0f, 1000.0f, {}};
            c.unit = "Hz";
            c.mid = 632.4555f;
            return {t, c};
        }
        void setParameter(int i, float v) override { (i == 0 ? threshold : cutoff) = v; }
        std::string parameterText(int i, float v) const override {
            return i == 0 ? (v <= -60.0f ? "off" : std::to_string(static_cast<int>(v)) + " dB") : std::string();
        }
    };
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    s.registerSlotLoader("shaper", [](const SlotSpec&, double, int) {
        SlotLoadResult l;
        l.processor = std::make_unique<Shaper>();
        return l;
    }, true);
    std::string error;
    REQUIRE(s.setSlot("t1", 1, {"shaper", "", "", "", ""}));
    const auto value = [&](const std::string& id) {
        for (const auto& p : s.parameters("t1", 1))
            if (p.info.id == id) return p.value;
        return -999.0f;
    };
    ControlSpec threshold;
    threshold.target = "param:1:threshold";
    REQUIRE_MESSAGE(s.pinControl("t1", threshold, error), error);
    ControlSpec cutoff;
    cutoff.target = "param:1:cutoff";
    REQUIRE_MESSAGE(s.pinControl("t1", cutoff, error), error);

    const auto* t = find(s.controls("t1"), "param:1:threshold");
    REQUIRE(t);
    CHECK(t->spec.min == -60.0f);
    CHECK_FALSE(t->spec.skewed());  // -1 inside the range is not a middle
    CHECK(t->spec.unit == "dB");
    CHECK(t->spec.plain);           // the value is the number of dB, not a gain to convert
    CHECK_FALSE(t->spec.gainInDb());
    const auto* fader = find(s.controls("t1"), "gain");
    REQUIRE(fader);
    CHECK(fader->spec.gainInDb());
    const auto* c = find(s.controls("t1"), "param:1:cutoff");
    REQUIRE(c);
    CHECK(c->spec.unit == "Hz");
    CHECK(c->spec.mid == doctest::Approx(632.4555f));

    // A value in the device's own words, when it has them; out of range stops at the end.
    CHECK(s.parameterText("t1", 1, "threshold", -24.0f) == "-24 dB");
    CHECK(s.parameterText("t1", 1, "threshold", -200.0f) == "off");
    CHECK(s.parameterText("t1", 1, "cutoff", 440.0f).empty());
    CHECK(s.parameterText("t1", 1, "nothing", 0.0f).empty());
    CHECK(s.parameterText("t1", 3, "threshold", 0.0f).empty());

    // Half way round a controller's knob is half way down the threshold, and
    // the geometric middle of the cutoff.
    s.learnControl("t1", "param:1:threshold");
    REQUIRE(s.handleMidiControl(1, 20, 0));
    s.learnControl("t1", "param:1:cutoff");
    REQUIRE(s.handleMidiControl(1, 21, 0));
    REQUIRE(s.handleMidiControl(1, 20, 64));
    CHECK(value("threshold") == doctest::Approx(-30.0f).epsilon(0.02));
    REQUIRE(s.handleMidiControl(1, 21, 64));
    CHECK(value("cutoff") == doctest::Approx(632.0f).epsilon(0.05));
    REQUIRE(s.handleMidiControl(1, 21, 127));
    CHECK(value("cutoff") == doctest::Approx(20000.0f));

    // Saved and loaded with the middle; a project from before, whose controls
    // have no "mid", stays even.
    Session s2;
    s2.prepare(48000.0, 256, 0, 2);
    s2.registerSlotLoader("shaper", [](const SlotSpec&, double, int) {
        SlotLoadResult l;
        l.processor = std::make_unique<Shaper>();
        return l;
    }, true);
    REQUIRE_MESSAGE(s2.loadJson(s.toJson(), "", error), error);
    CHECK(find(s2.controls("t1"), "param:1:cutoff")->spec.mid == doctest::Approx(632.4555f));
    CHECK_FALSE(find(s2.controls("t1"), "param:1:threshold")->spec.skewed());
}

TEST_CASE("Built-in devices say what their numbers are in") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    // The MIDI track's synth: a release in seconds that turns by ratio.
    bool found = false;
    for (const auto& p : s.parameters("t2", 0))
        if (p.info.id == "release") {
            found = true;
            CHECK(p.info.name == "Release");  // the unit is no longer part of the name
            CHECK(p.info.unit == "s");
            CHECK(p.info.skewed());
        }
    CHECK(found);
    // Pinned, the control takes the unit and the middle with it.
    std::string error;
    ControlSpec c;
    c.target = "param:0:release";
    REQUIRE_MESSAGE(s.pinControl("t2", c, error), error);
    const auto* pinned = find(s.controls("t2"), "param:0:release");
    REQUIRE(pinned);
    CHECK(pinned->spec.unit == "s");
    CHECK(pinned->spec.mid == doctest::Approx(0.15f));
}

TEST_CASE("Controls that follow a MIDI controller report where they stand") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    CHECK(s.midiControlPositions().empty());
    s.learnControl("t2", "gain");
    REQUIRE(s.handleMidiControl(3, 21, 0));
    s.learnControl("t2", "mute");
    REQUIRE(s.handleMidiControl(3, 22, 0));
    s.learnControl("t1", "gain");
    REQUIRE(s.handleOscControl("/fader", 0.0f));  // an OSC source is not a MIDI one

    const auto at = [&](int cc) {
        for (const auto& p : s.midiControlPositions())
            if (p.channel == 3 && p.cc == cc) return p.value;
        return -1;
    };
    REQUIRE(s.midiControlPositions().size() == 2);
    // What a controller sent is what comes back, at every step of its travel.
    for (int v = 0; v <= 127; ++v) {
        REQUIRE(s.handleMidiControl(3, 21, v));
        CHECK(at(21) == v);
    }
    // A change from somewhere else moves the fader: unity gain is the middle.
    std::string error;
    REQUIRE(s.setControl("t2", "gain", 1.0f, error));
    CHECK(at(21) == 64);
    REQUIRE(s.setControl("t2", "gain", 0.0f, error));
    CHECK(at(21) == 0);
    // A button is lit or dark.
    CHECK(at(22) == 0);
    REQUIRE(s.setControl("t2", "mute", 1.0f, error));
    CHECK(at(22) == 127);
    REQUIRE(s.undo());
    CHECK(at(22) == 0);
    CHECK(s.unlearnControl("t2", "gain"));
    CHECK(at(21) == -1);
}

TEST_CASE("OSC learn binds the next OSC address to a control") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    CHECK_FALSE(s.handleOscControl("/1/fader1", 0.5f));  // nothing follows it yet
    s.learnControl("t2", "gain");
    CHECK_FALSE(s.handleOscControl("fader", 0.5f));  // not an address
    CHECK(s.learning().first == "t2");
    CHECK(s.handleOscControl("/1/fader1", 0.2f));  // learned, not moved
    CHECK(s.learning().first.empty());
    CHECK(find(s.controls("t2"), "gain")->learned == "osc /1/fader1");
    CHECK(s.handleOscControl("/1/fader1", 1.0f));
    CHECK(s.state().tracks[1].gain == doctest::Approx(4.0f));
    CHECK(s.handleOscControl("/1/fader1", 0.5f));  // the middle of the travel is unity gain
    CHECK(s.state().tracks[1].gain == doctest::Approx(1.0f).epsilon(0.03));
    CHECK(s.handleOscControl("/1/fader1", 7.0f));  // out of range is the end of the travel
    CHECK(s.state().tracks[1].gain == doctest::Approx(4.0f));
    CHECK_FALSE(s.handleOscControl("/1/fader2", 0.5f));  // another address
    CHECK_FALSE(s.handleMidiControl(1, 0, 64));  // and no MIDI controller came with it

    // A toggle is on from the middle up.
    s.learnControl("t2", "mute");
    CHECK(s.handleOscControl("/1/toggle1", 1.0f));
    CHECK(s.handleOscControl("/1/toggle1", 1.0f));
    CHECK(s.state().tracks[1].muted);
    CHECK(s.handleOscControl("/1/toggle1", 0.0f));
    CHECK_FALSE(s.state().tracks[1].muted);

    // Learning a MIDI controller for the same control replaces the address, and the other way round.
    s.learnControl("t2", "gain");
    CHECK(s.handleMidiControl(1, 7, 10));
    CHECK(find(s.controls("t2"), "gain")->learned == "ch1 cc7");
    CHECK_FALSE(s.handleOscControl("/1/fader1", 0.5f));
    s.learnControl("t2", "gain");
    CHECK(s.handleOscControl("/1/fader1", 0.5f));
    CHECK_FALSE(s.handleMidiControl(1, 7, 64));

    // Saved with the project.
    std::string error;
    Session again;
    again.prepare(48000.0, 256, 0, 2);
    REQUIRE(again.loadJson(s.toJson(), "", error));
    CHECK(find(again.controls("t2"), "gain")->learned == "osc /1/fader1");
    CHECK(again.handleOscControl("/1/fader1", 1.0f));
    CHECK(again.state().tracks[1].gain == doctest::Approx(4.0f));
    CHECK(again.unlearnControl("t2", "gain"));
    CHECK_FALSE(again.handleOscControl("/1/fader1", 0.0f));
}

TEST_CASE("meters show peak, RMS and clipping; loudness is measured on the mix outputs") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    std::string error;
    s.addMidiClip("t2", 0.0, 8.0, {{0.0, 8.0, 60, 1.0f}});
    s.play();
    run(s, 1.0);
    float trackPeak = 0, trackRms = 0;
    for (const auto& m : s.meters())
        if (m.id == "t2") {
            trackPeak = m.peak[0];
            trackRms = m.rms[0];
        }
    CHECK(trackPeak > 0.01f);
    CHECK(trackRms > 0.001f);
    CHECK(trackRms < trackPeak);
    run(s, 0.5);
    const auto l = s.loudness();
    CHECK(l.momentary > -60.0f);
    CHECK(l.momentary < 0.0f);
    CHECK(l.maxPeak > -60.0f);

    // Drive the main group over 0 dBFS ("master" still names it): the clip
    // light stays until cleared.
    CHECK(s.setControl("t2", "gain", 4.0f, error));
    CHECK(s.setControl("master", "gain", 4.0f, error));
    run(s, 0.3);
    bool clipped = false;
    for (const auto& m : s.meters())
        if (m.id == "main") clipped = m.clipped;
    CHECK(clipped);
    s.resetMeters();
    for (const auto& m : s.meters())
        if (m.id == "main") CHECK_FALSE(m.clipped);
}

TEST_CASE("MIDI clips play controller points: CC, pitch bend and pressure, looped") {
    Session s;
    Spy* spy = nullptr;
    s.registerSlotLoader("spy", [&spy](const SlotSpec&, double, int) {
        SlotLoadResult r;
        auto p = std::make_unique<Spy>();
        spy = p.get();
        r.processor = std::move(p);
        return r;
    }, true);
    s.prepare(48000.0, 256, 0, 2);
    REQUIRE(s.setSlot("t2", 0, {"spy", "", "", "", ""}));
    const std::string clip = s.addMidiClip("t2", 0.0, 4.0, {{0.0, 1.0, 60, 1.0f}});
    REQUIRE_FALSE(clip.empty());
    REQUIRE(s.setClipControls("t2", clip, {{0.5, 1, 1.0f}, {0.0, ClipControl::kPitchBend, 0.5f}, {1.0, 74, 0.0f},
                                           {1.5, ClipControl::kPressure, 0.5f}}));
    CHECK_FALSE(s.setClipControls("t2", clip, {{0.0, 300, 1.0f}}));  // no such controller
    // Sorted on the way in, and saved with the project.
    std::string error;
    Session s2;
    s2.prepare(48000.0, 256, 0, 2);
    REQUIRE(s2.loadJson(s.toJson(), "", error));
    for (const auto& t : s2.state().tracks)
        for (const auto& c : t.clips)
            if (c.id == clip) {
                REQUIRE(c.controls.size() == 4);
                CHECK(c.controls[0].cc == ClipControl::kPitchBend);
            }

    s.play();
    run(s, 1.2);  // 120 BPM: a little over two quarters
    REQUIRE(spy);
    std::vector<uint8_t> statuses;
    for (const auto& e : spy->events)
        if (e.status != 0x80) statuses.push_back(e.status);
    // At 0: the bend comes before the note it should shape.
    REQUIRE(statuses.size() >= 5);
    CHECK(statuses[0] == 0xE0);
    CHECK(statuses[1] == 0x90);
    CHECK(statuses[2] == 0xB0);
    CHECK(statuses[3] == 0xB0);
    CHECK(statuses[4] == 0xD0);
    for (const auto& e : spy->events) {
        if (e.status == 0xE0) CHECK((e.data1 | (e.data2 << 7)) == 8192);  // centred
        if (e.status == 0xB0 && e.data1 == 1) CHECK(e.data2 == 127);
    }
    CHECK(s.undo());  // the controllers go again
    for (const auto& t : s.state().tracks)
        for (const auto& c : t.clips)
            if (c.id == clip) CHECK(c.controls.empty());
}

TEST_CASE("note expression: a clip with any plays each note on a channel of its own (MPE)") {
    Clip c;
    c.length = 4.0;
    // Two notes sounding together; the second glides up two semitones over a quarter and is pressed harder.
    ClipNote plain{0.0, 2.0, 60, 1.0f};
    ClipNote bent{0.5, 1.0, 64, 1.0f};
    bent.expression = {{1.0, NoteExpression::Bend, 2.0f}, {0.0, NoteExpression::Bend, 0.0f},
                       {0.0, NoteExpression::Pressure, 0.25f}, {0.5, NoteExpression::Pressure, 1.0f}};
    tidyExpression(bent.expression);
    CHECK(bent.expression.front().kind == NoteExpression::Bend);
    CHECK(bent.expression.back().at == doctest::Approx(1.0));
    CHECK(expressionAt(bent.expression, NoteExpression::Bend, 0.5, 0.0f) == doctest::Approx(1.0f));
    CHECK(expressionAt(bent.expression, NoteExpression::Timbre, 0.5, 0.5f) == doctest::Approx(0.5f));

    c.notes = {plain};
    std::vector<ClipSet::Event> ev;
    ClipSet::midiEvents(c, ev);
    for (const auto& e : ev) CHECK((e.status & 0x0F) == 0);  // no expression: channel 1 as before
    CHECK(ev.size() == 2);

    c.notes = {plain, bent};
    ev.clear();
    ClipSet::midiEvents(c, ev);
    int chPlain = -1, chBent = -1;
    for (const auto& e : ev) {
        if ((e.status & 0xF0) == 0x90 && e.pitch == 60) chPlain = e.status & 0x0F;
        if ((e.status & 0xF0) == 0x90 && e.pitch == 64) chBent = e.status & 0x0F;
    }
    CHECK(chPlain > 0);
    CHECK(chBent > 0);
    CHECK(chPlain != chBent);
    // The bend climbs on the bent note's channel only, from the centre to 2/48 of the way up.
    std::vector<int> bends;
    double lastBendAt = 0.0;
    for (const auto& e : ev) {
        if ((e.status & 0xF0) != 0xE0) continue;
        const int v = e.pitch | (e.velocity << 7);
        if ((e.status & 0x0F) == chPlain) CHECK(v == 8192);
        else {
            CHECK((e.status & 0x0F) == chBent);
            bends.push_back(v);
            lastBendAt = e.quarter;
        }
    }
    REQUIRE(bends.size() > 8);
    CHECK(bends.front() == 8192);
    CHECK(std::is_sorted(bends.begin(), bends.end()));
    CHECK(bends.back() == doctest::Approx(8192.0 + 8191.0 * 2.0 / 48.0).epsilon(0.001));
    CHECK(lastBendAt < 1.5);  // nothing after the note ends
    // Pressure starts at a quarter and reaches the top; timbre rests in the middle.
    int firstPressure = -1, topPressure = 0;
    for (const auto& e : ev) {
        if (e.status == (0xD0 | chBent)) {
            if (firstPressure < 0) firstPressure = e.pitch;
            topPressure = std::max<int>(topPressure, e.pitch);
        }
        if (e.status == (0xB0 | chBent)) {
            CHECK(e.pitch == 74);
            CHECK(e.velocity == 64);
        }
    }
    CHECK(firstPressure == 32);
    CHECK(topPressure == 127);

    // Sixteen notes at once still each get a channel from 2 to 16, never channel 1.
    c.notes.clear();
    for (int i = 0; i < 20; ++i) {
        ClipNote n{i * 0.1, 0.05, 40 + i, 1.0f};
        n.expression = {{0.0, NoteExpression::Bend, 1.0f}};
        c.notes.push_back(n);
    }
    ev.clear();
    ClipSet::midiEvents(c, ev);
    std::vector<int> order;
    for (const auto& e : ev)
        if ((e.status & 0xF0) == 0x90) order.push_back(e.status & 0x0F);
    REQUIRE(order.size() == 20);
    for (int i = 0; i < 15; ++i) CHECK(order[static_cast<size_t>(i)] == i + 1);  // round the channels in turn
    CHECK(order[15] == 1);
}

TEST_CASE("note expression plays to the instrument, is saved with the project and undoes") {
    Session s;
    Spy* spy = nullptr;
    s.registerSlotLoader("spy", [&spy](const SlotSpec&, double, int) {
        SlotLoadResult r;
        auto p = std::make_unique<Spy>();
        spy = p.get();
        r.processor = std::move(p);
        return r;
    }, true);
    s.prepare(48000.0, 256, 0, 2);
    REQUIRE(s.setSlot("t2", 0, {"spy", "", "", "", ""}));
    const std::string clip = s.addMidiClip("t2", 0.0, 4.0, {{0.0, 1.0, 60, 1.0f}, {0.0, 1.0, 67, 1.0f}});
    REQUIRE_FALSE(clip.empty());
    ClipNote low{0.0, 1.0, 60, 1.0f};
    ClipNote high{0.0, 1.0, 67, 1.0f};
    high.expression = {{0.5, NoteExpression::Bend, 99.0f}, {0.0, NoteExpression::Bend, 0.0f}, {0.0, NoteExpression::Timbre, 2.0f}};
    REQUIRE(s.setClipNotes("t2", clip, {low, high}));
    auto notesOf = [&](const Session& x) {
        for (const auto& t : x.state().tracks)
            for (const auto& c : t.clips)
                if (c.id == clip) return c.notes;
        return std::vector<ClipNote>{};
    };
    auto same = [](const std::vector<ClipNote>& a, const std::vector<ClipNote>& b) {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (a[i].pitch != b[i].pitch || a[i].start != b[i].start || a[i].expression != b[i].expression) return false;
        return true;
    };
    auto notes = notesOf(s);
    REQUIRE(notes.size() == 2);
    REQUIRE(notes[1].expression.size() == 3);
    CHECK(notes[1].expression[2].value == doctest::Approx(48.0f));  // held to the range
    CHECK(notes[1].expression[1].value == doctest::Approx(1.0f));   // timbre 0..1

    std::string error;
    Session s2;
    s2.prepare(48000.0, 256, 0, 2);
    REQUIRE(s2.loadJson(s.toJson(), "", error));
    CHECK(same(notesOf(s2), notes));

    s.play();
    run(s, 0.6);
    REQUIRE(spy);
    int chLow = -1, chHigh = -1, topBend = 0;
    bool bendBeforeNote = false, sawNote = false;
    for (const auto& e : spy->events) {
        if ((e.status & 0xF0) == 0x90 && e.data1 == 60) chLow = e.status & 0x0F;
        if ((e.status & 0xF0) == 0x90 && e.data1 == 67) {
            chHigh = e.status & 0x0F;
            sawNote = true;
        }
        if ((e.status & 0xF0) == 0xE0 && !sawNote) bendBeforeNote = true;
    }
    CHECK(chLow > 0);
    CHECK(chHigh > 0);
    CHECK(chLow != chHigh);
    CHECK(bendBeforeNote);  // a channel is put right before its note starts
    for (const auto& e : spy->events)
        if (e.status == (0xE0 | chHigh)) topBend = std::max(topBend, e.data1 | (e.data2 << 7));
    CHECK(topBend == 16383);
    // Stopping quiets every member channel and puts its bend back.
    spy->events.clear();
    s.stop();
    run(s, 0.05);
    int resets = 0, allOff = 0;
    for (const auto& e : spy->events) {
        if ((e.status & 0xF0) == 0xE0 && (e.data1 | (e.data2 << 7)) == 8192) ++resets;
        if ((e.status & 0xF0) == 0xB0 && e.data1 == 123) ++allOff;
    }
    CHECK(resets >= 15);
    CHECK(allOff >= 15);

    CHECK(s.undo());
    for (const auto& n : notesOf(s)) CHECK(n.expression.empty());
    CHECK(s.redo());
    CHECK(same(notesOf(s), notes));
}

TEST_CASE("the sustain pedal holds the built-in synth's notes until it comes up") {
    SimpleSynth synth;
    synth.prepare(48000.0, 512);
    // The level of the eighth block after these messages (the synth's release is over by then).
    auto level = [&](std::vector<MidiEvent> first) {
        std::vector<float> l(512), r(512);
        float* out[2] = {l.data(), r.data()};
        for (int block = 0; block < 60; ++block) {
            std::fill(l.begin(), l.end(), 0.0f);
            std::fill(r.begin(), r.end(), 0.0f);
            synth.process(out, 2, 512, block == 0 ? std::span<const MidiEvent>(first) : std::span<const MidiEvent>(), TimeInfo{});
        }
        double sum = 0.0;
        for (float v : l) sum += double(v) * v;
        return std::sqrt(sum / 512.0);
    };
    const MidiEvent on{0, 0x90, 69, 127}, off{0, 0x80, 69, 0}, down{0, 0xB0, 64, 127}, up{0, 0xB0, 64, 0};
    const double held = level({on});
    CHECK(held > 0.01);
    CHECK(level({off}) < 1e-6);
    // With the pedal down the note rings on after its key, until the pedal comes up.
    CHECK(level({down, on, off}) == doctest::Approx(held).epsilon(0.05));
    CHECK(level({up}) < 1e-6);
    // A key still under a finger when the pedal comes up keeps sounding.
    CHECK(level({down, on, up}) == doctest::Approx(held).epsilon(0.05));
    CHECK(level({off}) < 1e-6);
    // Struck again under the pedal it is one note, and the pedal lets go of it.
    level({down, on, off});
    CHECK(level({on, off}) == doctest::Approx(held).epsilon(0.05));
    CHECK(level({up}) < 1e-6);
}

TEST_CASE("the built-in synth bends each expressive note by itself") {
    // The pitch heard, from upward zero crossings over the last part of a render.
    auto pitchOf = [](std::vector<MidiEvent> events) {
        SimpleSynth synth;
        synth.prepare(48000.0, 256);
        std::vector<float> l(256), r(256), all;
        float* out[2] = {l.data(), r.data()};
        TimeInfo time;
        for (int block = 0; block < 96; ++block) {
            std::fill(l.begin(), l.end(), 0.0f);
            std::fill(r.begin(), r.end(), 0.0f);
            synth.process(out, 2, 256, block == 0 ? std::span<const MidiEvent>(events) : std::span<const MidiEvent>(), time);
            if (block >= 48) all.insert(all.end(), l.begin(), l.end());
        }
        int crossings = 0;
        for (size_t i = 1; i < all.size(); ++i)
            if (all[i - 1] < 0.0f && all[i] >= 0.0f) ++crossings;
        return crossings * 48000.0 / static_cast<double>(all.size());
    };
    const double a3 = pitchOf({{0, 0x90, 57, 100}});
    const double a4 = pitchOf({{0, 0x90, 69, 100}});
    CHECK(a3 == doctest::Approx(220.0).epsilon(0.03));
    CHECK(a4 == doctest::Approx(440.0).epsilon(0.03));
    // On a member channel a bend of a quarter of the way up is 12 of 48 semitones.
    const int quarterUp = 8192 + 8191 / 4;
    CHECK(pitchOf({{0, 0xE1, static_cast<uint8_t>(quarterUp & 0x7F), static_cast<uint8_t>(quarterUp >> 7)}, {0, 0x91, 57, 100}}) ==
          doctest::Approx(a4).epsilon(0.02));
    // A bend on another channel leaves the note alone.
    CHECK(pitchOf({{0, 0xE2, static_cast<uint8_t>(quarterUp & 0x7F), static_cast<uint8_t>(quarterUp >> 7)}, {0, 0x91, 57, 100}}) ==
          doctest::Approx(a3).epsilon(0.02));
    // On channel 1 the wheel moves two semitones at full throw, as keyboards expect.
    CHECK(pitchOf({{0, 0xE0, 0x7F, 0x7F}, {0, 0x90, 57, 100}}) == doctest::Approx(220.0 * std::pow(2.0, 2.0 / 12.0)).epsilon(0.02));
}

TEST_CASE("the built-in synth swells one note by its own pressure, and a new bend range moves held notes") {
    auto render = [](SimpleSynth& synth, std::vector<MidiEvent> events, int blocks = 48) {
        std::vector<float> l(256), r(256), all;
        float* out[2] = {l.data(), r.data()};
        TimeInfo time;
        for (int block = 0; block < blocks; ++block) {
            std::fill(l.begin(), l.end(), 0.0f);
            std::fill(r.begin(), r.end(), 0.0f);
            synth.process(out, 2, 256, block == 0 ? std::span<const MidiEvent>(events) : std::span<const MidiEvent>(), time);
            if (block >= blocks / 2) all.insert(all.end(), l.begin(), l.end());
        }
        return all;
    };
    auto peak = [](const std::vector<float>& a) {
        float p = 0.0f;
        for (float v : a) p = std::max(p, std::abs(v));
        return p;
    };
    auto pitch = [](const std::vector<float>& a) {
        int crossings = 0;
        for (size_t i = 1; i < a.size(); ++i)
            if (a[i - 1] < 0.0f && a[i] >= 0.0f) ++crossings;
        return crossings * 48000.0 / static_cast<double>(a.size());
    };
    SimpleSynth plain, pressed, other;
    for (SimpleSynth* s : {&plain, &pressed, &other}) s->prepare(48000.0, 256);
    const float quiet = peak(render(plain, {{0, 0x90, 57, 100}}));
    // Polyphonic aftertouch on the sounding key adds half again; on another key it does nothing.
    CHECK(peak(render(pressed, {{0, 0x90, 57, 100}, {0, 0xA0, 57, 127}})) == doctest::Approx(quiet * 1.5f).epsilon(0.02));
    CHECK(peak(render(other, {{0, 0x90, 57, 100}, {0, 0xA0, 58, 127}})) == doctest::Approx(quiet).epsilon(0.02));

    // A held note bent a quarter of the way up at range 48 is an octave up; told the range is 24, half an octave.
    SimpleSynth synth;
    synth.prepare(48000.0, 256);
    const int quarterUp = 8192 + 8191 / 4;
    const double octave = pitch(render(synth, {{0, 0xE1, static_cast<uint8_t>(quarterUp & 0x7F), static_cast<uint8_t>(quarterUp >> 7)}, {0, 0x91, 57, 100}}));
    CHECK(octave == doctest::Approx(440.0).epsilon(0.03));
    const double half = pitch(render(synth, {{0, 0xB1, 101, 0}, {0, 0xB1, 100, 0}, {0, 0xB1, 6, 24}}));
    CHECK(half == doctest::Approx(220.0 * std::sqrt(2.0)).epsilon(0.03));
}

TEST_CASE("MPE bend range: a track's setting scales the bends, is told to the instrument and is saved") {
    // The bytes of a bend follow the range: 12 semitones is a quarter of 48 and half of 24.
    Clip c;
    c.length = 4.0;
    ClipNote bent{0.0, 1.0, 60, 1.0f};
    bent.expression = {{0.0, NoteExpression::Bend, 12.0f}};
    c.notes = {bent};
    auto firstBend = [&](float range) {
        std::vector<ClipSet::Event> ev;
        ClipSet::midiEvents(c, ev, ClipSet::kMaxEvents, range);
        for (const auto& e : ev)
            if ((e.status & 0xF0) == 0xE0) return (e.pitch | (e.velocity << 7)) - 8192;
        return -1;
    };
    CHECK(firstBend(48.0f) == doctest::Approx(8191 / 4).epsilon(0.01));
    CHECK(firstBend(24.0f) == doctest::Approx(8191 / 2).epsilon(0.01));
    CHECK(firstBend(12.0f) == 8191);
    CHECK(firstBend(2.0f) == 8191);  // further than the range goes: as far as it goes

    // The built-in synth takes the range from RPN 0 on a member channel, for all of them.
    auto pitchOf = [](std::vector<MidiEvent> events) {
        SimpleSynth synth;
        synth.prepare(48000.0, 256);
        std::vector<float> l(256), r(256), all;
        float* out[2] = {l.data(), r.data()};
        TimeInfo time;
        for (int block = 0; block < 96; ++block) {
            std::fill(l.begin(), l.end(), 0.0f);
            std::fill(r.begin(), r.end(), 0.0f);
            synth.process(out, 2, 256, block == 0 ? std::span<const MidiEvent>(events) : std::span<const MidiEvent>(), time);
            if (block >= 48) all.insert(all.end(), l.begin(), l.end());
        }
        int crossings = 0;
        for (size_t i = 1; i < all.size(); ++i)
            if (all[i - 1] < 0.0f && all[i] >= 0.0f) ++crossings;
        return crossings * 48000.0 / static_cast<double>(all.size());
    };
    const int halfUp = 8192 + 8191 / 2;
    const MidiEvent bendHalf{0, 0xE1, static_cast<uint8_t>(halfUp & 0x7F), static_cast<uint8_t>(halfUp >> 7)};
    // Range 24 told on channel 3: half way up on channel 2 is an octave.
    CHECK(pitchOf({{0, 0xB2, 101, 0}, {0, 0xB2, 100, 0}, {0, 0xB2, 6, 24}, bendHalf, {0, 0x91, 57, 100}}) ==
          doctest::Approx(440.0).epsilon(0.02));
    // Data entry for another parameter is not a bend range.
    CHECK(pitchOf({{0, 0xB2, 101, 0}, {0, 0xB2, 100, 5}, {0, 0xB2, 6, 24}, bendHalf, {0, 0x91, 57, 100}}) ==
          doctest::Approx(880.0).epsilon(0.02));

    // A track's setting: sent as RPN 0 on channels 2 to 16 when it changes and when play starts.
    Session s;
    Spy* spy = nullptr;
    s.registerSlotLoader("spy", [&spy](const SlotSpec&, double, int) {
        SlotLoadResult r;
        auto p = std::make_unique<Spy>();
        spy = p.get();
        r.processor = std::move(p);
        return r;
    }, true);
    s.prepare(48000.0, 256, 0, 2);
    REQUIRE(s.setSlot("t2", 0, {"spy", "", "", "", ""}));
    const std::string clip = s.addMidiClip("t2", 0.0, 4.0, {});
    REQUIRE(s.setClipNotes("t2", clip, {bent}));
    auto ranges = [&] {
        std::vector<int> told;
        for (const auto& e : spy->events)
            if ((e.status & 0xF0) == 0xB0 && (e.status & 0x0F) != 0 && e.data1 == 6) told.push_back(e.data2);
        return told;
    };
    auto bendSent = [&] {
        for (const auto& e : spy->events)
            if ((e.status & 0xF0) == 0xE0 && (e.status & 0x0F) != 0) return (e.data1 | (e.data2 << 7)) - 8192;
        return -1;
    };
    REQUIRE(spy);
    CHECK_FALSE(s.setMpeBendRange("t2", 0));
    CHECK_FALSE(s.setMpeBendRange("t2", 97));
    CHECK_FALSE(s.setMpeBendRange("nope", 24));
    REQUIRE(s.setMpeBendRange("t2", 24));
    run(s, 0.02);
    CHECK(ranges() == std::vector<int>(15, 24));
    spy->events.clear();
    s.play();
    run(s, 0.2);
    CHECK(ranges() == std::vector<int>(15, 24));  // told again as play starts on a clip with expression
    {
        // The MPE layout goes first: RPN 6 on channel 1 with 15 member channels, then the ranges.
        int layoutAt = -1, firstRangeAt = -1, layouts = 0;
        for (size_t i = 0; i + 2 < spy->events.size(); ++i) {
            const auto& a = spy->events[i];
            const auto& b = spy->events[i + 1];
            const auto& c3 = spy->events[i + 2];
            if (a.status == 0xB0 && a.data1 == 101 && a.data2 == 0 && b.status == 0xB0 && b.data1 == 100 && b.data2 == 6 &&
                c3.status == 0xB0 && c3.data1 == 6 && c3.data2 == 15) {
                ++layouts;
                if (layoutAt < 0) layoutAt = static_cast<int>(i);
            }
            if (firstRangeAt < 0 && (a.status & 0xF0) == 0xB0 && (a.status & 0x0F) != 0 && a.data1 == 6) firstRangeAt = static_cast<int>(i);
        }
        CHECK(layouts == 1);
        CHECK(layoutAt >= 0);
        CHECK(layoutAt < firstRangeAt);
    }
    CHECK(bendSent() == doctest::Approx(8191 / 2).epsilon(0.01));
    s.stop();
    s.stop();
    run(s, 0.05);

    for (const auto& t : s.state().tracks)
        if (t.id == "t2") CHECK(t.mpeBendRange == 24);
    std::string error;
    Session again;
    again.prepare(48000.0, 256, 0, 2);
    REQUIRE(again.loadJson(s.toJson(), "", error));
    for (const auto& t : again.state().tracks)
        if (t.id == "t2") CHECK(t.mpeBendRange == 24);
    REQUIRE(s.undo());
    for (const auto& t : s.state().tracks)
        if (t.id == "t2") CHECK(t.mpeBendRange == 48);
    spy->events.clear();
    s.play();
    run(s, 0.2);
    CHECK(bendSent() == doctest::Approx(8191 / 4).epsilon(0.01));
}

}  // TEST_SUITE

TEST_CASE("deleting tracks and groups takes what is inside a group, in one undo step") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    const auto t3 = s.addTrack(TrackKind::Audio, "Three");
    const auto t4 = s.addTrack(TrackKind::Audio, "Four");
    std::string error;
    const auto inner = s.addGroup("Inner", "sum", {t4}, error);
    REQUIRE(!inner.empty());
    const auto outer = s.addGroup("Outer", "sum", {t3, inner}, error);
    REQUIRE(!outer.empty());
    const size_t groupsBefore = s.groups().size();
    REQUIRE(s.state().tracks.size() == 4);

    CHECK(s.removeTracksAndGroups({outer, "t1", "nope"}) == 5);  // Three, Four, Inner, Outer, t1
    CHECK(s.state().tracks.size() == 1);
    CHECK(s.state().tracks[0].id == "t2");
    CHECK(s.groups().size() == groupsBefore - 2);

    REQUIRE(s.undo());  // everything back at once
    CHECK(s.state().tracks.size() == 4);
    CHECK(s.groups().size() == groupsBefore);
    CHECK(s.removeTracksAndGroups({"nope"}) == 0);
}
