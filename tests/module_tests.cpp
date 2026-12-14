// SPDX-License-Identifier: AGPL-3.0-or-later
// Offline render tests for the starter Faust modules in modules/: the synth,
// the sampler and the four effects. Each test compiles the real .dsp file,
// renders it with MIDI notes or a test signal, and checks what a listener
// would check (pitch, level, echo timing, decay). Each module's render is also
// compared with tests/references/modules/<name>.wav, so an accidental change
// to a module's sound is caught. When a change is intended, regenerate with
//
//   SIGNALBOX_UPDATE_REFERENCES=1 ctest -R faust.modules
//
// and listen to the new files before committing them.
#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <numbers>
#include <sstream>
#include <numeric>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "signalbox/FaustModule.h"
#include "signalbox/Wav.h"

using namespace signalbox;
namespace fs = std::filesystem;

namespace {

constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

std::string modulePath(const std::string& rel) { return std::string(SIGNALBOX_MODULES_DIR) + "/" + rel; }

FaustCompileResult load(const std::string& rel, std::map<std::string, float> params = {}) {
    std::ifstream f(modulePath(rel));
    REQUIRE_MESSAGE(f, "missing module " << rel);
    std::stringstream ss;
    ss << f.rdbuf();
    FaustCompileOptions opts;
    opts.sourcePath = modulePath(rel);
    opts.parameterValues = std::move(params);
    auto r = compileFaust(ss.str(), fs::path(rel).stem().string(), kRate, opts);
    REQUIRE_MESSAGE(r.processor, rel << ": " << r.error);
    for (const auto& w : r.warnings) MESSAGE(rel << " warning: " << w);
    return r;
}

struct Note {
    double start, end;  // seconds
    int pitch;
    int velocity = 100;
};

struct RenderResult {
    AudioData audio;
    double seconds = 0.0;  // wall-clock time spent rendering
};

// Renders `seconds` of a processor in blocks, feeding `input` (may be empty)
// and note events at their exact sample, on a clock at `bpm`.
RenderResult render(Processor& p, double seconds, const AudioData* input = nullptr, std::vector<Note> notes = {},
                    double bpm = 120.0, const AudioData* key = nullptr,
                    const std::function<void(double)>& before = {}) {
    const int total = static_cast<int>(seconds * kRate);
    RenderResult out;
    out.audio.sampleRate = kRate;
    out.audio.channels.assign(2, std::vector<float>(static_cast<size_t>(total), 0.0f));
    p.prepare(kRate, kBlock);

    struct Ev {
        int64_t at;
        MidiEvent e;
    };
    std::vector<Ev> events;
    for (const auto& n : notes) {
        events.push_back({static_cast<int64_t>(n.start * kRate), {0, 0x90, static_cast<uint8_t>(n.pitch), static_cast<uint8_t>(n.velocity)}});
        events.push_back({static_cast<int64_t>(n.end * kRate), {0, 0x80, static_cast<uint8_t>(n.pitch), 0}});
    }
    std::stable_sort(events.begin(), events.end(), [](const Ev& a, const Ev& b) { return a.at < b.at; });

    std::vector<float> l(kBlock), r(kBlock), kl(kBlock), kr(kBlock);
    float* ptrs[2] = {l.data(), r.data()};
    const float* keyPtrs[2] = {kl.data(), kr.data()};
    std::vector<MidiEvent> midi;
    size_t next = 0;
    const auto t0 = std::chrono::steady_clock::now();
    for (int pos = 0; pos < total; pos += kBlock) {
        const int n = std::min(kBlock, total - pos);
        for (int i = 0; i < n; ++i) {
            const size_t s = static_cast<size_t>(pos + i);
            l[i] = input && s < input->numFrames() ? input->channels[0][s] : 0.0f;
            r[i] = input && s < input->numFrames() ? input->channels[1][s] : 0.0f;
        }
        midi.clear();
        while (next < events.size() && events[next].at < pos + n) {
            MidiEvent e = events[next].e;
            e.offset = static_cast<int>(events[next].at - pos);
            midi.push_back(e);
            ++next;
        }
        TimeInfo t;
        t.sampleRate = kRate;
        t.bpm = bpm;
        t.playing = true;
        t.quarterPosition = pos / kRate * bpm / 60.0;
        if (before) before(pos / kRate);
        if (key) {
            for (int i = 0; i < n; ++i) {
                const size_t at = static_cast<size_t>(pos + i);
                kl[i] = at < key->numFrames() ? key->channels[0][at] : 0.0f;
                kr[i] = at < key->numFrames() ? key->channels[1][at] : 0.0f;
            }
            p.setSidechain(keyPtrs, 2);
        }
        p.process(ptrs, 2, n, midi, t);
        for (int i = 0; i < n; ++i) {
            out.audio.channels[0][static_cast<size_t>(pos + i)] = l[i];
            out.audio.channels[1][static_cast<size_t>(pos + i)] = r[i];
        }
    }
    out.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    return out;
}

double rms(const AudioData& a, double from, double to, int ch = 0) {
    const size_t s0 = static_cast<size_t>(from * kRate), s1 = std::min(a.numFrames(), static_cast<size_t>(to * kRate));
    double sum = 0.0;
    for (size_t i = s0; i < s1; ++i) sum += double(a.channels[ch][i]) * a.channels[ch][i];
    return s1 > s0 ? std::sqrt(sum / double(s1 - s0)) : 0.0;
}

double peak(const AudioData& a) {
    double p = 0.0;
    for (const auto& ch : a.channels)
        for (float v : ch) p = std::max(p, double(std::abs(v)));
    return p;
}

bool allFinite(const AudioData& a) {
    for (const auto& ch : a.channels)
        for (float v : ch)
            if (!std::isfinite(v)) return false;
    return true;
}

// Strongest frequency between lo and hi Hz in a window, by autocorrelation.
double pitchOf(const AudioData& a, double from, double to, double lo = 50, double hi = 2000) {
    const size_t s0 = static_cast<size_t>(from * kRate), s1 = static_cast<size_t>(to * kRate);
    const auto& x = a.channels[0];
    double best = 0.0;
    int bestLag = 0;
    for (int lag = static_cast<int>(kRate / hi); lag <= static_cast<int>(kRate / lo); ++lag) {
        double c = 0.0;
        for (size_t i = s0; i + lag < s1; ++i) c += double(x[i]) * x[i + static_cast<size_t>(lag)];
        if (c > best) {
            best = c;
            bestLag = lag;
        }
    }
    // The first strong peak is the period; prefer the shortest lag within 90% of the best.
    for (int lag = static_cast<int>(kRate / hi); lag < bestLag; ++lag) {
        double c = 0.0;
        for (size_t i = s0; i + lag < s1; ++i) c += double(x[i]) * x[i + static_cast<size_t>(lag)];
        double cPrev = 0.0, cNext = 0.0;
        for (size_t i = s0; i + lag + 1 < s1; ++i) {
            cPrev += double(x[i]) * x[i + static_cast<size_t>(lag) - 1];
            cNext += double(x[i]) * x[i + static_cast<size_t>(lag) + 1];
        }
        if (c > 0.9 * best && c >= cPrev && c >= cNext) {
            bestLag = lag;
            break;
        }
    }
    return bestLag ? kRate / bestLag : 0.0;
}

AudioData sine(double hz, double seconds, double level) {
    AudioData a;
    a.sampleRate = kRate;
    const size_t n = static_cast<size_t>(seconds * kRate);
    a.channels.assign(2, std::vector<float>(n));
    for (size_t i = 0; i < n; ++i)
        a.channels[0][i] = a.channels[1][i] = static_cast<float>(level * std::sin(2 * std::numbers::pi * hz * i / kRate));
    return a;
}

// How strong one pitch is in the second half of a render (one side).
double partialAt(const AudioData& a, double hz, int ch = 0) {
    double re = 0.0, im = 0.0;
    const size_t from = a.numFrames() / 2, n = a.numFrames() - from;
    for (size_t i = from; i < a.numFrames(); ++i) {
        const double w = 2 * std::numbers::pi * hz * double(i) / kRate;
        re += a.channels[ch][i] * std::cos(w);
        im += a.channels[ch][i] * std::sin(w);
    }
    return 2.0 * std::sqrt(re * re + im * im) / double(n);
}

AudioData impulse(double seconds) {
    AudioData a;
    a.sampleRate = kRate;
    a.channels.assign(2, std::vector<float>(static_cast<size_t>(seconds * kRate), 0.0f));
    a.channels[0][0] = a.channels[1][0] = 1.0f;
    return a;
}

// Steady noise on both sides, the same every run.
AudioData hiss(double seconds, double level) {
    AudioData a;
    a.sampleRate = kRate;
    const size_t n = static_cast<size_t>(seconds * kRate);
    a.channels.assign(2, std::vector<float>(n));
    uint32_t seed = 4242;
    for (size_t i = 0; i < n; ++i) {
        seed = seed * 1664525u + 1013904223u;
        a.channels[0][i] = a.channels[1][i] = static_cast<float>(((seed >> 8) / double(1 << 24) * 2.0 - 1.0) * level);
    }
    return a;
}

// How much sound there is between two pitches in the second half of a render.
double bandAt(const AudioData& a, double from, double to) {
    double sum = 0.0;
    for (double hz = from; hz <= to; hz += 10.0) {
        const double v = partialAt(a, hz);
        sum += v * v;
    }
    return std::sqrt(sum);
}

// A short musical test signal: plucked tones and a noise hit, to render the
// effects with for their reference files.
AudioData phrase(double seconds) {
    AudioData a;
    a.sampleRate = kRate;
    const size_t n = static_cast<size_t>(seconds * kRate);
    a.channels.assign(2, std::vector<float>(n, 0.0f));
    const double hits[][2] = {{0.0, 110.0}, {0.25, 220.0}, {0.5, 330.0}, {0.75, 440.0}};
    uint32_t seed = 12345;
    for (size_t i = 0; i < n; ++i) {
        const double t = i / kRate;
        double s = 0.0;
        for (const auto& h : hits)
            if (t >= h[0]) s += 0.3 * std::exp(-(t - h[0]) * 6) * std::sin(2 * std::numbers::pi * h[1] * (t - h[0]));
        seed = seed * 1664525u + 1013904223u;
        const double noise = (seed >> 8) / double(1 << 24) * 2.0 - 1.0;
        if (t >= 1.0) s += 0.3 * std::exp(-(t - 1.0) * 30) * noise;
        a.channels[0][i] = static_cast<float>(s);
        a.channels[1][i] = static_cast<float>(s * 0.8);
    }
    return a;
}

// Compares a render with its reference WAV, or writes the reference when
// SIGNALBOX_UPDATE_REFERENCES is set.
void checkReference(const std::string& name, const AudioData& audio) {
    const fs::path dir = fs::path(SIGNALBOX_REFERENCES_DIR) / "modules";
    const fs::path path = dir / (name + ".wav");
    if (std::getenv("SIGNALBOX_UPDATE_REFERENCES")) {
        fs::create_directories(dir);
        REQUIRE(writeWav(path.string(), audio, 16));
        MESSAGE("updated reference " << path.string());
        return;
    }
    AudioData ref;
    std::string err;
    REQUIRE_MESSAGE(readWav(path.string(), ref, err),
                    "no reference for " << name << " (" << err << "); run with SIGNALBOX_UPDATE_REFERENCES=1");
    REQUIRE(ref.channels.size() == audio.channels.size());
    REQUIRE(ref.numFrames() == audio.numFrames());
    // 16-bit references are about 3e-5 per step; Faust's math functions can
    // differ by a few ulps between machines and recursive filters carry that
    // along, so allow a little more than the engine's render tests.
    double maxDiff = 0.0;
    size_t firstOver = 0, over = 0;
    for (size_t c = 0; c < ref.channels.size(); ++c)
        for (size_t i = 0; i < ref.numFrames(); ++i) {
            const double d = std::abs(double(ref.channels[c][i]) - audio.channels[c][i]);
            maxDiff = std::max(maxDiff, d);
            if (d > 1e-3 && over++ == 0) firstOver = i;
        }
    INFO(name << ": max difference " << maxDiff << ", first over tolerance at " << firstOver / kRate << " s");
    CHECK(over == 0);
}

// Interpreted Faust must keep up with real time with room to spare.
void checkSpeed(const std::string& name, const RenderResult& r) {
    const double ratio = r.seconds / (r.audio.numFrames() / kRate);
    MESSAGE(name << " used " << ratio * 100.0 << "% of real time");
    CHECK(ratio < 0.5);
}

}  // namespace

TEST_SUITE("modules") {
    TEST_CASE("every module in modules/ compiles without warnings") {
        int count = 0;
        for (const auto& entry : fs::recursive_directory_iterator(SIGNALBOX_MODULES_DIR)) {
            if (entry.path().extension() != ".dsp") continue;
            ++count;
            const auto rel = fs::relative(entry.path(), SIGNALBOX_MODULES_DIR).string();
            auto r = load(rel);
            INFO(rel);
            CHECK(r.warnings.empty());
        }
        CHECK(count >= 6);
    }

    TEST_CASE("every Faust file in the example extensions compiles without warnings") {
        int count = 0;
        for (const auto& entry : fs::recursive_directory_iterator(SIGNALBOX_EXTENSIONS_DIR)) {
            if (entry.path().extension() != ".dsp") continue;
            ++count;
            const auto rel = fs::relative(entry.path(), SIGNALBOX_MODULES_DIR).string();
            auto r = load(rel);
            INFO(rel);
            CHECK(r.warnings.empty());
        }
        CHECK(count >= 2);
    }

    TEST_CASE("drums: each GM drum note plays its own drum, which rings out by itself") {
        auto m = load("instruments/drums.dsp");
        CHECK(m.processor->isInstrument());
        // One short note (10 ms) per drum, half a second apart.
        const int drums[] = {36, 37, 38, 39, 42, 46, 45, 48};
        std::vector<Note> notes;
        for (int i = 0; i < 8; ++i) notes.push_back({0.5 * i + 0.1, 0.5 * i + 0.11, drums[i]});
        notes.push_back({0.02, 0.03, 60});  // not a drum: silence
        auto r = render(*m.processor, 4.1, nullptr, notes);
        const auto& a = r.audio;
        CHECK(allFinite(a));
        CHECK(peak(a) < 1.0);
        CHECK(rms(a, 0.0, 0.09) < 1e-6);
        std::vector<double> body;
        for (int i = 0; i < 8; ++i) {
            CAPTURE(drums[i]);
            const double t = 0.5 * i + 0.1;
            body.push_back(rms(a, t, t + 0.05));
            CHECK(body.back() > 0.01);                  // sounds although the note was only 10 ms
            CHECK(rms(a, t + 0.45, t + 0.5) < body.back() * 0.5);  // and dies away before the next
        }
        // The kick is low and the closed hat bright: count zero crossings.
        auto crossings = [&](double from, double to) {
            int n = 0;
            for (size_t i = static_cast<size_t>(from * kRate) + 1; i < static_cast<size_t>(to * kRate); ++i)
                n += (a.channels[0][i - 1] < 0) != (a.channels[0][i] < 0);
            return n / (to - from) / 2.0;  // roughly Hz
        };
        CHECK(crossings(0.15, 0.3) < 120.0);
        CHECK(crossings(2.1, 2.14) > 3000.0);
        // The open hat lasts longer than the closed one.
        CHECK(rms(a, 2.6 + 0.12, 2.6 + 0.2) > rms(a, 2.1 + 0.12, 2.1 + 0.2) * 4);
        checkSpeed("drums", r);
        checkReference("drums", a);
    }

    TEST_CASE("synth: plays MIDI notes at the right pitch, polyphonically, and releases") {
        // No sub-octave (it would make the true fundamental an octave lower)
        // and a short release so the gap between notes is clearly silent.
        auto m = load("instruments/synth.dsp", {{"sub", 0.f}, {"release", 0.1f}});
        CHECK(m.voices == 8);
        CHECK(m.processor->isInstrument());
        // A4 alone, then a C major chord.
        auto r = render(*m.processor, 3.0, nullptr,
                        {{0.25, 1.0, 69}, {1.5, 2.2, 60}, {1.5, 2.2, 64}, {1.5, 2.2, 67}});
        const auto& a = r.audio;
        CHECK(allFinite(a));
        CHECK(rms(a, 0.0, 0.24) < 1e-6);               // silent before the first note
        CHECK(rms(a, 0.3, 0.9) > 0.02);                // sounding while held
        CHECK(pitchOf(a, 0.4, 0.9) == doctest::Approx(440.0).epsilon(0.02));
        CHECK(rms(a, 1.3, 1.45) < rms(a, 0.3, 0.9) * 0.05);  // released and faded
        CHECK(rms(a, 1.6, 2.1) > rms(a, 0.3, 0.9) * 1.2);    // three notes louder than one
        CHECK(rms(a, 2.9, 3.0) < 1e-4);                // chord released
        CHECK(peak(a) < 1.0);
        checkSpeed("synth (4 voices)", r);
        // The reference uses the starting values, as someone loading the file hears it.
        auto def = load("instruments/synth.dsp");
        auto d = render(*def.processor, 3.0, nullptr, {{0.25, 1.0, 45}, {1.5, 2.2, 60}, {1.5, 2.2, 64}, {1.5, 2.2, 67}});
        checkReference("synth", d.audio);
    }

    TEST_CASE("synth: a note starts on the exact sample it was scheduled for") {
        auto m = load("instruments/synth.dsp");
        // 0.5 s is sample 24000, in the middle of a 256-sample block.
        auto r = render(*m.processor, 0.6, nullptr, {{0.5, 0.6, 69}});
        const auto& x = r.audio.channels[0];
        size_t first = 0;
        while (first < x.size() && x[first] == 0.0f) ++first;
        CHECK(first >= 24000);
        CHECK(first <= 24001);
    }

    TEST_CASE("synth: 8 voices at once stay within the CPU budget") {
        auto m = load("instruments/synth.dsp");
        std::vector<Note> chord;
        for (int i = 0; i < 8; ++i) chord.push_back({0.0, 2.0, 48 + i * 3});
        auto r = render(*m.processor, 2.0, nullptr, chord);
        CHECK(allFinite(r.audio));
        CHECK(peak(r.audio) < 1.0);  // the soft clip keeps a dense chord in range
        checkSpeed("synth (8 voices)", r);
    }

    TEST_CASE("sampler: plays the sample at the root note, an octave up twice as fast") {
        auto m = load("instruments/sampler.dsp");
        CHECK(m.warnings.empty());
        CHECK(m.processor->isInstrument());
        AudioData bell;
        std::string err;
        REQUIRE(readWav(std::string(SIGNALBOX_MODULES_DIR) + "/samples/bell-c4.wav", bell, err));

        auto r = render(*m.processor, 4.5, nullptr, {{0.1, 1.9, 60}, {2.5, 4.4, 72}});
        const auto& a = r.audio;
        CHECK(allFinite(a));
        CHECK(pitchOf(a, 0.2, 0.5, 100, 1000) == doctest::Approx(261.63).epsilon(0.02));
        CHECK(pitchOf(a, 2.6, 2.8, 100, 1000) == doctest::Approx(523.25).epsilon(0.02));
        // The 1.6 s sample ends after 1.6 s at the root, 0.8 s an octave up.
        CHECK(rms(a, 1.0, 1.5) > 1e-3);
        CHECK(rms(a, 1.75, 1.85) < 1e-5);
        CHECK(rms(a, 3.4, 4.3) < 1e-5);
        // At the root note it reproduces the file (velocity 100, -6 dB volume).
        const double expected = rms(bell, 0.1, 0.5) * (100.0 / 127.0) * 0.5012;
        CHECK(rms(a, 0.2, 0.6) == doctest::Approx(expected).epsilon(0.05));
        checkReference("sampler", a);
        checkSpeed("sampler", r);
    }

    TEST_CASE("sampler: a missing sample loads with a warning and plays silence") {
        std::ifstream f(modulePath("instruments/sampler.dsp"));
        std::stringstream ss;
        ss << f.rdbuf();
        std::string code = ss.str();
        const auto at = code.find("bell-c4.wav");
        REQUIRE(at != std::string::npos);
        code.replace(at, 11, "no-such-file.wav");
        auto r = compileFaust(code, "sampler", kRate, {});
        REQUIRE_MESSAGE(r.processor, r.error);
        REQUIRE(r.warnings.size() == 1);
        CHECK(r.warnings[0].find("no-such-file.wav") != std::string::npos);
        auto out = render(*r.processor, 0.5, nullptr, {{0.0, 0.4, 60}});
        CHECK(allFinite(out.audio));
        CHECK(peak(out.audio) == 0.0);
    }

    TEST_CASE("eq: flat settings leave the level unchanged at every frequency") {
        // The shelves shift phase slightly even at 0 dB, so this compares
        // levels, not individual samples.
        for (double hz : {30.0, 100.0, 300.0, 1000.0, 3000.0, 8000.0, 16000.0}) {
            auto m = load("effects/eq.dsp");
            const auto in = sine(hz, 0.5, 0.25);
            auto r = render(*m.processor, 0.5, &in);
            const double db = 20 * std::log10(rms(r.audio, 0.25, 0.5) / rms(in, 0.25, 0.5));
            INFO(hz << " Hz: " << db << " dB");
            CHECK(std::abs(db) < 0.1);
        }
    }

    TEST_CASE("eq: each band boosts and cuts where it should") {
        struct Case {
            std::map<std::string, float> params;
            double hz;
            double expectDb;
        };
        const Case cases[] = {
            {{{"low gain", 12.f}}, 40.0, 12.0},     {{{"low gain", 12.f}}, 5000.0, 0.0},
            {{{"mid gain", -12.f}}, 1000.0, -12.0}, {{{"mid gain", -12.f}}, 60.0, 0.0},
            {{{"high gain", 6.f}}, 15000.0, 6.0},   {{{"low cut", 400.f}}, 50.0, -36.0},
            {{{"high cut", 2000.f}}, 16000.0, -36.0},
        };
        for (const auto& c : cases) {
            auto m = load("effects/eq.dsp", c.params);
            const auto in = sine(c.hz, 1.0, 0.25);
            auto r = render(*m.processor, 1.0, &in);
            const double db = 20 * std::log10(rms(r.audio, 0.5, 1.0) / rms(in, 0.5, 1.0));
            INFO(c.params.begin()->first << " = " << c.params.begin()->second << " at " << c.hz << " Hz: " << db << " dB");
            if (c.expectDb <= -36.0) CHECK(db < -30.0);  // a cut: just "far down"
            else CHECK(std::abs(db - c.expectDb) < 1.5);
        }
        auto m = load("effects/eq.dsp", {{"low gain", 6.f}, {"mid gain", -4.f}, {"high gain", 3.f}, {"low cut", 40.f}});
        const auto in = phrase(2.0);
        auto r = render(*m.processor, 2.0, &in);
        checkReference("eq", r.audio);
        checkSpeed("eq", r);
    }

    TEST_CASE("leveler: quiet sound comes up and loud sound down to the target over seconds, no further than range, and it waits through silence") {
        auto db = [](const AudioData& a, double from, double to) { return 20.0 * std::log10(std::max(rms(a, from, to), 1e-9)); };
        auto ridden = [&](const AudioData& in, std::map<std::string, float> p) {
            auto a = render(*load("effects/leveler.dsp", std::move(p)).processor, in.numFrames() / kRate, &in).audio;
            CHECK(allFinite(a));
            return a;
        };
        // A sine at 0.1 is -23 dB: it comes up 5 dB to the target of -18.
        const auto quiet = sine(220.0, 6.0, 0.1);
        const auto up = ridden(quiet, {{"speed", 0.5f}});
        CHECK(db(quiet, 5.0, 6.0) == doctest::Approx(-23.0).epsilon(0.01));
        CHECK(db(up, 5.0, 6.0) == doctest::Approx(-18.0).epsilon(0.01));
        // It starts as it came and gets there by and by: sooner when speed is short.
        CHECK(db(up, 0.0, 0.05) < -22.0);
        const auto slowly = ridden(quiet, {{"speed", 4.f}});
        CHECK(db(slowly, 1.0, 1.2) < db(up, 1.0, 1.2) - 2.0);
        CHECK(db(slowly, 1.0, 1.2) > -23.0);
        // A sine at 0.8 is -4.9 dB: 13 too loud, but it only goes down as far as range lets it.
        const auto loud = sine(220.0, 6.0, 0.8);
        CHECK(db(ridden(loud, {{"speed", 0.5f}}), 5.0, 6.0) == doctest::Approx(-13.9).epsilon(0.01));
        CHECK(db(ridden(loud, {{"speed", 0.5f}, {"range", 18.f}}), 5.0, 6.0) == doctest::Approx(-18.0).epsilon(0.01));
        CHECK(db(ridden(loud, {{"range", 0.f}}), 5.0, 6.0) == doctest::Approx(-4.95).epsilon(0.01));
        CHECK(db(ridden(loud, {{"speed", 0.5f}, {"range", 18.f}, {"target", -10.f}}), 5.0, 6.0) == doctest::Approx(-10.0).epsilon(0.01));
        // Through two seconds of silence it stays where it was, so the sound comes back at the target.
        AudioData gap = sine(220.0, 6.0, 0.1);
        for (auto& ch : gap.channels) std::fill(ch.begin() + long(3.0 * kRate), ch.begin() + long(5.0 * kRate), 0.0f);
        const auto held = ridden(gap, {{"speed", 0.5f}});
        CHECK(db(held, 5.05, 5.15) == doctest::Approx(-18.0).epsilon(0.03));
        // Sound under `wait` is left alone too.
        const auto faint = sine(220.0, 3.0, 0.002);
        CHECK(db(ridden(faint, {{"speed", 0.2f}}), 2.0, 3.0) == doctest::Approx(db(faint, 2.0, 3.0)).epsilon(0.001));
        CHECK(db(ridden(faint, {{"speed", 0.2f}, {"wait", -80.f}}), 2.0, 3.0) > db(faint, 2.0, 3.0) + 8.0);
        // Both sides get the same turn.
        AudioData lean = sine(220.0, 3.0, 0.1);
        for (auto& v : lean.channels[1]) v *= 0.5f;
        const auto both = ridden(lean, {{"speed", 0.3f}});
        CHECK(rms(both, 2.0, 3.0, 1) == doctest::Approx(rms(both, 2.0, 3.0, 0) * 0.5).epsilon(0.001));

        const auto ph = phrase(3.0);
        auto ref = render(*load("effects/leveler.dsp", {{"speed", 0.5f}}).processor, 3.0, &ph);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("leveler", ref.audio);
        checkSpeed("leveler", ref);
    }

    TEST_CASE("compressor: turns loud signals down by the ratio and leaves quiet ones alone") {
        auto m = load("effects/compressor.dsp", {{"knee", 0.f}, {"threshold", -20.f}, {"ratio", 4.f}});
        // A square wave at -2 dBFS (a steady level, so the detector does not
        // ripple) is 18 dB over the threshold; 4:1 leaves 4.5 dB over.
        auto loud = sine(1000.0, 1.0, 1.0);
        for (auto& ch : loud.channels)
            for (auto& v : ch) v = static_cast<float>((v >= 0 ? 1.0 : -1.0) * std::pow(10.0, -2.0 / 20));
        auto r = render(*m.processor, 1.0, &loud);
        double outPeak = 0.0;
        for (size_t i = static_cast<size_t>(0.8 * kRate); i < r.audio.numFrames(); ++i)
            outPeak = std::max(outPeak, double(std::abs(r.audio.channels[0][i])));
        const double outPeakDb = 20 * std::log10(outPeak);
        INFO("loud sine came out at " << outPeakDb << " dBFS peak");
        CHECK(std::abs(outPeakDb - (-20.0 + 18.0 / 4.0)) < 0.25);

        // Its gain reduction meter is a readout: 18 dB over at 4:1 is 13.5 dB down.
        const auto shown = m.processor->readouts();
        REQUIRE(shown.size() == 1);
        CHECK(shown[0].id == "gain reduction");
        CHECK(shown[0].unit == "dB");
        CHECK(shown[0].min == -40.0f);
        CHECK(shown[0].max == 0.0f);
        CHECK(m.processor->readout(0) == doctest::Approx(-13.5f).epsilon(0.03));
        CHECK(m.processor->readout(7) == 0.0f);

        auto m2 = load("effects/compressor.dsp", {{"knee", 0.f}, {"threshold", -20.f}, {"ratio", 4.f}});
        const auto quiet = sine(1000.0, 1.0, std::pow(10.0, -30.0 / 20));
        auto q = render(*m2.processor, 1.0, &quiet);
        CHECK(rms(q.audio, 0.5, 1.0) == doctest::Approx(rms(quiet, 0.5, 1.0)).epsilon(0.01));

        auto m3 = load("effects/compressor.dsp", {{"makeup", 6.f}});
        const auto in = phrase(2.0);
        auto ref = render(*m3.processor, 2.0, &in);
        CHECK(allFinite(ref.audio));
        checkReference("compressor", ref.audio);
        checkSpeed("compressor", ref);
    }

    TEST_CASE("compressor: with a sidechain key it follows the key, not its own input") {
        auto m = load("effects/compressor.dsp", {{"knee", 0.f}, {"threshold", -20.f}, {"ratio", 20.f}, {"attack", 1.f}});
        REQUIRE(m.processor);
        CHECK(m.processor->takesSidechain());
        m.processor->prepare(kRate, kBlock);
        // A quiet signal (far under the threshold) with a loud key: it is
        // turned down. With a silent key it passes untouched.
        auto pass = [&](float keyLevel) {
            std::vector<float> l(kBlock), r(kBlock), kl(kBlock, keyLevel), kr(kBlock, keyLevel);
            float* audio[2] = {l.data(), r.data()};
            const float* key[2] = {kl.data(), kr.data()};
            TimeInfo t;
            t.sampleRate = kRate;
            double sum = 0.0;
            for (int block = 0; block < 100; ++block) {
                for (int i = 0; i < kBlock; ++i) l[i] = r[i] = 0.01f * static_cast<float>(std::sin(0.13 * (block * kBlock + i)));
                m.processor->setSidechain(key, 2);
                m.processor->process(audio, 2, kBlock, {}, t);
                if (block >= 80)
                    for (int i = 0; i < kBlock; ++i) sum += double(l[i]) * l[i];
            }
            return std::sqrt(sum / (20.0 * kBlock));
        };
        const double open = pass(0.0f);
        const double ducked = pass(0.9f);
        INFO("open " << open << ", ducked " << ducked);
        CHECK(open == doctest::Approx(0.01 / std::sqrt(2.0)).epsilon(0.05));
        CHECK(ducked < open * 0.2);
    }

    TEST_CASE("tape: drive saturates without getting louder than full scale, tone darkens") {
        // Quiet signals come up a little with drive (the curve is steepest near
        // zero, and most of the push is taken back); a full-scale one stays
        // under full scale.
        const auto quiet = sine(220.0, 1.0, 0.05);
        auto clean = render(*load("effects/tape.dsp", {{"drive", 0.f}, {"wow", 0.f}, {"tone", 1.f}}).processor, 1.0, &quiet);
        auto driven = render(*load("effects/tape.dsp", {{"drive", 1.f}, {"wow", 0.f}, {"tone", 1.f}}).processor, 1.0, &quiet);
        CHECK(rms(driven.audio, 0.5, 1.0) > rms(clean.audio, 0.5, 1.0) * 1.2);
        CHECK(rms(driven.audio, 0.5, 1.0) < rms(clean.audio, 0.5, 1.0) * 2);
        const auto loud = sine(220.0, 1.0, 1.0);
        auto hot = render(*load("effects/tape.dsp", {{"drive", 1.f}, {"wow", 0.f}, {"tone", 1.f}}).processor, 1.0, &loud);
        CHECK(allFinite(hot.audio));
        CHECK(peak(hot.audio) < 1.05);

        const auto high = sine(8000.0, 1.0, 0.25);
        auto open = render(*load("effects/tape.dsp", {{"drive", 0.f}, {"wow", 0.f}, {"tone", 1.f}}).processor, 1.0, &high);
        auto dark = render(*load("effects/tape.dsp", {{"drive", 0.f}, {"wow", 0.f}, {"tone", 0.f}}).processor, 1.0, &high);
        CHECK(rms(dark.audio, 0.5, 1.0) < rms(open.audio, 0.5, 1.0) * 0.3);

        const auto in = phrase(2.0);
        auto ref = render(*load("effects/tape.dsp").processor, 2.0, &in);
        CHECK(allFinite(ref.audio));
        checkReference("tape", ref.audio);
        checkSpeed("tape", ref);
    }

    TEST_CASE("vibrato: the pitch moves so many cents each way so many times a second, and can wait for long notes") {
        // The pitch of every swing of the wave between two times, from where it crosses upwards.
        auto pitches = [](const AudioData& a, double from, double to, int ch = 0) {
            std::vector<double> hz;
            const auto& x = a.channels[static_cast<size_t>(ch)];
            double last = -1.0;
            for (size_t i = static_cast<size_t>(from * kRate) + 1; i < static_cast<size_t>(to * kRate); ++i) {
                if (!(x[i - 1] <= 0.0f && x[i] > 0.0f)) continue;
                const double at = double(i - 1) + double(-x[i - 1]) / (double(x[i]) - x[i - 1]);
                if (last >= 0.0) hz.push_back(kRate / (at - last));
                last = at;
            }
            return hz;
        };
        auto most = [](const std::vector<double>& v) { return *std::max_element(v.begin(), v.end()); };
        auto least = [](const std::vector<double>& v) { return *std::min_element(v.begin(), v.end()); };
        // How many times the pitch comes up through the note's own.
        auto turns = [](const std::vector<double>& v, double hz) {
            int n = 0;
            for (size_t i = 1; i < v.size(); ++i) n += v[i - 1] < hz && v[i] >= hz;
            return n;
        };
        const auto in = sine(440.0, 2.0, 0.5);
        auto vibrato = [&](std::map<std::string, float> p, const AudioData& from) {
            auto a = render(*load("effects/vibrato.dsp", std::move(p)).processor, from.numFrames() / kRate, &from).audio;
            CHECK(allFinite(a));
            return a;
        };
        // No depth: the note as it was, a moment later.
        const auto still = pitches(vibrato({{"depth", 0.f}}, in), 0.5, 2.0);
        CHECK(most(still) < 440.3);
        CHECK(least(still) > 439.7);
        // 50 cents each way is 427.5 to 452.9 Hz, five times a second, at the level it came in.
        const auto moved = vibrato({{"depth", 50.f}, {"rate", 5.f}}, in);
        const auto hz = pitches(moved, 0.5, 1.5);
        CHECK(most(hz) == doctest::Approx(452.9).epsilon(0.003));
        CHECK(least(hz) == doctest::Approx(427.5).epsilon(0.003));
        CHECK(turns(hz, 440.0) >= 4);
        CHECK(turns(hz, 440.0) <= 6);
        CHECK(rms(moved, 0.5, 1.5) == doctest::Approx(rms(in, 0.5, 1.5)).epsilon(0.02));
        // Depth and rate are what they say.
        const auto small = pitches(vibrato({{"depth", 10.f}, {"rate", 5.f}}, in), 0.5, 1.5);
        CHECK(most(small) == doctest::Approx(442.55).epsilon(0.002));
        const auto fast = pitches(vibrato({{"depth", 50.f}, {"rate", 10.f}}, in), 0.5, 1.5);
        CHECK(turns(fast, 440.0) >= 9);
        CHECK(turns(fast, 440.0) <= 11);
        CHECK(most(fast) == doctest::Approx(452.9).epsilon(0.004));
        // Both sides move together, or a quarter of a cycle apart.
        auto apart = [](const AudioData& a) {
            double d = 0.0;
            for (size_t i = a.numFrames() / 2; i < a.numFrames(); ++i) d = std::max(d, std::abs(double(a.channels[0][i]) - a.channels[1][i]));
            return d;
        };
        CHECK(apart(moved) < 1e-5);
        CHECK(apart(vibrato({{"depth", 50.f}, {"spread", 1.f}}, in)) > 0.1);
        // Onset: a note is plain for that long, then the vibrato grows; a new note after a gap starts plain again.
        AudioData two = sine(440.0, 3.0, 0.5);
        for (auto& ch : two.channels) std::fill(ch.begin() + static_cast<long>(1.5 * kRate), ch.begin() + static_cast<long>(1.9 * kRate), 0.0f);
        const auto late = vibrato({{"depth", 50.f}, {"rate", 5.f}, {"onset", 0.6f}}, two);
        const auto first = pitches(late, 0.1, 0.55), then = pitches(late, 1.0, 1.45), again = pitches(late, 2.0, 2.4), after = pitches(late, 2.75, 3.0);
        CHECK(most(first) - least(first) < 1.0);
        CHECK(most(then) - least(then) > 20.0);
        CHECK(most(again) - least(again) < 1.0);
        CHECK(most(after) - least(after) > 10.0);

        const auto ph = phrase(2.0);
        auto ref = render(*load("effects/vibrato.dsp").processor, 2.0, &ph);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("vibrato", ref.audio);
        checkSpeed("vibrato", ref);
    }

    TEST_CASE("chorus: mix 0 is the original, and spread makes the sides differ") {
        const auto in = sine(440.0, 1.0, 0.5);
        auto dry = render(*load("effects/chorus.dsp", {{"mix", 0.f}}).processor, 1.0, &in);
        CHECK(rms(dry.audio, 0.3, 1.0) == doctest::Approx(rms(in, 0.3, 1.0)).epsilon(0.01));
        auto wide = render(*load("effects/chorus.dsp", {{"mix", 1.f}, {"depth", 1.f}, {"spread", 1.f}}).processor, 1.0, &in);
        auto mono = render(*load("effects/chorus.dsp", {{"mix", 1.f}, {"depth", 1.f}, {"spread", 0.f}}).processor, 1.0, &in);
        auto sidesApart = [](const AudioData& a) {
            double d = 0.0;
            for (size_t i = a.numFrames() / 2; i < a.numFrames(); ++i) d = std::max(d, std::abs(double(a.channels[0][i]) - a.channels[1][i]));
            return d;
        };
        CHECK(sidesApart(wide.audio) > 0.05);
        CHECK(sidesApart(mono.audio) < 1e-4);
        CHECK(allFinite(wide.audio));
        CHECK(peak(wide.audio) < 0.6);

        const auto p = phrase(2.0);
        auto ref = render(*load("effects/chorus.dsp").processor, 2.0, &p);
        checkReference("chorus", ref.audio);
        checkSpeed("chorus", ref);
    }

    TEST_CASE("doubler: two copies follow behind, one to each side, and wander in time") {
        // What the effect adds: the render less the input.
        auto added = [](std::map<std::string, float> p, const AudioData& in, double seconds) {
            auto a = render(*load("effects/doubler.dsp", std::move(p)).processor, seconds, &in).audio;
            CHECK(allFinite(a));
            for (size_t ch = 0; ch < 2; ++ch)
                for (size_t i = 0; i < a.numFrames(); ++i) a.channels[ch][i] -= in.channels[ch][i];
            return a;
        };
        auto loudestAt = [](const AudioData& a, int ch) {
            size_t at = 0;
            for (size_t i = 0; i < a.numFrames(); ++i)
                if (std::abs(a.channels[ch][i]) > std::abs(a.channels[ch][at])) at = i;
            return at / kRate;
        };
        // A click comes back 20 ms later on the left and a third later than that on the right.
        const std::map<std::string, float> still{{"delay", 20.f}, {"drift", 0.f}, {"tone", 18000.f}, {"level", 1.f}};
        const auto click = impulse(0.5);
        const auto c = added(still, click, 0.5);
        CHECK(loudestAt(c, 0) == doctest::Approx(0.020).epsilon(0.01));
        CHECK(loudestAt(c, 1) == doctest::Approx(0.0274).epsilon(0.01));
        CHECK(rms(c, 0.026, 0.029, 0) < 1e-4);
        CHECK(rms(c, 0.019, 0.021, 1) < 1e-4);
        // With no spread both copies are on both sides, half each.
        auto middle = still;
        middle["spread"] = 0.f;
        const auto m = added(middle, click, 0.5);
        CHECK(rms(m, 0.019, 0.021, 1) == doctest::Approx(rms(m, 0.019, 0.021, 0)).epsilon(0.001));
        CHECK(rms(m, 0.019, 0.021, 0) == doctest::Approx(0.5 * rms(c, 0.019, 0.021, 0)).epsilon(0.02));
        // Level sets how loud the copies are, and at 0 nothing is added.
        const auto tone = sine(440.0, 3.0, 0.5);
        auto quiet = still, none = still;
        quiet["level"] = 0.5f;
        none["level"] = 0.f;
        const auto whole = added(still, tone, 3.0);
        CHECK(rms(whole, 1.0, 3.0) == doctest::Approx(rms(tone, 1.0, 3.0)).epsilon(0.01));
        CHECK(rms(added(quiet, tone, 3.0), 1.0, 3.0) == doctest::Approx(0.5 * rms(tone, 1.0, 3.0)).epsilon(0.01));
        CHECK(rms(added(none, tone, 3.0), 1.0, 3.0) < 1e-5);
        // Tone takes the top off the copies only.
        const auto high = sine(8000.0, 1.0, 0.5);
        auto dull = still;
        dull["tone"] = 1000.f;
        CHECK(rms(added(dull, high, 1.0), 0.5, 1.0) < 0.2 * rms(high, 0.5, 1.0));
        // Drift moves the copies about: they part from the still ones, by no more than 4 ms either way,
        // and the two sides wander differently.
        auto loose = still;
        loose["drift"] = 1.f;
        const auto w = added(loose, tone, 3.0);
        CHECK(rms(w, 1.0, 3.0) == doctest::Approx(rms(tone, 1.0, 3.0)).epsilon(0.03));
        double apart = 0.0, sides = 0.0;
        for (size_t i = static_cast<size_t>(kRate); i < w.numFrames(); ++i) {
            apart = std::max(apart, double(std::abs(w.channels[0][i] - whole.channels[0][i])));
            sides = std::max(sides, double(std::abs(std::abs(w.channels[0][i] - whole.channels[0][i]) - std::abs(w.channels[1][i] - whole.channels[1][i]))));
        }
        CHECK(apart > 0.2);
        CHECK(sides > 0.1);
        const auto late = added(loose, click, 0.5);
        CHECK(loudestAt(late, 0) > 0.0155);
        CHECK(loudestAt(late, 0) < 0.0245);
        // The pitch of a copy stays within a few cents of the playing.
        CHECK(pitchOf(w, 1.0, 3.0, 400, 480) == doctest::Approx(440.0).epsilon(0.01));

        const auto ph = phrase(2.0);
        auto ref = render(*load("effects/doubler.dsp").processor, 2.0, &ph);
        CHECK(allFinite(ref.audio));
        checkReference("doubler", ref.audio);
        checkSpeed("doubler", ref);
    }

    TEST_CASE("phaser: mix 0 is the original, and the sweep carves a tone in and out") {
        const auto in = sine(800.0, 3.0, 0.5);
        auto dry = render(*load("effects/phaser.dsp", {{"mix", 0.f}}).processor, 3.0, &in);
        CHECK(rms(dry.audio, 0.3, 3.0) == doctest::Approx(rms(in, 0.3, 3.0)).epsilon(0.01));
        // One sweep takes a second: somewhere in it a notch passes the tone.
        auto wet = render(*load("effects/phaser.dsp", {{"mix", 1.f}, {"rate", 1.f}, {"depth", 1.f}, {"feedback", 0.f}}).processor, 3.0, &in);
        double low = 1e9, high = 0.0;
        for (double t = 1.0; t < 2.95; t += 0.02) {
            const double v = rms(wet.audio, t, t + 0.02);
            low = std::min(low, v);
            high = std::max(high, v);
        }
        CHECK(low < high * 0.35);
        CHECK(allFinite(wet.audio));
        auto ringing = render(*load("effects/phaser.dsp", {{"feedback", 0.9f}, {"depth", 1.f}}).processor, 3.0, &in);
        CHECK(allFinite(ringing.audio));
        CHECK(peak(ringing.audio) < 4.0);

        const auto p = phrase(2.0);
        auto ref = render(*load("effects/phaser.dsp").processor, 2.0, &p);
        checkReference("phaser", ref.audio);
        checkSpeed("phaser", ref);
    }

    TEST_CASE("rotary: the horn and the drum turn at their own speeds, take a moment to change, and stop where they are") {
        // How many times a second the level of one side rises through its average, from `from` to `to`.
        auto turns = [](const AudioData& a, double from, double to, int ch = 0) {
            std::vector<double> level;
            for (double t = from; t < to - 0.005; t += 0.005) level.push_back(rms(a, t, t + 0.01, ch));
            double mean = 0.0;
            for (double v : level) mean += v / double(level.size());
            int ups = 0;
            for (size_t i = 1; i < level.size(); ++i)
                if (level[i - 1] < mean && level[i] >= mean) ++ups;
            return ups / (to - from);
        };
        auto swing = [](const AudioData& a, double from, double to, int ch = 0) {
            double lo = 1e9, hi = 0.0;
            for (double t = from; t < to - 0.01; t += 0.005) {
                const double v = rms(a, t, t + 0.01, ch);
                lo = std::min(lo, v);
                hi = std::max(hi, v);
            }
            return hi / std::max(lo, 1e-9);
        };
        const auto high = sine(2000.0, 8.0, 0.3), low = sine(150.0, 12.0, 0.3);
        const std::map<std::string, float> clean = {{"drive", 0.f}, {"depth", 1.f}};
        auto with = [&](float speed) {
            auto p = clean;
            p["speed"] = speed;
            return p;
        };
        // The horn: about 6.7 turns a second fast, under one slow.
        auto fast = render(*load("effects/rotary.dsp", with(2.f)).processor, 8.0, &high);
        CHECK(allFinite(fast.audio));
        CHECK(turns(fast.audio, 5.0, 8.0) == doctest::Approx(6.7).epsilon(0.08));
        CHECK(swing(fast.audio, 5.0, 8.0) > 2.0);
        auto slow = render(*load("effects/rotary.dsp", with(1.f)).processor, 8.0, &high);
        CHECK(turns(slow.audio, 3.0, 8.0) == doctest::Approx(0.8).epsilon(0.3));
        // It starts at slow and winds up: the first second after loading at fast is not yet at speed.
        CHECK(turns(fast.audio, 0.0, 1.0) < 6.0);
        // The two microphones hear it half a turn apart: one is loud when the other is quiet.
        double apart = 0.0;
        for (double t = 5.0; t < 7.0; t += 0.01)
            apart += std::abs(rms(fast.audio, t, t + 0.01, 0) - rms(fast.audio, t, t + 0.01, 1));
        auto mono = with(2.f);
        mono["spread"] = 0.f;
        auto one = render(*load("effects/rotary.dsp", mono).processor, 8.0, &high);
        double together = 0.0;
        for (double t = 5.0; t < 7.0; t += 0.01)
            together += std::abs(rms(one.audio, t, t + 0.01, 0) - rms(one.audio, t, t + 0.01, 1));
        CHECK(apart > 1.0);
        CHECK(together < apart * 0.01);
        // The drum turns the bass more slowly and less deeply, and takes longer to get going.
        auto bass = render(*load("effects/rotary.dsp", with(2.f)).processor, 12.0, &low);
        CHECK(turns(bass.audio, 10.0, 12.0) == doctest::Approx(5.9).epsilon(0.1));
        CHECK(swing(bass.audio, 10.0, 12.0) < swing(fast.audio, 5.0, 8.0));
        CHECK(turns(bass.audio, 1.0, 2.0) < 4.0);
        // Stopped, nothing moves.
        auto stop = render(*load("effects/rotary.dsp", with(0.f)).processor, 8.0, &high);
        CHECK(swing(stop.audio, 6.0, 8.0) < 1.02);
        // Depth 0 leaves the level alone, and mix 0 is the sound as it came.
        auto flat = with(2.f);
        flat["depth"] = 0.f;
        auto f = render(*load("effects/rotary.dsp", flat).processor, 8.0, &high);
        CHECK(swing(f.audio, 5.0, 8.0) < 1.02);
        auto dry = with(2.f);
        dry["mix"] = 0.f;
        auto d = render(*load("effects/rotary.dsp", dry).processor, 2.0, &high);
        CHECK(rms(d.audio, 1.0, 2.0) == doctest::Approx(rms(high, 1.0, 2.0)).epsilon(0.005));

        const auto ph = phrase(2.0);
        auto ref = render(*load("effects/rotary.dsp", {{"speed", 2.f}}).processor, 2.0, &ph);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 1.0);
        checkReference("rotary", ref.audio);
        checkSpeed("rotary", ref);
    }

    TEST_CASE("exciter: overtones are added above what is there, only from the top of the sound, and listen plays them alone") {
        const std::map<std::string, float> set = {{"frequency", 1500.f}, {"drive", 0.5f}, {"amount", 0.5f}};
        // A tone above the frequency grows overtones an octave and more above itself, and stays as loud.
        const auto top = sine(2500.0, 1.0, 0.3);
        auto r = render(*load("effects/exciter.dsp", set).processor, 1.0, &top);
        CHECK(allFinite(r.audio));
        CHECK(partialAt(top, 5000.0) < 1e-4);
        CHECK(partialAt(r.audio, 5000.0) > 0.01);
        CHECK(partialAt(r.audio, 7500.0) > 0.003);
        CHECK(partialAt(r.audio, 2500.0) == doctest::Approx(0.3).epsilon(0.25));
        CHECK(peak(r.audio) < 1.0);
        // More drive, more overtones; amount 0 adds nothing at all.
        auto more = set;
        more["drive"] = 1.f;
        auto less = set;
        less["drive"] = 0.f;
        auto hot = render(*load("effects/exciter.dsp", more).processor, 1.0, &top);
        auto cool = render(*load("effects/exciter.dsp", less).processor, 1.0, &top);
        CHECK(partialAt(hot.audio, 7500.0) > partialAt(cool.audio, 7500.0) * 1.5);
        auto none = set;
        none["amount"] = 0.f;
        auto n = render(*load("effects/exciter.dsp", none).processor, 1.0, &top);
        for (size_t i = 0; i < top.numFrames(); i += 97) CHECK(n.audio.channels[0][i] == doctest::Approx(top.channels[0][i]).epsilon(1e-5));
        // A tone well below the frequency is left alone.
        const auto body = sine(150.0, 1.0, 0.5);
        auto b = render(*load("effects/exciter.dsp", set).processor, 1.0, &body);
        CHECK(partialAt(b.audio, 150.0) == doctest::Approx(0.5).epsilon(0.01));
        CHECK(partialAt(b.audio, 300.0) < 0.002);
        CHECK(partialAt(b.audio, 450.0) < 0.002);
        // Listen: only what is added, so the tone itself is mostly gone and the overtones are as before.
        auto hear = set;
        hear["listen"] = 1.f;
        auto l = render(*load("effects/exciter.dsp", hear).processor, 1.0, &top);
        CHECK(partialAt(l.audio, 2500.0) < 0.3 * 0.5);
        CHECK(partialAt(l.audio, 5000.0) == doctest::Approx(partialAt(r.audio, 5000.0)).epsilon(0.02));

        const auto ph = phrase(2.0);
        auto ref = render(*load("effects/exciter.dsp").processor, 2.0, &ph);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 1.0);
        checkReference("exciter", ref.audio);
        checkSpeed("exciter", ref);
    }

    TEST_CASE("bass enhancer: the bottom grows overtones above itself, the rest is left alone, and the real bottom can go") {
        const std::map<std::string, float> set = {{"frequency", 90.f}, {"drive", 0.5f}, {"amount", 0.5f}};
        auto with = [&](std::map<std::string, float> more, const AudioData& in) {
            auto p = set;
            for (const auto& [k, v] : more) p[k] = v;
            return render(*load("effects/bassenhancer.dsp", std::move(p)).processor, 1.0, &in).audio;
        };
        // A 60 Hz note grows overtones at 120 and 180 Hz, and the note itself stays about as loud.
        const auto note = sine(60.0, 1.0, 0.4);
        const auto r = with({}, note);
        CHECK(allFinite(r));
        CHECK(peak(r) < 1.0);
        CHECK(partialAt(note, 120.0) < 1e-4);
        CHECK(partialAt(r, 120.0) > 0.02);
        CHECK(partialAt(r, 180.0) > 0.02);
        CHECK(partialAt(r, 60.0) == doctest::Approx(0.4).epsilon(0.25));
        // The fizz far above is not added.
        CHECK(partialAt(r, 1500.0) < partialAt(r, 180.0) * 0.02);
        // More drive, more overtones; amount 0 with all of the bottom changes nothing at all.
        CHECK(partialAt(with({{"drive", 1.f}}, note), 180.0) + partialAt(with({{"drive", 1.f}}, note), 240.0)
              > (partialAt(with({{"drive", 0.f}}, note), 180.0) + partialAt(with({{"drive", 0.f}}, note), 240.0)) * 1.3);
        const auto none = with({{"amount", 0.f}}, note);
        for (size_t i = 0; i < note.numFrames(); i += 97) CHECK(none.channels[0][i] == doctest::Approx(note.channels[0][i]).epsilon(1e-5));
        // With `low` at 0 the note itself is mostly gone and its overtones are still there.
        const auto small = with({{"low", 0.f}}, note);
        CHECK(partialAt(small, 60.0) < 0.15);
        CHECK(partialAt(small, 120.0) > 0.02);
        // Listen plays only what is added.
        const auto only = with({{"listen", 1.f}}, note);
        CHECK(partialAt(only, 60.0) < 0.1);
        CHECK(partialAt(only, 120.0) == doctest::Approx(partialAt(r, 120.0)).epsilon(0.3));
        // A tone well above the frequency is left alone.
        const auto mid = sine(1000.0, 1.0, 0.5);
        const auto m = with({}, mid);
        CHECK(partialAt(m, 1000.0) == doctest::Approx(0.5).epsilon(0.02));
        CHECK(partialAt(m, 2000.0) < 0.002);
        CHECK(partialAt(m, 3000.0) < 0.002);

        const auto in = phrase(3.0);
        auto ref = render(*load("effects/bassenhancer.dsp").processor, 3.0, &in);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("bassenhancer", ref.audio);
        checkSpeed("bass enhancer", ref);
    }

    TEST_CASE("synced cycles sit on the clock's beats wherever playback starts") {
        // Half a second of a 3 kHz tone at 120 BPM, with the clock starting half a beat in.
        auto from = [](const char* file, std::map<std::string, float> p, double startQuarter) {
            auto m = load(file, std::move(p));
            m.processor->prepare(kRate, kBlock);
            std::vector<float> l(kBlock), r(kBlock);
            float* audio[2] = {l.data(), r.data()};
            AudioData out;
            out.sampleRate = kRate;
            out.channels.resize(2);
            for (int pos = 0; pos < static_cast<int>(0.75 * kRate); pos += kBlock) {
                for (int i = 0; i < kBlock; ++i) l[i] = r[i] = 0.5f * static_cast<float>(std::sin(2.0 * M_PI * 3000.0 * (pos + i) / kRate));
                TimeInfo t;
                t.sampleRate = kRate;
                t.bpm = 120.0;
                t.playing = true;
                t.quarterPosition = startQuarter + pos / kRate * 2.0;
                m.processor->process(audio, 2, kBlock, {}, t);
                out.channels[0].insert(out.channels[0].end(), l.begin(), l.end());
                out.channels[1].insert(out.channels[1].end(), r.begin(), r.end());
            }
            return out;
        };
        const double full = 0.5 / std::sqrt(2.0);
        // Tremolo, a cycle a quarter: open on the beats (0.25 s and 0.75 s in), shut halfway between them.
        const auto trem = from("effects/tremolo.dsp", {{"depth", 1.f}, {"division", 2.f}}, 0.5);
        CHECK(rms(trem, 0.245, 0.255) > full * 0.95);
        CHECK(rms(trem, 0.495, 0.505) < full * 0.05);
        // The same cycle started on the beat is open at once.
        CHECK(rms(from("effects/tremolo.dsp", {{"depth", 1.f}, {"division", 2.f}}, 4.0), 0.0, 0.01) > full * 0.9);
        // Not synced, the clock does not move it: it starts open whatever the position.
        CHECK(rms(from("effects/tremolo.dsp", {{"depth", 1.f}, {"sync", 0.f}, {"rate", 2.f}}, 0.5), 0.0, 0.01) > full * 0.9);
        // Filter, a sweep a quarter: highest a quarter of the way through each beat (0.375 s in), lowest at three quarters (0.125 s).
        const auto swept = from("effects/filter.dsp", {{"cutoff", 1000.f}, {"sweep", 2.f}, {"division", 4.f}, {"resonance", 0.f}}, 0.5);
        CHECK(rms(swept, 0.37, 0.38) > full * 0.6);
        CHECK(rms(swept, 0.12, 0.13) < full * 0.05);
        CHECK(rms(swept, 0.62, 0.63) < full * 0.05);
        // Chop, the gallop (x.xx) in sixteenths: half a beat in is its third step, so the first three
        // eighths of a second are open and the next is the shut second step of the next beat.
        const auto chopped = from("effects/chop.dsp", {{"pattern", 2.f}, {"length", 1.f}, {"smooth", 1.f}}, 0.5);
        CHECK(rms(chopped, 0.02, 0.11) > full * 0.95);
        CHECK(rms(chopped, 0.14, 0.24) > full * 0.95);
        CHECK(rms(chopped, 0.39, 0.49) < full * 0.05);
        // Step Filter, high and low in sixteenths: half a beat in is its third step, a low one, and the
        // step after it is high.
        const auto steps = from("effects/stepfilter.dsp", {{"pattern", 3.f}, {"low", 200.f}, {"range", 6.f}, {"resonance", 0.f}, {"glide", 1.f}}, 0.5);
        CHECK(rms(steps, 0.02, 0.11) < full * 0.05);
        CHECK(rms(steps, 0.145, 0.24) > full * 0.9);
        // Reverse, a quarter at a time: started half a beat in, the first piece ends on the beat a quarter
        // of a second in, and the one after it plays back the quarter second heard so far and then nothing.
        const auto back = from("effects/reverse.dsp", {{"mix", 1.f}, {"soft", 0.f}, {"tone", 18000.f}}, 0.5);
        CHECK(rms(back, 0.0, 0.24) < full * 0.02);
        CHECK(rms(back, 0.27, 0.48) > full * 0.9);
        CHECK(rms(back, 0.52, 0.73) < full * 0.02);
        // Started on a beat, the first half second is the first piece and comes back in the second.
        const auto onBeat = from("effects/reverse.dsp", {{"mix", 1.f}, {"soft", 0.f}, {"tone", 18000.f}}, 4.0);
        CHECK(rms(onBeat, 0.0, 0.49) < full * 0.02);
        CHECK(rms(onBeat, 0.52, 0.73) > full * 0.9);
    }

    TEST_CASE("reverse: each piece of the sound comes back the wrong way round, a piece later") {
        // A tone that rises from 300 to 600 Hz over half a second and gets quieter as it goes, then nothing.
        AudioData up;
        up.sampleRate = kRate;
        up.channels.assign(2, std::vector<float>(static_cast<size_t>(2.0 * kRate), 0.0f));
        double phase = 0.0;
        for (size_t i = 0; i < static_cast<size_t>(0.5 * kRate); ++i) {
            const double t = i / kRate;
            phase += 2 * std::numbers::pi * (300.0 + 600.0 * t) / kRate;
            up.channels[0][i] = up.channels[1][i] = static_cast<float>(0.6 * std::exp(-4.0 * t) * std::sin(phase));
        }
        const std::map<std::string, float> only{{"sync", 0.f}, {"time", 500.f}, {"mix", 1.f}, {"soft", 0.f}, {"tone", 18000.f}};
        auto r = render(*load("effects/reverse.dsp", only).processor, 2.0, &up).audio;
        CHECK(allFinite(r));
        // Nothing during the first piece, the piece backwards during the second, nothing after.
        CHECK(rms(r, 0.0, 0.49) < 0.001);
        CHECK(rms(r, 1.02, 2.0) < 0.001);
        // Backwards it falls in pitch and grows louder: what is heard at 0.5 + t was played at 0.5 - t.
        CHECK(pitchOf(r, 0.58, 0.62, 200, 800) == doctest::Approx(300.0 + 600.0 * 0.4).epsilon(0.03));
        CHECK(pitchOf(r, 0.88, 0.92, 200, 800) == doctest::Approx(300.0 + 600.0 * 0.1).epsilon(0.03));
        CHECK(rms(r, 0.85, 0.95) > 2.5 * rms(r, 0.55, 0.65));
        CHECK(rms(r, 0.85, 0.95) == doctest::Approx(rms(up, 0.05, 0.15)).epsilon(0.03));
        // Synced, a piece is a note of the track's clock: an eighth at 120 BPM is a quarter of a second.
        auto eighth = only;
        eighth["sync"] = 1.f;
        eighth["division"] = 1.f;
        auto e = render(*load("effects/reverse.dsp", eighth).processor, 2.0, &up, {}, 120.0).audio;
        CHECK(rms(e, 0.0, 0.24) < 0.001);
        CHECK(rms(e, 0.40, 0.48) == doctest::Approx(rms(up, 0.02, 0.10)).epsilon(0.03));
        CHECK(rms(e, 0.65, 0.73) == doctest::Approx(rms(up, 0.27, 0.35)).epsilon(0.03));
        // Soft turns each piece into a swell: the edges of the piece go, its middle stays.
        auto swell = only;
        swell["soft"] = 1.f;
        const auto in = sine(440.0, 2.0, 0.5);
        auto hard = render(*load("effects/reverse.dsp", only).processor, 2.0, &in).audio;
        auto s = render(*load("effects/reverse.dsp", swell).processor, 2.0, &in).audio;
        CHECK(rms(hard, 1.03, 1.08) > 0.33);
        CHECK(rms(s, 1.03, 1.08) < 0.1);
        CHECK(rms(s, 1.22, 1.28) == doctest::Approx(rms(hard, 1.22, 1.28)).epsilon(0.02));
        // Feedback sends the backwards piece round again, the right way round this time and quieter.
        auto again = only;
        again["feedback"] = 0.5f;
        auto f = render(*load("effects/reverse.dsp", again).processor, 2.0, &up).audio;
        CHECK(rms(f, 1.05, 1.15) == doctest::Approx(0.5 * rms(up, 0.05, 0.15)).epsilon(0.05));
        CHECK(pitchOf(f, 1.08, 1.12, 200, 800) == doctest::Approx(300.0 + 600.0 * 0.1).epsilon(0.03));
        // Tone takes the top off, stagger moves the right side's pieces, mix 0 leaves the playing alone.
        auto dark = only;
        dark["tone"] = 500.f;
        const auto high = sine(4000.0, 2.0, 0.5);
        CHECK(rms(render(*load("effects/reverse.dsp", dark).processor, 2.0, &high).audio, 1.2, 1.3) < 0.2 * rms(high, 1.2, 1.3));
        auto wide = only;
        wide["stagger"] = 1.f;
        auto w = render(*load("effects/reverse.dsp", wide).processor, 2.0, &up).audio;
        CHECK(rms(w, 0.3, 0.45, 0) < 0.001);
        CHECK(rms(w, 0.3, 0.45, 1) > 0.05);
        auto dry = only;
        dry["mix"] = 0.f;
        auto d = render(*load("effects/reverse.dsp", dry).processor, 2.0, &in).audio;
        CHECK(rms(d, 1.0, 2.0) == doctest::Approx(rms(in, 1.0, 2.0)).epsilon(0.001));

        const auto ph = phrase(3.0);
        auto ref = render(*load("effects/reverse.dsp").processor, 3.0, &ph, {}, 120.0);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 1.0);
        checkReference("reverse", ref.audio);
        checkSpeed("reverse", ref);
    }

    TEST_CASE("step filter: a low-pass that jumps through a pattern of heights in time with the track's tempo") {
        const auto in = sine(2000.0, 4.0, 0.5);
        const double full = rms(in, 1.0, 3.0);
        auto stepped = [&](std::map<std::string, float> p, double bpm = 120.0, const AudioData* input = nullptr) {
            auto a = render(*load("effects/stepfilter.dsp", std::move(p)).processor, 4.0, input ? input : &in, {}, bpm).audio;
            CHECK(allFinite(a));
            return a;
        };
        // Mix 0 leaves the sound alone.
        CHECK(rms(stepped({{"mix", 0.f}}), 1.0, 3.0) == doctest::Approx(full).epsilon(0.005));
        // High and low: 200 Hz on the first step, five octaves up (6.4 kHz) on the next. At 120 BPM a
        // sixteenth is an eighth of a second and a bar starts at 2 s. A 2 kHz tone is shut out of the
        // low steps and passes the high ones.
        const std::map<std::string, float> hilo{{"pattern", 3.f}, {"low", 200.f}, {"range", 5.f}, {"resonance", 0.f}, {"glide", 1.f}};
        const auto h = stepped(hilo);
        CHECK(rms(h, 2.02, 2.115) < full * 0.03);
        CHECK(rms(h, 2.145, 2.24) > full * 0.9);
        CHECK(rms(h, 2.27, 2.365) < full * 0.03);
        // At half the tempo everything takes twice as long.
        const auto slow = stepped(hilo, 60.0);
        CHECK(rms(slow, 2.02, 2.24) < full * 0.03);
        CHECK(rms(slow, 2.27, 2.49) > full * 0.9);
        // Eighth steps are twice as long, thirty-seconds half as long.
        auto h8 = hilo, h32 = hilo;
        h8["step"] = 0.f;
        h32["step"] = 2.f;
        CHECK(rms(stepped(h8), 2.145, 2.24) < full * 0.03);
        CHECK(rms(stepped(h32), 2.08, 2.12) > full * 0.9);
        // Range 0 keeps the filter at `low` on every step, and `low` moves it.
        auto flat = hilo;
        flat["range"] = 0.f;
        CHECK(rms(stepped(flat), 2.145, 2.24) < full * 0.03);
        flat["low"] = 2000.f;
        CHECK(rms(stepped(flat), 2.145, 2.24) > full * 0.5);
        // The long climb goes up a height every two steps: each pair lets more of the tone through.
        auto climb = hilo;
        climb["pattern"] = 7.f;
        climb["range"] = 3.f;
        const auto c = stepped(climb);
        double last = 0;
        for (int pair = 0; pair < 8; ++pair) {
            const double level = rms(c, 2.02 + pair * 0.25, 2.23 + pair * 0.25);
            CAPTURE(pair);
            CHECK(level > last * 1.15);
            last = level;
        }
        // Heights are equal musical distances: zigzag's second step is height 4 of 7. With `low` at
        // 250 Hz and 7 octaves that would be 4 kHz; here 3.5 octaves puts it at 1 kHz, an octave under the tone.
        const auto z = stepped({{"pattern", 4.f}, {"low", 250.f}, {"range", 3.5f}, {"resonance", 0.f}, {"glide", 1.f}});
        CHECK(rms(z, 2.145, 2.24) == doctest::Approx(full * 0.25).epsilon(0.1));
        // Resonance rings at the place the filter is: a tone there comes through stronger than one below it.
        const auto under = sine(500.0, 4.0, 0.5);
        auto ringing = flat;
        ringing["resonance"] = 1.f;
        const double atPlace = rms(stepped(ringing), 2.0, 3.0), below = rms(stepped(ringing, 120.0, &under), 2.0, 3.0);
        CHECK(atPlace > below * 3.0);
        auto plainFlat = flat;
        CHECK(rms(stepped(plainFlat), 2.0, 3.0) < rms(stepped(plainFlat, 120.0, &under), 2.0, 3.0));
        // Glide: just after a step up the filter is still on its way.
        auto sliding = hilo;
        sliding["glide"] = 100.f;
        CHECK(rms(stepped(sliding), 2.13, 2.15) < rms(h, 2.13, 2.15) * 0.5);

        const auto played = phrase(4.0);
        auto ref = render(*load("effects/stepfilter.dsp", {{"resonance", 0.7f}}).processor, 4.0, &played);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("stepfilter", ref.audio);
        checkSpeed("step filter", ref);
    }

    TEST_CASE("chop: the sound is let through on the open steps of a pattern in time with the track's tempo") {
        const auto in = sine(440.0, 4.0, 0.5);
        const double full = rms(in, 1.0, 3.0);
        auto chopped = [&](std::map<std::string, float> p, double bpm = 120.0) {
            auto a = render(*load("effects/chop.dsp", std::move(p)).processor, 4.0, &in, {}, bpm).audio;
            CHECK(allFinite(a));
            return a;
        };
        // Depth 0 leaves the sound alone.
        CHECK(rms(chopped({{"depth", 0.f}}), 1.0, 3.0) == doctest::Approx(full).epsilon(0.005));
        // The gallop is x.xx every beat. At 120 BPM a sixteenth is an eighth of a second and a bar starts at 2 s.
        const std::map<std::string, float> gallop{{"pattern", 2.f}, {"length", 1.f}, {"smooth", 1.f}};
        const auto g = chopped(gallop);
        CHECK(rms(g, 2.01, 2.115) > full * 0.97);
        CHECK(rms(g, 2.135, 2.245) < full * 0.03);
        CHECK(rms(g, 2.26, 2.49) > full * 0.97);
        CHECK(rms(g, 2.635, 2.745) < full * 0.03);
        // At half the tempo everything takes twice as long.
        const auto slow = chopped(gallop, 60.0);
        CHECK(rms(slow, 2.01, 2.24) > full * 0.97);
        CHECK(rms(slow, 2.26, 2.49) < full * 0.03);
        // Eighth steps are twice as long, thirty-seconds half as long.
        auto g8 = gallop, g32 = gallop;
        g8["step"] = 0.f;
        g32["step"] = 2.f;
        CHECK(rms(chopped(g8), 2.26, 2.49) < full * 0.03);
        CHECK(rms(chopped(g32), 2.07, 2.12) < full * 0.03);
        // Length lets the sound through for only part of each open step.
        const auto half = chopped({{"pattern", 0.f}, {"length", 0.5f}, {"smooth", 1.f}});
        CHECK(rms(half, 2.01, 2.055) > full * 0.95);
        CHECK(rms(half, 2.075, 2.12) < full * 0.03);
        CHECK(rms(half, 2.135, 2.18) > full * 0.95);
        // Depth sets how far down a shut step goes.
        auto partly = gallop;
        partly["depth"] = 0.5f;
        CHECK(rms(chopped(partly), 2.15, 2.24) == doctest::Approx(full * 0.5).epsilon(0.03));
        // Smooth softens the edges: just after a step opens the sound is not there yet.
        auto soft = gallop;
        soft["smooth"] = 60.f;
        CHECK(rms(chopped(soft), 2.25, 2.262) < rms(g, 2.25, 2.262) * 0.6);
        // Sides: open steps take turns, the first on the left, the next on the right.
        auto apart = gallop;
        apart["sides"] = 1.f;
        const auto a = chopped(apart);
        CHECK(rms(a, 2.01, 2.115, 0) > full * 0.97);
        CHECK(rms(a, 2.01, 2.115, 1) < full * 0.03);
        CHECK(rms(a, 2.26, 2.365, 1) > full * 0.97);
        CHECK(rms(a, 2.26, 2.365, 0) < full * 0.03);
        CHECK(rms(a, 2.385, 2.49, 0) > full * 0.97);

        const auto ph = phrase(3.0);
        auto ref = render(*load("effects/chop.dsp").processor, 3.0, &ph, {}, 120.0);
        CHECK(allFinite(ref.audio));
        checkReference("chop", ref.audio);
        checkSpeed("chop", ref);
    }

    TEST_CASE("pump: the level drops on each beat of the track's tempo and comes back as hold, release and curve say") {
        const auto in = sine(440.0, 4.0, 0.5);
        const double full = rms(in, 1.0, 3.0);
        auto pumped = [&](std::map<std::string, float> p, double bpm = 120.0) {
            return render(*load("effects/pump.dsp", std::move(p)).processor, 4.0, &in, {}, bpm).audio;
        };
        // Depth 0 leaves the sound alone.
        CHECK(rms(pumped({{"depth", 0.f}}), 1.0, 3.0) == doctest::Approx(full).epsilon(0.005));
        // Every quarter at 120 BPM: down right after 2.0 s and 2.5 s, back up before the next beat.
        const auto four = pumped({{"depth", 1.f}, {"hold", 0.1f}, {"release", 0.5f}});
        CHECK(allFinite(four));
        CHECK(rms(four, 2.01, 2.04) < full * 0.05);
        CHECK(rms(four, 2.51, 2.54) < full * 0.05);
        CHECK(rms(four, 2.40, 2.49) > full * 0.95);
        CHECK(rms(four, 2.90, 2.99) > full * 0.95);
        // At 60 BPM a quarter lasts a second: still down where the faster one was back up.
        const auto slow = pumped({{"depth", 1.f}, {"hold", 0.1f}, {"release", 0.5f}}, 60.0);
        CHECK(rms(slow, 2.01, 2.09) < full * 0.05);
        CHECK(rms(slow, 2.70, 2.99) > full * 0.95);
        CHECK(rms(slow, 2.51, 2.54) > full * 0.5);
        // An eighth: twice as often.
        const auto eighth = pumped({{"depth", 1.f}, {"division", 3.f}, {"hold", 0.1f}, {"release", 0.5f}});
        CHECK(rms(eighth, 2.255, 2.27) < full * 0.05);
        // Depth sets how far down it goes.
        CHECK(rms(pumped({{"depth", 0.5f}, {"hold", 0.2f}}), 2.02, 2.08) == doctest::Approx(full * 0.5).epsilon(0.05));
        // Hold keeps it down; a short release brings it back early.
        CHECK(rms(pumped({{"depth", 1.f}, {"hold", 0.4f}}), 2.15, 2.19) < full * 0.02);
        CHECK(rms(pumped({{"depth", 1.f}, {"hold", 0.f}, {"release", 0.2f}}), 2.15, 2.19) > full * 0.95);
        // Curve: slow at first with it up, fast at first with it down.
        const double early = rms(pumped({{"depth", 1.f}, {"hold", 0.f}, {"release", 1.f}, {"curve", 0.f}}), 2.10, 2.15);
        const double late = rms(pumped({{"depth", 1.f}, {"hold", 0.f}, {"release", 1.f}, {"curve", 1.f}}), 2.10, 2.15);
        CHECK(early > full * 0.5);
        CHECK(late < full * 0.05);
        // The drop does not click: no jump between two samples bigger than the tone's own.
        double jump = 0.0;
        for (size_t i = static_cast<size_t>(1.9 * kRate); i < static_cast<size_t>(2.1 * kRate); ++i)
            jump = std::max(jump, double(std::abs(four.channels[0][i] - four.channels[0][i - 1])));
        CHECK(jump < 0.06);

        // It goes by where the clock is, not by when it was loaded: started half a beat in, the first drop
        // comes at the next beat, a quarter of a second later.
        {
            auto m = load("effects/pump.dsp", {{"depth", 1.f}, {"hold", 0.2f}, {"release", 0.3f}});
            m.processor->prepare(kRate, kBlock);
            std::vector<float> l(kBlock), r(kBlock), heard;
            float* audio[2] = {l.data(), r.data()};
            for (int pos = 0; pos < static_cast<int>(0.6 * kRate); pos += kBlock) {
                std::fill(l.begin(), l.end(), 0.5f);
                std::fill(r.begin(), r.end(), 0.5f);
                TimeInfo t;
                t.sampleRate = kRate;
                t.bpm = 120.0;
                t.playing = true;
                t.quarterPosition = 0.5 + pos / kRate * 2.0;
                m.processor->process(audio, 2, kBlock, {}, t);
                heard.insert(heard.end(), l.begin(), l.end());
            }
            CHECK(heard[static_cast<size_t>(0.2 * kRate)] > 0.49f);
            CHECK(heard[static_cast<size_t>(0.3 * kRate)] < 0.01f);
        }

        const auto ph = phrase(3.0);
        auto ref = render(*load("effects/pump.dsp").processor, 3.0, &ph, {}, 100.0);
        CHECK(allFinite(ref.audio));
        checkReference("pump", ref.audio);
        checkSpeed("pump", ref);
    }

    TEST_CASE("harmonic tremolo: the lows and the highs rise and fall in turn, on the clock or free, while a sound with both keeps its level") {
        const auto low = sine(100.0, 4.0, 0.5), high = sine(8000.0, 4.0, 0.5);
        const double full = rms(low, 1.0, 3.0);
        auto trem = [&](const AudioData& in, std::map<std::string, float> p, double bpm = 120.0) {
            auto a = render(*load("effects/harmtrem.dsp", std::move(p)).processor, in.numFrames() / kRate, &in, {}, bpm).audio;
            CHECK(allFinite(a));
            return a;
        };
        // No depth: the sound as it came.
        const auto still = trem(low, {{"depth", 0.f}});
        double off = 0.0;
        for (size_t i = 0; i < still.numFrames(); ++i) off = std::max(off, std::abs(double(still.channels[0][i]) - low.channels[0][i]));
        CHECK(off < 1e-5);
        // Synced to quarters at 120 BPM: on the beat the lows are up and the highs down, and half a beat
        // later it is the other way round.
        const std::map<std::string, float> onBeat{{"depth", 1.f}, {"sync", 1.f}, {"division", 2.f}, {"split", 400.f}};
        const auto lows = trem(low, onBeat), highs = trem(high, onBeat);
        CHECK(rms(lows, 2.0, 2.01) > full * 0.85);
        CHECK(rms(highs, 2.0, 2.01) < full * 0.1);
        CHECK(rms(lows, 2.245, 2.255) < full * 0.3);
        CHECK(rms(highs, 2.245, 2.255) > full * 0.9);
        CHECK(rms(lows, 2.5, 2.51) > full * 0.85);
        // Not synced, `rate` sets the speed: a low note dips so many times a second.
        auto dips = [&](const AudioData& a) {
            int n = 0;
            bool down = false;
            for (double t = 1.0; t < 2.995; t += 0.01) {
                const bool now = rms(a, t, t + 0.01) < full * 0.3;
                n += now && !down;
                down = now;
            }
            return n;
        };
        CHECK(dips(trem(low, {{"depth", 1.f}, {"rate", 3.f}, {"split", 400.f}})) == 6);
        CHECK(dips(trem(low, {{"depth", 1.f}, {"rate", 2.f}, {"split", 400.f}})) == 4);
        // Depth is how far down each half goes: at 0.5 to half its power.
        CHECK(rms(trem(high, {{"depth", 0.5f}, {"sync", 1.f}, {"division", 2.f}, {"split", 400.f}}), 2.0, 2.01) == doctest::Approx(full * std::sqrt(0.5)).epsilon(0.05));
        // A sound with both halves keeps its level where a plain tremolo would shut it.
        AudioData both = low;
        for (size_t ch = 0; ch < 2; ++ch)
            for (size_t i = 0; i < both.numFrames(); ++i) both.channels[ch][i] = 0.5f * (low.channels[ch][i] + high.channels[ch][i]);
        const auto kept = trem(both, onBeat);
        double least = 1e9, most = 0.0;
        for (double t = 1.0; t < 2.99; t += 0.01) {
            least = std::min(least, rms(kept, t, t + 0.01));
            most = std::max(most, rms(kept, t, t + 0.01));
        }
        // With one half always down it is 3 dB quieter than it came, and stays there all the way round.
        CHECK(least > rms(both, 1.0, 3.0) * 0.65);
        CHECK(most < rms(both, 1.0, 3.0) * 0.78);
        // Spread puts the right side behind the left.
        const auto wide = trem(low, {{"depth", 1.f}, {"sync", 1.f}, {"division", 2.f}, {"split", 400.f}, {"spread", 1.f}});
        CHECK(rms(wide, 2.0, 2.01, 0) > full * 0.85);
        CHECK(rms(wide, 2.0, 2.01, 1) < full * 0.3);

        const auto ph = phrase(2.0);
        auto ref = render(*load("effects/harmtrem.dsp").processor, 2.0, &ph, {}, 120.0);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("harmtrem", ref.audio);
        checkSpeed("harmtrem", ref);
    }

    TEST_CASE("tremolo: the level rises and falls with the track's tempo, and pan makes the sides take turns") {
        const auto in = sine(440.0, 4.0, 0.5);
        const double full = rms(in, 1.0, 3.0);
        auto still = render(*load("effects/tremolo.dsp", {{"depth", 0.f}}).processor, 1.0, &in);
        CHECK(rms(still.audio, 0.3, 1.0) == doctest::Approx(rms(in, 0.3, 1.0)).epsilon(0.005));

        // One cycle a quarter: twice a second at 120 BPM, once at 60. Depth 1 reaches silence.
        for (double bpm : {120.0, 60.0}) {
            auto r = render(*load("effects/tremolo.dsp", {{"depth", 1.f}, {"division", 2.f}}).processor, 4.0, &in, {}, bpm);
            int dips = 0;
            bool down = false;
            double low = 1e9;
            for (double t = 1.0; t < 2.995; t += 0.01) {
                const double v = rms(r.audio, t, t + 0.01);
                low = std::min(low, v);
                const bool now = v < full * 0.3;
                if (now && !down) ++dips;
                down = now;
            }
            CHECK(dips == (bpm == 120.0 ? 4 : 2));
            CHECK(low < full * 0.05);
            // The cycle starts open, so the beat itself comes through.
            CHECK(rms(r.audio, 2.0, 2.01) > full * 0.9);
        }

        // Not synced, `rate` sets the speed; a hard shape spends more time at the extremes.
        auto level = [&](float shape) {
            auto r = render(*load("effects/tremolo.dsp", {{"depth", 1.f}, {"sync", 0.f}, {"rate", 2.f}, {"shape", shape}}).processor, 4.0, &in);
            int middle = 0, all = 0;
            for (double t = 1.0; t < 3.0; t += 0.005, ++all) {
                const double v = rms(r.audio, t, t + 0.005) / full;
                if (v > 0.2 && v < 0.8) ++middle;
            }
            CHECK(allFinite(r.audio));
            return double(middle) / all;
        };
        CHECK(level(1.f) < level(0.f) * 0.4);

        // Auto-pan: when the left is at its loudest the right is at its quietest, and the two stay level together.
        auto pan = render(*load("effects/tremolo.dsp", {{"depth", 1.f}, {"pan", 1.f}, {"division", 2.f}}).processor, 4.0, &in);
        CHECK(rms(pan.audio, 2.0, 2.01, 0) > full * 0.9);
        CHECK(rms(pan.audio, 2.0, 2.01, 1) < full * 0.1);
        CHECK(rms(pan.audio, 2.25, 2.26, 1) > full * 0.9);
        CHECK(rms(pan.audio, 2.25, 2.26, 0) < full * 0.1);

        const auto p = phrase(2.0);
        auto ref = render(*load("effects/tremolo.dsp").processor, 2.0, &p);
        checkReference("tremolo", ref.audio);
        checkSpeed("tremolo", ref);
    }

    TEST_CASE("amp: gain goes from clean to a roar without getting louder, the tone knobs and the cabinet shape it, the sides stay apart") {
        auto through = [](std::map<std::string, float> p, const AudioData& in) {
            return render(*load("effects/amp.dsp", std::move(p)).processor, in.numFrames() / kRate, &in).audio;
        };
        const auto note = sine(220.0, 1.0, 0.25);
        // With the gain down a tone comes through nearly as it went in; up, it grows overtones, the octave among them.
        const auto clean = through({{"gain", 0.f}, {"cabinet", 2.f}}, note);
        const auto roar = through({{"gain", 1.f}, {"cabinet", 2.f}}, note);
        CHECK(allFinite(roar));
        CHECK(partialAt(clean, 660.0) < partialAt(clean, 220.0) * 0.05);
        CHECK(partialAt(roar, 660.0) > partialAt(roar, 220.0) * 0.15);
        CHECK(partialAt(roar, 440.0) > partialAt(roar, 220.0) * 0.02);
        // More gain is more grit, not much more volume, and never far past full scale.
        MESSAGE("level: clean " << rms(clean, 0.5, 1.0) << ", roar " << rms(roar, 0.5, 1.0) << ", in " << rms(note, 0.5, 1.0));
        CHECK(rms(roar, 0.5, 1.0) < rms(clean, 0.5, 1.0) * 6.0);
        CHECK(rms(clean, 0.5, 1.0) > rms(note, 0.5, 1.0) * 0.4);
        CHECK(rms(clean, 0.5, 1.0) < rms(note, 0.5, 1.0) * 2.5);
        const auto loud = sine(220.0, 1.0, 1.0);
        CHECK(peak(through({{"gain", 1.f}, {"bass", 1.f}, {"treble", 1.f}, {"presence", 1.f}, {"cabinet", 2.f}}, loud)) < 2.5);
        CHECK(peak(through({{"gain", 1.f}}, loud)) < 1.5);
        // Each tone knob moves its own part of the range (measured clean, without a cabinet).
        auto levelAt = [&](double hz, const char* knob, float value) {
            std::map<std::string, float> p{{"gain", 0.f}, {"cabinet", 2.f}, {"presence", 0.f}};
            p[knob] = value;
            return rms(through(std::move(p), sine(hz, 1.0, 0.05)), 0.5, 1.0);
        };
        CHECK(levelAt(80.0, "bass", 1.f) > levelAt(80.0, "bass", 0.f) * 6.0);
        CHECK(levelAt(650.0, "middle", 1.f) > levelAt(650.0, "middle", 0.f) * 6.0);
        CHECK(levelAt(6000.0, "treble", 1.f) > levelAt(6000.0, "treble", 0.f) * 6.0);
        CHECK(levelAt(6000.0, "bass", 1.f) == doctest::Approx(levelAt(6000.0, "bass", 0.f)).epsilon(0.1));
        CHECK(levelAt(6000.0, "presence", 1.f) > levelAt(6000.0, "presence", 0.f) * 2.0);
        // A cabinet has no top and no deep bottom; the big one reaches lower than the small one.
        auto cab = [&](double hz, float which) {
            return rms(through({{"gain", 0.f}, {"cabinet", which}}, sine(hz, 1.0, 0.05)), 0.5, 1.0);
        };
        CHECK(cab(10000.0, 0.f) < cab(10000.0, 2.f) * 0.1);
        CHECK(cab(10000.0, 1.f) < cab(10000.0, 2.f) * 0.1);
        CHECK(cab(40.0, 0.f) < cab(40.0, 2.f) * 0.5);
        CHECK(cab(85.0, 1.f) > cab(85.0, 0.f) * 1.3);
        // Level is in dB, and the two sides are amplified apart.
        CHECK(rms(through({{"level", 6.f}}, note), 0.5, 1.0) == doctest::Approx(rms(through({}, note), 0.5, 1.0) * 1.995).epsilon(0.01));
        AudioData left = note;
        std::fill(left.channels[1].begin(), left.channels[1].end(), 0.0f);
        const auto oneSide = through({{"gain", 0.8f}}, left);
        CHECK(rms(oneSide, 0.5, 1.0, 0) > 0.01);
        CHECK(rms(oneSide, 0.5, 1.0, 1) < 1e-6);

        const auto ph = phrase(3.0);
        auto ref = render(*load("effects/amp.dsp", {{"gain", 0.6f}}).processor, 3.0, &ph);
        CHECK(allFinite(ref.audio));
        checkReference("amp", ref.audio);
        checkSpeed("amp", ref);
    }

    TEST_CASE("fold: louder waves are folded back down into more overtones, and off centre the octave appears") {
        const auto in = sine(220.0, 1.0, 0.5);
        auto fold = [&](std::map<std::string, float> p, const AudioData& from) {
            if (!p.count("tone")) p["tone"] = 18000.f;
            auto a = render(*load("effects/fold.dsp", std::move(p)).processor, 1.0, &from).audio;
            CHECK(allFinite(a));
            CHECK(peak(a) < 2.0);
            return a;
        };
        // Mix 0 is the original.
        CHECK(rms(fold({{"mix", 0.f}}, in), 0.3, 1.0) == doctest::Approx(rms(in, 0.3, 1.0)).epsilon(0.005));
        // With no fold the wave is only rounded: hardly any overtones.
        const auto round = fold({{"fold", 0.f}}, in);
        CHECK(partialAt(round, 660.0) < 0.05 * partialAt(round, 220.0));
        // Pushed in, the overtones take over, and far up the row.
        const auto hard = fold({{"fold", 0.8f}}, in);
        const double over = partialAt(hard, 660.0) + partialAt(hard, 1100.0) + partialAt(hard, 1540.0) + partialAt(hard, 1980.0);
        CHECK(over > 2.0 * partialAt(hard, 220.0));
        // In the middle there are only odd overtones; off centre the octave appears.
        CHECK(partialAt(hard, 440.0) < 0.02 * over);
        const auto leaning = fold({{"fold", 0.8f}, {"symmetry", 0.8f}}, in);
        CHECK(partialAt(leaning, 440.0) + partialAt(leaning, 880.0) > 0.2 * over);
        // Folding does not make a louder wave louder, it changes its overtones.
        const auto loud = sine(220.0, 1.0, 0.9);
        const auto harder = fold({{"fold", 0.8f}}, loud);
        CHECK(rms(harder, 0.5, 1.0) < 1.3 * rms(hard, 0.5, 1.0));
        CHECK(rms(harder, 0.5, 1.0) > 0.7 * rms(hard, 0.5, 1.0));
        CHECK(std::abs(partialAt(harder, 660.0) / partialAt(harder, 220.0) - partialAt(hard, 660.0) / partialAt(hard, 220.0)) > 0.1);
        // Tone takes the top off.
        const auto dark = fold({{"fold", 0.8f}, {"tone", 500.f}}, in);
        CHECK(partialAt(dark, 1980.0) < 0.2 * partialAt(hard, 1980.0));
        // Level turns the folded sound up and down.
        CHECK(rms(fold({{"level", -12.f}}, in), 0.5, 1.0) == doctest::Approx(0.251 * rms(fold({}, in), 0.5, 1.0)).epsilon(0.02));
        // Both sides are folded alike, and silence stays silent.
        CHECK(rms(hard, 0.5, 1.0, 0) == doctest::Approx(rms(hard, 0.5, 1.0, 1)));
        const auto nothing = sine(220.0, 1.0, 0.0);
        CHECK(rms(fold({{"symmetry", 1.f}}, nothing), 0.5, 1.0) < 1e-4);

        const auto ph = phrase(2.0);
        auto ref = render(*load("effects/fold.dsp").processor, 2.0, &ph);
        CHECK(allFinite(ref.audio));
        checkReference("fold", ref.audio);
        checkSpeed("fold", ref);
    }

    TEST_CASE("fuzz: a nearly square wave that holds its level, with an octave above, a sputter and a scooped tone") {
        const auto in = sine(220.0, 1.0, 0.3);
        auto fuzzed = [&](std::map<std::string, float> p, const AudioData& from) {
            if (!p.count("level")) p["level"] = 0.f;
            auto a = render(*load("effects/fuzz.dsp", std::move(p)).processor, 1.0, &from).audio;
            CHECK(allFinite(a));
            CHECK(peak(a) < 2.0);
            return a;
        };
        // Mix 0 is the original.
        CHECK(rms(fuzzed({{"mix", 0.f}}, in), 0.3, 1.0) == doctest::Approx(rms(in, 0.3, 1.0)).epsilon(0.005));
        // Before the tone, the fuzz is nearly a square wave: odd overtones at about a third and a fifth of
        // the note. Seen here through the dark end of the tone, which leaves the low ones nearly alone.
        const auto dark = fuzzed({{"tone", 0.f}}, in);
        CHECK(partialAt(dark, 660.0) > 0.15 * partialAt(dark, 220.0));
        CHECK(partialAt(dark, 440.0) < 0.2 * partialAt(dark, 660.0) + 0.1 * partialAt(dark, 220.0));
        // It holds its level: a note ten times quieter comes out nearly as loud.
        const auto faint = sine(220.0, 1.0, 0.03);
        CHECK(rms(fuzzed({{"tone", 0.f}}, faint), 0.5, 1.0) > 0.7 * rms(dark, 0.5, 1.0));
        // Less fuzz leaves the quiet note quieter.
        CHECK(rms(fuzzed({{"tone", 0.f}, {"fuzz", 6.f}}, faint), 0.5, 1.0) < 0.3 * rms(dark, 0.5, 1.0));
        // Octave: the octave above takes over from the note itself.
        const auto up = fuzzed({{"tone", 0.f}, {"octave", 1.f}}, in);
        CHECK(partialAt(up, 440.0) > 2.0 * partialAt(up, 220.0));
        CHECK(partialAt(dark, 440.0) < 0.5 * partialAt(dark, 220.0));
        // Sputter: a quiet note is cut out, a loud one still gets through.
        CHECK(rms(fuzzed({{"sputter", 1.f}}, faint), 0.5, 1.0) < 1e-4);
        const auto loud = sine(220.0, 1.0, 0.8);
        CHECK(rms(fuzzed({{"sputter", 1.f}}, loud), 0.5, 1.0) > 0.5 * rms(fuzzed({}, loud), 0.5, 1.0));
        // Tone: dark keeps the bottom, bright keeps the top, and the middle has the least in the middle.
        const auto bright = fuzzed({{"tone", 1.f}}, in), scooped = fuzzed({{"tone", 0.5f}}, in);
        CHECK(partialAt(dark, 220.0) > 5.0 * partialAt(bright, 220.0));
        CHECK(partialAt(bright, 3300.0) > 5.0 * partialAt(dark, 3300.0));
        CHECK(partialAt(scooped, 660.0) / partialAt(scooped, 220.0) < partialAt(bright, 660.0) / partialAt(bright, 220.0));
        CHECK(partialAt(scooped, 220.0) < partialAt(dark, 220.0));
        // Level turns the fuzz up and down.
        CHECK(rms(fuzzed({{"level", -12.f}}, in), 0.5, 1.0) == doctest::Approx(0.251 * rms(fuzzed({}, in), 0.5, 1.0)).epsilon(0.02));

        const auto ph = phrase(2.0);
        auto ref = render(*load("effects/fuzz.dsp").processor, 2.0, &ph);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 1.0);
        checkReference("fuzz", ref.audio);
        checkSpeed("fuzz", ref);
    }

    TEST_CASE("overdrive: drive adds harmonics without adding level, bite adds the octave, tone darkens") {
        const auto in = sine(220.0, 1.0, 0.5);
        // The share of the sound that is not the tone itself, and the level of one harmonic.
        auto partial = [](const AudioData& a, double hz) {
            double re = 0.0, im = 0.0;
            const size_t from = a.numFrames() / 2, n = a.numFrames() - from;
            for (size_t i = from; i < a.numFrames(); ++i) {
                const double w = 2 * std::numbers::pi * hz * double(i) / kRate;
                re += a.channels[0][i] * std::cos(w);
                im += a.channels[0][i] * std::sin(w);
            }
            return 2.0 * std::sqrt(re * re + im * im) / double(n);
        };
        auto dry = render(*load("effects/overdrive.dsp", {{"mix", 0.f}}).processor, 1.0, &in);
        CHECK(rms(dry.audio, 0.3, 1.0) == doctest::Approx(rms(in, 0.3, 1.0)).epsilon(0.005));

        auto clean = render(*load("effects/overdrive.dsp", {{"drive", 0.f}, {"bite", 0.f}, {"tone", 1.f}}).processor, 1.0, &in);
        auto hot = render(*load("effects/overdrive.dsp", {{"drive", 36.f}, {"bite", 0.f}, {"tone", 1.f}}).processor, 1.0, &in);
        CHECK(partial(hot.audio, 660.0) > partial(clean.audio, 660.0) * 4.0);
        CHECK(partial(hot.audio, 660.0) > partial(hot.audio, 220.0) * 0.15);
        CHECK(allFinite(hot.audio));
        // More drive is more grit, not much more volume, and never past full scale.
        CHECK(rms(hot.audio, 0.5, 1.0) < rms(in, 0.5, 1.0) * 2.0);
        CHECK(rms(hot.audio, 0.5, 1.0) > rms(in, 0.5, 1.0) * 0.5);
        const auto loud = sine(220.0, 1.0, 1.0);
        auto top = render(*load("effects/overdrive.dsp", {{"drive", 48.f}, {"bite", 1.f}, {"tone", 1.f}}).processor, 1.0, &loud);
        CHECK(peak(top.audio) < 1.5);

        // Even with no lean the octave (the second harmonic) is all but absent; bite brings it in.
        auto even = render(*load("effects/overdrive.dsp", {{"drive", 24.f}, {"bite", 0.f}, {"tone", 1.f}}).processor, 1.0, &in);
        auto lean = render(*load("effects/overdrive.dsp", {{"drive", 24.f}, {"bite", 1.f}, {"tone", 1.f}}).processor, 1.0, &in);
        CHECK(partial(even.audio, 440.0) < partial(even.audio, 220.0) * 0.01);
        CHECK(partial(lean.audio, 440.0) > partial(lean.audio, 220.0) * 0.05);
        // No standing offset comes out.
        double mean = 0.0;
        for (size_t i = lean.audio.numFrames() / 2; i < lean.audio.numFrames(); ++i) mean += lean.audio.channels[0][i];
        CHECK(std::abs(mean / (lean.audio.numFrames() / 2)) < 0.01);

        auto dark = render(*load("effects/overdrive.dsp", {{"drive", 36.f}, {"bite", 0.f}, {"tone", 0.f}}).processor, 1.0, &in);
        CHECK(partial(dark.audio, 2420.0) < partial(hot.audio, 2420.0) * 0.3);

        const auto p = phrase(2.0);
        auto ref = render(*load("effects/overdrive.dsp").processor, 2.0, &p);
        CHECK(allFinite(ref.audio));
        checkReference("overdrive", ref.audio);
        checkSpeed("overdrive", ref);
    }

    TEST_CASE("swell: every note fades in, after a gap or on a jump in level") {
        // Three notes: one from silence at 0.2 s, one after a gap at 1.2 s, and a louder one at 2.0 s
        // while the second still rings.
        AudioData in;
        in.sampleRate = kRate;
        in.channels.assign(2, std::vector<float>(static_cast<size_t>(3.0 * kRate), 0.0f));
        for (size_t i = 0; i < in.numFrames(); ++i) {
            const double t = i / kRate;
            const double level = (t >= 0.2 && t < 0.9) ? 0.2 : (t >= 1.2 && t < 2.0) ? 0.1 : t >= 2.0 ? 0.5 : 0.0;
            in.channels[0][i] = in.channels[1][i] = static_cast<float>(level * std::sin(2 * std::numbers::pi * 330.0 * t));
        }
        auto swelled = [&](std::map<std::string, float> p) {
            auto a = render(*load("effects/swell.dsp", std::move(p)).processor, 3.0, &in).audio;
            CHECK(allFinite(a));
            return a;
        };
        const auto s = swelled({{"attack", 200.f}});
        // The start of each note is taken off, and it is all there once the attack is over.
        CHECK(rms(s, 0.2, 0.23) < 0.05 * rms(in, 0.2, 0.23));
        CHECK(rms(s, 0.29, 0.31) < 0.5 * rms(in, 0.29, 0.31));
        CHECK(rms(s, 0.29, 0.31) > 0.1 * rms(in, 0.29, 0.31));
        CHECK(rms(s, 0.45, 0.85) == doctest::Approx(rms(in, 0.45, 0.85)).epsilon(0.01));
        // After the gap the next note swells again.
        CHECK(rms(s, 1.2, 1.23) < 0.05 * rms(in, 1.2, 1.23));
        CHECK(rms(s, 1.5, 1.9) == doctest::Approx(rms(in, 1.5, 1.9)).epsilon(0.01));
        // The louder note over the ringing one is a jump: it swells too.
        CHECK(rms(s, 2.01, 2.04) < 0.1 * rms(in, 2.01, 2.04));
        CHECK(rms(s, 2.4, 2.9) == doctest::Approx(rms(in, 2.4, 2.9)).epsilon(0.01));
        // With retrigger at 0 only a gap starts a new swell.
        const auto gaps = swelled({{"attack", 200.f}, {"retrigger", 0.f}});
        CHECK(rms(gaps, 2.01, 2.04) == doctest::Approx(rms(in, 2.01, 2.04)).epsilon(0.02));
        CHECK(rms(gaps, 1.2, 1.23) < 0.05 * rms(in, 1.2, 1.23));
        // A longer attack takes longer.
        const auto slow = swelled({{"attack", 1000.f}});
        CHECK(rms(slow, 0.45, 0.55) < 0.3 * rms(in, 0.45, 0.55));
        // Depth sets how far down a note starts; at 0 nothing changes.
        const auto half = swelled({{"attack", 200.f}, {"depth", 0.5f}});
        CHECK(rms(half, 0.205, 0.22) == doctest::Approx(0.5 * rms(in, 0.205, 0.22)).epsilon(0.08));
        const auto none = swelled({{"depth", 0.f}});
        CHECK(rms(none, 0.2, 2.9) == doctest::Approx(rms(in, 0.2, 2.9)).epsilon(0.001));
        // Playing under the threshold is not a note.
        CHECK(rms(swelled({{"threshold", -10.f}, {"retrigger", 0.f}}), 1.2, 1.9) < 1e-5);

        const auto ph = phrase(2.0);
        auto ref = render(*load("effects/swell.dsp", {{"attack", 80.f}}).processor, 2.0, &ph);
        CHECK(allFinite(ref.audio));
        checkReference("swell", ref.audio);
        checkSpeed("swell", ref);
    }

    TEST_CASE("gate: quiet sound is shut off, loud sound passes, and hold and range do what they say") {
        // Half a second loud, then the same tone 40 dB down.
        AudioData in = sine(440.0, 2.0, 0.5);
        const auto drop = static_cast<size_t>(0.5 * kRate);
        for (auto& ch : in.channels)
            for (size_t i = drop; i < ch.size(); ++i) ch[i] *= 0.01f;

        auto r = render(*load("effects/gate.dsp", {{"threshold", -30.f}, {"hold", 100.f}, {"release", 20.f}}).processor, 2.0, &in);
        CHECK(allFinite(r.audio));
        CHECK(rms(r.audio, 0.1, 0.45) == doctest::Approx(rms(in, 0.1, 0.45)).epsilon(0.01));
        // Still open through the hold, then it closes.
        CHECK(rms(r.audio, 0.52, 0.58) == doctest::Approx(rms(in, 0.52, 0.58)).epsilon(0.05));
        CHECK(rms(r.audio, 1.0, 2.0) < rms(in, 1.0, 2.0) * 0.001);
        // Both sides move together.
        CHECK(rms(r.audio, 0.1, 0.45, 1) == doctest::Approx(rms(in, 0.1, 0.45, 1)).epsilon(0.01));
        CHECK(rms(r.audio, 1.0, 2.0, 1) < rms(in, 1.0, 2.0, 1) * 0.001);

        // A longer hold keeps it open longer.
        auto longer = render(*load("effects/gate.dsp", {{"threshold", -30.f}, {"hold", 400.f}, {"release", 20.f}}).processor, 2.0, &in);
        CHECK(rms(longer.audio, 0.8, 0.88) == doctest::Approx(rms(in, 0.8, 0.88)).epsilon(0.05));
        CHECK(rms(r.audio, 0.8, 0.88) < rms(in, 0.8, 0.88) * 0.01);

        // Range -12: a shut gate turns down by 12 dB instead of to silence.
        auto partly = render(*load("effects/gate.dsp", {{"threshold", -30.f}, {"range", -12.f}, {"hold", 100.f}, {"release", 20.f}}).processor, 2.0, &in);
        CHECK(rms(partly.audio, 1.0, 2.0) / rms(in, 1.0, 2.0) == doctest::Approx(std::pow(10.0, -12.0 / 20.0)).epsilon(0.02));

        // Under the threshold from the start, nothing gets through; with the threshold at the bottom, everything does.
        const auto quiet = sine(440.0, 1.0, 0.005);
        auto shut = render(*load("effects/gate.dsp", {{"threshold", -30.f}}).processor, 1.0, &quiet);
        CHECK(peak(shut.audio) < 1e-5);
        auto wide = render(*load("effects/gate.dsp", {{"threshold", -80.f}}).processor, 1.0, &quiet);
        CHECK(rms(wide.audio, 0.2, 1.0) == doctest::Approx(rms(quiet, 0.2, 1.0)).epsilon(0.01));

        const auto p = phrase(2.0);
        auto ref = render(*load("effects/gate.dsp", {{"threshold", -24.f}}).processor, 2.0, &p);
        checkReference("gate", ref.audio);
        checkSpeed("gate", ref);
    }

    TEST_CASE("multiband: each part is turned down on its own, and with nothing to do the sound passes at its level") {
        // Three pure tones, one in each part.
        auto three = [](double low, double mid, double high) {
            AudioData a = sine(80.0, 1.5, low);
            const AudioData b = sine(1000.0, 1.5, mid), c = sine(8000.0, 1.5, high);
            for (size_t ch = 0; ch < a.channels.size(); ++ch)
                for (size_t i = 0; i < a.channels[ch].size(); ++i) a.channels[ch][i] += b.channels[ch][i] + c.channels[ch][i];
            return a;
        };
        const std::map<std::string, float> open = {{"low threshold", 0.f}, {"mid threshold", 0.f}, {"high threshold", 0.f}};
        // Nothing over a threshold: every pitch comes out as loud as it went in,
        // also right at the splits and between them.
        for (double hz : {80.0, 200.0, 450.0, 1000.0, 3000.0, 5000.0, 8000.0}) {
            const auto in = sine(hz, 1.0, 0.25);
            auto r = render(*load("effects/multiband.dsp", open).processor, 1.0, &in);
            INFO(hz << " Hz");
            CHECK(partialAt(r.audio, hz) == doctest::Approx(0.25).epsilon(0.02));
        }
        // A loud low part is turned down; the middle and the top are not.
        auto lows = open;
        lows["low threshold"] = -30.f;
        lows["ratio"] = 4.f;
        const auto in = three(0.5, 0.1, 0.1);
        auto m = load("effects/multiband.dsp", lows);
        auto r = render(*m.processor, 1.5, &in);
        CHECK(allFinite(r.audio));
        // 0.5 is -6 dB: 24 dB over, and 4:1 leaves 6 dB over, so 18 dB down.
        CHECK(partialAt(r.audio, 80.0) == doctest::Approx(0.5 * std::pow(10.0, -18.0 / 20)).epsilon(0.08));
        CHECK(partialAt(r.audio, 1000.0) == doctest::Approx(0.1).epsilon(0.03));
        CHECK(partialAt(r.audio, 8000.0) == doctest::Approx(0.1).epsilon(0.03));
        // Three meters, one per part, and only the lows' has moved.
        const auto shown = m.processor->readouts();
        REQUIRE(shown.size() == 3);
        CHECK(shown[0].id == "low reduction");
        CHECK(shown[0].unit == "dB");
        CHECK(m.processor->readout(0) == doctest::Approx(-18.0f).epsilon(0.08));
        CHECK(m.processor->readout(1) > -0.5f);
        CHECK(m.processor->readout(2) > -0.5f);
        // The top on its own, and each part's gain afterwards.
        auto top = open;
        top["high threshold"] = -40.f;
        top["ratio"] = 10.f;
        top["mid gain"] = 6.f;
        auto t = render(*load("effects/multiband.dsp", top).processor, 1.5, &in);
        CHECK(partialAt(t.audio, 8000.0) < 0.1 * 0.25);
        CHECK(partialAt(t.audio, 80.0) == doctest::Approx(0.5).epsilon(0.03));
        CHECK(partialAt(t.audio, 1000.0) == doctest::Approx(0.2).epsilon(0.04));
        // Mix at 0 is the sound as it came.
        auto dry = lows;
        dry["mix"] = 0.f;
        auto d = render(*load("effects/multiband.dsp", dry).processor, 1.5, &in);
        CHECK(partialAt(d.audio, 80.0) == doctest::Approx(0.5).epsilon(0.02));

        const auto ph = phrase(2.0);
        auto ref = render(*load("effects/multiband.dsp").processor, 2.0, &ph);
        CHECK(allFinite(ref.audio));
        checkReference("multiband", ref.audio);
        checkSpeed("multiband", ref);
    }

    TEST_CASE("de-esser: a loud top is turned down by the range, a quiet top and the rest are left alone") {
        auto partial = [](const AudioData& a, double hz) {
            double re = 0.0, im = 0.0;
            const size_t from = a.numFrames() / 2, n = a.numFrames() - from;
            for (size_t i = from; i < a.numFrames(); ++i) {
                const double w = 2 * std::numbers::pi * hz * double(i) / kRate;
                re += a.channels[0][i] * std::cos(w);
                im += a.channels[0][i] * std::sin(w);
            }
            return 2.0 * std::sqrt(re * re + im * im) / double(n);
        };
        auto mixOf = [](double top) {
            AudioData a = sine(300.0, 1.0, 0.3);
            const AudioData b = sine(10000.0, 1.0, top);
            for (size_t c = 0; c < a.channels.size(); ++c)
                for (size_t i = 0; i < a.channels[c].size(); ++i) a.channels[c][i] += b.channels[c][i];
            return a;
        };
        const std::map<std::string, float> set = {{"frequency", 5000.f}, {"threshold", -30.f}, {"range", 12.f}};

        // A top 16 dB over the threshold comes down by the whole range; the body stays.
        const auto loud = mixOf(0.2);
        auto r = render(*load("effects/deesser.dsp", set).processor, 1.0, &loud);
        CHECK(allFinite(r.audio));
        CHECK(partial(r.audio, 300.0) == doctest::Approx(0.3).epsilon(0.02));
        CHECK(partial(r.audio, 10000.0) < 0.2 * 0.36);
        CHECK(partial(r.audio, 10000.0) > 0.2 * 0.22);

        // A smaller range takes less away, and range 0 takes nothing.
        auto some = set;
        some["range"] = 6.f;
        auto half = render(*load("effects/deesser.dsp", some).processor, 1.0, &loud);
        CHECK(partial(half.audio, 10000.0) > partial(r.audio, 10000.0) * 1.5);
        some["range"] = 0.f;
        auto none = render(*load("effects/deesser.dsp", some).processor, 1.0, &loud);
        CHECK(partial(none.audio, 10000.0) == doctest::Approx(0.2).epsilon(0.03));

        // A top under the threshold passes as it came.
        const auto soft = mixOf(0.01);
        auto s = render(*load("effects/deesser.dsp", set).processor, 1.0, &soft);
        CHECK(partial(s.audio, 10000.0) == doctest::Approx(0.01).epsilon(0.03));
        CHECK(partial(s.audio, 300.0) == doctest::Approx(0.3).epsilon(0.02));

        // Listen plays the top part alone.
        auto heard = set;
        heard["listen"] = 1.f;
        auto top = render(*load("effects/deesser.dsp", heard).processor, 1.0, &loud);
        CHECK(partial(top.audio, 300.0) < 0.3 * 0.001);
        CHECK(partial(top.audio, 10000.0) > 0.2 * 0.85);

        const auto p = phrase(2.0);
        auto ref = render(*load("effects/deesser.dsp", {{"frequency", 3000.f}, {"threshold", -40.f}}).processor, 2.0, &p);
        CHECK(allFinite(ref.audio));
        checkReference("deesser", ref.audio);
        checkSpeed("deesser", ref);
    }

    TEST_CASE("ring mod: a ring modulator makes both sides of the pitch, a shifter only one") {
        const auto in = sine(1000.0, 1.0, 0.5);
        auto ring = render(*load("effects/ringmod.dsp", {{"mode", 0.f}, {"frequency", 300.f}}).processor, 1.0, &in);
        CHECK(allFinite(ring.audio));
        CHECK(partialAt(ring.audio, 1300.0) == doctest::Approx(0.25).epsilon(0.03));
        CHECK(partialAt(ring.audio, 700.0) == doctest::Approx(0.25).epsilon(0.03));
        CHECK(partialAt(ring.audio, 1000.0) < 0.005);

        auto up = render(*load("effects/ringmod.dsp", {{"mode", 1.f}, {"frequency", 300.f}}).processor, 1.0, &in);
        CHECK(partialAt(up.audio, 1300.0) == doctest::Approx(0.5).epsilon(0.03));
        CHECK(partialAt(up.audio, 700.0) < 0.005);
        CHECK(partialAt(up.audio, 1000.0) < 0.005);
        auto down = render(*load("effects/ringmod.dsp", {{"mode", 2.f}, {"frequency", 300.f}}).processor, 1.0, &in);
        CHECK(partialAt(down.audio, 700.0) == doctest::Approx(0.5).epsilon(0.03));
        CHECK(partialAt(down.audio, 1300.0) < 0.005);

        // The shift holds for low and high notes alike.
        for (double hz : {110.0, 4000.0}) {
            const auto tone = sine(hz, 1.0, 0.5);
            auto r = render(*load("effects/ringmod.dsp", {{"mode", 1.f}, {"frequency", 50.f}}).processor, 1.0, &tone);
            CHECK(partialAt(r.audio, hz + 50.0) == doctest::Approx(0.5).epsilon(0.03));
            CHECK(partialAt(r.audio, hz - 50.0) < 0.01);
        }

        // Spread moves the right side's sine up by a fifth of the frequency; mix 0 is the original.
        auto wide = render(*load("effects/ringmod.dsp", {{"mode", 1.f}, {"frequency", 300.f}, {"spread", 1.f}}).processor, 1.0, &in);
        CHECK(partialAt(wide.audio, 1300.0, 0) == doctest::Approx(0.5).epsilon(0.03));
        CHECK(partialAt(wide.audio, 1360.0, 1) == doctest::Approx(0.5).epsilon(0.03));
        auto dry = render(*load("effects/ringmod.dsp", {{"mix", 0.f}}).processor, 1.0, &in);
        CHECK(partialAt(dry.audio, 1000.0) == doctest::Approx(0.5).epsilon(0.005));

        const auto p = phrase(2.0);
        auto ref = render(*load("effects/ringmod.dsp").processor, 2.0, &p);
        CHECK(allFinite(ref.audio));
        checkReference("ringmod", ref.audio);
        checkSpeed("ringmod", ref);
    }

    TEST_CASE("resonator: a hit rings the chord's notes in tune, for as long as the decay says") {
        // A click of noise, then silence.
        AudioData hit;
        hit.sampleRate = kRate;
        hit.channels.assign(2, std::vector<float>(static_cast<size_t>(2.0 * kRate), 0.0f));
        uint32_t seed = 777;
        for (size_t i = 0; i < 480; ++i) {
            seed = seed * 1664525u + 1013904223u;
            hit.channels[0][i] = hit.channels[1][i] = static_cast<float>(((seed >> 8) / double(1 << 24) * 2.0 - 1.0) * 0.8);
        }
        auto hz = [](double key) { return 440.0 * std::pow(2.0, (key - 69.0) / 12.0); };
        // The strongest pitch within a semitone of `key`, as cents off it.
        auto centsOff = [&](const AudioData& a, double key) {
            double best = 0.0, at = 0.0;
            for (double c = -100.0; c <= 100.0; c += 2.0) {
                const double v = partialAt(a, hz(key + c / 100.0));
                if (v > best) { best = v; at = c; }
            }
            return at;
        };

        const std::map<std::string, float> major = {{"note", 57.f}, {"chord", 2.f}, {"decay", 4.f}, {"tone", 1.f}, {"spread", 0.f}, {"mix", 1.f}};
        auto r = render(*load("effects/resonator.dsp", major).processor, 2.0, &hit);
        CHECK(allFinite(r.audio));
        for (double key : {57.0, 61.0, 64.0, 69.0}) CHECK(std::abs(centsOff(r.audio, key)) <= 6.0);
        // The minor third is not there in a major chord, and is in a minor one.
        auto minorSet = major;
        minorSet["chord"] = 3.f;
        auto minor = render(*load("effects/resonator.dsp", minorSet).processor, 2.0, &hit);
        CHECK(partialAt(minor.audio, hz(60.0)) > partialAt(r.audio, hz(60.0)) * 8.0);
        CHECK(partialAt(r.audio, hz(61.0)) > partialAt(minor.audio, hz(61.0)) * 8.0);

        // Dull strings stay in tune too.
        auto dullSet = major;
        dullSet["tone"] = 0.f;
        auto dull = render(*load("effects/resonator.dsp", dullSet).processor, 2.0, &hit);
        CHECK(std::abs(centsOff(dull.audio, 57.0)) <= 8.0);

        // Decay 4: about 15 dB down after a second. Decay 0.5: long gone.
        const double early = rms(r.audio, 0.05, 0.15), late = rms(r.audio, 1.05, 1.15);
        CHECK(late / early == doctest::Approx(std::pow(10.0, -15.0 / 20.0)).epsilon(0.35));
        auto shortSet = major;
        shortSet["decay"] = 0.5f;
        auto brief = render(*load("effects/resonator.dsp", shortSet).processor, 2.0, &hit);
        CHECK(rms(brief.audio, 1.05, 1.15) < rms(brief.audio, 0.05, 0.15) * 0.002);

        // Spread puts different strings on each side; mix 0 is the original.
        auto wideSet = major;
        wideSet["spread"] = 1.f;
        auto wide = render(*load("effects/resonator.dsp", wideSet).processor, 2.0, &hit);
        CHECK(partialAt(wide.audio, hz(57.0), 0) > partialAt(wide.audio, hz(57.0), 1) * 20.0);
        CHECK(partialAt(wide.audio, hz(61.0), 1) > partialAt(wide.audio, hz(61.0), 0) * 20.0);
        auto drySet = major;
        drySet["mix"] = 0.f;
        auto dry = render(*load("effects/resonator.dsp", drySet).processor, 2.0, &hit);
        CHECK(rms(dry.audio, 0.0, 0.01) == doctest::Approx(rms(hit, 0.0, 0.01)).epsilon(0.005));
        CHECK(peak(dry.audio) == doctest::Approx(peak(hit)).epsilon(0.005));

        // A loud note that matches a string does not run away.
        const auto loud = sine(hz(57.0), 2.0, 0.9);
        auto hot = render(*load("effects/resonator.dsp", {{"note", 57.f}, {"decay", 10.f}, {"mix", 1.f}}).processor, 2.0, &loud);
        CHECK(allFinite(hot.audio));
        CHECK(peak(hot.audio) <= 1.0);

        const auto p = phrase(2.0);
        auto ref = render(*load("effects/resonator.dsp").processor, 2.0, &p);
        CHECK(allFinite(ref.audio));
        checkReference("resonator", ref.audio);
        checkSpeed("resonator", ref);
    }

    TEST_CASE("pitch shifter: moves a note by the semitones asked for and keeps its level") {
        const auto in = sine(440.0, 2.0, 0.5);
        auto hz = [](double semis) { return 440.0 * std::pow(2.0, semis / 12.0); };
        // All of the sound within a quarter tone of `centre`.
        auto near = [&](const AudioData& a, double semis) {
            double sum = 0.0;
            for (double c = -50.0; c <= 50.0; c += 5.0) {
                const double v = partialAt(a, hz(semis + c / 100.0));
                sum += v * v;
            }
            return std::sqrt(sum);
        };
        for (float semis : {12.f, 7.f, -5.f, -12.f}) {
            auto r = render(*load("effects/pitch.dsp", {{"pitch", semis}, {"mix", 1.f}}).processor, 2.0, &in);
            CHECK(allFinite(r.audio));
            CHECK(near(r.audio, semis) > near(r.audio, 0.0) * 10.0);
            CHECK(rms(r.audio, 1.0, 2.0) == doctest::Approx(rms(in, 1.0, 2.0)).epsilon(0.2));
        }

        // No move: the same sound a grain later.
        auto same = render(*load("effects/pitch.dsp", {{"pitch", 0.f}, {"mix", 1.f}}).processor, 2.0, &in);
        CHECK(partialAt(same.audio, 440.0) == doctest::Approx(0.5).epsilon(0.01));

        // Fine moves it by cents: 100 cents is the next semitone.
        auto fine = render(*load("effects/pitch.dsp", {{"pitch", 0.f}, {"fine", 100.f}, {"mix", 1.f}}).processor, 2.0, &in);
        CHECK(near(fine.audio, 1.0) > near(fine.audio, 0.0) * 5.0);

        // Feedback sends it round again: an octave up comes back two octaves up as well.
        auto once = render(*load("effects/pitch.dsp", {{"pitch", 12.f}, {"mix", 1.f}}).processor, 2.0, &in);
        auto round = render(*load("effects/pitch.dsp", {{"pitch", 12.f}, {"feedback", 0.6f}, {"mix", 1.f}}).processor, 2.0, &in);
        CHECK(allFinite(round.audio));
        CHECK(near(round.audio, 24.0) > near(once.audio, 24.0) * 10.0);
        CHECK(near(round.audio, 24.0) > near(round.audio, 12.0) * 0.3);
        CHECK(peak(round.audio) < 2.0);

        auto dry = render(*load("effects/pitch.dsp", {{"mix", 0.f}}).processor, 2.0, &in);
        CHECK(partialAt(dry.audio, 440.0) == doctest::Approx(0.5).epsilon(0.005));

        const auto p = phrase(2.0);
        auto ref = render(*load("effects/pitch.dsp").processor, 2.0, &p);
        CHECK(allFinite(ref.audio));
        checkReference("pitch", ref.audio);
        checkSpeed("pitch", ref);
    }

    TEST_CASE("vocoder: the track is only heard in the bands where the key is loud") {
        const auto carrier = hiss(1.0, 0.3);
        const auto key = sine(1000.0, 1.0, 0.5);
        const AudioData silence = sine(1000.0, 1.0, 0.0);
        auto m = load("effects/vocoder.dsp", {{"noise", 0.f}});
        REQUIRE(m.processor);
        CHECK(m.processor->takesSidechain());

        // A key at 1 kHz lets the track through around 1 kHz and nowhere else.
        auto r = render(*m.processor, 1.0, &carrier, {}, 120.0, &key);
        CHECK(allFinite(r.audio));
        const double mid = bandAt(r.audio, 850.0, 1150.0);
        CHECK(mid > bandAt(carrier, 850.0, 1150.0) * 0.5);
        CHECK(peak(r.audio) < 1.0);
        CHECK(rms(r.audio, 0.5, 1.0) > 0.02);
        CHECK(mid > bandAt(r.audio, 250.0, 550.0) * 10.0);
        CHECK(mid > bandAt(r.audio, 3850.0, 4150.0) * 10.0);
        // The key itself is not in the result: with a silent track there is nothing.
        auto empty = render(*load("effects/vocoder.dsp", {{"noise", 0.f}}).processor, 1.0, &silence, {}, 120.0, &key);
        CHECK(peak(empty.audio) < 1e-4);
        // A silent key shuts every band.
        auto shut = render(*load("effects/vocoder.dsp", {{"noise", 0.f}}).processor, 1.0, &carrier, {}, 120.0, &silence);
        CHECK(rms(shut.audio, 0.5, 1.0) < rms(carrier, 0.5, 1.0) * 0.001);

        // Shift moves where the track is cut, an octave up here.
        auto high = render(*load("effects/vocoder.dsp", {{"noise", 0.f}, {"shift", 12.f}}).processor, 1.0, &carrier, {}, 120.0, &key);
        CHECK(bandAt(high.audio, 1850.0, 2150.0) > bandAt(high.audio, 850.0, 1150.0) * 3.0);

        // Noise gives a silent track something to say.
        auto breath = render(*load("effects/vocoder.dsp", {{"noise", 1.f}}).processor, 1.0, &silence, {}, 120.0, &key);
        CHECK(bandAt(breath.audio, 850.0, 1150.0) > bandAt(breath.audio, 3850.0, 4150.0) * 10.0);
        CHECK(rms(breath.audio, 0.5, 1.0) > 0.01);

        // Gain is in dB, and mix 0 is the track as it came.
        auto quiet = render(*load("effects/vocoder.dsp", {{"noise", 0.f}, {"gain", 0.f}}).processor, 1.0, &carrier, {}, 120.0, &key);
        CHECK(rms(r.audio, 0.5, 1.0) / rms(quiet.audio, 0.5, 1.0) == doctest::Approx(std::pow(10.0, 18.0 / 20.0)).epsilon(0.02));
        auto dry = render(*load("effects/vocoder.dsp", {{"mix", 0.f}}).processor, 1.0, &carrier, {}, 120.0, &key);
        CHECK(rms(dry.audio, 0.5, 1.0) == doctest::Approx(rms(carrier, 0.5, 1.0)).epsilon(0.005));

        // With no key picked the track shapes itself.
        const auto p = phrase(2.0);
        auto ref = render(*load("effects/vocoder.dsp").processor, 2.0, &p);
        CHECK(allFinite(ref.audio));
        CHECK(rms(ref.audio, 0.0, 0.5) > 0.001);
        CHECK(peak(ref.audio) < 1.0);
        CHECK(peak(ref.audio) > 0.02);
        checkReference("vocoder", ref.audio);
        checkSpeed("vocoder", ref);
    }

    TEST_CASE("stutter: the last slice repeats on the clock while it is on, then the sound carries on") {
        // At 120 beats a minute an eighth is 0.25 s. A click at 0.9 s, and a tone from 2.5 s on.
        AudioData in = sine(440.0, 4.0, 0.25);
        for (auto& ch : in.channels) {
            for (size_t i = 0; i < static_cast<size_t>(2.5 * kRate); ++i) ch[i] = 0.0f;
            for (size_t i = static_cast<size_t>(0.9 * kRate); i < static_cast<size_t>(0.9 * kRate) + 48; ++i) ch[i] = 0.8f;
        }
        // Sets `repeat` to 1 from `on` seconds to `off` seconds.
        auto run = [&](std::map<std::string, float> set, double on, double off) {
            if (!set.count("length")) set["length"] = 1.f;
            auto m = load("effects/stutter.dsp", std::move(set));
            int index = -1;
            const auto params = m.processor->parameters();
            for (size_t i = 0; i < params.size(); ++i)
                if (params[i].id == "repeat") index = static_cast<int>(i);
            REQUIRE(index >= 0);
            auto* p = m.processor.get();
            return render(*p, 4.0, &in, {}, 120.0, nullptr, [p, index, on, off](double t) {
                p->setParameter(index, t >= on && t < off ? 1.0f : 0.0f);
            }).audio;
        };
        // When the loudest moment between two times comes, in seconds; -1 for silence.
        auto clickAt = [](const AudioData& a, double from, double to) {
            size_t best = 0;
            float top = 0.0f;
            for (size_t i = static_cast<size_t>(from * kRate); i < static_cast<size_t>(to * kRate); ++i)
                if (std::abs(a.channels[0][i]) > top) {
                    top = std::abs(a.channels[0][i]);
                    best = i;
                }
            return top > 0.01f ? double(best) / kRate : -1.0;
        };

        // Off, it changes nothing.
        const auto idle = run({}, 9.0, 9.0);
        double diff = 0.0;
        for (size_t i = 0; i < idle.numFrames(); ++i) diff = std::max(diff, double(std::abs(idle.channels[0][i] - in.channels[0][i])));
        CHECK(diff < 1e-6);

        // On from 1.0 s to 2.0 s: the eighth before it (0.75 to 1.0 s, the click 0.15 s in) plays four more times.
        const auto on = run({}, 1.0, 2.0);
        CHECK(allFinite(on));
        const double first = clickAt(on, 1.0, 1.25);
        MESSAGE("the click comes back at " << first << " s");
        REQUIRE(first > 0.0);
        CHECK(first == doctest::Approx(1.15).epsilon(0.02));  // the switch is heard at the next block
        for (int k = 1; k < 4; ++k) CHECK(clickAt(on, 1.0 + 0.25 * k, 1.25 + 0.25 * k) == doctest::Approx(first + 0.25 * k).epsilon(0.0005));
        CHECK(peak(on) == doctest::Approx(0.8).epsilon(0.01));
        // Switched off, the repeats stop and what is coming in is heard again.
        CHECK(clickAt(on, 2.05, 2.45) < 0.0);
        CHECK(rms(on, 2.6, 4.0) == doctest::Approx(rms(in, 2.6, 4.0)).epsilon(0.001));
        // While on, what comes in is not heard: here the tone, with the switch on over its start.
        const auto over = run({}, 2.3, 3.0);
        CHECK(rms(over, 2.55, 2.95) < 1e-4);
        CHECK(rms(over, 3.1, 4.0) == doctest::Approx(rms(in, 3.1, 4.0)).epsilon(0.001));
        // ... unless mix lets it through under the repeats.
        CHECK(rms(run({{"mix", 0.5f}}, 2.3, 3.0), 2.55, 2.95) == doctest::Approx(rms(in, 2.55, 2.95) * 0.5).epsilon(0.02));

        // A sixteenth is half as long: the slice from 0.875 s, the click 0.025 s in, eight times.
        const auto fast = run({{"length", 3.f}}, 1.0, 2.0);
        const double f0 = clickAt(fast, 1.0, 1.125);
        REQUIRE(f0 > 0.0);
        CHECK(f0 == doctest::Approx(1.025).epsilon(0.02));
        CHECK(clickAt(fast, 1.125, 1.25) == doctest::Approx(f0 + 0.125).epsilon(0.0005));
        // Backward, the click is as far from the start of each repeat as it was from the end of the slice:
        // 0.1 s, give or take the block the switch waited for. The repeats are still an eighth apart.
        const auto back = run({{"direction", 1.f}}, 1.0, 2.0);
        const double b0 = clickAt(back, 1.0, 1.25);
        CHECK(b0 > 1.098);
        CHECK(b0 < 1.115);
        CHECK(clickAt(back, b0 + 0.2, b0 + 0.3) == doctest::Approx(b0 + 0.25).epsilon(0.0005));
        // A short gate cuts the later part of each slice, where the click is.
        CHECK(clickAt(run({{"gate", 0.5f}}, 1.0, 2.0), 1.0, 2.0) < 0.0);
        // Decay: each repeat is that much quieter.
        const auto fading = run({{"decay", 0.5f}}, 1.0, 2.0);
        auto top = [](const AudioData& a, double from, double to) {
            float t = 0.0f;
            for (size_t i = static_cast<size_t>(from * kRate); i < static_cast<size_t>(to * kRate); ++i) t = std::max(t, std::abs(a.channels[0][i]));
            return double(t);
        };
        CHECK(top(fading, 1.0, 1.25) == doctest::Approx(0.8).epsilon(0.01));
        CHECK(top(fading, 1.25, 1.5) == doctest::Approx(0.4).epsilon(0.01));
        CHECK(top(fading, 1.5, 1.75) == doctest::Approx(0.2).epsilon(0.01));

        // The reference: a phrase with the last sixteenth of every other beat repeated for a beat.
        const auto ph = phrase(3.0);
        auto m = load("effects/stutter.dsp");
        int index = -1;
        const auto params = m.processor->parameters();
        for (size_t i = 0; i < params.size(); ++i)
            if (params[i].id == "repeat") index = static_cast<int>(i);
        auto* p = m.processor.get();
        auto ref = render(*p, 3.0, &ph, {}, 120.0, nullptr, [p, index](double t) {
            p->setParameter(index, std::fmod(t, 1.0) >= 0.5 ? 1.0f : 0.0f);
        });
        CHECK(allFinite(ref.audio));
        checkReference("stutter", ref.audio);
        checkSpeed("stutter", ref);
    }

    TEST_CASE("brake: the sound slows to a standstill while stop is on and spins back up after") {
        const AudioData in = sine(880.0, 4.0, 0.5);
        const double full = rms(in, 0.2, 0.9);
        // Sets `stop` to 1 from `on` seconds to `off` seconds.
        auto run = [&](std::map<std::string, float> set, double on, double off) {
            auto m = load("effects/brake.dsp", std::move(set));
            int index = -1;
            const auto params = m.processor->parameters();
            for (size_t i = 0; i < params.size(); ++i)
                if (params[i].id == "stop") index = static_cast<int>(i);
            REQUIRE(index >= 0);
            auto* p = m.processor.get();
            auto r = render(*p, 4.0, &in, {}, 120.0, nullptr, [p, index, on, off](double t) {
                p->setParameter(index, t >= on && t < off ? 1.0f : 0.0f);
            });
            CHECK(allFinite(r.audio));
            CHECK(peak(r.audio) < 0.6);
            return r.audio;
        };
        // How many times the sound crosses zero going up in a second, from `from` to `to`.
        auto crossings = [](const AudioData& a, double from, double to) {
            int n = 0;
            const auto& x = a.channels[0];
            for (size_t i = static_cast<size_t>(from * kRate) + 1; i < static_cast<size_t>(to * kRate); ++i)
                if (x[i - 1] <= 0.0f && x[i] > 0.0f) ++n;
            return n / (to - from);
        };
        // Off, it changes nothing.
        const auto idle = run({}, 9.0, 9.0);
        CHECK(rms(idle, 0.2, 0.9) == doctest::Approx(full).epsilon(0.001));
        CHECK(crossings(idle, 1.0, 2.0) == doctest::Approx(880.0).epsilon(0.002));

        // Stop at 1 s, taking a second: the pitch falls with the speed, about three quarters of the way
        // down a quarter of the way in and a quarter three quarters in, then silence.
        const auto stopped = run({{"time", 1.f}, {"start", 0.4f}}, 1.0, 2.5);
        CHECK(crossings(stopped, 0.25, 0.75) == doctest::Approx(880.0).epsilon(0.005));
        CHECK(crossings(stopped, 1.2, 1.3) == doctest::Approx(880.0 * 0.75).epsilon(0.03));
        CHECK(crossings(stopped, 1.7, 1.8) == doctest::Approx(880.0 * 0.25).epsilon(0.06));
        CHECK(rms(stopped, 1.1, 1.3) > full * 0.9);
        CHECK(rms(stopped, 2.1, 2.45) < full * 0.001);
        // Let go at 2.5 s: it spins back up in 0.4 s, halfway in speed halfway through, then it is the sound as it comes.
        CHECK(crossings(stopped, 2.66, 2.74) == doctest::Approx(880.0 * 0.5).epsilon(0.06));
        CHECK(crossings(stopped, 3.0, 3.9) == doctest::Approx(880.0).epsilon(0.002));
        CHECK(rms(stopped, 3.0, 3.9) == doctest::Approx(full).epsilon(0.01));
        // A longer time is still on its way down where the shorter one has stopped.
        const auto slow = run({{"time", 3.f}}, 1.0, 9.0);
        CHECK(rms(slow, 2.1, 2.45) > full * 0.9);
        CHECK(crossings(slow, 2.45, 2.55) == doctest::Approx(880.0 * 0.5).epsilon(0.04));
        // Let go in the middle of slowing down, it comes back from there without a bang.
        const auto early = run({{"time", 1.f}, {"start", 0.2f}}, 1.0, 1.5);
        CHECK(crossings(early, 2.0, 3.0) == doctest::Approx(880.0).epsilon(0.002));
        double jump = 0.0;
        for (size_t i = static_cast<size_t>(1.45 * kRate); i < static_cast<size_t>(1.8 * kRate); ++i)
            jump = std::max(jump, std::abs(double(early.channels[0][i]) - early.channels[0][i - 1]));
        CHECK(jump < 0.12);

        const auto ph = phrase(3.0);
        auto m = load("effects/brake.dsp");
        auto* p = m.processor.get();
        auto ref = render(*p, 3.0, &ph, {}, 120.0, nullptr, [p](double t) { p->setParameter(0, t >= 1.0 && t < 2.2 ? 1.0f : 0.0f); });
        CHECK(allFinite(ref.audio));
        checkReference("brake", ref.audio);
        checkSpeed("brake", ref);
    }

    TEST_CASE("freeze: holds the last moment of sound until it is let go") {
        // A note for a second, then nothing.
        AudioData in = sine(440.0, 4.0, 0.5);
        for (auto& ch : in.channels)
            for (size_t i = static_cast<size_t>(1.0 * kRate); i < ch.size(); ++i) ch[i] = 0.0f;

        // Sets `freeze` to 1 from `on` seconds to `off` seconds.
        auto run = [&](std::map<std::string, float> set, double on, double off) {
            auto m = load("effects/freeze.dsp", std::move(set));
            int index = -1;
            const auto params = m.processor->parameters();
            for (size_t i = 0; i < params.size(); ++i)
                if (params[i].id == "freeze") index = static_cast<int>(i);
            REQUIRE(index >= 0);
            auto* p = m.processor.get();
            return render(*p, 4.0, &in, {}, 120.0, nullptr, [p, index, on, off](double t) {
                p->setParameter(index, t >= on && t < off ? 1.0f : 0.0f);
            });
        };

        // Off, it changes nothing.
        auto idle = run({}, 9.0, 9.0);
        CHECK(rms(idle.audio, 0.2, 0.9) == doctest::Approx(rms(in, 0.2, 0.9)).epsilon(0.001));
        CHECK(peak(idle.audio) == doctest::Approx(0.5).epsilon(0.001));
        CHECK(rms(idle.audio, 1.5, 4.0) < 1e-6);

        // Frozen just before the note ends, it carries on at the same level and pitch.
        auto r = run({{"length", 200.f}, {"fade", 20.f}}, 0.9, 3.0);
        CHECK(allFinite(r.audio));
        CHECK(rms(r.audio, 1.5, 2.9) == doctest::Approx(rms(in, 0.2, 0.9)).epsilon(0.15));
        CHECK(rms(r.audio, 1.5, 2.9, 1) == doctest::Approx(rms(in, 0.2, 0.9)).epsilon(0.15));
        AudioData heldPart = r.audio;
        for (auto& ch : heldPart.channels) ch.erase(ch.begin(), ch.begin() + static_cast<long>(1.5 * kRate));
        for (auto& ch : heldPart.channels) ch.resize(static_cast<size_t>(1.4 * kRate));
        CHECK(bandAt(heldPart, 420.0, 460.0) > bandAt(heldPart, 600.0, 2000.0) * 5.0);
        // It never dips to nothing on the way round.
        for (double t = 1.5; t < 2.9; t += 0.05) CHECK(rms(r.audio, t, t + 0.05) > rms(in, 0.2, 0.9) * 0.5);
        // Let go, it is gone after the fade.
        CHECK(rms(r.audio, 3.1, 4.0) < 1e-6);

        // A long fade lets it go slowly, and it is still the frozen sound that fades.
        auto slow = run({{"length", 200.f}, {"fade", 1000.f}}, 0.5, 2.0);
        CHECK(rms(slow.audio, 2.4, 2.6) > rms(in, 0.2, 0.9) * 0.2);
        CHECK(rms(slow.audio, 2.4, 2.6) < rms(in, 0.2, 0.9) * 0.8);
        CHECK(rms(slow.audio, 3.1, 4.0) < 1e-6);

        // Level is in dB, and live 0 mutes what is played while frozen.
        auto low = run({{"length", 200.f}, {"fade", 20.f}, {"level", -12.f}}, 0.9, 3.0);
        CHECK(rms(low.audio, 1.5, 2.9) / rms(r.audio, 1.5, 2.9) == doctest::Approx(std::pow(10.0, -12.0 / 20.0)).epsilon(0.02));
        const auto steady = sine(440.0, 4.0, 0.5);
        auto mute = load("effects/freeze.dsp", {{"freeze", 1.f}, {"live", 0.f}, {"fade", 20.f}});
        auto none = render(*mute.processor, 1.0, &steady);
        CHECK(rms(none.audio, 0.5, 1.0) < 1e-5);

        const auto p = phrase(2.0);
        auto m = load("effects/freeze.dsp", {{"length", 150.f}});
        auto* proc = m.processor.get();
        auto ref = render(*proc, 2.0, &p, {}, 120.0, nullptr, [proc](double t) { proc->setParameter(0, t >= 0.6 ? 1.0f : 0.0f); });
        CHECK(allFinite(ref.audio));
        checkReference("freeze", ref.audio);
        checkSpeed("freeze", ref);
    }

    TEST_CASE("electric piano: in tune, brighter when played hard, fades while held and sways between the sides") {
        auto m = load("instruments/keys.dsp", {{"tremolo", 0.f}});
        CHECK(m.voices == 12);
        CHECK(m.processor->isInstrument());
        auto r = render(*m.processor, 4.0, nullptr, {{0.25, 2.5, 69, 100}});
        const auto& a = r.audio;
        CHECK(allFinite(a));
        CHECK(rms(a, 0.0, 0.24) < 1e-6);
        CHECK(pitchOf(a, 0.5, 1.0) == doctest::Approx(440.0).epsilon(0.02));
        // It fades while the key is down, and stops soon after it comes up.
        CHECK(rms(a, 1.0, 1.2) < rms(a, 0.3, 0.5) * 0.6);
        CHECK(rms(a, 1.0, 1.2) > rms(a, 0.3, 0.5) * 0.1);
        CHECK(rms(a, 3.5, 4.0) < 1e-4);
        CHECK(peak(a) < 1.0);

        // How much of the sound sits above the note itself.
        auto bright = [](const AudioData& x, double from, double to) {
            double hi = 0.0, all = 0.0, prev = 0.0;
            for (size_t i = static_cast<size_t>(from * kRate); i < static_cast<size_t>(to * kRate); ++i) {
                const double v = x.channels[0][i];
                hi += (v - prev) * (v - prev);
                all += v * v;
                prev = v;
            }
            return hi / std::max(all, 1e-12);
        };
        auto soft = render(*load("instruments/keys.dsp", {{"tremolo", 0.f}, {"bell", 0.f}}).processor, 1.0, nullptr, {{0.1, 0.9, 57, 30}});
        auto hard = render(*load("instruments/keys.dsp", {{"tremolo", 0.f}, {"bell", 0.f}}).processor, 1.0, nullptr, {{0.1, 0.9, 57, 127}});
        CHECK(rms(hard.audio, 0.15, 0.5) > rms(soft.audio, 0.15, 0.5) * 2.0);
        CHECK(bright(hard.audio, 0.1, 0.2) > bright(soft.audio, 0.1, 0.2) * 2.0);
        // The bell is there at the start of a note and gone a moment later.
        auto plain = render(*load("instruments/keys.dsp", {{"tremolo", 0.f}, {"bell", 0.f}}).processor, 1.0, nullptr, {{0.1, 0.9, 57, 100}});
        auto belled = render(*load("instruments/keys.dsp", {{"tremolo", 0.f}, {"bell", 1.f}}).processor, 1.0, nullptr, {{0.1, 0.9, 57, 100}});
        CHECK(bright(belled.audio, 0.1, 0.14) > bright(plain.audio, 0.1, 0.14) * 1.5);
        CHECK(bright(belled.audio, 0.6, 0.9) == doctest::Approx(bright(plain.audio, 0.6, 0.9)).epsilon(0.05));
        // A high note rings for less time than a low one.
        auto fade = [](int key) {
            auto x = render(*load("instruments/keys.dsp", {{"tremolo", 0.f}}).processor, 2.0, nullptr, {{0.1, 1.9, key, 100}});
            return rms(x.audio, 1.5, 1.8) / rms(x.audio, 0.2, 0.5);
        };
        CHECK(fade(84) < fade(36) * 0.5);

        // With tremolo the sides take turns, about 4.5 times a second.
        auto sway = render(*load("instruments/keys.dsp", {{"tremolo", 1.f}, {"decay", 12.f}}).processor, 2.0, nullptr, {{0.1, 1.9, 60, 100}});
        double most = 0.0, least = 1e9;
        for (double t = 0.3; t < 1.5; t += 0.01) {
            const double ratio = rms(sway.audio, t, t + 0.01, 0) / std::max(rms(sway.audio, t, t + 0.01, 1), 1e-9);
            most = std::max(most, ratio);
            least = std::min(least, ratio);
        }
        CHECK(most > 3.0);
        CHECK(least < 1.0 / 3.0);

        auto def = load("instruments/keys.dsp");
        auto d = render(*def.processor, 3.0, nullptr, {{0.25, 1.0, 45}, {1.5, 2.2, 60}, {1.5, 2.2, 64}, {1.5, 2.2, 67}});
        CHECK(peak(d.audio) < 1.0);
        checkReference("keys", d.audio);
        checkSpeed("electric piano (3 voices)", d);
    }

    TEST_CASE("guitar: a plucked string is in tune, loses its top as it rings, and answers to the pick, a hand and the key") {
        auto m = load("instruments/guitar.dsp");
        CHECK(m.voices == 12);
        CHECK(m.processor->isInstrument());
        auto pluck = [](std::map<std::string, float> params, int key = 69, double seconds = 2.0, double held = 1.8, int velocity = 100) {
            return render(*load("instruments/guitar.dsp", std::move(params)).processor, seconds, nullptr, {{0.1, 0.1 + held, key, velocity}});
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        auto plain = pluck({});
        CHECK(allFinite(plain.audio));
        CHECK(rms(plain.audio, 0.0, 0.09) < 1e-6);
        CHECK(peak(plain.audio) < 1.0);
        CHECK(rms(plain.audio, 0.15, 0.4) > 0.01);
        // In tune from the bottom to the top of a guitar and beyond.
        CHECK(pitchOf(plain.audio, 0.2, 0.5) == doctest::Approx(440.0).epsilon(0.02));
        CHECK(pitchOf(pluck({}, 40).audio, 0.2, 0.6) == doctest::Approx(82.41).epsilon(0.02));
        CHECK(pitchOf(pluck({}, 88).audio, 0.15, 0.3) == doctest::Approx(1318.5).epsilon(0.02));
        // The top goes first: the fifth partial falls away faster than the note itself.
        const auto early = part(plain.audio, 0.12, 0.32), late = part(plain.audio, 1.2, 1.4);
        CHECK(partialAt(late, 2200.0) / partialAt(late, 440.0) < partialAt(early, 2200.0) / partialAt(early, 440.0) * 0.5);
        // More damping takes the top sooner still.
        const auto gut = part(pluck({{"damping", 1.f}}).audio, 0.5, 0.7), steel = part(pluck({{"damping", 0.f}}).audio, 0.5, 0.7);
        CHECK(partialAt(gut, 2200.0) / partialAt(gut, 440.0) < partialAt(steel, 2200.0) / partialAt(steel, 440.0) * 0.5);
        // A longer decay rings longer, and a hand on the strings cuts it short.
        auto longer = pluck({{"decay", 10.f}}), shorter = pluck({{"decay", 0.5f}}), muted = pluck({{"mute", 1.f}});
        CHECK(rms(longer.audio, 1.2, 1.5) > rms(shorter.audio, 1.2, 1.5) * 10);
        CHECK(rms(muted.audio, 0.6, 0.9) < rms(plain.audio, 0.6, 0.9) * 0.1);
        // Letting go stops the note.
        auto let = pluck({{"release", 0.05f}}, 69, 2.0, 0.3);
        CHECK(rms(let.audio, 0.8, 1.1) < rms(plain.audio, 0.8, 1.1) * 0.02);
        // Picked in the middle, the string has almost none of its second partial; by the bridge it has.
        const auto middle = part(pluck({{"pick", 1.f}, {"body", 0.f}}).audio, 0.15, 0.45), bridge = part(pluck({{"pick", 0.f}, {"body", 0.f}}).audio, 0.15, 0.45);
        CHECK(partialAt(middle, 880.0) / partialAt(middle, 440.0) < partialAt(bridge, 880.0) / partialAt(bridge, 440.0) * 0.3);
        // A hard pick and a hard touch are brighter.
        const auto soft = part(pluck({{"bright", 0.f}}).audio, 0.12, 0.3), hard = part(pluck({{"bright", 1.f}}).audio, 0.12, 0.3);
        CHECK(partialAt(hard, 3080.0) / partialAt(hard, 440.0) > partialAt(soft, 3080.0) / partialAt(soft, 440.0) * 2);
        CHECK(rms(pluck({}, 69, 2.0, 1.8, 30).audio, 0.15, 0.5) < rms(plain.audio, 0.15, 0.5) * 0.6);
        // The box adds weight under a low note.
        const auto boxed = part(pluck({{"body", 1.f}}, 45).audio, 0.15, 0.6), bare = part(pluck({{"body", 0.f}}, 45).audio, 0.15, 0.6);
        CHECK(partialAt(boxed, 110.0) > partialAt(bare, 110.0) * 2);

        auto ref = render(*load("instruments/guitar.dsp").processor, 3.0, nullptr,
                          {{0.1, 1.0, 40, 100}, {0.3, 1.0, 47, 90}, {0.5, 1.0, 52, 90}, {0.7, 1.0, 56, 80}, {1.2, 2.8, 59, 100}, {1.6, 2.8, 64, 110}});
        CHECK(allFinite(ref.audio));
        checkReference("guitar", ref.audio);
        checkSpeed("guitar (6 notes)", ref);
    }

    TEST_CASE("sitar: a string that buzzes on its bridge, with strings beside it that ring in sympathy") {
        auto m = load("instruments/sitar.dsp");
        CHECK(m.voices == 8);
        CHECK(m.processor->isInstrument());
        auto pluck = [](std::map<std::string, float> params, int key = 60, double seconds = 3.0, double held = 1.5, int velocity = 100) {
            return render(*load("instruments/sitar.dsp", std::move(params)).processor, seconds, nullptr, {{0.1, 0.1 + held, key, velocity}});
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        auto plain = pluck({});
        CHECK(allFinite(plain.audio));
        CHECK(rms(plain.audio, 0.0, 0.09) < 1e-6);
        CHECK(peak(plain.audio) < 1.0);
        CHECK(rms(plain.audio, 0.15, 0.4) > 0.01);
        // In tune, with the buzz and without it.
        CHECK(pitchOf(pluck({{"strings", 0.f}}).audio, 0.3, 0.8) == doctest::Approx(261.63).epsilon(0.02));
        CHECK(pitchOf(pluck({{"strings", 0.f}, {"buzz", 0.f}}, 69).audio, 0.3, 0.8) == doctest::Approx(440.0).epsilon(0.02));
        CHECK(pitchOf(pluck({{"strings", 0.f}}, 45).audio, 0.3, 0.9) == doctest::Approx(110.0).epsilon(0.02));
        // The buzz keeps the top of the sound alive well into the note.
        auto top = [&](float buzz) {
            const auto a = part(pluck({{"buzz", buzz}, {"strings", 0.f}}).audio, 0.7, 1.1);
            return bandAt(a, 2000.0, 5000.0) / partialAt(a, 261.63);
        };
        CHECK(top(1.f) > top(0.f) * 3);
        // After the key comes up the strings beside it carry on.
        auto with = pluck({{"strings", 1.f}, {"release", 0.05f}}, 60, 3.0, 0.5), without = pluck({{"strings", 0.f}, {"release", 0.05f}}, 60, 3.0, 0.5);
        CHECK(rms(without.audio, 1.5, 2.0) < 1e-4);
        CHECK(rms(with.audio, 1.5, 2.0) > 0.002);
        // They ring for a note they share far more than for one they do not, and a longer ring lasts longer.
        auto stranger = pluck({{"strings", 1.f}, {"release", 0.05f}}, 61, 3.0, 0.5);
        CHECK(rms(with.audio, 1.5, 2.0) > rms(stranger.audio, 1.5, 2.0) * 3);
        auto brief = pluck({{"strings", 1.f}, {"release", 0.05f}, {"ring", 0.5f}}, 60, 3.0, 0.5);
        CHECK(rms(brief.audio, 1.5, 2.0) < rms(with.audio, 1.5, 2.0) * 0.1);
        // Tuned to the other note, they ring for that one.
        auto retuned = pluck({{"strings", 1.f}, {"release", 0.05f}, {"tuning", 1.f}}, 61, 3.0, 0.5);
        CHECK(rms(retuned.audio, 1.5, 2.0) > rms(stranger.audio, 1.5, 2.0) * 3);
        // A longer decay rings longer, letting go stops the string, and a soft touch is quieter.
        CHECK(rms(pluck({{"decay", 10.f}, {"strings", 0.f}}).audio, 1.2, 1.5) > rms(pluck({{"decay", 0.5f}, {"strings", 0.f}}).audio, 1.2, 1.5) * 10);
        CHECK(rms(pluck({{"strings", 0.f}}, 60, 3.0, 1.5, 30).audio, 0.15, 0.5) < rms(pluck({{"strings", 0.f}}).audio, 0.15, 0.5) * 0.6);

        auto ref = render(*load("instruments/sitar.dsp").processor, 3.0, nullptr,
                          {{0.1, 0.6, 48, 100}, {0.6, 1.0, 55, 90}, {1.0, 1.3, 60, 100}, {1.3, 1.6, 62, 90}, {1.6, 2.6, 64, 110}, {1.6, 2.6, 48, 80}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("sitar", ref.audio);
        checkSpeed("sitar (6 notes)", ref);
    }

    TEST_CASE("harpsichord: quill-plucked strings with an octave set, a lute stop, no touch unless asked, and a damper's knock") {
        auto m = load("instruments/harpsichord.dsp");
        CHECK(m.voices == 12);
        CHECK(m.processor->isInstrument());
        auto play = [](std::map<std::string, float> params, int key = 69, double held = 1.4, int velocity = 100) {
            return render(*load("instruments/harpsichord.dsp", std::move(params)).processor, 2.0, nullptr, {{0.1, 0.1 + held, key, velocity}}).audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        const auto plain = play({});
        CHECK(allFinite(plain));
        CHECK(rms(plain, 0.0, 0.09) < 1e-6);
        CHECK(peak(plain) < 1.0);
        CHECK(rms(plain, 0.15, 0.4) > 0.01);
        // The eight foot set is at the pitch of the key and the four foot set an octave above.
        const auto eight = play({{"four", 0.f}, {"knock", 0.f}}), four = play({{"eight", 0.f}, {"four", 1.f}, {"knock", 0.f}});
        CHECK(pitchOf(eight, 0.2, 0.6) == doctest::Approx(440.0).epsilon(0.02));
        CHECK(pitchOf(four, 0.2, 0.6) == doctest::Approx(880.0).epsilon(0.02));
        CHECK(pitchOf(play({{"four", 0.f}}, 40), 0.2, 0.7) == doctest::Approx(82.41).epsilon(0.02));
        // Pulling the four foot set in beside the eight adds to the sound.
        CHECK(rms(play({{"four", 1.f}, {"knock", 0.f}}), 0.15, 0.5) > rms(eight, 0.15, 0.5) * 1.1);
        // A harpsichord plays as loud however the key is pressed; with touch it answers.
        CHECK(rms(play({}, 69, 1.4, 30), 0.15, 0.5) == doctest::Approx(rms(plain, 0.15, 0.5)).epsilon(0.02));
        CHECK(rms(play({{"touch", 1.f}}, 69, 1.4, 30), 0.15, 0.5) < rms(play({{"touch", 1.f}}, 69, 1.4, 120), 0.15, 0.5) * 0.5);
        // The lute stop is shorter and duller.
        const auto felt = play({{"four", 0.f}, {"lute", 1.f}});
        CHECK(rms(felt, 0.8, 1.1) < rms(eight, 0.8, 1.1) * 0.2);
        const auto feltEarly = part(felt, 0.11, 0.25), openEarly = part(eight, 0.11, 0.25);
        CHECK(partialAt(feltEarly, 3080.0) / partialAt(feltEarly, 440.0) < partialAt(openEarly, 3080.0) / partialAt(openEarly, 440.0) * 0.5);
        // Sharper quills are brighter, and a longer decay rings longer.
        const auto dull = part(play({{"four", 0.f}, {"bright", 0.f}}), 0.11, 0.3), sharp = part(play({{"four", 0.f}, {"bright", 1.f}}), 0.11, 0.3);
        CHECK(partialAt(sharp, 3960.0) / partialAt(sharp, 440.0) > partialAt(dull, 3960.0) / partialAt(dull, 440.0) * 2);
        CHECK(rms(play({{"decay", 8.f}}), 1.1, 1.4) > rms(play({{"decay", 0.5f}}), 1.1, 1.4) * 10);
        // Letting go stops the strings, and the damper knocks as it falls: only then, and only if asked.
        const auto let = play({{"knock", 0.f}}, 69, 0.4), knocked = play({{"knock", 1.f}}, 69, 0.4);
        CHECK(rms(let, 0.8, 1.1) < rms(plain, 0.8, 1.1) * 0.02);
        CHECK(rms(knocked, 0.8, 1.1) < rms(plain, 0.8, 1.1) * 0.02);
        const auto quietKnock = play({{"knock", 0.f}, {"eight", 0.f}, {"four", 0.f}}, 69, 0.4), loudKnock = play({{"knock", 1.f}, {"eight", 0.f}, {"four", 0.f}}, 69, 0.4);
        CHECK(peak(quietKnock) < 1e-6);
        CHECK(rms(loudKnock, 0.0, 0.49) < 1e-6);
        CHECK(rms(loudKnock, 0.5, 0.52) > 0.003);
        CHECK(rms(loudKnock, 0.6, 1.0) < 1e-5);

        auto ref = render(*load("instruments/harpsichord.dsp").processor, 3.0, nullptr,
                          {{0.1, 0.5, 50, 100}, {0.3, 0.6, 62, 90}, {0.5, 0.8, 66, 90}, {0.7, 1.0, 69, 80}, {1.0, 2.6, 50, 100}, {1.0, 2.6, 57, 100}, {1.0, 2.6, 66, 100}, {1.4, 2.6, 74, 110}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("harpsichord", ref.audio);
        checkSpeed("harpsichord (8 notes)", ref);
    }

    TEST_CASE("timpani: a kettledrum that sings its note, with felt or wood, the edge or the middle of the head, and a roll") {
        auto m = load("instruments/timpani.dsp");
        CHECK(m.voices == 6);
        CHECK(m.processor->isInstrument());
        auto hit = [](std::map<std::string, float> params, int key = 45, double held = 1.8, int velocity = 100) {
            return render(*load("instruments/timpani.dsp", std::move(params)).processor, 2.0, nullptr, {{0.1, 0.1 + held, key, velocity}}).audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        const auto plain = hit({});
        CHECK(allFinite(plain));
        CHECK(rms(plain, 0.0, 0.09) < 1e-6);
        CHECK(peak(plain) < 1.0);
        CHECK(rms(plain, 0.15, 0.5) > 0.02);
        // The note is there, with the fifth above it and the one close to the octave, and nothing between them.
        const auto early = part(plain, 0.3, 0.9);
        CHECK(partialAt(early, 110.0) > 0.02);
        CHECK(partialAt(early, 165.0) > partialAt(early, 110.0) * 0.15);
        CHECK(partialAt(early, 218.9) > partialAt(early, 110.0) * 0.05);
        CHECK(partialAt(early, 137.0) < partialAt(early, 110.0) * 0.1);
        CHECK(partialAt(early, 190.0) < partialAt(early, 165.0) * 0.2);
        // Another key, another pitch.
        const auto high = part(hit({}, 52), 0.3, 0.9);
        CHECK(partialAt(high, 164.81) > partialAt(high, 110.0) * 5);
        // Wood is brighter than felt and starts at once.
        const auto felt = hit({{"mallet", 0.f}}), wood = hit({{"mallet", 1.f}});
        const auto feltEarly = part(felt, 0.12, 0.4), woodEarly = part(wood, 0.12, 0.4);
        CHECK((partialAt(woodEarly, 268.4) + partialAt(woodEarly, 317.9)) / partialAt(woodEarly, 110.0)
              > (partialAt(feltEarly, 268.4) + partialAt(feltEarly, 317.9)) / partialAt(feltEarly, 110.0) * 2);
        CHECK(rms(wood, 0.1, 0.103) > rms(felt, 0.1, 0.103) * 2);
        // In the middle of the head it thuds and is gone; near the edge it rings on.
        const auto middle = hit({{"strike", 1.f}}), rim = hit({{"strike", 0.f}});
        CHECK(rms(middle, 1.0, 1.3) < rms(rim, 1.0, 1.3) * 0.2);
        CHECK(partialAt(part(middle, 0.3, 0.9), 165.0) < partialAt(part(rim, 0.3, 0.9), 165.0) * 0.1);
        // A longer ring rings longer, a hand stops the head when the key comes up, and a soft stroke is quieter.
        CHECK(rms(hit({{"ring", 8.f}}), 1.4, 1.7) > rms(hit({{"ring", 0.5f}}), 1.4, 1.7) * 10);
        CHECK(rms(hit({{"release", 0.05f}}, 45, 0.3), 0.9, 1.2) < rms(plain, 0.9, 1.2) * 0.02);
        CHECK(rms(hit({}, 45, 1.8, 30), 0.15, 0.5) < rms(plain, 0.15, 0.5) * 0.6);
        // A roll keeps a short drum sounding for as long as the key is held, and stops with it.
        const auto once = hit({{"ring", 0.4f}}), rolled = hit({{"ring", 0.4f}, {"roll", 10.f}});
        CHECK(rms(rolled, 1.4, 1.7) > rms(once, 1.4, 1.7) * 20);
        CHECK(rms(hit({{"ring", 0.4f}, {"roll", 10.f}, {"release", 0.05f}}, 45, 0.6), 1.4, 1.7) < 1e-4);

        auto ref = render(*load("instruments/timpani.dsp").processor, 3.0, nullptr,
                          {{0.1, 0.5, 45, 100}, {0.6, 1.0, 40, 110}, {1.1, 1.3, 45, 70}, {1.3, 1.5, 45, 90}, {1.5, 2.8, 40, 120}, {1.5, 2.8, 47, 110}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("timpani", ref.audio);
        checkSpeed("timpani (6 notes)", ref);
    }

    TEST_CASE("piano: three strings a hair apart, in tune, bright when hit hard, and stopped by the damper") {
        auto m = load("instruments/piano.dsp");
        CHECK(m.voices == 16);
        CHECK(m.processor->isInstrument());
        auto play = [](std::map<std::string, float> params, int key = 69, double seconds = 2.0, double held = 1.8, int velocity = 100) {
            if (!params.count("body")) params["body"] = 0.f;
            return render(*load("instruments/piano.dsp", std::move(params)).processor, seconds, nullptr, {{0.1, 0.1 + held, key, velocity}}).audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        // One string's worth: no detune.
        const std::map<std::string, float> one{{"detune", 0.f}};
        const auto plain = play(one);
        CHECK(allFinite(plain));
        CHECK(rms(plain, 0.0, 0.09) < 1e-6);
        CHECK(peak(plain) < 1.0);
        CHECK(rms(plain, 0.15, 0.4) > 0.01);
        // In tune across the keyboard.
        CHECK(pitchOf(plain, 0.2, 0.5) == doctest::Approx(440.0).epsilon(0.01));
        CHECK(pitchOf(play(one, 33), 0.2, 0.8, 30, 500) == doctest::Approx(55.0).epsilon(0.01));
        CHECK(pitchOf(play(one, 96), 0.12, 0.25, 500, 4000) == doctest::Approx(2093.0).epsilon(0.02));
        // Struck an eighth of the way along, a string has almost none of its eighth partial.
        const auto early = part(plain, 0.12, 0.42);
        CHECK(partialAt(early, 3520.0) < 0.1 * partialAt(early, 3080.0));
        // The top goes first, and sooner with more felt.
        const auto late = part(plain, 1.3, 1.6);
        CHECK(partialAt(late, 2200.0) / partialAt(late, 440.0) < partialAt(early, 2200.0) / partialAt(early, 440.0) * 0.6);
        auto felted = one;
        felted["felt"] = 1.f;
        const auto f = part(play(felted), 0.5, 0.8), bare = part(plain, 0.5, 0.8);
        CHECK(partialAt(f, 2200.0) / partialAt(f, 440.0) < partialAt(bare, 2200.0) / partialAt(bare, 440.0) * 0.3);
        // It rings for its decay while the key is down, and the damper stops it when the key comes up.
        auto longer = one, shorter = one;
        longer["decay"] = 30.f;
        shorter["decay"] = 1.f;
        CHECK(rms(play(longer), 1.4, 1.7) > rms(play(shorter), 1.4, 1.7) * 10);
        CHECK(rms(play(one, 69, 2.0, 0.3), 1.0, 1.3) < rms(plain, 1.0, 1.3) * 0.01);
        // A hard hammer and a hard hit are brighter; a soft touch is quieter and rounder.
        auto softFelt = one, hardFelt = one;
        softFelt["hammer"] = 0.f;
        hardFelt["hammer"] = 1.f;
        const auto round = part(play(softFelt), 0.12, 0.3), bright = part(play(hardFelt), 0.12, 0.3);
        CHECK(partialAt(bright, 4840.0) / partialAt(bright, 440.0) > partialAt(round, 4840.0) / partialAt(round, 440.0) * 3);
        const auto gently = play(one, 69, 2.0, 1.8, 30);
        CHECK(rms(gently, 0.15, 0.5) < rms(plain, 0.15, 0.5) * 0.5);
        const auto g = part(gently, 0.12, 0.3);
        CHECK(partialAt(g, 4840.0) / partialAt(g, 440.0) < partialAt(early, 4840.0) / partialAt(early, 440.0) * 0.7);
        // With no detune the three strings are one and the two sides are the same. Apart, they drift in and
        // out of step: the level rises and falls, and the sides differ.
        double sides = 0.0;
        for (size_t i = 0; i < plain.numFrames(); ++i) sides = std::max(sides, double(std::abs(plain.channels[0][i] - plain.channels[1][i])));
        CHECK(sides < 1e-5);
        const auto bar = play({{"detune", 1.f}, {"decay", 30.f}, {"width", 1.f}}, 69, 3.0, 2.8);
        double apart = 0.0, lo = 1e9, hi = 0.0;
        for (size_t i = 0; i < bar.numFrames(); ++i) apart = std::max(apart, double(std::abs(bar.channels[0][i] - bar.channels[1][i])));
        CHECK(apart > 0.02);
        for (double t = 0.4; t < 2.6; t += 0.05) {
            const double v = rms(bar, t, t + 0.05, 0);
            lo = std::min(lo, v);
            hi = std::max(hi, v);
        }
        CHECK(hi > lo * 2.0);
        // Narrow, the sides come together.
        const auto narrow = play({{"detune", 1.f}, {"width", 0.f}});
        double narrowApart = 0.0;
        for (size_t i = 0; i < narrow.numFrames(); ++i) narrowApart = std::max(narrowApart, double(std::abs(narrow.channels[0][i] - narrow.channels[1][i])));
        CHECK(narrowApart < 1e-5);
        // The soundboard adds weight under a low note.
        const auto boxed = part(play({{"detune", 0.f}, {"body", 1.f}}, 45), 0.15, 0.6), bareLow = part(play(one, 45), 0.15, 0.6);
        CHECK(partialAt(boxed, 110.0) > partialAt(bareLow, 110.0) * 1.5);

        auto ref = render(*load("instruments/piano.dsp").processor, 3.0, nullptr,
                          {{0.1, 1.4, 48, 90}, {0.1, 1.4, 55, 80}, {0.5, 1.4, 64, 100}, {0.9, 1.4, 67, 90}, {1.5, 2.8, 41, 100}, {1.5, 2.8, 60, 70}, {1.5, 2.8, 65, 70}, {1.5, 2.8, 69, 110}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 1.0);
        checkReference("piano", ref.audio);
        checkSpeed("piano (8 notes)", ref);
    }

    TEST_CASE("clav: struck strings in tune, stopped dead on key up, and shaped by the pickups, the switches and the amplifier") {
        auto m = load("instruments/clav.dsp");
        CHECK(m.voices == 10);
        CHECK(m.processor->isInstrument());
        auto play = [](std::map<std::string, float> params, int key = 57, double held = 1.3, int velocity = 100) {
            if (!params.count("drive")) params["drive"] = 0.f;
            return render(*load("instruments/clav.dsp", std::move(params)).processor, 1.5, nullptr, {{0.1, 0.1 + held, key, velocity}}).audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        // The bridge pickup alone, an A at 220 Hz.
        const auto bridge = play({{"pickup", 1.f}});
        CHECK(allFinite(bridge));
        CHECK(rms(bridge, 0.0, 0.09) < 1e-6);
        CHECK(peak(bridge) < 1.0);
        CHECK(rms(bridge, 0.15, 0.4) > 0.01);
        CHECK(pitchOf(bridge, 0.2, 0.5) == doctest::Approx(220.0).epsilon(0.02));
        CHECK(pitchOf(play({{"pickup", 1.f}}, 36), 0.2, 0.7) == doctest::Approx(65.41).epsilon(0.02));
        CHECK(pitchOf(play({{"pickup", 1.f}}, 84), 0.15, 0.3) == doctest::Approx(1046.5).epsilon(0.02));
        // The neck pickup sits where the fourth partial stands still, so it hears almost none of it.
        const auto b = part(bridge, 0.15, 0.45), n = part(play({{"pickup", 0.f}}), 0.15, 0.45);
        CHECK(partialAt(n, 880.0) / partialAt(n, 220.0) < partialAt(b, 880.0) / partialAt(b, 220.0) * 0.2);
        // Pulling against each other the pickups cancel much of the note itself and keep the top: thin and nasal.
        const auto both = part(play({{"pickup", 2.f}}), 0.15, 0.45), against = part(play({{"pickup", 3.f}}), 0.15, 0.45);
        CHECK(partialAt(against, 1100.0) / partialAt(against, 220.0) > partialAt(both, 1100.0) / partialAt(both, 220.0) * 3.0);
        // The switches: Brilliant thins the bottom, Soft takes the top, Medium both.
        auto tone = [&](float t) { return part(play({{"pickup", 1.f}, {"tone", t}}), 0.15, 0.45); };
        const auto full = tone(0.f), brilliant = tone(1.f), medium = tone(2.f), soft = tone(3.f);
        CHECK(partialAt(brilliant, 220.0) < partialAt(full, 220.0) * 0.5);
        CHECK(partialAt(brilliant, 3300.0) > partialAt(full, 3300.0));
        CHECK(partialAt(soft, 3300.0) < partialAt(full, 3300.0) * 0.2);
        CHECK(partialAt(soft, 220.0) == doctest::Approx(partialAt(full, 220.0)).epsilon(0.1));
        CHECK(partialAt(medium, 3300.0) / partialAt(medium, 660.0) < partialAt(full, 3300.0) / partialAt(full, 660.0) * 0.8);
        CHECK(partialAt(medium, 220.0) / partialAt(medium, 660.0) < partialAt(full, 220.0) / partialAt(full, 660.0) * 0.9);
        // A held note rings for its decay, less under the mute, and the yarn stops it at once on key up.
        const auto held = play({});
        CHECK(rms(play({{"decay", 6.f}}), 1.0, 1.3) > rms(play({{"decay", 0.3f}}), 1.0, 1.3) * 10);
        CHECK(rms(play({{"mute", 1.f}}), 0.5, 0.8) < rms(held, 0.5, 0.8) * 0.1);
        CHECK(rms(play({}, 57, 0.3), 0.5, 0.8) < rms(held, 0.5, 0.8) * 0.01);
        CHECK(rms(play({{"release", 1.f}}, 57, 0.3), 0.5, 0.8) > rms(held, 0.5, 0.8) * 0.2);
        // A harder hit, from the setting or the playing, is brighter; a soft touch is quieter.
        const auto gentle = part(play({{"pickup", 1.f}, {"bite", 0.f}}), 0.12, 0.3), biting = part(play({{"pickup", 1.f}, {"bite", 1.f}}), 0.12, 0.3);
        CHECK(partialAt(biting, 3300.0) / partialAt(biting, 220.0) > partialAt(gentle, 3300.0) / partialAt(gentle, 220.0) * 2);
        CHECK(rms(play({}, 57, 1.3, 30), 0.15, 0.5) < rms(held, 0.15, 0.5) * 0.6);
        // The amplifier holds a fading note up: pushed, the tail is louder next to the start.
        const auto driven = play({{"drive", 1.f}});
        CHECK(allFinite(driven));
        CHECK(peak(driven) < 1.0);
        CHECK(rms(driven, 0.9, 1.2) / rms(driven, 0.12, 0.2) > rms(held, 0.9, 1.2) / rms(held, 0.12, 0.2) * 1.3);

        auto ref = render(*load("instruments/clav.dsp").processor, 3.0, nullptr,
                          {{0.1, 0.25, 45, 100}, {0.35, 0.45, 57, 90}, {0.6, 0.7, 52, 110}, {0.85, 0.95, 57, 80}, {1.1, 1.6, 55, 100}, {1.1, 1.6, 59, 100}, {1.1, 1.6, 62, 100}, {2.0, 2.8, 45, 120}});
        CHECK(allFinite(ref.audio));
        checkReference("clav", ref.audio);
        checkSpeed("clav (8 notes)", ref);
    }

    TEST_CASE("bells: each kind rings at its own pitches, high ones die first, and they warble apart on the two sides") {
        auto m = load("instruments/bells.dsp");
        CHECK(m.voices == 8);
        CHECK(m.processor->isInstrument());
        // One A at 440 Hz, cut to the stretch from `from` to `to` seconds.
        auto struck = [](std::map<std::string, float> params, double seconds = 3.0, int velocity = 100) {
            if (!params.count("shimmer")) params["shimmer"] = 0.f;
            return render(*load("instruments/bells.dsp", std::move(params)).processor, seconds, nullptr,
                          {{0.1, seconds - 0.1, 69, velocity}}).audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        const auto church = struck({});
        CHECK(allFinite(church));
        CHECK(rms(church, 0.0, 0.09) < 1e-6);
        CHECK(peak(church) < 1.0);
        // A church bell: the note, its hum an octave down, a minor third (1.2) and the octave.
        const auto early = part(church, 0.1, 0.5);
        const double note = partialAt(early, 440.0);
        CHECK(note > 0.01);
        CHECK(partialAt(early, 220.0) > note * 0.5);
        CHECK(partialAt(early, 528.0) > note * 0.3);
        CHECK(partialAt(early, 880.0) > note * 0.3);
        CHECK(partialAt(early, 1320.0) < note * 0.8);
        // Hum sets the lowest pitch alone.
        const auto noHum = part(struck({{"hum", 0.f}}), 0.1, 0.5);
        CHECK(partialAt(noHum, 220.0) < note * 0.01);
        CHECK(partialAt(noHum, 440.0) == doctest::Approx(note).epsilon(0.02));
        // A handbell is its note and the twelfth, with no minor third; a chime has the octave and near twelfth
        // of a tube; a bowl's second pitch is at 2.71.
        const auto hand = part(struck({{"bell", 2.f}}), 0.1, 0.5);
        CHECK(partialAt(hand, 1320.0) > partialAt(hand, 440.0) * 0.15);
        CHECK(partialAt(hand, 528.0) < partialAt(hand, 440.0) * 0.03);
        const auto chime = part(struck({{"bell", 1.f}}), 0.1, 0.5);
        CHECK(partialAt(chime, 880.0) > partialAt(chime, 440.0 * 0.62) * 2.0);
        CHECK(partialAt(chime, 440.0 * 2.99) > partialAt(chime, 440.0 * 0.62));
        const auto bowl = part(struck({{"bell", 3.f}}), 0.1, 0.5);
        CHECK(partialAt(bowl, 440.0 * 2.71) > partialAt(bowl, 440.0) * 0.2);
        CHECK(partialAt(bowl, 880.0) < partialAt(bowl, 440.0) * 0.01);
        // The high pitches go first, and the hum outlasts the note.
        const auto late = part(church, 2.0, 2.8);
        CHECK(partialAt(late, 440.0 * 4.17) / partialAt(late, 440.0) < partialAt(early, 440.0 * 4.17) / partialAt(early, 440.0) * 0.3);
        CHECK(partialAt(late, 220.0) / partialAt(late, 440.0) > partialAt(early, 220.0) / partialAt(early, 440.0) * 1.1);
        // Decay sets how long it rings, and a bowl rings longer than a bell.
        const auto brief = struck({{"decay", 1.f}});
        CHECK(rms(brief, 2.0, 2.8) < rms(church, 2.0, 2.8) * 0.1);
        CHECK(rms(struck({{"bell", 3.f}}), 2.0, 2.8) / rms(struck({{"bell", 3.f}}), 0.2, 0.5) > rms(struck({{"bell", 2.f}}), 2.0, 2.8) / rms(struck({{"bell", 2.f}}), 0.2, 0.5) * 2.0);
        // It rings on after the key comes up for as long as release says.
        auto let = [](float release) {
            return render(*load("instruments/bells.dsp", {{"release", release}, {"shimmer", 0.f}}).processor, 3.0, nullptr, {{0.1, 0.5, 69, 100}}).audio;
        };
        CHECK(rms(let(0.05f), 1.0, 1.5) < rms(church, 1.0, 1.5) * 0.01);
        CHECK(rms(let(20.f), 1.0, 1.5) > rms(church, 1.0, 1.5) * 0.7);
        // A hard strike, and a hard hit, wake the high pitches.
        const auto softly = part(struck({{"strike", 0.f}}), 0.1, 0.5);
        const auto hardly = part(struck({{"strike", 1.f}}), 0.1, 0.5);
        CHECK(partialAt(hardly, 1320.0) / partialAt(hardly, 440.0) > partialAt(softly, 1320.0) / partialAt(softly, 440.0) * 3.0);
        const auto gentle = part(struck({}, 3.0, 30), 0.1, 0.5);
        CHECK(partialAt(early, 1320.0) / partialAt(early, 440.0) > partialAt(gentle, 1320.0) / partialAt(gentle, 440.0) * 1.3);
        CHECK(rms(struck({}, 3.0, 30), 0.2, 0.5) < rms(church, 0.2, 0.5) * 0.6);
        // Without shimmer the two sides are the same; with it they differ and the level warbles.
        double apart = 0.0;
        for (size_t i = 0; i < church.numFrames(); ++i) apart = std::max(apart, double(std::abs(church.channels[0][i] - church.channels[1][i])));
        CHECK(apart < 1e-5);
        const auto warbling = struck({{"shimmer", 1.f}, {"bell", 2.f}, {"hum", 1.f}, {"strike", 0.f}, {"decay", 30.f}});
        double differs = 0.0;
        for (size_t i = 0; i < warbling.numFrames(); ++i) differs = std::max(differs, double(std::abs(warbling.channels[0][i] - warbling.channels[1][i])));
        CHECK(differs > 0.01);
        double lo = 1e9, hi = 0.0;
        for (double t = 0.5; t < 2.5; t += 0.05) {
            const double v = rms(warbling, t, t + 0.05, 0);
            lo = std::min(lo, v);
            hi = std::max(hi, v);
        }
        CHECK(hi > lo * 1.5);

        auto def = load("instruments/bells.dsp");
        auto d = render(*def.processor, 3.0, nullptr, {{0.25, 1.0, 45}, {1.5, 2.2, 60}, {1.5, 2.2, 64}, {1.5, 2.2, 67}});
        CHECK(peak(d.audio) < 1.0);
        checkReference("bells", d.audio);
        checkSpeed("bells (3 voices)", d);
    }

    TEST_CASE("steel pan: a note with its octave and twelfth, brighter and bent when hit hard, that can be rolled") {
        auto m = load("instruments/steelpan.dsp");
        CHECK(m.voices == 10);
        CHECK(m.processor->isInstrument());
        auto strike = [](std::map<std::string, float> params, int velocity = 100, int key = 69) {
            auto r = render(*load("instruments/steelpan.dsp", std::move(params)).processor, 2.0, nullptr, {{0.1, 1.9, key, velocity}});
            CHECK(allFinite(r.audio));
            CHECK(peak(r.audio) < 1.0);
            return r.audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        const auto a = strike({});
        CHECK(rms(a, 0.0, 0.09) < 1e-6);
        CHECK(rms(a, 0.1, 0.3) > 0.02);
        CHECK(pitchOf(a, 0.3, 0.8) == doctest::Approx(440.0).epsilon(0.01));
        CHECK(pitchOf(strike({}, 100, 57), 0.3, 0.8) == doctest::Approx(220.0).epsilon(0.01));
        // It rings at the note, an octave above and a twelfth above, and not in between.
        const auto early = part(a, 0.1, 0.2);
        CHECK(partialAt(early, 880.0) > partialAt(early, 440.0) * 0.1);
        CHECK(partialAt(early, 1320.0) > partialAt(early, 440.0) * 0.05);
        CHECK(partialAt(early, 660.0) < partialAt(early, 440.0) * 0.02);
        // It dies away, the upper pitches first, and `ring` says how fast.
        CHECK(rms(a, 1.5, 1.8) < rms(a, 0.1, 0.3) * 0.2);
        const auto late = part(a, 0.8, 1.2);
        CHECK(partialAt(late, 880.0) / partialAt(late, 440.0) < partialAt(early, 880.0) / partialAt(early, 440.0) * 0.6);
        CHECK(rms(strike({{"ring", 4.f}}), 1.5, 1.8) > rms(a, 1.5, 1.8) * 3.0);
        // A harder stick has more of the upper pitches; a bass pan less, and it rings longer.
        const auto hardStick = part(strike({{"stick", 1.f}}), 0.1, 0.2), softStick = part(strike({{"stick", 0.f}}), 0.1, 0.2);
        CHECK(partialAt(hardStick, 880.0) > partialAt(softStick, 880.0) * 2.0);
        const auto bassPan = strike({{"pan", 1.f}});
        const auto bassEarly = part(bassPan, 0.1, 0.2);
        CHECK(partialAt(bassEarly, 1320.0) / partialAt(bassEarly, 440.0) < partialAt(early, 1320.0) / partialAt(early, 440.0) * 0.7);
        CHECK(rms(bassPan, 1.5, 1.8) > rms(a, 1.5, 1.8) * 1.5);
        // Bite: a hard hit is bent, which puts pitches where a soft hit has none (four times the note).
        const auto bitten = part(strike({{"bite", 1.f}, {"stick", 0.f}}, 127), 0.1, 0.25), plain = part(strike({{"bite", 0.f}, {"stick", 0.f}}, 127), 0.1, 0.25);
        CHECK(partialAt(bitten, 1760.0) > partialAt(plain, 1760.0) * 3.0 + 1e-5);
        // A soft hit is quieter than a hard one.
        CHECK(rms(strike({}, 30), 0.1, 0.3) < rms(a, 0.1, 0.3) * 0.7);
        // The key comes up and the note stops.
        auto cut = render(*load("instruments/steelpan.dsp", {{"release", 0.02f}}).processor, 1.0, nullptr, {{0.1, 0.3, 69, 100}}).audio;
        CHECK(rms(cut, 0.5, 1.0) < 1e-4);
        // Roll: while the key is held the note is hit again so many times a second.
        auto hits = [](const AudioData& x) {
            int n = 0;
            for (double t = 0.5; t < 1.5; t += 0.005) n += rms(x, t, t + 0.005) > rms(x, t - 0.005, t) * 1.3;
            return n;
        };
        CHECK(hits(a) == 0);
        const int rolled = hits(strike({{"roll", 8.f}, {"ring", 0.3f}}));
        CHECK(rolled >= 7);
        CHECK(rolled <= 9);

        auto ref = render(*load("instruments/steelpan.dsp").processor, 3.0, nullptr, {{0.1, 1.0, 60, 100}, {0.5, 1.4, 67, 80}, {1.0, 2.2, 72, 120}, {1.6, 2.6, 64, 60}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("steelpan", ref.audio);
        checkSpeed("steelpan", ref);
    }

    TEST_CASE("mallets: each bar rings at its own pitches, high ones die first, metal outlasts wood and a hard mallet is brighter") {
        auto m = load("instruments/mallet.dsp");
        CHECK(m.voices == 12);
        CHECK(m.processor->isInstrument());
        // One A at 440 Hz, cut to the stretch from `from` to `to` seconds.
        auto strike = [](std::map<std::string, float> params, double seconds = 2.0, int velocity = 100) {
            return render(*load("instruments/mallet.dsp", std::move(params)).processor, seconds, nullptr,
                          {{0.1, seconds - 0.1, 69, velocity}});
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        auto marimba = strike({});
        CHECK(allFinite(marimba.audio));
        CHECK(rms(marimba.audio, 0.0, 0.09) < 1e-6);
        CHECK(peak(marimba.audio) < 1.0);
        CHECK(pitchOf(marimba.audio, 0.15, 0.4) == doctest::Approx(440.0).epsilon(0.02));
        // A marimba bar's second pitch is two octaves up; a glockenspiel's is not.
        const auto early = part(marimba.audio, 0.1, 0.2);
        CHECK(partialAt(early, 1760.0) > partialAt(early, 440.0) * 0.05);
        CHECK(partialAt(early, 1760.0) > partialAt(early, 1212.6) * 5.0);
        auto glock = strike({{"bar", 2.f}});
        const auto glockEarly = part(glock.audio, 0.1, 0.2);
        CHECK(partialAt(glockEarly, 1212.6) > partialAt(glockEarly, 440.0) * 0.1);
        CHECK(partialAt(glockEarly, 1212.6) > partialAt(glockEarly, 1760.0) * 5.0);
        // The high pitch is gone while the note itself still rings.
        const auto late = part(marimba.audio, 0.5, 0.6);
        CHECK(partialAt(late, 1760.0) / partialAt(late, 440.0) < partialAt(early, 1760.0) / partialAt(early, 440.0) * 0.3);
        // Wood is nearly silent after a second and a half; metal is not.
        auto vibes = strike({{"bar", 1.f}});
        CHECK(rms(marimba.audio, 1.5, 1.8) < rms(marimba.audio, 0.15, 0.3) * 0.05);
        CHECK(rms(vibes.audio, 1.5, 1.8) > rms(vibes.audio, 0.15, 0.3) * 0.1);
        // Letting go stops the note.
        auto let = render(*load("instruments/mallet.dsp", {{"bar", 1.f}, {"release", 0.05f}}).processor, 2.0, nullptr, {{0.1, 0.5, 69, 100}});
        CHECK(rms(let.audio, 1.0, 1.3) < rms(vibes.audio, 1.0, 1.3) * 0.01);
        // A hard mallet wakes the high pitches.
        const auto soft = part(strike({{"hardness", 0.f}}).audio, 0.1, 0.2);
        const auto hard = part(strike({{"hardness", 1.f}}).audio, 0.1, 0.2);
        CHECK(partialAt(hard, 1760.0) / partialAt(hard, 440.0) > partialAt(soft, 1760.0) / partialAt(soft, 440.0) * 3.0);
        // The motor pulses the level about five times a second.
        auto motor = strike({{"bar", 1.f}, {"tremolo", 1.f}, {"decay", 8.f}});
        int dips = 0;
        bool low = false;
        for (double t = 0.3; t < 1.3; t += 0.01) {
            const double now = rms(motor.audio, t, t + 0.01, 0), still = rms(vibes.audio, t, t + 0.01, 0);
            const bool under = now < still * 0.35;
            if (under && !low) ++dips;
            low = under;
        }
        CHECK(dips >= 4);
        CHECK(dips <= 6);

        auto def = load("instruments/mallet.dsp");
        auto d = render(*def.processor, 3.0, nullptr, {{0.25, 1.0, 45}, {1.5, 2.2, 60}, {1.5, 2.2, 64}, {1.5, 2.2, 67}});
        CHECK(peak(d.audio) < 1.0);
        checkReference("mallet", d.audio);
        checkSpeed("mallets (3 voices)", d);
    }

    TEST_CASE("fm: depth adds overtones where the ratio puts them, a note starts bright and settles, and a harder hit is brighter") {
        auto m = load("instruments/fm.dsp");
        CHECK(m.voices == 8);
        CHECK(m.processor->isInstrument());
        // One held A at 440 Hz with a steady level, cut to a stretch of it.
        auto hold = [](std::map<std::string, float> p, int velocity = 100) {
            p["sustain"] = 1.f;
            return render(*load("instruments/fm.dsp", std::move(p)).processor, 2.0, nullptr, {{0.1, 1.9, 69, velocity}}).audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        // No depth: one pure tone.
        const auto pure = hold({{"depth", 0.f}});
        CHECK(allFinite(pure));
        CHECK(rms(pure, 0.0, 0.09) < 1e-6);
        CHECK(pitchOf(pure, 0.5, 1.0) == doctest::Approx(440.0).epsilon(0.01));
        const auto pureHeld = part(pure, 1.0, 1.8);
        CHECK(partialAt(pureHeld, 440.0) > 0.05);
        CHECK(partialAt(pureHeld, 1320.0) < partialAt(pureHeld, 440.0) * 0.01);
        // With depth, overtones appear the ratio apart: at 2 they are the note's own (still in tune) ...
        const auto two = hold({{"depth", 2.f}, {"settle", 1.f}});
        const auto twoHeld = part(two, 1.0, 1.8);
        CHECK(partialAt(twoHeld, 1320.0) > partialAt(twoHeld, 440.0) * 0.2);
        CHECK(pitchOf(two, 0.5, 1.0) == doctest::Approx(440.0).epsilon(0.01));
        CHECK(partialAt(twoHeld, 1980.0) < partialAt(twoHeld, 1320.0) * 0.05);
        // ... and at 3.5 they fall between them, which is what makes a bell.
        const auto bell = part(hold({{"depth", 2.f}, {"settle", 1.f}, {"ratio", 3.5f}}), 1.0, 1.8);
        CHECK(partialAt(bell, 1980.0) > partialAt(bell, 440.0) * 0.2);
        CHECK(partialAt(bell, 1320.0) < partialAt(bell, 1980.0) * 0.05);
        // A note starts bright and settles within the bite.
        const auto bitten = hold({{"depth", 4.f}, {"settle", 0.f}, {"bite", 0.3f}});
        const auto start = part(bitten, 0.1, 0.2), later = part(bitten, 1.0, 1.8);
        CHECK(partialAt(start, 1320.0) / partialAt(start, 440.0) > 0.2);
        CHECK(partialAt(later, 1320.0) / partialAt(later, 440.0) < 0.02);
        // A harder hit pushes harder, by as much as touch says.
        auto overtone = [&](float touch, int velocity) {
            const auto x = part(hold({{"depth", 3.f}, {"settle", 1.f}, {"touch", touch}}, velocity), 1.0, 1.8);
            return partialAt(x, 1320.0) / partialAt(x, 440.0);
        };
        CHECK(overtone(1.f, 127) > overtone(1.f, 40) * 2.0);
        CHECK(overtone(0.f, 127) == doctest::Approx(overtone(0.f, 40)).epsilon(0.05));
        // Feedback roughens the pushing sine: more overtones at the same depth.
        const auto buzz = part(hold({{"depth", 1.f}, {"settle", 1.f}, {"feedback", 1.f}}), 1.0, 1.8);
        const auto calm = part(hold({{"depth", 1.f}, {"settle", 1.f}}), 1.0, 1.8);
        CHECK(partialAt(buzz, 3080.0) > partialAt(calm, 3080.0) * 3.0);
        // Letting go ends the note.
        auto let = render(*load("instruments/fm.dsp", {{"release", 0.05f}}).processor, 2.0, nullptr, {{0.1, 0.5, 69, 100}});
        CHECK(rms(let.audio, 1.0, 2.0) < 1e-4);

        auto d = render(*m.processor, 3.0, nullptr, {{0.25, 1.0, 45}, {1.5, 2.2, 60}, {1.5, 2.2, 64}, {1.5, 2.2, 67}});
        CHECK(peak(d.audio) < 1.0);
        checkReference("fm", d.audio);
        checkSpeed("fm (3 voices)", d);
    }

    TEST_CASE("synth pluck: a bright start that snaps shut into a dark fading tail, harder when played hard") {
        auto m = load("instruments/synthpluck.dsp");
        CHECK(m.voices == 10);
        CHECK(m.processor->isInstrument());
        auto note = [](std::map<std::string, float> p, int velocity = 100, int key = 57) {
            auto r = render(*load("instruments/synthpluck.dsp", std::move(p)).processor, 2.0, nullptr, {{0.1, 1.8, key, velocity}});
            CHECK(allFinite(r.audio));
            CHECK(peak(r.audio) < 1.0);
            return r.audio;
        };
        // How much of the sound is change from sample to sample: more when there is more up high.
        auto rough = [](const AudioData& x, double from, double to) {
            double hi = 0.0, all = 0.0;
            for (size_t i = static_cast<size_t>(from * kRate); i < static_cast<size_t>(to * kRate); ++i) {
                const double d = double(x.channels[0][i]) - x.channels[0][i - 1];
                hi += d * d;
                all += double(x.channels[0][i]) * x.channels[0][i];
            }
            return hi / std::max(all, 1e-12);
        };
        const auto a = note({});
        CHECK(rms(a, 0.0, 0.09) < 1e-6);
        CHECK(rms(a, 0.1, 0.2) > 0.03);
        CHECK(pitchOf(note({{"fat", 0.f}, {"sub", 0.f}}), 0.5, 0.9) == doctest::Approx(220.0).epsilon(0.01));
        // Bright at the start, dark soon after, and fading while the key is held.
        CHECK(rough(a, 0.1, 0.13) > rough(a, 0.6, 0.9) * 4.0);
        CHECK(rms(a, 1.4, 1.7) < rms(a, 0.1, 0.2) * 0.3);
        CHECK(rms(note({{"length", 6.f}}), 1.4, 1.7) > rms(a, 1.4, 1.7) * 2.0);
        // No pluck: no bright start. A slower snap stays bright for longer.
        const auto flat = note({{"pluck", 0.f}});
        CHECK(rough(flat, 0.1, 0.13) < rough(a, 0.1, 0.13) * 0.3);
        CHECK(rough(note({{"snap", 1.f}}), 0.15, 0.2) > rough(a, 0.15, 0.2) * 2.0);
        // The cutoff is where it rests.
        CHECK(rough(note({{"cutoff", 3000.f}}), 0.8, 1.2) > rough(a, 0.8, 1.2) * 3.0);
        // A hard note opens further than a soft one, and is louder.
        const auto soft = note({}, 30);
        CHECK(rough(soft, 0.1, 0.13) < rough(a, 0.1, 0.13) * 0.8);
        CHECK(rms(soft, 0.1, 0.2) < rms(a, 0.1, 0.2) * 0.8);
        // A square has no even overtones; a saw has them all.
        const std::map<std::string, float> bare{{"fat", 0.f}, {"sub", 0.f}, {"cutoff", 8000.f}, {"pluck", 0.f}, {"length", 8.f}};
        auto with = [&](std::map<std::string, float> more) {
            auto p = bare;
            for (const auto& [k, v] : more) p[k] = v;
            return note(p);
        };
        const auto sawn = with({}), square = with({{"shape", 1.f}});
        CHECK(partialAt(sawn, 440.0) > partialAt(sawn, 220.0) * 0.3);
        CHECK(partialAt(square, 440.0) < partialAt(square, 220.0) * 0.02);
        CHECK(partialAt(square, 660.0) > partialAt(square, 220.0) * 0.2);
        // Sub adds the octave below; fat puts the two waves apart, in tune and between the sides.
        CHECK(partialAt(with({{"sub", 1.f}}), 110.0) > partialAt(sawn, 110.0) * 20.0 + 0.001);
        auto apart = [](const AudioData& x) {
            double d = 0.0;
            for (size_t i = static_cast<size_t>(0.5 * kRate); i < x.numFrames(); ++i) d = std::max(d, std::abs(double(x.channels[0][i]) - x.channels[1][i]));
            return d;
        };
        CHECK(apart(sawn) < 1e-6);
        CHECK(apart(with({{"fat", 20.f}})) > 0.01);
        // The key comes up and the note stops.
        auto cut = render(*load("instruments/synthpluck.dsp", {{"release", 0.02f}, {"length", 8.f}}).processor, 1.0, nullptr, {{0.1, 0.3, 57, 100}}).audio;
        CHECK(rms(cut, 0.5, 1.0) < 1e-4);

        auto ref = render(*load("instruments/synthpluck.dsp").processor, 3.0, nullptr, {{0.1, 0.3, 57, 100}, {0.35, 0.55, 60, 80}, {0.6, 0.8, 64, 110}, {0.85, 1.05, 69, 90}, {1.1, 2.4, 45, 120}, {1.1, 2.4, 64, 70}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("synthpluck", ref.audio);
        checkSpeed("synthpluck", ref);
    }

    TEST_CASE("supersaw: seven waves beat against each other, spread between the sides, and the filter closes and sweeps") {
        auto m = load("instruments/super.dsp");
        CHECK(m.voices == 8);
        CHECK(m.processor->isInstrument());
        // One held A at 440 Hz with a steady level.
        auto hold = [](std::map<std::string, float> p, int velocity = 100) {
            p["sustain"] = 1.f;
            return render(*load("instruments/super.dsp", std::move(p)).processor, 3.0, nullptr, {{0.1, 2.9, 69, velocity}}).audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        // No outer waves: one sawtooth, in tune, the same on both sides, with every overtone.
        const auto one = hold({{"blend", 0.f}, {"cutoff", 18000.f}});
        CHECK(allFinite(one));
        CHECK(rms(one, 0.0, 0.09) < 1e-6);
        CHECK(pitchOf(one, 0.5, 1.0) == doctest::Approx(440.0).epsilon(0.01));
        const auto oneHeld = part(one, 1.0, 2.8);
        CHECK(partialAt(oneHeld, 880.0) == doctest::Approx(partialAt(oneHeld, 440.0) / 2).epsilon(0.1));
        CHECK(partialAt(oneHeld, 1320.0) == doctest::Approx(partialAt(oneHeld, 440.0) / 3).epsilon(0.1));
        CHECK(rms(one, 1.0, 2.8, 0) == doctest::Approx(rms(one, 1.0, 2.8, 1)).epsilon(0.001));
        // The rounded jump keeps what would fold back out of the way: nothing much between the overtones.
        CHECK(partialAt(oneHeld, 660.0) < partialAt(oneHeld, 440.0) * 0.01);
        // How much the level moves from one 50 ms stretch to the next.
        auto moves = [](const AudioData& a) {
            double lo = 1e9, hi = 0.0;
            for (double t = 1.0; t < 2.75; t += 0.05) {
                const double r = rms(a, t, t + 0.05);
                lo = std::min(lo, r);
                hi = std::max(hi, r);
            }
            return hi / std::max(lo, 1e-12);
        };
        // With all seven a little apart the sound beats; with none apart it holds still.
        const auto wide = hold({{"detune", 25.f}, {"blend", 1.f}});
        const auto still = hold({{"detune", 0.f}, {"blend", 1.f}});
        MESSAGE("level moves by a factor of " << moves(wide) << " detuned, " << moves(still) << " not");
        CHECK(moves(wide) > 1.15);
        CHECK(moves(still) < 1.02);
        CHECK(pitchOf(wide, 0.5, 1.5) == doctest::Approx(440.0).epsilon(0.02));
        // Spread puts different waves on each side; without it both sides are the same.
        auto apart = [](const AudioData& a) {
            double d = 0.0;
            for (size_t i = static_cast<size_t>(kRate); i < static_cast<size_t>(2 * kRate); ++i) d = std::max(d, double(std::abs(a.channels[0][i] - a.channels[1][i])));
            return d;
        };
        CHECK(apart(hold({{"spread", 1.f}})) > 0.02);
        CHECK(apart(hold({{"spread", 0.f}})) < 1e-5);
        // The filter takes the overtones away, and resonance lifts the one at the cutoff.
        const auto shut = part(hold({{"blend", 0.f}, {"cutoff", 440.f}, {"resonance", 0.f}}), 1.0, 2.8);
        CHECK(partialAt(shut, 2200.0) / partialAt(shut, 440.0) < partialAt(oneHeld, 2200.0) / partialAt(oneHeld, 440.0) * 0.1);
        const auto ring = part(hold({{"blend", 0.f}, {"cutoff", 1320.f}, {"resonance", 1.f}}), 1.0, 2.8);
        CHECK(partialAt(ring, 1320.0) > partialAt(ring, 440.0));
        // A sweep opens the filter at the start of the note and lets it fall back.
        const auto swept = hold({{"blend", 0.f}, {"cutoff", 300.f}, {"sweep", 5.f}, {"snap", 1.f}});
        const auto first = part(swept, 0.1, 0.2), later = part(swept, 2.0, 2.8);
        CHECK(partialAt(first, 2200.0) / partialAt(first, 440.0) > 10 * partialAt(later, 2200.0) / partialAt(later, 440.0));
        // Letting go ends the note.
        auto let = render(*load("instruments/super.dsp", {{"release", 0.05f}}).processor, 2.0, nullptr, {{0.1, 0.5, 69, 100}});
        CHECK(rms(let.audio, 1.0, 2.0) < 1e-4);

        auto d = render(*m.processor, 3.0, nullptr, {{0.25, 1.0, 45}, {1.5, 2.2, 60}, {1.5, 2.2, 64}, {1.5, 2.2, 67}});
        CHECK(peak(d.audio) < 1.0);
        checkReference("super", d.audio);
        checkSpeed("supersaw (3 voices)", d);
    }

    TEST_CASE("waves: the wave goes from a sine to a pulse along the shape, and moves with each note and with the wobble") {
        auto m = load("instruments/waves.dsp");
        CHECK(m.voices == 8);
        CHECK(m.processor->isInstrument());
        // One held A at 440 Hz with a steady level and, unless asked for, a wave that stays put.
        auto hold = [](std::map<std::string, float> p) {
            p["sustain"] = 1.f;
            if (!p.count("motion")) p["motion"] = 0.f;
            if (!p.count("wobble")) p["wobble"] = 0.f;
            return render(*load("instruments/waves.dsp", std::move(p)).processor, 3.0, nullptr, {{0.1, 2.9, 69, 100}}).audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        // The second and third overtones beside the note itself.
        auto overtones = [&](const AudioData& a, double from = 1.0, double to = 2.8) {
            const auto x = part(a, from, to);
            const double f = partialAt(x, 440.0);
            return std::pair<double, double>{partialAt(x, 880.0) / f, partialAt(x, 1320.0) / f};
        };
        // 0: a sine, nothing above the note.
        const auto sineWave = hold({{"shape", 0.f}});
        CHECK(allFinite(sineWave));
        CHECK(rms(sineWave, 0.0, 0.09) < 1e-6);
        CHECK(pitchOf(sineWave, 0.5, 1.0) == doctest::Approx(440.0).epsilon(0.01));
        CHECK(overtones(sineWave).first < 0.01);
        CHECK(overtones(sineWave).second < 0.01);
        // 0.25: a triangle, odd overtones only and weak (a ninth for the third).
        const auto tri = overtones(hold({{"shape", 0.25f}}));
        CHECK(tri.first < 0.02);
        CHECK(tri.second == doctest::Approx(1.0 / 9).epsilon(0.15));
        // 0.5: a sawtooth, every overtone (a half, a third).
        const auto sawWave = overtones(hold({{"shape", 0.5f}}));
        CHECK(sawWave.first == doctest::Approx(0.5).epsilon(0.1));
        CHECK(sawWave.second == doctest::Approx(1.0 / 3).epsilon(0.1));
        // 0.75: a square, odd overtones only and strong (a third).
        const auto sq = overtones(hold({{"shape", 0.75f}}));
        CHECK(sq.first < 0.02);
        CHECK(sq.second == doctest::Approx(1.0 / 3).epsilon(0.1));
        // 1: a thin pulse, where the overtones are nearly as loud as the note.
        const auto thin = overtones(hold({{"shape", 1.f}}));
        CHECK(thin.first > 0.8);
        CHECK(thin.second > 0.6);
        // In between, a mix of its neighbours: halfway from sine to triangle the third overtone is half the triangle's.
        CHECK(overtones(hold({{"shape", 0.125f}})).second == doctest::Approx(tri.second * 0.6 / 1.1).epsilon(0.2));
        // All of them come out about as loud.
        for (float s : {0.25f, 0.5f, 0.75f, 1.f}) {
            const double ratio = rms(hold({{"shape", s}}), 1.0, 2.8) / rms(sineWave, 1.0, 2.8);
            CHECK(ratio > 0.6);
            CHECK(ratio < 1.6);
        }
        // Motion: the note starts further along the line and settles back to the shape.
        // (From the triangle a quarter of the line up is the sawtooth, with its octave.)
        const auto moved = hold({{"shape", 0.25f}, {"motion", 0.3f}, {"settle", 2.f}});
        CHECK(overtones(moved, 0.1, 0.16).first > 0.2);
        CHECK(overtones(moved, 2.4, 2.8).first < 0.02);
        // Wobble sways the wave: the overtones come and go.
        const auto swaying = hold({{"shape", 0.25f}, {"wobble", 1.f}, {"rate", 1.f}});
        double lo = 1e9, hi = 0.0;
        for (double t = 1.0; t < 2.0; t += 0.1) {
            const double v = overtones(swaying, t, t + 0.1).first;
            lo = std::min(lo, v);
            hi = std::max(hi, v);
        }
        CHECK(hi > 0.3);
        CHECK(lo < 0.05);
        // Sub adds the octave below.
        const auto low = part(hold({{"shape", 0.f}, {"sub", 1.f}}), 1.0, 2.8);
        CHECK(partialAt(low, 220.0) == doctest::Approx(partialAt(low, 440.0)).epsilon(0.05));
        // Letting go ends the note.
        auto let = render(*load("instruments/waves.dsp", {{"release", 0.05f}}).processor, 2.0, nullptr, {{0.1, 0.5, 69, 100}});
        CHECK(rms(let.audio, 1.0, 2.0) < 1e-4);

        auto d = render(*m.processor, 3.0, nullptr, {{0.25, 1.0, 45}, {1.5, 2.2, 60}, {1.5, 2.2, 64}, {1.5, 2.2, 67}});
        CHECK(peak(d.audio) < 1.0);
        checkReference("waves", d.audio);
        checkSpeed("waves (3 voices)", d);
    }

    TEST_CASE("choir: each vowel puts its strength where a mouth would, size moves it, singers beat and notes swell and linger") {
        auto m = load("instruments/choir.dsp");
        CHECK(m.voices == 8);
        CHECK(m.processor->isInstrument());
        // One held A at 220 Hz, one steady singer unless asked otherwise.
        auto hold = [](std::map<std::string, float> p) {
            for (const char* off : {"drift", "vibrato", "singers", "breath"})
                if (!p.count(off)) p[off] = 0.f;
            if (!p.count("attack")) p["attack"] = 0.01f;
            return render(*load("instruments/choir.dsp", std::move(p)).processor, 3.0, nullptr, {{0.1, 2.9, 57, 100}}).audio;
        };
        const auto ah = hold({{"vowel", 0.f}}), ee = hold({{"vowel", 0.5f}}), oo = hold({{"vowel", 1.f}});
        CHECK(allFinite(ah));
        CHECK(rms(ah, 0.0, 0.09) < 1e-6);
        CHECK(pitchOf(ah, 1.0, 1.5) == doctest::Approx(220.0).epsilon(0.01));
        // How strong one overtone is beside the note itself.
        auto over = [](const AudioData& a, double hz) { return partialAt(a, hz) / partialAt(a, 220.0); };
        // "Ah" is strong around 700 and 1150 Hz; "ee" and "oo" are low there.
        CHECK(over(ah, 660.0) > over(ee, 660.0) * 3);
        CHECK(over(ah, 1100.0) > over(ee, 1100.0) * 3);
        CHECK(over(ah, 1100.0) > over(oo, 1100.0) * 1.5);
        // "Ee" has its second resonance high up, near 2250 Hz, where "ah" and "oo" have little.
        CHECK(over(ee, 2200.0) > over(ah, 2200.0) * 2);
        CHECK(over(ee, 2200.0) > over(oo, 2200.0) * 2);
        // "Oo" keeps nearly everything in the note and the overtone above it.
        CHECK(over(oo, 1760.0) < over(ah, 1760.0));
        // Smaller singers: the same vowel with its strength higher up.
        const auto small = hold({{"vowel", 0.f}, {"size", 1.f}});
        CHECK(over(small, 880.0) / over(small, 660.0) > over(ah, 880.0) / over(ah, 660.0) * 1.3);
        // One singer holds a steady level; three apart in tune beat against each other.
        auto sway = [](const AudioData& a) {
            double lo = 1e9, hi = 0.0;
            for (double t = 1.0; t < 2.8; t += 0.05) {
                const double v = rms(a, t, t + 0.05);
                lo = std::min(lo, v);
                hi = std::max(hi, v);
            }
            return hi / lo;
        };
        CHECK(sway(ah) < 1.15);
        CHECK(sway(hold({{"singers", 1.f}})) > 1.3);
        // Breath adds air that is not part of the note.
        const auto airy = hold({{"breath", 1.f}});
        CHECK(partialAt(airy, 1210.0) > partialAt(ah, 1210.0) * 3 + 1e-5);
        // A slow attack swells in; a long release lingers after the key is let go.
        const auto slow = render(*load("instruments/choir.dsp", {{"attack", 1.f}, {"release", 2.f}}).processor, 4.0, nullptr, {{0.1, 2.0, 57, 100}}).audio;
        CHECK(rms(slow, 0.15, 0.3) < rms(slow, 1.5, 2.0) * 0.4);
        CHECK(rms(slow, 2.3, 2.6) > rms(slow, 1.5, 2.0) * 0.2);
        const auto quick = render(*load("instruments/choir.dsp", {{"release", 0.05f}}).processor, 2.0, nullptr, {{0.1, 0.5, 57, 100}}).audio;
        CHECK(rms(quick, 1.2, 2.0) < 1e-4);
        // A full chord played hard stays under full scale.
        auto loud = render(*load("instruments/choir.dsp").processor, 3.0, nullptr,
                           {{0.1, 2.5, 45, 127}, {0.1, 2.5, 52, 127}, {0.1, 2.5, 57, 127}, {0.1, 2.5, 60, 127}, {0.1, 2.5, 64, 127}, {0.1, 2.5, 69, 127}});
        CHECK(peak(loud.audio) < 1.0);

        auto d = render(*m.processor, 3.0, nullptr, {{0.25, 1.0, 45}, {1.5, 2.2, 60}, {1.5, 2.2, 64}, {1.5, 2.2, 67}});
        CHECK(peak(d.audio) < 1.0);
        checkReference("choir", d.audio);
        checkSpeed("choir (3 voices)", d);
    }

    TEST_CASE("organ: each drawbar is its own pure tone, notes hold steady, and the speaker moves the sound") {
        // The level of one pure tone in a stretch of the left side.
        auto partial = [](const AudioData& a, double hz, double from, double to) {
            double re = 0.0, im = 0.0;
            const auto first = static_cast<size_t>(from * kRate), last = static_cast<size_t>(to * kRate);
            for (size_t i = first; i < last; ++i) {
                const double w = 2 * std::numbers::pi * hz * double(i) / kRate;
                re += a.channels[0][i] * std::cos(w);
                im += a.channels[0][i] * std::sin(w);
            }
            return 2.0 * std::sqrt(re * re + im * im) / double(last - first);
        };
        const std::map<std::string, float> bare = {{"drawbar 16", 0.f}, {"drawbar 5 1-3", 0.f}, {"drawbar 8", 0.f}, {"click", 0.f}, {"drive", 0.f}};
        auto with = [&](std::map<std::string, float> more) {
            auto all = bare;
            for (const auto& [k, v] : more) all[k] = v;
            return all;
        };
        auto m = load("instruments/organ.dsp", with({{"drawbar 8", 8.f}}));
        CHECK(m.voices == 16);
        CHECK(m.processor->isInstrument());
        auto r = render(*m.processor, 3.0, nullptr, {{0.25, 2.0, 69, 100}});
        const auto& a = r.audio;
        CHECK(allFinite(a));
        CHECK(rms(a, 0.0, 0.24) < 1e-6);
        CHECK(pitchOf(a, 0.5, 1.0) == doctest::Approx(440.0).epsilon(0.02));
        // An organ note does not fade while held, and stops at once.
        CHECK(rms(a, 1.6, 1.9) == doctest::Approx(rms(a, 0.4, 0.7)).epsilon(0.01));
        CHECK(rms(a, 2.2, 3.0) < 1e-4);
        // Only the note itself sounds with the 8 alone.
        CHECK(partial(a, 880.0, 0.5, 1.5) < partial(a, 440.0, 0.5, 1.5) * 0.01);

        // Each drawbar adds its own tone and no other: the 2 2-3 is the third harmonic.
        auto two = render(*load("instruments/organ.dsp", with({{"drawbar 8", 8.f}, {"drawbar 2 2-3", 8.f}, {"drawbar 16", 4.f}})).processor, 2.0, nullptr, {{0.25, 1.8, 69, 100}});
        const double base = partial(two.audio, 440.0, 0.5, 1.5);
        CHECK(partial(two.audio, 1320.0, 0.5, 1.5) == doctest::Approx(base).epsilon(0.03));
        CHECK(partial(two.audio, 220.0, 0.5, 1.5) == doctest::Approx(base * 0.5).epsilon(0.03));
        CHECK(partial(two.audio, 880.0, 0.5, 1.5) < base * 0.01);

        // Velocity does not change the level.
        auto softly = render(*load("instruments/organ.dsp", with({{"drawbar 8", 8.f}})).processor, 1.0, nullptr, {{0.1, 0.9, 69, 20}});
        auto firmly = render(*load("instruments/organ.dsp", with({{"drawbar 8", 8.f}})).processor, 1.0, nullptr, {{0.1, 0.9, 69, 127}});
        CHECK(rms(softly.audio, 0.4, 0.8) == doctest::Approx(rms(firmly.audio, 0.4, 0.8)).epsilon(0.01));

        // Percussion pings an octave up (or an octave and a fifth) at the start and is gone a second later.
        auto ping = render(*load("instruments/organ.dsp", with({{"drawbar 8", 8.f}, {"percussion", 1.f}})).processor, 2.0, nullptr, {{0.25, 1.8, 69, 100}});
        CHECK(partial(ping.audio, 880.0, 0.255, 0.285) > partial(ping.audio, 440.0, 0.255, 0.285) * 0.3);
        CHECK(partial(ping.audio, 880.0, 1.3, 1.7) < partial(ping.audio, 440.0, 1.3, 1.7) * 0.01);
        auto fifth = render(*load("instruments/organ.dsp", with({{"drawbar 8", 8.f}, {"percussion", 1.f}, {"perc pitch", 1.f}})).processor, 1.0, nullptr, {{0.25, 0.9, 69, 100}});
        CHECK(partial(fifth.audio, 1320.0, 0.255, 0.285) > partial(fifth.audio, 880.0, 0.255, 0.285) * 5.0);

        // Still, the two sides are the same; with the speaker turning they take turns being louder.
        auto apart = [&](float rotary) {
            auto x = render(*load("instruments/organ.dsp", with({{"drawbar 8", 8.f}, {"rotary", rotary}})).processor, 4.0, nullptr, {{0.1, 3.9, 69, 100}});
            CHECK(allFinite(x.audio));
            int changes = 0;
            bool leftLouder = false;
            double most = 0.0;
            for (double t = 2.0; t < 3.99; t += 0.01) {
                const double l = rms(x.audio, t, t + 0.01, 0), rr = rms(x.audio, t, t + 0.01, 1);
                most = std::max(most, std::abs(l - rr) / std::max(l, rr));
                const bool now = l > rr;
                if (t > 2.0 && now != leftLouder) ++changes;
                leftLouder = now;
            }
            return std::pair<double, int>{most, changes};
        };
        CHECK(apart(0.f).first < 0.01);
        const auto slow = apart(1.f), fast = apart(2.f);
        CHECK(slow.first > 0.15);
        CHECK(fast.first > 0.15);
        CHECK(fast.second > slow.second * 4);

        // Vibrato moves the pitch around the note; a full chord with drive stays under full scale.
        auto vib = render(*load("instruments/organ.dsp", with({{"drawbar 8", 8.f}, {"vibrato", 1.f}})).processor, 2.0, nullptr, {{0.1, 1.9, 69, 100}});
        CHECK(pitchOf(vib.audio, 0.5, 1.5) == doctest::Approx(440.0).epsilon(0.02));
        CHECK(partial(vib.audio, 440.0, 0.5, 1.5) < partial(a, 440.0, 0.5, 1.5) * 0.99);
        std::map<std::string, float> full = {{"drive", 1.f}, {"percussion", 1.f}, {"click", 1.f}, {"rotary", 2.f}, {"vibrato", 1.f}, {"chorus", 1.f}, {"volume", 6.f}};
        for (const char* bar : {"drawbar 16", "drawbar 5 1-3", "drawbar 8", "drawbar 4", "drawbar 2 2-3", "drawbar 2", "drawbar 1 3-5", "drawbar 1 1-3", "drawbar 1"})
            full[bar] = 8.f;
        auto big = render(*load("instruments/organ.dsp", full).processor, 2.0, nullptr,
                          {{0.1, 1.9, 36}, {0.1, 1.9, 48}, {0.1, 1.9, 60}, {0.1, 1.9, 64}, {0.1, 1.9, 67}, {0.1, 1.9, 72}, {0.1, 1.9, 96}, {0.1, 1.9, 108}});
        CHECK(allFinite(big.audio));
        CHECK(peak(big.audio) < 2.0);
        checkSpeed("organ (8 voices, everything on)", big);

        auto def = load("instruments/organ.dsp");
        auto d = render(*def.processor, 3.0, nullptr, {{0.25, 1.0, 45}, {1.5, 2.2, 60}, {1.5, 2.2, 64}, {1.5, 2.2, 67}});
        CHECK(peak(d.audio) < 1.0);
        checkReference("organ", d.audio);
    }

    TEST_CASE("utility: gain, balance, width, mono lows, flips and swap each do one thing") {
        // Left 440 Hz, right 660 Hz: easy to tell which side is which.
        AudioData in = sine(440.0, 1.0, 0.25);
        {
            const auto other = sine(660.0, 1.0, 0.25);
            in.channels[1] = other.channels[0];
        }
        auto worst = [](const AudioData& a, int ch, const std::vector<float>& want, double scale = 1.0) {
            double d = 0.0;
            for (size_t i = a.numFrames() / 2; i < a.numFrames(); ++i) d = std::max(d, std::abs(double(a.channels[size_t(ch)][i]) - want[i] * scale));
            return d;
        };
        const auto& L = in.channels[0];
        const auto& R = in.channels[1];
        auto run = [&](std::map<std::string, float> params, const AudioData& x) { return render(*load("effects/utility.dsp", std::move(params)).processor, 1.0, &x).audio; };

        auto same = run({}, in);
        CHECK(worst(same, 0, L) < 1e-6);
        CHECK(worst(same, 1, R) < 1e-6);
        auto up = run({{"gain", 6.f}}, in);
        CHECK(worst(up, 0, L, std::pow(10.0, 6.0 / 20.0)) < 1e-4);
        auto right = run({{"balance", 1.f}}, in);
        CHECK(rms(right, 0.5, 1.0, 0) < 1e-5);
        CHECK(worst(right, 1, R) < 1e-5);
        auto half = run({{"balance", -0.5f}}, in);
        CHECK(worst(half, 0, L) < 1e-5);
        CHECK(worst(half, 1, R, 0.5) < 1e-5);

        auto mono = run({{"width", 0.f}}, in);
        double apart = 0.0;
        for (size_t i = mono.numFrames() / 2; i < mono.numFrames(); ++i) apart = std::max(apart, std::abs(double(mono.channels[0][i]) - mono.channels[1][i]));
        CHECK(apart < 1e-6);
        CHECK(rms(mono, 0.5, 1.0) > 0.05);
        // Twice as wide: what the sides share stays, where they differ doubles.
        auto wide = run({{"width", 2.f}}, in);
        std::vector<float> want(L.size());
        for (size_t i = 0; i < L.size(); ++i) want[i] = 0.5f * (L[i] + R[i]) + (L[i] - R[i]);
        CHECK(worst(wide, 0, want) < 1e-5);

        auto swapped = run({{"swap", 1.f}}, in);
        CHECK(worst(swapped, 0, R) < 1e-5);
        CHECK(worst(swapped, 1, L) < 1e-5);
        auto flipped = run({{"flip left", 1.f}}, in);
        CHECK(worst(flipped, 0, L, -1.0) < 1e-5);
        CHECK(worst(flipped, 1, R) < 1e-5);
        // A recording with one side upside down cancels in mono; flipping that side brings it back.
        AudioData broken = sine(440.0, 1.0, 0.25);
        for (auto& v : broken.channels[1]) v = -v;
        CHECK(rms(run({{"width", 0.f}}, broken), 0.5, 1.0) < 1e-5);
        CHECK(rms(run({{"width", 0.f}, {"flip right", 1.f}}, broken), 0.5, 1.0) == doctest::Approx(rms(broken, 0.5, 1.0)).epsilon(0.01));

        // Mono below 200 Hz: a low tone on one side comes out in the middle, a high one stays where it was.
        AudioData low = sine(50.0, 1.0, 0.25), high = sine(4000.0, 1.0, 0.25);
        for (auto& v : low.channels[1]) v = 0.f;
        for (auto& v : high.channels[1]) v = 0.f;
        auto lowOut = run({{"mono below", 200.f}}, low);
        CHECK(rms(lowOut, 0.5, 1.0, 1) > rms(lowOut, 0.5, 1.0, 0) * 0.8);
        auto highOut = run({{"mono below", 200.f}}, high);
        CHECK(rms(highOut, 0.5, 1.0, 1) < rms(highOut, 0.5, 1.0, 0) * 0.05);

        const auto p = phrase(2.0);
        auto ref = render(*load("effects/utility.dsp", {{"width", 1.5f}, {"mono below", 150.f}, {"gain", -3.f}}).processor, 2.0, &p);
        checkReference("utility", ref.audio);
        checkSpeed("utility", ref);
    }

    TEST_CASE("flanger: mix 0 is the original, the comb sweeps across a tone, and feedback stays bounded") {
        const auto in = sine(1000.0, 5.0, 0.5);
        auto dry = render(*load("effects/flanger.dsp", {{"mix", 0.f}}).processor, 1.0, &in);
        CHECK(rms(dry.audio, 0.3, 1.0) == doctest::Approx(rms(in, 0.3, 1.0)).epsilon(0.01));
        // A fixed delay of half a millisecond cancels 1 kHz (half a wave late) and doubles 2 kHz.
        auto fixed = [&](double hz) {
            const auto tone = sine(hz, 1.0, 0.5);
            auto r = render(*load("effects/flanger.dsp", {{"depth", 0.f}, {"delay", 0.5f}, {"feedback", 0.f}}).processor, 1.0, &tone);
            return rms(r.audio, 0.5, 1.0) / rms(tone, 0.5, 1.0);
        };
        CHECK(fixed(1000.0) < 0.02);
        CHECK(fixed(2000.0) == doctest::Approx(1.0).epsilon(0.02));
        // Sweeping, the tone comes and goes.
        auto wet = render(*load("effects/flanger.dsp", {{"rate", 0.5f}, {"depth", 1.f}, {"feedback", 0.f}}).processor, 5.0, &in);
        double low = 1e9, high = 0.0;
        for (double t = 1.0; t < 4.95; t += 0.01) {
            const double v = rms(wet.audio, t, t + 0.01);
            low = std::min(low, v);
            high = std::max(high, v);
        }
        CHECK(low < high * 0.1);
        CHECK(allFinite(wet.audio));
        // Spread makes the sides differ; none keeps them the same.
        auto sidesApart = [](const AudioData& a) {
            double d = 0.0;
            for (size_t i = a.numFrames() / 2; i < a.numFrames(); ++i) d = std::max(d, std::abs(double(a.channels[0][i]) - a.channels[1][i]));
            return d;
        };
        CHECK(sidesApart(wet.audio) > 0.05);
        auto mono = render(*load("effects/flanger.dsp", {{"spread", 0.f}}).processor, 2.0, &in);
        CHECK(sidesApart(mono.audio) < 1e-5);
        for (float fb : {0.95f, -0.95f}) {
            const auto p = phrase(3.0);
            auto ringing = render(*load("effects/flanger.dsp", {{"feedback", fb}, {"depth", 1.f}, {"rate", 2.f}}).processor, 3.0, &p);
            CHECK(allFinite(ringing.audio));
            CHECK(peak(ringing.audio) < 3.0);
        }

        const auto p = phrase(2.0);
        auto ref = render(*load("effects/flanger.dsp").processor, 2.0, &p);
        checkReference("flanger", ref.audio);
        checkSpeed("flanger", ref);
    }

    TEST_CASE("radio: only a band gets through a small speaker, with a honk, drive, static and one side") {
        auto radio = [&](std::map<std::string, float> p, const AudioData& from) {
            auto a = render(*load("effects/radio.dsp", std::move(p)).processor, 1.0, &from).audio;
            CHECK(allFinite(a));
            CHECK(peak(a) < 2.0);
            return a;
        };
        const std::map<std::string, float> clean{{"honk", 0.f}, {"drive", 0.f}};
        auto with = [&](std::map<std::string, float> more) {
            auto p = clean;
            for (const auto& [k, v] : more) p[k] = v;
            return p;
        };
        const auto bass = sine(100.0, 1.0, 0.3), mid = sine(1000.0, 1.0, 0.3), treble = sine(9000.0, 1.0, 0.3);
        auto kept = [&](std::map<std::string, float> p, const AudioData& in) { return rms(radio(std::move(p), in), 0.5, 1.0) / rms(in, 0.5, 1.0); };
        // Mix 0 is the original.
        CHECK(kept({{"mix", 0.f}}, mid) == doctest::Approx(1.0).epsilon(0.005));
        // The middle gets through; the bottom and the top do not.
        CHECK(kept(clean, mid) > 0.7);
        CHECK(kept(clean, bass) < 0.05);
        CHECK(kept(clean, treble) < 0.1);
        // Low and high move the edges of the band.
        CHECK(kept(with({{"low", 80.f}}), bass) > 0.5);
        CHECK(kept(with({{"high", 12000.f}}), treble) > 0.5);
        // The top never goes under the bottom.
        CHECK(kept(with({{"low", 2000.f}, {"high", 800.f}}), sine(2500.0, 1.0, 0.3)) > 0.4);
        // Honk lifts the middle of the band, which is at 1131 Hz between 400 and 3200.
        const auto centre = sine(1131.0, 1.0, 0.1);
        CHECK(kept(with({{"honk", 1.f}}), centre) > 3.0 * kept(clean, centre));
        const auto edge = sine(3000.0, 1.0, 0.1);
        CHECK(kept(with({{"honk", 1.f}}), edge) / kept(clean, edge) < 0.5 * kept(with({{"honk", 1.f}}), centre) / kept(clean, centre));
        // Drive adds overtones, and a quiet sound comes up more than a loud one.
        const auto driven = radio(with({{"drive", 1.f}}), mid), straight = radio(clean, mid);
        CHECK(partialAt(driven, 3000.0) > 0.1 * partialAt(driven, 1000.0));
        CHECK(partialAt(straight, 3000.0) < 0.01 * partialAt(straight, 1000.0));
        const auto faint = sine(1000.0, 1.0, 0.01);
        CHECK(kept(with({{"drive", 1.f}}), faint) > 2.0 * kept(with({{"drive", 1.f}}), mid));
        // Static is there with nothing playing, different on each side, and inside the band.
        const auto nothing = sine(1000.0, 1.0, 0.0);
        const auto air = radio(with({{"static", 1.f}}), nothing);
        CHECK(rms(air, 0.2, 1.0) > 0.003);
        CHECK(rms(radio(clean, nothing), 0.2, 1.0) < 1e-6);
        double apart = 0.0;
        for (size_t i = air.numFrames() / 2; i < air.numFrames(); ++i) apart = std::max(apart, std::abs(double(air.channels[0][i]) - air.channels[1][i]));
        CHECK(apart > 0.003);
        CHECK(bandAt(air, 800.0, 1600.0) > 5.0 * bandAt(air, 8000.0, 8800.0));
        // Mono: a sound on the left comes out of both sides alike; without it the right stays silent.
        AudioData left = mid;
        std::fill(left.channels[1].begin(), left.channels[1].end(), 0.0f);
        const auto one = radio(clean, left), two = radio(with({{"mono", 0.f}}), left);
        CHECK(rms(one, 0.5, 1.0, 1) == doctest::Approx(rms(one, 0.5, 1.0, 0)));
        CHECK(rms(two, 0.5, 1.0, 1) < 1e-6);
        CHECK(rms(two, 0.5, 1.0, 0) > 0.1);
        // Level turns the speaker up and down.
        CHECK(kept(with({{"level", -12.f}}), mid) == doctest::Approx(0.251 * kept(clean, mid)).epsilon(0.02));

        const auto ph = phrase(2.0);
        auto ref = render(*load("effects/radio.dsp").processor, 2.0, &ph);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("radio", ref.audio);
        checkSpeed("radio", ref);
    }

    TEST_CASE("vinyl: crackle is sparse, hiss is steady, wear narrows the sound, warp sways the pitch once a turn") {
        const auto quiet = sine(440.0, 6.0, 0.0);
        auto played = [&](std::map<std::string, float> p, const AudioData* in = nullptr) {
            for (const char* off : {"crackle", "hiss", "wear", "warp"})
                if (!p.count(off)) p[off] = 0.f;
            return render(*load("effects/vinyl.dsp", std::move(p)).processor, 6.0, in ? in : &quiet).audio;
        };
        // Everything at zero: nothing in, nothing out.
        CHECK(peak(played({})) < 1e-6);
        // Crackle: a few loud moments in a lot of near silence. Hiss: about the same all the time.
        const auto dust = played({{"crackle", 0.5f}}), air = played({{"hiss", 0.5f}});
        CHECK(allFinite(dust));
        CHECK(peak(dust) > 0.02);
        CHECK(peak(dust) < 1.0);
        CHECK(peak(dust) / rms(dust, 0.5, 6.0) > 8);
        CHECK(rms(air, 0.5, 6.0) > 1e-4);
        CHECK(peak(air) / rms(air, 0.5, 6.0) < 6);
        // More crackle is more of it; and the two sides do not get quite the same dust.
        CHECK(rms(played({{"crackle", 1.f}}), 0.5, 6.0) > rms(dust, 0.5, 6.0) * 1.5);
        double apart = 0.0;
        for (size_t i = 0; i < dust.numFrames(); ++i) apart = std::max(apart, double(std::abs(dust.channels[0][i] - dust.channels[1][i])));
        CHECK(apart > 1e-3);
        // Wear takes the top and the bottom off, and leaves the middle.
        auto through = [&](double hz, float wear) {
            const auto in = sine(hz, 6.0, 0.1);
            return rms(played({{"wear", wear}}, &in), 1.0, 5.0) / rms(in, 1.0, 5.0);
        };
        CHECK(through(1000.0, 0.f) == doctest::Approx(1.0).epsilon(0.02));
        CHECK(through(10000.0, 1.f) < through(10000.0, 0.f) * 0.2);
        CHECK(through(60.0, 1.f) < through(60.0, 0.f) * 0.5);
        CHECK(through(1000.0, 1.f) > 0.7);
        // Warp: the tone's phase swings back and forth once per turn of the record, further with more warp,
        // and faster at 78 than at 33.
        const auto tone = sine(1000.0, 6.0, 0.3);
        auto swing = [&](float warp, float speed) {
            const auto x = played({{"warp", warp}, {"speed", speed}}, &tone).channels[0];
            const size_t win = static_cast<size_t>(0.02 * kRate);
            std::vector<double> phases;
            for (size_t from = static_cast<size_t>(1.0 * kRate); from + win < x.size(); from += win) {
                double c = 0.0, s = 0.0;
                for (size_t i = from; i < from + win; ++i) {
                    c += x[i] * std::cos(2.0 * M_PI * 1000.0 * i / kRate);
                    s += x[i] * std::sin(2.0 * M_PI * 1000.0 * i / kRate);
                }
                phases.push_back(std::atan2(s, c));
            }
            // How far the phase strays, and how many times it turns round.
            double lo = 1e9, hi = -1e9;
            int turnsRound = 0;
            for (size_t i = 1; i < phases.size(); ++i) {
                double d = phases[i] - phases[i - 1];
                while (d > M_PI) d -= 2.0 * M_PI;
                while (d < -M_PI) d += 2.0 * M_PI;
                phases[i] = phases[i - 1] + d;
            }
            const double mid = std::accumulate(phases.begin(), phases.end(), 0.0) / phases.size();
            for (size_t i = 0; i < phases.size(); ++i) {
                lo = std::min(lo, phases[i]);
                hi = std::max(hi, phases[i]);
                if (i > 0 && phases[i - 1] < mid && phases[i] >= mid) ++turnsRound;
            }
            return std::pair<double, int>{hi - lo, turnsRound};
        };
        CHECK(swing(0.f, 0.f).first < 0.05);
        CHECK(swing(1.f, 0.f).first > swing(0.3f, 0.f).first * 2);
        // Five seconds: nearly three turns at 33, six and a half at 78.
        CHECK(std::abs(swing(1.f, 0.f).second - 3) <= 1);
        CHECK(std::abs(swing(1.f, 2.f).second - 6) <= 1);
        // Mix 0 is the sound as it came, with no dust on it.
        const auto ph = phrase(3.0);
        auto dry = render(*load("effects/vinyl.dsp", {{"mix", 0.f}}).processor, 3.0, &ph);
        CHECK(rms(dry.audio, 0.5, 3.0) == doctest::Approx(rms(ph, 0.5, 3.0)).epsilon(0.001));

        auto ref = render(*load("effects/vinyl.dsp").processor, 3.0, &ph);
        CHECK(allFinite(ref.audio));
        checkReference("vinyl", ref.audio);
        checkSpeed("vinyl", ref);
    }

    TEST_CASE("crush: fewer bits mean fewer levels, a lower rate holds each sample, and 16 bits at full rate is clean") {
        const auto in = sine(440.0, 1.0, 0.5);
        auto levels = [](const AudioData& a) {
            std::vector<float> seen;
            for (size_t i = a.numFrames() / 2; i < a.numFrames(); ++i)
                if (std::find(seen.begin(), seen.end(), a.channels[0][i]) == seen.end()) seen.push_back(a.channels[0][i]);
            return seen.size();
        };
        auto clean = render(*load("effects/crush.dsp", {{"bits", 16.f}, {"rate", 48000.f}}).processor, 1.0, &in);
        double worst = 0.0;
        for (size_t i = in.numFrames() / 2; i < in.numFrames(); ++i) worst = std::max(worst, std::abs(double(clean.audio.channels[0][i]) - in.channels[0][i]));
        CHECK(worst < 1.0 / 32768.0);
        // Three bits: steps of a quarter, and a tone at half level lands on -0.5 to 0.5: five levels.
        auto three = render(*load("effects/crush.dsp", {{"bits", 3.f}, {"rate", 48000.f}}).processor, 1.0, &in);
        CHECK(levels(three.audio) == 5);
        for (size_t i = three.audio.numFrames() / 2; i < three.audio.numFrames(); i += 37) {
            const double v = three.audio.channels[0][i] * 4.0;
            CHECK(std::abs(v - std::round(v)) < 1e-6);
        }
        // At 4800 a second each value is held for ten samples.
        auto slow = render(*load("effects/crush.dsp", {{"bits", 16.f}, {"rate", 4800.f}}).processor, 1.0, &in);
        int changes = 0;
        const size_t from = slow.audio.numFrames() / 2, to = slow.audio.numFrames();
        for (size_t i = from + 1; i < to; ++i)
            if (slow.audio.channels[0][i] != slow.audio.channels[0][i - 1]) ++changes;
        CHECK(changes == doctest::Approx(2400).epsilon(0.02));
        // Both sides are caught together, and mix 0 is the original.
        CHECK(rms(slow.audio, 0.5, 1.0, 1) == doctest::Approx(rms(slow.audio, 0.5, 1.0, 0)).epsilon(0.001));
        auto dry = render(*load("effects/crush.dsp", {{"bits", 2.f}, {"rate", 1000.f}, {"mix", 0.f}}).processor, 1.0, &in);
        CHECK(rms(dry.audio, 0.5, 1.0) == doctest::Approx(rms(in, 0.5, 1.0)).epsilon(0.001));
        auto harsh = render(*load("effects/crush.dsp", {{"bits", 1.f}, {"rate", 200.f}}).processor, 1.0, &in);
        CHECK(allFinite(harsh.audio));
        CHECK(peak(harsh.audio) <= 1.0);

        const auto p = phrase(2.0);
        auto ref = render(*load("effects/crush.dsp").processor, 2.0, &p);
        checkReference("crush", ref.audio);
        checkSpeed("crush", ref);
    }

    TEST_CASE("auto wah: louder playing opens the filter, and direction turns it round") {
        // A low tone that drives the filter, with a quiet high tone riding on it to show how open it is.
        auto probe = [](double drive) {
            AudioData a = sine(200.0, 1.5, drive);
            const auto high = sine(3000.0, 1.5, 0.01);
            for (size_t c = 0; c < a.channels.size(); ++c)
                for (size_t i = 0; i < a.numFrames(); ++i) a.channels[c][i] += high.channels[c][i];
            return a;
        };
        auto partial = [](const AudioData& a, double hz) {
            double re = 0.0, im = 0.0;
            const size_t from = a.numFrames() * 2 / 3, n = a.numFrames() - from;
            for (size_t i = from; i < a.numFrames(); ++i) {
                const double w = 2 * std::numbers::pi * hz * double(i) / kRate;
                re += a.channels[0][i] * std::cos(w);
                im += a.channels[0][i] * std::sin(w);
            }
            return 2.0 * std::sqrt(re * re + im * im) / double(n);
        };
        auto highs = [&](double drive, float direction) {
            const auto in = probe(drive);
            auto r = render(*load("effects/autowah.dsp", {{"sensitivity", 12.f}, {"resonance", 0.f}, {"direction", direction}}).processor, 1.5, &in);
            CHECK(allFinite(r.audio));
            return partial(r.audio, 3000.0);
        };
        // Quiet: the filter rests at 300 Hz and the high tone is all but gone. Loud: it is open past 2 kHz.
        CHECK(highs(0.01, 0.f) < 0.01 * 0.05);
        CHECK(highs(0.25, 0.f) > 0.01 * 0.3);
        // The other way round.
        CHECK(highs(0.01, 1.f) > 0.01 * 0.3);
        CHECK(highs(0.25, 1.f) < 0.01 * 0.05);

        // It falls back after the sound stops being loud: release sets how fast.
        AudioData burst = probe(0.25);
        for (auto& ch : burst.channels)
            for (size_t i = static_cast<size_t>(0.5 * kRate); i < ch.size(); ++i) ch[i] = 0.01f * static_cast<float>(std::sin(2 * std::numbers::pi * 3000.0 * double(i) / kRate));
        auto after = [&](float release) {
            auto r = render(*load("effects/autowah.dsp", {{"resonance", 0.f}, {"release", release}}).processor, 1.5, &burst);
            return rms(r.audio, 0.6, 0.7);
        };
        CHECK(after(20.f) < after(2000.f) * 0.2);

        const auto p = phrase(2.0);
        auto dry = render(*load("effects/autowah.dsp", {{"mix", 0.f}}).processor, 2.0, &p);
        CHECK(rms(dry.audio, 0.1, 2.0) == doctest::Approx(rms(p, 0.1, 2.0)).epsilon(0.001));
        auto loudest = render(*load("effects/autowah.dsp", {{"resonance", 1.f}, {"sensitivity", 36.f}}).processor, 2.0, &p);
        CHECK(allFinite(loudest.audio));
        CHECK(peak(loudest.audio) <= 1.0);
        auto ref = render(*load("effects/autowah.dsp").processor, 2.0, &p);
        checkReference("autowah", ref.audio);
        checkSpeed("auto wah", ref);
    }

    TEST_CASE("lead: one note at a time with glide, a vibrato that waits, two oscillators and a filter that follows the keys") {
        auto m = load("instruments/lead.dsp");
        CHECK(m.voices == 1);
        CHECK(m.processor->isInstrument());
        const std::map<std::string, float> plain{{"vibrato", 0.f}, {"detune", 0.f}};
        auto with = [&](std::map<std::string, float> more) {
            auto p = plain;
            for (const auto& [k, v] : more) p[k] = v;
            return p;
        };
        auto note = [](std::map<std::string, float> p, int key = 69, double seconds = 2.0) {
            auto r = render(*load("instruments/lead.dsp", std::move(p)).processor, seconds, nullptr, {{0.1, seconds - 0.3, key, 100}});
            CHECK(allFinite(r.audio));
            return r.audio;
        };
        auto a = note(plain);
        CHECK(rms(a, 0.0, 0.09) < 1e-6);
        CHECK(peak(a) < 1.0);
        CHECK(rms(a, 0.5, 1.5) > 0.03);
        CHECK(pitchOf(a, 0.5, 0.9) == doctest::Approx(440.0).epsilon(0.02));
        CHECK(rms(a, 1.95, 2.0) < rms(a, 0.5, 1.5) * 0.05);

        // The highest and lowest pitch found in short stretches between two times.
        auto pitches = [](const AudioData& x, double from, double to) {
            double lo = 1e9, hi = 0.0;
            for (double t = from; t + 0.03 <= to; t += 0.015) {
                const double p = pitchOf(x, t, t + 0.03, 300, 700);
                lo = std::min(lo, p);
                hi = std::max(hi, p);
            }
            return std::pair<double, double>{lo, hi};
        };
        // Vibrato: none while the note is young, then the pitch swings both ways.
        auto v = note(with({{"vibrato", 1.f}, {"wait", 0.4f}}));
        const auto young = pitches(v, 0.15, 0.4), old = pitches(v, 1.1, 1.6);
        CHECK(young.second / young.first < 1.02);
        CHECK(old.second / old.first > 1.06);
        CHECK(old.first < 440.0);
        CHECK(old.second > 440.0);
        const auto still = pitches(a, 1.1, 1.6);
        CHECK(still.second / still.first < 1.02);

        // Two oscillators apart in tune beat against each other: the level rises and falls.
        auto levels = [](const AudioData& x) {
            double lo = 1e9, hi = 0.0;
            for (double t = 0.6; t < 1.6; t += 0.02) {
                const double l = rms(x, t, t + 0.02);
                lo = std::min(lo, l);
                hi = std::max(hi, l);
            }
            return hi / lo;
        };
        CHECK(levels(note(with({{"detune", 30.f}, {"cutoff", 600.f}, {"envelope", 0.f}}))) > 1.5);
        CHECK(levels(note(with({{"cutoff", 600.f}, {"envelope", 0.f}}))) < 1.2);
        // The second oscillator a fifth up puts an E over the A.
        CHECK(partialAt(note(with({{"second", 7.f}})), 659.26) > partialAt(a, 659.26) * 10);
        // A lower cutoff is duller, and a square has little of the second partial a sawtooth has.
        CHECK(partialAt(note(with({{"cutoff", 300.f}, {"envelope", 0.f}})), 2200.0) < partialAt(note(with({{"cutoff", 4000.f}, {"envelope", 0.f}})), 2200.0) * 0.2);
        CHECK(partialAt(note(with({{"shape", 1.f}})), 880.0) < partialAt(a, 880.0) * 0.2);
        // The filter follows the keys most of the way: two octaves up, the fifth partial has lost a quarter of
        // its share, where a filter that stayed put would leave a sixtieth.
        auto share = [&](int key, double hz) {
            auto x = note(with({{"envelope", 0.f}, {"cutoff", 1000.f}}), key);
            return partialAt(x, hz * 5) / partialAt(x, hz);
        };
        CHECK(share(81, 880.0) > share(57, 220.0) * 0.15);

        // A second note played over the first takes over, and with a long glide the pitch is still on its way a moment later.
        auto second = [&](float glide) {
            auto x = render(*load("instruments/lead.dsp", with({{"glide", glide}})).processor, 2.0, nullptr, {{0.1, 1.0, 57, 100}, {0.8, 1.9, 69, 100}});
            CHECK(allFinite(x.audio));
            return std::pair<double, double>{pitchOf(x.audio, 0.85, 0.95, 100, 900), pitchOf(x.audio, 1.5, 1.8, 100, 900)};
        };
        const auto jump = second(0.f), slid = second(0.6f);
        CHECK(jump.first == doctest::Approx(440.0).epsilon(0.02));
        CHECK(slid.first > 230.0);
        CHECK(slid.first < 400.0);
        CHECK(slid.second == doctest::Approx(440.0).epsilon(0.02));

        auto ref = render(*load("instruments/lead.dsp").processor, 3.0, nullptr,
                          {{0.1, 0.6, 69, 100}, {0.5, 1.0, 72, 90}, {0.9, 1.4, 76, 110}, {1.5, 2.7, 74, 100}});
        CHECK(allFinite(ref.audio));
        checkReference("lead", ref.audio);
        checkSpeed("lead", ref);
    }

    TEST_CASE("air: noise that rings at the note, from a wide rush to a thin whistle, different on the two sides") {
        auto m = load("instruments/air.dsp");
        CHECK(m.voices == 8);
        CHECK(m.processor->isInstrument());
        auto note = [&](std::map<std::string, float> p, int key = 69) {
            if (!p.count("drift")) p["drift"] = 0.f;
            if (!p.count("attack")) p["attack"] = 0.02f;
            if (!p.count("release")) p["release"] = 0.05f;
            auto r = render(*load("instruments/air.dsp", std::move(p)).processor, 3.0, nullptr, {{0.1, 2.5, key, 100}});
            CHECK(allFinite(r.audio));
            CHECK(peak(r.audio) < 1.0);
            return r.audio;
        };
        // How much of the sound sits within a few Hz of one pitch, of all there is.
        auto share = [](const AudioData& a, double hz) {
            double at = 0.0;
            for (double d = -3.0; d <= 3.0; d += 1.0) at = std::max(at, partialAt(a, hz + d));
            return at / rms(a, 1.5, 3.0);
        };
        const auto thin = note({{"focus", 1.f}, {"octave", 0.f}});
        CHECK(rms(thin, 0.0, 0.09) < 1e-6);
        CHECK(rms(thin, 0.5, 2.4) > 0.01);
        CHECK(rms(thin, 2.9, 3.0) < rms(thin, 0.5, 2.4) * 0.05);
        // Focused, it is a whistle on the note: the pitch can be read off it.
        CHECK(pitchOf(thin, 0.5, 2.4, 200, 2000) == doctest::Approx(440.0).epsilon(0.02));
        CHECK(pitchOf(note({{"focus", 1.f}, {"octave", 0.f}}, 81), 0.5, 2.4, 200, 2000) == doctest::Approx(880.0).epsilon(0.02));
        // Wide open it is a rush of air: far less of it sits on the note, and it is about as loud.
        const auto rush = note({{"focus", 0.f}, {"octave", 0.f}});
        CHECK(share(rush, 440.0) < share(thin, 440.0) * 0.3);
        CHECK(rms(rush, 0.5, 2.4) > rms(thin, 0.5, 2.4) * 0.4);
        CHECK(rms(rush, 0.5, 2.4) < rms(thin, 0.5, 2.4) * 2.5);
        // Octave and fifth add the same above.
        CHECK(share(note({{"focus", 1.f}, {"octave", 1.f}}), 880.0) > share(thin, 880.0) * 5.0);
        CHECK(share(note({{"focus", 1.f}, {"octave", 0.f}, {"fifth", 1.f}}), 1320.0) > share(thin, 1320.0) * 5.0);
        // The two sides are different air, or the same.
        auto apart = [](const AudioData& a) {
            double d = 0.0, all = 0.0;
            for (size_t i = static_cast<size_t>(0.5 * kRate); i < static_cast<size_t>(2.4 * kRate); ++i) {
                d += double(a.channels[0][i] - a.channels[1][i]) * (a.channels[0][i] - a.channels[1][i]);
                all += double(a.channels[0][i]) * a.channels[0][i];
            }
            return std::sqrt(d / all);
        };
        CHECK(apart(note({})) > 0.7);
        CHECK(apart(note({{"width", 0.f}})) < 1e-4);
        // A slow attack and release come in and go slowly.
        const auto slow = note({{"attack", 1.5f}, {"release", 2.f}});
        CHECK(rms(slow, 0.1, 0.3) < rms(slow, 1.8, 2.4) * 0.3);
        CHECK(rms(slow, 2.6, 2.9) > rms(slow, 1.8, 2.4) * 0.1);

        auto ref = render(*load("instruments/air.dsp", {{"attack", 0.05f}}).processor, 3.0, nullptr, {{0.1, 1.6, 57, 100}, {0.1, 1.6, 64, 90}, {1.2, 2.4, 72, 110}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("air", ref.audio);
        checkSpeed("air", ref);
    }

    TEST_CASE("bow: a bowed string on a body that rings the same for every note, with a bow that leans, rosin and a vibrato that waits") {
        auto m = load("instruments/bow.dsp");
        CHECK(m.voices == 4);
        CHECK(m.processor->isInstrument());
        const std::map<std::string, float> plain{{"vibrato", 0.f}, {"scratch", 0.f}};
        auto note = [&](std::map<std::string, float> more, int key = 57) {
            auto p = plain;
            for (const auto& [k, v] : more) p[k] = v;
            auto r = render(*load("instruments/bow.dsp", std::move(p)).processor, 2.0, nullptr, {{0.1, 1.6, key, 100}});
            CHECK(allFinite(r.audio));
            CHECK(peak(r.audio) < 1.0);
            return r.audio;
        };
        // How much of the sound is change from sample to sample: more when there is more up high.
        auto rough = [](const AudioData& x) {
            double hi = 0.0, all = 0.0;
            for (size_t i = static_cast<size_t>(0.6 * kRate); i < static_cast<size_t>(1.5 * kRate); ++i) {
                const double d = double(x.channels[0][i]) - x.channels[0][i - 1];
                hi += d * d;
                all += double(x.channels[0][i]) * x.channels[0][i];
            }
            return hi / std::max(all, 1e-12);
        };
        const auto a = note({});
        CHECK(rms(a, 0.0, 0.09) < 1e-6);
        CHECK(rms(a, 0.5, 1.5) > 0.02);
        CHECK(pitchOf(a, 0.5, 1.5) == doctest::Approx(220.0).epsilon(0.02));
        CHECK(pitchOf(note({{"body", 0.f}}, 69), 0.5, 1.5) == doctest::Approx(440.0).epsilon(0.02));
        CHECK(rms(a, 1.95, 2.0) < rms(a, 0.5, 1.5) * 0.1);
        // A buzzing wave: the partials above the note are all there.
        CHECK(partialAt(a, 440.0) > partialAt(a, 220.0) * 0.05);
        CHECK(partialAt(a, 660.0) > partialAt(a, 220.0) * 0.03);
        // A harder bow has more up high, a softer one less.
        CHECK(rough(note({{"bow", 1.f}})) > rough(a) * 1.5);
        CHECK(rough(note({{"bow", 0.f}})) < rough(a) * 0.6);
        // A violin's body rings near 460 Hz and lifts this note's second partial; a double bass's rings
        // are all far below it.
        const auto violin = note({{"body", 0.f}}), bass = note({{"body", 3.f}});
        CHECK(partialAt(violin, 440.0) / partialAt(violin, 1540.0) > 1.25 * partialAt(bass, 440.0) / partialAt(bass, 1540.0));
        // The bow takes `attack` to get the string going, and the string rings for `release`.
        const auto slow = note({{"attack", 0.6f}, {"release", 1.5f}});
        CHECK(rms(slow, 0.1, 0.2) < rms(slow, 1.0, 1.5) * 0.3);
        CHECK(rms(slow, 1.8, 2.0) > rms(a, 1.8, 2.0) * 5.0);
        // Rosin adds noise, most as the note starts.
        AudioData rosin = note({{"scratch", 1.f}});
        for (size_t i = 0; i < rosin.channels[0].size(); ++i) rosin.channels[0][i] -= a.channels[0][i];
        CHECK(rms(rosin, 0.6, 1.5) > rms(a, 0.6, 1.5) * 0.02);
        CHECK(rms(rosin, 0.1, 0.2) > rms(rosin, 1.0, 1.5) * 1.5);
        // The vibrato waits, then moves the pitch.
        auto swing = [](const AudioData& x, double from, double to) {
            double lo = 1e9, hi = 0.0;
            for (double t = from; t + 0.05 <= to; t += 0.025) {
                const double hz = pitchOf(x, t, t + 0.05, 150, 300);
                lo = std::min(lo, hz);
                hi = std::max(hi, hz);
            }
            return hi - lo;
        };
        const auto vib = note({{"vibrato", 1.f}, {"wait", 0.6f}});
        CHECK(swing(vib, 0.2, 0.4) < 1.5);
        CHECK(swing(vib, 1.0, 1.5) > 3.0);
        CHECK(swing(a, 1.0, 1.5) < 1.5);

        auto ref = render(*load("instruments/bow.dsp").processor, 3.0, nullptr, {{0.1, 1.2, 45, 100}, {1.1, 2.0, 52, 80}, {1.9, 2.6, 57, 115}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("bow", ref.audio);
        checkSpeed("bow", ref);
    }

    TEST_CASE("flute: a nearly pure tone with breath in tune, a puff at the start and a vibrato that waits") {
        auto m = load("instruments/flute.dsp");
        CHECK(m.voices == 6);
        CHECK(m.processor->isInstrument());
        const std::map<std::string, float> plain{{"vibrato", 0.f}, {"breath", 0.f}, {"chiff", 0.f}};
        auto note = [&](std::map<std::string, float> more, int key = 69) {
            auto p = plain;
            for (const auto& [k, v] : more) p[k] = v;
            auto r = render(*load("instruments/flute.dsp", std::move(p)).processor, 2.0, nullptr, {{0.1, 1.7, key, 100}});
            CHECK(allFinite(r.audio));
            return r.audio;
        };
        // What one setting adds to the plain note: the two renders taken apart sample by sample.
        auto apart = [](const AudioData& x, const AudioData& y) {
            AudioData d = x;
            for (size_t i = 0; i < d.channels[0].size(); ++i) d.channels[0][i] -= y.channels[0][i];
            return d;
        };
        const auto a = note({});
        CHECK(rms(a, 0.0, 0.09) < 1e-6);
        CHECK(peak(a) < 1.0);
        CHECK(rms(a, 0.5, 1.5) > 0.02);
        CHECK(pitchOf(a, 0.5, 0.9) == doctest::Approx(440.0).epsilon(0.02));
        CHECK(pitchOf(note({}, 84), 0.5, 0.7) == doctest::Approx(1046.5).epsilon(0.02));
        CHECK(rms(a, 1.95, 2.0) < rms(a, 0.5, 1.5) * 0.05);
        // Mostly the note itself; bright adds what is above it, and with none there is almost nothing there.
        CHECK(partialAt(a, 880.0) < partialAt(a, 440.0) * 0.3);
        CHECK(partialAt(note({{"bright", 1.f}}), 1320.0) > partialAt(a, 1320.0) * 1.8);
        CHECK(partialAt(note({{"bright", 0.f}}), 880.0) < partialAt(a, 440.0) * 0.005);
        // Hollow leaves only the odd partials.
        const auto pipe = note({{"hollow", 1.f}});
        CHECK(partialAt(pipe, 880.0) < partialAt(a, 880.0) * 0.05);
        CHECK(partialAt(pipe, 1320.0) > partialAt(a, 1320.0) * 0.8);
        // Breath is there for as long as the note, and it hisses in tune: a low note's air has less up high than a high note's.
        const auto air = apart(note({{"breath", 1.f}}), a);
        CHECK(rms(air, 0.6, 1.5) > rms(a, 0.6, 1.5) * 0.05);
        CHECK(rms(air, 1.95, 2.0) < rms(air, 0.6, 1.5) * 0.1);
        auto rough = [](const AudioData& x) {
            double hi = 0.0, all = 0.0;
            for (size_t i = static_cast<size_t>(0.6 * kRate); i < static_cast<size_t>(1.5 * kRate); ++i) {
                const double d = double(x.channels[0][i]) - x.channels[0][i - 1];
                hi += d * d;
                all += double(x.channels[0][i]) * x.channels[0][i];
            }
            return hi / std::max(all, 1e-12);
        };
        const auto lowAir = apart(note({{"breath", 1.f}}, 57), note({}, 57)), highAir = apart(note({{"breath", 1.f}}, 81), note({}, 81));
        CHECK(rough(highAir) > rough(lowAir) * 4);
        // The puff is at the start of the note and gone soon after.
        const auto puff = apart(note({{"chiff", 1.f}}), a);
        CHECK(rms(puff, 0.1, 0.16) > rms(a, 0.6, 1.5) * 0.05);
        CHECK(rms(puff, 0.5, 1.5) < rms(puff, 0.1, 0.16) * 0.02);
        // Vibrato: none while the note is young, then the pitch moves a little both ways.
        auto pitches = [](const AudioData& x, double from, double to) {
            // The time from one upward zero crossing to the next, shortest and longest.
            double lo = 1e9, hi = 0.0, last = -1.0;
            const auto& c = x.channels[0];
            for (size_t i = static_cast<size_t>(from * kRate) + 1; i < static_cast<size_t>(to * kRate); ++i) {
                if (!(c[i - 1] <= 0.0f && c[i] > 0.0f)) continue;
                const double at = double(i) - c[i] / (double(c[i]) - c[i - 1]);
                if (last >= 0.0) {
                    lo = std::min(lo, kRate / (at - last));
                    hi = std::max(hi, kRate / (at - last));
                }
                last = at;
            }
            return std::pair<double, double>{lo, hi};
        };
        const auto v = note({{"vibrato", 1.f}, {"wait", 0.4f}, {"bright", 0.f}});
        const auto young = pitches(v, 0.2, 0.28), old = pitches(v, 1.1, 1.6);
        CHECK(young.second / young.first < 1.004);
        CHECK(old.second / old.first > 1.02);
        CHECK(old.second / old.first < 1.06);
        // A soft note is quieter than a hard one.
        auto soft = render(*load("instruments/flute.dsp", plain).processor, 2.0, nullptr, {{0.1, 1.7, 69, 30}});
        CHECK(rms(soft.audio, 0.6, 1.5) < rms(a, 0.6, 1.5) * 0.7);

        auto ref = render(*load("instruments/flute.dsp").processor, 3.0, nullptr,
                          {{0.1, 0.6, 72, 100}, {0.6, 1.0, 74, 90}, {1.0, 1.4, 76, 110}, {1.5, 2.7, 79, 100}, {1.5, 2.7, 72, 80}});
        CHECK(allFinite(ref.audio));
        checkReference("flute", ref.audio);
        checkSpeed("flute (2 notes)", ref);
    }

    TEST_CASE("brass: a note swells open, opens further the harder it is played, and scoops, growls and mutes") {
        auto m = load("instruments/brass.dsp");
        CHECK(m.voices == 8);
        CHECK(m.processor->isInstrument());
        const std::map<std::string, float> plain{{"vibrato", 0.f}, {"section", 0.f}, {"scoop", 0.f}};
        auto note = [&](std::map<std::string, float> more, int velocity = 100, int key = 57) {
            auto p = plain;
            for (const auto& [k, v] : more) p[k] = v;
            auto r = render(*load("instruments/brass.dsp", std::move(p)).processor, 2.0, nullptr, {{0.1, 1.7, key, velocity}});
            CHECK(allFinite(r.audio));
            return r.audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        // How much of the sound is its sixth partial, between two times (the note is the A at 220 Hz).
        auto top = [&](const AudioData& a, double from, double to) {
            const auto x = part(a, from, to);
            return partialAt(x, 1320.0) / partialAt(x, 220.0);
        };
        const auto a = note({});
        CHECK(rms(a, 0.0, 0.09) < 1e-6);
        CHECK(peak(a) < 1.0);
        CHECK(rms(a, 0.5, 1.5) > 0.03);
        CHECK(pitchOf(a, 0.5, 0.9) == doctest::Approx(220.0).epsilon(0.02));
        CHECK(rms(a, 1.95, 2.0) < rms(a, 0.5, 1.5) * 0.05);
        // The note swells open: with a slow swell it is duller just after it starts than a little later.
        const auto slow = note({{"swell", 0.5f}});
        CHECK(top(slow, 0.12, 0.22) < top(slow, 0.6, 0.8) * 0.3);
        // Louder is brighter, and bright sets how far it goes.
        CHECK(top(a, 0.8, 1.4) > top(note({}, 30), 0.8, 1.4) * 2);
        CHECK(top(note({{"bright", 1.f}}), 0.8, 1.4) > top(note({{"bright", 0.f}}), 0.8, 1.4) * 5);
        CHECK(rms(note({}, 30), 0.6, 1.5) < rms(a, 0.6, 1.5) * 0.7);
        // Scoop: the note starts under its pitch and is on it soon after.
        auto swings = [](const AudioData& x, double from, double to) {
            int n = 0;
            const auto& c = x.channels[0];
            for (size_t i = static_cast<size_t>(from * kRate) + 1; i < static_cast<size_t>(to * kRate); ++i)
                if (c[i - 1] <= 0.0f && c[i] > 0.0f) ++n;
            return n / (to - from);
        };
        const auto scooped = note({{"scoop", 1.f}, {"bright", 0.f}}), straight = note({{"bright", 0.f}});
        CHECK(swings(scooped, 0.1, 0.2) < swings(straight, 0.1, 0.2) * 0.985);
        CHECK(swings(scooped, 0.7, 1.7) == doctest::Approx(220.0).epsilon(0.005));
        // The highest level over the lowest, in stretches of two swings of the note.
        auto ripple = [](const AudioData& x) {
            double lo = 1e9, hi = 0.0;
            const double w = 2.0 / 220.0;
            for (double t = 0.8; t + w < 1.6; t += w) {
                const double l = rms(x, t, t + w);
                lo = std::min(lo, l);
                hi = std::max(hi, l);
            }
            return hi / lo;
        };
        // One player is steady; a section beats, and a growl flutters.
        CHECK(ripple(a) < 1.1);
        CHECK(ripple(note({{"section", 1.f}})) > 1.3);
        CHECK(ripple(note({{"growl", 1.f}})) > 1.3);
        // A mute takes the body away and leaves the band around 1.9 kHz.
        const auto muted = note({{"mute", 1.f}, {"bright", 1.f}}), bare = note({{"bright", 1.f}});
        CHECK(partialAt(muted, 220.0) < partialAt(bare, 220.0) * 0.1);
        CHECK(partialAt(muted, 1980.0) > partialAt(bare, 1980.0) * 0.8);

        auto ref = render(*load("instruments/brass.dsp").processor, 3.0, nullptr,
                          {{0.1, 0.5, 57, 110}, {0.1, 0.5, 61, 100}, {0.1, 0.5, 64, 100}, {0.7, 1.0, 59, 90}, {1.2, 2.7, 57, 100}, {1.2, 2.7, 62, 100}, {1.2, 2.7, 66, 110}});
        CHECK(allFinite(ref.audio));
        checkReference("brass", ref.audio);
        checkSpeed("brass (3 notes)", ref);
    }

    TEST_CASE("reeds: steady reeds with a beating second one, octaves below and above, bends, a shake and a boxy body") {
        auto m = load("instruments/reeds.dsp");
        CHECK(m.voices == 8);
        CHECK(m.processor->isInstrument());
        const std::map<std::string, float> plain{{"musette", 0.f}, {"low", 0.f}};
        auto note = [&](std::map<std::string, float> more, int velocity = 100, int key = 57) {
            auto p = plain;
            for (const auto& [k, v] : more) p[k] = v;
            auto r = render(*load("instruments/reeds.dsp", std::move(p)).processor, 2.0, nullptr, {{0.1, 1.7, key, velocity}});
            CHECK(allFinite(r.audio));
            return r.audio;
        };
        const auto a = note({});
        CHECK(rms(a, 0.0, 0.09) < 1e-6);
        CHECK(peak(a) < 1.0);
        CHECK(rms(a, 0.5, 1.5) > 0.03);
        CHECK(pitchOf(a, 0.5, 0.9) == doctest::Approx(220.0).epsilon(0.02));
        CHECK(rms(a, 1.95, 2.0) < rms(a, 0.5, 1.5) * 0.05);
        // A softer key is quieter.
        CHECK(rms(note({}, 30), 0.6, 1.5) < rms(a, 0.6, 1.5) * 0.7);
        // The highest level over the lowest, in stretches of `w` seconds.
        auto ripple = [](const AudioData& x, double w) {
            double lo = 1e9, hi = 0.0;
            for (double t = 0.5; t + w < 1.6; t += w) {
                const double l = rms(x, t, t + w);
                lo = std::min(lo, l);
                hi = std::max(hi, l);
            }
            return hi / lo;
        };
        // One reed is steady; a second one a little sharp beats against it, and a shake is a tremolo.
        const double w = 10.0 / 220.0;
        CHECK(ripple(a, w) < 1.05);
        CHECK(ripple(note({{"musette", 0.6f}}), w) > 1.5);
        CHECK(ripple(note({{"shake", 1.f}}), w) > 1.5);
        // The reeds an octave below and above.
        const auto under = note({{"low", 1.f}}), above = note({{"high", 1.f}});
        CHECK(partialAt(a, 110.0) < 0.02 * partialAt(a, 220.0));
        CHECK(partialAt(under, 110.0) > 0.3 * partialAt(under, 220.0));
        CHECK(partialAt(above, 440.0) / partialAt(above, 220.0) > 1.5 * partialAt(a, 440.0) / partialAt(a, 220.0));
        // Tone: how much of the top is there.
        const auto dull = note({{"tone", 0.f}}), buzzy = note({{"tone", 1.f}});
        CHECK(partialAt(buzzy, 2200.0) / partialAt(buzzy, 220.0) > 10 * partialAt(dull, 2200.0) / partialAt(dull, 220.0));
        // Speak: a slow reed is still coming up when a quick one is there.
        CHECK(rms(note({{"speak", 0.4f}}), 0.12, 0.2) < 0.4 * rms(a, 0.12, 0.2));
        // Bend: the note starts under its pitch and is on it soon after.
        auto swings = [](const AudioData& x, double from, double to) {
            int n = 0;
            const auto& c = x.channels[0];
            for (size_t i = static_cast<size_t>(from * kRate) + 1; i < static_cast<size_t>(to * kRate); ++i)
                if (c[i - 1] <= 0.0f && c[i] > 0.0f) ++n;
            return n / (to - from);
        };
        const auto bent = note({{"bend", 1.f}, {"tone", 0.f}}), straight = note({{"tone", 0.f}});
        CHECK(swings(bent, 0.1, 0.2) < swings(straight, 0.1, 0.2) * 0.97);
        CHECK(swings(bent, 0.9, 1.7) == doctest::Approx(220.0).epsilon(0.005));
        // Nasal: the body goes, the band around 1.5 kHz stays.
        const auto boxy = note({{"nasal", 1.f}, {"tone", 1.f}});
        CHECK(partialAt(boxy, 220.0) < 0.5 * partialAt(buzzy, 220.0));
        CHECK(partialAt(boxy, 1540.0) > 1.2 * partialAt(buzzy, 1540.0));

        auto ref = render(*load("instruments/reeds.dsp").processor, 3.0, nullptr,
                          {{0.1, 0.5, 57, 110}, {0.1, 0.5, 61, 100}, {0.1, 0.5, 64, 100}, {0.7, 1.0, 59, 90}, {1.2, 2.7, 57, 100}, {1.2, 2.7, 62, 100}, {1.2, 2.7, 66, 110}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("reeds", ref.audio);
        checkSpeed("reeds (3 notes)", ref);
    }

    TEST_CASE("upright bass: a thump, a deep note that dies away, growl when pulled hard, and gut or steel") {
        auto m = load("instruments/uprightbass.dsp");
        CHECK(m.voices == 4);
        CHECK(m.processor->isInstrument());
        auto pull = [](std::map<std::string, float> params, int key = 33, double held = 1.8, int velocity = 100) {
            return render(*load("instruments/uprightbass.dsp", std::move(params)).processor, 2.0, nullptr, {{0.1, 0.1 + held, key, velocity}}).audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        // How much of the overtones of the A at 55 Hz from `first` to `last` there is beside the note itself.
        auto top = [&](const AudioData& a, int first, int last, double from, double to) {
            const auto x = part(a, from, to);
            double sum = 0.0;
            for (int n = first; n <= last; ++n) sum += partialAt(x, 55.0 * n);
            return sum / partialAt(x, 55.0);
        };
        const auto plain = pull({});
        CHECK(allFinite(plain));
        CHECK(rms(plain, 0.0, 0.09) < 1e-6);
        CHECK(peak(plain) < 1.0);
        CHECK(rms(plain, 0.15, 0.5) > 0.02);
        // In tune from the low E up.
        const auto bare = pull({{"growl", 0.f}, {"thump", 0.f}});
        CHECK(pitchOf(bare, 0.2, 0.8, 30.0, 150.0) == doctest::Approx(55.0).epsilon(0.02));
        CHECK(pitchOf(pull({{"thump", 0.f}}, 28), 0.2, 0.9, 25.0, 120.0) == doctest::Approx(41.2).epsilon(0.02));
        CHECK(pitchOf(pull({{"thump", 0.f}}, 48), 0.2, 0.6, 60.0, 400.0) == doctest::Approx(130.81).epsilon(0.02));
        // It dies away, sooner with gut strings, and stops when the key comes up.
        CHECK(rms(plain, 1.5, 1.8) < 0.5 * rms(plain, 0.2, 0.5));
        CHECK(rms(pull({{"gut", 1.f}}), 1.2, 1.5) < 0.5 * rms(pull({{"gut", 0.f}}), 1.2, 1.5));
        CHECK(rms(pull({}, 33, 0.3), 0.9, 1.2) < 0.02 * rms(plain, 0.9, 1.2));
        CHECK(rms(pull({{"decay", 12.f}}), 1.4, 1.7) > 3 * rms(pull({{"decay", 1.f}}), 1.4, 1.7));
        // Gut is darker than steel, and a hard pull is brighter than a soft one.
        CHECK(top(pull({{"gut", 1.f}, {"growl", 0.f}}), 6, 12, 0.15, 0.5) < 0.5 * top(pull({{"gut", 0.f}, {"growl", 0.f}}), 6, 12, 0.15, 0.5));
        CHECK(top(pull({{"pull", 1.f}, {"growl", 0.f}}), 6, 12, 0.15, 0.5) > 2.0 * top(pull({{"pull", 0.f}, {"growl", 0.f}}), 6, 12, 0.15, 0.5));
        CHECK(rms(pull({}, 33, 1.8, 30), 0.15, 0.5) < 0.7 * rms(plain, 0.15, 0.5));
        // Growl keeps the overtones coming while the note rings.
        CHECK(top(pull({{"growl", 1.f}}), 16, 32, 0.7, 1.1) > 2.0 * top(pull({{"growl", 0.f}}), 16, 32, 0.7, 1.1));
        // The thump is there at the start of the note and only there.
        const auto thud = pull({{"thump", 1.f}}), none = pull({{"thump", 0.f}});
        CHECK(rms(thud, 0.1, 0.12) > 1.3 * rms(none, 0.1, 0.12));
        CHECK(rms(thud, 0.6, 0.9) == doctest::Approx(rms(none, 0.6, 0.9)).epsilon(0.05));
        // The body adds weight under the note.
        const auto boxed = part(pull({{"body", 1.f}, {"thump", 0.f}}), 0.15, 0.6), dry = part(pull({{"body", 0.f}, {"thump", 0.f}}), 0.15, 0.6);
        CHECK(partialAt(boxed, 55.0) > 1.5 * partialAt(dry, 55.0));

        auto ref = render(*load("instruments/uprightbass.dsp").processor, 3.0, nullptr,
                          {{0.1, 0.55, 28, 100}, {0.6, 1.05, 31, 90}, {1.1, 1.55, 33, 100}, {1.6, 2.0, 35, 110}, {2.05, 2.8, 36, 120}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("uprightbass", ref.audio);
        checkSpeed("upright bass", ref);
    }

    TEST_CASE("bass guitar: a plucked low string heard through a pickup, with a tone knob, a palm and an amp") {
        auto m = load("instruments/bassguitar.dsp");
        CHECK(m.voices == 4);
        CHECK(m.processor->isInstrument());
        auto pluck = [](std::map<std::string, float> params, int key = 45, double held = 1.8, int velocity = 100) {
            if (!params.count("growl")) params["growl"] = 0.f;
            if (!params.count("tone")) params["tone"] = 1.f;
            return render(*load("instruments/bassguitar.dsp", std::move(params)).processor, 2.0, nullptr, {{0.1, 0.1 + held, key, velocity}}).audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        // How much of one overtone of the A at 110 Hz there is beside the note itself, between two times.
        auto share = [&](const AudioData& a, int overtone, double from = 0.15, double to = 0.55) {
            const auto x = part(a, from, to);
            return partialAt(x, 110.0 * overtone) / partialAt(x, 110.0);
        };
        const auto plain = pluck({});
        CHECK(allFinite(plain));
        CHECK(rms(plain, 0.0, 0.09) < 1e-6);
        CHECK(peak(plain) < 1.0);
        CHECK(rms(plain, 0.15, 0.5) > 0.02);
        // In tune from the low E of a bass up.
        CHECK(pitchOf(plain, 0.2, 0.6, 60.0, 300.0) == doctest::Approx(110.0).epsilon(0.02));
        CHECK(pitchOf(pluck({}, 28), 0.2, 0.9, 25.0, 120.0) == doctest::Approx(41.2).epsilon(0.02));
        CHECK(pitchOf(pluck({}, 60), 0.2, 0.5, 120.0, 600.0) == doctest::Approx(261.63).epsilon(0.02));
        // It rings for seconds, loses its top as it goes, and stops when the key comes up.
        CHECK(rms(plain, 1.5, 1.8) > 0.1 * rms(plain, 0.2, 0.5));
        CHECK(share(plain, 5, 1.3, 1.7) < 0.6 * share(plain, 5, 0.15, 0.55));
        CHECK(rms(pluck({}, 45, 0.3), 0.9, 1.2) < 0.02 * rms(plain, 0.9, 1.2));
        CHECK(rms(pluck({{"decay", 0.4f}}), 1.2, 1.5) < 0.1 * rms(plain, 1.2, 1.5));
        // A pick is brighter than a finger, and so is a harder touch.
        const auto finger = pluck({{"pluck", 0.f}, {"pickup", 1.f}}), picked = pluck({{"pluck", 1.f}, {"pickup", 1.f}});
        // (One pluck's noise has more of some overtones than others, so the top is taken over several.)
        auto top = [&](const AudioData& a) {
            double sum = 0.0;
            for (int n = 7; n <= 14; ++n) sum += share(a, n, 0.11, 0.3);
            return sum;
        };
        CHECK(top(picked) > 2.0 * top(finger));
        CHECK(top(pluck({{"pickup", 1.f}}, 45, 1.8, 120)) > 1.3 * top(pluck({{"pickup", 1.f}}, 45, 1.8, 40)));
        CHECK(rms(pluck({}, 45, 1.8, 30), 0.15, 0.5) < 0.7 * rms(plain, 0.15, 0.5));
        // The pickup: by the neck every fourth overtone is missing and the note is deep; by the bridge
        // the fourth is there and the note itself is weaker.
        const auto neck = pluck({{"pickup", 0.f}, {"pluck", 0.6f}}), bridge = pluck({{"pickup", 1.f}, {"pluck", 0.6f}});
        CHECK(share(neck, 4) < 0.2 * share(bridge, 4));
        CHECK(partialAt(part(bridge, 0.15, 0.55), 110.0) < 0.6 * partialAt(part(neck, 0.15, 0.55), 110.0));
        // The tone knob takes the top off.
        CHECK(share(pluck({{"tone", 0.f}, {"pluck", 0.6f}}), 6) < 0.2 * share(pluck({{"tone", 1.f}, {"pluck", 0.6f}}), 6));
        // A palm on the strings: a short thud.
        const auto palmed = pluck({{"mute", 0.8f}});
        CHECK(rms(palmed, 0.11, 0.2) > 0.15 * rms(plain, 0.11, 0.2));
        CHECK(rms(palmed, 0.7, 1.0) < 0.05 * rms(plain, 0.7, 1.0));
        // The amp, pushed, holds the note up and adds overtones of its own.
        const auto clean = pluck({{"pickup", 0.f}, {"pluck", 0.f}}), driven = pluck({{"pickup", 0.f}, {"pluck", 0.f}, {"growl", 1.f}});
        CHECK(rms(driven, 1.3, 1.7) / rms(driven, 0.15, 0.4) > 1.5 * rms(clean, 1.3, 1.7) / rms(clean, 0.15, 0.4));
        CHECK(share(driven, 15, 0.6, 1.0) > 2.0 * share(clean, 15, 0.6, 1.0));
        CHECK(peak(driven) < 1.0);

        auto ref = render(*load("instruments/bassguitar.dsp").processor, 3.0, nullptr,
                          {{0.1, 0.55, 28, 100}, {0.6, 0.8, 28, 80}, {0.85, 1.3, 35, 100}, {1.35, 1.6, 40, 110}, {1.6, 2.8, 33, 100}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("bassguitar", ref.audio);
        checkSpeed("bass guitar", ref);
    }
    TEST_CASE("electric guitar: a steel string heard through a pickup, with a tone knob, a palm and some crunch") {
        auto m = load("instruments/electricguitar.dsp");
        CHECK(m.voices == 8);
        CHECK(m.processor->isInstrument());
        auto pluck = [](std::map<std::string, float> params, int key = 57, double held = 1.8, int velocity = 100) {
            if (!params.count("crunch")) params["crunch"] = 0.f;
            if (!params.count("tone")) params["tone"] = 1.f;
            return render(*load("instruments/electricguitar.dsp", std::move(params)).processor, 2.0, nullptr, {{0.1, 0.1 + held, key, velocity}}).audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        // How much of one overtone of the A at 220 Hz there is beside the note itself, between two times.
        auto share = [&](const AudioData& a, int overtone, double from = 0.15, double to = 0.55) {
            const auto x = part(a, from, to);
            return partialAt(x, 220.0 * overtone) / partialAt(x, 220.0);
        };
        const auto plain = pluck({});
        CHECK(allFinite(plain));
        CHECK(rms(plain, 0.0, 0.09) < 1e-6);
        CHECK(peak(plain) < 1.0);
        CHECK(rms(plain, 0.15, 0.5) > 0.02);
        // In tune from the low E of a guitar to the top of the neck.
        CHECK(pitchOf(plain, 0.2, 0.6, 100.0, 500.0) == doctest::Approx(220.0).epsilon(0.02));
        CHECK(pitchOf(pluck({}, 40), 0.2, 0.9, 50.0, 200.0) == doctest::Approx(82.41).epsilon(0.02));
        CHECK(pitchOf(pluck({}, 76), 0.2, 0.5, 300.0, 1500.0) == doctest::Approx(659.26).epsilon(0.02));
        // It rings for seconds, loses its top as it goes, and stops when the key comes up.
        CHECK(rms(plain, 1.5, 1.8) > 0.1 * rms(plain, 0.2, 0.5));
        CHECK(share(plain, 5, 1.3, 1.7) < 0.6 * share(plain, 5, 0.15, 0.55));
        CHECK(rms(pluck({}, 57, 0.3), 0.9, 1.2) < 0.02 * rms(plain, 0.9, 1.2));
        CHECK(rms(pluck({{"sustain", 0.4f}}), 1.2, 1.5) < 0.1 * rms(plain, 1.2, 1.5));
        // A pick is brighter than a thumb, and so is a harder touch.
        const auto finger = pluck({{"pick", 0.f}, {"pickup", 1.f}}), picked = pluck({{"pick", 1.f}, {"pickup", 1.f}});
        // (One pluck's noise has more of some overtones than others, so the top is taken over several.)
        auto top = [&](const AudioData& a) {
            double sum = 0.0;
            for (int n = 7; n <= 14; ++n) sum += share(a, n, 0.11, 0.3);
            return sum;
        };
        CHECK(top(picked) > 2.0 * top(finger));
        CHECK(top(pluck({{"pickup", 1.f}}, 57, 1.8, 120)) > 1.3 * top(pluck({{"pickup", 1.f}}, 57, 1.8, 40)));
        CHECK(rms(pluck({}, 57, 1.8, 30), 0.15, 0.5) < 0.7 * rms(plain, 0.15, 0.5));
        // The pickup: by the neck every fourth overtone is missing and the note is deep; by the bridge
        // the fourth is there and the note itself is weaker.
        const auto neck = pluck({{"pickup", 0.f}, {"pick", 0.6f}}), bridge = pluck({{"pickup", 1.f}, {"pick", 0.6f}});
        CHECK(share(neck, 4) < 0.2 * share(bridge, 4));
        CHECK(partialAt(part(bridge, 0.15, 0.55), 220.0) < 0.6 * partialAt(part(neck, 0.15, 0.55), 220.0));
        // The tone knob takes the top off.
        CHECK(share(pluck({{"tone", 0.f}, {"pick", 0.6f}}), 6) < 0.2 * share(pluck({{"tone", 1.f}, {"pick", 0.6f}}), 6));
        // A palm on the strings: a short chug.
        const auto palmed = pluck({{"mute", 0.8f}});
        CHECK(rms(palmed, 0.11, 0.2) > 0.15 * rms(plain, 0.11, 0.2));
        CHECK(rms(palmed, 0.7, 1.0) < 0.05 * rms(plain, 0.7, 1.0));
        // The amp, pushed, holds the note up and adds overtones of its own.
        const auto clean = pluck({{"pickup", 0.f}, {"pick", 0.f}}), driven = pluck({{"pickup", 0.f}, {"pick", 0.f}, {"crunch", 1.f}});
        CHECK(rms(driven, 1.3, 1.7) / rms(driven, 0.15, 0.4) > 1.5 * rms(clean, 1.3, 1.7) / rms(clean, 0.15, 0.4));
        CHECK(share(driven, 15, 0.6, 1.0) > 2.0 * share(clean, 15, 0.6, 1.0));
        CHECK(peak(driven) < 1.0);

        auto ref = render(*load("instruments/electricguitar.dsp").processor, 3.0, nullptr,
                          {{0.1, 0.9, 40, 100}, {0.13, 0.9, 47, 95}, {0.16, 0.9, 52, 95}, {0.19, 0.9, 56, 90}, {1.0, 1.3, 64, 110}, {1.3, 1.6, 67, 100}, {1.6, 2.8, 69, 110}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("electricguitar", ref.audio);
        checkSpeed("electric guitar (7 notes)", ref);
    }

    TEST_CASE("bass: one note at a time, the pitch slides between held notes, and the filter snaps shut") {
        auto m = load("instruments/bass.dsp", {{"sub", 0.f}, {"drive", 0.f}});
        CHECK(m.voices == 1);
        CHECK(m.processor->isInstrument());
        auto r = render(*m.processor, 2.0, nullptr, {{0.25, 1.0, 45, 110}});
        const auto& a = r.audio;
        CHECK(allFinite(a));
        CHECK(rms(a, 0.0, 0.24) < 1e-6);
        CHECK(pitchOf(a, 0.5, 0.9, 40, 500) == doctest::Approx(110.0).epsilon(0.02));
        CHECK(rms(a, 1.5, 2.0) < 1e-4);
        CHECK(peak(a) < 1.0);

        // How much of the sound sits above the note itself.
        auto bright = [](const AudioData& x, double from, double to) {
            const auto first = static_cast<size_t>(from * kRate);
            double hi = 0.0, all = 0.0, prev = first > 0 ? x.channels[0][first - 1] : 0.0;
            for (size_t i = first; i < static_cast<size_t>(to * kRate); ++i) {
                const double v = x.channels[0][i];
                hi += (v - prev) * (v - prev);
                all += v * v;
                prev = v;
            }
            return hi / std::max(all, 1e-12);
        };
        // The start of a note is brighter than what follows, and a hard note opens further than a soft one.
        CHECK(bright(a, 0.25, 0.28) > bright(a, 0.7, 0.9) * 3.0);
        auto soft = render(*load("instruments/bass.dsp", {{"sub", 0.f}, {"drive", 0.f}, {"accent", 1.f}}).processor, 1.0, nullptr, {{0.1, 0.9, 45, 20}});
        auto hard = render(*load("instruments/bass.dsp", {{"sub", 0.f}, {"drive", 0.f}, {"accent", 1.f}}).processor, 1.0, nullptr, {{0.1, 0.9, 45, 127}});
        CHECK(bright(hard.audio, 0.1, 0.2) > bright(soft.audio, 0.1, 0.2) * 1.5);
        CHECK(rms(hard.audio, 0.3, 0.8) > rms(soft.audio, 0.3, 0.8) * 2.0);
        // With no accent, velocity changes nothing.
        auto softFlat = render(*load("instruments/bass.dsp", {{"accent", 0.f}}).processor, 1.0, nullptr, {{0.1, 0.9, 45, 20}});
        auto hardFlat = render(*load("instruments/bass.dsp", {{"accent", 0.f}}).processor, 1.0, nullptr, {{0.1, 0.9, 45, 127}});
        CHECK(rms(hardFlat.audio, 0.3, 0.8) == doctest::Approx(rms(softFlat.audio, 0.3, 0.8)).epsilon(0.01));

        // A second note played over the first takes over: one pitch at a time. With a long
        // glide the pitch is still on its way a moment later; with none it is there at once.
        auto second = [&](float glide) {
            auto x = render(*load("instruments/bass.dsp", {{"sub", 0.f}, {"drive", 0.f}, {"glide", glide}, {"cutoff", 2000.f}, {"shape", 1.f}}).processor,
                            2.0, nullptr, {{0.1, 1.0, 45, 100}, {0.8, 1.9, 57, 100}});
            CHECK(allFinite(x.audio));
            return std::pair<double, double>{pitchOf(x.audio, 0.85, 0.95, 40, 500), pitchOf(x.audio, 1.5, 1.8, 40, 500)};
        };
        const auto jump = second(0.f), slid = second(0.6f);
        CHECK(jump.first == doctest::Approx(220.0).epsilon(0.02));
        CHECK(jump.second == doctest::Approx(220.0).epsilon(0.02));
        CHECK(slid.first > 115.0);
        CHECK(slid.first < 200.0);
        CHECK(slid.second == doctest::Approx(220.0).epsilon(0.02));
        // The first note's key coming up while the second is held does not stop the sound.
        auto over = render(*load("instruments/bass.dsp").processor, 2.0, nullptr, {{0.1, 1.0, 45, 100}, {0.8, 1.9, 57, 100}});
        CHECK(rms(over.audio, 1.2, 1.8) > 0.01);

        auto def = load("instruments/bass.dsp");
        auto d = render(*def.processor, 3.0, nullptr, {{0.25, 0.7, 33}, {0.75, 1.2, 45}, {1.1, 1.6, 40}, {1.75, 2.4, 36, 127}});
        CHECK(peak(d.audio) < 1.0);
        checkReference("bass", d.audio);
        checkSpeed("bass", d);
    }

    TEST_CASE("808 bass: a sine drops onto its note, rings for its decay, grows overtones when pushed and slides between held notes") {
        auto m = load("instruments/bass808.dsp");
        CHECK(m.voices == 1);
        CHECK(m.processor->isInstrument());
        auto play = [](std::map<std::string, float> p, double seconds = 2.0, double held = 1.8, int velocity = 110) {
            auto a = render(*load("instruments/bass808.dsp", std::move(p)).processor, seconds, nullptr, {{0.1, 0.1 + held, 33, velocity}}).audio;
            CHECK(allFinite(a));
            CHECK(peak(a) < 1.0);
            return a;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        // Clean: a pure sine on the note (an A at 55 Hz), nothing before it.
        const std::map<std::string, float> clean{{"drive", 0.f}, {"punch", 0.f}, {"drop", 0.f}};
        const auto pure = play(clean);
        CHECK(rms(pure, 0.0, 0.09) < 1e-6);
        CHECK(pitchOf(pure, 0.3, 0.9, 30, 300) == doctest::Approx(55.0).epsilon(0.01));
        const auto mid = part(pure, 0.2, 1.0);
        CHECK(partialAt(mid, 165.0) < 0.01 * partialAt(mid, 55.0));
        // The drop: it starts high and is on its note once the drop time is over.
        auto dropped = clean;
        dropped["drop"] = 24.f;
        dropped["drop time"] = 200.f;
        const auto d = play(dropped);
        CHECK(pitchOf(d, 0.1, 0.14, 30, 400) > 90.0);
        CHECK(pitchOf(d, 0.5, 1.0, 30, 300) == doctest::Approx(55.0).epsilon(0.01));
        // It rings for its decay while the key is held, and stops when the key comes up.
        auto brief = clean, lasting = clean;
        brief["decay"] = 0.3f;
        lasting["decay"] = 10.f;
        CHECK(rms(play(brief), 1.2, 1.6) < 0.01 * rms(play(lasting), 1.2, 1.6));
        CHECK(rms(play(lasting, 2.0, 0.4), 1.2, 1.6) < 0.01 * rms(play(lasting), 1.2, 1.6));
        // Pushed, the sine grows odd overtones and gets louder.
        auto pushed = clean;
        pushed["drive"] = 1.f;
        const auto loud = part(play(pushed), 0.2, 0.6), soft = part(pure, 0.2, 0.6);
        CHECK(partialAt(loud, 165.0) > 0.1 * partialAt(loud, 55.0));
        CHECK(rms(loud, 0.0, 0.4) > rms(soft, 0.0, 0.4));
        // Punch is a click at the very start and nothing after.
        auto clicked = clean;
        clicked["punch"] = 1.f;
        const auto c = play(clicked);
        auto rough = [](const AudioData& x, double from, double to) {
            double sum = 0.0;
            for (size_t i = static_cast<size_t>(from * kRate); i < static_cast<size_t>(to * kRate); ++i)
                sum += std::abs(double(x.channels[0][i]) - 2.0 * x.channels[0][i - 1] + x.channels[0][i - 2]);
            return sum;
        };
        CHECK(rough(c, 0.1, 0.105) > 5.0 * rough(pure, 0.1, 0.105));
        CHECK(rough(c, 0.3, 0.4) == doctest::Approx(rough(pure, 0.3, 0.4)).epsilon(0.05));
        // A soft touch is quieter.
        CHECK(rms(play(clean, 2.0, 1.8, 30), 0.2, 0.6) < 0.7 * rms(pure, 0.2, 0.6));
        // A second note over the first slides there with glide, and jumps without.
        auto second = [&](float glide) {
            auto set = clean;
            set["glide"] = glide;
            set["decay"] = 10.f;
            auto x = render(*load("instruments/bass808.dsp", set).processor, 2.0, nullptr, {{0.1, 1.0, 33, 100}, {0.8, 1.9, 45, 100}}).audio;
            return std::pair<double, double>{pitchOf(x, 0.84, 0.96, 30, 300), pitchOf(x, 1.5, 1.8, 30, 300)};
        };
        const auto jump = second(0.f), slid = second(0.4f);
        CHECK(jump.first == doctest::Approx(110.0).epsilon(0.02));
        CHECK(slid.first > 57.0);
        CHECK(slid.first < 100.0);
        CHECK(slid.second == doctest::Approx(110.0).epsilon(0.02));

        auto ref = render(*load("instruments/bass808.dsp").processor, 3.0, nullptr, {{0.1, 0.9, 33, 110}, {1.0, 1.4, 36, 100}, {1.5, 2.8, 31, 127}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 1.0);
        checkReference("bass808", ref.audio);
        checkSpeed("808 bass", ref);
    }

    TEST_CASE("drone: pure tones on the note that swell in slowly, wander when asked and never stand still") {
        const std::map<std::string, float> plain = {{"attack", 1.f}, {"release", 1.f}, {"harmonics", 0.f}, {"sub", 0.f}, {"drift", 0.f},
                                                    {"motion", 0.f}, {"air", 0.f}, {"width", 0.f}};
        auto m = load("instruments/drone.dsp", plain);
        CHECK(m.voices == 8);
        CHECK(m.processor->isInstrument());
        auto r = render(*m.processor, 4.0, nullptr, {{0.25, 2.5, 57, 100}});
        const auto& a = r.audio;
        CHECK(allFinite(a));
        CHECK(rms(a, 0.0, 0.24) < 1e-6);
        // Plain, it is one pure tone on the note, the same on both sides.
        CHECK(pitchOf(a, 1.5, 2.4) == doctest::Approx(220.0).epsilon(0.01));
        AudioData held = a;
        for (auto& ch : held.channels) ch.resize(static_cast<size_t>(2.5 * kRate));
        CHECK(partialAt(held, 440.0) < partialAt(held, 220.0) * 0.01);
        CHECK(rms(a, 1.5, 2.4, 1) == doctest::Approx(rms(a, 1.5, 2.4)).epsilon(0.001));
        // It swells in over the attack and goes over the release.
        CHECK(rms(a, 0.3, 0.4) < rms(a, 1.5, 2.4) * 0.25);
        CHECK(rms(a, 2.7, 2.9) > rms(a, 1.5, 2.4) * 0.3);
        CHECK(rms(a, 3.8, 4.0) < rms(a, 1.5, 2.4) * 0.02);

        auto with = [&](const std::string& id, float value) {
            auto set = plain;
            set[id] = value;
            auto x = render(*load("instruments/drone.dsp", set).processor, 2.5, nullptr, {{0.0, 2.5, 57, 100}});
            return x.audio;
        };
        const auto base = with("air", 0.f);
        // Harmonics adds the tones above; sub the octave below.
        const auto rich = with("harmonics", 1.f);
        CHECK(partialAt(rich, 440.0) > partialAt(rich, 220.0) * 0.3);
        CHECK(partialAt(rich, 660.0) > partialAt(rich, 220.0) * 0.2);
        const auto deep = with("sub", 1.f);
        CHECK(partialAt(deep, 110.0) > partialAt(deep, 220.0) * 0.5);
        CHECK(partialAt(base, 110.0) < partialAt(base, 220.0) * 0.01);
        // Drift moves the tone off the exact pitch; motion makes its level rise and fall.
        const auto loose = with("drift", 30.f);
        CHECK(partialAt(loose, 220.0) < partialAt(base, 220.0) * 0.8);
        double around = 0.0;
        for (double hz = 214.0; hz <= 226.0; hz += 0.5) around += std::pow(partialAt(loose, hz), 2.0);
        CHECK(std::sqrt(around) > partialAt(base, 220.0) * 0.5);
        const auto moving = with("motion", 1.f);
        CHECK(allFinite(moving));
        CHECK(rms(moving, 1.2, 2.4) < rms(base, 1.2, 2.4) * 0.95);
        // Air is noise around the note; width makes the sides differ.
        const auto airy = with("air", 1.f);
        CHECK(bandAt(airy, 300.0, 400.0) > bandAt(base, 300.0, 400.0) * 20.0);
        CHECK(bandAt(airy, 300.0, 400.0) > partialAt(base, 220.0) * 0.05);
        const auto wide = with("width", 1.f);
        double apart = 0.0;
        for (size_t i = wide.numFrames() / 2; i < wide.numFrames(); ++i) apart = std::max(apart, std::abs(double(wide.channels[0][i]) - wide.channels[1][i]));
        CHECK(apart > 0.01);

        // Eight notes at full tilt stay under full scale.
        std::vector<Note> chord;
        for (int key : {33, 40, 45, 52, 57, 60, 64, 69}) chord.push_back({0.0, 2.5, key, 127});
        auto big = render(*load("instruments/drone.dsp", {{"attack", 0.1f}, {"harmonics", 1.f}, {"sub", 1.f}, {"air", 1.f}, {"volume", 6.f}}).processor, 3.0, nullptr, chord);
        CHECK(allFinite(big.audio));
        CHECK(peak(big.audio) <= 1.0);
        checkSpeed("drone (8 voices)", big);

        auto ref = render(*load("instruments/drone.dsp", {{"attack", 0.3f}, {"release", 0.5f}}).processor, 3.0, nullptr,
                          {{0.1, 2.0, 45, 100}, {0.6, 2.0, 52, 90}, {1.1, 2.0, 57, 80}});
        checkReference("drone", ref.audio);
    }

    TEST_CASE("strings: notes swell in and linger, the ensemble spreads them, and chords stay under full scale") {
        auto m = load("instruments/strings.dsp", {{"ensemble", 0.f}, {"detune", 0.f}, {"octave", 0.f}});
        CHECK(m.voices == 12);
        CHECK(m.processor->isInstrument());
        auto r = render(*m.processor, 4.0, nullptr, {{0.25, 2.0, 69, 100}});
        const auto& a = r.audio;
        CHECK(allFinite(a));
        CHECK(rms(a, 0.0, 0.24) < 1e-6);
        CHECK(pitchOf(a, 1.0, 1.8) == doctest::Approx(440.0).epsilon(0.02));
        // It swells in over the attack and lingers over the release.
        CHECK(rms(a, 0.26, 0.31) < rms(a, 1.0, 1.8) * 0.3);
        CHECK(rms(a, 2.1, 2.3) > rms(a, 1.0, 1.8) * 0.3);
        CHECK(rms(a, 3.8, 4.0) < rms(a, 1.0, 1.8) * 0.01);
        // Plain, both sides are the same.
        auto sidesApart = [](const AudioData& x) {
            double d = 0.0;
            for (size_t i = x.numFrames() / 4; i < x.numFrames() / 2; ++i) d = std::max(d, std::abs(double(x.channels[0][i]) - x.channels[1][i]));
            return d;
        };
        CHECK(sidesApart(a) < 1e-6);
        auto wide = render(*load("instruments/strings.dsp").processor, 4.0, nullptr, {{0.25, 2.0, 69, 100}});
        CHECK(sidesApart(wide.audio) > 0.01);
        CHECK(pitchOf(wide.audio, 1.0, 1.8) == doctest::Approx(440.0).epsilon(0.03));

        // Brighter means more above the note.
        auto bright = [](float amount) {
            auto x = render(*load("instruments/strings.dsp", {{"brightness", amount}, {"ensemble", 0.f}}).processor, 2.0, nullptr, {{0.1, 1.9, 57, 100}});
            double hi = 0.0, all = 0.0, prev = 0.0;
            for (size_t i = static_cast<size_t>(1.0 * kRate); i < static_cast<size_t>(1.8 * kRate); ++i) {
                const double v = x.audio.channels[0][i];
                hi += (v - prev) * (v - prev);
                all += v * v;
                prev = v;
            }
            return hi / all;
        };
        CHECK(bright(1.f) > bright(0.f) * 5.0);

        // Ten notes at full tilt stay under full scale.
        std::vector<Note> chord;
        for (int key : {36, 43, 48, 52, 55, 60, 64, 67, 72, 76}) chord.push_back({0.1, 2.5, key, 127});
        auto big = render(*load("instruments/strings.dsp", {{"brightness", 1.f}, {"octave", 1.f}, {"volume", 6.f}}).processor, 3.0, nullptr, chord);
        CHECK(allFinite(big.audio));
        CHECK(peak(big.audio) <= 1.0);
        checkSpeed("strings (10 voices)", big);

        auto def = load("instruments/strings.dsp");
        auto d = render(*def.processor, 3.0, nullptr, {{0.25, 1.0, 45}, {1.2, 2.2, 60}, {1.2, 2.2, 64}, {1.2, 2.2, 67}});
        checkReference("strings", d.audio);
    }

    TEST_CASE("transient shaper: attack moves the start of a hit, sustain moves its tail, and at zero it leaves sound alone") {
        // Two drum-like hits: a tone that starts at once and dies away over a few hundred milliseconds.
        AudioData in;
        in.sampleRate = kRate;
        in.channels.assign(2, std::vector<float>(static_cast<size_t>(2.0 * kRate), 0.0f));
        for (size_t i = 0; i < in.numFrames(); ++i) {
            const double t = double(i) / kRate;
            double s = 0.0;
            for (double at : {0.2, 1.2})
                if (t >= at) s += 0.5 * std::exp(-(t - at) * 8.0) * std::sin(2 * std::numbers::pi * 180.0 * (t - at));
            in.channels[0][i] = in.channels[1][i] = static_cast<float>(s);
        }
        auto run = [&](std::map<std::string, float> params) { return render(*load("effects/transient.dsp", std::move(params)).processor, 2.0, &in).audio; };
        auto start = [](const AudioData& a) { return rms(a, 1.2, 1.22); };
        auto tail = [](const AudioData& a) { return rms(a, 1.45, 1.6); };

        auto same = run({});
        double worst = 0.0;
        for (size_t i = 0; i < in.numFrames(); ++i) worst = std::max(worst, std::abs(double(same.channels[0][i]) - in.channels[0][i]));
        CHECK(worst < 1e-5);

        auto punchy = run({{"attack", 12.f}});
        CHECK(start(punchy) > start(in) * 2.0);
        CHECK(tail(punchy) == doctest::Approx(tail(in)).epsilon(0.15));
        auto softer = run({{"attack", -12.f}});
        CHECK(start(softer) < start(in) * 0.6);
        CHECK(tail(softer) == doctest::Approx(tail(in)).epsilon(0.15));

        auto tight = run({{"sustain", -12.f}});
        CHECK(tail(tight) < tail(in) * 0.5);
        CHECK(start(tight) == doctest::Approx(start(in)).epsilon(0.15));
        auto ringing = run({{"sustain", 12.f}});
        CHECK(tail(ringing) > tail(in) * 1.8);

        // It works the same on a quiet hit as on a loud one.
        AudioData quiet = in;
        for (auto& ch : quiet.channels)
            for (auto& v : ch) v *= 0.05f;
        auto quietPunchy = render(*load("effects/transient.dsp", {{"attack", 12.f}}).processor, 2.0, &quiet).audio;
        CHECK(start(quietPunchy) / start(quiet) == doctest::Approx(start(punchy) / start(in)).epsilon(0.05));
        CHECK(allFinite(punchy));

        const auto p = phrase(2.0);
        auto ref = render(*load("effects/transient.dsp", {{"attack", 6.f}, {"sustain", -6.f}}).processor, 2.0, &p);
        CHECK(allFinite(ref.audio));
        checkReference("transient", ref.audio);
        checkSpeed("transient shaper", ref);
    }

    TEST_CASE("every bundled effect and instrument says what kind it is") {
        const std::map<std::string, std::set<std::string>> kindsOf{
            {"effects", {"Dynamics", "EQ and filter", "Distortion", "Delay and reverb", "Modulation", "Pitch and voice", "Performance", "Utility"}},
            {"instruments", {"Synth", "Keys", "Bass", "Pad", "Plucked", "Wind", "Bowed", "Percussion", "Sampler"}}};
        for (const auto& [folder, kinds] : kindsOf) {
            std::set<std::string> used;
            for (const auto& entry : fs::directory_iterator(fs::path(SIGNALBOX_MODULES_DIR) / folder)) {
                if (entry.path().extension() != ".dsp") continue;
                CAPTURE(entry.path().filename().string());
                std::ifstream f(entry.path());
                std::stringstream ss;
                ss << f.rdbuf();
                const std::string text = ss.str(), key = "declare category \"";
                const auto at = text.find(key);
                REQUIRE(at != std::string::npos);
                const std::string kind = text.substr(at + key.size(), text.find('"', at + key.size()) - at - key.size());
                CHECK(kinds.count(kind) == 1);
                used.insert(kind);
            }
            CHECK(used == kinds);
        }
    }

    TEST_CASE("the bundled instruments play about as loud as each other") {
        // One held note at a firm touch, and four at once. Swapping one instrument for another on a
        // track should not jump in level, and a chord should never reach the ceiling.
        for (const auto& entry : fs::directory_iterator(fs::path(SIGNALBOX_MODULES_DIR) / "instruments")) {
            if (entry.path().extension() != ".dsp") continue;
            const std::string name = entry.path().stem().string();
            // Drums play a different drum on each key, and the sampler has no sound until it is given one.
            if (name == "drums" || name == "sampler") continue;
            CAPTURE(name);
            std::ifstream f(entry.path());
            std::stringstream ss;
            ss << f.rdbuf();
            const int key = ss.str().find("declare category \"Bass\"") != std::string::npos ? 40 : 60;
            const std::string file = "instruments/" + name + ".dsp";
            const auto one = render(*load(file).processor, 5.0, nullptr, {{0.1, 4.5, key, 100}}).audio;
            const auto four = render(*load(file).processor, 5.0, nullptr,
                                     {{0.1, 4.5, key, 100}, {0.1, 4.5, key + 4, 100}, {0.1, 4.5, key + 7, 100}, {0.1, 4.5, key + 12, 100}}).audio;
            const double note = 20.0 * std::log10(peak(one) + 1e-9), chord = 20.0 * std::log10(peak(four) + 1e-9);
            CAPTURE(note);
            CAPTURE(chord);
            CHECK(note > -18.5);
            CHECK(note < -8.0);
            CHECK(chord < -1.0);
        }
    }

    TEST_CASE("the bundled effects keep about the level they are given") {
        // Putting an effect on a track at the settings it starts with should not
        // make the track jump: the same phrase comes out within about 5 dB of how
        // it went in. Vowel is a narrow filter by nature and may take more away.
        const auto in = phrase(4.0);
        const double given = rms(in, 0.0, 4.0);
        for (const auto& entry : fs::directory_iterator(fs::path(SIGNALBOX_MODULES_DIR) / "effects")) {
            if (entry.path().extension() != ".dsp") continue;
            const std::string name = entry.path().stem().string();
            if (name == "testtone") continue;  // it is there to make a sound of its own
            CAPTURE(name);
            const auto out = render(*load("effects/" + name + ".dsp").processor, 4.0, &in).audio;
            const double change = 20 * std::log10((rms(out, 0.0, 4.0) + 1e-9) / given);
            CAPTURE(change);
            CHECK(change < 5.0);
            CHECK(change > (name == "vowel" ? -18.0 : -5.0));
        }
    }

    TEST_CASE("kalimba: a round plucked tine with a short glassy chime, a knock on the box, caps that rattle and holes to cover") {
        auto m = load("instruments/kalimba.dsp");
        CHECK(m.voices == 10);
        CHECK(m.processor->isInstrument());
        auto pluck = [](std::map<std::string, float> params, int velocity = 100, int key = 69) {
            auto r = render(*load("instruments/kalimba.dsp", std::move(params)).processor, 2.0, nullptr, {{0.1, 1.9, key, velocity}});
            CHECK(allFinite(r.audio));
            CHECK(peak(r.audio) < 1.0);
            return r.audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        const auto a = pluck({});
        CHECK(rms(a, 0.0, 0.09) < 1e-6);
        CHECK(rms(a, 0.1, 0.3) > 0.02);
        CHECK(pitchOf(a, 0.3, 0.8) == doctest::Approx(440.0).epsilon(0.01));
        CHECK(pitchOf(pluck({}, 100, 57), 0.3, 0.8) == doctest::Approx(220.0).epsilon(0.01));
        // It dies away, and `ring` says how fast.
        CHECK(rms(a, 1.5, 1.8) < rms(a, 0.1, 0.3) * 0.05);
        CHECK(rms(pluck({{"ring", 4.f}}), 1.5, 1.8) > rms(a, 1.5, 1.8) * 10.0);
        // The chime sits at 6.27 times the note, not at a whole multiple, more of it
        // with a bright tine, and it is gone long before the note is.
        const double chime = 440.0 * 6.27;
        const std::map<std::string, float> bare{{"buzz", 0.f}, {"box", 0.f}};
        auto with = [&](std::map<std::string, float> more) {
            auto p = bare;
            for (const auto& [k, v] : more) p[k] = v;
            return p;
        };
        const auto plain = pluck(bare);
        const auto early = part(plain, 0.1, 0.16), later = part(plain, 0.5, 0.9);
        CHECK(partialAt(early, chime) > partialAt(early, 440.0) * 0.02);
        const auto settled = part(plain, 0.2, 0.6);
        CHECK(partialAt(settled, 880.0) < partialAt(settled, 440.0) * 0.02);
        CHECK(partialAt(later, chime) / partialAt(later, 440.0) < partialAt(early, chime) / partialAt(early, 440.0) * 0.05);
        const auto glassy = part(pluck(with({{"tine", 1.f}})), 0.1, 0.16), dull = part(pluck(with({{"tine", 0.f}})), 0.1, 0.16);
        CHECK(partialAt(glassy, chime) > partialAt(dull, chime) * 2.5);
        // The caps rattle high above the note while it is loud and stop as it fades.
        const auto capped = pluck(with({{"buzz", 1.f}, {"tine", 0.f}})), bareDull = pluck(with({{"tine", 0.f}}));
        CHECK(bandAt(part(capped, 0.12, 0.3), 3500.0, 8000.0) > bandAt(part(bareDull, 0.12, 0.3), 3500.0, 8000.0) * 5.0 + 1e-5);
        CHECK(bandAt(part(capped, 1.0, 1.3), 3500.0, 8000.0) < bandAt(part(capped, 0.12, 0.3), 3500.0, 8000.0) * 0.02);
        // The box: a knock low down as the thumb lets go, heard here under a high tine.
        const auto boxed = pluck({{"buzz", 0.f}, {"box", 1.f}}, 100, 96), unboxed = pluck({{"buzz", 0.f}, {"box", 0.f}}, 100, 96);
        CHECK(bandAt(part(boxed, 0.06, 0.14), 250.0, 420.0) > bandAt(part(unboxed, 0.06, 0.14), 250.0, 420.0) * 5.0 + 1e-5);
        // Covering the holes makes the note waver so many times a second.
        const auto wavered = pluck(with({{"waver", 5.f}}));
        double least = 10, most = 0;
        for (double t = 0.3; t < 0.7; t += 0.02) {
            const double ratio = rms(wavered, t, t + 0.02) / rms(plain, t, t + 0.02);
            least = std::min(least, ratio);
            most = std::max(most, ratio);
        }
        INFO("least " << least << ", most " << most);
        CHECK(least < 0.55);
        CHECK(most > 0.9);
        CHECK(most < 1.05);
        // A soft pluck is quieter than a hard one.
        CHECK(rms(pluck({}, 30), 0.1, 0.3) < rms(a, 0.1, 0.3) * 0.7);
        // The key comes up and the note stops.
        auto cut = render(*load("instruments/kalimba.dsp", {{"release", 0.02f}}).processor, 1.0, nullptr, {{0.1, 0.3, 69, 100}}).audio;
        CHECK(rms(cut, 0.5, 1.0) < 1e-4);
        // Nothing sounds when the instrument is loaded and no key has been played.
        auto idle = render(*load("instruments/kalimba.dsp").processor, 0.5, nullptr, {}).audio;
        CHECK(peak(idle) < 1e-6);

        auto ref = render(*load("instruments/kalimba.dsp", {{"buzz", 0.4f}}).processor, 2.0, nullptr, {{0.1, 0.8, 60, 100}, {0.5, 1.2, 67, 90}, {0.9, 1.8, 76, 110}});
        CHECK(peak(ref.audio) < 0.98);
        checkReference("kalimba", ref.audio);
        checkSpeed("kalimba", ref);
    }

    TEST_CASE("sax: an edgy reed tone shaped by the horn, that scoops into notes, growls, breathes and takes a vibrato") {
        auto m = load("instruments/sax.dsp");
        CHECK(m.voices == 4);
        CHECK(m.processor->isInstrument());
        const std::map<std::string, float> plainSettings{{"vibrato", 0.f}, {"growl", 0.f}, {"breath", 0.f}, {"scoop", 0.f}};
        auto blow = [&](std::map<std::string, float> more, int velocity = 100, int key = 69) {
            auto p = plainSettings;
            for (const auto& [k, v] : more) p[k] = v;
            auto r = render(*load("instruments/sax.dsp", std::move(p)).processor, 2.0, nullptr, {{0.1, 1.6, key, velocity}});
            CHECK(allFinite(r.audio));
            CHECK(peak(r.audio) < 1.0);
            return r.audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        const auto a = blow({});
        CHECK(rms(a, 0.0, 0.09) < 1e-6);
        CHECK(rms(a, 0.5, 1.5) > 0.02);
        CHECK(pitchOf(a, 0.5, 1.5) == doctest::Approx(440.0).epsilon(0.005));
        CHECK(pitchOf(blow({}, 100, 45), 0.5, 1.5) == doctest::Approx(110.0).epsilon(0.005));
        // A reed on a cone has every partial, the even ones too.
        const auto steady = part(a, 0.4, 1.6);
        CHECK(partialAt(steady, 880.0) > partialAt(steady, 440.0) * 0.1);
        CHECK(partialAt(steady, 1320.0) > partialAt(steady, 440.0) * 0.05);
        // Driven harder the tone is edgier, and so is a hard note beside a soft one.
        auto edge = [&](const AudioData& x) { return bandAt(part(x, 0.4, 1.6), 3000.0, 9000.0) / partialAt(part(x, 0.4, 1.6), 440.0); };
        CHECK(edge(blow({{"bright", 1.f}})) > edge(blow({{"bright", 0.f}})) * 3.0);
        CHECK(edge(blow({}, 127)) > edge(blow({}, 30)) * 1.3);
        CHECK(rms(blow({}, 30), 0.5, 1.5) < rms(a, 0.5, 1.5) * 0.7);
        // The horn: a baritone's body sits lower than a soprano's, so the same low note has
        // less up high from it.
        auto high = [&](float horn) {
            const auto x = part(blow({{"horn", horn}}, 100, 57), 0.4, 1.6);
            return bandAt(x, 1500.0, 4500.0) / bandAt(x, 200.0, 700.0);
        };
        CHECK(high(0.f) > high(1.f) * 1.3);
        CHECK(high(1.f) > high(2.f) * 1.15);
        CHECK(high(2.f) > high(3.f) * 1.15);
        // Scoop: the note starts under its pitch and is in tune a little later.
        const auto scooped = blow({{"scoop", 1.f}});
        CHECK(pitchOf(scooped, 0.11, 0.16) < 440.0 * 0.985);
        CHECK(pitchOf(a, 0.11, 0.16) == doctest::Approx(440.0).epsilon(0.005));
        CHECK(pitchOf(scooped, 0.6, 1.5) == doctest::Approx(440.0).epsilon(0.005));
        // Growl roughens the tone: sound appears between the partials.
        auto between = [&](const AudioData& x) { return bandAt(part(x, 0.4, 1.6), 480.0, 840.0); };
        CHECK(between(blow({{"growl", 1.f}})) > between(a) * 5.0);
        // Breath puts air there too, and more as the note starts.
        const auto airy = blow({{"breath", 1.f}});
        auto air = [&](const AudioData& x, double from, double to) { return bandAt(part(x, from, to), 1400.0, 1680.0); };
        CHECK(air(airy, 0.4, 1.6) > air(a, 0.4, 1.6) * 3.0);
        CHECK(air(airy, 0.1, 0.22) > air(airy, 1.0, 1.6) * 1.25);
        // Vibrato comes in on a held note after `wait`: the pitch moves late in the note and not early.
        const auto shaken = blow({{"vibrato", 1.f}, {"wait", 0.4f}});
        auto spread = [&](const AudioData& x, double from, double to) {
            double lo = 1e9, hi = 0;
            for (double t = from; t + 0.05 <= to; t += 0.025) {
                const double p = pitchOf(x, t, t + 0.05);
                lo = std::min(lo, p);
                hi = std::max(hi, p);
            }
            return hi / lo;
        };
        CHECK(spread(shaken, 0.15, 0.3) < 1.006);
        CHECK(spread(shaken, 1.0, 1.5) > 1.015);
        CHECK(spread(a, 1.0, 1.5) < 1.004);
        // The key comes up and the note stops.
        CHECK(rms(a, 1.9, 2.0) < 1e-4);

        auto ref = render(*load("instruments/sax.dsp").processor, 3.0, nullptr, {{0.1, 0.9, 58, 100}, {0.9, 1.3, 61, 80}, {1.3, 2.6, 65, 115}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("sax", ref.audio);
        checkSpeed("sax", ref);
    }

    TEST_CASE("hand drum: a skin tuned to each key that rings, slaps when hit hard, mutes under a hand and bends") {
        auto m = load("instruments/handdrum.dsp");
        CHECK(m.voices == 8);
        CHECK(m.processor->isInstrument());
        auto hit = [](std::map<std::string, float> params, int velocity = 80, int key = 57) {
            if (!params.count("bend")) params["bend"] = 0.f;
            auto r = render(*load("instruments/handdrum.dsp", std::move(params)).processor, 2.0, nullptr, {{0.1, 1.9, key, velocity}});
            CHECK(allFinite(r.audio));
            CHECK(peak(r.audio) < 1.0);
            return r.audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        const auto a = hit({});
        CHECK(rms(a, 0.0, 0.09) < 1e-6);
        CHECK(rms(a, 0.1, 0.2) > 0.02);
        CHECK(pitchOf(a, 0.15, 0.4) == doctest::Approx(220.0).epsilon(0.01));
        CHECK(pitchOf(hit({{"tone", 0.f}}, 80, 69), 0.12, 0.3) == doctest::Approx(440.0).epsilon(0.01));
        // It rings and dies away; `ring` says how long, and a bongo is shorter than a conga.
        CHECK(rms(a, 1.0, 1.3) < rms(a, 0.1, 0.2) * 0.02);
        CHECK(rms(hit({{"ring", 2.f}}), 0.6, 0.9) > rms(a, 0.6, 0.9) * 5.0);
        CHECK(rms(hit({{"drum", 1.f}}), 0.3, 0.5) < rms(a, 0.3, 0.5) * 0.5);
        // A conga's skin has a pitch 1.59 times the note and none at twice it; a tabla's are whole multiples.
        const auto conga = part(hit({{"tone", 1.f}}), 0.1, 0.3), tabla = part(hit({{"drum", 3.f}, {"tone", 1.f}}), 0.1, 0.3);
        CHECK(partialAt(conga, 220.0 * 1.59) > partialAt(conga, 220.0) * 0.1);
        CHECK(partialAt(conga, 440.0) < partialAt(conga, 220.0 * 1.59) * 0.3);
        CHECK(partialAt(tabla, 440.0) > partialAt(tabla, 220.0) * 0.1);
        CHECK(partialAt(tabla, 220.0 * 1.59) < partialAt(tabla, 440.0) * 0.3);
        // The middle of the head is round, the edge has more above the note.
        const auto middle = part(hit({{"tone", 0.f}}), 0.1, 0.3);
        CHECK(partialAt(conga, 220.0 * 1.59) / partialAt(conga, 220.0) > partialAt(middle, 220.0 * 1.59) / partialAt(middle, 220.0) * 3.0);
        // A hard hit slaps: a crack high up as it lands, which a soft hit and `slap` 0 do not have.
        auto crack = [&](const AudioData& x) { return bandAt(part(x, 0.06, 0.14), 2500.0, 6000.0); };
        CHECK(crack(hit({{"slap", 1.f}}, 127)) > crack(hit({{"slap", 0.f}}, 127)) * 4.0);
        CHECK(crack(hit({{"slap", 1.f}}, 60)) < crack(hit({{"slap", 0.f}}, 60)) * 1.5);
        // A hand on the head cuts the ring short.
        CHECK(rms(hit({{"mute", 1.f}}), 0.25, 0.4) < rms(a, 0.25, 0.4) * 0.1);
        // Bend: the pitch starts high and comes down to the note.
        const auto bent = hit({{"bend", 1.f}, {"ring", 2.f}, {"tone", 0.f}});
        CHECK(pitchOf(bent, 0.1, 0.16) > 220.0 * 1.04);
        CHECK(pitchOf(bent, 0.4, 0.8) == doctest::Approx(220.0).epsilon(0.01));
        // A soft hit is quieter than a hard one.
        CHECK(rms(hit({}, 30), 0.1, 0.2) < rms(a, 0.1, 0.2) * 0.75);
        // The key comes up and the note stops; nothing sounds before a key is played.
        auto cut = render(*load("instruments/handdrum.dsp", {{"release", 0.02f}, {"ring", 3.f}}).processor, 1.0, nullptr, {{0.1, 0.2, 57, 100}}).audio;
        CHECK(rms(cut, 0.4, 1.0) < 1e-4);
        CHECK(peak(render(*load("instruments/handdrum.dsp").processor, 0.5, nullptr, {}).audio) < 1e-6);

        auto ref = render(*load("instruments/handdrum.dsp").processor, 2.0, nullptr, {{0.1, 0.3, 57, 90}, {0.35, 0.5, 60, 60}, {0.6, 0.8, 57, 127}, {0.85, 1.0, 62, 100}, {1.1, 1.6, 55, 110}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("handdrum", ref.audio);
        checkSpeed("hand drum", ref);
    }

    TEST_CASE("test tone: a tone, noises as strong as it, a sweep that climbs, on the side asked for, with or without the track's sound") {
        const auto silence = sine(100.0, 6.0, 0.0);
        auto made = [&](std::map<std::string, float> p, const AudioData* in = nullptr) {
            auto a = render(*load("effects/testtone.dsp", std::move(p)).processor, 6.0, in ? in : &silence).audio;
            CHECK(allFinite(a));
            CHECK(peak(a) < 1.0);
            return a;
        };
        // The tone is at `pitch` and peaks at `level`: -18 dB is 0.126.
        const auto tone = made({});
        CHECK(pitchOf(tone, 1.0, 2.0, 50, 4000) == doctest::Approx(1000.0).epsilon(0.002));
        CHECK(peak(tone) == doctest::Approx(0.1259).epsilon(0.01));
        CHECK(rms(tone, 1.0, 5.0, 0) == doctest::Approx(rms(tone, 1.0, 5.0, 1)).epsilon(0.001));
        CHECK(pitchOf(made({{"pitch", 440.f}}), 1.0, 2.0) == doctest::Approx(440.0).epsilon(0.002));
        CHECK(peak(made({{"level", -12.f}})) == doctest::Approx(0.2512).epsilon(0.01));
        // The noises are as strong as the tone, so changing the sound does not jump.
        const auto pink = made({{"sound", 1.f}}), white = made({{"sound", 2.f}});
        CHECK(rms(pink, 1.0, 6.0) == doctest::Approx(rms(tone, 1.0, 6.0)).epsilon(0.12));
        CHECK(rms(white, 1.0, 6.0) == doctest::Approx(rms(tone, 1.0, 6.0)).epsilon(0.03));
        // White noise has as much in every stretch of pitch, so ten times more from 2 to 20 kHz than
        // from 200 Hz to 2 kHz; pink has as much in every octave, so about the same in both.
        CHECK(bandAt(white, 2000.0, 20000.0) > bandAt(white, 200.0, 2000.0) * 2.5);
        CHECK(bandAt(pink, 2000.0, 20000.0) < bandAt(pink, 200.0, 2000.0) * 1.4);
        CHECK(bandAt(pink, 2000.0, 20000.0) > bandAt(pink, 200.0, 2000.0) * 0.6);
        // The sweep climbs ten octaves in `sweep` seconds: with 6 s, 200 Hz after 2 s and 2 kHz after 4.
        const auto swept = made({{"sound", 3.f}, {"sweep", 6.f}});
        CHECK(pitchOf(swept, 1.95, 2.05, 100, 400) == doctest::Approx(200.0).epsilon(0.06));
        CHECK(pitchOf(swept, 3.99, 4.01, 500, 8000) == doctest::Approx(2000.0).epsilon(0.05));
        CHECK(peak(swept) == doctest::Approx(0.1259).epsilon(0.01));
        // Sides: left only, right only, and taking turns a second each.
        const auto left = made({{"side", 1.f}}), right = made({{"side", 2.f}}), turns = made({{"side", 3.f}});
        CHECK(rms(left, 1.0, 5.0, 0) > 0.08);
        CHECK(rms(left, 1.0, 5.0, 1) < 1e-4);
        CHECK(rms(right, 1.0, 5.0, 0) < 1e-4);
        CHECK(rms(right, 1.0, 5.0, 1) > 0.08);
        CHECK(rms(turns, 2.2, 2.8, 0) > 0.08);
        CHECK(rms(turns, 2.2, 2.8, 1) < 1e-3);
        CHECK(rms(turns, 3.2, 3.8, 0) < 1e-3);
        CHECK(rms(turns, 3.2, 3.8, 1) > 0.08);
        // Through: the track's own sound passes as well, or only the test sound is heard.
        const auto played = sine(220.0, 6.0, 0.3);
        const auto with = made({}, &played), without = made({{"through", 0.f}}, &played);
        CHECK(partialAt(with, 220.0) > 0.1);
        CHECK(partialAt(without, 220.0) < 1e-4);
        CHECK(partialAt(without, 1000.0) == doctest::Approx(partialAt(with, 1000.0)).epsilon(0.01));

        const auto ph = phrase(3.0);
        auto ref = render(*load("effects/testtone.dsp", {{"sound", 3.f}, {"sweep", 3.f}}).processor, 3.0, &ph);
        CHECK(peak(ref.audio) < 0.98);
        checkReference("testtone", ref.audio);
        checkSpeed("test tone", ref);
    }

    TEST_CASE("pipe organ: each stop is a rank with its own voice at its own pitch, notes hold, and the church rings on") {
        // The level of one pure tone in a stretch of the left side.
        auto partial = [](const AudioData& a, double hz, double from = 0.6, double to = 1.6) {
            double re = 0.0, im = 0.0;
            const auto first = static_cast<size_t>(from * kRate), last = static_cast<size_t>(to * kRate);
            for (size_t i = first; i < last; ++i) {
                const double w = 2 * std::numbers::pi * hz * double(i) / kRate;
                re += a.channels[0][i] * std::cos(w);
                im += a.channels[0][i] * std::sin(w);
            }
            return 2.0 * std::sqrt(re * re + im * im) / double(last - first);
        };
        const std::map<std::string, float> bare = {{"principal 8", 0.f}, {"flute 8", 0.f}, {"octave 4", 0.f}, {"fifteenth 2", 0.f}, {"chiff", 0.f}, {"space", 0.f}};
        auto play = [&](std::map<std::string, float> more, int velocity = 100) {
            auto all = bare;
            for (const auto& [k, v] : more) all[k] = v;
            auto r = render(*load("instruments/pipeorgan.dsp", std::move(all)).processor, 3.0, nullptr, {{0.25, 2.0, 69, velocity}});
            CHECK(allFinite(r.audio));
            CHECK(peak(r.audio) < 1.0);
            return r.audio;
        };
        auto m = load("instruments/pipeorgan.dsp");
        CHECK(m.voices == 12);
        CHECK(m.processor->isInstrument());
        // The principal sounds the note with the partials of an open pipe above it. It holds
        // steady, stops when the key comes up, and does not care how hard the key is pressed.
        const auto p = play({{"principal 8", 1.f}});
        CHECK(rms(p, 0.0, 0.24) < 1e-6);
        CHECK(pitchOf(p, 0.6, 1.2) == doctest::Approx(440.0).epsilon(0.005));
        CHECK(rms(p, 1.6, 1.9) == doctest::Approx(rms(p, 0.5, 0.8)).epsilon(0.01));
        CHECK(rms(p, 2.4, 3.0) < 1e-4);
        CHECK(partial(p, 880.0) > partial(p, 440.0) * 0.3);
        CHECK(partial(p, 220.0) < partial(p, 440.0) * 0.01);
        CHECK(rms(play({{"principal 8", 1.f}}, 30), 0.6, 1.6) == doctest::Approx(rms(play({{"principal 8", 1.f}}, 127), 0.6, 1.6)).epsilon(0.01));
        // The flute is nearly pure.
        const auto fl = play({{"flute 8", 1.f}});
        CHECK(partial(fl, 880.0) < partial(fl, 440.0) * 0.08);
        // The sub is an octave below, a stopped pipe: its third partial and nearly no second.
        const auto sub = play({{"sub 16", 1.f}});
        CHECK(partial(sub, 220.0) > 0.01);
        CHECK(partial(sub, 660.0) > partial(sub, 220.0) * 0.2);
        CHECK(partial(sub, 440.0) < partial(sub, 220.0) * 0.02);
        // The octave is an octave above and the fifteenth two.
        const auto oct = play({{"octave 4", 1.f}}), fif = play({{"fifteenth 2", 1.f}});
        CHECK(partial(oct, 880.0) > 0.01);
        CHECK(partial(oct, 440.0) < partial(oct, 880.0) * 0.01);
        CHECK(partial(fif, 1760.0) > 0.005);
        CHECK(partial(fif, 880.0) < partial(fif, 1760.0) * 0.01);
        // The mixture's three ranks: a twelfth above the octave, two octaves above the note, and a fifth above that.
        const auto mix = play({{"mixture", 1.f}});
        CHECK(partial(mix, 2640.0) > 0.003);
        CHECK(partial(mix, 3520.0) > 0.003);
        CHECK(partial(mix, 5280.0) > 0.002);
        CHECK(partial(mix, 440.0) < partial(mix, 2640.0) * 0.01);
        // The trumpet is a reed: far more high up than the principal has.
        const auto reed = play({{"trumpet 8", 1.f}});
        CHECK(partial(reed, 3080.0) > partial(reed, 440.0) * 0.2);
        CHECK(partial(p, 3080.0) < partial(p, 440.0) * 0.01);
        // More stops are louder, but two stops are not twice one.
        const double one = rms(p, 0.6, 1.6), two = rms(play({{"principal 8", 1.f}, {"trumpet 8", 1.f}}), 0.6, 1.6);
        CHECK(two > one * 1.1);
        CHECK(two < one * 2.0);
        // Chiff: a puff of wind between the partials as the pipe speaks, gone once it sounds.
        auto between = [&](const AudioData& x, double from, double to) {
            AudioData cut;
            cut.sampleRate = x.sampleRate;
            for (const auto& ch : x.channels) cut.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return bandAt(cut, 1420.0, 1660.0);
        };
        const auto puffed = play({{"principal 8", 1.f}, {"chiff", 1.f}});
        CHECK(between(puffed, 0.2, 0.3) > between(p, 0.2, 0.3) * 3.0);
        CHECK(between(puffed, 1.0, 1.6) < between(puffed, 0.2, 0.3) * 0.1);
        // The tremulant shakes the level about five and a half times a second.
        auto wavers = [&](const AudioData& x) {
            double lo = 1e9, hi = 0;
            for (double t = 0.6; t < 1.6; t += 0.02) {
                lo = std::min(lo, rms(x, t, t + 0.02));
                hi = std::max(hi, rms(x, t, t + 0.02));
            }
            return hi / lo;
        };
        CHECK(wavers(p) < 1.03);
        CHECK(wavers(play({{"principal 8", 1.f}, {"tremulant", 1.f}})) > 1.15);
        // The church rings on after the key comes up, and its two sides differ.
        const auto church = play({{"principal 8", 1.f}, {"space", 1.f}});
        CHECK(rms(church, 2.4, 3.0) > 1e-3);
        double apart = 0;
        for (size_t i = static_cast<size_t>(2.4 * kRate); i < static_cast<size_t>(3.0 * kRate); ++i) apart += std::abs(double(church.channels[0][i]) - church.channels[1][i]);
        CHECK(apart > 1.0);

        auto ref = render(*load("instruments/pipeorgan.dsp", {{"trumpet 8", 0.4f}, {"sub 16", 0.4f}}).processor, 3.0, nullptr, {{0.1, 1.4, 48, 100}, {0.1, 1.0, 60, 100}, {0.5, 1.4, 64, 100}, {0.9, 2.0, 67, 100}, {1.4, 2.2, 72, 100}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("pipeorgan", ref.audio);
        checkSpeed("pipe organ", ref);
    }

    TEST_CASE("glass: a nearly pure note that swells in, wavers between the sides, hisses under the finger, can be tapped and rings on") {
        auto m = load("instruments/glass.dsp");
        CHECK(m.voices == 8);
        CHECK(m.processor->isInstrument());
        const std::map<std::string, float> still{{"shimmer", 0.f}, {"rub", 0.f}, {"strike", 0.f}, {"swell", 0.05f}, {"ring", 0.1f}};
        auto sing = [&](std::map<std::string, float> more, int velocity = 100) {
            auto p = still;
            for (const auto& [k, v] : more) p[k] = v;
            auto r = render(*load("instruments/glass.dsp", std::move(p)).processor, 4.0, nullptr, {{0.1, 2.0, 69, velocity}});
            CHECK(allFinite(r.audio));
            CHECK(peak(r.audio) < 1.0);
            return r.audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        const auto a = sing({});
        CHECK(rms(a, 0.0, 0.09) < 1e-6);
        CHECK(rms(a, 0.5, 1.5) > 0.02);
        CHECK(pitchOf(a, 0.5, 1.5) == doctest::Approx(440.0).epsilon(0.005));
        // It holds while the finger is on it. Nearly pure: a little at 2.32 times the note, more
        // with `bright`, and nothing at twice the note.
        CHECK(rms(a, 1.5, 1.9) == doctest::Approx(rms(a, 0.6, 1.0)).epsilon(0.02));
        const auto steady = part(a, 0.4, 2.0), brighter = part(sing({{"bright", 1.f}}), 0.4, 2.0);
        CHECK(partialAt(steady, 440.0 * 2.32) > partialAt(steady, 440.0) * 0.03);
        CHECK(partialAt(steady, 440.0 * 2.32) < partialAt(steady, 440.0) * 0.15);
        CHECK(partialAt(brighter, 440.0 * 2.32) > partialAt(steady, 440.0 * 2.32) * 2.5);
        CHECK(partialAt(steady, 880.0) < partialAt(steady, 440.0) * 0.01);
        // Swell: the note comes in slowly under the finger.
        const auto slow = sing({{"swell", 2.f}});
        CHECK(rms(slow, 0.1, 0.3) < rms(a, 0.1, 0.3) * 0.2);
        CHECK(rms(slow, 1.7, 2.0) > rms(slow, 0.1, 0.3) * 4.0);
        // Ring: it sings on after the key comes up.
        CHECK(rms(a, 2.6, 3.0) < 1e-4);
        CHECK(rms(sing({{"ring", 6.f}}), 2.6, 3.0) > rms(a, 1.5, 1.9) * 0.3);
        // Shimmer: the two sides are a hair apart in pitch, so together they come and go.
        auto beats = [&](const AudioData& x) {
            double lo = 1e9, hi = 0;
            for (double t = 0.6; t < 1.9; t += 0.02) {
                double sum = 0;
                for (size_t i = static_cast<size_t>(t * kRate); i < static_cast<size_t>((t + 0.02) * kRate); ++i) {
                    const double both = double(x.channels[0][i]) + x.channels[1][i];
                    sum += both * both;
                }
                lo = std::min(lo, sum);
                hi = std::max(hi, sum);
            }
            return hi / (lo + 1e-12);
        };
        CHECK(beats(a) < 1.1);
        CHECK(beats(sing({{"shimmer", 1.f}})) > 10.0);
        // Rub: the finger's hiss sits around the note's octave, where the glass itself has nothing.
        auto hiss = [&](const AudioData& x) { return bandAt(part(x, 0.4, 2.0), 800.0, 960.0); };
        CHECK(hiss(sing({{"rub", 1.f}})) > hiss(a) * 5.0 + 1e-5);
        // Strike: a tap sets the glass ringing at once, even where the finger is slow.
        const auto tapped = sing({{"swell", 2.f}, {"strike", 1.f}, {"ring", 2.f}});
        CHECK(rms(tapped, 0.1, 0.2) > rms(slow, 0.1, 0.2) * 5.0);
        // A soft touch is quieter.
        CHECK(rms(sing({}, 30), 0.5, 1.5) < rms(a, 0.5, 1.5) * 0.75);
        // Nothing sounds before a key is played.
        CHECK(peak(render(*load("instruments/glass.dsp").processor, 0.5, nullptr, {}).audio) < 1e-6);

        auto ref = render(*load("instruments/glass.dsp").processor, 4.0, nullptr, {{0.1, 1.5, 60, 100}, {0.6, 2.0, 67, 80}, {1.2, 2.5, 72, 110}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("glass", ref.audio);
        checkSpeed("glass", ref);
    }

    TEST_CASE("mid side: the middle and the sides of a stereo sound are set apart, each by itself") {
        // 500 Hz in the middle; 150 Hz and 8 kHz on the sides (opposite on the left and the right).
        auto in = sine(500.0, 2.0, 0.3);
        const auto low = sine(150.0, 2.0, 0.2), high = sine(8000.0, 2.0, 0.1);
        for (size_t i = 0; i < in.channels[0].size(); ++i) {
            in.channels[0][i] += low.channels[0][i] + high.channels[0][i];
            in.channels[1][i] -= low.channels[0][i] + high.channels[0][i];
        }
        struct Parts { double mid, sideLow, sideHigh, midLeak; AudioData audio; };
        auto through = [&](std::map<std::string, float> p) {
            auto a = render(*load("effects/midside.dsp", std::move(p)).processor, 2.0, &in).audio;
            CHECK(allFinite(a));
            AudioData m = a, s = a;
            for (size_t i = 0; i < a.channels[0].size(); ++i) {
                m.channels[0][i] = 0.5f * (a.channels[0][i] + a.channels[1][i]);
                s.channels[0][i] = 0.5f * (a.channels[0][i] - a.channels[1][i]);
            }
            return Parts{partialAt(m, 500.0), partialAt(s, 150.0), partialAt(s, 8000.0), partialAt(m, 150.0), a};
        };
        // With nothing turned, the sound comes out exactly as it went in.
        const auto plain = through({});
        double off = 0;
        for (size_t i = 0; i < in.channels[0].size(); ++i) off = std::max(off, std::abs(double(plain.audio.channels[0][i]) - in.channels[0][i]));
        CHECK(off < 1e-5);
        CHECK(plain.mid == doctest::Approx(0.3).epsilon(0.01));
        CHECK(plain.sideLow == doctest::Approx(0.2).epsilon(0.01));
        CHECK(plain.sideHigh == doctest::Approx(0.1).epsilon(0.01));
        // The middle and the sides have their own levels.
        const auto midDown = through({{"mid", -6.f}});
        CHECK(midDown.mid == doctest::Approx(plain.mid * 0.501).epsilon(0.01));
        CHECK(midDown.sideLow == doctest::Approx(plain.sideLow).epsilon(0.01));
        const auto sideUp = through({{"side", 6.f}});
        CHECK(sideUp.sideLow == doctest::Approx(plain.sideLow * 1.995).epsilon(0.01));
        CHECK(sideUp.mid == doctest::Approx(plain.mid).epsilon(0.01));
        // The low cut clears the lows out of the sides and leaves their top and the middle alone.
        const auto cut = through({{"side low cut", 600.f}});
        CHECK(cut.sideLow < plain.sideLow * 0.1);
        CHECK(cut.sideHigh == doctest::Approx(plain.sideHigh).epsilon(0.02));
        CHECK(cut.mid == doctest::Approx(plain.mid).epsilon(0.01));
        // Air lifts the top of the sides only.
        const auto airy = through({{"side air", 12.f}});
        CHECK(airy.sideHigh > plain.sideHigh * 3.0);
        CHECK(airy.sideLow == doctest::Approx(plain.sideLow).epsilon(0.03));
        CHECK(airy.mid == doctest::Approx(plain.mid).epsilon(0.01));
        CHECK(through({{"side air", -12.f}}).sideHigh < plain.sideHigh * 0.5);
        // Listening to the middle alone, or to the sides alone in both ears.
        const auto onlyMid = through({{"listen", 1.f}});
        CHECK(onlyMid.mid == doctest::Approx(plain.mid).epsilon(0.01));
        CHECK(onlyMid.sideLow < 1e-4);
        CHECK(onlyMid.midLeak < 1e-4);
        const auto onlySides = through({{"listen", 2.f}});
        CHECK(onlySides.mid < 1e-4);
        CHECK(onlySides.midLeak == doctest::Approx(0.2).epsilon(0.01));
        CHECK(onlySides.sideLow < 1e-4);

        auto ref = render(*load("effects/midside.dsp", {{"mid", -3.f}, {"side", 4.f}, {"side low cut", 200.f}, {"side air", 5.f}}).processor, 2.0, &in);
        CHECK(peak(ref.audio) < 0.98);
        checkReference("midside", ref.audio);
        checkSpeed("mid side", ref);
    }

    TEST_CASE("dj filter: one knob that takes the highs away to the left, the lows away to the right, and nothing in the middle") {
        const auto lowTone = sine(200.0, 2.0, 0.4), highTone = sine(5000.0, 2.0, 0.4);
        auto through = [&](const AudioData& in, std::map<std::string, float> p) {
            auto a = render(*load("effects/djfilter.dsp", std::move(p)).processor, 2.0, &in).audio;
            CHECK(allFinite(a));
            return rms(a, 1.0, 2.0);
        };
        const double full = rms(lowTone, 1.0, 2.0);
        // In the middle the sound passes exactly as it came.
        auto untouched = render(*load("effects/djfilter.dsp").processor, 2.0, &highTone).audio;
        double off = 0;
        for (size_t i = 0; i < untouched.channels[0].size(); ++i) off = std::max(off, std::abs(double(untouched.channels[0][i]) - highTone.channels[0][i]));
        CHECK(off < 1e-6);
        CHECK(through(lowTone, {{"sweep", 0.02f}}) == doctest::Approx(full).epsilon(0.001));
        // Half way left the filter is near 1.4 kHz: the low tone passes and the high one is mostly gone.
        const std::map<std::string, float> left{{"sweep", -0.5f}, {"resonance", 0.f}}, right{{"sweep", 0.5f}, {"resonance", 0.f}};
        CHECK(through(lowTone, left) == doctest::Approx(full).epsilon(0.05));
        CHECK(through(highTone, left) < full * 0.12);
        // All the way left only the bass is left.
        CHECK(through(highTone, {{"sweep", -1.f}}) < full * 0.001);
        CHECK(through(lowTone, {{"sweep", -1.f}, {"resonance", 0.f}}) < full * 0.25);
        // Half way right the filter is near 370 Hz: the high tone passes and the low one is going.
        CHECK(through(highTone, right) == doctest::Approx(full).epsilon(0.05));
        CHECK(through(lowTone, right) < full * 0.4);
        CHECK(through(lowTone, {{"sweep", 1.f}}) < full * 0.002);
        // Further is further: each step left takes more of the high tone away.
        double last = full * 1.01;
        for (float at : {-0.2f, -0.4f, -0.6f, -0.8f}) {
            const double level = through(highTone, {{"sweep", at}, {"resonance", 0.f}});
            CAPTURE(at);
            CHECK(level < last);
            last = level;
        }
        // Resonance rings at the place the filter is.
        const auto atPlace = sine(1374.0, 2.0, 0.1);
        CHECK(through(atPlace, {{"sweep", -0.5f}, {"resonance", 1.f}}) > through(atPlace, left) * 3.0);

        const auto ph = phrase(3.0);
        auto ref = render(*load("effects/djfilter.dsp", {{"sweep", -0.45f}, {"resonance", 0.6f}}).processor, 3.0, &ph);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("djfilter", ref.audio);
        checkSpeed("dj filter", ref);
    }

    TEST_CASE("riser: noise and a tone that climb for so many beats of the tempo, louder and faster, or fall the other way") {
        auto m = load("instruments/riser.dsp");
        CHECK(m.voices == 4);
        CHECK(m.processor->isInstrument());
        auto rise = [&](std::map<std::string, float> p, double bpm = 120.0) {
            if (!p.count("length")) p["length"] = 4.f;
            if (!p.count("pump")) p["pump"] = 0.f;
            auto r = render(*load("instruments/riser.dsp", std::move(p)).processor, 3.5, nullptr, {{0.1, 3.0, 69, 100}}, bpm);
            CHECK(allFinite(r.audio));
            CHECK(peak(r.audio) < 1.0);
            return r.audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        // The noise alone: four beats at 120 are two seconds. It starts low, ends high, and gets louder.
        const std::map<std::string, float> hiss{{"tone", 0.f}, {"resonance", 0.f}};
        const auto n = rise(hiss);
        CHECK(rms(n, 0.0, 0.09) < 1e-6);
        auto high = [&](const AudioData& x, double from, double to) { return bandAt(part(x, from, to), 5000.0, 12000.0); };
        auto low = [&](const AudioData& x, double from, double to) { return bandAt(part(x, from, to), 100.0, 400.0); };
        CHECK(high(n, 1.6, 2.1) > high(n, 0.1, 0.6) * 8.0);
        CHECK(low(n, 0.1, 0.6) > low(n, 1.6, 2.1) * 2.0);
        CHECK(rms(n, 1.8, 2.1) > rms(n, 0.15, 0.45) * 1.8);
        // It waits at the top while the key is held, and stops when it comes up.
        CHECK(rms(n, 2.6, 2.95) == doctest::Approx(rms(n, 2.2, 2.55)).epsilon(0.15));
        CHECK(rms(n, 3.4, 3.5) < rms(n, 2.6, 2.95) * 0.1);
        // At half the tempo the same beats take twice as long, so less of the top has arrived.
        CHECK(high(rise(hiss, 60.0), 1.6, 2.1) < high(n, 1.6, 2.1) * 0.3);
        // More beats take longer too.
        auto longer = hiss;
        longer["length"] = 16.f;
        CHECK(high(rise(longer), 1.6, 2.1) < high(n, 1.6, 2.1) * 0.2);
        // Resonance makes the noise whistle at the place it has got to: 150 Hz times 2 to the 6 at the top.
        auto whistling = hiss;
        whistling["resonance"] = 1.f;
        const auto w = part(rise(whistling), 2.2, 3.0);
        CHECK(bandAt(w, 8500.0, 10800.0) > bandAt(w, 2000.0, 4300.0) * 4.0);
        // The tone alone climbs an octave from the note played.
        const std::map<std::string, float> pitched{{"noise", 0.f}, {"tone", 1.f}};
        const auto t = rise(pitched);
        CHECK(pitchOf(t, 0.1, 0.16) == doctest::Approx(440.0 * std::pow(2.0, 0.015)).epsilon(0.02));
        CHECK(pitchOf(t, 1.05, 1.15) == doctest::Approx(440.0 * std::pow(2.0, 0.5)).epsilon(0.03));
        CHECK(pitchOf(t, 2.3, 2.9) == doctest::Approx(880.0).epsilon(0.01));
        auto twoOctaves = pitched;
        twoOctaves["bend"] = 2.f;
        CHECK(pitchOf(rise(twoOctaves), 2.3, 2.9, 50, 4000) == doctest::Approx(1760.0).epsilon(0.01));
        // Down: it starts at the top and falls to the note.
        auto falling = pitched;
        falling["direction"] = 1.f;
        const auto d = rise(falling);
        CHECK(pitchOf(d, 0.1, 0.16) == doctest::Approx(880.0 * std::pow(2.0, -0.015)).epsilon(0.02));
        CHECK(pitchOf(d, 2.3, 2.9) == doctest::Approx(440.0).epsilon(0.01));
        CHECK(rms(d, 0.15, 0.45) > rms(d, 2.3, 2.9) * 1.8);
        // Pump: a throb in the level, sixteen times a second at the top.
        auto throbs = [&](const AudioData& x) {
            double lo = 1e9, hi = 0;
            for (double at = 2.2; at < 2.9; at += 0.01) {
                lo = std::min(lo, rms(x, at, at + 0.01));
                hi = std::max(hi, rms(x, at, at + 0.01));
            }
            return hi / (lo + 1e-9);
        };
        auto pumping = pitched;
        pumping["pump"] = 1.f;
        CHECK(throbs(t) < 1.3);
        CHECK(throbs(rise(pumping)) > 3.0);

        auto ref = render(*load("instruments/riser.dsp", {{"length", 4.f}}).processor, 3.0, nullptr, {{0.1, 2.5, 57, 100}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("riser", ref.audio);
        checkSpeed("riser", ref);
    }

    TEST_CASE("tanpura: four buzzing strings plucked in turn around the note played, for as long as the key is held") {
        auto m = load("instruments/tanpura.dsp");
        CHECK(m.voices == 2);
        CHECK(m.processor->isInstrument());
        auto drone = [&](std::map<std::string, float> p, double keyUp = 4.0) {
            if (!p.count("pace")) p["pace"] = 0.5f;
            auto r = render(*load("instruments/tanpura.dsp", std::move(p)).processor, 5.0, nullptr, {{0.1, keyUp, 69, 100}});
            CHECK(allFinite(r.audio));
            CHECK(peak(r.audio) < 1.0);
            return r.audio;
        };
        // How strong one pitch is in a stretch of the left side.
        auto partial = [](const AudioData& a, double hz, double from, double to) {
            double re = 0.0, im = 0.0;
            const auto first = static_cast<size_t>(from * kRate), last = static_cast<size_t>(to * kRate);
            for (size_t i = first; i < last; ++i) {
                const double w = 2 * std::numbers::pi * hz * double(i) / kRate;
                re += a.channels[0][i] * std::cos(w);
                im += a.channels[0][i] * std::sin(w);
            }
            return 2.0 * std::sqrt(re * re + im * im) / double(last - first);
        };
        // The key is A (440). With half a second between plucks: the fifth below (330) at 0.1 s, the
        // home note at 0.6 and again at 1.1, and the octave below (220) at 1.6.
        const auto a = drone({});
        CHECK(rms(a, 0.0, 0.09) < 1e-6);
        CHECK(partial(a, 330.0, 0.15, 0.55) > 0.003);
        CHECK(partial(a, 440.0, 0.15, 0.55) < partial(a, 330.0, 0.15, 0.55) * 0.1);
        CHECK(partial(a, 440.0, 0.65, 1.05) > partial(a, 440.0, 0.15, 0.55) * 10.0);
        CHECK(partial(a, 220.0, 0.65, 1.55) < partial(a, 220.0, 1.65, 2.05) * 0.1);
        CHECK(partial(a, 220.0, 1.65, 2.05) > 0.0004);
        // Then round again: the first string is plucked afresh two seconds after its first pluck.
        CHECK(partial(a, 330.0, 2.15, 2.5) > partial(a, 330.0, 1.7, 2.05) * 1.5);
        // The two home strings are a hair apart, so together they slowly come and go; and a slower
        // pace waits longer for the second string.
        CHECK(partial(drone({{"pace", 1.f}}), 440.0, 0.65, 1.05) < partial(a, 440.0, 0.65, 1.05) * 0.1);
        // The first string can be the fourth (293.3) or the seventh (412.5) instead.
        CHECK(partial(drone({{"first", 1.f}}), 440.0 * 2 / 3, 0.15, 0.55) > 0.003);
        CHECK(partial(drone({{"first", 1.f}}), 330.0, 0.15, 0.55) < 0.0005);
        CHECK(partial(drone({{"first", 2.f}}), 412.5, 0.15, 0.55) > 0.003);
        // The bridge makes the strings buzz: far more high up than a plain string keeps.
        auto bloom = [&](const AudioData& x) {
            AudioData cut;
            cut.sampleRate = x.sampleRate;
            for (const auto& ch : x.channels) cut.channels.emplace_back(ch.begin() + static_cast<long>(1.2 * kRate), ch.begin() + static_cast<long>(2.9 * kRate));
            return bandAt(cut, 2500.0, 8000.0) / bandAt(cut, 150.0, 600.0);
        };
        // (One string alone, well after its pluck: with three seconds between plucks the second has not come yet.)
        CHECK(bloom(drone({{"buzz", 1.f}, {"pace", 3.f}})) > bloom(drone({{"buzz", 0.f}, {"pace", 3.f}})) * 3.0);
        // The key comes up: no more plucks, and the strings die away over `release`.
        const auto let = drone({{"release", 0.2f}}, 2.0);
        CHECK(rms(let, 3.0, 5.0) < 1e-4);
        const auto ringing = drone({{"release", 6.f}, {"buzz", 0.f}}, 2.0);
        CHECK(rms(ringing, 2.5, 3.0) > rms(let, 2.5, 3.0) * 20.0);
        CHECK(rms(ringing, 4.5, 5.0) < rms(ringing, 2.5, 3.0));
        // Nothing sounds before a key is played.
        CHECK(peak(render(*load("instruments/tanpura.dsp").processor, 0.5, nullptr, {}).audio) < 1e-6);

        auto ref = render(*load("instruments/tanpura.dsp", {{"pace", 0.4f}}).processor, 4.0, nullptr, {{0.1, 3.0, 55, 100}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("tanpura", ref.audio);
        checkSpeed("tanpura", ref);
    }

    TEST_CASE("graphiceq: ten bands an octave apart, each up or down by itself, and flat when they are all at 0") {
        // How many dB louder one pitch comes out than it went in.
        auto change = [](double hz, std::map<std::string, float> p) {
            const auto in = sine(hz, 1.0, 0.1);
            auto out = render(*load("effects/graphiceq.dsp", std::move(p)).processor, 1.0, &in).audio;
            CHECK(allFinite(out));
            return 20.0 * std::log10(rms(out, 0.5, 1.0) / rms(in, 0.5, 1.0));
        };
        const std::vector<std::pair<std::string, double>> bands = {
            {"31 Hz", 31.25}, {"63 Hz", 62.5}, {"125 Hz", 125.0}, {"250 Hz", 250.0}, {"500 Hz", 500.0},
            {"1 kHz", 1000.0}, {"2 kHz", 2000.0}, {"4 kHz", 4000.0}, {"8 kHz", 8000.0}, {"16 kHz", 16000.0}};
        // Each band moves its own pitch by what it says, and leaves the pitch three bands away alone.
        for (size_t i = 0; i < bands.size(); ++i) {
            CHECK(change(bands[i].second, {{bands[i].first, 9.f}}) == doctest::Approx(9.0).epsilon(0.05));
            CHECK(change(bands[i].second, {{bands[i].first, -9.f}}) == doctest::Approx(-9.0).epsilon(0.05));
            const size_t far = i >= 3 ? i - 3 : i + 3;
            CHECK(std::abs(change(bands[far].second, {{bands[i].first, 9.f}})) < 0.6);
        }
        // Two neighbours pushed the same way join: halfway between them is up too, with no dip.
        CHECK(change(707.0, {{"500 Hz", 6.f}, {"1 kHz", 6.f}}) > 5.0);
        CHECK(change(707.0, {{"500 Hz", 6.f}, {"1 kHz", 6.f}}) < 10.0);
        // The level is the level.
        CHECK(change(1000.0, {{"level", -6.f}}) == doctest::Approx(-6.0).epsilon(0.02));
        // With every band at 0 the sound is what came in.
        const auto ph = phrase(2.0);
        const auto flat = render(*load("effects/graphiceq.dsp").processor, 2.0, &ph).audio;
        double off = 0.0;
        for (size_t i = 0; i < flat.numFrames(); ++i) off = std::max(off, std::abs(double(flat.channels[0][i]) - ph.channels[0][i]));
        CHECK(off < 1e-4);

        auto ref = render(*load("effects/graphiceq.dsp", {{"63 Hz", 3.f}, {"250 Hz", -4.f}, {"4 kHz", 3.f}, {"level", -2.f}}).processor, 2.0, &ph);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("graphiceq", ref.audio);
        checkSpeed("graphiceq", ref);
    }

    TEST_CASE("freqshift: every pitch moves by the same number of Hz, up or down, and the old pitch is gone") {
        const auto in = sine(1000.0, 2.0, 0.25);
        auto through = [&](std::map<std::string, float> p) {
            auto out = render(*load("effects/freqshift.dsp", std::move(p)).processor, 2.0, &in).audio;
            CHECK(allFinite(out));
            return out;
        };
        const double was = partialAt(in, 1000.0);
        // Up 100 Hz: the tone is at 1100, as loud, and neither where it was nor 100 below.
        const auto up = through({{"shift", 100.f}});
        CHECK(partialAt(up, 1100.0) == doctest::Approx(was).epsilon(0.03));
        CHECK(partialAt(up, 1000.0) < was * 0.02);
        CHECK(partialAt(up, 900.0) < was * 0.02);
        // Down 250 Hz, with the fine shift taking the last 2.
        const auto down = through({{"shift", -248.f}, {"fine", -2.f}});
        CHECK(partialAt(down, 750.0) == doctest::Approx(was).epsilon(0.03));
        CHECK(partialAt(down, 1250.0) < was * 0.02);
        // It is a shift and not a transposition: 300 and 600 Hz, an octave, come out 100 Hz higher
        // each and are an octave no more.
        auto two = sine(300.0, 2.0, 0.2);
        const auto top = sine(600.0, 2.0, 0.2);
        for (size_t c = 0; c < two.channels.size(); ++c)
            for (size_t i = 0; i < two.numFrames(); ++i) two.channels[c][i] += top.channels[c][i];
        const auto chord = render(*load("effects/freqshift.dsp", {{"shift", 100.f}}).processor, 2.0, &two).audio;
        CHECK(partialAt(chord, 400.0) > partialAt(two, 300.0) * 0.9);
        CHECK(partialAt(chord, 700.0) > partialAt(two, 600.0) * 0.9);
        CHECK(partialAt(chord, 600.0) < partialAt(two, 600.0) * 0.03);
        // Low notes move as cleanly.
        const auto low = sine(60.0, 2.0, 0.25);
        const auto lowUp = render(*load("effects/freqshift.dsp", {{"shift", 40.f}}).processor, 2.0, &low).audio;
        CHECK(partialAt(lowUp, 100.0) > partialAt(low, 60.0) * 0.95);
        CHECK(partialAt(lowUp, 20.0) < partialAt(low, 60.0) * 0.03);
        // Feedback shifts what was shifted: more steps of 100 Hz above the first.
        const auto round = through({{"shift", 100.f}, {"feedback", 0.6f}});
        CHECK(partialAt(round, 1200.0) > was * 0.3);
        CHECK(partialAt(round, 1300.0) > was * 0.15);
        CHECK(partialAt(up, 1200.0) < was * 0.02);
        // Spread sends the right side the other way.
        auto sides = [&](float spread) {
            const auto out = through({{"shift", 100.f}, {"spread", spread}});
            auto right = out;
            right.channels = {out.channels[1]};
            return std::pair<double, double>{partialAt(right, 1100.0), partialAt(right, 900.0)};
        };
        CHECK(sides(0.f).first > was * 0.9);
        CHECK(sides(1.f).second > was * 0.9);
        CHECK(sides(1.f).first < was * 0.02);
        // Mix 0 is the sound that came in.
        const auto dry = through({{"shift", 100.f}, {"mix", 0.f}});
        double off = 0.0;
        for (size_t i = 0; i < dry.numFrames(); ++i) off = std::max(off, std::abs(double(dry.channels[0][i]) - in.channels[0][i]));
        CHECK(off < 1e-5);

        const auto ph = phrase(2.0);
        auto ref = render(*load("effects/freqshift.dsp", {{"shift", 35.f}, {"feedback", 0.3f}, {"spread", 1.f}, {"mix", 0.7f}}).processor, 2.0, &ph);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("freqshift", ref.audio);
        checkSpeed("freqshift", ref);
    }

    TEST_CASE("wah: one narrow band that the pedal moves from the heel's pitch to the toe's") {
        // How many dB louder one pitch comes out than it went in.
        auto change = [](double hz, std::map<std::string, float> p) {
            const auto in = sine(hz, 1.0, 0.1);
            auto out = render(*load("effects/wah.dsp", std::move(p)).processor, 1.0, &in).audio;
            CHECK(allFinite(out));
            return 20.0 * std::log10(rms(out, 0.5, 1.0) / rms(in, 0.5, 1.0));
        };
        // Heel down the band is at the heel's pitch, toe down at the toe's, and about 18 dB up there.
        CHECK(change(380.0, {{"pedal", 0.f}}) == doctest::Approx(18.0).epsilon(0.1));
        CHECK(change(2300.0, {{"pedal", 1.f}}) == doctest::Approx(18.0).epsilon(0.1));
        CHECK(change(2300.0, {{"pedal", 0.f}}) < -6.0);
        CHECK(change(380.0, {{"pedal", 1.f}}) < -6.0);
        // In the middle it is halfway by pitch: the square root of heel times toe.
        const double mid = std::sqrt(380.0 * 2300.0);
        CHECK(change(mid, {}) == doctest::Approx(18.0).epsilon(0.1));
        CHECK(change(mid, {}) > change(mid * 1.5, {}) + 3.0);
        CHECK(change(mid, {}) > change(mid / 1.5, {}) + 3.0);
        // The band goes up with the pedal all the way.
        double before = 0.0;
        for (float at : {0.f, 0.25f, 0.5f, 0.75f, 1.f}) {
            double best = 0.0, top = -100.0;
            for (double hz = 300.0; hz < 3000.0; hz *= 1.06) {
                const double now = change(hz, {{"pedal", at}});
                if (now > top) { top = now; best = hz; }
            }
            CHECK(best > before);
            before = best;
        }
        // Heel and toe can be set.
        CHECK(change(200.0, {{"pedal", 0.f}, {"heel", 200.f}}) == doctest::Approx(18.0).epsilon(0.12));
        CHECK(change(4000.0, {{"pedal", 1.f}, {"toe", 4000.f}}) == doctest::Approx(18.0).epsilon(0.12));
        // Sharper is narrower: the same distance from the middle is further down.
        CHECK(change(mid * 1.4, {{"sharp", 10.f}}) < change(mid * 1.4, {{"sharp", 2.f}}) - 4.0);
        CHECK(change(mid, {{"sharp", 10.f}}) == doctest::Approx(18.0).epsilon(0.1));
        // Mix 0 is the sound that came in.
        const auto ph = phrase(2.0);
        const auto dry = render(*load("effects/wah.dsp", {{"mix", 0.f}}).processor, 2.0, &ph).audio;
        double off = 0.0;
        for (size_t i = 0; i < dry.numFrames(); ++i) off = std::max(off, std::abs(double(dry.channels[0][i]) - ph.channels[0][i]));
        CHECK(off < 1e-5);

        auto ref = render(*load("effects/wah.dsp", {{"pedal", 0.3f}}).processor, 2.0, &ph);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("wah", ref.audio);
        checkSpeed("wah", ref);
    }

    TEST_CASE("gong: struck metal with partials out of tune, a bloom after the boom, a wash and a bend") {
        auto m = load("instruments/gong.dsp");
        CHECK(m.voices == 4);
        CHECK(m.processor->isInstrument());
        const std::map<std::string, float> still{{"shimmer", 0.f}, {"wash", 0.f}};
        auto hit = [&](std::map<std::string, float> more, int key = 45, double held = 1.8, int velocity = 100) {
            auto p = still;
            for (const auto& [k, v] : more) p[k] = v;
            return render(*load("instruments/gong.dsp", std::move(p)).processor, 2.0, nullptr, {{0.1, 0.1 + held, key, velocity}}).audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        const auto plain = hit({});
        CHECK(allFinite(plain));
        CHECK(rms(plain, 0.0, 0.09) < 1e-6);
        CHECK(peak(plain) < 1.0);
        CHECK(rms(plain, 0.15, 0.5) > 0.02);
        // The note is the lowest thing in it, and what is above is not in tune with it.
        const auto body = part(plain, 0.3, 1.5);
        CHECK(partialAt(body, 110.0) > 0.02);
        CHECK(partialAt(body, 162.8) > partialAt(body, 110.0) * 0.1);
        CHECK(partialAt(body, 216.7) > partialAt(body, 110.0) * 0.05);
        CHECK(partialAt(body, 220.0) < partialAt(body, 216.7) * 0.5);
        CHECK(partialAt(body, 137.0) < partialAt(body, 110.0) * 0.05);
        CHECK(partialAt(body, 55.0) < partialAt(body, 110.0) * 0.05);
        // Another key, another pitch.
        const auto high = part(hit({}, 57), 0.3, 1.5);
        CHECK(partialAt(high, 220.0) > partialAt(high, 110.0) * 5);
        // Wood is brighter than felt.
        const auto felt = part(hit({{"mallet", 0.f}}), 0.3, 1.5), wood = part(hit({{"mallet", 1.f}}), 0.3, 1.5);
        CHECK(partialAt(wood, 320.1) / partialAt(wood, 110.0) > partialAt(felt, 320.1) / partialAt(felt, 110.0) * 4);
        // Bloom: the upper partials are still coming in after the boom has started.
        auto upper = [&](const AudioData& a, double from, double to) {
            const auto x = part(a, from, to);
            return partialAt(x, 267.3) + partialAt(x, 320.1) + partialAt(x, 381.7);
        };
        const auto bloomed = hit({{"bloom", 1.f}, {"ring", 15.f}}), flat = hit({{"bloom", 0.f}, {"ring", 15.f}});
        CHECK(upper(bloomed, 0.5, 0.9) > upper(bloomed, 0.1, 0.3) * 1.3);
        CHECK(upper(flat, 0.5, 0.9) < upper(flat, 0.1, 0.3));
        // The wash is hiss high up that is not there without it.
        // Taken apart from the same stroke without it, it is there under the note and comes in after the stroke.
        auto washed = hit({{"wash", 1.f}});
        for (size_t i = 0; i < washed.channels[0].size(); ++i) washed.channels[0][i] -= plain.channels[0][i];
        CHECK(rms(washed, 0.5, 1.2) > rms(plain, 0.5, 1.2) * 0.08);
        CHECK(rms(washed, 0.5, 1.2) < rms(plain, 0.5, 1.2) * 0.6);
        CHECK(rms(washed, 0.1, 0.13) < rms(washed, 0.5, 1.2) * 0.5);
        // Shimmer makes the level above the note go up and down slowly.
        auto swing = [&](const AudioData& a) {
            double lo = 1e9, hi = 0.0;
            for (double t = 0.5; t < 1.7; t += 0.1) {
                const double now = upper(a, t, t + 0.2) / std::max(partialAt(part(a, t, t + 0.2), 110.0), 1e-9);
                lo = std::min(lo, now);
                hi = std::max(hi, now);
            }
            return hi / lo;
        };
        CHECK(swing(hit({{"shimmer", 1.f}, {"bloom", 0.f}, {"ring", 20.f}})) > swing(hit({{"bloom", 0.f}, {"ring", 20.f}})) * 1.3);
        // The bend: the pitch starts off the note and settles on it.
        const auto falls = hit({{"bend", -1.f}}), rises = hit({{"bend", 1.f}});
        CHECK(partialAt(part(falls, 0.1, 0.25), 110.0) < partialAt(part(plain, 0.1, 0.25), 110.0) * 0.7);
        CHECK(partialAt(part(rises, 0.1, 0.25), 110.0) < partialAt(part(plain, 0.1, 0.25), 110.0) * 0.7);
        CHECK(partialAt(part(falls, 1.2, 1.8), 110.0) == doctest::Approx(partialAt(part(plain, 1.2, 1.8), 110.0)).epsilon(0.2));
        // A longer ring rings longer, a hand stops it when the key comes up, and a soft stroke is quieter.
        CHECK(rms(hit({{"ring", 15.f}}), 1.4, 1.7) > rms(hit({{"ring", 0.5f}}), 1.4, 1.7) * 10);
        CHECK(rms(hit({{"release", 0.05f}}, 45, 0.3), 0.9, 1.2) < rms(plain, 0.9, 1.2) * 0.02);
        CHECK(rms(hit({}, 45, 1.8, 30), 0.15, 0.5) < rms(plain, 0.15, 0.5) * 0.6);

        auto ref = render(*load("instruments/gong.dsp").processor, 3.0, nullptr,
                          {{0.1, 1.4, 45, 100}, {0.8, 1.6, 52, 80}, {1.5, 2.8, 38, 120}, {1.9, 2.8, 57, 60}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("gong", ref.audio);
        checkSpeed("gong (4 voices)", ref);
    }

    TEST_CASE("ensemble: three copies a third of a cycle apart, moved by a slow drift and a fast shimmer") {
        const auto in = sine(1000.0, 2.0, 0.25);
        auto through = [&](std::map<std::string, float> p) {
            auto out = render(*load("effects/ensemble.dsp", std::move(p)).processor, 2.0, &in).audio;
            CHECK(allFinite(out));
            return out;
        };
        // With nothing moving the copies are the sound 9 ms late, all in step.
        const auto still = through({{"drift", 0.f}, {"shimmer", 0.f}});
        double off = 0.0;
        for (size_t i = 24000; i < still.numFrames(); ++i)
            off = std::max(off, std::abs(double(still.channels[0][i]) - 1.394 * in.channels[0][i - 432]));
        CHECK(off < 2e-3);
        // The shimmer bends the pitch about six times a second: the tone gains neighbours 6.1 Hz away.
        const auto fast = through({{"drift", 0.f}, {"shimmer", 0.2f}});
        CHECK(partialAt(fast, 1006.1) > 0.01);
        CHECK(partialAt(fast, 1006.1) > partialAt(still, 1006.1) * 4);
        CHECK(partialAt(fast, 1012.2) < partialAt(fast, 1006.1));
        // Twice the speed, twice as far away.
        const auto faster = through({{"drift", 0.f}, {"shimmer", 0.2f}, {"speed", 2.f}});
        CHECK(partialAt(faster, 1012.2) > partialAt(fast, 1012.2) * 3);
        // The drift is slow and deep: it takes far more out of the plain tone than the shimmer does.
        const auto slow = through({{"drift", 1.f}, {"shimmer", 0.f}});
        CHECK(partialAt(slow, 1000.0) < partialAt(still, 1000.0) * 0.6);
        CHECK(partialAt(fast, 1000.0) > partialAt(slow, 1000.0));
        // The three copies cover for each other: the level stays near what came in.
        const auto full = through({});
        CHECK(rms(full, 0.5, 2.0) > rms(in, 0.5, 2.0) * 0.6);
        CHECK(rms(full, 0.5, 2.0) < rms(in, 0.5, 2.0) * 1.5);
        // Width spreads the copies; at 0 both sides are the same.
        auto sidesApart = [](const AudioData& a) {
            double d = 0.0;
            for (size_t i = a.numFrames() / 2; i < a.numFrames(); ++i) d = std::max(d, std::abs(double(a.channels[0][i]) - a.channels[1][i]));
            return d;
        };
        CHECK(sidesApart(full) > 0.05);
        CHECK(sidesApart(through({{"width", 0.f}})) < 1e-5);
        // Mix 0 is the sound that came in.
        const auto ph = phrase(2.0);
        const auto dry = render(*load("effects/ensemble.dsp", {{"mix", 0.f}}).processor, 2.0, &ph).audio;
        off = 0.0;
        for (size_t i = 0; i < dry.numFrames(); ++i) off = std::max(off, std::abs(double(dry.channels[0][i]) - ph.channels[0][i]));
        CHECK(off < 1e-5);

        auto ref = render(*load("effects/ensemble.dsp").processor, 2.0, &ph);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("ensemble", ref.audio);
        checkSpeed("ensemble", ref);
    }

    TEST_CASE("woodwind: a reed in a tube, hollow like a clarinet or nasal like an oboe, small or big") {
        auto m = load("instruments/woodwind.dsp");
        CHECK(m.voices == 4);
        CHECK(m.processor->isInstrument());
        const std::map<std::string, float> plain{{"vibrato", 0.f}, {"breath", 0.f}, {"nasal", 0.f}};
        auto note = [&](std::map<std::string, float> more, int key = 57, int velocity = 100) {
            auto p = plain;
            for (const auto& [k, v] : more) p[k] = v;
            auto r = render(*load("instruments/woodwind.dsp", std::move(p)).processor, 2.0, nullptr, {{0.1, 1.7, key, velocity}});
            CHECK(allFinite(r.audio));
            return r.audio;
        };
        const auto a = note({});
        CHECK(rms(a, 0.0, 0.09) < 1e-6);
        CHECK(peak(a) < 1.0);
        CHECK(rms(a, 0.5, 1.5) > 0.02);
        CHECK(pitchOf(a, 0.5, 0.9) == doctest::Approx(220.0).epsilon(0.02));
        CHECK(pitchOf(note({}, 69), 0.5, 0.9) == doctest::Approx(440.0).epsilon(0.02));
        CHECK(rms(a, 1.95, 2.0) < rms(a, 0.5, 1.5) * 0.05);
        // Hollow, a clarinet: the odd partials are there and the even ones are not.
        CHECK(partialAt(a, 660.0) > partialAt(a, 220.0) * 0.1);
        CHECK(partialAt(a, 440.0) < partialAt(a, 660.0) * 0.05);
        CHECK(partialAt(a, 880.0) < partialAt(a, 660.0) * 0.05);
        // Not hollow, an oboe or a bassoon: all of them.
        const auto cone = note({{"hollow", 0.f}});
        CHECK(partialAt(cone, 440.0) > partialAt(cone, 220.0) * 0.2);
        CHECK(partialAt(cone, 880.0) > partialAt(cone, 220.0) * 0.05);
        // Blown harder it is brighter, by the setting and by the key.
        auto edge = [](const AudioData& x) { return partialAt(x, 1540.0) / partialAt(x, 220.0); };
        CHECK(edge(note({{"bright", 1.f}})) > edge(note({{"bright", 0.f}})) * 3);
        CHECK(edge(note({}, 57, 120)) > edge(note({}, 57, 40)) * 1.3);
        // The tube's ring stays where it is: with a small tube it lifts what is near 1100 Hz, with a
        // big one what is near 550, whatever the note.
        const auto small = note({{"hollow", 0.f}, {"nasal", 1.f}, {"size", 0.5f}});
        const auto big = note({{"hollow", 0.f}, {"nasal", 1.f}, {"size", 1.f}});
        CHECK(partialAt(small, 1100.0) / partialAt(small, 220.0) > partialAt(cone, 1100.0) / partialAt(cone, 220.0) * 2.5);
        CHECK(partialAt(big, 660.0) / partialAt(big, 220.0) > partialAt(cone, 660.0) / partialAt(cone, 220.0) * 1.8);
        CHECK(partialAt(big, 1100.0) / partialAt(big, 660.0) < partialAt(small, 1100.0) / partialAt(small, 660.0) * 0.6);
        const auto smallHigh = note({{"hollow", 0.f}, {"nasal", 1.f}, {"size", 0.5f}}, 45), coneHigh = note({{"hollow", 0.f}}, 45);
        CHECK(partialAt(smallHigh, 1100.0) / partialAt(smallHigh, 110.0) > partialAt(coneHigh, 1100.0) / partialAt(coneHigh, 110.0) * 2.5);
        // Breath is air that is there for as long as the note.
        auto airy = note({{"breath", 1.f}});
        for (size_t i = 0; i < airy.channels[0].size(); ++i) airy.channels[0][i] -= a.channels[0][i];
        CHECK(rms(airy, 0.6, 1.5) > rms(a, 0.6, 1.5) * 0.03);
        CHECK(rms(airy, 1.95, 2.0) < rms(airy, 0.6, 1.5) * 0.1);
        // Vibrato: none while the note is young; later the pitch moves and takes some of the steady note with it.
        const auto v = note({{"vibrato", 1.f}, {"wait", 0.8f}, {"bright", 0.f}});
        const auto steady = note({{"bright", 0.f}});
        auto part = [](const AudioData& x, double from, double to) {
            AudioData y;
            y.sampleRate = x.sampleRate;
            y.channels.emplace_back(x.channels[0].begin() + static_cast<long>(from * kRate), x.channels[0].begin() + static_cast<long>(to * kRate));
            return y;
        };
        CHECK(partialAt(part(v, 0.2, 0.4), 220.0) == doctest::Approx(partialAt(part(steady, 0.2, 0.4), 220.0)).epsilon(0.05));
        CHECK(partialAt(part(v, 1.0, 1.6), 220.0) < partialAt(part(steady, 1.0, 1.6), 220.0) * 0.95);
        CHECK(partialAt(part(v, 1.0, 1.6), 220.0) > partialAt(part(steady, 1.0, 1.6), 220.0) * 0.4);
        // A soft note is quieter than a hard one.
        CHECK(rms(note({}, 57, 30), 0.6, 1.5) < rms(a, 0.6, 1.5) * 0.7);

        auto ref = render(*load("instruments/woodwind.dsp").processor, 3.0, nullptr,
                          {{0.1, 0.6, 60, 100}, {0.6, 1.0, 62, 90}, {1.0, 1.4, 64, 110}, {1.5, 2.7, 67, 100}, {1.5, 2.7, 52, 80}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("woodwind", ref.audio);
        checkSpeed("woodwind (2 notes)", ref);
    }

    TEST_CASE("drumbus: drive for the whole kit, crunch for the top, snap for the start of each hit and a tuned boom") {
        const std::map<std::string, float> clean{{"drive", 0.f}};
        auto through = [&](std::map<std::string, float> more, const AudioData& in) {
            auto p = clean;
            for (const auto& [k, v] : more) p[k] = v;
            auto out = render(*load("effects/drumbus.dsp", std::move(p)).processor, double(in.numFrames()) / kRate, &in).audio;
            CHECK(allFinite(out));
            return out;
        };
        // With everything at rest the sound is what came in.
        const auto ph = phrase(2.0);
        const auto same = through({}, ph);
        double off = 0.0;
        for (size_t i = 0; i < same.numFrames(); ++i) off = std::max(off, std::abs(double(same.channels[0][i]) - ph.channels[0][i]));
        CHECK(off < 1e-5);
        // Drive bends the sound (a third partial appears) and holds loud sounds back more than quiet ones.
        const auto loud = sine(200.0, 1.0, 0.8), quiet = sine(200.0, 1.0, 0.05);
        const auto loudOut = through({{"drive", 0.8f}}, loud), quietOut = through({{"drive", 0.8f}}, quiet);
        CHECK(partialAt(loudOut, 600.0) > partialAt(loudOut, 200.0) * 0.05);
        CHECK(partialAt(through({}, loud), 600.0) < 1e-4);
        CHECK(rms(loudOut, 0.5, 1.0) / rms(loud, 0.5, 1.0) < rms(quietOut, 0.5, 1.0) / rms(quiet, 0.5, 1.0) * 0.6);
        CHECK(peak(loudOut) < 0.8);
        // Crunch roughens a high tone and leaves a low one as it was.
        const auto top = sine(4000.0, 1.0, 0.3), low = sine(100.0, 1.0, 0.3);
        CHECK(partialAt(through({{"crunch", 1.f}}, top), 12000.0) > partialAt(top, 4000.0) * 0.02);
        CHECK(partialAt(through({}, top), 12000.0) < 1e-4);
        CHECK(partialAt(through({{"crunch", 1.f}}, low), 300.0) < partialAt(low, 100.0) * 0.01);
        CHECK(partialAt(through({{"crunch", 1.f}}, low), 100.0) == doctest::Approx(partialAt(low, 100.0)).epsilon(0.05));
        // Snap: a hit every half second, a tone that starts at once and lasts 0.2 s.
        AudioData hits = sine(300.0, 2.0, 0.3);
        for (auto& ch : hits.channels)
            for (size_t i = 0; i < ch.size(); ++i)
                if (std::fmod(double(i) / kRate, 0.5) > 0.2) ch[i] = 0.0f;
        auto front = [](const AudioData& a) { return rms(a, 1.0, 1.012) / rms(a, 1.1, 1.19); };
        const double flat = front(through({}, hits));
        CHECK(flat == doctest::Approx(1.0).epsilon(0.1));
        CHECK(front(through({{"snap", 1.f}}, hits)) > flat * 1.6);
        CHECK(front(through({{"snap", -1.f}}, hits)) < flat * 0.65);
        // Boom: a short low thump leaves a note ringing at the tuned pitch, longer with more decay.
        AudioData kick = sine(60.0, 1.5, 0.5);
        for (auto& ch : kick.channels)
            for (size_t i = static_cast<size_t>(0.05 * kRate); i < ch.size(); ++i) ch[i] = 0.0f;
        auto tail = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            x.channels.emplace_back(a.channels[0].begin() + static_cast<long>(from * kRate), a.channels[0].begin() + static_cast<long>(to * kRate));
            return x;
        };
        const auto none = through({}, kick);
        const auto rung = through({{"boom", 1.f}, {"tune", 50.f}, {"decay", 0.6f}}, kick);
        CHECK(rms(none, 0.1, 0.3) < 1e-5);
        CHECK(rms(rung, 0.1, 0.3) > 0.01);
        CHECK(partialAt(tail(rung, 0.1, 0.5), 50.0) > partialAt(tail(rung, 0.1, 0.5), 80.0) * 4);
        const auto higher = through({{"boom", 1.f}, {"tune", 80.f}, {"decay", 0.6f}}, kick);
        CHECK(partialAt(tail(higher, 0.1, 0.5), 80.0) > partialAt(tail(higher, 0.1, 0.5), 50.0) * 4);
        CHECK(rms(through({{"boom", 1.f}, {"tune", 50.f}, {"decay", 1.f}}, kick), 0.4, 0.6)
              > rms(through({{"boom", 1.f}, {"tune", 50.f}, {"decay", 0.2f}}, kick), 0.4, 0.6) * 10);
        // Damp takes the top off and leaves the low end.
        const auto high = sine(8000.0, 1.0, 0.3);
        CHECK(rms(through({{"damp", 2000.f}}, high), 0.5, 1.0) < rms(high, 0.5, 1.0) * 0.3);
        CHECK(rms(through({{"damp", 2000.f}}, low), 0.5, 1.0) > rms(low, 0.5, 1.0) * 0.95);
        // The level is the level.
        CHECK(rms(through({{"level", -6.f}}, low), 0.5, 1.0) == doctest::Approx(rms(low, 0.5, 1.0) * 0.501).epsilon(0.02));

        auto ref = render(*load("effects/drumbus.dsp", {{"drive", 0.4f}, {"crunch", 0.4f}, {"snap", 0.5f}, {"boom", 0.5f}}).processor, 2.0, &ph);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("drumbus", ref.audio);
        checkSpeed("drumbus", ref);
    }

    TEST_CASE("erode: a short delay shaken by noise or a tone puts a halo of grit around the sound, made out of the sound") {
        const auto in = sine(1000.0, 2.0, 0.25);
        auto through = [](std::map<std::string, float> p, const AudioData& x) {
            auto out = render(*load("effects/erode.dsp", std::move(p)).processor, double(x.numFrames()) / kRate, &x).audio;
            CHECK(allFinite(out));
            return out;
        };
        // What is left when the tone itself is taken out: everything but 1000 Hz.
        auto hash = [](const AudioData& a) {
            const double all = rms(a, 1.0, 2.0), tone = partialAt(a, 1000.0) / std::sqrt(2.0);
            return std::sqrt(std::max(0.0, all * all - tone * tone));
        };
        // At amount 0 the sound is what came in.
        const auto ph = phrase(2.0);
        const auto same = through({{"amount", 0.f}}, ph);
        double off = 0.0;
        for (size_t i = 0; i < same.numFrames(); ++i) off = std::max(off, std::abs(double(same.channels[0][i]) - ph.channels[0][i]));
        CHECK(off < 1e-5);
        // Noise puts hash around the tone, more with more amount, and the level stays about the same.
        const auto some = through({}, in), lots = through({{"amount", 1.f}}, in);
        CHECK(hash(in) < 0.002);
        CHECK(hash(some) > 0.004);
        CHECK(hash(lots) > hash(some) * 3);
        CHECK(rms(lots, 1.0, 2.0) == doctest::Approx(rms(in, 1.0, 2.0)).epsilon(0.1));
        // The hash sits where the noise is: `pitch` away from the tone on both sides.
        const auto near = through({{"amount", 0.6f}, {"pitch", 2000.f}, {"focus", 1.f}}, in);
        const auto far = through({{"amount", 0.6f}, {"pitch", 8000.f}, {"focus", 1.f}}, in);
        CHECK(bandAt(near, 2700.0, 3300.0) > bandAt(far, 2700.0, 3300.0) * 4);
        CHECK(bandAt(far, 8500.0, 9500.0) > bandAt(near, 8500.0, 9500.0) * 4);
        // A tone shakes it into exact neighbours: 1000 Hz with a 3000 Hz tone gives 2000 and 4000.
        const auto buzz = through({{"amount", 0.7f}, {"shake", 2.f}, {"pitch", 3000.f}}, in);
        CHECK(partialAt(buzz, 4000.0) > 0.005);
        CHECK(partialAt(buzz, 2000.0) > 0.005);
        CHECK(partialAt(buzz, 3000.0) < partialAt(buzz, 4000.0) * 0.1);
        CHECK(partialAt(buzz, 2500.0) < partialAt(buzz, 4000.0) * 0.1);
        // Noise is the same on both sides, wide noise is not.
        auto sidesApart = [](const AudioData& a) {
            double d = 0.0;
            for (size_t i = a.numFrames() / 2; i < a.numFrames(); ++i) d = std::max(d, std::abs(double(a.channels[0][i]) - a.channels[1][i]));
            return d;
        };
        CHECK(sidesApart(lots) < 1e-6);
        CHECK(sidesApart(through({{"amount", 1.f}, {"shake", 1.f}}, in)) > 0.01);
        // It is made out of the sound: silence stays silent.
        AudioData nothing = in;
        for (auto& ch : nothing.channels) std::fill(ch.begin(), ch.end(), 0.0f);
        CHECK(peak(through({{"amount", 1.f}}, nothing)) < 1e-9);
        // Mix 0 is the sound that came in.
        const auto dry = through({{"amount", 1.f}, {"mix", 0.f}}, ph);
        off = 0.0;
        for (size_t i = 0; i < dry.numFrames(); ++i) off = std::max(off, std::abs(double(dry.channels[0][i]) - ph.channels[0][i]));
        CHECK(off < 1e-5);

        auto ref = render(*load("effects/erode.dsp", {{"amount", 0.6f}, {"shake", 1.f}}).processor, 2.0, &ph);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("erode", ref.audio);
        checkSpeed("erode", ref);
    }

    TEST_CASE("chip: raw squares, a stepped triangle and pitched noise, volume in steps, fast-run chords and swoops") {
        auto m = load("instruments/chip.dsp");
        CHECK(m.voices == 6);
        CHECK(m.processor->isInstrument());
        const std::map<std::string, float> plain{{"vibrato", 0.f}, {"hold", 1.f}};
        auto note = [&](std::map<std::string, float> more, int key = 57, int velocity = 100) {
            auto p = plain;
            for (const auto& [k, v] : more) p[k] = v;
            auto r = render(*load("instruments/chip.dsp", std::move(p)).processor, 2.0, nullptr, {{0.1, 1.7, key, velocity}});
            CHECK(allFinite(r.audio));
            return r.audio;
        };
        auto part = [](const AudioData& x, double from, double to) {
            AudioData y;
            y.sampleRate = x.sampleRate;
            y.channels.emplace_back(x.channels[0].begin() + static_cast<long>(from * kRate), x.channels[0].begin() + static_cast<long>(to * kRate));
            return y;
        };
        const auto a = note({});
        CHECK(rms(a, 0.0, 0.09) < 1e-6);
        CHECK(peak(a) < 1.0);
        CHECK(rms(a, 0.5, 1.5) > 0.02);
        CHECK(pitchOf(a, 0.5, 0.9) == doctest::Approx(220.0).epsilon(0.02));
        CHECK(pitchOf(note({}, 69), 0.5, 0.9) == doctest::Approx(440.0).epsilon(0.02));
        CHECK(rms(a, 1.95, 2.0) < 1e-6);
        // A square: the odd partials at a third and a fifth, and no even ones.
        CHECK(partialAt(a, 660.0) == doctest::Approx(partialAt(a, 220.0) / 3).epsilon(0.05));
        CHECK(partialAt(a, 1100.0) == doctest::Approx(partialAt(a, 220.0) / 5).epsilon(0.05));
        CHECK(partialAt(a, 440.0) < partialAt(a, 220.0) * 0.02);
        // A quarter pulse has the second partial and not the fourth; an eighth has the fourth and not the eighth.
        const auto quarter = note({{"wave", 1.f}}), eighth = note({{"wave", 2.f}});
        CHECK(partialAt(quarter, 440.0) > partialAt(quarter, 220.0) * 0.5);
        CHECK(partialAt(quarter, 880.0) < partialAt(quarter, 220.0) * 0.03);
        CHECK(partialAt(eighth, 880.0) > partialAt(eighth, 220.0) * 0.5);
        CHECK(partialAt(eighth, 1760.0) < partialAt(eighth, 220.0) * 0.05);
        // The triangle: odd partials that fall away fast, and sixteen levels and no more.
        const auto tri = note({{"wave", 3.f}});
        CHECK(partialAt(tri, 660.0) == doctest::Approx(partialAt(tri, 220.0) / 9).epsilon(0.25));
        CHECK(partialAt(tri, 440.0) < partialAt(tri, 220.0) * 0.03);
        std::set<int> levels;
        for (size_t i = static_cast<size_t>(0.5 * kRate); i < static_cast<size_t>(1.0 * kRate); ++i)
            levels.insert(static_cast<int>(std::lround(tri.channels[0][i] * 1e5)));
        CHECK(levels.size() == 16);
        // Noise has no note in it, and a high key hisses where a low one rumbles.
        const auto lowNoise = note({{"wave", 4.f}}, 45), highNoise = note({{"wave", 4.f}}, 81);
        CHECK(rms(lowNoise, 0.5, 1.5) > 0.02);
        CHECK(partialAt(lowNoise, 110.0) < rms(lowNoise, 0.5, 1.5) * 0.3);
        CHECK(bandAt(highNoise, 3000.0, 3500.0) > bandAt(lowNoise, 3000.0, 3500.0) * 2.5);
        CHECK(bandAt(highNoise, 10000.0, 10500.0) > bandAt(lowNoise, 10000.0, 10500.0) * 2.5);
        CHECK(bandAt(lowNoise, 100.0, 600.0) > bandAt(highNoise, 100.0, 600.0) * 2);
        // A chord as a fast run: the key, then the third, then the fifth, and round again.
        const auto major = note({{"chord", 2.f}, {"speed", 10.f}}), minor = note({{"chord", 3.f}, {"speed", 10.f}});
        const double third = 220.0 * std::pow(2.0, 4.0 / 12.0), flat = 220.0 * std::pow(2.0, 3.0 / 12.0), fifth = 220.0 * std::pow(2.0, 7.0 / 12.0);
        CHECK(pitchOf(major, 0.11, 0.19) == doctest::Approx(220.0).epsilon(0.02));
        CHECK(pitchOf(major, 0.21, 0.29) == doctest::Approx(third).epsilon(0.02));
        CHECK(pitchOf(major, 0.31, 0.39) == doctest::Approx(fifth).epsilon(0.02));
        CHECK(pitchOf(minor, 0.21, 0.29) == doctest::Approx(flat).epsilon(0.02));
        // At the classic speed the three blur into one chord: none of them is left standing as a note.
        CHECK(partialAt(note({{"chord", 2.f}}), 220.0) < partialAt(a, 220.0) * 0.3);
        // The run starts on the key and goes at `speed` notes a second.
        const auto slow = note({{"chord", 1.f}, {"speed", 10.f}});
        CHECK(pitchOf(slow, 0.11, 0.19) == doctest::Approx(220.0).epsilon(0.02));
        CHECK(pitchOf(slow, 0.21, 0.29) == doctest::Approx(440.0).epsilon(0.02));
        CHECK(pitchOf(slow, 0.31, 0.39) == doctest::Approx(880.0).epsilon(0.02));
        CHECK(pitchOf(slow, 0.41, 0.49) == doctest::Approx(220.0).epsilon(0.02));
        // The swoop: off the note at first and on it within a moment.
        const auto up = note({{"swoop", -12.f}});
        auto cycles = [](const AudioData& x, double from, double to) {
            int n = 0;
            const auto& c = x.channels[0];
            for (size_t i = static_cast<size_t>(from * kRate) + 1; i < static_cast<size_t>(to * kRate); ++i) n += c[i - 1] <= 0.0f && c[i] > 0.0f;
            return n;
        };
        CHECK(cycles(up, 0.1, 0.14) <= cycles(a, 0.1, 0.14) - 2);
        CHECK(cycles(note({{"swoop", 12.f}}), 0.1, 0.14) >= cycles(a, 0.1, 0.14) + 2);
        CHECK(pitchOf(up, 0.4, 0.8) == doctest::Approx(220.0).epsilon(0.01));
        // The volume steps down to `hold`, and with hold at 0 the note is a blip.
        const auto held = note({{"hold", 0.4f}, {"decay", 0.2f}});
        CHECK(rms(held, 1.0, 1.5) == doctest::Approx(rms(a, 1.0, 1.5) * 0.4).epsilon(0.05));
        CHECK(rms(note({{"hold", 0.f}, {"decay", 0.1f}}), 0.6, 1.5) < 1e-6);
        // The vibrato waits a quarter of a second, then spreads the note.
        const auto v = note({{"vibrato", 1.f}});
        CHECK(partialAt(part(v, 0.12, 0.32), 220.0) == doctest::Approx(partialAt(part(a, 0.12, 0.32), 220.0)).epsilon(0.05));
        CHECK(partialAt(part(v, 0.8, 1.6), 220.0) < partialAt(part(a, 0.8, 1.6), 220.0) * 0.9);
        // The wobble moves the width of the square: the even partials come and go.
        CHECK(partialAt(note({{"wobble", 1.f}}), 440.0) > partialAt(a, 220.0) * 0.05);
        // A soft note is quieter than a hard one.
        CHECK(rms(note({}, 57, 30), 0.6, 1.5) < rms(a, 0.6, 1.5) * 0.8);

        auto ref = render(*load("instruments/chip.dsp").processor, 3.0, nullptr,
                          {{0.1, 0.4, 60, 100}, {0.4, 0.7, 64, 90}, {0.7, 1.0, 67, 110}, {1.0, 1.4, 72, 100}, {1.5, 2.7, 60, 100}, {1.5, 2.7, 48, 80}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("chip", ref.audio);
        checkSpeed("chip (2 notes)", ref);
    }

    TEST_CASE("pizzicato: short plucked strings on the body of a violin or a bass, with a second player late and out of tune") {
        auto m = load("instruments/pizzicato.dsp");
        CHECK(m.voices == 8);
        CHECK(m.processor->isInstrument());
        const std::map<std::string, float> solo{{"section", 0.f}};
        auto note = [&](std::map<std::string, float> more, int key = 69, int velocity = 100, double held = 1.6) {
            auto p = solo;
            for (const auto& [k, v] : more) p[k] = v;
            auto r = render(*load("instruments/pizzicato.dsp", std::move(p)).processor, 2.0, nullptr, {{0.1, 0.1 + held, key, velocity}});
            CHECK(allFinite(r.audio));
            return r.audio;
        };
        auto apartFrom = [](AudioData x, const AudioData& y) {
            for (size_t i = 0; i < x.channels[0].size(); ++i) x.channels[0][i] -= y.channels[0][i];
            return x;
        };
        const auto a = note({});
        CHECK(rms(a, 0.0, 0.09) < 1e-6);
        CHECK(peak(a) < 1.0);
        CHECK(rms(a, 0.1, 0.3) > 0.02);
        CHECK(pitchOf(a, 0.12, 0.3) == doctest::Approx(440.0).epsilon(0.02));
        CHECK(pitchOf(note({}, 57), 0.12, 0.35) == doctest::Approx(220.0).epsilon(0.02));
        // Pizzicato is short, and `ring` says how short.
        CHECK(rms(a, 1.0, 1.2) < rms(a, 0.12, 0.3) * 0.05);
        CHECK(rms(note({{"ring", 4.f}}), 1.0, 1.2) > rms(a, 1.0, 1.2) * 8);
        // A finger stops the string when the key comes up.
        CHECK(rms(note({{"ring", 4.f}, {"release", 0.03f}}, 69, 100, 0.2), 0.6, 0.8) < rms(note({{"ring", 4.f}}), 0.6, 0.8) * 0.02);
        // Brighter has more high up, and so does a harder note.
        auto edge = [](const AudioData& x) {
            AudioData y;
            y.sampleRate = x.sampleRate;
            y.channels.emplace_back(x.channels[0].begin() + static_cast<long>(0.1 * kRate), x.channels[0].begin() + static_cast<long>(0.4 * kRate));
            return (partialAt(y, 1760.0) + partialAt(y, 2200.0) + partialAt(y, 2640.0)) / partialAt(y, 440.0);
        };
        CHECK(edge(note({{"bright", 1.f}})) > edge(note({{"bright", 0.f}})) * 2);
        CHECK(edge(note({}, 69, 120)) > edge(note({}, 69, 40)) * 1.2);
        // The body is the same rings on every note, lower for the bigger instruments: the basses lift
        // a low note that the violins leave thin.
        auto lows = [&](float body) {
            const auto x = note({{"body", body}, {"ring", 2.f}}, 36);
            return partialAt(x, 65.41) / partialAt(x, 65.41 * 4);
        };
        CHECK(lows(3.f) > lows(0.f) * 3);
        // The second player is the same note a moment behind and a little out of tune.
        const auto two = apartFrom(note({{"section", 1.f}, {"loose", 30.f}, {"apart", 20.f}}), a);
        CHECK(rms(two, 0.1, 0.128) < 1e-6);
        CHECK(rms(two, 0.135, 0.3) > rms(a, 0.135, 0.3) * 0.4);
        CHECK(pitchOf(two, 0.14, 0.35) == doctest::Approx(440.0 * std::pow(2.0, 20.0 / 1200.0)).epsilon(0.004));
        const auto tight = apartFrom(note({{"section", 1.f}, {"loose", 0.f}, {"apart", 0.f}}), a);
        CHECK(rms(tight, 0.1, 0.11) > rms(a, 0.1, 0.11) * 0.3);
        CHECK(pitchOf(tight, 0.12, 0.3) == doctest::Approx(440.0).epsilon(0.004));
        // The snap is a slap at the very start of hard notes only.
        const auto slap = apartFrom(note({{"snap", 1.f}}, 69, 120), note({}, 69, 120));
        CHECK(rms(slap, 0.1, 0.106) > 0.005);
        CHECK(rms(slap, 0.2, 1.0) < rms(slap, 0.1, 0.106) * 0.01);
        CHECK(rms(apartFrom(note({{"snap", 1.f}}, 69, 50), note({}, 69, 50)), 0.1, 0.106) < 1e-6);
        // A soft note is quieter than a hard one.
        CHECK(rms(note({}, 69, 30), 0.1, 0.3) < rms(a, 0.1, 0.3) * 0.6);

        auto ref = render(*load("instruments/pizzicato.dsp").processor, 3.0, nullptr,
                          {{0.1, 0.3, 67, 100}, {0.4, 0.6, 71, 90}, {0.7, 0.9, 74, 110}, {1.0, 1.2, 79, 100}, {1.5, 2.2, 55, 100}, {1.5, 2.2, 62, 90}, {1.5, 2.2, 71, 80}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("pizzicato", ref.audio);
        checkSpeed("pizzicato (3 notes)", ref);
    }

    TEST_CASE("crystals: an echo whose every repeat is moved in pitch before it goes round again") {
        // A 440 Hz note from 0.1 to 0.2 s, then silence.
        AudioData in = sine(440.0, 2.0, 0.3);
        for (auto& ch : in.channels)
            for (size_t i = 0; i < ch.size(); ++i)
                if (i < static_cast<size_t>(0.1 * kRate) || i >= static_cast<size_t>(0.2 * kRate)) ch[i] = 0.0f;
        const std::map<std::string, float> base{{"sync", 0.f}, {"time", 400.f}, {"wide", 0.f}, {"mix", 1.f}, {"tone", 18000.f}};
        auto through = [&](std::map<std::string, float> more, double bpm = 120.0) {
            auto p = base;
            for (const auto& [k, v] : more) p[k] = v;
            auto out = render(*load("effects/crystals.dsp", std::move(p)).processor, 2.0, &in, {}, bpm).audio;
            CHECK(allFinite(out));
            return out;
        };
        // How strong one pitch is in a stretch of one side.
        auto at = [](const AudioData& a, double from, double to, double hz, int ch = 0) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            x.channels.emplace_back(a.channels[ch].begin() + static_cast<long>(from * kRate), a.channels[ch].begin() + static_cast<long>(to * kRate));
            return partialAt(x, hz);
        };
        const double said = at(in, 0.1, 0.2, 440.0);
        // The note passes as it is; the first echo is an octave up, the second two octaves.
        const auto up = through({});
        CHECK(at(up, 0.1, 0.2, 440.0) == doctest::Approx(said).epsilon(0.02));
        CHECK(rms(up, 0.25, 0.45) < 1e-4);
        CHECK(at(up, 0.5, 0.62, 880.0) > said * 0.2);
        CHECK(at(up, 0.5, 0.62, 440.0) < at(up, 0.5, 0.62, 880.0) * 0.2);
        CHECK(at(up, 0.9, 1.02, 1760.0) > said * 0.08);
        CHECK(at(up, 0.9, 1.02, 880.0) < at(up, 0.9, 1.02, 1760.0) * 0.3);
        // Downwards the echoes sink, and a fifth walks up by fifths.
        const auto down = through({{"pitch", -12.f}});
        CHECK(at(down, 0.5, 0.62, 220.0) > said * 0.4);
        CHECK(at(down, 0.9, 1.02, 110.0) > said * 0.08);
        const auto fifth = through({{"pitch", 7.f}});
        CHECK(at(fifth, 0.5, 0.62, 659.26) > said * 0.4);
        CHECK(at(fifth, 0.9, 1.02, 987.77) > said * 0.08);
        // No feedback, one answer.
        const auto once = through({{"feedback", 0.f}});
        CHECK(at(once, 0.5, 0.62, 880.0) > said * 0.2);
        CHECK(rms(once, 0.85, 1.1) < 1e-4);
        // Wide: the right side takes half as long again.
        const auto spread = through({{"wide", 1.f}, {"feedback", 0.f}});
        CHECK(at(spread, 0.5, 0.62, 880.0, 0) > said * 0.2);
        CHECK(rms(spread, 0.5, 0.62, 1) < 1e-4);
        CHECK(at(spread, 0.7, 0.82, 880.0, 1) > said * 0.2);
        // Synced, the echo is a note length of the clock: an eighth at 150 is 200 ms.
        const auto synced = through({{"sync", 1.f}, {"division", 2.f}, {"feedback", 0.f}}, 150.0);
        CHECK(at(synced, 0.3, 0.42, 880.0) > said * 0.2);
        CHECK(rms(synced, 0.5, 0.7) < 1e-4);
        // Mix 0 is the sound that came in.
        const auto ph = phrase(2.0);
        const auto dry = render(*load("effects/crystals.dsp", {{"mix", 0.f}}).processor, 2.0, &ph).audio;
        double off = 0.0;
        for (size_t i = 0; i < dry.numFrames(); ++i) off = std::max(off, std::abs(double(dry.channels[0][i]) - ph.channels[0][i]));
        CHECK(off < 1e-5);

        auto ref = render(*load("effects/crystals.dsp", {{"division", 4.f}}).processor, 2.0, &ph);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("crystals", ref.audio);
        checkSpeed("crystals", ref);
    }

    TEST_CASE("voicestrip: low cut, body, presence, de-ess, squeeze and air for a voice, each left out at rest") {
        const std::map<std::string, float> rest{{"low cut", 20.f}, {"de-ess", 0.f}, {"squeeze", 0.f}};
        // How many dB louder one pitch comes out than it went in.
        auto change = [&](double hz, std::map<std::string, float> more, double amp = 0.1) {
            auto p = rest;
            for (const auto& [k, v] : more) p[k] = v;
            const auto in = sine(hz, 1.0, amp);
            auto out = render(*load("effects/voicestrip.dsp", std::move(p)).processor, 1.0, &in).audio;
            CHECK(allFinite(out));
            return 20.0 * std::log10(rms(out, 0.5, 1.0) / rms(in, 0.5, 1.0));
        };
        // With everything at rest the sound is what came in.
        const auto ph = phrase(2.0);
        const auto same = render(*load("effects/voicestrip.dsp", rest).processor, 2.0, &ph).audio;
        double off = 0.0;
        for (size_t i = 0; i < same.numFrames(); ++i) off = std::max(off, std::abs(double(same.channels[0][i]) - ph.channels[0][i]));
        CHECK(off < 1e-4);
        // The low cut takes rumble and leaves the voice.
        CHECK(change(40.0, {{"low cut", 120.f}}) < -15.0);
        CHECK(std::abs(change(1000.0, {{"low cut", 120.f}})) < 0.2);
        // Body, presence and air are where they say.
        CHECK(change(220.0, {{"body", 6.f}}) == doctest::Approx(6.0).epsilon(0.05));
        CHECK(change(220.0, {{"body", -6.f}}) == doctest::Approx(-6.0).epsilon(0.05));
        CHECK(std::abs(change(3500.0, {{"body", 6.f}})) < 0.3);
        CHECK(change(3500.0, {{"presence", 6.f}}) == doctest::Approx(6.0).epsilon(0.05));
        CHECK(std::abs(change(220.0, {{"presence", 6.f}})) < 0.3);
        CHECK(change(15000.0, {{"air", 6.f}}) > 4.5);
        CHECK(std::abs(change(1000.0, {{"air", 6.f}})) < 0.5);
        // De-ess: a loud "s" is held down far more than a quiet one, and the voice below it is left.
        CHECK(change(8000.0, {{"de-ess", 1.f}}, 0.4) < -8.0);
        CHECK(change(8000.0, {{"de-ess", 1.f}}, 0.01) > -3.0);
        CHECK(change(8000.0, {{"de-ess", 1.f}}, 0.4) < change(8000.0, {{"de-ess", 0.3f}}, 0.4) - 3.0);
        CHECK(std::abs(change(500.0, {{"de-ess", 1.f}}, 0.4)) < 0.6);
        // Squeeze: quiet words come up and loud ones do not, so they end up closer together.
        const double quiet = change(500.0, {{"squeeze", 0.8f}}, 0.01), loud = change(500.0, {{"squeeze", 0.8f}}, 0.6);
        CHECK(quiet > 5.0);
        CHECK(loud < quiet - 8.0);
        CHECK(loud < 1.0);
        CHECK(change(500.0, {{"squeeze", 0.3f}}, 0.01) < quiet - 2.0);
        // The level is the level.
        CHECK(change(500.0, {{"level", -6.f}}) == doctest::Approx(-6.0).epsilon(0.02));

        auto ref = render(*load("effects/voicestrip.dsp", {{"presence", 3.f}, {"air", 3.f}}).processor, 2.0, &ph);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("voicestrip", ref.audio);
        checkSpeed("voicestrip", ref);
    }

    TEST_CASE("mandolin: strings in pairs, and a pick that starts going back and forth on a held key") {
        auto m = load("instruments/mandolin.dsp");
        CHECK(m.voices == 8);
        CHECK(m.processor->isInstrument());
        const std::map<std::string, float> once{{"tremolo", 0.f}, {"pair", 0.f}};
        auto note = [&](std::map<std::string, float> more, int key = 69, int velocity = 100, double held = 1.6) {
            auto p = once;
            for (const auto& [k, v] : more) p[k] = v;
            auto r = render(*load("instruments/mandolin.dsp", std::move(p)).processor, 2.0, nullptr, {{0.1, 0.1 + held, key, velocity}});
            CHECK(allFinite(r.audio));
            return r.audio;
        };
        const auto a = note({});
        CHECK(rms(a, 0.0, 0.09) < 1e-6);
        CHECK(peak(a) < 1.0);
        CHECK(rms(a, 0.1, 0.4) > 0.02);
        CHECK(pitchOf(a, 0.15, 0.4) == doctest::Approx(440.0).epsilon(0.02));
        CHECK(pitchOf(note({}, 57), 0.15, 0.45) == doctest::Approx(220.0).epsilon(0.02));
        // One stroke dies away, sooner with a shorter ring, and at once when the key comes up.
        CHECK(rms(a, 1.3, 1.6) < rms(a, 0.15, 0.4) * 0.5);
        CHECK(rms(note({{"ring", 0.4f}}), 1.0, 1.3) < rms(a, 1.0, 1.3) * 0.05);
        CHECK(rms(note({{"release", 0.03f}}, 69, 100, 0.2), 0.6, 0.8) < rms(a, 0.6, 0.8) * 0.02);
        // The pair: with the two strings apart there are two notes that far apart; together, one.
        const double under = 440.0 * std::pow(2.0, -10.0 / 1200.0), over = 440.0 * std::pow(2.0, 10.0 / 1200.0);
        const auto wide = note({{"pair", 20.f}, {"ring", 8.f}}), one = note({{"ring", 8.f}});
        CHECK(partialAt(wide, under) > partialAt(one, under) * 3);
        CHECK(partialAt(wide, over) > partialAt(one, over) * 3);
        CHECK(partialAt(one, 440.0) > partialAt(wide, 440.0) * 3);
        // Tremolo: nothing new until the key has been held for `wait`, then a stroke every so often
        // that keeps a short note sounding for as long as the key is down.
        const auto quick = note({{"ring", 0.25f}});
        const auto trem = note({{"ring", 0.25f}, {"tremolo", 8.f}, {"wait", 0.4f}});
        double off = 0.0;
        for (size_t i = 0; i < static_cast<size_t>(0.49 * kRate); ++i) off = std::max(off, std::abs(double(trem.channels[0][i]) - quick.channels[0][i]));
        CHECK(off < 1e-6);
        CHECK(rms(trem, 1.2, 1.6) > rms(quick, 1.2, 1.6) * 30);
        CHECK(rms(trem, 1.2, 1.6) > rms(trem, 0.1, 0.3) * 0.3);
        // The strokes come at the speed it says: count the moments the level jumps.
        auto strokes = [](const AudioData& x, double from, double to) {
            int n = 0;
            double before = 1e9;
            for (double t = from; t < to; t += 0.01) {
                const double now = peak(AudioData{x.sampleRate, {std::vector<float>(x.channels[0].begin() + static_cast<long>(t * kRate), x.channels[0].begin() + static_cast<long>((t + 0.01) * kRate))}});
                if (now > before * 1.5) ++n;
                before = now;
            }
            return n;
        };
        CHECK(strokes(trem, 0.6, 1.6) == 8);
        CHECK(strokes(note({{"ring", 0.25f}, {"tremolo", 5.f}, {"wait", 0.4f}}), 0.6, 1.6) == 5);
        // It stops with the key.
        CHECK(rms(note({{"ring", 0.25f}, {"tremolo", 8.f}, {"wait", 0.1f}, {"release", 0.03f}}, 69, 100, 0.8), 1.3, 1.6) < 1e-5);
        // Brighter has more high up, and a soft note is quieter.
        auto edge = [](const AudioData& x) { return (partialAt(x, 2200.0) + partialAt(x, 2640.0) + partialAt(x, 3080.0)) / partialAt(x, 440.0); };
        CHECK(edge(note({{"bright", 1.f}, {"ring", 8.f}})) > edge(note({{"bright", 0.f}, {"ring", 8.f}})) * 1.5);
        CHECK(rms(note({}, 69, 30), 0.1, 0.4) < rms(a, 0.1, 0.4) * 0.6);

        auto ref = render(*load("instruments/mandolin.dsp").processor, 3.0, nullptr,
                          {{0.1, 0.3, 67, 100}, {0.35, 0.55, 71, 90}, {0.6, 0.8, 74, 110}, {0.9, 2.6, 79, 100}, {1.4, 2.6, 62, 90}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("mandolin", ref.audio);
        checkSpeed("mandolin (2 notes)", ref);
    }

    TEST_CASE("align: a track made late by milliseconds and samples, each side by itself, and flipped over") {
        const auto ph = phrase(1.0);
        auto through = [&](std::map<std::string, float> p) {
            auto out = render(*load("effects/align.dsp", std::move(p)).processor, 1.0, &ph).audio;
            CHECK(allFinite(out));
            return out;
        };
        // The furthest the output is from the input moved `by` samples and turned by `sign`.
        auto offBy = [&](const AudioData& out, int ch, size_t by, double sign) {
            double off = 0.0;
            for (size_t i = by; i < out.numFrames(); ++i) off = std::max(off, std::abs(double(out.channels[ch][i]) - sign * ph.channels[ch][i - by]));
            return off;
        };
        // At rest the sound is what came in.
        const auto same = through({});
        CHECK(offBy(same, 0, 0, 1.0) < 1e-6);
        CHECK(offBy(same, 1, 0, 1.0) < 1e-6);
        // 2 ms at 48 kHz is 96 samples, and fine adds whole samples to that.
        const auto late = through({{"delay", 2.f}});
        CHECK(offBy(late, 0, 96, 1.0) < 1e-5);
        CHECK(offBy(late, 1, 96, 1.0) < 1e-5);
        CHECK(offBy(late, 0, 95, 1.0) > 1e-3);
        for (size_t i = 0; i < 96; ++i) CHECK(std::abs(late.channels[0][i]) < 1e-6);
        CHECK(offBy(through({{"delay", 2.f}, {"fine", 7.f}}), 0, 103, 1.0) < 1e-5);
        CHECK(offBy(through({{"fine", 1.f}}), 0, 1, 1.0) < 1e-6);
        // Each side by itself.
        const auto lean = through({{"left", 1.f}, {"right", 0.5f}});
        CHECK(offBy(lean, 0, 48, 1.0) < 1e-5);
        CHECK(offBy(lean, 1, 24, 1.0) < 1e-5);
        const auto both = through({{"delay", 1.f}, {"right", 1.f}});
        CHECK(offBy(both, 0, 48, 1.0) < 1e-5);
        CHECK(offBy(both, 1, 96, 1.0) < 1e-5);
        // Flipped over, and late and flipped.
        CHECK(offBy(through({{"flip", 1.f}}), 0, 0, -1.0) < 1e-6);
        CHECK(offBy(through({{"flip", 1.f}, {"delay", 2.f}}), 1, 96, -1.0) < 1e-5);
        // A part of a sample is a part of a sample: a tone a quarter of a millisecond late is that far round.
        const auto tone = sine(1000.0, 1.0, 0.25);
        auto moved = render(*load("effects/align.dsp", {{"delay", 0.26f}}).processor, 1.0, &tone).audio;
        double worst = 0.0;
        for (size_t i = 24000; i < moved.numFrames(); ++i)
            worst = std::max(worst, std::abs(double(moved.channels[0][i]) - 0.25 * std::sin(2 * std::numbers::pi * 1000.0 * (double(i) / kRate - 0.00026))));
        CHECK(worst < 2e-3);

        auto ref = render(*load("effects/align.dsp", {{"delay", 3.f}, {"right", 0.4f}, {"flip", 1.f}}).processor, 1.0, &ph);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("align", ref.audio);
        checkSpeed("align", ref);
    }

    TEST_CASE("mixbus: glue, a tip of the tone, width, and loudness against a ceiling nothing goes over") {
        const std::map<std::string, float> rest{{"glue", 0.f}, {"ceiling", 0.f}};
        auto through = [&](std::map<std::string, float> more, const AudioData& in) {
            auto p = rest;
            for (const auto& [k, v] : more) p[k] = v;
            auto out = render(*load("effects/mixbus.dsp", std::move(p)).processor, double(in.numFrames()) / kRate, &in).audio;
            CHECK(allFinite(out));
            return out;
        };
        auto change = [&](double hz, std::map<std::string, float> more, double amp = 0.05) {
            const auto in = sine(hz, 1.0, amp);
            return 20.0 * std::log10(rms(through(std::move(more), in), 0.5, 1.0) / rms(in, 0.5, 1.0));
        };
        // At rest the sound is what came in.
        const auto ph = phrase(2.0);
        const auto same = through({}, ph);
        double off = 0.0;
        for (size_t i = 0; i < same.numFrames(); ++i) off = std::max(off, std::abs(double(same.channels[0][i]) - ph.channels[0][i]));
        CHECK(off < 1e-5);
        // Tone tips the mix: all the way up is 6 dB more at the top and 6 less at the bottom.
        CHECK(change(12000.0, {{"tone", 1.f}}) == doctest::Approx(6.0).epsilon(0.08));
        CHECK(change(40.0, {{"tone", 1.f}}) == doctest::Approx(-6.0).epsilon(0.08));
        CHECK(change(12000.0, {{"tone", -0.5f}}) == doctest::Approx(-3.0).epsilon(0.1));
        // Glue: quiet passages come up, loud ones do not, so they end up closer together.
        const double quiet = change(300.0, {{"glue", 1.f}}, 0.01), full = change(300.0, {{"glue", 1.f}}, 0.5);
        CHECK(quiet > 4.0);
        CHECK(full < quiet - 6.0);
        // Width: a sound on one side only is in the middle at 0, where it was at 1, and further out beyond.
        AudioData leftOnly = sine(300.0, 1.0, 0.2);
        std::fill(leftOnly.channels[1].begin(), leftOnly.channels[1].end(), 0.0f);
        const auto mono = through({{"width", 0.f}}, leftOnly);
        CHECK(rms(mono, 0.5, 1.0, 0) == doctest::Approx(rms(mono, 0.5, 1.0, 1)).epsilon(0.001));
        CHECK(rms(mono, 0.5, 1.0, 0) == doctest::Approx(rms(leftOnly, 0.5, 1.0, 0) * 0.5).epsilon(0.01));
        const auto as = through({{"width", 1.f}}, leftOnly);
        CHECK(rms(as, 0.5, 1.0, 1) < 1e-6);
        const auto wider = through({{"width", 1.5f}}, leftOnly);
        CHECK(rms(wider, 0.5, 1.0, 0) == doctest::Approx(rms(leftOnly, 0.5, 1.0, 0) * 1.25).epsilon(0.01));
        // Loud turns a quiet sound up by what it says.
        CHECK(change(300.0, {{"loud", 6.f}}) == doctest::Approx(6.0).epsilon(0.02));
        // Nothing goes over the ceiling, however hard it is pushed, and a loud sound sits right at it.
        const auto hot = sine(300.0, 1.0, 0.9);
        for (float ceilingDb : {0.f, -1.f, -6.f}) {
            const double top = std::pow(10.0, ceilingDb / 20.0);
            const auto pushed = through({{"loud", 12.f}, {"ceiling", ceilingDb}}, hot);
            CHECK(peak(pushed) <= top * 1.0001);
            CHECK(peak(pushed) > top * 0.97);
            const auto music = through({{"loud", 12.f}, {"ceiling", ceilingDb}, {"glue", 0.6f}, {"tone", 0.5f}, {"width", 1.5f}}, ph);
            CHECK(peak(music) <= top * 1.0001);
        }
        // Both sides come down together, so the picture does not lean when one side peaks.
        AudioData uneven = sine(300.0, 1.0, 0.9);
        for (auto& v : uneven.channels[1]) v *= 0.25f;
        const auto held = through({{"loud", 9.f}}, uneven);
        CHECK(rms(held, 0.5, 1.0, 1) / rms(held, 0.5, 1.0, 0) == doctest::Approx(0.25).epsilon(0.02));
        // A shorter release lets go sooner after a peak.
        AudioData burst = sine(300.0, 1.0, 0.05);
        for (auto& ch : burst.channels)
            for (size_t i = static_cast<size_t>(0.3 * kRate); i < static_cast<size_t>(0.32 * kRate); ++i) ch[i] *= 18.0f;
        CHECK(rms(through({{"loud", 12.f}, {"release", 20.f}}, burst), 0.36, 0.4) > rms(through({{"loud", 12.f}, {"release", 500.f}}, burst), 0.36, 0.4) * 1.5);

        auto ref = render(*load("effects/mixbus.dsp", {{"glue", 0.5f}, {"tone", 0.3f}, {"width", 1.2f}, {"loud", 6.f}}).processor, 2.0, &ph);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("mixbus", ref.audio);
        checkSpeed("mixbus", ref);
    }

    TEST_CASE("slideguitar: one string under a slide, scooped into, slid between held notes, with a bar that shakes") {
        auto m = load("instruments/slideguitar.dsp");
        CHECK(m.voices == 1);
        CHECK(m.processor->isInstrument());
        const std::map<std::string, float> plain{{"scoop", 0.f}, {"vibrato", 0.f}, {"bar", 0.f}, {"drive", 0.f}};
        auto play = [&](std::map<std::string, float> more, std::vector<Note> notes = {{0.1, 1.7, 57, 100}}) {
            auto p = plain;
            for (const auto& [k, v] : more) p[k] = v;
            auto r = render(*load("instruments/slideguitar.dsp", std::move(p)).processor, 2.0, nullptr, std::move(notes));
            CHECK(allFinite(r.audio));
            return r.audio;
        };
        auto part = [](const AudioData& x, double from, double to) {
            AudioData y;
            y.sampleRate = x.sampleRate;
            y.channels.emplace_back(x.channels[0].begin() + static_cast<long>(from * kRate), x.channels[0].begin() + static_cast<long>(to * kRate));
            return y;
        };
        const auto a = play({});
        CHECK(rms(a, 0.0, 0.09) < 1e-6);
        CHECK(peak(a) < 1.0);
        CHECK(rms(a, 0.2, 0.6) > 0.02);
        CHECK(pitchOf(a, 0.3, 0.6) == doctest::Approx(220.0).epsilon(0.01));
        CHECK(pitchOf(play({}, {{0.1, 1.7, 64, 100}}), 0.3, 0.6) == doctest::Approx(329.63).epsilon(0.01));
        // The string rings for as long as the key is held and stops soon after.
        CHECK(rms(a, 1.4, 1.7) > rms(a, 0.2, 0.5) * 0.15);
        CHECK(rms(a, 1.95, 2.0) < rms(a, 1.4, 1.7) * 0.2);
        CHECK(rms(play({{"ring", 0.5f}}), 1.4, 1.7) < rms(a, 1.4, 1.7) * 0.05);
        // The scoop: a picked note starts below and is on the note a moment later.
        const auto scooped = play({{"scoop", 5.f}});
        auto cycles = [](const AudioData& x, double from, double to) {
            int n = 0;
            const auto& c = x.channels[0];
            for (size_t i = static_cast<size_t>(from * kRate) + 1; i < static_cast<size_t>(to * kRate); ++i) n += c[i - 1] <= 0.0f && c[i] > 0.0f;
            return n;
        };
        CHECK(cycles(scooped, 0.1, 0.2) <= cycles(a, 0.1, 0.2) - 2);
        CHECK(pitchOf(scooped, 0.6, 0.9) == doctest::Approx(220.0).epsilon(0.01));
        // A second key over the first: the bar slides there, and with a long glide it is still on its way.
        const std::vector<Note> two{{0.1, 1.0, 57, 100}, {0.8, 1.9, 64, 100}};
        const auto slow = play({{"glide", 1.f}}, two), quick = play({{"glide", 0.03f}}, two);
        CHECK(pitchOf(slow, 0.5, 0.75) == doctest::Approx(220.0).epsilon(0.01));
        const double onTheWay = pitchOf(slow, 0.95, 1.05, 150, 500);
        CHECK(onTheWay > 230.0);
        CHECK(onTheWay < 320.0);
        CHECK(pitchOf(slow, 1.7, 1.95) > 312.0);
        CHECK(pitchOf(slow, 1.7, 1.95) < 331.0);
        CHECK(pitchOf(quick, 0.95, 1.05, 150, 500) == doctest::Approx(329.63).epsilon(0.015));
        // What was ringing bends with the bar: the second note is there without having to be loud again.
        CHECK(rms(slow, 1.5, 1.8) > rms(slow, 0.5, 0.75) * 0.2);
        // The bar hisses while it moves and is silent when it is still.
        auto hissed = play({{"glide", 1.f}, {"bar", 1.f}}, two);
        for (size_t i = 0; i < hissed.channels[0].size(); ++i) hissed.channels[0][i] -= slow.channels[0][i];
        CHECK(rms(hissed, 0.9, 1.1) > 0.0005);
        CHECK(rms(hissed, 0.4, 0.75) < rms(hissed, 0.9, 1.1) * 0.02);
        // The bar shakes on a held note after a wait.
        const auto v = play({{"vibrato", 1.f}, {"wait", 0.8f}});
        CHECK(partialAt(part(v, 0.2, 0.45), 220.0) == doctest::Approx(partialAt(part(a, 0.2, 0.45), 220.0)).epsilon(0.05));
        CHECK(partialAt(part(v, 1.0, 1.7), 220.0) < partialAt(part(a, 1.0, 1.7), 220.0) * 0.9);
        // Brighter has more high up; drive bends the sound and holds a loud note back.
        auto edge = [](const AudioData& x) { return (partialAt(x, 1760.0) + partialAt(x, 2200.0) + partialAt(x, 2640.0)) / partialAt(x, 220.0); };
        CHECK(edge(play({{"bright", 1.f}})) > edge(play({{"bright", 0.f}})) * 2);
        const auto driven = play({{"drive", 1.f}});
        CHECK(rms(driven, 1.0, 1.5) > rms(a, 1.0, 1.5) * 1.5);
        CHECK(rms(driven, 0.12, 0.2) / rms(driven, 1.0, 1.5) < rms(a, 0.12, 0.2) / rms(a, 1.0, 1.5) * 0.8);
        // A soft note is quieter than a hard one.
        CHECK(rms(play({}, {{0.1, 1.7, 57, 30}}), 0.2, 0.6) < rms(a, 0.2, 0.6) * 0.6);

        auto ref = render(*load("instruments/slideguitar.dsp").processor, 3.0, nullptr,
                          {{0.1, 0.8, 52, 100}, {0.6, 1.4, 57, 90}, {1.2, 2.0, 59, 110}, {2.1, 2.8, 64, 100}});
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("slideguitar", ref.audio);
        checkSpeed("slideguitar", ref);
    }

    TEST_CASE("room: the first bounces off the walls and no tail, sooner or later with the size of the room") {
        const auto click = impulse(1.0);
        auto through = [&](std::map<std::string, float> p, const AudioData& in) {
            auto out = render(*load("effects/room.dsp", std::move(p)).processor, double(in.numFrames()) / kRate, &in).audio;
            CHECK(allFinite(out));
            return out;
        };
        // The first sample after the click itself that is not silent, in milliseconds.
        auto firstBounce = [](const AudioData& a, int ch) {
            for (size_t i = 1; i < a.numFrames(); ++i)
                if (std::abs(a.channels[ch][i]) > 1e-6) return 1000.0 * double(i) / kRate;
            return -1.0;
        };
        auto lastSound = [](const AudioData& a, int ch) {
            for (size_t i = a.numFrames(); i-- > 1;)
                if (std::abs(a.channels[ch][i]) > 1e-4) return 1000.0 * double(i) / kRate;
            return -1.0;
        };
        // Hard walls, the middle size (scale 1 is at size 0.568): the bounces are where they should be.
        const float one = 0.568f;
        const auto hard = through({{"size", one}, {"soften", 0.f}, {"damp", 18000.f}, {"mix", 1.f}}, click);
        CHECK(hard.channels[0][0] == doctest::Approx(0.75));
        CHECK(firstBounce(hard, 0) == doctest::Approx(7.1).epsilon(0.03));
        CHECK(firstBounce(hard, 1) == doctest::Approx(8.3).epsilon(0.03));
        CHECK(lastSound(hard, 0) < 46.0);
        CHECK(lastSound(hard, 0) > 38.0);
        // A bigger room answers later and a smaller one sooner.
        const auto big = through({{"size", 1.f}, {"soften", 0.f}, {"mix", 1.f}}, click);
        const auto small = through({{"size", 0.f}, {"soften", 0.f}, {"mix", 1.f}}, click);
        CHECK(firstBounce(big, 0) == doctest::Approx(7.1 * 2.5).epsilon(0.03));
        CHECK(firstBounce(small, 0) == doctest::Approx(7.1 * 0.3).epsilon(0.05));
        CHECK(lastSound(small, 0) < 16.0);
        // There is no tail, even softened and in the biggest room.
        const auto soft = through({{"size", 1.f}, {"soften", 1.f}, {"mix", 1.f}}, click);
        CHECK(rms(soft, 0.02, 0.12) > 1e-4);
        CHECK(rms(soft, 0.4, 1.0) < 1e-6);
        // Softening spreads a bounce out: its highest point is lower and the same energy is there.
        const auto softOne = through({{"size", one}, {"soften", 1.f}, {"damp", 18000.f}, {"mix", 1.f}}, click);
        auto top = [](const AudioData& a) {
            double m = 0.0;
            for (size_t i = 1; i < a.numFrames(); ++i) m = std::max(m, std::abs(double(a.channels[0][i])));
            return m;
        };
        CHECK(top(softOne) < top(hard) * 0.8);
        CHECK(rms(softOne, 0.001, 0.2) == doctest::Approx(rms(hard, 0.001, 0.2)).epsilon(0.1));
        // The walls take the top.
        const auto hiss = sine(9000.0, 1.0, 0.2), hum = sine(300.0, 1.0, 0.2);
        auto wet = [&](const AudioData& in, float damp) {
            auto out = through({{"mix", 1.f}, {"damp", damp}}, in);
            for (size_t i = 0; i < out.numFrames(); ++i) out.channels[0][i] -= 0.75f * in.channels[0][i];
            return rms(out, 0.5, 1.0);
        };
        CHECK(wet(hiss, 1500.f) < wet(hiss, 18000.f) * 0.4);
        CHECK(wet(hum, 1500.f) > wet(hum, 18000.f) * 0.85);
        // Each side has its own bounces, or with width 0 the same ones.
        auto sidesApart = [](const AudioData& a) {
            double d = 0.0;
            for (size_t i = 0; i < a.numFrames(); ++i) d = std::max(d, std::abs(double(a.channels[0][i]) - a.channels[1][i]));
            return d;
        };
        CHECK(sidesApart(hard) > 0.3);
        CHECK(sidesApart(through({{"soften", 0.f}, {"width", 0.f}, {"mix", 1.f}}, click)) < 1e-6);
        // Mix 0 is the sound that came in.
        const auto ph = phrase(2.0);
        const auto dry = through({{"mix", 0.f}}, ph);
        double off = 0.0;
        for (size_t i = 0; i < dry.numFrames(); ++i) off = std::max(off, std::abs(double(dry.channels[0][i]) - ph.channels[0][i]));
        CHECK(off < 1e-5);

        auto ref = render(*load("effects/room.dsp", {{"mix", 0.5f}}).processor, 2.0, &ph);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("room", ref.audio);
        checkSpeed("room", ref);
    }

    TEST_CASE("expander: quiet sound is turned down more the quieter it is, and loud sound is left alone") {
        auto through = [&](std::map<std::string, float> p, const AudioData& in) {
            auto out = render(*load("effects/expander.dsp", std::move(p)).processor, double(in.numFrames()) / kRate, &in).audio;
            CHECK(allFinite(out));
            return out;
        };
        const auto loud = sine(1000.0, 1.0, 0.1);      // -20 dB
        const auto quiet = sine(1000.0, 1.0, 0.00316f); // -50 dB
        auto kept = [&](std::map<std::string, float> p, const AudioData& in) { return rms(through(std::move(p), in), 0.5, 1.0) / rms(in, 0.5, 1.0); };
        // Over the threshold nothing happens, at any ratio.
        CHECK(kept({{"threshold", -30.f}, {"ratio", 8.f}}, loud) == doctest::Approx(1.0).epsilon(0.001));
        // 20 dB under the threshold at 2 to 1 is 20 dB more down; at 1.5 to 1 it is 10.
        CHECK(kept({{"threshold", -30.f}, {"ratio", 2.f}}, quiet) == doctest::Approx(0.1).epsilon(0.12));
        CHECK(kept({{"threshold", -30.f}, {"ratio", 1.5f}}, quiet) == doctest::Approx(0.316).epsilon(0.08));
        // The range is the most it ever takes.
        CHECK(kept({{"threshold", -30.f}, {"ratio", 8.f}, {"range", 12.f}}, quiet) == doctest::Approx(0.251).epsilon(0.02));
        CHECK(kept({{"threshold", -30.f}, {"ratio", 8.f}}, quiet) == doctest::Approx(0.01).epsilon(0.02));
        CHECK(kept({{"threshold", -30.f}, {"ratio", 8.f}, {"range", 0.f}}, quiet) == doctest::Approx(1.0).epsilon(0.001));
        // A ratio of 1 is the sound as it came, sample for sample.
        const auto ph = phrase(1.0);
        const auto same = through({{"ratio", 1.f}, {"threshold", 0.f}}, ph);
        double off = 0.0;
        for (size_t i = 0; i < ph.numFrames(); ++i) off = std::max(off, std::abs(double(same.channels[0][i]) - ph.channels[0][i]));
        CHECK(off < 1e-6);
        // A lower threshold leaves the quiet tone alone.
        CHECK(kept({{"threshold", -60.f}, {"ratio", 4.f}}, quiet) == doctest::Approx(1.0).epsilon(0.001));

        // Loud for half a second and then 40 dB down: the release sets how fast it sinks.
        AudioData fall = sine(440.0, 2.0, 0.5);
        const auto drop = static_cast<size_t>(0.5 * kRate);
        for (auto& ch : fall.channels)
            for (size_t i = drop; i < ch.size(); ++i) ch[i] *= 0.01f;
        const auto quick = through({{"threshold", -30.f}, {"ratio", 3.f}, {"release", 20.f}}, fall);
        const auto slow = through({{"threshold", -30.f}, {"ratio", 3.f}, {"release", 800.f}}, fall);
        CHECK(rms(quick, 0.1, 0.45) == doctest::Approx(rms(fall, 0.1, 0.45)).epsilon(0.001));
        CHECK(rms(quick, 0.7, 0.8) < rms(fall, 0.7, 0.8) * 0.08);
        CHECK(rms(slow, 0.7, 0.8) > rms(quick, 0.7, 0.8) * 4.0);
        CHECK(rms(slow, 0.7, 0.8) < rms(fall, 0.7, 0.8));
        // Both sides move together.
        CHECK(rms(quick, 0.7, 0.8, 1) == doctest::Approx(rms(quick, 0.7, 0.8, 0)).epsilon(0.01));
        // And back up again when the sound is: quiet, then loud, the attack sets how soon it is whole.
        AudioData rise = sine(440.0, 1.0, 0.5);
        for (auto& ch : rise.channels)
            for (size_t i = 0; i < drop; ++i) ch[i] *= 0.01f;
        const auto fast = through({{"threshold", -30.f}, {"ratio", 3.f}, {"attack", 0.5f}}, rise);
        const auto late = through({{"threshold", -30.f}, {"ratio", 3.f}, {"attack", 100.f}}, rise);
        CHECK(rms(fast, 0.51, 0.53) == doctest::Approx(rms(rise, 0.51, 0.53)).epsilon(0.03));
        CHECK(rms(late, 0.51, 0.53) < rms(rise, 0.51, 0.53) * 0.5);
        CHECK(rms(late, 0.9, 1.0) == doctest::Approx(rms(rise, 0.9, 1.0)).epsilon(0.02));

        const auto longer = phrase(2.0);
        auto ref = render(*load("effects/expander.dsp", {{"threshold", -18.f}, {"ratio", 3.f}, {"range", 30.f}}).processor, 2.0, &longer);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("expander", ref.audio);
        checkSpeed("expander", ref);
    }

    TEST_CASE("musicbox: teeth in pairs that shimmer, a chime that is gone in a moment, the click of the pin and a case that sings along") {
        auto m = load("instruments/musicbox.dsp");
        CHECK(m.voices == 10);
        CHECK(m.processor->isInstrument());
        auto pluck = [](std::map<std::string, float> params, int velocity = 100, int key = 69) {
            auto r = render(*load("instruments/musicbox.dsp", std::move(params)).processor, 2.0, nullptr, {{0.1, 1.9, key, velocity}});
            CHECK(allFinite(r.audio));
            CHECK(peak(r.audio) < 1.0);
            return r.audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        const std::map<std::string, float> bare{{"pair", 0.f}, {"pin", 0.f}, {"case", 0.f}};
        auto with = [&](std::map<std::string, float> more) {
            auto p = bare;
            for (const auto& [k, v] : more) p[k] = v;
            return p;
        };
        const auto a = pluck({});
        CHECK(rms(a, 0.0, 0.09) < 1e-6);
        CHECK(rms(a, 0.1, 0.3) > 0.02);
        CHECK(pitchOf(a, 0.3, 0.5) == doctest::Approx(440.0).epsilon(0.01));
        const auto plain = pluck(bare);
        CHECK(pitchOf(plain, 0.3, 0.8) == doctest::Approx(440.0).epsilon(0.005));
        CHECK(pitchOf(pluck(bare, 100, 81), 0.3, 0.8) == doctest::Approx(880.0).epsilon(0.01));
        // Both sides are the same.
        CHECK(rms(a, 0.1, 0.5, 1) == doctest::Approx(rms(a, 0.1, 0.5, 0)).epsilon(0.001));
        // It dies away, `ring` says how fast, and a high tooth rings for less time than a low one.
        CHECK(rms(plain, 1.6, 1.9) < rms(plain, 0.1, 0.3) * 0.08);
        CHECK(rms(pluck(with({{"ring", 6.f}})), 1.6, 1.9) > rms(plain, 1.6, 1.9) * 5.0);
        const auto high = pluck(bare, 100, 93), low = pluck(bare, 100, 57);
        CHECK(rms(high, 1.0, 1.2) / rms(high, 0.1, 0.3) < rms(low, 1.0, 1.2) / rms(low, 0.1, 0.3) * 0.5);
        // The chime sits at 6.27 times the note, more of it with a bright tooth, and is gone long before the note.
        const double chime = 440.0 * 6.27;
        const auto early = part(plain, 0.1, 0.16), later = part(plain, 0.6, 1.0);
        CHECK(partialAt(early, chime) > partialAt(early, 440.0) * 0.02);
        CHECK(partialAt(later, chime) / partialAt(later, 440.0) < partialAt(early, chime) / partialAt(early, 440.0) * 0.05);
        CHECK(partialAt(part(plain, 0.2, 0.6), 880.0) < partialAt(part(plain, 0.2, 0.6), 440.0) * 0.02);
        const auto glassy = part(pluck(with({{"tooth", 1.f}})), 0.1, 0.16), dull = part(pluck(with({{"tooth", 0.f}})), 0.1, 0.16);
        CHECK(partialAt(glassy, chime) > partialAt(dull, chime) * 2.5);
        // Two teeth a little apart beat so many times a second: at 4 the note is nearly gone an eighth of a second in.
        const auto paired = pluck(with({{"pair", 4.f}}));
        CHECK(rms(paired, 0.215, 0.235) < rms(plain, 0.215, 0.235) * 0.25);
        CHECK(rms(paired, 0.34, 0.36) == doctest::Approx(rms(plain, 0.34, 0.36)).epsilon(0.08));
        CHECK(rms(paired, 0.465, 0.485) < rms(plain, 0.465, 0.485) * 0.25);
        // The pin clicks high above a low note in its first few thousandths of a second.
        const auto clicked = pluck(with({{"pin", 1.f}, {"tooth", 0.f}}), 100, 57), quiet = pluck(with({{"tooth", 0.f}}), 100, 57);
        AudioData snap = clicked;
        for (size_t c = 0; c < snap.channels.size(); ++c)
            for (size_t n = 0; n < snap.numFrames(); ++n) snap.channels[c][n] -= quiet.channels[c][n];
        CHECK(rms(snap, 0.1, 0.104) > 0.003);
        CHECK(rms(snap, 0.2, 0.3) < rms(snap, 0.1, 0.104) * 0.01);
        CHECK(bandAt(part(snap, 0.09, 0.11), 4000.0, 14000.0) > bandAt(part(snap, 0.09, 0.11), 100.0, 1500.0) * 3.0);
        // The case sings along with a note near one of its rings and leaves a far one nearly alone.
        CHECK(rms(pluck(with({{"case", 1.f}})), 0.2, 0.5) > rms(plain, 0.2, 0.5) * 1.2);
        const auto far = pluck(bare, 100, 96);
        CHECK(rms(pluck(with({{"case", 1.f}}), 100, 96), 0.15, 0.3) == doctest::Approx(rms(far, 0.15, 0.3)).epsilon(0.12));
        // A soft pluck is quieter than a hard one.
        CHECK(rms(pluck({}, 30), 0.1, 0.3) < rms(a, 0.1, 0.3) * 0.7);
        // The key comes up and the note rings on, unless the release is short.
        auto let = render(*load("instruments/musicbox.dsp", bare).processor, 1.0, nullptr, {{0.1, 0.2, 69, 100}}).audio;
        CHECK(rms(let, 0.5, 0.7) > rms(plain, 0.5, 0.7) * 0.5);
        auto cut = render(*load("instruments/musicbox.dsp", {{"release", 0.02f}}).processor, 1.0, nullptr, {{0.1, 0.3, 69, 100}}).audio;
        CHECK(rms(cut, 0.5, 1.0) < 1e-4);
        // Nothing sounds when the instrument is loaded and no key has been played.
        auto idle = render(*load("instruments/musicbox.dsp").processor, 0.5, nullptr, {}).audio;
        CHECK(peak(idle) < 1e-6);

        auto ref = render(*load("instruments/musicbox.dsp", {{"pin", 0.5f}}).processor, 2.0, nullptr, {{0.1, 0.4, 72, 100}, {0.5, 0.8, 79, 90}, {0.9, 1.2, 88, 110}, {1.3, 1.6, 84, 80}});
        CHECK(peak(ref.audio) < 0.98);
        checkReference("musicbox", ref.audio);
        checkSpeed("musicbox", ref);
    }

    TEST_CASE("dynamiceq: a band that is left alone while it is quiet and moved as it gets loud") {
        auto through = [&](std::map<std::string, float> p, const AudioData& in) {
            auto out = render(*load("effects/dynamiceq.dsp", std::move(p)).processor, double(in.numFrames()) / kRate, &in).audio;
            CHECK(allFinite(out));
            return out;
        };
        auto kept = [&](std::map<std::string, float> p, const AudioData& in) { return rms(through(std::move(p), in), 0.5, 1.0) / rms(in, 0.5, 1.0); };
        const auto loud = sine(3000.0, 1.0, 0.5);       // -6 dB, 24 over the threshold
        const auto some = sine(3000.0, 1.0, 0.0631f);   // -24 dB, 6 over
        const auto quiet = sine(3000.0, 1.0, 0.01f);    // -40 dB, under it
        // Under the threshold nothing moves; well over it the band is down by the whole amount; half way, by half.
        CHECK(kept({}, quiet) == doctest::Approx(1.0).epsilon(0.001));
        CHECK(kept({}, loud) == doctest::Approx(std::pow(10.0, -6.0 / 20.0)).epsilon(0.02));
        CHECK(kept({}, some) == doctest::Approx(std::pow(10.0, -3.0 / 20.0)).epsilon(0.04));
        CHECK(kept({{"amount", -18.f}}, loud) == doctest::Approx(std::pow(10.0, -18.0 / 20.0)).epsilon(0.03));
        // Turned the other way it lifts the band when it is loud.
        CHECK(kept({{"amount", 6.f}}, sine(3000.0, 1.0, 0.25)) == doctest::Approx(std::pow(10.0, 6.0 / 20.0)).epsilon(0.02));
        CHECK(kept({{"amount", 6.f}}, quiet) == doctest::Approx(1.0).epsilon(0.001));
        // The threshold says where that starts.
        CHECK(kept({{"threshold", -60.f}}, quiet) == doctest::Approx(std::pow(10.0, -6.0 / 20.0)).epsilon(0.02));
        CHECK(kept({{"threshold", 0.f}}, loud) == doctest::Approx(1.0).epsilon(0.001));
        // A loud sound somewhere else does not move the band, and is not moved by it.
        CHECK(kept({}, sine(200.0, 1.0, 0.5)) == doctest::Approx(1.0).epsilon(0.01));
        AudioData two = sine(200.0, 1.0, 0.3);
        const auto top = sine(3000.0, 1.0, 0.3);
        for (size_t c = 0; c < two.channels.size(); ++c)
            for (size_t n = 0; n < two.numFrames(); ++n) two.channels[c][n] += top.channels[c][n];
        const auto tamed = through({{"amount", -12.f}}, two);
        CHECK(partialAt(tamed, 200.0) == doctest::Approx(partialAt(two, 200.0)).epsilon(0.03));
        CHECK(partialAt(tamed, 3000.0) == doctest::Approx(partialAt(two, 3000.0) * std::pow(10.0, -12.0 / 20.0)).epsilon(0.05));
        // A sharp band reaches less far to each side than a wide one.
        const auto beside = sine(2000.0, 1.0, 0.5);
        CHECK(kept({{"sharp", 8.f}, {"amount", -12.f}}, beside) > kept({{"sharp", 0.7f}, {"amount", -12.f}}, beside) * 1.5);
        // The band by itself, to find the place.
        const auto only = through({{"listen", 1.f}}, two);
        CHECK(partialAt(only, 3000.0) == doctest::Approx(partialAt(two, 3000.0)).epsilon(0.03));
        CHECK(partialAt(only, 200.0) < partialAt(two, 200.0) * 0.06);
        // With no amount the sound is as it came, sample for sample.
        const auto ph = phrase(1.0);
        const auto same = through({{"amount", 0.f}, {"threshold", -70.f}}, ph);
        double off = 0.0;
        for (size_t i = 0; i < ph.numFrames(); ++i) off = std::max(off, std::abs(double(same.channels[1][i]) - ph.channels[1][i]));
        CHECK(off < 1e-6);
        // Loud and then quiet: the release says how long the band stays down afterwards.
        AudioData fall = sine(3000.0, 2.0, 0.5);
        const auto drop = static_cast<size_t>(0.5 * kRate);
        for (auto& ch : fall.channels)
            for (size_t i = drop; i < ch.size(); ++i) ch[i] *= 0.01f;
        const auto quick = through({{"amount", -12.f}, {"release", 20.f}}, fall);
        const auto slow = through({{"amount", -12.f}, {"release", 1000.f}}, fall);
        CHECK(rms(quick, 0.7, 0.8) == doctest::Approx(rms(fall, 0.7, 0.8)).epsilon(0.02));
        CHECK(rms(slow, 0.7, 0.8) < rms(fall, 0.7, 0.8) * 0.5);
        CHECK(rms(slow, 0.3, 0.45) == doctest::Approx(rms(quick, 0.3, 0.45)).epsilon(0.01));
        // Both sides move together, from the louder of the two.
        AudioData lean = loud;
        for (auto& x : lean.channels[1]) x *= 0.02f;
        const auto leaned = through({}, lean);
        CHECK(rms(leaned, 0.5, 1.0, 1) / rms(lean, 0.5, 1.0, 1) == doctest::Approx(std::pow(10.0, -6.0 / 20.0)).epsilon(0.02));

        const auto longer = phrase(2.0);
        auto ref = render(*load("effects/dynamiceq.dsp", {{"frequency", 900.f}, {"threshold", -36.f}, {"amount", -12.f}}).processor, 2.0, &longer);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("dynamiceq", ref.audio);
        checkSpeed("dynamiceq", ref);
    }

    TEST_CASE("sync: a second oscillator thrown back by the note's cycle colours the sound and leaves the pitch alone") {
        auto m = load("instruments/sync.dsp");
        CHECK(m.voices == 6);
        CHECK(m.processor->isInstrument());
        // One held A at 220 Hz with a steady level and, unless asked for, a colour that stays put.
        auto hold = [](std::map<std::string, float> p, int velocity = 100) {
            p["sustain"] = 1.f;
            if (!p.count("motion")) p["motion"] = 0.f;
            auto r = render(*load("instruments/sync.dsp", std::move(p)).processor, 2.0, nullptr, {{0.1, 1.9, 57, velocity}}).audio;
            CHECK(allFinite(r));
            CHECK(peak(r) < 1.0);
            return r;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        const double f = 220.0;
        // With the second oscillator at the note's own speed and a sine, it is a sine.
        const auto pure = hold({{"pitch", 0.f}, {"edge", 0.f}, {"smooth", 0.f}});
        CHECK(rms(pure, 0.0, 0.09) < 1e-6);
        CHECK(pitchOf(pure, 0.5, 1.0) == doctest::Approx(f).epsilon(0.01));
        CHECK(partialAt(part(pure, 0.5, 1.5), 2 * f) < partialAt(part(pure, 0.5, 1.5), f) * 0.01);
        CHECK(rms(pure, 0.5, 1.0, 1) == doctest::Approx(rms(pure, 0.5, 1.0, 0)).epsilon(0.001));
        // Faster, the sound is still on the note's own harmonics, with a peak where the second oscillator is.
        auto around = [&](const AudioData& a, int k) { return partialAt(a, k * f) + partialAt(a, (k + 1) * f); };
        const auto low = part(hold({{"pitch", 1.32f}, {"edge", 0.f}, {"smooth", 1.f}}), 0.5, 1.5);   // 2.5 times
        const auto high = part(hold({{"pitch", 2.17f}, {"edge", 0.f}, {"smooth", 1.f}}), 0.5, 1.5);  // 4.5 times
        CHECK(around(low, 2) > around(low, 4) * 2.0);
        CHECK(around(high, 4) > around(high, 2) * 2.0);
        CHECK(partialAt(low, 1.5 * f) < around(low, 2) * 0.02);
        CHECK(partialAt(high, 3.5 * f) < around(high, 4) * 0.02);
        CHECK(partialAt(high, f) > around(high, 4) * 0.01);
        // Each note starts above where it settles.
        const auto swept = hold({{"pitch", 1.f}, {"motion", 2.f}, {"settle", 0.4f}, {"edge", 0.f}});
        const double earlyTop = bandAt(part(swept, 0.1, 0.2), 8 * f, 20 * f) / rms(swept, 0.15, 0.2);
        const double lateTop = bandAt(part(swept, 1.0, 1.5), 8 * f, 20 * f) / rms(swept, 1.25, 1.5);
        CHECK(earlyTop > lateTop * 3.0);
        // A sawtooth rasps where a sine is round, and smoothing takes the jump out of each cycle.
        const auto round = part(hold({{"edge", 0.f}, {"smooth", 0.5f}}), 0.5, 1.5), rasp = part(hold({{"edge", 1.f}, {"smooth", 0.5f}}), 0.5, 1.5);
        CHECK(bandAt(rasp, 10 * f, 30 * f) > bandAt(round, 10 * f, 30 * f) * 3.0);
        const auto raw = part(hold({{"pitch", 1.32f}, {"edge", 0.f}, {"smooth", 0.f}}), 0.5, 1.5);
        CHECK(bandAt(low, 15 * f, 40 * f) < bandAt(raw, 15 * f, 40 * f) * 0.5);
        // The wobble sways the colour so many times a second.
        auto swing = [&](const AudioData& a) {
            double least = 1e9, most = 0;
            for (double t = 0.5; t < 1.0; t += 0.025) {
                const double v = partialAt(part(a, t, t + 0.05), 3 * f);
                least = std::min(least, v);
                most = std::max(most, v);
            }
            return most / (least + 1e-9);
        };
        CHECK(swing(hold({{"pitch", 1.32f}, {"edge", 0.f}, {"wobble", 1.f}, {"rate", 4.f}})) > 2.0);
        CHECK(swing(hold({{"pitch", 1.32f}, {"edge", 0.f}})) < 1.2);
        // A soft note is quieter, and a note stops when its key comes up.
        const auto a = hold({});
        CHECK(rms(hold({}, 30), 0.5, 1.0) < rms(a, 0.5, 1.0) * 0.7);
        auto cut = render(*load("instruments/sync.dsp", {{"release", 0.02f}}).processor, 1.0, nullptr, {{0.1, 0.3, 57, 100}}).audio;
        CHECK(rms(cut, 0.5, 1.0) < 1e-4);
        auto idle = render(*load("instruments/sync.dsp").processor, 0.5, nullptr, {}).audio;
        CHECK(peak(idle) < 1e-6);

        auto ref = render(*load("instruments/sync.dsp", {{"edge", 0.5f}}).processor, 2.0, nullptr, {{0.1, 0.9, 57, 100}, {0.5, 1.4, 64, 90}, {1.0, 1.8, 69, 110}});
        CHECK(peak(ref.audio) < 0.98);
        checkReference("sync", ref.audio);
        checkSpeed("sync", ref);
    }

    TEST_CASE("phase: a pure tone bent toward a sawtooth, a square or a pulse, further at the start of a note and when played hard") {
        auto m = load("instruments/phase.dsp");
        CHECK(m.voices == 8);
        CHECK(m.processor->isInstrument());
        // One held A at 220 Hz with a steady level, one line and a bend that stays put unless asked for.
        auto hold = [](std::map<std::string, float> p, int velocity = 100) {
            p["sustain"] = 1.f;
            for (const char* k : {"bite", "touch", "detune"})
                if (!p.count(k)) p[k] = 0.f;
            auto r = render(*load("instruments/phase.dsp", std::move(p)).processor, 2.0, nullptr, {{0.1, 1.9, 57, velocity}}).audio;
            CHECK(allFinite(r));
            CHECK(peak(r) < 1.0);
            return r;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        const double f = 220.0;
        auto steady = [&](std::map<std::string, float> p) { return part(hold(std::move(p)), 0.5, 1.5); };
        // Read evenly, every wave is the same pure tone.
        for (float w : {0.f, 1.f, 2.f}) {
            const auto pure = steady({{"wave", w}, {"depth", 0.f}});
            CHECK(partialAt(pure, 2 * f) < partialAt(pure, f) * 0.01);
            CHECK(partialAt(pure, 3 * f) < partialAt(pure, f) * 0.01);
        }
        const auto whole = hold({{"depth", 0.f}});
        CHECK(rms(whole, 0.0, 0.09) < 1e-6);
        CHECK(rms(whole, 0.5, 1.0, 1) == doctest::Approx(rms(whole, 0.5, 1.0, 0)).epsilon(0.001));
        // Bent, a sawtooth has every harmonic, more of them the further it is bent, and the pitch is the note.
        const auto saw = steady({{"wave", 0.f}, {"depth", 0.8f}}), lessSaw = steady({{"wave", 0.f}, {"depth", 0.4f}});
        CHECK(partialAt(saw, 2 * f) > partialAt(saw, f) * 0.2);
        CHECK(partialAt(saw, 3 * f) > partialAt(saw, f) * 0.1);
        CHECK(partialAt(saw, 5 * f) > partialAt(lessSaw, 5 * f) * 2.0);
        CHECK(pitchOf(hold({{"wave", 0.f}, {"depth", 0.8f}}), 0.5, 1.0) == doctest::Approx(f).epsilon(0.01));
        // A square has only the odd ones.
        const auto square = steady({{"wave", 1.f}, {"depth", 0.8f}});
        CHECK(partialAt(square, 3 * f) > partialAt(square, f) * 0.15);
        CHECK(partialAt(square, 5 * f) > partialAt(square, f) * 0.08);
        CHECK(partialAt(square, 2 * f) < partialAt(square, f) * 0.02);
        CHECK(partialAt(square, 4 * f) < partialAt(square, f) * 0.02);
        // A narrow pulse has them all at nearly the same strength.
        const auto pulse = steady({{"wave", 2.f}, {"depth", 0.8f}});
        CHECK(partialAt(pulse, 2 * f) > partialAt(pulse, f) * 0.6);
        CHECK(partialAt(pulse, 4 * f) > partialAt(pulse, f) * 0.4);
        // Each note starts further bent and settles, as if a filter closed.
        const auto bitten = hold({{"depth", 0.2f}, {"bite", 0.7f}, {"settle", 0.4f}});
        const double earlyTop = bandAt(part(bitten, 0.1, 0.2), 6 * f, 20 * f) / rms(bitten, 0.15, 0.2);
        const double lateTop = bandAt(part(bitten, 1.0, 1.5), 6 * f, 20 * f) / rms(bitten, 1.25, 1.5);
        CHECK(earlyTop > lateTop * 3.0);
        // Playing harder bends it further.
        const auto hard = hold({{"depth", 0.4f}, {"touch", 1.f}}, 125), soft = hold({{"depth", 0.4f}, {"touch", 1.f}}, 40);
        CHECK(bandAt(part(hard, 0.5, 1.5), 6 * f, 20 * f) / rms(hard, 1.0, 1.5) > bandAt(part(soft, 0.5, 1.5), 6 * f, 20 * f) / rms(soft, 1.0, 1.5) * 1.5);
        CHECK(rms(soft, 0.5, 1.0) < rms(hard, 0.5, 1.0) * 0.7);
        // Two lines 20 cents apart beat about two and a half times a second: gone after 0.196 s, back after 0.391.
        const auto beating = hold({{"depth", 0.f}, {"detune", 20.f}});
        CHECK(rms(beating, 0.286, 0.306) < rms(whole, 0.286, 0.306) * 0.25);
        CHECK(rms(beating, 0.481, 0.501) == doctest::Approx(rms(whole, 0.481, 0.501)).epsilon(0.08));
        // A note stops when its key comes up, and nothing sounds before a key is played.
        auto cut = render(*load("instruments/phase.dsp", {{"release", 0.02f}}).processor, 1.0, nullptr, {{0.1, 0.3, 57, 100}}).audio;
        CHECK(rms(cut, 0.5, 1.0) < 1e-4);
        auto idle = render(*load("instruments/phase.dsp").processor, 0.5, nullptr, {}).audio;
        CHECK(peak(idle) < 1e-6);

        auto ref = render(*load("instruments/phase.dsp", {{"wave", 1.f}}).processor, 2.0, nullptr, {{0.1, 0.9, 57, 100}, {0.5, 1.4, 64, 90}, {1.0, 1.8, 69, 110}});
        CHECK(peak(ref.audio) < 0.98);
        checkReference("phase", ref.audio);
        checkSpeed("phase", ref);
    }

    TEST_CASE("westcoast: a sine pushed, folded and let through a gate that closes darker as it gets quieter") {
        auto m = load("instruments/westcoast.dsp");
        CHECK(m.voices == 6);
        CHECK(m.processor->isInstrument());
        // One held A at 220 Hz with the gate held wide open and nothing added, unless asked for.
        auto hold = [](std::map<std::string, float> p, int velocity = 100) {
            for (const auto& [k, v] : std::map<std::string, float>{{"fold", 0.f}, {"push", 0.f}, {"hold", 1.f}, {"tone", 1.f}})
                if (!p.count(k)) p[k] = v;
            auto r = render(*load("instruments/westcoast.dsp", std::move(p)).processor, 2.0, nullptr, {{0.1, 1.9, 57, velocity}}).audio;
            CHECK(allFinite(r));
            CHECK(peak(r) < 1.0);
            return r;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        const double f = 220.0;
        auto steady = [&](std::map<std::string, float> p) { return part(hold(std::move(p)), 0.5, 1.5); };
        // With nothing added it is a sine, held as long as the key.
        const auto whole = hold({});
        const auto pure = part(whole, 0.5, 1.5);
        CHECK(rms(whole, 0.0, 0.09) < 1e-6);
        CHECK(pitchOf(whole, 0.5, 1.0) == doctest::Approx(f).epsilon(0.01));
        CHECK(partialAt(pure, 2 * f) < partialAt(pure, f) * 0.01);
        CHECK(partialAt(pure, 3 * f) < partialAt(pure, f) * 0.01);
        CHECK(rms(whole, 1.0, 1.5) == doctest::Approx(rms(whole, 0.3, 0.5)).epsilon(0.05));
        CHECK(rms(whole, 0.5, 1.0, 1) == doctest::Approx(rms(whole, 0.5, 1.0, 0)).epsilon(0.001));
        // Folding grows odd harmonics, more and higher the further it folds.
        const auto folded = steady({{"fold", 0.6f}}), more = steady({{"fold", 1.f}}), less = steady({{"fold", 0.3f}});
        CHECK(partialAt(folded, 3 * f) > partialAt(folded, f) * 0.1);
        CHECK(partialAt(folded, 2 * f) < partialAt(folded, f) * 0.03);
        CHECK(bandAt(more, 7 * f, 25 * f) > bandAt(less, 7 * f, 25 * f) * 2.0);
        // The second sine pushes: at three times the note it adds the even harmonics, and off a whole multiple the sound is no longer in tune with itself.
        const auto pushed = steady({{"push", 0.5f}, {"ratio", 3.f}});
        CHECK(partialAt(pushed, 2 * f) > partialAt(pushed, f) * 0.1);
        CHECK(partialAt(pushed, 4 * f) > partialAt(pushed, f) * 0.1);
        CHECK(partialAt(pushed, 2.5 * f) < partialAt(pushed, f) * 0.01);
        const auto clang = steady({{"push", 0.5f}, {"ratio", 1.5f}});
        CHECK(partialAt(clang, 2.5 * f) > partialAt(clang, f) * 0.05);
        // The gate: with no hold the note dies away while the key is down, as fast as `ring` says, and gets darker as it does.
        const auto plucked = hold({{"hold", 0.f}, {"ring", 0.3f}, {"fold", 0.6f}});
        CHECK(rms(plucked, 1.0, 1.5) < rms(plucked, 0.1, 0.2) * 0.02);
        CHECK(rms(hold({{"hold", 0.f}, {"ring", 3.f}, {"fold", 0.6f}}), 1.0, 1.5) > rms(plucked, 1.0, 1.5) * 10.0);
        const double earlyTop = bandAt(part(plucked, 0.1, 0.16), 5 * f, 20 * f) / rms(plucked, 0.13, 0.16);
        const double lateTop = bandAt(part(plucked, 0.3, 0.4), 5 * f, 20 * f) / rms(plucked, 0.35, 0.4);
        CHECK(earlyTop > lateTop * 3.0);
        // Part of the way open it stays there.
        const auto half = hold({{"hold", 0.5f}, {"ring", 0.2f}});
        CHECK(rms(half, 1.0, 1.5) == doctest::Approx(rms(half, 1.5, 1.8)).epsilon(0.05));
        CHECK(rms(half, 1.0, 1.5) < rms(whole, 1.0, 1.5) * 0.6);
        // A dull gate takes the top off even wide open.
        CHECK(bandAt(steady({{"fold", 0.6f}, {"tone", 0.f}}), 7 * f, 25 * f) < bandAt(folded, 7 * f, 25 * f) * 0.5);
        // A soft note is quieter and less folded.
        const auto softNote = hold({{"fold", 0.6f}}, 30), hardNote = hold({{"fold", 0.6f}}, 120);
        CHECK(rms(softNote, 0.5, 1.0) < rms(hardNote, 0.5, 1.0) * 0.7);
        CHECK(bandAt(part(softNote, 0.5, 1.5), 7 * f, 25 * f) / rms(softNote, 1.0, 1.5) < bandAt(part(hardNote, 0.5, 1.5), 7 * f, 25 * f) / rms(hardNote, 1.0, 1.5));
        // A note stops when its key comes up, and nothing sounds before a key is played.
        auto cut = render(*load("instruments/westcoast.dsp", {{"release", 0.02f}, {"hold", 1.f}}).processor, 1.0, nullptr, {{0.1, 0.3, 57, 100}}).audio;
        CHECK(rms(cut, 0.5, 1.0) < 1e-4);
        auto idle = render(*load("instruments/westcoast.dsp").processor, 0.5, nullptr, {}).audio;
        CHECK(peak(idle) < 1e-6);

        auto ref = render(*load("instruments/westcoast.dsp", {{"ring", 0.8f}}).processor, 2.0, nullptr, {{0.1, 0.9, 57, 100}, {0.5, 1.4, 64, 90}, {1.0, 1.8, 69, 110}});
        CHECK(peak(ref.audio) < 0.98);
        checkReference("westcoast", ref.audio);
        checkSpeed("westcoast", ref);
    }

    TEST_CASE("pulse: a pulse wave whose width keeps moving, a square below, a filter each note opens and a chorus across both sides") {
        auto m = load("instruments/pulse.dsp");
        CHECK(m.voices == 8);
        CHECK(m.processor->isInstrument());
        // One held A at 220 Hz, steady: no sweep, no sub, no chorus and the filter wide open, unless asked for.
        auto hold = [](std::map<std::string, float> p, int velocity = 100) {
            for (const auto& [k, v] : std::map<std::string, float>{{"sweep", 0.f}, {"sub", 0.f}, {"chorus", 0.f}, {"cutoff", 18000.f}, {"envelope", 0.f}, {"resonance", 0.f}, {"sustain", 1.f}})
                if (!p.count(k)) p[k] = v;
            auto r = render(*load("instruments/pulse.dsp", std::move(p)).processor, 2.0, nullptr, {{0.1, 1.9, 57, velocity}}).audio;
            CHECK(allFinite(r));
            CHECK(peak(r) < 1.0);
            return r;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        const double f = 220.0;
        auto steady = [&](std::map<std::string, float> p) { return part(hold(std::move(p)), 0.5, 1.5); };
        // Half wide it is a square: the odd harmonics, a third and a fifth as strong, and no even ones.
        const auto whole = hold({});
        const auto square = part(whole, 0.5, 1.5);
        CHECK(rms(whole, 0.0, 0.09) < 1e-6);
        CHECK(pitchOf(whole, 0.5, 1.0) == doctest::Approx(f).epsilon(0.01));
        CHECK(partialAt(square, 3 * f) == doctest::Approx(partialAt(square, f) / 3).epsilon(0.1));
        CHECK(partialAt(square, 5 * f) == doctest::Approx(partialAt(square, f) / 5).epsilon(0.1));
        CHECK(partialAt(square, 2 * f) < partialAt(square, f) * 0.03);
        CHECK(partialAt(square, 4 * f) < partialAt(square, f) * 0.03);
        // The edges are eased, so nothing sounds between the harmonics.
        CHECK(partialAt(square, 2.5 * f) < partialAt(square, f) * 0.01);
        CHECK(partialAt(square, 30.4 * f) < partialAt(square, f) * 0.003);
        // With no chorus both sides are the same.
        CHECK(rms(whole, 0.5, 1.0, 1) == doctest::Approx(rms(whole, 0.5, 1.0, 0)).epsilon(0.001));
        // A quarter wide, every fourth harmonic is missing and the second is strong.
        const auto quarter = steady({{"width", 0.25f}});
        CHECK(partialAt(quarter, 2 * f) > partialAt(quarter, f) * 0.5);
        CHECK(partialAt(quarter, 4 * f) < partialAt(quarter, f) * 0.03);
        // The sweep moves the width, so the second harmonic comes and goes at the wobble's pace.
        auto swing = [&](const AudioData& a) {
            double least = 1e9, most = 0;
            for (double t = 0.5; t < 1.5; t += 0.025) {
                const double v = partialAt(part(a, t, t + 0.05), 2 * f);
                least = std::min(least, v);
                most = std::max(most, v);
            }
            return most / (least + 1e-6);
        };
        CHECK(swing(hold({{"sweep", 1.f}, {"rate", 2.f}})) > 3.0);
        CHECK(swing(hold({{"width", 0.3f}})) < 1.5);
        // The sub is a square an octave below.
        const auto subbed = steady({{"sub", 1.f}});
        CHECK(partialAt(subbed, f / 2) > partialAt(subbed, f) * 0.5);
        CHECK(partialAt(square, f / 2) < partialAt(square, f) * 0.01);
        // The filter takes the top off, rings where it is set, and each note opens it.
        const auto closed = steady({{"cutoff", 600.f}});
        CHECK(partialAt(closed, 9 * f) < partialAt(square, 9 * f) * 0.2);
        CHECK(partialAt(closed, f) == doctest::Approx(partialAt(square, f)).epsilon(0.1));
        const auto ringing = steady({{"cutoff", 660.f}, {"resonance", 1.f}});
        CHECK(partialAt(ringing, 3 * f) > partialAt(closed, 3 * f) * 3.0);
        const auto opened = hold({{"cutoff", 300.f}, {"envelope", 5.f}, {"decay", 0.8f}, {"sustain", 0.2f}});
        CHECK(bandAt(part(opened, 0.12, 0.2), 5 * f, 20 * f) / rms(opened, 0.16, 0.2) > bandAt(part(opened, 1.4, 1.8), 5 * f, 20 * f) / rms(opened, 1.6, 1.8) * 3.0);
        // The chorus makes the two sides differ, II more than I, and leaves the note where it was.
        auto apart = [&](const AudioData& a) {
            double sum = 0;
            for (size_t i = static_cast<size_t>(0.5 * kRate); i < static_cast<size_t>(1.5 * kRate); ++i) sum += std::pow(double(a.channels[0][i]) - a.channels[1][i], 2);
            return std::sqrt(sum / kRate) / rms(a, 0.5, 1.5);
        };
        const auto one = hold({{"chorus", 1.f}}), two = hold({{"chorus", 2.f}});
        CHECK(apart(whole) < 1e-4);
        CHECK(apart(one) > 0.1);
        CHECK(apart(two) > 0.1);
        CHECK(partialAt(part(one, 0.5, 1.5), f) > partialAt(square, f) * 0.5);
        CHECK(partialAt(part(one, 0.5, 1.5), 2.5 * f) < partialAt(square, f) * 0.02);
        // A soft note is quieter, a note stops when its key comes up, and nothing sounds before a key is played.
        CHECK(rms(hold({}, 30), 0.5, 1.0) < rms(whole, 0.5, 1.0) * 0.7);
        auto cut = render(*load("instruments/pulse.dsp", {{"release", 0.02f}, {"chorus", 0.f}}).processor, 1.0, nullptr, {{0.1, 0.3, 57, 100}}).audio;
        CHECK(rms(cut, 0.5, 1.0) < 1e-4);
        auto idle = render(*load("instruments/pulse.dsp").processor, 0.5, nullptr, {}).audio;
        CHECK(peak(idle) < 1e-6);

        auto ref = render(*load("instruments/pulse.dsp").processor, 2.0, nullptr, {{0.1, 0.9, 57, 100}, {0.5, 1.4, 64, 90}, {1.0, 1.8, 69, 110}});
        CHECK(peak(ref.audio) < 0.98);
        checkReference("pulse", ref.audio);
        checkSpeed("pulse", ref);
    }

    TEST_CASE("shakers: beads thrown against a shell, many at first and fewer as they settle, in four kinds of shaker") {
        auto m = load("instruments/shakers.dsp");
        CHECK(m.voices == 8);
        CHECK(m.processor->isInstrument());
        auto shake = [](std::map<std::string, float> params, int velocity = 100, int key = 60, double held = 0.3) {
            auto r = render(*load("instruments/shakers.dsp", std::move(params)).processor, 1.0, nullptr, {{0.1, 0.1 + held, key, velocity}});
            CHECK(allFinite(r.audio));
            CHECK(peak(r.audio) < 1.0);
            return r.audio;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        for (float kind : {0.f, 1.f, 2.f, 3.f}) {
            CAPTURE(kind);
            const auto a = shake({{"shaker", kind}});
            INFO("peak " << 20 * std::log10(peak(a)));
            // Silent until the key, there at once, and settled soon after.
            CHECK(rms(a, 0.0, 0.09) < 1e-6);
            CHECK(rms(a, 0.1, 0.15) > 0.01);
            CHECK(peak(a) > 0.15);
            CHECK(peak(a) < 0.4);
            CHECK(rms(a, 0.7, 0.9) < rms(a, 0.1, 0.15) * 0.02);
            CHECK(rms(a, 0.1, 0.3, 1) == doctest::Approx(rms(a, 0.1, 0.3, 0)).epsilon(0.001));
            // A longer shake is still going.
            CHECK(rms(shake({{"shaker", kind}, {"length", 1.5f}}), 0.7, 0.9) > rms(a, 0.7, 0.9) * 20.0 + 1e-4);
            // How long the key is held does not matter.
            const auto tapped = shake({{"shaker", kind}}, 100, 60, 0.01);
            CHECK(rms(tapped, 0.1, 0.4) == doctest::Approx(rms(a, 0.1, 0.4)).epsilon(0.01));
        }
        // Seeds in a gourd hiss across a wide band; a sleigh bell rings at its own note.
        auto atBell = [&](const AudioData& a) { return bandAt(part(a, 0.1, 0.5), 2400.0, 2600.0) / bandAt(part(a, 0.1, 0.5), 1000.0, 12000.0); };
        const auto maraca = shake({{"length", 0.5f}}), bells = shake({{"shaker", 3.f}, {"length", 0.5f}});
        CHECK(atBell(bells) > atBell(maraca) * 2.0);
        // A cabasa sits higher than a maraca.
        auto top = [&](const AudioData& a) { return bandAt(part(a, 0.1, 0.5), 7000.0, 14000.0) / bandAt(part(a, 0.1, 0.5), 1000.0, 4000.0); };
        CHECK(top(shake({{"shaker", 1.f}, {"length", 0.5f}})) > top(maraca) * 2.0);
        // A few jingles are heard one by one: more of the time is quiet than with many.
        auto quietShare = [&](const AudioData& a) {
            const double level = rms(a, 0.1, 0.4) * 0.25;
            size_t quiet = 0, all = 0;
            for (size_t i = static_cast<size_t>(0.1 * kRate); i < static_cast<size_t>(0.4 * kRate); ++i, ++all) quiet += std::abs(a.channels[0][i]) < level;
            return double(quiet) / double(all);
        };
        CHECK(quietShare(shake({{"shaker", 2.f}, {"beads", 0.f}, {"length", 1.f}})) > quietShare(shake({{"shaker", 2.f}, {"beads", 1.f}, {"length", 1.f}})) + 0.1);
        // A bigger one is lower, by the size and by the key.
        auto low = [&](const AudioData& a) { return bandAt(part(a, 0.1, 0.5), 800.0, 2400.0) / bandAt(part(a, 0.1, 0.5), 5000.0, 14000.0); };
        CHECK(low(shake({{"size", -1.f}, {"length", 0.5f}})) > low(shake({{"size", 1.f}, {"length", 0.5f}})) * 3.0);
        CHECK(low(shake({{"length", 0.5f}}, 100, 36)) > low(shake({{"length", 0.5f}}, 100, 84)) * 3.0);
        // The hand comes back: a second, softer shake.
        const auto once = shake({{"length", 0.05f}}), twice = shake({{"length", 0.05f}, {"back", 200.f}});
        CHECK(rms(twice, 0.3, 0.34) > rms(once, 0.3, 0.34) * 10.0 + 1e-3);
        CHECK(rms(twice, 0.3, 0.34) < rms(twice, 0.1, 0.14));
        CHECK(rms(twice, 0.22, 0.29) < rms(twice, 0.3, 0.34) * 0.3);
        // A soft shake is quieter.
        CHECK(rms(shake({}, 30), 0.1, 0.3) < rms(shake({}), 0.1, 0.3) * 0.7);
        auto idle = render(*load("instruments/shakers.dsp").processor, 0.5, nullptr, {}).audio;
        CHECK(peak(idle) < 1e-6);

        auto ref = render(*load("instruments/shakers.dsp", {{"shaker", 2.f}, {"back", 120.f}}).processor, 2.0, nullptr, {{0.1, 0.2, 60, 100}, {0.6, 0.7, 60, 70}, {1.1, 1.2, 67, 110}});
        CHECK(peak(ref.audio) < 0.98);
        checkReference("shakers", ref.audio);
        checkSpeed("shakers", ref);
    }

    TEST_CASE("harmonics: eight harmonics that fall away as fast as asked, lean odd or even, and carry a peak that moves") {
        auto m = load("instruments/harmonics.dsp");
        CHECK(m.voices == 6);
        CHECK(m.processor->isInstrument());
        // One held A at 220 Hz with a steady level and no peak, unless asked for.
        auto hold = [](std::map<std::string, float> p, int velocity = 100) {
            for (const auto& [k, v] : std::map<std::string, float>{{"lift", 0.f}, {"sweep", 0.f}, {"sustain", 1.f}})
                if (!p.count(k)) p[k] = v;
            auto r = render(*load("instruments/harmonics.dsp", std::move(p)).processor, 2.0, nullptr, {{0.1, 1.9, 57, velocity}}).audio;
            CHECK(allFinite(r));
            CHECK(peak(r) < 1.0);
            return r;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        const double f = 220.0;
        auto steady = [&](std::map<std::string, float> p) { return part(hold(std::move(p)), 0.5, 1.5); };
        auto share = [&](const AudioData& a, int k) { return partialAt(a, k * f) / partialAt(a, f); };
        // How fast the harmonics fall away: by the cube of their number at 0, not at all at 1, in between in between.
        const auto whole = hold({{"bright", 0.f}});
        const auto dull = part(whole, 0.5, 1.5);
        CHECK(rms(whole, 0.0, 0.09) < 1e-6);
        CHECK(pitchOf(whole, 0.5, 1.0) == doctest::Approx(f).epsilon(0.01));
        CHECK(rms(whole, 0.5, 1.0, 1) == doctest::Approx(rms(whole, 0.5, 1.0, 0)).epsilon(0.001));
        CHECK(share(dull, 2) == doctest::Approx(1.0 / 8).epsilon(0.05));
        CHECK(share(dull, 3) == doctest::Approx(1.0 / 27).epsilon(0.05));
        const auto even = steady({{"bright", 1.f}});
        for (int k = 2; k <= 8; ++k) CHECK(share(even, k) == doctest::Approx(1.0).epsilon(0.03));
        CHECK(share(even, 9) < 0.01);
        CHECK(share(even, 10) < 0.01);
        const auto middle = steady({});
        CHECK(share(middle, 2) == doctest::Approx(std::pow(2.0, -1.5)).epsilon(0.03));
        CHECK(share(middle, 4) == doctest::Approx(std::pow(4.0, -1.5)).epsilon(0.03));
        // It is about as loud dull as bright.
        CHECK(rms(hold({{"bright", 1.f}}), 0.5, 1.5) < rms(whole, 0.5, 1.5) * 2.0);
        CHECK(rms(hold({{"bright", 1.f}}), 0.5, 1.5) > rms(whole, 0.5, 1.5) * 0.5);
        // Odd against even: one way the even ones go, the other way the odd ones above the first.
        const auto hollow = steady({{"odd", 1.f}}), octave = steady({{"odd", -1.f}});
        CHECK(share(hollow, 2) < 0.01);
        CHECK(share(hollow, 4) < 0.01);
        CHECK(share(hollow, 3) == doctest::Approx(std::pow(3.0, -1.5)).epsilon(0.03));
        CHECK(share(octave, 3) < 0.01);
        CHECK(share(octave, 5) < 0.01);
        CHECK(share(octave, 2) == doctest::Approx(std::pow(2.0, -1.5)).epsilon(0.03));
        // A peak on the fifth harmonic lifts it seven times, its neighbours less and the far ones hardly.
        const auto peaked = steady({{"peak", 5.f}, {"lift", 1.f}});
        CHECK(share(peaked, 5) / share(middle, 5) == doctest::Approx(7.0 / (1 + 6.0 / 25)).epsilon(0.05));
        CHECK(share(peaked, 4) / share(middle, 4) < share(peaked, 5) / share(middle, 5) * 0.6);
        CHECK(share(peaked, 8) / share(middle, 8) < share(peaked, 5) / share(middle, 5) * 0.25);
        // The peak starts above where it settles and comes down.
        const auto moving = hold({{"peak", 2.f}, {"lift", 1.f}, {"sweep", 5.f}, {"settle", 0.4f}});
        CHECK(share(part(moving, 0.1, 0.16), 7) > share(part(moving, 1.0, 1.5), 7) * 3.0);
        CHECK(share(part(moving, 1.0, 1.5), 2) > share(part(moving, 0.1, 0.16), 2) * 1.3);
        // A soft note is quieter, a note stops when its key comes up, and nothing sounds before a key is played.
        CHECK(rms(hold({}, 30), 0.5, 1.0) < rms(hold({}), 0.5, 1.0) * 0.7);
        auto cut = render(*load("instruments/harmonics.dsp", {{"release", 0.02f}}).processor, 1.0, nullptr, {{0.1, 0.3, 57, 100}}).audio;
        CHECK(rms(cut, 0.5, 1.0) < 1e-4);
        auto idle = render(*load("instruments/harmonics.dsp").processor, 0.5, nullptr, {}).audio;
        CHECK(peak(idle) < 1e-6);

        auto ref = render(*load("instruments/harmonics.dsp").processor, 2.0, nullptr, {{0.1, 0.9, 57, 100}, {0.5, 1.4, 64, 90}, {1.0, 1.8, 69, 110}});
        CHECK(peak(ref.audio) < 0.98);
        checkReference("harmonics", ref.audio);
        checkSpeed("harmonics", ref);
    }

    TEST_CASE("chimes: a row of bars struck in a run, down, up or scattered, each at its pitch and in its place") {
        auto m = load("instruments/chimes.dsp");
        CHECK(m.voices == 4);
        CHECK(m.processor->isInstrument());
        // Five bars an octave apart from top to bottom, one every quarter of a second, each gone before the next.
        // Key 72 puts the highest bar at 2093 Hz.
        auto run = [](std::map<std::string, float> p, int velocity = 100, double held = 0.05, double seconds = 2.0) {
            for (const auto& [k, v] : std::map<std::string, float>{{"bars", 5.f}, {"span", 1.f}, {"sweep", 1.f}, {"ring", 0.3f}, {"wide", 0.f}})
                if (!p.count(k)) p[k] = v;
            auto r = render(*load("instruments/chimes.dsp", std::move(p)).processor, seconds, nullptr, {{0.1, 0.1 + held, 72, velocity}}).audio;
            CHECK(allFinite(r));
            CHECK(peak(r) < 1.0);
            return r;
        };
        const double top = 523.25 * 4;
        auto barHz = [&](double semitonesUnder) { return top * std::pow(2.0, -semitonesUnder / 12.0); };
        // The pitch sounding just after the strike at `at` seconds into the run.
        auto heard = [&](const AudioData& a, double at) { return pitchOf(a, 0.1 + at + 0.02, 0.1 + at + 0.1, 400.0, 4000.0); };
        const auto down = run({});
        CHECK(rms(down, 0.0, 0.09) < 1e-6);
        for (int i = 0; i < 5; ++i) {
            CAPTURE(i);
            CHECK(heard(down, 0.25 * i) == doctest::Approx(barHz(3.0 * i)).epsilon(0.015));
        }
        // Nothing more after the last bar has rung.
        CHECK(rms(down, 1.7, 2.0) < rms(down, 1.12, 1.2) * 0.01);
        // The key came up long before the run ended, and it does not matter how long it was held.
        const auto held = run({}, 100, 1.5);
        CHECK(rms(held, 0.6, 1.3) == doctest::Approx(rms(down, 0.6, 1.3)).epsilon(0.01));
        // Up is the same bars from the bottom.
        const auto up = run({{"order", 1.f}});
        for (int i = 0; i < 5; ++i) {
            CAPTURE(i);
            CHECK(heard(up, 0.25 * i) == doctest::Approx(barHz(3.0 * (4 - i))).epsilon(0.015));
        }
        // Fewer bars over the same sweep and span: three, half a second and half an octave apart.
        const auto three = run({{"bars", 3.f}});
        CHECK(heard(three, 0.5) == doctest::Approx(barHz(6.0)).epsilon(0.015));
        CHECK(heard(three, 1.0) == doctest::Approx(barHz(12.0)).epsilon(0.015));
        CHECK(rms(three, 0.45, 0.58) < rms(three, 0.62, 0.7) * 0.05);
        // A wider span puts the bottom bar lower.
        CHECK(heard(run({{"span", 2.f}}), 1.0) == doctest::Approx(barHz(24.0)).epsilon(0.015));
        // Pentatonic moves each bar to a note of the five: 3, 6 and 9 semitones down become 2, 7 and 9.
        const auto sweet = run({{"bars", 4.f}, {"span", 0.75f}, {"sweep", 0.75f}, {"tuning", 1.f}});
        CHECK(heard(sweet, 0.0) == doctest::Approx(barHz(0)).epsilon(0.01));
        CHECK(heard(sweet, 0.25) == doctest::Approx(barHz(2)).epsilon(0.01));
        CHECK(heard(sweet, 0.5) == doctest::Approx(barHz(7)).epsilon(0.015));
        CHECK(heard(sweet, 0.75) == doctest::Approx(barHz(9)).epsilon(0.015));
        // Wind scatters them: the highest first, then the sixth bar 7% of the way through and the third at 21%.
        const auto wind = run({{"order", 2.f}, {"bars", 10.f}, {"span", 1.5f}, {"sweep", 4.f}, {"ring", 0.15f}}, 100, 0.05, 5.0);
        CHECK(heard(wind, 0.0) == doctest::Approx(barHz(0)).epsilon(0.015));
        CHECK(heard(wind, 0.28) == doctest::Approx(barHz(18.0 * 5 / 9)).epsilon(0.015));
        CHECK(heard(wind, 0.84) == doctest::Approx(barHz(18.0 * 2 / 9)).epsilon(0.015));
        // The run is not cut off in the gaps between bars: the last one, the eighth, sounds at the end of the sweep.
        CHECK(heard(wind, 4.0) == doctest::Approx(barHz(18.0 * 7 / 9)).epsilon(0.015));
        // A longer ring lasts longer.
        CHECK(rms(run({{"ring", 2.f}}), 1.7, 2.0) > rms(down, 1.7, 2.0) * 20.0 + 1e-4);
        // The bars hang from one side to the other: in a run down, the first is on the left and the last on the right.
        const auto across = run({{"wide", 1.f}});
        CHECK(rms(across, 0.12, 0.2, 0) > rms(across, 0.12, 0.2, 1) * 5.0);
        CHECK(rms(across, 1.12, 1.2, 1) > rms(across, 1.12, 1.2, 0) * 5.0);
        CHECK(rms(across, 0.62, 0.7, 0) == doctest::Approx(rms(across, 0.62, 0.7, 1)).epsilon(0.02));
        CHECK(rms(down, 0.12, 0.2, 0) == doctest::Approx(rms(down, 0.12, 0.2, 1)).epsilon(0.001));
        // A soft run is quieter, and nothing sounds before a key is played.
        CHECK(rms(run({}, 30), 0.1, 1.3) < rms(down, 0.1, 1.3) * 0.7);
        auto idle = render(*load("instruments/chimes.dsp").processor, 0.5, nullptr, {}).audio;
        CHECK(peak(idle) < 1e-6);

        auto ref = render(*load("instruments/chimes.dsp", {{"sweep", 0.5f}, {"ring", 0.8f}}).processor, 2.0, nullptr, {{0.1, 0.2, 72, 100}, {1.0, 1.1, 67, 90}});
        CHECK(peak(ref.audio) < 0.98);
        checkReference("chimes", ref.audio);
        checkSpeed("chimes", ref);
    }

    TEST_CASE("weather: wind, rain, surf and fire from noise, in gusts and waves, a little different on each side") {
        auto m = load("instruments/weather.dsp");
        CHECK(m.voices == 4);
        CHECK(m.processor->isInstrument());
        // One key held for four and a half seconds, arriving at once unless asked otherwise.
        auto sky = [](std::map<std::string, float> p, int velocity = 100, int key = 60) {
            if (!p.count("attack")) p["attack"] = 0.01f;
            if (!p.count("release")) p["release"] = 0.05f;
            auto r = render(*load("instruments/weather.dsp", std::move(p)).processor, 5.0, nullptr, {{0.1, 4.6, key, velocity}}).audio;
            CHECK(allFinite(r));
            CHECK(peak(r) < 1.0);
            return r;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        auto band = [&](const AudioData& a, double lo, double hi) { return bandAt(part(a, 0.2, 4.4), lo, hi); };
        // The most and the least of the loudness over fifths of a second.
        auto swell = [&](const AudioData& a) {
            double least = 1e9, most = 0;
            for (double t = 0.4; t < 4.4; t += 0.2) {
                const double v = rms(a, t, t + 0.2);
                least = std::min(least, v);
                most = std::max(most, v);
            }
            return most / (least + 1e-9);
        };
        std::vector<AudioData> scenes;
        for (float scene : {0.f, 1.f, 2.f, 3.f}) {
            CAPTURE(scene);
            const auto a = sky({{"scene", scene}});
            INFO("peak " << 20 * std::log10(peak(a)));
            // Silent until the key, there while it is held, and gone after it.
            CHECK(rms(a, 0.0, 0.09) < 1e-6);
            CHECK(rms(a, 0.2, 4.4) > 0.004);
            CHECK(peak(a) > 0.12);
            CHECK(peak(a) < 0.24);
            CHECK(rms(a, 4.85, 5.0) < rms(a, 0.2, 4.4) * 0.01);
            scenes.push_back(a);
        }
        const auto& wind = scenes[0];
        const auto& rain = scenes[1];
        const auto& fire = scenes[3];
        // Wind is low and middle, rain is high, and a fire rumbles under its crackle.
        CHECK(band(wind, 200.0, 1500.0) > band(wind, 4000.0, 12000.0) * 5.0);
        CHECK(band(rain, 4000.0, 12000.0) > band(rain, 200.0, 1500.0) * 2.0);
        CHECK(band(fire, 40.0, 250.0) / band(fire, 250.0, 12000.0) > band(rain, 40.0, 250.0) / band(rain, 250.0, 12000.0) * 10.0);
        // A stronger fire crackles more, and by more than its rumble grows.
        const auto blaze = sky({{"scene", 3.f}, {"strength", 1.f}, {"gusts", 0.f}}), embers = sky({{"scene", 3.f}, {"strength", 0.f}, {"gusts", 0.f}});
        CHECK(band(blaze, 1500.0, 4000.0) > band(embers, 1500.0, 4000.0) * 3.0);
        CHECK(band(blaze, 1500.0, 4000.0) / band(blaze, 40.0, 150.0) > band(embers, 1500.0, 4000.0) / band(embers, 40.0, 150.0) * 1.1);
        // Gusts come and go at their pace; without them the wind is steady.
        CHECK(swell(sky({{"gusts", 1.f}, {"pace", 0.4f}})) > 3.0);
        CHECK(swell(sky({{"gusts", 0.f}})) < 1.6);
        // Surf comes in, breaks and draws back once every turn: with two-second waves, what is heard repeats after two seconds.
        const auto surf = sky({{"scene", 2.f}, {"gusts", 1.f}, {"pace", 0.5f}});
        CHECK(swell(surf) > 4.0);
        CHECK(rms(surf, 1.2, 1.5) == doctest::Approx(rms(surf, 3.2, 3.5)).epsilon(0.25));
        CHECK(rms(surf, 1.2, 1.5) > rms(surf, 0.3, 0.6) * 2.0);
        // More strength is more of it.
        CHECK(rms(sky({{"scene", 1.f}, {"strength", 1.f}}), 0.2, 4.4) > rms(sky({{"scene", 1.f}, {"strength", 0.1f}}), 0.2, 4.4) * 2.0);
        CHECK(rms(sky({{"strength", 1.f}, {"gusts", 0.f}}), 0.2, 4.4) > rms(sky({{"strength", 0.1f}, {"gusts", 0.f}}), 0.2, 4.4) * 1.5);
        // A higher tone and a higher key are both brighter.
        auto top = [&](const AudioData& a) { return band(a, 1500.0, 6000.0) / band(a, 100.0, 600.0); };
        CHECK(top(sky({{"tone", 1.f}, {"gusts", 0.f}})) > top(sky({{"tone", -1.f}, {"gusts", 0.f}})) * 4.0);
        CHECK(top(sky({{"gusts", 0.f}}, 100, 84)) > top(sky({{"gusts", 0.f}}, 100, 36)) * 4.0);
        // Each side has its own weather, unless the sides are brought together.
        auto apart = [&](const AudioData& a) {
            double sum = 0;
            for (size_t i = static_cast<size_t>(0.2 * kRate); i < static_cast<size_t>(4.4 * kRate); ++i) sum += std::pow(double(a.channels[0][i]) - a.channels[1][i], 2);
            return std::sqrt(sum / (4.2 * kRate)) / rms(a, 0.2, 4.4);
        };
        CHECK(apart(wind) > 0.7);
        CHECK(apart(sky({{"wide", 0.f}})) < 1e-4);
        // It can take its time to arrive and to go.
        const auto slow = sky({{"gusts", 0.f}, {"attack", 2.f}, {"release", 2.f}});
        CHECK(rms(slow, 0.1, 0.4) < rms(slow, 3.0, 4.0) * 0.4);
        CHECK(rms(slow, 4.7, 4.9) > rms(slow, 3.0, 4.0) * 0.1);
        // A soft key is quieter, and nothing sounds before a key is played.
        CHECK(rms(sky({{"gusts", 0.f}}, 30), 0.2, 4.4) < rms(sky({{"gusts", 0.f}}), 0.2, 4.4) * 0.8);
        auto idle = render(*load("instruments/weather.dsp").processor, 0.5, nullptr, {}).audio;
        CHECK(peak(idle) < 1e-6);

        auto ref = render(*load("instruments/weather.dsp", {{"scene", 2.f}, {"pace", 0.6f}, {"attack", 0.05f}, {"release", 0.3f}}).processor, 3.0, nullptr, {{0.1, 2.5, 60, 100}});
        CHECK(peak(ref.audio) < 0.98);
        checkReference("weather", ref.audio);
        checkSpeed("weather", ref);
    }

    TEST_CASE("wobble: a bass whose filter opens and shuts so many times to the beat, with the clock") {
        auto m = load("instruments/wobble.dsp");
        CHECK(m.voices == 1);
        CHECK(m.processor->isInstrument());
        // One held A (110 Hz) with no drive, a square below or slide unless asked for.
        auto hold = [](std::map<std::string, float> p, double bpm = 120.0, int velocity = 100) {
            for (const auto& [k, v] : std::map<std::string, float>{{"drive", 0.f}, {"sub", 0.f}, {"detune", 0.f}})
                if (!p.count(k)) p[k] = v;
            auto r = render(*load("instruments/wobble.dsp", std::move(p)).processor, 3.0, nullptr, {{0.0, 2.9, 45, velocity}}, bpm).audio;
            CHECK(allFinite(r));
            CHECK(peak(r) < 1.0);
            return r;
        };
        auto part = [](const AudioData& a, double from, double to) {
            AudioData x;
            x.sampleRate = a.sampleRate;
            for (const auto& ch : a.channels)
                x.channels.emplace_back(ch.begin() + static_cast<long>(from * kRate), ch.begin() + static_cast<long>(to * kRate));
            return x;
        };
        const double f = 110.0;
        // How much of the sound is well above the note, around the time `at`.
        auto top = [&](const AudioData& a, double at) { return bandAt(part(a, at - 0.07, at + 0.03), 900.0, 6000.0); };
        // At 120 a wobble every quarter is two a second: shut on each beat, open half way between.
        const auto quarter = hold({{"division", 2.f}});
        for (double b : {1.0, 1.5, 2.0}) {
            CAPTURE(b);
            CHECK(top(quarter, b + 0.25) > top(quarter, b) * 5.0);
            CHECK(top(quarter, b + 0.25) > top(quarter, b + 0.5) * 5.0);
        }
        CHECK(pitchOf(quarter, 1.0, 2.0, 30.0, 400.0) == doctest::Approx(f).epsilon(0.02));
        CHECK(rms(quarter, 1.0, 2.0, 1) == doctest::Approx(rms(quarter, 1.0, 2.0, 0)).epsilon(0.001));
        // An eighth is twice as often: open where the quarter was half way, and shut again where it was open.
        const auto eighth = hold({{"division", 3.f}});
        CHECK(top(eighth, 1.125) > top(eighth, 1.25) * 3.0);
        CHECK(top(eighth, 1.375) > top(eighth, 1.25) * 3.0);
        // It goes by the tempo: at 60 the quarter wobble takes a second.
        const auto slow = hold({{"division", 2.f}}, 60.0);
        CHECK(top(slow, 1.5) > top(slow, 1.0) * 5.0);
        CHECK(top(slow, 1.5) > top(slow, 2.0) * 5.0);
        // Off the clock it goes by its own rate: at 1 Hz from the start, open at a half and at one and a half.
        const auto loose = hold({{"sync", 0.f}, {"rate", 1.f}});
        CHECK(top(loose, 1.5) > top(loose, 1.0) * 5.0);
        CHECK(top(loose, 1.5) > top(loose, 2.0) * 5.0);
        // With no depth it does not move, and the floor says where it sits.
        const auto still = hold({{"depth", 0.f}});
        CHECK(top(still, 1.25) == doctest::Approx(top(still, 1.0)).epsilon(0.15));
        CHECK(top(hold({{"depth", 0.f}, {"floor", 1500.f}}), 1.25) > top(still, 1.25) * 4.0);
        // More depth opens further.
        CHECK(bandAt(part(hold({{"division", 2.f}, {"depth", 6.f}}), 1.2, 1.3), 2500.0, 8000.0) > bandAt(part(hold({{"division", 2.f}, {"depth", 2.f}}), 1.2, 1.3), 2500.0, 8000.0) * 4.0);
        // A snapping curve jumps open and stays there: it is at least three quarters as bright as its brightest for more of each turn.
        auto wideOpen = [&](const AudioData& a) {
            std::vector<double> tops;
            for (double t = 1.0; t < 2.0; t += 0.02) tops.push_back(top(a, t));
            const double most = *std::max_element(tops.begin(), tops.end());
            return double(std::count_if(tops.begin(), tops.end(), [&](double v) { return v > most * 0.75; })) / double(tops.size());
        };
        const double snappedOpen = wideOpen(hold({{"division", 2.f}, {"curve", 1.f}})), smoothOpen = wideOpen(hold({{"division", 2.f}, {"curve", 0.f}}));
        INFO("snapped " << snappedOpen << ", smooth " << smoothOpen);
        CHECK(snappedOpen > smoothOpen + 0.08);
        // The square below is an octave under the note and stays when the filter is shut.
        const auto under = hold({{"sub", 1.f}, {"depth", 0.f}, {"floor", 40.f}});
        CHECK(partialAt(part(under, 1.0, 2.0), f / 2) > partialAt(part(still, 1.0, 2.0), f / 2) * 10.0 + 1e-4);
        // A new note while the last is held slides there.
        auto slid = render(*load("instruments/wobble.dsp", {{"depth", 0.f}, {"floor", 800.f}, {"glide", 0.6f}, {"sub", 0.f}, {"detune", 0.f}}).processor, 3.0, nullptr,
                           {{0.0, 2.9, 33, 100}, {1.0, 2.9, 45, 100}}).audio;
        const double mid = pitchOf(slid, 1.08, 1.2, 30.0, 300.0);
        CHECK(mid > 60.0);
        CHECK(mid < 105.0);
        CHECK(pitchOf(slid, 2.3, 2.8, 30.0, 300.0) == doctest::Approx(110.0).epsilon(0.02));
        // A soft note is quieter, a note stops when its key comes up, and nothing sounds before a key is played.
        CHECK(rms(hold({}, 120.0, 30), 1.0, 2.0) < rms(hold({}), 1.0, 2.0) * 0.7);
        auto cut = render(*load("instruments/wobble.dsp", {{"release", 0.02f}}).processor, 1.0, nullptr, {{0.1, 0.3, 33, 100}}).audio;
        CHECK(rms(cut, 0.5, 1.0) < 1e-4);
        auto idle = render(*load("instruments/wobble.dsp").processor, 0.5, nullptr, {}).audio;
        CHECK(peak(idle) < 1e-6);

        auto ref = render(*load("instruments/wobble.dsp").processor, 2.0, nullptr, {{0.1, 0.9, 33, 100}, {0.8, 1.8, 40, 90}});
        CHECK(peak(ref.audio) < 0.98);
        checkReference("wobble", ref.audio);
        checkSpeed("wobble", ref);
    }

    TEST_CASE("the bundled modules name their choices") {
        auto choices = [](const std::string& module, const std::string& id) {
            auto m = load(module);
            for (const auto& p : m.processor->parameters())
                if (p.id == id) return p.choices;
            FAIL(module << " has no parameter " << id);
            return std::vector<std::string>{};
        };
        CHECK(choices("effects/filter.dsp", "mode") == std::vector<std::string>{"Low-pass", "Band-pass", "High-pass"});
        CHECK(choices("effects/filter.dsp", "division").size() == 6);
        CHECK(choices("effects/delay.dsp", "division").size() == 6);
        CHECK(choices("effects/tremolo.dsp", "division").size() == 6);
        CHECK(choices("effects/ringmod.dsp", "mode") == std::vector<std::string>{"Ring", "Shift up", "Shift down"});
        CHECK(choices("effects/resonator.dsp", "chord").size() == 7);
        CHECK(choices("effects/freeze.dsp", "freeze") == std::vector<std::string>{"Off", "On"});
        CHECK(choices("instruments/organ.dsp", "rotary") == std::vector<std::string>{"Still", "Slow", "Fast"});
        CHECK(choices("instruments/sampler.dsp", "one shot") == std::vector<std::string>{"Off", "On"});
        // Every whole-number control with a short range has names, in every bundled module.
        for (const auto& entry : fs::recursive_directory_iterator(SIGNALBOX_MODULES_DIR)) {
            if (entry.path().extension() != ".dsp") continue;
            const std::string rel = fs::relative(entry.path(), SIGNALBOX_MODULES_DIR).string();
            std::ifstream f(entry.path());
            std::stringstream ss;
            ss << f.rdbuf();
            if (ss.str().find("nentry(") == std::string::npos) continue;
            CAPTURE(rel);
            auto m = load(rel);
            size_t named = 0;
            for (const auto& p : m.processor->parameters()) named += p.choices.empty() ? 0 : 1;
            size_t entries = 0;
            for (size_t at = ss.str().find("nentry("); at != std::string::npos; at = ss.str().find("nentry(", at + 1)) ++entries;
            CHECK(named >= entries);
        }
    }

    TEST_CASE("the presets that come with a module name its own parameters, in range, and sound") {
        int files = 0;
        for (const auto& entry : fs::recursive_directory_iterator(SIGNALBOX_MODULES_DIR)) {
            const std::string file = entry.path().filename().string();
            const std::string ending = ".presets.json";
            if (file.size() <= ending.size() || file.compare(file.size() - ending.size(), ending.size(), ending) != 0) continue;
            const auto rel = fs::relative(entry.path(), SIGNALBOX_MODULES_DIR).string();
            // The built-in MIDI effects' presets have no module file; tests/contract/midifx-presets.test.mjs checks those.
            if (rel.rfind("midi-effects", 0) == 0) continue;
            ++files;
            CAPTURE(rel);
            std::ifstream in(entry.path());
            const auto doc = nlohmann::json::parse(in, nullptr, false);
            REQUIRE(doc.is_object());
            CHECK(doc.value("format", "") == "signalbox-presets");
            REQUIRE(doc["presets"].is_array());
            CHECK(doc["presets"].size() >= 2);
            // The module it belongs to is the .dsp of the same name beside it.
            std::string module = rel.substr(0, rel.size() - ending.size()) + ".dsp";
            const auto infos = load(module).processor->parameters();
            std::vector<std::string> names;
            for (const auto& preset : doc["presets"]) {
                const std::string name = preset.value("name", "");
                CAPTURE(name);
                CHECK_FALSE(name.empty());
                CHECK(name.size() <= 80);
                CHECK(name.find_first_of("/\\:*?\"<>|") == std::string::npos);
                CHECK(std::find(names.begin(), names.end(), name) == names.end());
                names.push_back(name);
                REQUIRE(preset["values"].is_object());
                std::map<std::string, float> values;
                for (auto it = preset["values"].begin(); it != preset["values"].end(); ++it) {
                    const std::string id = it.key();
                    CAPTURE(id);
                    const auto info = std::find_if(infos.begin(), infos.end(), [&](const ParameterInfo& i) { return i.id == id; });
                    REQUIRE(info != infos.end());
                    REQUIRE(it.value().is_number());
                    const float v = it.value().get<float>();
                    CHECK(v >= std::min(info->min, info->max));
                    CHECK(v <= std::max(info->min, info->max));
                    values[id] = v;
                }
                // It makes a sound, and a full chord stays under full scale.
                auto m = load(module, values);
                if (m.processor->isInstrument()) {
                    auto r = render(*m.processor, 1.5, nullptr, {{0.1, 1.0, 48, 110}, {0.1, 1.0, 55, 110}, {0.1, 1.0, 60, 110}, {0.1, 1.0, 64, 110}});
                    CHECK(allFinite(r.audio));
                    // A preset with a slow attack has barely begun by then.
                    const bool slow = values.count("attack") && values["attack"] > 1.0f;
                    if (slow) CHECK(rms(r.audio, 0.5, 1.0) > 0.0003);
                    else CHECK(rms(r.audio, 0.1, 0.4) > 0.003);
                    CHECK(peak(r.audio) <= 1.0);
                } else {
                    // An effect: a phrase goes through and comes out sane.
                    const auto in = phrase(2.0);
                    auto r = render(*m.processor, 2.0, &in);
                    CHECK(allFinite(r.audio));
                    CHECK(peak(r.audio) < 4.0);
                }
            }
        }
        CHECK(files >= 20);
    }

    TEST_CASE("clipper: peaks are cut at the ceiling, what is under it passes untouched, and soft rounds the corner") {
        auto with = [](std::map<std::string, float> p, const AudioData& in) {
            return render(*load("effects/clipper.dsp", std::move(p)).processor, 1.0, &in).audio;
        };
        const double ceiling = std::pow(10.0, -6.0 / 20.0);
        // A loud tone is cut flat at the ceiling, and that makes overtones.
        const auto loud = sine(200.0, 1.0, 0.9);
        const auto hard = with({{"ceiling", -6.f}, {"soft", 0.f}}, loud);
        CHECK(allFinite(hard));
        CHECK(peak(hard) <= ceiling * 1.001);
        CHECK(peak(hard) > ceiling * 0.99);
        CHECK(partialAt(hard, 600.0) > 0.03);
        // A tone under the ceiling comes out exactly as it went in, soft or not, with no delay.
        const auto quiet = sine(200.0, 1.0, 0.1);
        for (float soft : {0.f, 1.f}) {
            const auto same = with({{"ceiling", -6.f}, {"soft", soft}}, quiet);
            for (size_t i = 0; i < quiet.numFrames(); i += 97) CHECK(same.channels[0][i] == doctest::Approx(quiet.channels[0][i]).epsilon(1e-5));
        }
        // Soft never passes the ceiling either, starts bending sooner, and has less of the high overtones.
        const auto round = with({{"ceiling", -6.f}, {"soft", 1.f}}, loud);
        CHECK(peak(round) <= ceiling * 1.001);
        CHECK(partialAt(round, 200.0) < partialAt(hard, 200.0));
        CHECK(partialAt(round, 3000.0) + partialAt(round, 3400.0) < (partialAt(hard, 3000.0) + partialAt(hard, 3400.0)) * 0.5);
        // Gain pushes a quiet tone into the ceiling, and level turns the result up afterwards.
        const auto pushed = with({{"ceiling", -6.f}, {"soft", 0.f}, {"gain", 20.f}}, quiet);
        CHECK(peak(pushed) == doctest::Approx(ceiling).epsilon(0.01));
        const auto up = with({{"ceiling", -6.f}, {"soft", 0.f}, {"gain", 20.f}, {"level", 3.f}}, quiet);
        CHECK(peak(up) == doctest::Approx(ceiling * std::pow(10.0, 3.0 / 20.0)).epsilon(0.01));
        // Listen plays only what was cut off: nothing for the quiet tone, the tips for the loud one.
        CHECK(peak(with({{"ceiling", -6.f}, {"soft", 0.f}, {"listen", 1.f}}, quiet)) < 1e-6);
        const auto tips = with({{"ceiling", -6.f}, {"soft", 0.f}, {"listen", 1.f}}, loud);
        CHECK(peak(tips) == doctest::Approx(0.9 - ceiling).epsilon(0.02));

        const auto in = phrase(3.0);
        auto ref = render(*load("effects/clipper.dsp", {{"gain", 9.f}}).processor, 3.0, &in);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("clipper", ref.audio);
        checkSpeed("clipper", ref);
    }

    TEST_CASE("dehiss: hiss by itself is taken down, a bright sound opens the filter, and a low note does not hide the hiss") {
        auto with = [](std::map<std::string, float> p, const AudioData& in) {
            return render(*load("effects/dehiss.dsp", std::move(p)).processor, 1.0, &in).audio;
        };
        auto plus = [](AudioData a, const AudioData& b) {
            for (size_t ch = 0; ch < a.channels.size(); ++ch)
                for (size_t i = 0; i < a.numFrames(); ++i) a.channels[ch][i] += b.channels[ch][i];
            return a;
        };
        // Quiet hiss alone: its top comes down a long way and its bottom stays.
        const auto noise = hiss(1.0, 0.003);
        const auto cleaned = with({}, noise);
        CHECK(allFinite(cleaned));
        CHECK(bandAt(cleaned, 6000.0, 10000.0) < bandAt(noise, 6000.0, 10000.0) * 0.25);
        CHECK(bandAt(cleaned, 100.0, 600.0) > bandAt(noise, 100.0, 600.0) * 0.85);
        // More amount takes more, and at 0 the sound is exactly as it came.
        CHECK(bandAt(with({{"amount", 0.4f}}, noise), 6000.0, 10000.0) > bandAt(cleaned, 6000.0, 10000.0) * 1.5);
        const auto same = with({{"amount", 0.f}}, noise);
        for (size_t i = 0; i < noise.numFrames(); i += 97) CHECK(same.channels[0][i] == doctest::Approx(noise.channels[0][i]).epsilon(1e-5));
        // A filter that comes less far down leaves the middle of the hiss alone.
        CHECK(bandAt(with({{"down to", 8000.f}}, noise), 3000.0, 5000.0) > bandAt(with({{"down to", 500.f}}, noise), 3000.0, 5000.0) * 2);
        // A bright sound over the threshold opens the filter: it passes nearly whole.
        const auto bright = sine(7000.0, 1.0, 0.3);
        CHECK(partialAt(with({}, bright), 7000.0) > 0.3 * 0.85);
        // A low note does not open it: the note passes and the hiss above it still comes down.
        const auto low = plus(sine(200.0, 1.0, 0.4), noise);
        const auto lowCleaned = with({}, low);
        CHECK(partialAt(lowCleaned, 200.0) == doctest::Approx(0.4).epsilon(0.03));
        CHECK(bandAt(lowCleaned, 6000.0, 10000.0) < bandAt(low, 6000.0, 10000.0) * 0.3);
        // With a threshold under the hiss, nothing counts as hiss and the top stays.
        CHECK(bandAt(with({{"threshold", -80.f}}, noise), 6000.0, 10000.0) > bandAt(noise, 6000.0, 10000.0) * 0.8);
        // Listen plays what is taken out: for hiss alone, most of its top.
        CHECK(bandAt(with({{"listen", 1.f}}, noise), 6000.0, 10000.0) > bandAt(noise, 6000.0, 10000.0) * 0.6);

        auto in = plus(phrase(3.0), hiss(3.0, 0.004));
        auto ref = render(*load("effects/dehiss.dsp").processor, 3.0, &in);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("dehiss", ref.audio);
        checkSpeed("dehiss", ref);
    }

    TEST_CASE("body: a sound put inside a body rings at that body's pitches, which move with its size") {
        auto with = [](std::map<std::string, float> p, const AudioData& in, double seconds = 1.0) {
            return render(*load("effects/body.dsp", std::move(p)).processor, seconds, &in).audio;
        };
        // How much louder or quieter a tone comes out than it went in.
        auto gainAt = [&](double hz, std::map<std::string, float> p) {
            const auto tone = sine(hz, 1.0, 0.2);
            p["amount"] = 1.f;
            return partialAt(with(std::move(p), tone), hz) / 0.2;
        };
        // A guitar's box rings at 200 Hz and not at 150 or 240.
        CHECK(gainAt(200.0, {}) > gainAt(150.0, {}) * 2);
        CHECK(gainAt(200.0, {}) > gainAt(240.0, {}) * 2);
        // A violin rings at 280 Hz; half the size and that ring is at 560, twice the size and it is at 140.
        CHECK(gainAt(280.0, {{"body", 1.f}}) > gainAt(140.0, {{"body", 1.f}}) * 3);
        CHECK(gainAt(140.0, {{"body", 1.f}, {"size", 2.f}}) > gainAt(140.0, {{"body", 1.f}}) * 3);
        CHECK(gainAt(370.0, {{"body", 1.f}, {"size", 0.5f}}) < gainAt(560.0, {{"body", 1.f}, {"size", 0.5f}}) * 0.5);
        // Bodies differ: a tin can rings far up where a guitar and a cardboard box have nothing.
        CHECK(gainAt(3400.0, {{"body", 5.f}}) > gainAt(3400.0, {{"body", 0.f}}) * 5);
        CHECK(gainAt(3400.0, {{"body", 5.f}}) > gainAt(3400.0, {{"body", 6.f}}) * 5);
        // With amount 0 the sound is exactly as it came, and nothing gets out of hand at any setting.
        const auto in = phrase(1.0);
        const auto same = with({{"amount", 0.f}}, in);
        for (size_t i = 0; i < in.numFrames(); i += 97) CHECK(same.channels[0][i] == doctest::Approx(in.channels[0][i]).epsilon(1e-5));
        for (float body = 0.f; body < 6.5f; body += 1.f) {
            const auto out = with({{"body", body}, {"amount", 1.f}, {"ring", 1.f}}, in);
            CHECK(allFinite(out));
            CHECK(peak(out) < 1.5);
            CHECK(rms(out, 0.1, 0.9) > rms(in, 0.1, 0.9) * 0.1);
        }
        // More ring: a knock on the body rings for longer.
        const auto click = impulse(1.0);
        CHECK(rms(with({{"body", 4.f}, {"amount", 1.f}, {"ring", 1.f}}, click), 0.05, 0.1) > rms(with({{"body", 4.f}, {"amount", 1.f}, {"ring", 0.f}}, click), 0.05, 0.1) * 10);

        const auto long3 = phrase(3.0);
        auto ref = render(*load("effects/body.dsp").processor, 3.0, &long3);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("body", ref.audio);
        checkSpeed("body", ref);
    }

    TEST_CASE("limiter: nothing passes the ceiling, quiet sound is left alone, and it says how late it is") {
        const double ceiling = std::pow(10.0, -1.0 / 20.0);
        const auto loud = phrase(2.0);
        auto m = load("effects/limiter.dsp", {{"gain", 18.f}});
        auto hot = render(*m.processor, 2.0, &loud);
        CHECK(allFinite(hot.audio));
        CHECK(peak(hot.audio) <= ceiling + 1e-4);
        CHECK(peak(hot.audio) > ceiling * 0.9);
        CHECK(m.processor->latencySamples() == static_cast<int>(std::lround(0.005 * kRate)));
        // Turned up 18 dB it is much louder on average than the original, with the same top.
        CHECK(rms(hot.audio, 0.1, 2.0) > rms(loud, 0.1, 2.0) * 2.0);

        const auto quiet = sine(440.0, 1.0, 0.1);
        auto same = render(*load("effects/limiter.dsp").processor, 1.0, &quiet);
        CHECK(rms(same.audio, 0.2, 1.0) == doctest::Approx(rms(quiet, 0.2, 1.0)).epsilon(0.005));
        // The output is the input 5 ms later.
        const auto late = static_cast<size_t>(std::lround(0.005 * kRate));
        double worst = 0.0;
        for (size_t i = static_cast<size_t>(0.2 * kRate); i < quiet.numFrames(); ++i)
            worst = std::max(worst, std::abs(double(same.audio.channels[0][i]) - quiet.channels[0][i - late]));
        CHECK(worst < 1e-3);

        // A lower ceiling holds too.
        auto low = render(*load("effects/limiter.dsp", {{"gain", 12.f}, {"ceiling", -6.f}}).processor, 2.0, &loud);
        CHECK(peak(low.audio) <= std::pow(10.0, -6.0 / 20.0) + 1e-4);

        auto ref = render(*load("effects/limiter.dsp", {{"gain", 12.f}}).processor, 2.0, &loud);
        checkReference("limiter", ref.audio);
        checkSpeed("limiter", ref);
    }

    TEST_CASE("tune: a sound off the note is moved to the nearest note of the clock's key, chord or semitone") {
        // A steady tone through the effect with a clock in a key; returns the pitch that comes out,
        // counted from how often the sound crosses zero in its last second.
        struct Clock {
            int keyRoot = 0;
            uint16_t keyMask = 0;
            int chordRoot = 0;
            uint16_t chordMask = 0;
            float a4 = 440.0f;
        };
        auto through = [](double hz, std::map<std::string, float> p, Clock clock = {}) {
            auto m = load("effects/tune.dsp", std::move(p));
            m.processor->prepare(kRate, kBlock);
            std::vector<float> l(kBlock), r(kBlock), out;
            float* audio[2] = {l.data(), r.data()};
            for (int pos = 0; pos < static_cast<int>(3.0 * kRate); pos += kBlock) {
                for (int i = 0; i < kBlock; ++i) l[i] = r[i] = 0.3f * static_cast<float>(std::sin(2.0 * M_PI * hz * (pos + i) / kRate));
                TimeInfo t;
                t.sampleRate = kRate;
                t.keyRoot = clock.keyRoot;
                t.keyMask = clock.keyMask;
                t.chordRoot = clock.chordRoot;
                t.chordMask = clock.chordMask;
                t.a4 = clock.a4;
                m.processor->process(audio, 2, kBlock, {}, t);
                out.insert(out.end(), l.begin(), l.end());
            }
            int crossings = 0;
            const size_t from = static_cast<size_t>(2.0 * kRate), to = static_cast<size_t>(3.0 * kRate);
            for (size_t i = from + 1; i < to; ++i) {
                CHECK(std::isfinite(out[i]));
                if (out[i - 1] <= 0.0f && out[i] > 0.0f) ++crossings;
            }
            return static_cast<double>(crossings);
        };
        const uint16_t major = 0b101010110101;
        // 450 Hz is a sharp A: every semitone allowed, it comes down to 440.
        CHECK(through(450.0, {{"notes", 2.f}}) == doctest::Approx(440.0).epsilon(0.004));
        // A clock with no key allows every semitone too.
        CHECK(through(450.0, {}) == doctest::Approx(440.0).epsilon(0.004));
        // In C major there is no B flat: a slightly sharp B flat (469 Hz) goes up to B, a flat one (463 Hz) down to A.
        CHECK(through(469.0, {}, {0, major}) == doctest::Approx(493.88).epsilon(0.004));
        CHECK(through(463.0, {}, {0, major}) == doctest::Approx(440.0).epsilon(0.004));
        // In F major there is one, and it stays.
        CHECK(through(469.0, {}, {5, major}) == doctest::Approx(466.16).epsilon(0.004));
        // By the chord: over C major (C E G) the same sound goes to the nearest of those, G below it would be
        // further than C above (523.25 Hz).
        CHECK(through(469.0, {{"notes", 1.f}}, {0, major, 0, 0b000010010001}) == doctest::Approx(523.25).epsilon(0.004));
        // No chord at the moment: every semitone.
        CHECK(through(450.0, {{"notes", 1.f}}, {0, major}) == doctest::Approx(440.0).epsilon(0.004));
        // Half the amount goes half the way (in pitch: about 445 Hz); none leaves it alone.
        CHECK(through(450.0, {{"notes", 2.f}, {"amount", 0.5f}}) == doctest::Approx(445.0).epsilon(0.003));
        CHECK(through(450.0, {{"notes", 2.f}, {"amount", 0.f}}) == doctest::Approx(450.0).epsilon(0.002));
        // A clock tuned to 432 puts the notes somewhere else: 440 is then a sharp A and comes down.
        CHECK(through(440.0, {{"notes", 2.f}}, {0, 0, 0, 0, 432.0f}) == doctest::Approx(432.0).epsilon(0.004));
        // Shift moves the tuned sound by semitones: an octave down.
        CHECK(through(450.0, {{"notes", 2.f}, {"shift", -12.f}}) == doctest::Approx(220.0).epsilon(0.006));
        // Mix 0 is the sound as it came.
        const auto ph = phrase(3.0);
        auto dry = render(*load("effects/tune.dsp", {{"mix", 0.f}}).processor, 3.0, &ph);
        CHECK(rms(dry.audio, 0.5, 3.0) == doctest::Approx(rms(ph, 0.5, 3.0)).epsilon(0.001));

        auto ref = render(*load("effects/tune.dsp", {{"notes", 2.f}}).processor, 3.0, &ph);
        CHECK(allFinite(ref.audio));
        checkReference("tune", ref.audio);
        checkSpeed("tune", ref);
    }

    TEST_CASE("harmony: added voices sit a number of notes of the clock's key away, and stay in the key") {
        // A steady tone through the effect with a clock in a key; returns what came out of the left side.
        auto through = [](double hz, std::map<std::string, float> p, int keyRoot = 0, uint16_t keyMask = 0) {
            auto m = load("effects/harmony.dsp", std::move(p));
            m.processor->prepare(kRate, kBlock);
            std::vector<float> l(kBlock), r(kBlock);
            AudioData out;
            out.sampleRate = kRate;
            out.channels.resize(2);
            float* audio[2] = {l.data(), r.data()};
            for (int pos = 0; pos < static_cast<int>(3.0 * kRate); pos += kBlock) {
                for (int i = 0; i < kBlock; ++i) l[i] = r[i] = 0.3f * static_cast<float>(std::sin(2.0 * M_PI * hz * (pos + i) / kRate));
                TimeInfo t;
                t.sampleRate = kRate;
                t.keyRoot = keyRoot;
                t.keyMask = keyMask;
                m.processor->process(audio, 2, kBlock, {}, t);
                out.channels[0].insert(out.channels[0].end(), l.begin(), l.end());
                out.channels[1].insert(out.channels[1].end(), r.begin(), r.end());
            }
            CHECK(allFinite(out));
            return out;
        };
        // The pitch of a single voice, counted from how often it crosses zero in the last second.
        auto pitch = [](const AudioData& a) {
            int crossings = 0;
            const auto& x = a.channels[0];
            for (size_t i = static_cast<size_t>(2.0 * kRate) + 1; i < static_cast<size_t>(3.0 * kRate); ++i)
                if (x[i - 1] <= 0.0f && x[i] > 0.0f) ++crossings;
            return static_cast<double>(crossings);
        };
        const uint16_t major = 0b101010110101;
        // Over an A in C major, two notes up is C (523.25 Hz) and two down is F (349.23 Hz).
        CHECK(pitch(through(440.0, {{"mix", 1.f}}, 0, major)) == doctest::Approx(523.25).epsilon(0.01));
        CHECK(pitch(through(440.0, {{"mix", 1.f}, {"first", -2.f}}, 0, major)) == doctest::Approx(349.23).epsilon(0.01));
        // One note up is B in C major and B flat in F major.
        CHECK(pitch(through(440.0, {{"mix", 1.f}, {"first", 1.f}}, 0, major)) == doctest::Approx(493.88).epsilon(0.01));
        CHECK(pitch(through(440.0, {{"mix", 1.f}, {"first", 1.f}}, 5, major)) == doctest::Approx(466.16).epsilon(0.01));
        // Seven notes of a seven-note key is an octave.
        CHECK(pitch(through(440.0, {{"mix", 1.f}, {"first", -7.f}}, 0, major)) == doctest::Approx(220.0).epsilon(0.03));
        // A singer a little sharp still gets a voice on the note.
        CHECK(pitch(through(450.0, {{"mix", 1.f}}, 0, major)) == doctest::Approx(523.25).epsilon(0.01));
        // A clock with no key: the voice moves by semitones.
        CHECK(pitch(through(440.0, {{"mix", 1.f}})) == doctest::Approx(493.88).epsilon(0.01));
        // Two voices at once: both are there, and neither is with only the sound as it came.
        auto both = through(440.0, {{"mix", 1.f}, {"second", 4.f}, {"wide", 0.f}}, 0, major);
        auto none = through(440.0, {{"mix", 0.f}, {"second", 4.f}}, 0, major);
        // Measured over a second and a half a sung voice is never exactly steady, so these are small numbers;
        // what counts is that C and E are there and the D between them and the plain sound are not.
        CHECK(partialAt(both, 523.25, 0) > partialAt(both, 587.33, 0) * 4);
        CHECK(partialAt(both, 659.26, 0) > partialAt(both, 587.33, 0) * 4);
        CHECK(partialAt(both, 523.25, 0) > partialAt(none, 523.25, 0) * 20);
        CHECK(partialAt(both, 659.26, 0) > partialAt(none, 659.26, 0) * 10);
        CHECK(pitch(none) == doctest::Approx(440.0).epsilon(0.003));
        // Wide puts the first voice to the left and the second to the right.
        auto apart = through(440.0, {{"mix", 1.f}, {"second", 4.f}, {"wide", 1.f}}, 0, major);
        CHECK(partialAt(apart, 523.25, 0) > partialAt(apart, 523.25, 1) * 5);
        CHECK(partialAt(apart, 659.26, 1) > partialAt(apart, 659.26, 0) * 5);
        // A voice set to 0 is off: with both off and mix 1 nothing comes out.
        auto off = through(440.0, {{"mix", 1.f}, {"first", 0.f}});
        CHECK(rms(off, 2.0, 3.0) < 0.001);

        const auto ph = phrase(3.0);
        auto ref = render(*load("effects/harmony.dsp", {{"second", 4.f}}).processor, 3.0, &ph);
        CHECK(allFinite(ref.audio));
        checkReference("harmony", ref.audio);
        checkSpeed("harmony", ref);
    }

    TEST_CASE("sub: a tone one and two octaves below the note is added, as loud as the playing") {
        auto through = [](double hz, std::map<std::string, float> p, float level = 0.3f) {
            const auto in = sine(hz, 2.0, level);
            auto r = render(*load("effects/sub.dsp", std::move(p)).processor, 2.0, &in);
            CHECK(allFinite(r.audio));
            return r.audio;
        };
        // Under a low A (110 Hz) there is now the A below (55 Hz), and the note itself is still there.
        auto one = through(110.0, {});
        CHECK(partialAt(one, 55.0) > 0.1);
        CHECK(partialAt(one, 110.0) == doctest::Approx(0.3).epsilon(0.1));
        CHECK(partialAt(one, 27.5) < 0.01);
        // Deep adds the one two octaves down.
        auto two = through(110.0, {{"deep", 1.f}});
        CHECK(partialAt(two, 27.5) > 0.1);
        // Both off and it is the sound as it came.
        auto none = through(110.0, {{"sub", 0.f}});
        CHECK(partialAt(none, 55.0) < 0.001);
        CHECK(rms(none, 0.5, 2.0) == doctest::Approx(0.3 / std::sqrt(2.0)).epsilon(0.01));
        // The added tone is as loud as the playing: a quarter of the level in, about a quarter out.
        auto quiet = through(110.0, {}, 0.075f);
        CHECK(partialAt(quiet, 55.0) == doctest::Approx(partialAt(one, 55.0) / 4).epsilon(0.1));
        // A note above the range is not followed.
        auto high = through(1760.0, {{"range", 200.f}});
        CHECK(partialAt(high, 880.0) < 0.003);
        // A lower tone setting leaves a purer hum: less of the square's third partial (165 Hz).
        auto round = through(110.0, {{"tone", 60.f}, {"dry", 0.f}}), edgy = through(110.0, {{"tone", 800.f}, {"dry", 0.f}});
        CHECK(partialAt(round, 165.0) < partialAt(edgy, 165.0) * 0.3);
        // Dry 0 leaves only the added tone.
        CHECK(partialAt(round, 110.0) < 0.01);
        // Nothing in, nothing out.
        AudioData quietIn;
        quietIn.sampleRate = kRate;
        quietIn.channels.assign(2, std::vector<float>(static_cast<size_t>(kRate), 0.0f));
        auto silent = render(*load("effects/sub.dsp").processor, 1.0, &quietIn);
        CHECK(peak(silent.audio) < 1e-6);

        const auto ph = phrase(3.0);
        auto ref = render(*load("effects/sub.dsp", {{"deep", 0.5f}}).processor, 3.0, &ph);
        CHECK(allFinite(ref.audio));
        checkReference("sub", ref.audio);
        checkSpeed("sub", ref);
    }

    TEST_CASE("vowel: each vowel lets through what a mouth would, and it moves with the clock, the playing and the size") {
        // How much of a steady tone comes through.
        auto through = [](double hz, std::map<std::string, float> p, float level = 0.1f, double from = 1.0, double to = 1.9) {
            const auto in = sine(hz, 2.0, level);
            auto r = render(*load("effects/vowel.dsp", std::move(p)).processor, 2.0, &in, {}, 120.0);
            CHECK(allFinite(r.audio));
            return rms(r.audio, from, to) / rms(in, from, to);
        };
        // "Ah" passes 700 and 1150 Hz; "ee" and "oo" do not.
        CHECK(through(700.0, {{"vowel", 0.f}}) > through(700.0, {{"vowel", 0.5f}}) * 3);
        CHECK(through(1150.0, {{"vowel", 0.f}}) > through(1150.0, {{"vowel", 0.5f}}) * 3);
        CHECK(through(1150.0, {{"vowel", 0.f}}) > through(1150.0, {{"vowel", 1.f}}) * 1.5);
        // "Ee" passes 280 and 2250 Hz, where "ah" passes little.
        CHECK(through(2250.0, {{"vowel", 0.5f}}) > through(2250.0, {{"vowel", 0.f}}) * 3);
        CHECK(through(280.0, {{"vowel", 0.5f}}) > through(280.0, {{"vowel", 0.f}}) * 2);
        // A vowel's own strongest place comes through about as loud as it went in.
        CHECK(through(700.0, {{"vowel", 0.f}}) > 0.7);
        CHECK(through(700.0, {{"vowel", 0.f}}) < 2.0);
        // A smaller mouth moves everything up: 860 Hz now passes where 700 did.
        CHECK(through(860.0, {{"vowel", 0.f}, {"size", 1.f}}) > through(860.0, {{"vowel", 0.f}}) * 1.5);
        // Sharper resonances let less through beside them.
        CHECK(through(900.0, {{"vowel", 0.f}, {"sharpness", 1.f}}) < through(900.0, {{"vowel", 0.f}, {"sharpness", 0.f}}) * 0.7);
        // Move: over a cycle of a quarter at 120 BPM the vowel goes to one side and back, so a tone at
        // "ah"'s place is loud at one point of each half second and quiet at another, in the same places every beat.
        std::map<std::string, float> moving{{"vowel", 0.25f}, {"move", 1.f}, {"division", 4.f}};
        const double towardsOh = through(700.0, moving, 0.1f, 1.10, 1.15), towardsAh = through(700.0, moving, 0.1f, 1.35, 1.40);
        CHECK(towardsAh > towardsOh * 3);
        CHECK(through(700.0, moving, 0.1f, 1.60, 1.65) == doctest::Approx(towardsOh).epsilon(0.1));
        // Follow: loud playing moves the vowel, here from "ee" back towards "ah"; quiet playing leaves it.
        CHECK(through(700.0, {{"vowel", 0.5f}, {"follow", -1.f}}, 0.5f) > through(700.0, {{"vowel", 0.5f}}, 0.5f) * 3);
        CHECK(through(700.0, {{"vowel", 0.5f}, {"follow", -1.f}}, 0.003f) < through(700.0, {{"vowel", 0.5f}}, 0.003f) * 1.5);
        // Mix 0 is the sound as it came.
        const auto ph = phrase(3.0);
        auto dry = render(*load("effects/vowel.dsp", {{"mix", 0.f}}).processor, 3.0, &ph);
        CHECK(rms(dry.audio, 0.5, 3.0) == doctest::Approx(rms(ph, 0.5, 3.0)).epsilon(0.001));

        auto ref = render(*load("effects/vowel.dsp", {{"vowel", 0.5f}, {"move", 1.f}, {"division", 4.f}}).processor, 3.0, &ph, {}, 100.0);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) <= 1.0);
        checkReference("vowel", ref.audio);
        checkSpeed("vowel", ref);
    }

    TEST_CASE("filter: each mode keeps its side of the cutoff, and the sweep follows the track's tempo") {
        const auto low = sine(100.0, 1.0, 0.25), high = sine(8000.0, 1.0, 0.25);
        auto level = [&](float mode, const AudioData& in) {
            auto r = render(*load("effects/filter.dsp", {{"mode", mode}, {"cutoff", 1000.f}, {"resonance", 0.f}}).processor, 1.0, &in);
            return rms(r.audio, 0.5, 1.0) / rms(in, 0.5, 1.0);
        };
        CHECK(level(0.f, low) > 0.9);
        CHECK(level(0.f, high) < 0.05);
        CHECK(level(2.f, low) < 0.05);
        CHECK(level(2.f, high) > 0.9);
        CHECK(level(1.f, low) < 0.3);
        CHECK(level(1.f, high) < 0.3);
        // Resonance lifts a tone at the cutoff.
        const auto at = sine(1000.0, 1.0, 0.05);
        auto flat = render(*load("effects/filter.dsp", {{"cutoff", 1000.f}, {"resonance", 0.f}}).processor, 1.0, &at);
        auto peaky = render(*load("effects/filter.dsp", {{"cutoff", 1000.f}, {"resonance", 0.6f}}).processor, 1.0, &at);
        CHECK(rms(peaky.audio, 0.5, 1.0) > rms(flat.audio, 0.5, 1.0) * 2.0);

        // A synced sweep of one quarter: at 120 BPM a tone above the cutoff
        // comes and goes twice a second, at 60 BPM once.
        const auto tone = sine(2400.0, 4.0, 0.25);
        for (double bpm : {120.0, 60.0}) {
            auto m = load("effects/filter.dsp", {{"cutoff", 1200.f}, {"sweep", 2.f}, {"division", 4.f}, {"resonance", 0.f}});
            auto r = render(*m.processor, 4.0, &tone, {}, bpm);
            int rises = 0;
            bool above = false;
            const double mid = 0.25 / std::sqrt(2.0) * 0.5;
            for (double t = 1.0; t < 3.99; t += 0.01) {
                const bool now = rms(r.audio, t, t + 0.01) > mid;
                if (now && !above) ++rises;
                above = now;
            }
            CHECK(rises == static_cast<int>(std::lround(3.0 * bpm / 60.0)));
        }

        const auto p = phrase(2.0);
        auto ref = render(*load("effects/filter.dsp", {{"sweep", 2.f}, {"resonance", 0.5f}}).processor, 2.0, &p);
        CHECK(allFinite(ref.audio));
        checkReference("filter", ref.audio);
        checkSpeed("filter", ref);
    }

    TEST_CASE("delay: echoes land one synced note later at the track's own tempo") {
        // An eighth note at 120 BPM is 0.25 s; at 90 BPM it is 1/3 s.
        for (double bpm : {120.0, 90.0}) {
            auto m = load("effects/delay.dsp", {{"ping pong", 0.f}, {"mix", 1.f}, {"feedback", 0.5f}, {"tone", 18000.f}});
            const auto in = impulse(1.5);
            auto r = render(*m.processor, 1.5, &in, {}, bpm);
            const auto& x = r.audio.channels[0];
            // Find the loudest sample after the dry impulse.
            size_t at = 1;
            for (size_t i = 1; i < x.size() / 2 + static_cast<size_t>(0.2 * kRate); ++i)
                if (std::abs(x[i]) > std::abs(x[at])) at = i;
            const double expected = 0.5 * 60.0 / bpm;
            INFO(bpm << " BPM: first echo at " << at / kRate << " s");
            CHECK(at / kRate == doctest::Approx(expected).epsilon(0.002));
            // The second echo is quieter by the feedback amount (tone filter
            // and interpolation take a little more).
            size_t at2 = at + 100;
            for (size_t i = at + 100; i < x.size(); ++i)
                if (std::abs(x[i]) > std::abs(x[at2])) at2 = i;
            CHECK(at2 / kRate == doctest::Approx(2 * expected).epsilon(0.002));
        }
    }

    TEST_CASE("delay: ping pong alternates the echoes between left and right") {
        auto m = load("effects/delay.dsp", {{"mix", 1.f}, {"tone", 18000.f}});
        const auto in = impulse(1.0);
        auto r = render(*m.processor, 1.0, &in, {}, 120.0);
        // First echo at 0.25 s on the left, second at 0.5 s on the right.
        CHECK(rms(r.audio, 0.24, 0.26, 0) > 10 * rms(r.audio, 0.24, 0.26, 1));
        CHECK(rms(r.audio, 0.49, 0.51, 1) > 10 * rms(r.audio, 0.49, 0.51, 0));
        const auto ph = phrase(3.0);
        auto ref = render(*load("effects/delay.dsp").processor, 3.0, &ph, {}, 100.0);
        CHECK(allFinite(ref.audio));
        checkReference("delay", ref.audio);
        checkSpeed("delay", ref);
    }

    TEST_CASE("taps: echoes fall on a pattern of steps of the clock, bounce between the sides and come round again") {
        const auto in = impulse(2.0);
        auto taps = [&](std::map<std::string, float> p, double bpm) {
            if (!p.count("mix")) p["mix"] = 1.f;
            if (!p.count("tone")) p["tone"] = 18000.f;
            auto a = render(*load("effects/taps.dsp", std::move(p)).processor, 2.0, &in, {}, bpm).audio;
            CHECK(allFinite(a));
            return a;
        };
        auto both = [](const AudioData& a, double at) { return rms(a, at - 0.01, at + 0.01, 0) + rms(a, at - 0.01, at + 0.01, 1); };
        // Tresillo in sixteenths at 120 BPM: echoes 3, 6 and 8 steps of 0.125 s after the sound.
        const auto a = taps({{"shape", 0.f}, {"feedback", 0.5f}}, 120.0);
        for (double on : {0.375, 0.75, 1.0}) CHECK(both(a, on) > 0.01);
        for (double off : {0.125, 0.25, 0.5, 0.625, 0.875, 1.125, 1.25}) CHECK(both(a, off) < 1e-5);
        // Left, right, left.
        CHECK(rms(a, 0.365, 0.385, 0) > 100 * rms(a, 0.365, 0.385, 1));
        CHECK(rms(a, 0.74, 0.76, 1) > 100 * rms(a, 0.74, 0.76, 0));
        CHECK(rms(a, 0.99, 1.01, 0) > 100 * rms(a, 0.99, 1.01, 1));
        // The figure comes round after eight steps at the feedback's level.
        CHECK(both(a, 1.375) == doctest::Approx(0.5 * both(a, 0.375)).epsilon(0.1));
        CHECK(both(taps({{"shape", 0.f}, {"feedback", 0.f}}, 120.0), 1.375) < 1e-5);
        // The steps are the clock's: at 90 BPM a sixteenth is 1/6 s.
        const auto slow = taps({{"shape", 0.f}, {"feedback", 0.f}}, 90.0);
        CHECK(both(slow, 0.5) > 0.01);
        CHECK(both(slow, 1.0) > 0.01);
        CHECK(both(slow, 0.375) < 1e-5);
        // And as long as the note chosen: in eighths the first echo is at 0.75 s.
        const auto eighths = taps({{"shape", 0.f}, {"feedback", 0.f}, {"step", 2.f}}, 120.0);
        CHECK(both(eighths, 0.75) > 0.01);
        CHECK(both(eighths, 0.375) < 1e-5);
        // Shape: dying away, the last echo is the quietest; building up, the first is.
        const auto dying = taps({{"shape", -1.f}, {"feedback", 0.f}}, 120.0);
        const auto building = taps({{"shape", 1.f}, {"feedback", 0.f}}, 120.0);
        CHECK(both(dying, 1.0) < 0.3 * both(dying, 0.375));
        CHECK(both(building, 0.375) < 0.6 * both(building, 1.0));
        // Without spread everything stays in the middle.
        const auto middle = taps({{"spread", 0.f}}, 120.0);
        CHECK(rms(middle, 0.365, 0.385, 0) == doctest::Approx(rms(middle, 0.365, 0.385, 1)));
        // Every pattern puts at least two echoes out.
        for (int p = 0; p < 8; ++p) {
            const auto one = taps({{"pattern", float(p)}, {"feedback", 0.f}, {"shape", 0.f}}, 120.0);
            int heard = 0;
            for (int k = 1; k <= 8; ++k) heard += both(one, k * 0.125) > 0.01;
            INFO("pattern " << p);
            CHECK(heard >= 2);
            if (p == 7) CHECK(heard == 8);
        }
        const auto ph = phrase(3.0);
        auto ref = render(*load("effects/taps.dsp").processor, 3.0, &ph, {}, 100.0);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 1.5);
        checkReference("taps", ref.audio);
        checkSpeed("taps", ref);
    }

    TEST_CASE("widen: a sound in the middle spreads to the sides, the two sides together stay what came in, and the bass stays put") {
        auto wide = [&](const AudioData& in, std::map<std::string, float> p) {
            auto a = render(*load("effects/widen.dsp", std::move(p)).processor, in.numFrames() / kRate, &in).audio;
            CHECK(allFinite(a));
            return a;
        };
        // How far apart the sides are, and how far their sum is from the sum that came in.
        auto apart = [](const AudioData& a) {
            double d = 0.0;
            for (size_t i = a.numFrames() / 2; i < a.numFrames(); ++i) d = std::max(d, std::abs(double(a.channels[0][i]) - a.channels[1][i]));
            return d;
        };
        auto monoOff = [](const AudioData& a, const AudioData& in) {
            double d = 0.0;
            for (size_t i = 0; i < a.numFrames(); ++i)
                d = std::max(d, std::abs((double(a.channels[0][i]) + a.channels[1][i]) - (double(in.channels[0][i]) + in.channels[1][i])));
            return d;
        };
        AudioData ph = phrase(2.0);
        ph.channels[1] = ph.channels[0];
        const auto out = wide(ph, {});
        CHECK(apart(ph) < 1e-6);
        CHECK(apart(out) > 0.05);
        CHECK(monoOff(out, ph) < 1e-5);
        CHECK(apart(wide(ph, {{"amount", 1.f}})) > apart(out) * 1.5);
        // At 0 nothing happens.
        const auto none = wide(ph, {{"amount", 0.f}});
        CHECK(apart(none) < 1e-6);
        CHECK(monoOff(none, ph) < 1e-6);
        // The copy is `size` late: a click comes out in the middle at once, and on the sides so much later.
        const auto click = impulse(0.5);
        auto firstSide = [&](float ms) {
            const auto a = wide(click, {{"amount", 1.f}, {"size", ms}, {"bass", 20.f}});
            for (size_t i = 0; i < a.numFrames(); ++i)
                if (std::abs(a.channels[0][i] - a.channels[1][i]) > 0.2f) return 1000.0 * double(i) / kRate;
            return -1.0;
        };
        CHECK(firstSide(5.f) == doctest::Approx(5.0).epsilon(0.02));
        CHECK(firstSide(25.f) == doctest::Approx(25.0).epsilon(0.02));
        // Under `bass` the sound stays in the middle; over it it spreads.
        const auto low = sine(50.0, 1.0, 0.5), high = sine(1000.0, 1.0, 0.5);
        CHECK(apart(wide(low, {{"amount", 1.f}, {"bass", 400.f}})) < 0.02);
        CHECK(apart(wide(low, {{"amount", 1.f}, {"bass", 20.f}})) > 0.5);
        CHECK(apart(wide(high, {{"amount", 1.f}, {"bass", 400.f}})) > 0.5);
        // A sound that was already wide keeps its own sides.
        AudioData lean = sine(1000.0, 1.0, 0.5);
        for (auto& v : lean.channels[1]) v = 0.0f;
        const auto kept = wide(lean, {{"amount", 0.f}});
        CHECK(rms(kept, 0.5, 1.0, 1) < 1e-6);
        CHECK(monoOff(wide(lean, {{"amount", 1.f}}), lean) < 1e-5);

        auto ref = render(*load("effects/widen.dsp").processor, 2.0, &ph);
        CHECK(peak(ref.audio) < 0.98);
        checkReference("widen", ref.audio);
        checkSpeed("widen", ref);
    }

    TEST_CASE("dehum: the mains pitch and its multiples go, and what is between them stays") {
        // How many dB one pitch changes on its way through.
        auto change = [](double hz, std::map<std::string, float> p) {
            const auto in = sine(hz, 4.0, 0.25);
            auto out = render(*load("effects/dehum.dsp", std::move(p)).processor, 4.0, &in).audio;
            CHECK(allFinite(out));
            return 20.0 * std::log10(std::max(rms(out, 3.0, 4.0), 1e-9) / rms(in, 3.0, 4.0));
        };
        // 50 Hz and its first four multiples are gone; the music between them is as it was.
        for (double hz : {50.0, 100.0, 150.0, 200.0}) CHECK(change(hz, {}) < -40.0);
        for (double hz : {41.2, 82.4, 110.0, 130.8, 220.0, 440.0, 2000.0}) CHECK(std::abs(change(hz, {})) < 0.5);
        // The fifth multiple is left alone until `notches` reaches it.
        CHECK(std::abs(change(250.0, {})) < 0.1);
        CHECK(change(250.0, {{"notches", 8.f}}) < -40.0);
        CHECK(change(400.0, {{"notches", 8.f}}) < -40.0);
        CHECK(std::abs(change(100.0, {{"notches", 1.f}})) < 0.1);
        // 60 Hz mains.
        CHECK(change(60.0, {{"mains", 1.f}}) < -40.0);
        CHECK(change(120.0, {{"mains", 1.f}}) < -40.0);
        CHECK(std::abs(change(50.0, {{"mains", 1.f}})) < 0.5);
        // Narrow takes less of what is near the hum; wide takes more.
        CHECK(change(52.0, {{"narrow", 1.f}}) > change(52.0, {{"narrow", 0.f}}) + 3.0);
        CHECK(std::abs(change(55.0, {{"narrow", 1.f}})) < 0.2);
        // Tune moves the notches for a recording off speed.
        CHECK(change(50.8, {{"tune", 0.8f}, {"narrow", 1.f}}) < -40.0);
        CHECK(change(101.6, {{"tune", 0.8f}, {"narrow", 1.f}}) < -40.0);

        // A phrase with hum under it comes out close to the phrase alone.
        AudioData ph = phrase(3.0);
        AudioData dirty = ph;
        for (size_t ch = 0; ch < 2; ++ch)
            for (size_t i = 0; i < dirty.numFrames(); ++i)
                dirty.channels[ch][i] += 0.05f * float(std::sin(2 * std::numbers::pi * 50.0 * double(i) / kRate) + 0.5 * std::sin(2 * std::numbers::pi * 150.0 * double(i) / kRate));
        auto ref = render(*load("effects/dehum.dsp").processor, 3.0, &dirty);
        auto alone = render(*load("effects/dehum.dsp").processor, 3.0, &ph).audio;
        double left = 0.0, was = 0.0;
        for (size_t i = static_cast<size_t>(2.0 * kRate); i < ref.audio.numFrames(); ++i) {
            left += double(ref.audio.channels[0][i] - alone.channels[0][i]) * (ref.audio.channels[0][i] - alone.channels[0][i]);
            was += double(dirty.channels[0][i] - ph.channels[0][i]) * (dirty.channels[0][i] - ph.channels[0][i]);
        }
        CHECK(left < was * 1e-4);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("dehum", ref.audio);
        checkSpeed("dehum", ref);
    }

    TEST_CASE("tilt: the top goes up and the bottom down by so many dB around a pivot that stays, or the other way") {
        // How many dB louder one pitch comes out than it went in.
        auto change = [](double hz, std::map<std::string, float> p) {
            const auto in = sine(hz, 1.0, 0.25);
            auto out = render(*load("effects/tilt.dsp", std::move(p)).processor, 1.0, &in).audio;
            CHECK(allFinite(out));
            return 20.0 * std::log10(rms(out, 0.5, 1.0) / rms(in, 0.5, 1.0));
        };
        // 6 dB: well under the pivot it is 6 down, well over it 6 up, and at the pivot nothing.
        CHECK(change(40.0, {{"tilt", 6.f}}) == doctest::Approx(-6.0).epsilon(0.05));
        CHECK(change(12000.0, {{"tilt", 6.f}}) == doctest::Approx(6.0).epsilon(0.05));
        CHECK(std::abs(change(700.0, {{"tilt", 6.f}})) < 0.1);
        // It goes up all the way along: every octave is louder than the one below.
        double before = -100.0;
        for (double hz = 50.0; hz < 13000.0; hz *= 2.0) {
            const double now = change(hz, {{"tilt", 6.f}});
            CHECK(now > before);
            before = now;
        }
        // Turned down it is the other way round, and as far.
        CHECK(change(40.0, {{"tilt", -9.f}}) == doctest::Approx(9.0).epsilon(0.05));
        CHECK(change(12000.0, {{"tilt", -9.f}}) == doctest::Approx(-9.0).epsilon(0.05));
        CHECK(std::abs(change(700.0, {{"tilt", -9.f}})) < 0.1);
        // The pivot moves.
        CHECK(std::abs(change(2000.0, {{"tilt", 8.f}, {"pivot", 2000.f}})) < 0.3);
        CHECK(change(700.0, {{"tilt", 8.f}, {"pivot", 2000.f}}) < -3.0);
        CHECK(change(700.0, {{"tilt", 8.f}, {"pivot", 250.f}}) > 3.0);
        // At 0 the sound is what came in.
        const auto ph = phrase(2.0);
        const auto flat = render(*load("effects/tilt.dsp").processor, 2.0, &ph).audio;
        double off = 0.0;
        for (size_t i = 0; i < flat.numFrames(); ++i) off = std::max(off, std::abs(double(flat.channels[0][i]) - ph.channels[0][i]));
        CHECK(off < 1e-5);

        auto ref = render(*load("effects/tilt.dsp", {{"tilt", 4.f}}).processor, 2.0, &ph);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("tilt", ref.audio);
        checkSpeed("tilt", ref);
    }

    TEST_CASE("duck delay: echoes land on the clock, stay down while there is playing and come up after it") {
        // A dotted eighth at 120 BPM is 0.375 s. A click is too short to count as playing.
        const auto click = impulse(2.0);
        auto echo = [&](std::map<std::string, float> p, const AudioData& in) {
            auto a = render(*load("effects/duckdelay.dsp", std::move(p)).processor, in.numFrames() / kRate, &in, {}, 120.0).audio;
            CHECK(allFinite(a));
            // The sound itself always passes as it is: take it away and the echoes are left.
            for (size_t ch = 0; ch < 2; ++ch)
                for (size_t i = 0; i < a.numFrames(); ++i) a.channels[ch][i] -= in.channels[ch][i];
            return a;
        };
        const auto plain = echo({{"spread", 0.f}, {"level", 1.f}, {"tone", 16000.f}}, click);
        CHECK(rms(plain, 0.0, 0.37) < 1e-6);
        CHECK(rms(plain, 0.37, 0.385) > 0.02);
        CHECK(rms(plain, 0.385, 0.74) < 1e-4);
        CHECK(rms(plain, 0.745, 0.76) > 1e-3);
        // Each repeat is feedback times the one before.
        CHECK(rms(plain, 0.745, 0.76) == doctest::Approx(rms(plain, 0.37, 0.385) * 0.5).epsilon(0.2));
        // With spread the repeats cross from side to side.
        const auto wide = echo({{"spread", 1.f}, {"level", 1.f}}, click);
        CHECK(rms(wide, 0.37, 0.39, 0) > 1e-3);
        CHECK(rms(wide, 0.37, 0.39, 1) < 1e-6);
        CHECK(rms(wide, 0.745, 0.765, 1) > 1e-3);
        CHECK(rms(wide, 0.745, 0.765, 0) < 1e-6);
        // Free time.
        const auto slap = echo({{"sync", 0.f}, {"time", 100.f}, {"spread", 0.f}}, click);
        CHECK(rms(slap, 0.0, 0.095) < 1e-6);
        CHECK(rms(slap, 0.099, 0.11) > 1e-3);

        // A note for a second and a half, then nothing: while it sounds the echoes are down by `duck`,
        // and afterwards they come up to what a plain echo gives.
        AudioData note = sine(330.0, 4.0, 0.5);
        for (auto& ch : note.channels) std::fill(ch.begin() + long(1.5 * kRate), ch.end(), 0.0f);
        const auto open = echo({{"duck", 0.f}}, note);
        const auto ducked = echo({{"duck", 1.f}, {"recover", 100.f}}, note);
        const auto half = echo({{"duck", 0.5f}, {"recover", 100.f}}, note);
        CHECK(rms(open, 0.8, 1.4) > 0.05);
        CHECK(rms(ducked, 0.8, 1.4) < rms(open, 0.8, 1.4) * 0.01);
        CHECK(rms(half, 0.8, 1.4) == doctest::Approx(rms(open, 0.8, 1.4) * 0.5).epsilon(0.03));
        CHECK(rms(open, 2.2, 3.0) > 0.01);
        CHECK(rms(ducked, 2.2, 3.0) == doctest::Approx(rms(open, 2.2, 3.0)).epsilon(0.03));
        // A longer recover brings them up later.
        const auto slow = echo({{"duck", 1.f}, {"recover", 1500.f}}, note);
        CHECK(rms(slow, 1.6, 1.9) < rms(ducked, 1.6, 1.9) * 0.3);

        const auto ph = phrase(3.0);
        auto ref = render(*load("effects/duckdelay.dsp").processor, 3.0, &ph, {}, 120.0);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 0.98);
        checkReference("duckdelay", ref.audio);
        checkSpeed("duckdelay", ref);
    }

    TEST_CASE("dub echo: repeats land on the clock, get thinner each time, build past feedback 1 without going over, and drift with wobble") {
        // A dotted eighth at 120 BPM is 0.375 s.
        const auto in = impulse(6.0);
        auto echoes = [&](std::map<std::string, float> p, double seconds = 6.0) {
            p["mix"] = 1.f;
            if (!p.count("wobble")) p["wobble"] = 0.f;
            if (!p.count("width")) p["width"] = 0.f;
            return render(*load("effects/dub.dsp", std::move(p)).processor, seconds, &in, {}, 120.0).audio;
        };
        const auto plain = echoes({{"feedback", 0.8f}, {"drive", 0.f}});
        CHECK(allFinite(plain));
        CHECK(rms(plain, 0.01, 0.36) < 1e-6);
        CHECK(rms(plain, 0.37, 0.40) > 1e-3);
        CHECK(rms(plain, 0.42, 0.74) < rms(plain, 0.37, 0.40) * 0.2);
        CHECK(rms(plain, 0.745, 0.78) > 1e-4);
        // Each repeat has lost more of its top: less change from sample to sample.
        auto bright = [](const AudioData& x, double from, double to) {
            double hi = 0.0, all = 0.0;
            for (size_t i = static_cast<size_t>(from * kRate) + 1; i < static_cast<size_t>(to * kRate); ++i) {
                const double v = x.channels[0][i], d = v - x.channels[0][i - 1];
                hi += d * d;
                all += v * v;
            }
            return hi / std::max(all, 1e-18);
        };
        CHECK(bright(plain, 1.12, 1.2) < bright(plain, 0.37, 0.45) * 0.5);
        // Under 1 the repeats die away; past 1 they build and stay under the ceiling.
        CHECK(rms(plain, 5.0, 6.0) < rms(plain, 0.37, 0.75) * 0.2);
        const auto ph = phrase(8.0);
        auto howl = render(*load("effects/dub.dsp", {{"feedback", 1.1f}, {"mix", 1.f}, {"division", 4.f}}).processor, 8.0, &ph, {}, 120.0).audio;
        CHECK(allFinite(howl));
        CHECK(peak(howl) <= 1.0);
        CHECK(rms(howl, 7.0, 8.0) > 0.05);
        // The right side's echo comes later with width.
        const auto wide = echoes({{"feedback", 0.f}, {"width", 1.f}, {"high cut", 12000.f}, {"low cut", 20.f}}, 1.0);
        auto loudest = [](const AudioData& x, int ch) {
            size_t at = 0;
            for (size_t i = 0; i < x.numFrames(); ++i)
                if (std::abs(x.channels[ch][i]) > std::abs(x.channels[ch][at])) at = i;
            return at / kRate;
        };
        CHECK(loudest(wide, 0) == doctest::Approx(0.375).epsilon(0.005));
        CHECK(loudest(wide, 1) == doctest::Approx(0.375 * 1.04).epsilon(0.005));
        // Wobble moves the pitch of a steady tone's echo, so less of it sits exactly on the tone.
        const auto tone = sine(1000.0, 4.0, 0.3);
        auto on = [&](float wobble) {
            auto r = render(*load("effects/dub.dsp", {{"mix", 1.f}, {"feedback", 0.f}, {"wobble", wobble}, {"sync", 0.f}, {"time", 1000.f}, {"drive", 0.f}}).processor, 4.0, &tone).audio;
            // How far the echo's phase strays from where a steady echo would put it.
            const auto& x = r.channels[0];
            double c = 0.0, s = 0.0, worst = 0.0;
            const size_t win = static_cast<size_t>(0.05 * kRate);
            std::vector<double> phases;
            for (size_t from = static_cast<size_t>(1.5 * kRate); from + win < x.size(); from += win) {
                c = s = 0.0;
                for (size_t i = from; i < from + win; ++i) {
                    c += x[i] * std::cos(2.0 * M_PI * 1000.0 * i / kRate);
                    s += x[i] * std::sin(2.0 * M_PI * 1000.0 * i / kRate);
                }
                phases.push_back(std::atan2(s, c));
            }
            for (double p : phases) {
                double d = std::abs(p - phases.front());
                if (d > M_PI) d = 2.0 * M_PI - d;
                worst = std::max(worst, d);
            }
            return worst;
        };
        CHECK(on(0.f) < 0.05);
        CHECK(on(1.f) > 0.5);
        // Mix 0 is the sound as it came.
        const auto ph3 = phrase(3.0);
        auto dry = render(*load("effects/dub.dsp", {{"mix", 0.f}}).processor, 3.0, &ph3);
        CHECK(rms(dry.audio, 0.5, 3.0) == doctest::Approx(rms(ph3, 0.5, 3.0)).epsilon(0.001));

        auto ref = render(*load("effects/dub.dsp").processor, 3.0, &ph3, {}, 100.0);
        CHECK(allFinite(ref.audio));
        checkReference("dub", ref.audio);
        checkSpeed("dub", ref);
    }

    TEST_CASE("grains: a clean echo with nothing turned up; scatter, pitch, reverse, spread and feedback each change it") {
        const auto click = impulse(3.0);
        auto wet = [&](std::map<std::string, float> p, const AudioData& in) {
            p["mix"] = 1.f;
            if (!p.count("spread")) p["spread"] = 0.f;
            return render(*load("effects/grains.dsp", std::move(p)).processor, in.numFrames() / kRate, &in).audio;
        };
        // The part of the energy between two times.
        auto share = [](const AudioData& a, double from, double to) {
            double in = 0.0, all = 0.0;
            for (size_t i = 0; i < a.numFrames(); ++i) {
                const double v = static_cast<double>(a.channels[0][i]) * a.channels[0][i];
                all += v;
                if (i >= static_cast<size_t>(from * kRate) && i < static_cast<size_t>(to * kRate)) in += v;
            }
            return in / std::max(all, 1e-18);
        };
        // Nothing turned up: the click comes back once, 250 ms later, as loud as it went in, the same on both sides.
        const auto echo = wet({}, click);
        CHECK(allFinite(echo));
        CHECK(share(echo, 0.249, 0.252) > 0.999);
        CHECK(peak(echo) == doctest::Approx(peak(click)).epsilon(0.02));
        CHECK(rms(echo, 0.0, 3.0, 0) == doctest::Approx(rms(echo, 0.0, 3.0, 1)).epsilon(0.001));
        // A steady tone comes through whole: the fades add up, with no flutter at the grain rate.
        const auto tone = sine(440.0, 3.0, 0.5f);
        const auto through = wet({}, tone);
        CHECK(rms(through, 1.0, 1.02) == doctest::Approx(rms(tone, 1.0, 1.02)).epsilon(0.02));
        CHECK(rms(through, 1.07, 1.09) == doctest::Approx(rms(tone, 1.0, 1.02)).epsilon(0.02));
        CHECK(pitchOf(through, 1.0, 2.0) == doctest::Approx(440.0).epsilon(0.01));
        // Scatter takes grains from other moments: the click comes back several times, later.
        const auto cloud = wet({{"scatter", 1.f}}, click);
        CHECK(share(cloud, 0.249, 0.252) < 0.6);
        CHECK(share(cloud, 0.26, 1.3) > 0.4);
        CHECK(rms(cloud, 0.0, 0.24) < 1e-6);
        // Pitch: an octave up doubles the tone, an octave down halves it. (Grains of
        // this size hold a whole number of cycles and start a whole number apart, so they add up instead of cancelling.)
        CHECK(pitchOf(wet({{"pitch", 12.f}, {"size", 109.0909f}}, tone), 1.0, 2.0) == doctest::Approx(880.0).epsilon(0.02));
        const auto down = wet({{"pitch", -12.f}, {"size", 109.0909f}}, tone);
        CHECK(partialAt(down, 220.0) > 0.1);
        CHECK(partialAt(down, 440.0) < partialAt(down, 220.0) * 0.1);
        // Backwards: a click no longer comes back at one moment only, and a tone keeps its pitch.
        const auto backwards = wet({{"reverse", 1.f}}, click);
        CHECK(share(backwards, 0.249, 0.252) < 0.5);
        const auto toneBack = wet({{"reverse", 1.f}, {"size", 109.0909f}}, tone);
        CHECK(partialAt(toneBack, 440.0) > 0.1);
        CHECK(partialAt(toneBack, 880.0) < partialAt(toneBack, 440.0) * 0.1);
        // Spread lands grains on different sides.
        const auto wide = wet({{"spread", 1.f}}, tone);
        double diff = 0.0;
        for (size_t i = static_cast<size_t>(kRate); i < static_cast<size_t>(2 * kRate); ++i) diff = std::max(diff, double(std::abs(wide.channels[0][i] - wide.channels[1][i])));
        CHECK(diff > 0.05);
        // Feedback brings the click back again and again, quieter each time, and never runs away.
        const auto again = wet({{"feedback", 0.7f}}, click);
        CHECK(share(again, 0.49, 0.51) > 0.1);
        CHECK(rms(again, 0.74, 0.76) > 1e-4);
        CHECK(rms(again, 0.74, 0.76) < rms(again, 0.49, 0.51));
        const auto ph = phrase(3.0);
        const auto wild = wet({{"feedback", 0.95f}, {"pitch", 12.f}, {"scatter", 0.5f}, {"spread", 1.f}}, ph);
        CHECK(allFinite(wild));
        CHECK(peak(wild) < 2.0);
        // Mix 0 is the sound as it came.
        auto dry = render(*load("effects/grains.dsp", {{"mix", 0.f}}).processor, 3.0, &ph);
        CHECK(rms(dry.audio, 0.5, 3.0) == doctest::Approx(rms(ph, 0.5, 3.0)).epsilon(0.001));

        auto ref = render(*load("effects/grains.dsp", {{"scatter", 0.3f}, {"feedback", 0.4f}}).processor, 3.0, &ph);
        CHECK(allFinite(ref.audio));
        checkReference("grains", ref.audio);
        checkSpeed("grains", ref);
    }

    TEST_CASE("plate: a tail that starts after the predelay, rings for its length, darkens with damping and differs between the sides") {
        const auto in = impulse(4.0);
        auto tail = [&](std::map<std::string, float> p) {
            p["mix"] = 1.f;
            return render(*load("effects/plate.dsp", std::move(p)).processor, 4.0, &in).audio;
        };
        // How much of the sound sits high up, from how fast it changes sample to sample.
        auto bright = [](const AudioData& x, double from, double to) {
            double hi = 0.0, all = 0.0;
            for (size_t i = static_cast<size_t>(from * kRate) + 1; i < static_cast<size_t>(to * kRate); ++i) {
                const double v = x.channels[0][i], d = v - x.channels[0][i - 1];
                hi += d * d;
                all += v * v;
            }
            return hi / std::max(all, 1e-18);
        };
        const auto mid = tail({{"predelay", 0.f}});
        CHECK(allFinite(mid));
        CHECK(rms(mid, 0.05, 0.3) > 1e-4);
        CHECK(peak(mid) < 1.0);
        // A longer plate has lost less after a second; even the longest dies away.
        auto dropDb = [](const AudioData& a) { return 20 * std::log10(rms(a, 0.1, 0.3) / std::max(rms(a, 1.1, 1.3), 1e-12)); };
        const auto shortTail = tail({{"predelay", 0.f}, {"length", 0.f}}), longTail = tail({{"predelay", 0.f}, {"length", 1.f}});
        MESSAGE("dropped in one second: short " << dropDb(shortTail) << " dB, middle " << dropDb(mid) << " dB, long " << dropDb(longTail) << " dB");
        CHECK(dropDb(shortTail) > dropDb(mid) + 10.0);
        CHECK(dropDb(mid) > dropDb(longTail) + 5.0);
        CHECK(dropDb(longTail) > 1.0);
        // Nothing comes out before the predelay.
        const auto late = tail({{"predelay", 100.f}});
        CHECK(rms(late, 0.0, 0.095) < 1e-6);
        CHECK(rms(late, 0.11, 0.3) > 1e-4);
        // Damping takes the top off the tail, and the low cut takes the bottom.
        const auto open = tail({{"predelay", 0.f}, {"damping", 0.f}}), dark = tail({{"predelay", 0.f}, {"damping", 1.f}});
        CHECK(bright(dark, 0.5, 1.0) < bright(open, 0.5, 1.0) * 0.5);
        const auto full = tail({{"predelay", 0.f}, {"low cut", 20.f}}), thin = tail({{"predelay", 0.f}, {"low cut", 800.f}});
        // The share of the tail that is left after averaging over 4 ms: its bottom.
        auto bottom = [](const AudioData& x, double from, double to) {
            const size_t span = 192;
            double low = 0.0, all = 0.0, sum = 0.0;
            const auto& ch = x.channels[0];
            for (size_t i = static_cast<size_t>(from * kRate); i < static_cast<size_t>(to * kRate); ++i) {
                sum += ch[i] - (i >= span ? ch[i - span] : 0.0f);
                low += (sum / span) * (sum / span);
                all += static_cast<double>(ch[i]) * ch[i];
            }
            return low / std::max(all, 1e-18);
        };
        CHECK(bottom(thin, 0.1, 0.6) < bottom(full, 0.1, 0.6) * 0.5);
        // The two sides are not the same.
        double diff = 0.0;
        for (size_t i = 0; i < mid.numFrames(); ++i) diff = std::max(diff, double(std::abs(mid.channels[0][i] - mid.channels[1][i])));
        CHECK(diff > 1e-3);
        // Mix 0 is the sound as it came.
        const auto ph = phrase(3.0);
        auto dry = render(*load("effects/plate.dsp", {{"mix", 0.f}}).processor, 3.0, &ph);
        CHECK(rms(dry.audio, 0.5, 3.0) == doctest::Approx(rms(ph, 0.5, 3.0)).epsilon(0.001));

        auto ref = render(*load("effects/plate.dsp").processor, 3.0, &ph);
        CHECK(allFinite(ref.audio));
        checkReference("plate", ref.audio);
        checkSpeed("plate", ref);
    }

    TEST_CASE("shimmer: the tail comes back at the interval, more with more shimmer, never runs away and dies when the sound stops") {
        const auto tone = sine(220.0, 6.0, 0.25);
        auto wet = [&](std::map<std::string, float> p) {
            p["mix"] = 1.f;
            return render(*load("effects/shimmer.dsp", std::move(p)).processor, 6.0, &tone).audio;
        };
        const auto none = wet({{"shimmer", 0.f}});
        const auto some = wet({{"shimmer", 0.5f}});
        const auto full = wet({{"shimmer", 1.f}});
        CHECK(allFinite(full));
        // An octave above the tone, and the octave above that, appear with shimmer.
        CHECK(partialAt(some, 440.0, 0) > partialAt(none, 440.0, 0) * 10 + 1e-4);
        CHECK(partialAt(full, 440.0, 0) > partialAt(some, 440.0, 0) * 1.3);
        CHECK(partialAt(full, 880.0, 0) > partialAt(none, 880.0, 0) * 10 + 1e-5);
        // A fifth up puts the sound seven semitones higher; an octave down, half as high.
        const auto fifth = wet({{"shimmer", 1.f}, {"interval", 1.f}});
        CHECK(partialAt(fifth, 220.0 * std::pow(2.0, 7.0 / 12.0), 0) > partialAt(none, 220.0 * std::pow(2.0, 7.0 / 12.0), 0) * 10 + 1e-4);
        const auto down = wet({{"shimmer", 1.f}, {"interval", 2.f}, {"low cut", 20.f}});
        CHECK(partialAt(down, 110.0, 0) > partialAt(none, 110.0, 0) * 10 + 1e-4);
        // Everything turned up: it stays in bounds for as long as sound goes in.
        const auto ph = phrase(8.0);
        auto most = render(*load("effects/shimmer.dsp", {{"shimmer", 1.f}, {"length", 1.f}, {"damping", 0.f}, {"glow", 12000.f}, {"mix", 1.f}}).processor, 8.0, &ph).audio;
        CHECK(allFinite(most));
        CHECK(peak(most) < 4.0);
        // And it dies away once the sound has stopped.
        const auto hit = impulse(12.0);
        auto after = render(*load("effects/shimmer.dsp", {{"shimmer", 1.f}, {"mix", 1.f}}).processor, 12.0, &hit).audio;
        CHECK(rms(after, 0.1, 1.0) > 1e-4);
        CHECK(rms(after, 11.0, 12.0) < rms(after, 0.1, 1.0) * 0.05);
        // Mix 0 is the sound as it came.
        const auto ph3 = phrase(3.0);
        auto dry = render(*load("effects/shimmer.dsp", {{"mix", 0.f}}).processor, 3.0, &ph3);
        CHECK(rms(dry.audio, 0.5, 3.0) == doctest::Approx(rms(ph3, 0.5, 3.0)).epsilon(0.001));

        auto ref = render(*load("effects/shimmer.dsp").processor, 3.0, &ph3);
        CHECK(allFinite(ref.audio));
        checkReference("shimmer", ref.audio);
        checkSpeed("shimmer", ref);
    }

    TEST_CASE("spring: a tail that rings for its decay, chirps more with drip, has no top and differs between the sides") {
        const auto in = impulse(4.0);
        auto tail = [&](std::map<std::string, float> p) {
            p["mix"] = 1.f;
            return render(*load("effects/spring.dsp", std::move(p)).processor, 4.0, &in).audio;
        };
        const auto mid = tail({});
        CHECK(allFinite(mid));
        CHECK(rms(mid, 0.02, 0.3) > 1e-4);
        CHECK(peak(mid) < 1.0);
        // A longer decay has lost less after a second; even the longest dies away.
        auto dropDb = [](const AudioData& a) { return 20 * std::log10(rms(a, 0.1, 0.4) / std::max(rms(a, 1.1, 1.4), 1e-12)); };
        const auto shortTail = tail({{"decay", 0.5f}}), longTail = tail({{"decay", 8.f}});
        MESSAGE("dropped in one second: short " << dropDb(shortTail) << " dB, middle " << dropDb(mid) << " dB, long " << dropDb(longTail) << " dB");
        CHECK(dropDb(shortTail) > dropDb(mid) + 20.0);
        CHECK(dropDb(mid) > dropDb(longTail) + 8.0);
        CHECK(dropDb(longTail) > 2.0);
        CHECK(dropDb(mid) == doctest::Approx(24.0).epsilon(0.35));  // 60 dB in 2.5 s
        // Drip smears the first splash: most of its energy takes longer to arrive.
        // (The biggest spring, so the second time round is not in the window.)
        // Measured on the change from sample to sample, which is where the top of the spring's range is.
        auto width = [](const AudioData& a) {
            const size_t n = static_cast<size_t>(0.1 * kRate);
            auto d = [&](size_t i) { return double(a.channels[0][i]) - a.channels[0][i - 1]; };
            double all = 0.0;
            for (size_t i = 1; i < n; ++i) all += d(i) * d(i);
            double sum = 0.0, from = -1.0;
            for (size_t i = 1; i < n && all > 0.0; ++i) {
                sum += d(i) * d(i);
                if (from < 0.0 && sum >= 0.1 * all) from = double(i) / kRate;
                if (sum >= 0.9 * all) return double(i) / kRate - from;
            }
            return 0.0;
        };
        const double tight = width(tail({{"drip", 0.f}, {"size", 1.f}, {"tone", 8000.f}})), smeared = width(tail({{"drip", 1.f}, {"size", 1.f}, {"tone", 8000.f}}));
        MESSAGE("the first splash lasts " << tight * 1000 << " ms without drip, " << smeared * 1000 << " ms with all of it");
        CHECK(smeared > tight * 2.0);
        // A bigger spring puts its splashes further apart: the first arrives later.
        auto first = [](const AudioData& a) {
            const float top = peak(a) * 0.25f;
            for (size_t i = 0; i < a.numFrames(); ++i)
                if (std::abs(a.channels[0][i]) > top) return double(i) / kRate;
            return 99.0;
        };
        CHECK(first(tail({{"size", 1.f}, {"drip", 0.f}})) > first(tail({{"size", 0.f}, {"drip", 0.f}})) + 0.015);
        // Tone takes the top off.
        auto bright = [](const AudioData& x, double from, double to) {
            double hi = 0.0, all = 0.0;
            for (size_t i = static_cast<size_t>(from * kRate) + 1; i < static_cast<size_t>(to * kRate); ++i) {
                const double v = x.channels[0][i], d = v - x.channels[0][i - 1];
                hi += d * d;
                all += v * v;
            }
            return hi / std::max(all, 1e-18);
        };
        CHECK(bright(tail({{"tone", 1000.f}}), 0.05, 0.6) < bright(tail({{"tone", 8000.f}}), 0.05, 0.6) * 0.3);
        // The two sides are not the same.
        double diff = 0.0;
        for (size_t i = 0; i < mid.numFrames(); ++i) diff = std::max(diff, double(std::abs(mid.channels[0][i] - mid.channels[1][i])));
        CHECK(diff > 1e-3);
        // Mix 0 is the sound as it came.
        const auto ph = phrase(3.0);
        auto dry = render(*load("effects/spring.dsp", {{"mix", 0.f}}).processor, 3.0, &ph);
        CHECK(rms(dry.audio, 0.5, 3.0) == doctest::Approx(rms(ph, 0.5, 3.0)).epsilon(0.001));

        auto ref = render(*load("effects/spring.dsp").processor, 3.0, &ph);
        CHECK(allFinite(ref.audio));
        checkReference("spring", ref.audio);
        checkSpeed("spring", ref);
    }

    TEST_CASE("gated room: a hit opens the room, which roars for the hold and is then shut") {
        // A tenth of a second of noise, then nothing.
        auto hit = [](double level) {
            auto a = hiss(2.0, level);
            for (auto& ch : a.channels)
                for (size_t i = static_cast<size_t>(0.1 * kRate); i < ch.size(); ++i) ch[i] = 0.0f;
            return a;
        };
        auto roomOf = [](std::map<std::string, float> p, const AudioData& in) {
            if (!p.count("mix")) p["mix"] = 1.f;
            auto a = render(*load("effects/gatedroom.dsp", std::move(p)).processor, 2.0, &in).audio;
            CHECK(allFinite(a));
            return a;
        };
        const auto loud = hit(0.5);
        // Held for 300 ms after the hit ends: the room is still roaring a quarter second on, and is gone
        // soon after the hold is over.
        const auto r = roomOf({{"hold", 300.f}, {"fade", 10.f}}, loud);
        CHECK(rms(r, 0.15, 0.35) > 0.02);
        CHECK(rms(r, 0.30, 0.38) > 0.3 * rms(r, 0.12, 0.20));
        CHECK(rms(r, 0.45, 2.0) < 0.002 * rms(r, 0.15, 0.35));
        // A shorter hold shuts it sooner, and a longer fade lets it down slowly.
        const auto brief = roomOf({{"hold", 50.f}, {"fade", 10.f}}, loud);
        CHECK(rms(brief, 0.25, 0.35) < 0.01 * rms(r, 0.25, 0.35));
        const auto slow = roomOf({{"hold", 50.f}, {"fade", 400.f}}, loud);
        CHECK(rms(slow, 0.25, 0.35) > 20 * rms(brief, 0.25, 0.35));
        CHECK(rms(slow, 0.25, 0.35) < rms(r, 0.25, 0.35));
        // Playing under the threshold never opens it; lowering the threshold lets it.
        const auto soft = hit(0.01);
        CHECK(rms(roomOf({{"hold", 300.f}}, soft), 0.0, 2.0) < 1e-5);
        CHECK(rms(roomOf({{"hold", 300.f}, {"threshold", -50.f}}, soft), 0.15, 0.35) > 0.0004);
        // A bigger room is louder and denser, a darker one has less top.
        CHECK(rms(roomOf({{"hold", 300.f}, {"size", 1.f}}, loud), 0.25, 0.35) > 1.2 * rms(roomOf({{"hold", 300.f}, {"size", 0.f}}, loud), 0.25, 0.35));
        auto top = [](const AudioData& a) {
            double d = 0.0;
            for (size_t i = static_cast<size_t>(0.15 * kRate); i < static_cast<size_t>(0.35 * kRate); ++i) d += std::abs(double(a.channels[0][i]) - a.channels[0][i - 1]);
            return d / rms(a, 0.15, 0.35);
        };
        CHECK(top(roomOf({{"hold", 300.f}, {"tone", 1500.f}}, loud)) < 0.8 * top(roomOf({{"hold", 300.f}, {"tone", 18000.f}}, loud)));
        // The two sides of the room differ, and mix 0 is the playing alone.
        double apart = 0.0;
        for (size_t i = 0; i < r.numFrames(); ++i) apart = std::max(apart, double(std::abs(r.channels[0][i] - r.channels[1][i])));
        CHECK(apart > 0.01);
        const auto dry = roomOf({{"mix", 0.f}}, loud);
        CHECK(rms(dry, 0.0, 0.1) == doctest::Approx(rms(loud, 0.0, 0.1)).epsilon(0.001));
        CHECK(rms(dry, 0.15, 2.0) < 1e-6);

        const auto ph = phrase(3.0);
        auto ref = render(*load("effects/gatedroom.dsp").processor, 3.0, &ph);
        CHECK(allFinite(ref.audio));
        CHECK(peak(ref.audio) < 1.0);
        checkReference("gatedroom", ref.audio);
        checkSpeed("gated room", ref);
    }

    TEST_CASE("reverb: an impulse becomes a tail that decays at the set rate") {
        auto m = load("effects/reverb.dsp", {{"mix", 1.f}, {"decay", 2.f}, {"low decay ratio", 1.f}});
        const auto in = impulse(3.0);
        auto r = render(*m.processor, 3.0, &in);
        CHECK(allFinite(r.audio));
        const double early = rms(r.audio, 0.1, 0.3), late = rms(r.audio, 1.1, 1.3);
        // A 2 s decay time loses 60 dB in 2 s, so about 30 dB in 1 s.
        const double dropDb = 20 * std::log10(early / late);
        MESSAGE("tail dropped " << dropDb << " dB in one second");
        CHECK(early > 1e-4);
        CHECK(dropDb > 20.0);
        CHECK(dropDb < 40.0);
        // Left and right tails differ (a stereo reverb, not a mono one).
        double diff = 0.0;
        for (size_t i = 0; i < r.audio.numFrames(); ++i)
            diff = std::max(diff, double(std::abs(r.audio.channels[0][i] - r.audio.channels[1][i])));
        CHECK(diff > 1e-3);
        auto m2 = load("effects/reverb.dsp");
        const auto ph = phrase(3.0);
        auto ref = render(*m2.processor, 3.0, &ph);
        checkReference("reverb", ref.audio);
        checkSpeed("reverb", ref);
    }
}
