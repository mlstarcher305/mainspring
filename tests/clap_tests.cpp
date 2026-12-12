// CLAP plugin hosting.
// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <chrono>
#include <fstream>
#include <functional>
#include <thread>
#include <vector>

#include "signalbox/ClapModule.h"
#include "signalbox/Session.h"

using namespace signalbox;

namespace {

constexpr double kRate = 48000.0;
constexpr int kBlock = 256;
const std::string kFile = SIGNALBOX_TEST_CLAP;

struct Block {
    std::vector<float> l = std::vector<float>(kBlock, 0.0f), r = std::vector<float>(kBlock, 0.0f);
    float* ch[2] = {l.data(), r.data()};
    void fill(float v) {
        std::fill(l.begin(), l.end(), v);
        std::fill(r.begin(), r.end(), v);
    }
    float peak() const {
        float p = 0;
        for (float v : l) p = std::max(p, std::fabs(v));
        return p;
    }
};

int paramNamed(const Processor& p, const std::string& name) {
    const auto list = p.parameters();
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].name == name) return static_cast<int>(i);
    return -1;
}

}  // namespace

TEST_SUITE("clap") {
    TEST_CASE("a file is scanned for the plugins in it") {
        const auto scan = scanClapFile(kFile);
        REQUIRE_MESSAGE(scan.error.empty(), scan.error);
        REQUIRE(scan.plugins.size() == 2);
        CHECK(scan.plugins[0].id == "org.signalbox.test.gain");
        CHECK(scan.plugins[0].name == "Test Gain");
        CHECK(scan.plugins[0].vendor == "Signalbox tests");
        CHECK_FALSE(scan.plugins[0].instrument);
        CHECK(scan.plugins[1].id == "org.signalbox.test.sine");
        CHECK(scan.plugins[1].instrument);

        const auto folder = std::filesystem::path(kFile).parent_path().string();
        const auto files = findClapFiles({folder});
        CHECK(std::find(files.begin(), files.end(), kFile) != files.end());
    }

    TEST_CASE("a file that is not a plugin gives a reason and no crash") {
        const auto bad = (std::filesystem::temp_directory_path() / "signalbox-not-a-plugin.clap").string();
        std::ofstream(bad) << "this is text";
        CHECK_FALSE(scanClapFile(bad).error.empty());
        CHECK(scanClapFile(bad).plugins.empty());
        CHECK_FALSE(scanClapFile("/nowhere/missing.clap").error.empty());
        auto r = loadClapPlugin(bad, "", kRate, kBlock);
        CHECK_FALSE(r.processor);
        CHECK_FALSE(r.error.empty());
        r = loadClapPlugin(kFile, "org.signalbox.test.nothing", kRate, kBlock);
        CHECK_FALSE(r.processor);
        CHECK(r.error.find("org.signalbox.test.nothing") != std::string::npos);
        std::filesystem::remove(bad);
    }

    TEST_CASE("an effect processes audio, takes parameters and reports latency") {
        auto r = loadClapPlugin(kFile, "org.signalbox.test.gain", kRate, kBlock);
        REQUIRE_MESSAGE(r.processor, r.error);
        auto& p = *r.processor;
        CHECK(std::string(p.name()) == "Test Gain");
        CHECK_FALSE(p.isInstrument());
        CHECK(p.latencySamples() == 32);

        const auto params = p.parameters();
        REQUIRE(params.size() == 2);
        CHECK(params[0].name == "Gain");
        CHECK(params[0].max == doctest::Approx(2.0));
        CHECK(params[0].defaultValue == doctest::Approx(1.0));
        CHECK(params[0].choices.empty());
        CHECK(params[1].name == "Mode");
        REQUIRE(params[1].choices.size() == 3);
        CHECK(params[1].choices[1] == "Invert");
        // A value in the plugin's own words.
        CHECK(p.parameterText(0, 1.5f) == "1.50");
        CHECK(p.parameterText(1, 1.0f) == "Invert");
        CHECK(p.parameterText(7, 0.0f).empty());

        Block b;
        TimeInfo t;
        b.fill(0.5f);
        p.process(b.ch, 2, kBlock, {}, t);
        CHECK(b.l[100] == doctest::Approx(0.5f));
        CHECK(b.r[100] == doctest::Approx(0.5f));

        p.setParameter(paramNamed(p, "Gain"), 2.0f);
        b.fill(0.25f);
        p.process(b.ch, 2, kBlock, {}, t);
        CHECK(b.l[0] == doctest::Approx(0.5f));

        p.setParameter(paramNamed(p, "Mode"), 1.0f);
        b.fill(0.25f);
        p.process(b.ch, 2, kBlock, {}, t);
        CHECK(b.l[10] == doctest::Approx(-0.5f));

        // A mono strip is fed to both sides of a stereo plugin.
        std::vector<float> mono(kBlock, 0.1f);
        float* one[1] = {mono.data()};
        p.process(one, 1, kBlock, {}, t);
        CHECK(mono[5] == doctest::Approx(-0.2f));
    }

    TEST_CASE("state is saved as text and comes back in a new copy") {
        auto a = loadClapPlugin(kFile, "org.signalbox.test.gain", kRate, kBlock);
        REQUIRE(a.processor);
        Block b;
        TimeInfo t;
        a.processor->setParameter(0, 1.5f);
        a.processor->setParameter(1, 1.0f);
        a.processor->process(b.ch, 2, kBlock, {}, t);
        const std::string state = a.processor->saveState();
        REQUIRE_FALSE(state.empty());
        for (char c : state) CHECK((c >= 32 && c < 127));

        auto again = loadClapPlugin(kFile, "", kRate, kBlock);  // no id: the file's first plugin
        REQUIRE(again.processor);
        again.processor->loadState(state);
        b.fill(0.2f);
        again.processor->process(b.ch, 2, kBlock, {}, t);
        CHECK(b.l[0] == doctest::Approx(-0.3f));
    }

    TEST_CASE("an instrument plays notes at their place in the block") {
        auto r = loadClapPlugin(kFile, "org.signalbox.test.sine", kRate, kBlock);
        REQUIRE_MESSAGE(r.processor, r.error);
        auto& p = *r.processor;
        CHECK(p.isInstrument());
        CHECK(p.latencySamples() == 0);
        CHECK(p.saveState().empty());

        Block b;
        TimeInfo t;
        p.process(b.ch, 2, kBlock, {}, t);
        CHECK(b.peak() == 0.0f);

        const MidiEvent on[] = {{64, 0x90, 69, 127}};
        b.fill(0.0f);
        p.process(b.ch, 2, kBlock, on, t);
        for (int i = 0; i < 64; ++i) CHECK(b.l[static_cast<size_t>(i)] == 0.0f);
        CHECK(b.peak() > 0.4f);
        CHECK(b.peak() <= 0.5f);
        // 440 Hz at 48 kHz: the first quarter cycle peaks about 27 samples in.
        CHECK(b.l[64 + 27] > 0.49f);

        // An instrument adds to what is already on the strip.
        b.fill(1.0f);
        p.process(b.ch, 2, kBlock, {}, t);
        float low = 2, high = 0;
        for (float v : b.l) low = std::min(low, v), high = std::max(high, v);
        CHECK(low < 0.6f);
        CHECK(high > 1.4f);

        const MidiEvent off[] = {{0, 0x80, 69, 0}};
        b.fill(0.0f);
        p.process(b.ch, 2, kBlock, off, t);
        CHECK(b.peak() == 0.0f);

        // reset() stops what is sounding.
        b.fill(0.0f);
        const MidiEvent again[] = {{0, 0x90, 60, 100}};
        p.process(b.ch, 2, kBlock, again, t);
        CHECK(b.peak() > 0.1f);
        p.reset();
        b.fill(0.0f);
        p.process(b.ch, 2, kBlock, {}, t);
        CHECK(b.peak() == 0.0f);
    }

    TEST_CASE("a session loads a CLAP plugin into a slot and saves it with the project") {
        auto withClap = [](Session& s) {
            s.registerSlotLoader("clap", [](const SlotSpec& spec, double rate, int block) {
                auto c = loadClapPlugin(spec.path, spec.pluginId, rate, block);
                return SlotLoadResult{std::move(c.processor), c.error};
            });
            s.prepare(kRate, kBlock, 0, 2);
        };
        // Loading happens on another thread: keep the session going until `done`.
        auto runUntil = [](Session& s, const std::function<bool()>& done) {
            std::vector<float> a(kBlock), b(kBlock);
            float* out[2] = {a.data(), b.data()};
            for (int i = 0; i < 2000; ++i) {
                s.process(nullptr, 0, out, 2, kBlock);
                s.idle();
                if (i >= 4 && done()) return;
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
        };
        auto slotOf = [](Session& s, int index) {
            for (const auto& t : s.state().tracks)
                if (t.id == "t2") return t.slots.at(static_cast<size_t>(index));
            return SlotInfo{};
        };
        Session s;
        withClap(s);
        REQUIRE(s.setSlot("t2", 1, {"clap", "", kFile, "", "org.signalbox.test.gain"}));
        runUntil(s, [&] { return !slotOf(s, 1).loadedName.empty(); });
        CHECK(slotOf(s, 1).loadedName == "Test Gain");
        CHECK(slotOf(s, 1).error.empty());
        REQUIRE(s.setSlot("t2", 2, {"clap", "", "/nowhere/missing.clap", "", ""}));
        runUntil(s, [&] { return !slotOf(s, 2).error.empty(); });
        CHECK_FALSE(slotOf(s, 2).error.empty());
        REQUIRE(s.setSlot("t2", 2, {}));
        runUntil(s, [&] { return slotOf(s, 2).error.empty() && !slotOf(s, 2).loading; });

        Session again;
        withClap(again);
        std::string error;
        REQUIRE_MESSAGE(again.loadJson(s.toJson(), "", error), error);
        runUntil(again, [&] { return !slotOf(again, 1).loadedName.empty(); });
        CHECK(slotOf(again, 1).spec.kind == "clap");
        CHECK(slotOf(again, 1).spec.pluginId == "org.signalbox.test.gain");
        CHECK(slotOf(again, 1).loadedName == "Test Gain");
        clapIdle();
    }
}
