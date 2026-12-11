// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Any number of effect slots: tracks and groups grow when a slot past the
// end is set, slots can be removed with the rest still running, and all of
// it saves, opens and undoes, even while audio is playing.

#include <doctest/doctest.h>

#include <atomic>
#include <cmath>
#include <filesystem>
#include <random>
#include <thread>

#include "signalbox/Session.h"

using namespace signalbox;
namespace fs = std::filesystem;

namespace {

constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

// A steady 0.01 on every channel.
struct Dc final : Processor {
    void prepare(double, int) override {}
    void process(float* const* audio, int ch, int n, std::span<const MidiEvent>, const TimeInfo&) override {
        for (int c = 0; c < ch; ++c)
            for (int i = 0; i < n; ++i) audio[c][i] += 0.01f;
    }
    bool isInstrument() const override { return true; }
    const char* name() const override { return "dc"; }
};

// Multiplies by its "factor" parameter (from the slot's name, "x2" = 2).
struct Times final : Processor {
    explicit Times(float f) : factor(f) {}
    float factor;
    void prepare(double, int) override {}
    void process(float* const* audio, int ch, int n, std::span<const MidiEvent>, const TimeInfo&) override {
        for (int c = 0; c < ch; ++c)
            for (int i = 0; i < n; ++i) audio[c][i] *= factor;
    }
    const char* name() const override { return "times"; }
    std::vector<ParameterInfo> parameters() const override { return {{"factor", "Factor", 0.0f, 8.0f, factor}}; }
    void setParameter(int, float v) override { factor = v; }
};

void addLoaders(Session& s) {
    s.registerSlotLoader("dc", [](const SlotSpec&, double, int) {
        SlotLoadResult r;
        r.processor = std::make_unique<Dc>();
        return r;
    }, true);
    s.registerSlotLoader("times", [](const SlotSpec& spec, double, int) {
        SlotLoadResult r;
        r.processor = std::make_unique<Times>(std::stof(spec.name.substr(1)));
        return r;
    }, true);
}

SlotSpec spec(const std::string& kind, const std::string& name = {}) {
    SlotSpec s;
    s.kind = kind;
    s.name = name;
    return s;
}

// The level of the left output after things settle (slot swaps fade in).
float level(Session& s) {
    std::vector<float> a(kBlock), b(kBlock);
    float* o[2] = {a.data(), b.data()};
    for (int i = 0; i < 40; ++i) {
        s.process(nullptr, 0, o, 2, kBlock);
        s.idle();
    }
    return a[kBlock - 1];
}

const TrackInfo* find(const SessionState& st, const std::string& id) {
    for (const auto& t : st.tracks)
        if (t.id == id) return &t;
    return nullptr;
}

}  // namespace

TEST_SUITE("slots") {

TEST_CASE("automation overrides follow their slot when one before it is removed") {
    Session s;
    addLoaders(s);
    s.prepare(kRate, kBlock, 0, 2);
    const std::string t = s.addTrack(TrackKind::Midi, "Chain");
    REQUIRE(s.setSlot(t, 0, spec("dc")));
    for (int i = 1; i <= 7; ++i) REQUIRE(s.setSlot(t, i, spec("times", "x2")));
    level(s);
    std::string error;
    REQUIRE_MESSAGE(s.setAutomation(t, "mix:7", {{0.0, 0.5f}}, error), error);
    REQUIRE_MESSAGE(s.setAutomation(t, "bypass:6", {{0.0, 0.0f}}, error), error);
    REQUIRE(s.setSlotMix(t, 7, 0.8f, error));
    REQUIRE(s.setSlotBypass(t, 6, false, error));
    StripInfo info;
    REQUIRE(s.stripInfo(t, info));
    CHECK(info.overridden.size() == 2);
    REQUIRE_MESSAGE(s.removeSlot(t, 6, error), error);
    REQUIRE(s.stripInfo(t, info));
    REQUIRE(info.overridden.size() == 1);
    CHECK(info.overridden[0] == "mix:6");
    REQUIRE(info.automation.size() == 1);
    CHECK(info.automation[0].target == "mix:6");
}

TEST_CASE("a track takes as many effects as it is given, and loses one with the rest still playing") {
    Session s;
    addLoaders(s);
    s.prepare(kRate, kBlock, 0, 2);
    const std::string t = s.addTrack(TrackKind::Midi, "Chain");
    REQUIRE(s.setSlot(t, 0, spec("dc")));
    const float dry = level(s);
    REQUIRE(dry > 0.0f);

    for (int i = 1; i <= 10; ++i) REQUIRE(s.setSlot(t, i, spec("times", i == 6 ? "x3" : "x2")));
    {
        const auto st = s.state();
        CHECK(find(st, t)->slots.size() == 11);
    }
    CHECK(level(s) == doctest::Approx(dry * 512 * 3).epsilon(0.001));

    // Parameters follow their slot when one before them goes.
    std::string error;
    REQUIRE(s.setParameter(t, 9, "factor", 4.0f, error));
    CHECK(level(s) == doctest::Approx(dry * 512 * 3 * 2).epsilon(0.001));
    REQUIRE_MESSAGE(s.removeSlot(t, 6, error), error);  // the x3
    {
        const auto st = s.state();
        const TrackInfo* k = find(st, t);
        REQUIRE(k->slots.size() == 10);
        CHECK(k->slots[6].spec.name == "x2");
        CHECK(k->slots[6].loadedName == "times");
    }
    CHECK(level(s) == doctest::Approx(dry * 512 * 2).epsilon(0.001));
    auto params = s.parameters(t, 8);
    REQUIRE(params.size() == 1);
    CHECK(params[0].value == 4.0f);

    s.undo();
    CHECK(find(s.state(), t)->slots.size() == 11);
    CHECK(level(s) == doctest::Approx(dry * 512 * 3 * 2).epsilon(0.001));
    s.redo();
    CHECK(find(s.state(), t)->slots.size() == 10);
    CHECK(level(s) == doctest::Approx(dry * 512 * 2).epsilon(0.001));

    // The instrument can't be removed, nor anything past the end.
    CHECK_FALSE(s.removeSlot(t, 0, error));
    CHECK_FALSE(s.removeSlot(t, 10, error));
    CHECK_FALSE(s.setSlot(t, Session::kMaxSlots, spec("times", "x2")));

    // Removing down to the starting size keeps the slots a track starts with.
    for (int i = 0; i < 9; ++i) REQUIRE(s.removeSlot(t, 1, error));
    CHECK(find(s.state(), t)->slots.size() == static_cast<size_t>(Session::kNumSlots));
}

TEST_CASE("a long chain saves and opens, gaps and all") {
    const fs::path dir = fs::temp_directory_path() / ("signalbox-slots-" + std::to_string(std::random_device{}()));
    std::string error;
    float before = 0;
    {
        Session s;
        addLoaders(s);
        s.prepare(kRate, kBlock, 0, 2);
        const std::string t = s.addTrack(TrackKind::Midi, "Long");
        REQUIRE(s.setSlot(t, 0, spec("dc")));
        REQUIRE(s.setSlot(t, 7, spec("times", "x2")));  // 5 and 6 stay empty
        REQUIRE(s.setSlot(t, 9, spec("times", "x3")));
        REQUIRE(s.setSlot(t, 9, {}));                   // emptied, but the slot stays
        before = level(s);
        REQUIRE_MESSAGE(s.save(dir.string(), error), error);
    }
    Session again;
    addLoaders(again);
    again.prepare(kRate, kBlock, 0, 2);
    REQUIRE_MESSAGE(again.open(dir.string(), error), error);
    const auto st = again.state();
    REQUIRE(st.tracks.size() >= 1);
    const TrackInfo& k = st.tracks.back();
    CHECK(k.slots.size() == 10);
    CHECK(k.slots[7].spec.name == "x2");
    CHECK(k.slots[9].spec.empty());
    CHECK(level(again) == doctest::Approx(before).epsilon(0.001));
    fs::remove_all(dir);
}

TEST_CASE("devices reorder in one step, and copy and paste with their settings") {
    Session s;
    addLoaders(s);
    s.prepare(kRate, kBlock, 0, 2);
    const std::string t = s.addTrack(TrackKind::Midi, "Chain");
    REQUIRE(s.setSlot(t, 0, spec("dc")));
    REQUIRE(s.setSlot(t, 1, spec("times", "x2")));
    REQUIRE(s.setSlot(t, 2, spec("times", "x3")));
    REQUIRE(s.setSlot(t, 3, spec("times", "x5")));
    const float all = level(s);
    std::string error;
    REQUIRE(s.setParameter(t, 1, "factor", 4.0f, error));
    REQUIRE(s.setAutomation(t, "mix:3", {{0.0, 1.0f}}, error));

    // 3 and 1 to the front, in that order: x5 x4 x3.
    const auto undoBefore = s.undoLabel();
    REQUIRE_MESSAGE(s.reorderSlots(t, {0, 3, 1, 2, 4}, error), error);
    {
        const auto st = s.state();
        const auto* tr = find(st, t);
        CHECK(tr->slots[1].spec.name == "x5");
        CHECK(tr->slots[2].spec.name == "x2");
        CHECK(tr->slots[3].spec.name == "x3");
    }
    CHECK(s.parameters(t, 2)[0].value == 4.0f);  // the value went with its device
    StripInfo info;
    REQUIRE(s.stripInfo(t, info));
    REQUIRE(info.automation.size() == 1);
    CHECK(info.automation[0].target == "mix:1");
    CHECK(level(s) == doctest::Approx(all * 4.0f / 2.0f).epsilon(0.001));
    CHECK_FALSE(s.reorderSlots(t, {1, 0, 2, 3, 4}, error));  // the instrument stays first
    CHECK_FALSE(s.reorderSlots(t, {0, 1, 1, 2, 3}, error));
    CHECK_FALSE(s.reorderSlots(t, {0, 1, 2}, error));

    // Copy x4 (slot 2) and paste it on the end: one more x4.
    DeviceCopy copy;
    REQUIRE(s.copyDevice(t, 2, copy));
    CHECK(copy.params.at("factor") == 4.0f);
    CHECK_FALSE(copy.instrument);
    CHECK_FALSE(s.copyDevice(t, 4, copy));  // empty
    REQUIRE(s.copyDevice(t, 2, copy));
    REQUIRE_MESSAGE(s.pasteDevice(t, 4, copy, error), error);
    CHECK(s.parameters(t, 4)[0].value == 4.0f);
    CHECK(level(s) == doctest::Approx(all * 8.0f).epsilon(0.001));
    REQUIRE(s.undo());  // one undo step takes the paste away
    CHECK(level(s) == doctest::Approx(all * 2.0f).epsilon(0.001));
    REQUIRE(s.undo());  // and one takes the reorder back
    CHECK(find(s.state(), t)->slots[1].spec.name == "x2");
    CHECK(s.undoLabel() == undoBefore);
}

TEST_CASE("groups take any number of effects too") {
    Session s;
    addLoaders(s);
    s.prepare(kRate, kBlock, 0, 2);
    const std::string t = s.addTrack(TrackKind::Midi, "Into group");
    REQUIRE(s.setSlot(t, 0, spec("dc")));
    const std::string g = s.addBus("Effects");
    std::string error;
    REQUIRE(s.setOutput(t, g, error));
    const float dry = level(s);
    REQUIRE(s.setBusSlot(g, 6, spec("times", "x2"), error));
    REQUIRE(s.setBusSlot(g, 2, spec("times", "x3"), error));
    CHECK(level(s) == doctest::Approx(dry * 6).epsilon(0.001));
    REQUIRE_MESSAGE(s.removeSlot(g, 2, error), error);
    CHECK(level(s) == doctest::Approx(dry * 2).epsilon(0.001));
    bool found = false;
    for (const auto& b : s.buses())
        if (b.id == g) {
            found = true;
            REQUIRE(b.slots.size() == 6);
            CHECK(b.slots[5].name == "x2");
        }
    CHECK(found);
    s.undo();
    CHECK(level(s) == doctest::Approx(dry * 6).epsilon(0.001));
}

TEST_CASE("slots come and go while audio plays") {
    Session s;
    addLoaders(s);
    s.prepare(kRate, kBlock, 0, 2);
    const std::string t = s.addTrack(TrackKind::Midi, "Busy");
    REQUIRE(s.setSlot(t, 0, spec("dc")));
    std::atomic<bool> stop{false};
    std::atomic<int> blocks{0};
    std::thread audio([&] {
        std::vector<float> a(kBlock), b(kBlock);
        float* o[2] = {a.data(), b.data()};
        while (!stop.load()) {
            s.process(nullptr, 0, o, 2, kBlock);
            ++blocks;
        }
    });
    std::mt19937 rng(7);
    std::string error;
    for (int i = 0; i < 300; ++i) {
        const int n = static_cast<int>(s.state().tracks.back().slots.size());
        if (rng() % 3 == 0 && n > 2) s.removeSlot(t, 1 + static_cast<int>(rng() % static_cast<unsigned>(n - 1)), error);
        else s.setSlot(t, 1 + static_cast<int>(rng() % 20), spec("times", "x1"));
        s.idle();
    }
    stop = true;
    audio.join();
    CHECK(blocks.load() > 0);
    for (int i = 0; i < 10; ++i) s.idle();
}

}  // TEST_SUITE
