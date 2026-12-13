// SPDX-License-Identifier: AGPL-3.0-or-later
// M3 done tests: Faust code compiled at runtime and hot-swapped while audio
// runs, plus the CPU budget catching a module that is too slow.
#include <doctest/doctest.h>

#include <atomic>
#include <fstream>
#include <sstream>
#include <chrono>
#include <cmath>
#include <numbers>
#include <thread>
#include <vector>

#include "signalbox/CpuTime.h"
#include "signalbox/FaustModule.h"
#include "signalbox/Slot.h"

using namespace signalbox;

namespace {

struct Stereo {
    std::vector<float> l, r;
    std::vector<float*> ptrs;
    explicit Stereo(int n) : l(n), r(n), ptrs{l.data(), r.data()} {}
};

std::string lowpass(int cutoff) {
    return "import(\"stdfaust.lib\");\nprocess = par(i, 2, fi.lowpass(2, " + std::to_string(cutoff) + "));\n";
}

}  // namespace

TEST_SUITE("faust") {
    TEST_CASE("a simple Faust program compiles and processes audio") {
        auto r = compileFaust("process = *(0.5), *(0.25);", "gain", 48000);
        REQUIRE_MESSAGE(r.processor, r.error);
        r.processor->prepare(48000, 64);
        Stereo s(64);
        std::fill(s.l.begin(), s.l.end(), 1.0f);
        std::fill(s.r.begin(), s.r.end(), 1.0f);
        r.processor->process(s.ptrs.data(), 2, 64, {}, {});
        CHECK(s.l[10] == doctest::Approx(0.5f));
        CHECK(s.r[10] == doctest::Approx(0.25f));
    }

    TEST_CASE("a module is called what it declares, or what it was loaded as") {
        auto plain = compileFaust("process = *(0.5), *(0.25);", "gain", 48000);
        REQUIRE_MESSAGE(plain.processor, plain.error);
        CHECK(std::string(plain.processor->name()) == "gain");
        auto named = compileFaust("declare name \"Half as Loud\";\nprocess = *(0.5), *(0.5);", "gain", 48000);
        REQUIRE_MESSAGE(named.processor, named.error);
        CHECK(std::string(named.processor->name()) == "Half as Loud");
        // An instrument too, where the voices sit inside a mixer of their own.
        auto synth = compileFaust("declare name \"Beep\";\ndeclare options \"[midi:on][nvoices:4]\";\nimport(\"stdfaust.lib\");\n"
                                  "freq = hslider(\"freq\", 440, 20, 20000, 0.01);\ngain = hslider(\"gain\", 0.5, 0, 1, 0.01);\n"
                                  "gate = button(\"gate\");\nprocess = os.osc(freq) * gain * gate;",
                                  "beep", 48000);
        REQUIRE_MESSAGE(synth.processor, synth.error);
        CHECK(std::string(synth.processor->name()) == "Beep");
    }

    TEST_CASE("a module can ask for the clock's key, chord and concert pitch") {
        auto r = compileFaust("key = hslider(\"key [signalbox:key] [hidden:1]\", 0, 0, 4095, 1);\n"
                              "chord = hslider(\"chord [signalbox:chord] [hidden:1]\", 0, 0, 4095, 1);\n"
                              "a4 = hslider(\"a4 [signalbox:a4] [hidden:1]\", 440, 300, 500, 0.01);\n"
                              "process = _, _ : !, ! : key / 4096, chord / 4096 + a4;",
                              "asks", 48000);
        REQUIRE_MESSAGE(r.processor, r.error);
        CHECK(r.processor->parameters().empty());  // none of the three is a knob
        r.processor->prepare(48000, 64);
        Stereo s(64);
        TimeInfo t;
        // No key and no chord: nothing set.
        r.processor->process(s.ptrs.data(), 2, 64, {}, t);
        CHECK(s.l[10] == doctest::Approx(0.0f));
        CHECK(s.r[10] == doctest::Approx(440.0f));
        // D major (steps 0 2 4 5 7 9 11 above D) is D E F# G A B C#; an A minor chord is A C E.
        t.keyRoot = 2;
        t.keyMask = 0b101010110101;
        t.chordRoot = 9;
        t.chordMask = 0b000010001001;
        t.a4 = 432.0f;
        r.processor->process(s.ptrs.data(), 2, 64, {}, t);
        const int d = (1 << 2) | (1 << 4) | (1 << 6) | (1 << 7) | (1 << 9) | (1 << 11) | (1 << 1);
        const int am = (1 << 9) | (1 << 0) | (1 << 4);
        CHECK(s.l[10] == doctest::Approx(d / 4096.0f));
        CHECK(s.r[10] == doctest::Approx(am / 4096.0f + 432.0f));
    }

    TEST_CASE("a module's sliders are parameters that change its sound") {
        auto r = compileFaust("level = hslider(\"level\", 0.5, 0, 1, 0.01);\n"
                              "beat = hslider(\"beat[signalbox:beat]\", 0, 0, 1000, 1);\n"
                              "process = *(level), *(level + beat * 0);",
                              "level", 48000);
        REQUIRE_MESSAGE(r.processor, r.error);
        const auto params = r.processor->parameters();
        REQUIRE(params.size() == 1);  // the clock-fed control is not a parameter
        CHECK(params[0].id == "level");
        CHECK(params[0].defaultValue == doctest::Approx(0.5f));
        CHECK(params[0].max == doctest::Approx(1.0f));
        r.processor->prepare(48000, 64);
        r.processor->setParameter(0, 0.25f);
        Stereo s(64);
        std::fill(s.l.begin(), s.l.end(), 1.0f);
        std::fill(s.r.begin(), s.r.end(), 1.0f);
        r.processor->process(s.ptrs.data(), 2, 64, {}, {});
        CHECK(s.l[10] == doctest::Approx(0.25f));
        CHECK(s.r[10] == doctest::Approx(0.25f));
    }

    TEST_CASE("the Faust standard libraries are available") {
        auto r = compileFaust(lowpass(800), "lowpass", 48000);
        CHECK_MESSAGE(r.processor, r.error);
        MESSAGE("compiled a stereo low-pass in " << r.compileSeconds * 1000.0 << " ms");
    }

    TEST_CASE("a compile error comes back as a message, not a crash") {
        auto r = compileFaust("process = this is not faust;", "broken", 48000);
        CHECK_FALSE(r.processor);
        CHECK_FALSE(r.error.empty());
        MESSAGE("error text: " << r.error);
    }

    TEST_CASE("100 Faust hot swaps during real-time playback: no late blocks, no clicks") {
        constexpr double sr = 48000.0;
        constexpr int n = 128;
        const double blockSeconds = n / sr;
        Slot slot;
        slot.prepare(sr, n, 2);
        slot.setCpuBudget(0.9);
        {
            auto first = compileFaust(lowpass(600), "lp", sr);
            REQUIRE(first.processor);
            slot.requestSwap(std::move(first.processor), 0.0);
        }

        std::atomic<bool> running{true};
        std::atomic<int> lateBlocks{0}, blocks{0};
        float maxStep = 0.0f;
        std::thread audio([&] {
            Stereo s(n);
            double phase = 0.0;
            float last = 0.0f;
            auto deadline = std::chrono::steady_clock::now();
            while (running.load()) {
                for (int i = 0; i < n; ++i) {
                    s.l[i] = s.r[i] = 0.5f * static_cast<float>(std::sin(phase));
                    phase += 2.0 * std::numbers::pi * 110.0 / sr;
                }
                // CPU time: shared CI machines pause threads for their own
                // reasons, which is not lateness this code could cause.
                const double t0 = threadCpuSeconds();
                slot.process(s.ptrs.data(), 2, n, {}, {});
                if (threadCpuSeconds() - t0 > blockSeconds) ++lateBlocks;
                for (int i = 0; i < n; ++i) {
                    maxStep = std::max(maxStep, std::abs(s.l[i] - last));
                    last = s.l[i];
                }
                ++blocks;
                deadline += std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                    std::chrono::duration<double>(blockSeconds));
                std::this_thread::sleep_until(deadline);
            }
        });

        double slowestCompile = 0.0;
        for (int k = 0; k < 100; ++k) {
            // Compile a new version while audio plays, as an editor save would.
            auto r = compileFaust(lowpass(k % 2 ? 600 : 2400), "lp", sr);
            REQUIRE_MESSAGE(r.processor, r.error);
            slowestCompile = std::max(slowestCompile, r.compileSeconds);
            while (slot.swapsCompleted() < k + 1 || slot.isFading()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
            slot.requestSwap(std::move(r.processor), 10.0);
            slot.collectGarbage();
        }
        while (slot.swapsCompleted() < 101) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        running = false;
        audio.join();
        slot.collectGarbage();

        MESSAGE(blocks.load() << " blocks, " << lateBlocks.load() << " late, slowest compile "
                              << slowestCompile * 1000.0 << " ms, largest sample step " << maxStep);
        CHECK(slot.swapsCompleted() == 101);
        CHECK(lateBlocks == 0);
        CHECK_FALSE(slot.bypassedForCpu());
        // A 110 Hz sine at 0.5 moves at most ~0.0072 per sample.
        CHECK(maxStep < 0.02f);
    }

    TEST_CASE("a Faust module too slow for real time is bypassed after one block") {
        constexpr double sr = 48000.0;
        constexpr int n = 128;
        // Hundreds of high-order filters: far too slow for the interpreter.
        auto r = compileFaust("import(\"stdfaust.lib\");\nprocess = _ <: par(i, 600, fi.lowpass(8, 100 + i * 10)) :> _;",
                              "too-slow", sr);
        REQUIRE_MESSAGE(r.processor, r.error);
        Slot slot;
        slot.prepare(sr, n, 2);
        slot.setCpuBudget(0.5);
        slot.requestSwap(std::move(r.processor), 0.0);
        Stereo s(n);
        slot.process(s.ptrs.data(), 2, n, {}, {});
        MESSAGE("one block took " << slot.lastBlockSeconds() * 1000.0 << " ms; the budget is "
                                  << 0.5 * n / sr * 1000.0 << " ms");
        CHECK(slot.bypassedForCpu());
        const double t0 = threadCpuSeconds();
        slot.process(s.ptrs.data(), 2, n, {}, {});
        CHECK(threadCpuSeconds() - t0 < 0.5 * n / sr);
    }

    TEST_CASE("one slightly slow block does not bypass a module; three in a row do") {
        // A processor that uses extra CPU when told to.
        struct Staller : Processor {
            std::atomic<double> stall{0.0};
            void prepare(double, int) override {}
            void process(float* const*, int, int, std::span<const MidiEvent>, const TimeInfo&) override {
                if (const double s = stall.load(); s > 0) spinCpuSeconds(s);
            }
        };
        constexpr double sr = 48000.0;
        constexpr int n = 2048;
        const double limit = 0.5 * n / sr;
        Slot slot;
        slot.prepare(sr, n, 2);
        slot.setCpuBudget(0.5);
        auto owned = std::make_unique<Staller>();
        Staller* p = owned.get();
        slot.requestSwap(std::move(owned), 0.0);
        Stereo s(n);
        slot.process(s.ptrs.data(), 2, n, {}, {});
        CHECK_FALSE(slot.bypassedForCpu());

        p->stall = 1.4 * limit;  // over budget, but under twice it
        slot.process(s.ptrs.data(), 2, n, {}, {});
        p->stall = 0.0;
        slot.process(s.ptrs.data(), 2, n, {}, {});
        CHECK_FALSE(slot.bypassedForCpu());

        p->stall = 1.4 * limit;
        for (int i = 0; i < 3; ++i) slot.process(s.ptrs.data(), 2, n, {}, {});
        CHECK(slot.bypassedForCpu());
    }
}

TEST_SUITE("faust") {
    TEST_CASE("the example Faust files compile, and the broken one explains its error") {
        const char* names[] = {"lowpass", "wobble", "drone", "too-slow", "broken"};
        for (const char* name : names) {
            std::ifstream f(std::string(SIGNALBOX_EXAMPLES_DIR) + "/faust/" + name + ".dsp");
            REQUIRE(f);
            std::stringstream ss;
            ss << f.rdbuf();
            auto r = compileFaust(ss.str(), name, 48000);
            INFO(name << ": " << r.error);
            if (std::string(name) == "broken") {
                CHECK_FALSE(r.processor);
                CHECK(r.error.find("process") != std::string::npos);
            } else {
                CHECK(r.processor);
            }
        }
    }

    TEST_CASE("a Faust instrument's voices follow the pitch bend of their own channel") {
        auto r = compileFaust("import(\"stdfaust.lib\");\ndeclare nvoices \"4\";\n"
                              "freq = hslider(\"freq\", 440, 20, 20000, 0.01);\ngate = button(\"gate\");\n"
                              "gain = hslider(\"gain\", 1, 0, 1, 0.01);\nprocess = os.osc(freq) * gate * gain <: _, _;\n",
                              "sine", 48000);
        REQUIRE_MESSAGE(r.processor, r.error);
        r.processor->prepare(48000, 512);
        // Rising zero crossings over a second of blocks give the frequency.
        auto hertz = [&](std::vector<MidiEvent> first) {
            int crossings = 0;
            float last = 0.0f;
            for (int block = 0; block < 94; ++block) {
                Stereo s(512);
                r.processor->process(s.ptrs.data(), 2, 512, block == 0 ? std::span<const MidiEvent>(first) : std::span<const MidiEvent>(), {});
                if (block < 4) continue;  // let the note settle
                for (float v : s.l) {
                    if (last <= 0.0f && v > 0.0f) ++crossings;
                    last = v;
                }
            }
            return crossings * 48000.0 / (90 * 512.0);
        };
        const MidiEvent on2{0, 0x91, 69, 100}, off2{0, 0x81, 69, 0}, on3{0, 0x92, 69, 100}, off3{0, 0x82, 69, 0};
        CHECK(hertz({on2}) == doctest::Approx(440.0).epsilon(0.005));
        // One semitone up on channel 2 at the starting range of 48: 8192 / 48 = 171 steps.
        const int v = 8192 + 171;
        const MidiEvent bend{0, 0xE1, static_cast<uint8_t>(v & 0x7F), static_cast<uint8_t>(v >> 7)};
        CHECK(hertz({off2, bend, on2}) == doctest::Approx(466.16).epsilon(0.005));
        // Channel 3 has no bend, so its note stays put while channel 2's is bent.
        CHECK(hertz({off2, on3}) == doctest::Approx(440.0).epsilon(0.005));
        // A bend that arrives while the note is held moves it.
        const MidiEvent bend3{0, 0xE2, static_cast<uint8_t>(v & 0x7F), static_cast<uint8_t>(v >> 7)};
        CHECK(hertz({bend3}) == doctest::Approx(466.16).epsilon(0.005));
    }

    TEST_CASE("the sustain pedal holds a Faust instrument's notes until it comes up") {
        auto r = compileFaust("import(\"stdfaust.lib\");\ndeclare nvoices \"4\";\n"
                              "freq = hslider(\"freq\", 440, 20, 20000, 0.01);\ngate = button(\"gate\");\n"
                              "gain = hslider(\"gain\", 1, 0, 1, 0.01);\nprocess = os.osc(freq) * gate * gain * 0.2 <: _, _;\n",
                              "sine", 48000);
        REQUIRE_MESSAGE(r.processor, r.error);
        r.processor->prepare(48000, 512);
        // The level of the block after these messages.
        auto level = [&](std::vector<MidiEvent> first) {
            Stereo s(512);
            r.processor->process(s.ptrs.data(), 2, 512, first, {});
            Stereo next(512);
            r.processor->process(next.ptrs.data(), 2, 512, {}, {});
            double sum = 0.0;
            for (float v : next.l) sum += double(v) * v;
            return std::sqrt(sum / 512.0);
        };
        const double one = 0.2 / std::sqrt(2.0);
        const MidiEvent on{0, 0x90, 69, 127}, off{0, 0x80, 69, 0}, down{0, 0xB0, 64, 127}, up{0, 0xB0, 64, 0};
        // Without the pedal a note ends with its key.
        CHECK(level({on}) == doctest::Approx(one).epsilon(0.02));
        CHECK(level({off}) < 1e-6);
        // With it down, the note rings on after the key, and ends when the pedal comes up.
        CHECK(level({down, on, off}) == doctest::Approx(one).epsilon(0.02));
        CHECK(level({}) == doctest::Approx(one).epsilon(0.02));
        CHECK(level({up}) < 1e-6);
        // A key still under a finger when the pedal comes up keeps sounding.
        CHECK(level({down, on, up}) == doctest::Approx(one).epsilon(0.02));
        CHECK(level({off}) < 1e-6);
        // The same key struck again under the pedal is one note, not two, and the pedal lets go of it.
        level({down, on, off});
        CHECK(level({on, off}) == doctest::Approx(one).epsilon(0.02));
        CHECK(level({up}) < 1e-6);
        // The pedal of one channel leaves the notes of another alone, but the pedal of channel 1 holds
        // them all (an MPE controller sends it there).
        const MidiEvent on2{0, 0x91, 69, 127}, off2{0, 0x81, 69, 0}, down3{0, 0xB2, 64, 127}, up3{0, 0xB2, 64, 0};
        CHECK(level({down3, on2, off2}) < 1e-6);
        CHECK(level({up3}) < 1e-6);
        CHECK(level({down, on2, off2}) == doctest::Approx(one).epsilon(0.02));
        CHECK(level({up}) < 1e-6);
        // All notes off ends what the pedal holds, and nothing is owed an end after it.
        level({down, on, off});
        CHECK(level({MidiEvent{0, 0xB0, 123, 0}}) < 1e-6);
        CHECK(level({up, on}) == doctest::Approx(one).epsilon(0.02));
        CHECK(level({off}) < 1e-6);
    }

    TEST_CASE("a control that picks one of a few things carries their names") {
        const std::string code =
            "import(\"stdfaust.lib\");\n"
            "mode = nentry(\"[1]mode [style:menu{'Low-pass':0;'Band-pass':1;'High-pass':2}]\", 1, 0, 2, 1);\n"
            "pick = nentry(\"[2]pick [style:radio{'B':1;'A':0}]\", 0, 0, 1, 1);\n"
            "on = checkbox(\"[3]on\");\n"
            "short = nentry(\"[4]short [style:menu{'Only':0;'Two':1}]\", 0, 0, 2, 1);\n"
            "gaps = nentry(\"[5]gaps [style:menu{'Zero':0;'Two':2}]\", 0, 0, 1, 1);\n"
            "plain = hslider(\"[6]plain [style:knob]\", 0.5, 0, 1, 0.01);\n"
            "process = _ * (mode + pick + on + short + gaps + plain);\n";
        auto r = compileFaust(code, "choices", 48000.0);
        REQUIRE_MESSAGE(r.processor, r.error);
        const auto params = r.processor->parameters();
        auto choices = [&](const std::string& id) {
            for (const auto& p : params)
                if (p.id == id) return p.choices;
            FAIL("no parameter " << id);
            return std::vector<std::string>{};
        };
        CHECK(choices("mode") == std::vector<std::string>{"Low-pass", "Band-pass", "High-pass"});
        // Names go by their numbers, whatever order they are written in.
        CHECK(choices("pick") == std::vector<std::string>{"A", "B"});
        CHECK(choices("on") == std::vector<std::string>{"Off", "On"});
        // Names that do not cover the range, or skip a number, are left out.
        CHECK(choices("short").empty());
        CHECK(choices("gaps").empty());
        CHECK(choices("plain").empty());
        // The names are not part of the parameter's id.
        for (const auto& p : params) CHECK(p.id.find('[') == std::string::npos);
    }

    TEST_CASE("a control carries its unit, and a log scale puts the geometric middle at the middle") {
        const std::string code =
            "import(\"stdfaust.lib\");\n"
            "cutoff = hslider(\"[1]cutoff [unit:Hz] [scale:log]\", 1000, 20, 20000, 1);\n"
            "threshold = hslider(\"[2]threshold [unit:dB]\", -18, -60, 0, 0.1);\n"
            "around = hslider(\"[3]around [scale:log]\", 0, -1, 1, 0.01);\n"
            "plain = hslider(\"[4]plain\", 0.5, 0, 1, 0.01);\n"
            "process = fi.lowpass(1, cutoff) * ba.db2linear(threshold) * (1 + around) * plain;\n";
        auto r = compileFaust(code, "units", 48000.0);
        REQUIRE_MESSAGE(r.processor, r.error);
        auto param = [&](const std::string& id) {
            for (const auto& p : r.processor->parameters())
                if (p.id == id) return p;
            FAIL("no parameter " << id);
            return ParameterInfo{};
        };
        CHECK(param("cutoff").unit == "Hz");
        CHECK(param("cutoff").skewed());
        CHECK(param("cutoff").mid == doctest::Approx(632.46).epsilon(0.001));
        // A range across -1 is not a skewed one (the old "no middle" was -1).
        CHECK(param("threshold").unit == "dB");
        CHECK_FALSE(param("threshold").skewed());
        // A log scale needs a range above zero.
        CHECK_FALSE(param("around").skewed());
        CHECK(param("plain").unit.empty());
        CHECK_FALSE(param("plain").skewed());
    }

    TEST_CASE("an instrument's effect runs once on the mixed voices, and one that does not compile is reported") {
        const std::string voice = "import(\"stdfaust.lib\");\ndeclare nvoices \"4\";\n"
                                  "freq = hslider(\"freq\", 440, 20, 20000, 0.01);\ngate = button(\"gate\");\n"
                                  "gain = hslider(\"gain\", 1, 0, 1, 0.01);\nprocess = os.osc(freq) * gate * 0.5;\n";
        auto level = [](FaustCompileResult& r) {
            REQUIRE_MESSAGE(r.processor, r.error);
            r.processor->prepare(48000, 512);
            const MidiEvent on{0, 0x90, 69, 127};
            double top = 0.0, apart = 0.0;
            for (int block = 0; block < 20; ++block) {
                Stereo s(512);
                r.processor->process(s.ptrs.data(), 2, 512, block == 0 ? std::span<const MidiEvent>(&on, 1) : std::span<const MidiEvent>(), {});
                for (size_t i = 0; i < s.l.size(); ++i) {
                    top = std::max(top, std::abs(double(s.l[i])));
                    apart = std::max(apart, std::abs(double(s.l[i]) - s.r[i]));
                }
            }
            return std::pair<double, double>{top, apart};
        };
        auto plain = compileFaust(voice, "plain", 48000);
        CHECK(plain.warnings.empty());
        CHECK(level(plain).first == doctest::Approx(0.5).epsilon(0.01));
        // The word in a comment is not a definition.
        auto comment = compileFaust(voice + "// no effect = here\n", "comment", 48000);
        CHECK(comment.warnings.empty());

        auto halved = compileFaust(voice + "effect = *(0.5);\n", "halved", 48000);
        CHECK(halved.warnings.empty());
        CHECK(level(halved).first == doctest::Approx(0.25).epsilon(0.01));
        // A one-sided voice into a two-sided effect: the sides can differ.
        auto sided = compileFaust(voice + "effect = _ <: _, *(0.5);\n", "sided", 48000);
        CHECK(sided.warnings.empty());
        CHECK(level(sided).second == doctest::Approx(0.25).epsilon(0.01));

        auto broken = compileFaust(voice + "effect = *(nothingByThisName);\n", "broken", 48000);
        REQUIRE(broken.warnings.size() == 1);
        CHECK(broken.warnings[0].find("effect") != std::string::npos);
        CHECK(broken.warnings[0].find("nothingByThisName") != std::string::npos);
        CHECK(level(broken).first == doctest::Approx(0.5).epsilon(0.01));
    }

    TEST_CASE("pressure and timbre reach the voice of their own channel through tagged controls") {
        auto r = compileFaust("declare nvoices \"4\";\n"
                              "freq = hslider(\"freq\", 440, 20, 20000, 0.01);\ngate = button(\"gate\");\n"
                              "gain = hslider(\"gain\", 1, 0, 1, 0.01);\n"
                              "p = hslider(\"p [signalbox:pressure]\", 0.9, 0, 1, 0.001);\n"
                              "t = hslider(\"t [signalbox:timbre]\", 0.1, 0, 1, 0.001);\n"
                              "process = gate * (p + 10 * t) <: _, _;\n",
                              "expr", 48000);
        REQUIRE_MESSAGE(r.processor, r.error);
        // The tagged sliders are fed by notes, so they are not parameters.
        CHECK(r.processor->parameters().empty());
        r.processor->prepare(48000, 64);
        auto level = [&](std::vector<MidiEvent> events) {
            Stereo s(64);
            r.processor->process(s.ptrs.data(), 2, 64, events, {});
            return s.l[60];
        };
        const MidiEvent on2{0, 0x91, 60, 127}, on3{0, 0x92, 64, 127}, off2{0, 0x81, 60, 0};
        // At rest: pressure 0 and timbre 0.5, whatever the sliders start at.
        CHECK(level({on2}) == doctest::Approx(5.0f));
        const MidiEvent press2{0, 0xD1, 127, 0}, timbre2{0, 0xB1, 74, 0};
        CHECK(level({press2}) == doctest::Approx(6.0f));
        CHECK(level({timbre2}) == doctest::Approx(1.0f));
        // A second note on another channel keeps its own values.
        CHECK(level({on3}) == doctest::Approx(1.0f + 5.0f));
        CHECK(level({off2}) == doctest::Approx(5.0f));
    }
}
