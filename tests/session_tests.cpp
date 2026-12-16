// SPDX-License-Identifier: AGPL-3.0-or-later
// Session tests: the M4 done tests for tracks, transport, clips, recording
// and project files, all driven through the same Session API the app and the
// public API use. Audio runs offline, block by block, with a simulated
// device where a test needs input.
#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <random>
#include <thread>

#include "signalbox/Fuzzy.h"
#include "signalbox/Instruments.h"
#include "signalbox/Scene.h"
#include "signalbox/Session.h"

using namespace signalbox;
namespace fs = std::filesystem;

namespace {

constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

// Runs a session offline. `input` (optional) is called per block to fill the
// two input channels from what the device "hears"; output is collected.
struct OfflineDevice {
    Session& session;
    std::vector<std::vector<float>> out{2};
    std::function<void(int64_t frame, int n, float* l, float* r)> input;
    std::vector<MidiEvent> midiNext;

    void run(int64_t frames) {
        std::vector<float> o0(kBlock), o1(kBlock), i0(kBlock), i1(kBlock);
        for (int64_t done = 0; done < frames; done += kBlock) {
            const int n = static_cast<int>(std::min<int64_t>(kBlock, frames - done));
            std::fill(i0.begin(), i0.end(), 0.0f);
            std::fill(i1.begin(), i1.end(), 0.0f);
            if (input) input(static_cast<int64_t>(out[0].size()), n, i0.data(), i1.data());
            const float* in[2] = {i0.data(), i1.data()};
            float* o[2] = {o0.data(), o1.data()};
            session.process(in, 2, o, 2, n, midiNext);
            midiNext.clear();
            out[0].insert(out[0].end(), o0.begin(), o0.begin() + n);
            out[1].insert(out[1].end(), o1.begin(), o1.begin() + n);
            session.idle();
        }
    }
    void clear() { out.assign(2, {}); }
};

std::vector<float> peaks(const std::vector<std::vector<float>>& ch) {
    std::vector<float> s(ch[0].size());
    for (size_t i = 0; i < s.size(); ++i) s[i] = std::max(std::abs(ch[0][i]), std::abs(ch[1][i]));
    return s;
}

std::string scenePath(const char* name) { return std::string(SIGNALBOX_SCENES_DIR) + "/" + name + ".json"; }

fs::path tempDir(const std::string& name) {
    auto p = fs::temp_directory_path() / ("signalbox-test-" + name + "-" + std::to_string(std::random_device{}()));
    fs::create_directories(p);
    return p;
}

// One clock A at 120 in 4/4 (24000 samples a quarter at 48 kHz), a
// metronome track playing clicks and an audio track to record into.
const char* kRecordProject = R"({
  "format": "signalbox-project", "version": 1,
  "clocks": [{"id": "A", "bpm": 120, "meter": [4, 4]}],
  "tracks": [
    {"id": "click", "name": "Click", "kind": "midi", "clock": "A", "pattern": "metronome",
     "instrument": "click", "gain": 0.8, "input": {"audio": [-1, -1], "midi": false}},
    {"id": "rec", "name": "Vocal", "kind": "audio", "clock": "A", "monitor": "off",
     "input": {"audio": [0, -1], "midi": false}}
  ]})";

void loadOrFail(Session& s, const char* json) {
    std::string error;
    REQUIRE_MESSAGE(s.loadJson(json, {}, error), error);
}

}  // namespace

TEST_SUITE("session") {
    TEST_CASE("a new session has one clock, an audio track and a MIDI track") {
        Session s;
        const auto st = s.state();
        REQUIRE(st.clocks.size() == 1);
        CHECK(st.clocks[0].id == "A");
        REQUIRE(st.tracks.size() == 2);
        CHECK(st.tracks[0].kind == "audio");
        CHECK(st.tracks[1].kind == "midi");
        CHECK(st.tracks[1].slots[0].spec.kind == "builtin");
    }

    TEST_CASE("tracks are added and removed while audio runs, without glitches or leaks") {
        Session s;
        s.prepare(kRate, kBlock, 2, 2);
        std::atomic<bool> run{true};
        std::atomic<int> blocks{0};
        std::thread audio([&] {
            std::vector<float> a(kBlock), b(kBlock), in(kBlock, 0.0f);
            float* out[2] = {a.data(), b.data()};
            const float* ins[2] = {in.data(), in.data()};
            while (run.load()) {
                s.process(ins, 2, out, 2, kBlock);
                blocks.fetch_add(1);
                std::this_thread::sleep_for(std::chrono::microseconds(200));
            }
        });
        s.play();
        std::vector<std::string> ids;
        for (int i = 0; i < 200; ++i) {
            ids.push_back(s.addTrack(i % 2 ? TrackKind::Midi : TrackKind::Audio));
            s.addMidiClip(ids.back(), i % 8, 2, {{0, 0.5, 60, 0.8f}});
            if (ids.size() > 5) {
                CHECK(s.removeTrack(ids.front()));
                ids.erase(ids.begin());
            }
            s.idle();
        }
        // Open a few projects while running: each swaps in a whole new engine.
        for (int i = 0; i < 5; ++i) {
            std::string error;
            CHECK(s.open(scenePath("two-clocks"), error));
            s.idle();
        }
        const int before = blocks.load();
        while (blocks.load() < before + 20) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        run.store(false);
        audio.join();
        s.idle();
        CHECK(s.state().tracks.size() == 4);
        CHECK(blocks.load() > 20);
    }

    TEST_CASE("a scene opened in a session renders the same as the scene renderer") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        std::string error;
        REQUIRE_MESSAGE(s.open(scenePath("two-clocks"), error), error);
        OfflineDevice dev{s};
        s.play();
        dev.run(static_cast<int64_t>(14 * kRate));

        Scene scene = loadSceneFile(scenePath("two-clocks"));
        RenderOptions o;
        o.blockSize = kBlock;
        const AudioData expected = renderScene(scene, o);
        AudioData actual;
        actual.sampleRate = kRate;
        actual.channels = dev.out;
        const auto cmp = compareAudio(actual, expected, 1e-6);
        CHECK(cmp.sameShape);
        CHECK_MESSAGE(cmp.framesOver == 0, "first difference at frame " << cmp.firstFrameOver);
    }

    TEST_CASE("a tempo change sent just before Stop is not lost") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        OfflineDevice dev{s};
        s.play();
        dev.run(kRate);
        s.setTempo("A", 90.0);
        s.stop();
        dev.run(kBlock);
        CHECK(s.state().clocks[0].bpm == doctest::Approx(90.0));
        CHECK(s.state().transport.positionSamples == 0);
    }

    TEST_CASE("locate puts every clock where its tempo says") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        s.addClock(90.0, 7, 8, "B");
        OfflineDevice dev{s};
        s.locateSeconds(2.0);
        dev.run(kBlock);
        const auto st = s.state();
        CHECK(st.transport.positionSamples == 96000);
        CHECK(st.clocks[0].quarter == doctest::Approx(4.0));  // 120 bpm
        CHECK(st.clocks[1].quarter == doctest::Approx(3.0));  // 90 bpm
    }

    TEST_CASE("Stop returns to where play started; a second Stop goes to the start") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        OfflineDevice dev{s};
        s.locateSeconds(1.0);
        s.play();
        dev.run(kRate);
        CHECK(s.state().transport.positionSamples == 96000);
        s.stop();
        dev.run(kBlock);
        CHECK(s.state().transport.positionSamples == 48000);
        s.stop();
        dev.run(kBlock);
        CHECK(s.state().transport.positionSamples == 0);
    }

    TEST_CASE("the loop repeats exactly, sample for sample") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        loadOrFail(s, kRecordProject);
        s.setLoop(true, 0.0, 1.0);  // two clicks: 0 and 24000
        OfflineDevice dev{s};
        s.play();
        dev.run(static_cast<int64_t>(3.5 * kRate));
        const auto onsets = findOnsets(peaks(dev.out));
        const std::vector<int64_t> expected = {0, 24000, 48000, 72000, 96000, 120000, 144000};
        CHECK(onsets == expected);
    }

    TEST_CASE("MIDI clips play on their track's clock") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        loadOrFail(s, kRecordProject);
        s.setMuted("click", true);
        const std::string t = s.addTrack(TrackKind::Midi, "Keys");
        SlotSpec click;
        click.kind = "builtin";
        click.name = "click";
        s.setSlot(t, 0, click);
        // Clip at quarter 2 with notes at its quarters 0 and 1.5.
        s.addMidiClip(t, 2.0, 4.0, {{0.0, 0.25, 60, 0.9f}, {1.5, 0.25, 60, 0.9f}});
        OfflineDevice dev{s};
        s.play();
        dev.run(static_cast<int64_t>(3 * kRate));
        const auto onsets = findOnsets(peaks(dev.out));
        CHECK(onsets == std::vector<int64_t>{48000, 84000});
    }

    TEST_CASE("audio recording takes off the round-trip latency") {
        // A real device always has at least one block of round trip.
        for (int latency : {kBlock, 300, 1237}) {
            CAPTURE(latency);
            Session s;
            s.prepare(kRate, kBlock, 2, 2);
            s.setScratchDirectory(tempDir("rec").string());
            loadOrFail(s, kRecordProject);
            s.setLatency(latency, 0);
            s.setArmed("rec", true);

            // The device's input hears its own output `latency` samples later.
            OfflineDevice dev{s};
            dev.input = [&](int64_t frame, int n, float* l, float*) {
                for (int i = 0; i < n; ++i) {
                    const int64_t src = frame + i - latency;
                    l[i] = src >= 0 && src < static_cast<int64_t>(dev.out[0].size()) ? dev.out[0][src] : 0.0f;
                }
            };
            s.record(true);
            dev.run(static_cast<int64_t>(2 * kRate));
            s.stop();
            dev.run(kBlock);

            const auto st = s.state();
            const TrackInfo& rec = st.tracks[1];
            REQUIRE(rec.clips.size() == 1);
            const Clip& clip = rec.clips[0];
            CHECK(clip.type == Clip::Type::Audio);
            CHECK(clip.start == doctest::Approx(0.0));
            CHECK(fs::exists(clip.file));

            // Play only the recording back: its clicks must land on the grid.
            s.setMuted("click", true);
            s.setArmed("rec", false);
            dev.input = nullptr;
            dev.clear();
            s.play();
            dev.run(static_cast<int64_t>(2 * kRate) - latency);
            const auto onsets = findOnsets(peaks(dev.out));
            CHECK(onsets == std::vector<int64_t>{0, 24000, 48000, 72000});
        }
    }

    TEST_CASE("MIDI recording lands notes on the track's clock") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        s.addClock(90.0, 4, 4, "B");  // 32000 samples a quarter
        const std::string t = s.addTrack(TrackKind::Midi, "Keys", "B");
        s.setArmed(t, true);
        OfflineDevice dev{s};
        s.record(true);
        dev.run(30000 - 30000 % kBlock);
        dev.midiNext.push_back({30000 % kBlock, 0x90, 64, 100});  // sample 30000
        dev.run(kBlock);
        dev.run(32000);
        dev.midiNext.push_back({0, 0x80, 64, 0});
        // The mod wheel, a pitch bend and pressure played during the take are kept.
        dev.midiNext.push_back({0, 0xB0, 1, 127});
        dev.midiNext.push_back({1, 0xB0, 1, 127});   // a repeat: dropped
        dev.midiNext.push_back({2, 0xE0, 0, 64});    // bend at the centre
        dev.midiNext.push_back({3, 0xD0, 127, 0});
        dev.midiNext.push_back({4, 0xB0, 123, 0});   // all notes off: a mode message, not a controller
        dev.run(static_cast<int64_t>(kRate));
        s.stop();
        dev.run(kBlock);
        const auto st = s.state();
        const auto it = std::find_if(st.tracks.begin(), st.tracks.end(), [&](const TrackInfo& x) { return x.id == t; });
        REQUIRE(it != st.tracks.end());
        REQUIRE(it->clips.size() == 1);
        const Clip& c = it->clips[0];
        REQUIRE(c.notes.size() == 1);
        REQUIRE(c.controls.size() == 3);
        CHECK(c.controls[0].cc == 1);
        CHECK(c.controls[0].value == doctest::Approx(1.0f));
        CHECK(c.controls[0].quarter == doctest::Approx(c.notes[0].start + c.notes[0].length).epsilon(0.001));
        CHECK(c.controls[1].cc == ClipControl::kPitchBend);
        CHECK(c.controls[1].value == doctest::Approx(8192.0f / 16383.0f));
        CHECK(c.controls[2].cc == ClipControl::kPressure);
        CHECK(c.start == doctest::Approx(0.0));
        CHECK(c.notes[0].pitch == 64);
        CHECK(c.notes[0].start == doctest::Approx(30000.0 / 32000.0));
        CHECK(c.notes[0].velocity == doctest::Approx(100.0 / 127.0));
    }

    TEST_CASE("an MPE take keeps each note's own bend, pressure and timbre") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        const std::string t = s.addTrack(TrackKind::Midi, "Keys");  // 120 BPM: 24000 samples a quarter
        s.setArmed(t, true);
        OfflineDevice dev{s};
        s.record(true);
        dev.run(kBlock);
        // Two fingers on channels 2 and 3, as an MPE controller sends them.
        dev.midiNext.push_back({0, 0x91, 60, 100});
        dev.midiNext.push_back({1, 0x92, 67, 100});
        dev.run(12000);
        const int up = 8192 + 8192 / 48;  // one semitone of 48
        dev.midiNext.push_back({0, 0xE1, static_cast<uint8_t>(up & 0x7F), static_cast<uint8_t>(up >> 7)});
        dev.midiNext.push_back({1, 0xD2, 127, 0});
        dev.midiNext.push_back({2, 0xB1, 74, 127});
        dev.midiNext.push_back({3, 0xB0, 1, 127});  // the mod wheel on the main channel stays a clip controller
        dev.run(12000);
        dev.midiNext.push_back({0, 0x81, 60, 0});
        dev.midiNext.push_back({0, 0x82, 67, 0});
        dev.run(static_cast<int64_t>(kRate) / 2);
        s.stop();
        dev.run(kBlock);
        const auto st = s.state();
        const auto it = std::find_if(st.tracks.begin(), st.tracks.end(), [&](const TrackInfo& x) { return x.id == t; });
        REQUIRE(it != st.tracks.end());
        REQUIRE(it->clips.size() == 1);
        const Clip& c = it->clips[0];
        REQUIRE(c.notes.size() == 2);
        REQUIRE(c.controls.size() == 1);
        CHECK(c.controls[0].cc == 1);
        const ClipNote& low = c.notes[0].pitch == 60 ? c.notes[0] : c.notes[1];
        const ClipNote& high = c.notes[0].pitch == 60 ? c.notes[1] : c.notes[0];
        auto last = [](const ClipNote& n, int kind) {
            float v = -100.0f;
            double at = -1.0;
            for (const auto& p : n.expression)
                if (p.kind == kind) {
                    v = p.value;
                    at = p.at;
                }
            return std::pair<float, double>{v, at};
        };
        CHECK(last(low, NoteExpression::Bend).first == doctest::Approx(1.0f).epsilon(0.01));
        CHECK(last(low, NoteExpression::Bend).second == doctest::Approx(0.5).epsilon(0.05));
        CHECK(last(low, NoteExpression::Timbre).first == doctest::Approx(1.0f));
        CHECK(last(low, NoteExpression::Pressure).first == doctest::Approx(0.0f));
        CHECK(last(high, NoteExpression::Pressure).first == doctest::Approx(1.0f));
        CHECK(last(high, NoteExpression::Bend).second < 0.0);  // the other finger's bend did not touch it
    }

    TEST_CASE("capture makes a clip of what was just played without recording") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        const std::string t = s.addTrack(TrackKind::Midi, "Keys");  // 120 BPM: 24000 samples a quarter
        s.setArmed(t, true);
        OfflineDevice dev{s};
        auto clips = [&] {
            const auto st = s.state();
            const auto it = std::find_if(st.tracks.begin(), st.tracks.end(), [&](const TrackInfo& x) { return x.id == t; });
            return it == st.tracks.end() ? std::vector<Clip>{} : it->clips;
        };
        std::string error;
        CHECK_FALSE(s.canCaptureMidi());
        CHECK(s.captureMidi("", error).empty());
        CHECK(error.find("Nothing was played") != std::string::npos);

        // Stopped: two notes a quarter apart at the clock's tempo, after some noodling long before.
        dev.midiNext.push_back({0, 0x90, 50, 90});
        dev.midiNext.push_back({10, 0x80, 50, 0});
        dev.run(static_cast<int64_t>(11 * kRate));  // eleven seconds of silence: a new phrase
        dev.midiNext.push_back({0, 0xB0, 1, 64});   // a stray wheel move before the first note is left out
        dev.run(kBlock);
        dev.midiNext.push_back({0, 0x90, 60, 100});
        dev.run(12000);
        dev.midiNext.push_back({0, 0x80, 60, 0});
        dev.run(12000);
        dev.midiNext.push_back({0, 0x90, 64, 100});
        dev.run(6000);
        dev.midiNext.push_back({0, 0x80, 64, 0});
        dev.run(kBlock);
        CHECK(s.canCaptureMidi(t));
        error.clear();
        auto made = s.captureMidi(t, error);
        REQUIRE(made.size() == 1);
        CHECK(made[0].track == t);
        REQUIRE(clips().size() == 1);
        {
            const Clip c = clips()[0];
            CHECK(c.id == made[0].clip);
            CHECK(c.start == doctest::Approx(0.0));
            CHECK(c.length == doctest::Approx(4.0));  // to the next bar line
            REQUIRE(c.notes.size() == 2);
            CHECK(c.notes[0].pitch == 60);
            CHECK(c.notes[0].start == doctest::Approx(0.0));  // the first note starts the clip
            CHECK(c.notes[0].length == doctest::Approx(0.5).epsilon(0.02));
            CHECK(c.notes[1].start == doctest::Approx(1.0).epsilon(0.02));
            CHECK(c.controls.empty());
        }
        // It was taken: nothing is left to capture, and undo removes the clip.
        CHECK_FALSE(s.canCaptureMidi(t));
        CHECK(s.captureMidi(t, error).empty());
        CHECK(s.undo());
        CHECK(clips().empty());

        // Playing: the notes land where they sounded on the timeline.
        s.locateSeconds(0.0);
        s.play();
        dev.run(5 * 24000 + 6000 - (5 * 24000 + 6000) % kBlock);
        dev.midiNext.push_back({(5 * 24000 + 6000) % kBlock, 0x90, 67, 100});  // quarter 5.25, in the second bar
        dev.run(kBlock);
        dev.run(12000);
        dev.midiNext.push_back({0, 0x80, 67, 0});
        dev.run(kBlock);
        s.stop();
        dev.run(kBlock);
        made = s.captureMidi("", error);
        REQUIRE(made.size() == 1);
        REQUIRE(clips().size() == 1);
        {
            const Clip c = clips()[0];
            CHECK(c.start == doctest::Approx(4.0));   // the bar the first note is in
            CHECK(c.length == doctest::Approx(4.0));
            REQUIRE(c.notes.size() == 1);
            CHECK(c.notes[0].start == doctest::Approx(1.25).epsilon(0.001));
        }

        // Notes played from the screen or the API count as played, armed or not.
        s.setArmed(t, false);
        CHECK(s.playMidi(t, 0x90, 72, 100));
        dev.run(6000);
        CHECK(s.playMidi(t, 0x80, 72, 0));
        dev.run(kBlock);
        CHECK_FALSE(s.playMidi(t, 0xF8, 0, 0));
        CHECK_FALSE(s.playMidi("nope", 0x90, 60, 100));
        made = s.captureMidi(t, error);
        REQUIRE(made.size() == 1);
        REQUIRE(clips().size() == 2);

        // What goes into a take is not also kept for capture.
        s.setArmed(t, true);
        s.locateSeconds(0.0);
        s.record(true);
        dev.run(kBlock);
        dev.midiNext.push_back({0, 0x90, 60, 100});
        dev.run(6000);
        dev.midiNext.push_back({0, 0x80, 60, 0});
        dev.run(6000);
        s.stop();
        dev.run(kBlock);
        CHECK_FALSE(s.canCaptureMidi(t));
    }

    TEST_CASE("takes being recorded can be drawn while they grow") {
        Session s;
        s.prepare(kRate, kBlock, 2, 2);
        s.setScratchDirectory(tempDir("live").string());
        loadOrFail(s, kRecordProject);
        s.setLatency(kBlock, 0);
        s.setArmed("rec", true);
        CHECK(s.liveTakes().empty());
        OfflineDevice dev{s};
        dev.input = [&](int64_t, int n, float* l, float*) {
            for (int i = 0; i < n; ++i) l[i] = 0.5f;
        };
        s.record(true);
        dev.run(static_cast<int64_t>(kRate / 2));
        auto live = s.liveTakes();
        REQUIRE(live.size() == 1);
        CHECK(live[0].trackId == "rec");
        CHECK(live[0].audio);
        CHECK(live[0].pass == 1);
        CHECK(live[0].endSeconds == doctest::Approx(0.5).epsilon(0.02));
        CHECK(live[0].startSeconds == doctest::Approx(-static_cast<double>(kBlock) / kRate));
        // About half a second of input, every peak at the input's level.
        const double heard = static_cast<double>(live[0].peaks.size()) * live[0].peakSeconds;
        CHECK(heard == doctest::Approx(0.5).epsilon(0.05));
        CHECK(live[0].peaks.back() == doctest::Approx(0.5f));
        CHECK(s.state().tracks[1].inputPeak == doctest::Approx(0.5f));
        s.stop();
        dev.run(kBlock);
        CHECK(s.liveTakes().empty());
    }

    TEST_CASE("live MIDI takes show held and finished notes") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        const std::string t = s.addTrack(TrackKind::Midi, "Keys", "A");
        s.setArmed(t, true);
        OfflineDevice dev{s};
        s.record(true);
        dev.midiNext.push_back({0, 0x90, 60, 100});
        dev.run(static_cast<int64_t>(kRate / 4));
        dev.midiNext.push_back({0, 0x80, 60, 0});
        dev.midiNext.push_back({0, 0x90, 67, 64});
        dev.run(static_cast<int64_t>(kRate / 4));
        const auto live = s.liveTakes();
        REQUIRE(live.size() == 1);
        CHECK_FALSE(live[0].audio);
        REQUIRE(live[0].notes.size() == 2);
        CHECK(live[0].notes[0].pitch == 60);
        CHECK(live[0].notes[0].end > live[0].notes[0].start);
        CHECK(live[0].notes[1].pitch == 67);
        CHECK(live[0].notes[1].end < 0);  // still held
        s.stop();
        dev.run(kBlock);
    }

    TEST_CASE("a project saves and opens again unchanged, audio included") {
        const fs::path dir = tempDir("save");
        std::string first;
        {
            Session s;
            s.prepare(kRate, kBlock, 2, 2);
            s.setScratchDirectory((dir / "scratch").string());
            loadOrFail(s, kRecordProject);
            s.addClock(90.0, 7, 8, "B");
            s.link("B", "A", 0.75);
            const std::string keys = s.addTrack(TrackKind::Midi, "Keys", "B");
            s.addMidiClip(keys, 3.5, 7.0, {{0.0, 0.5, 62, 0.7f}, {1.0, 0.5, 65, 0.6f}});
            s.setPan(keys, -0.5f);
            s.setArmed("rec", true);
            OfflineDevice dev{s};
            dev.input = [](int64_t frame, int n, float* l, float*) {
                for (int i = 0; i < n; ++i) l[i] = 0.25f * std::sin(static_cast<float>(frame + i) * 0.05f);
            };
            s.record(true);
            dev.run(static_cast<int64_t>(kRate));
            s.stop();
            dev.run(kBlock);
            std::string error;
            REQUIRE_MESSAGE(s.save((dir / "Song.signalbox").string(), error), error);
            first = s.toJson();
            CHECK_FALSE(s.state().dirty);
        }
        CHECK(fs::exists(dir / "Song.signalbox" / "project.json"));
        Session again;
        std::string error;
        REQUIRE_MESSAGE(again.open((dir / "Song.signalbox").string(), error), error);
        CHECK(again.toJson() == first);
        const auto st = again.state();
        REQUIRE(st.tracks.size() == 3);
        REQUIRE(st.tracks[1].clips.size() == 1);
        const Clip& audio = st.tracks[1].clips[0];
        REQUIRE(audio.audio);
        CHECK(audio.audio->numFrames() == 48000);
        CHECK(audio.file.find((dir / "Song.signalbox" / "audio").string()) == 0);
        CHECK(st.clocks[1].linkedTo == "A");
        // The project refers to its audio by relative path, so it can move.
        const auto j = nlohmann::json::parse(first);
        CHECK(j["tracks"][1]["clips"][0]["file"].get<std::string>().rfind("audio/", 0) == 0);
        fs::remove_all(dir);
    }

    TEST_CASE("bad project files are refused with a readable reason") {
        Session s;
        std::string error;
        CHECK_FALSE(s.loadJson("{", {}, error));
        CHECK(error.find("invalid JSON") != std::string::npos);
        CHECK_FALSE(s.loadJson(R"({"clocks": []})", {}, error));
        CHECK(error.find("at least one clock") != std::string::npos);
        CHECK_FALSE(s.loadJson(R"({"clocks": [{"id": "A"}], "tracks": [{"id": "t", "clock": "Z"}]})", {}, error));
        CHECK(error.find("unknown clock 'Z'") != std::string::npos);
        CHECK_FALSE(s.loadJson(R"({"format": "signalbox-project", "version": 9, "clocks": [{"id": "A"}]})", {}, error));
        CHECK(error.find("newer Signalbox") != std::string::npos);
        // The session is untouched by a refused file.
        CHECK(s.state().tracks.size() == 2);
    }

    TEST_CASE("a click track clicks every beat of its clock, and survives save and open") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        s.addClock(90.0, 7, 8, "B");  // an eighth is 16000 samples
        const std::string t = s.addClickTrack("B");
        s.setSolo(t, true);
        OfflineDevice dev{s};
        s.play();
        dev.run(static_cast<int64_t>(kRate));
        CHECK(findOnsets(peaks(dev.out)) == std::vector<int64_t>{0, 16000, 32000});
        std::string error;
        Session again;
        again.prepare(kRate, kBlock, 0, 2);
        REQUIRE_MESSAGE(again.loadJson(s.toJson(), {}, error), error);
        OfflineDevice dev2{again};
        again.play();
        dev2.run(static_cast<int64_t>(kRate));
        CHECK(findOnsets(peaks(dev2.out)) == std::vector<int64_t>{0, 16000, 32000});
    }

    TEST_CASE("slots load in the background; an instrument picked for an effect slot replaces the sound") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        s.registerSlotLoader("slow-instrument", [](const SlotSpec&, double, int) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            SlotLoadResult r;
            r.processor = std::make_unique<ClickInstrument>();
            return r;
        });
        s.registerSlotLoader("broken", [](const SlotSpec&, double, int) {
            SlotLoadResult r;
            r.error = "line 3: syntax error";
            return r;
        });
        const std::string t = s.state().tracks[1].id;  // MIDI 1
        SlotSpec spec;
        spec.kind = "slow-instrument";
        REQUIRE(s.setSlot(t, 2, spec));
        CHECK(s.state().tracks[1].slots[2].loading);
        for (int i = 0; i < 200 && s.state().tracks[1].slots[2].loading; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            s.idle();
        }
        auto st = s.state();
        CHECK(st.tracks[1].slots[0].spec.kind == "slow-instrument");
        CHECK(st.tracks[1].slots[0].loadedName == "Click");
        CHECK(st.tracks[1].slots[2].spec.empty());

        std::vector<std::string> errors;
        s.addListener([&](const SessionEvent& e) {
            if (e.kind == SessionEvent::Kind::Error) errors.push_back(e.message);
        });
        spec.kind = "broken";
        s.setSlot(t, 1, spec);
        for (int i = 0; i < 200 && errors.empty(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            s.idle();
        }
        REQUIRE(errors.size() == 1);
        CHECK(errors[0] == "line 3: syntax error");
        CHECK(s.state().tracks[1].slots[1].error == "line 3: syntax error");
        spec.kind = "no-such-kind";
        CHECK_FALSE(s.setSlot(t, 1, spec));
    }

    TEST_CASE("a processor's own state is saved with the project and given back when it loads") {
        // Stands in for a plugin whose settings live outside its parameters.
        struct Stateful final : Processor {
            std::string st;
            void prepare(double, int) override {}
            void process(float* const*, int, int, std::span<const MidiEvent>, const TimeInfo&) override {}
            const char* name() const override { return "stateful"; }
            std::string saveState() const override { return st; }
            void loadState(const std::string& s) override { st = s; }
        };
        static Stateful* last = nullptr;
        auto loader = [](const SlotSpec&, double, int) {
            SlotLoadResult r;
            auto p = std::make_unique<Stateful>();
            last = p.get();
            r.processor = std::move(p);
            return r;
        };
        const fs::path dir = tempDir("state");
        auto waitLoaded = [](Session& s, size_t track, int slot) {
            for (int i = 0; i < 400 && s.state().tracks[track].slots[slot].loading; ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
                s.idle();
            }
        };
        std::string error;
        {
            Session s;
            s.prepare(kRate, kBlock, 0, 2);
            s.registerSlotLoader("stateful", loader);
            const std::string t = s.state().tracks[0].id;
            SlotSpec spec;
            spec.kind = "stateful";
            REQUIRE(s.setSlot(t, 1, spec));
            waitLoaded(s, 0, 1);
            REQUIRE(last);
            last->st = "preset=warm;mix=0.3";  // changed in the plugin's own window
            REQUIRE_MESSAGE(s.save((dir / "State.signalbox").string(), error), error);
        }
        last = nullptr;
        Session o;
        o.prepare(kRate, kBlock, 0, 2);
        o.registerSlotLoader("stateful", loader);
        REQUIRE_MESSAGE(o.open((dir / "State.signalbox").string(), error), error);
        waitLoaded(o, 0, 1);
        REQUIRE(last);
        CHECK(last->st == "preset=warm;mix=0.3");
        CHECK(o.state().tracks[0].slots[1].spec.state == "preset=warm;mix=0.3");
    }

    TEST_CASE("undo and redo cover every kind of edit") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        const std::string start = s.toJson();
        CHECK_FALSE(s.canUndo());

        const std::string t = s.addTrack(TrackKind::Midi, "Keys");
        const std::string c = s.addMidiClip(t, 4.0, 4.0, {{0, 1, 60, 0.8f}});
        s.renameTrack(t, "Lead");
        s.setGain(t, 0.3f);
        s.addClock(90.0, 7, 8, "B");
        s.setTrackClock(t, "B");
        s.link("B", "A", 0.75);
        const std::string edited = s.toJson();
        CHECK(s.undoLabel() == "Link clocks");

        int steps = 0;
        while (s.undo()) ++steps;
        CHECK(steps == 7);
        // Clocks are never removed, so B stays; everything else is back.
        auto j = nlohmann::json::parse(s.toJson());
        auto j0 = nlohmann::json::parse(start);
        CHECK(j["tracks"] == j0["tracks"]);
        CHECK(j["clocks"][0] == j0["clocks"][0]);

        while (s.redo()) {}
        CHECK(s.toJson() == edited);

        // A new edit after undo clears redo.
        s.undo();
        s.removeClip(t, c);
        CHECK_FALSE(s.canRedo());
    }

    TEST_CASE("a removed track comes back with its clips and instrument on undo, and still plays") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        loadOrFail(s, kRecordProject);
        s.setMuted("click", true);
        const std::string t = s.addTrack(TrackKind::Midi, "Keys");
        SlotSpec click;
        click.kind = "builtin";
        click.name = "click";
        s.setSlot(t, 0, click);
        s.addMidiClip(t, 1.0, 1.0, {{0.0, 0.25, 60, 0.9f}});
        s.removeTrack(t);
        CHECK(s.undoLabel() == "Remove track");
        REQUIRE(s.undo());
        const auto st = s.state();
        REQUIRE(st.tracks.size() == 3);
        CHECK(st.tracks[2].id == t);
        CHECK(st.tracks[2].slots[0].loadedName == "Click");
        OfflineDevice dev{s};
        s.play();
        dev.run(kRate);
        CHECK(findOnsets(peaks(dev.out)) == std::vector<int64_t>{24000});
    }

    TEST_CASE("a drag is one undo step, and a group is one step") {
        Session s;
        const std::string t = s.state().tracks[1].id;
        const std::string c = s.addMidiClip(t, 0.0, 4.0);
        for (int i = 1; i <= 20; ++i) s.moveClip(t, c, i * 0.25);
        s.undo();  // the whole drag
        CHECK(s.state().tracks[1].clips[0].start == doctest::Approx(0.0));
        s.beginEdit("Duplicate");
        s.addMidiClip(t, 8.0, 4.0);
        s.addMidiClip(t, 12.0, 4.0);
        s.endEdit();
        CHECK(s.state().tracks[1].clips.size() == 3);
        CHECK(s.undoLabel() == "Duplicate");
        s.undo();
        CHECK(s.state().tracks[1].clips.size() == 1);
    }

    TEST_CASE("opening a project starts a fresh undo history") {
        Session s;
        s.addTrack(TrackKind::Audio);
        CHECK(s.canUndo());
        std::string error;
        REQUIRE(s.open(scenePath("two-clocks"), error));
        CHECK_FALSE(s.canUndo());
    }

    TEST_CASE("solo silences the other tracks") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        loadOrFail(s, kRecordProject);
        const std::string t = s.addTrack(TrackKind::Midi, "Keys");
        s.addMidiClip(t, 0.0, 4.0, {{0.5, 0.25, 60, 0.9f}});
        s.setSolo(t, true);
        OfflineDevice dev{s};
        s.play();
        dev.run(static_cast<int64_t>(kRate));
        const auto onsets = findOnsets(peaks(dev.out));
        REQUIRE_FALSE(onsets.empty());
        CHECK(onsets.front() == 12000);  // the solo track's note, not the click at 0
    }

    // ---- M7 clip editing

    TEST_CASE("MIDI clip windows: offset hides the front, loop repeats, notes cut at each loop end") {
        Clip c;
        c.length = 8.0;
        c.notes = {{0.0, 0.5, 60, 1.0f}, {1.5, 1.0, 62, 1.0f}, {3.0, 2.0, 64, 1.0f}};
        std::vector<ClipSet::Event> ev;
        auto ons = [&] {
            std::vector<double> r;
            for (const auto& e : ev)
                if (e.status == 0x90) r.push_back(e.quarter);
            std::sort(r.begin(), r.end());
            return r;
        };
        ClipSet::midiEvents(c, ev);
        CHECK(ons() == std::vector<double>{0.0, 1.5, 3.0});

        ev.clear();
        c.offset = 1.0;  // the note at 0 is hidden; the rest come one quarter early
        ClipSet::midiEvents(c, ev);
        CHECK(ons() == std::vector<double>{0.5, 2.0});

        ev.clear();
        c.offset = 0.0;
        c.loopLength = 2.0;  // notes at 0 and 1.5 repeat every 2 quarters; 3.0 is outside the loop
        ClipSet::midiEvents(c, ev);
        CHECK(ons() == std::vector<double>{0.0, 1.5, 2.0, 3.5, 4.0, 5.5, 6.0, 7.5});
        // The note at 1.5 lasts 1.0 but is cut at the loop end (2.0), and the
        // last one at the clip end (8.0).
        for (const auto& e : ev)
            if (e.status == 0x80 && e.pitch == 62) CHECK(std::fmod(e.quarter, 2.0) == doctest::Approx(0.0));

        ev.clear();
        c.offset = 1.5;  // starts mid-loop
        ClipSet::midiEvents(c, ev);
        CHECK(ons().front() == doctest::Approx(0.0));   // content 1.5
        CHECK(ons().at(1) == doctest::Approx(0.5));     // content 0 of the next pass
    }

    TEST_CASE("splitting a MIDI clip changes nothing you hear; trimming and looping do") {
        auto render = [](auto&& edit) {
            Session s;
            s.prepare(kRate, kBlock, 0, 2);
            loadOrFail(s, kRecordProject);
            s.setMuted("click", true);
            const std::string t = s.addTrack(TrackKind::Midi, "Keys");
            SlotSpec click;
            click.kind = "builtin";
            click.name = "click";
            s.setSlot(t, 0, click);
            const std::string c = s.addMidiClip(t, 1.0, 4.0, {{0.0, 0.25, 60, 0.9f}, {1.5, 0.25, 60, 0.9f}, {3.0, 0.25, 60, 0.9f}});
            edit(s, t, c);
            OfflineDevice dev{s};
            s.play();
            dev.run(static_cast<int64_t>(5 * kRate));
            return findOnsets(peaks(dev.out));
        };
        const auto plain = render([](Session&, const std::string&, const std::string&) {});
        CHECK(plain == std::vector<int64_t>{24000, 60000, 96000});

        const auto split = render([](Session& s, const std::string& t, const std::string& c) {
            const std::string right = s.splitClip(t, c, 2.75);
            REQUIRE_FALSE(right.empty());
            CHECK(s.clipEnd(t, c) == doctest::Approx(2.75));
            CHECK(s.clipEnd(t, right) == doctest::Approx(5.0));
        });
        CHECK(split == plain);

        const auto trimmed = render([](Session& s, const std::string& t, const std::string& c) {
            CHECK(s.trimClip(t, c, 2.0, 5.0));  // hides the first note, keeps the others in place
        });
        CHECK(trimmed == std::vector<int64_t>{60000, 96000});

        const auto looped = render([](Session& s, const std::string& t, const std::string& c) {
            CHECK(s.setClipLoop(t, c, 2.0));
            CHECK(s.setClipLength(t, c, 6.0));
        });
        // Notes at clip quarters 0, 1.5, 2, 3.5, 4, 5.5 -> song quarters 1, 2.5, 3, 4.5, 5, 6.5.
        CHECK(looped == std::vector<int64_t>{24000, 60000, 72000, 108000, 120000, 156000});

        const auto dup = render([](Session& s, const std::string& t, const std::string& c) {
            CHECK_FALSE(s.duplicateClip(t, c, 6.0).empty());
        });
        CHECK(dup == std::vector<int64_t>{24000, 60000, 96000, 144000, 180000, 216000});
    }

    TEST_CASE("audio clips split, trim and fade sample-accurately") {
        const fs::path dir = tempDir("audioedit");
        AudioData src;
        src.sampleRate = kRate;
        src.channels.assign(1, std::vector<float>(static_cast<size_t>(kRate), 0.5f));  // 1 s of DC
        const std::string file = (dir / "dc.wav").string();
        REQUIRE(writeWav(file, src));

        auto render = [&](auto&& edit) {
            Session s;
            s.prepare(kRate, kBlock, 0, 2);
            loadOrFail(s, kRecordProject);
            s.setMuted("click", true);
            std::string error;
            const std::string c = s.addAudioClip("rec", file, 1.0, error);  // starts at 0.5 s
            REQUIRE(!c.empty());
            edit(s, c);
            OfflineDevice dev{s};
            s.play();
            dev.run(static_cast<int64_t>(2 * kRate));
            return dev.out[0];
        };
        auto nonZero = [](const std::vector<float>& v) {
            int64_t first = -1, last = -1;
            for (size_t i = 0; i < v.size(); ++i)
                if (std::abs(v[i]) > 1e-6f) {
                    if (first < 0) first = static_cast<int64_t>(i);
                    last = static_cast<int64_t>(i);
                }
            return std::pair<int64_t, int64_t>{first, last};
        };
        const auto plain = render([](Session&, const std::string&) {});
        CHECK(nonZero(plain) == std::pair<int64_t, int64_t>{24000, 71999});

        const auto split = render([](Session& s, const std::string& c) {
            CHECK_FALSE(s.splitClip("rec", c, 2.0).empty());  // at 1.0 s
        });
        CHECK(split == plain);

        const auto trimmed = render([](Session& s, const std::string& c) {
            CHECK(s.trimClip("rec", c, 1.5, 2.5));  // 0.75 s to 1.25 s
        });
        CHECK(nonZero(trimmed) == std::pair<int64_t, int64_t>{36000, 59999});

        const auto faded = render([](Session& s, const std::string& c) {
            CHECK(s.setClipFades("rec", c, 0.25, 0.5));
        });
        // Silent at the very start, full level after the fade in, back near
        // zero at the end, and the middle untouched.
        const float level = plain[48000];
        CHECK(std::abs(faded[24000]) < 1e-6f);
        CHECK(faded[24000 + 6000] == doctest::Approx(level * std::sin(0.5f * 1.5707963f)).epsilon(0.01));
        CHECK(faded[24000 + 12000] == doctest::Approx(level).epsilon(0.001));
        CHECK(faded[47000] == doctest::Approx(level).epsilon(0.001));
        CHECK(std::abs(faded[71999]) < 1e-6f);
        CHECK(std::abs(faded[71000]) < level * 0.1f);

        // Crossfade across a cut: the left piece plays on under the right
        // piece's fade-in, equal power (the two gains squared add up to 1).
        const auto crossed = render([](Session& s, const std::string& c) {
            const std::string right = s.splitClip("rec", c, 2.0);  // at 1.0 s = sample 48000
            REQUIRE(!right.empty());
            std::string error;
            CHECK_FALSE(s.crossfadeClip("rec", right, 0.1, error));  // nothing follows the right piece
            CHECK(error == "No audio clip starts where this one ends");
            CHECK(s.crossfadeClip("rec", c, 0.1, error));  // 4800 samples
            CHECK(s.undoLabel() == "Crossfade");
            auto clipOf = [&](const std::string& id) {
                for (const auto& t : s.state().tracks)
                    for (const auto& k : t.clips)
                        if (k.id == id) return k;
                return Clip{};
            };
            CHECK(clipOf(c).crossfade == doctest::Approx(0.1));
            CHECK(clipOf(right).fadeIn == doctest::Approx(0.1));
            // Parting the clips ends the crossfade; undo brings it back.
            CHECK(s.moveClip("rec", right, 3.0));
            CHECK(clipOf(c).crossfade == 0.0);
            s.undo();
            CHECK(clipOf(c).crossfade == doctest::Approx(0.1));
            // Longer than the source left after the cut: shortened to what there is (0.5 s).
            CHECK(s.crossfadeClip("rec", c, 5.0, error));
            CHECK(clipOf(c).crossfade == doctest::Approx(0.5));
            CHECK(s.crossfadeClip("rec", c, 0.1, error));
        });
        CHECK(crossed[47000] == doctest::Approx(level).epsilon(0.001));
        const float out = std::cos(0.5f * 1.5707963f), in = std::sin(0.5f * 1.5707963f);
        CHECK(crossed[48000 + 2400] == doctest::Approx(level * (out + in)).epsilon(0.01));
        CHECK(crossed[48000] == doctest::Approx(level).epsilon(0.01));         // all left, no right yet
        CHECK(crossed[48000 + 4800 + 10] == doctest::Approx(level).epsilon(0.001));  // all right
        CHECK(nonZero(crossed) == std::pair<int64_t, int64_t>{24000, 71999});
    }

    TEST_CASE("warp markers stretch the audio between them; quantize audio pulls hits to the grid") {
        const fs::path dir = tempDir("warp");
        // A ramp: the level says where in the file the sound comes from.
        AudioData ramp;
        ramp.sampleRate = kRate;
        ramp.channels.assign(1, std::vector<float>(static_cast<size_t>(2 * kRate)));
        for (size_t i = 0; i < ramp.channels[0].size(); ++i)
            ramp.channels[0][i] = 0.1f + 0.8f * static_cast<float>(i) / static_cast<float>(2 * kRate);
        const std::string rampFile = (dir / "ramp.wav").string();
        REQUIRE(writeWav(rampFile, ramp, 32));
        auto level = [&](double sourceSeconds) { return 0.1f + 0.8f * static_cast<float>(sourceSeconds / 2.0); };

        auto render = [&](const std::string& file, auto&& edit) {
            Session s;
            s.prepare(kRate, kBlock, 0, 2);
            loadOrFail(s, kRecordProject);
            s.setMuted("click", true);
            REQUIRE(s.setPlayer("rec", ClipPlayer::Varispeed));  // reads the source exactly, so positions can be checked
            std::string error;
            const std::string c = s.addAudioClip("rec", file, 0.0, error);  // 2 s at 120: 4 quarters
            REQUIRE(!c.empty());
            edit(s, c);
            OfflineDevice dev{s};
            s.play();
            dev.run(static_cast<int64_t>(2.5 * kRate));
            return dev.out[0];
        };
        const auto plain = render(rampFile, [](Session&, const std::string&) {});
        const float k = plain[24000] / level(0.5);  // the track's gain on the way out

        // The first second of the file in the first quarter (half a second),
        // the second second over the three quarters that remain.
        const std::vector<WarpPoint> markers = {{0.0, 0.0}, {1.0, 1.0}, {4.0, 2.0}};
        std::string saved;
        const auto warped = render(rampFile, [&](Session& s, const std::string& c) {
            std::string error;
            CHECK_FALSE(s.setClipWarp("rec", c, {{0.0, 0.5}, {1.0, 0.25}}, error));  // crossed
            CHECK_FALSE(s.setClipWarp("rec", c, {{0.0, 0.0}, {0.01, 1.9}}, error));  // far too fast
            CHECK_FALSE(s.setClipWarp("rec", c, {{0.0, 0.0}, {1.0, 9.0}}, error));   // past the file
            REQUIRE_MESSAGE(s.setClipWarp("rec", c, markers, error), error);
            CHECK(s.undoLabel() == "Warp");
            saved = s.toJson();
        });
        CHECK(warped[12000] == doctest::Approx(k * level(0.5)).epsilon(0.002));   // 0.25 s in: halfway through the fast part
        CHECK(warped[23900] == doctest::Approx(k * level(1.0)).epsilon(0.01));
        CHECK(warped[24000 + 36000] == doctest::Approx(k * level(1.5)).epsilon(0.002));  // 1.25 s in: halfway through the slow part
        CHECK(std::abs(warped[96000 + 2000]) < 1e-6f);  // the clip still ends at 2 s

        // Saved and loaded, and cut in two, it sounds the same.
        {
            Session s;
            s.prepare(kRate, kBlock, 0, 2);
            std::string error;
            REQUIRE_MESSAGE(s.loadJson(saved, {}, error), error);
            const auto st = s.state();
            const TrackInfo* t = nullptr;
            for (const auto& ti : st.tracks)
                if (ti.id == "rec") t = &ti;
            REQUIRE(t);
            REQUIRE(t->clips.size() == 1);
            REQUIRE(t->clips[0].warp.size() == 3);
            CHECK(t->clips[0].warp[1].time == doctest::Approx(1.0));
            CHECK_FALSE(s.splitClip("rec", t->clips[0].id, 2.0).empty());
            OfflineDevice dev{s};
            s.play();
            dev.run(static_cast<int64_t>(2.5 * kRate));
            float worst = 0.0f;
            for (size_t i = 0; i < warped.size(); ++i) worst = std::max(worst, std::abs(dev.out[0][i] - warped[i]));
            CHECK(worst < 1e-4f);
            // Back at its own speed the markers are gone.
            const std::string id = s.state().tracks[1].clips[0].id;
            CHECK(s.setClipStretch("rec", id, false));
            CHECK(s.state().tracks[1].clips[0].warp.empty());
        }

        // The stretch player takes the same markers (pitch kept): it runs and ends on time.
        {
            Session s;
            s.prepare(kRate, kBlock, 0, 2);
            loadOrFail(s, kRecordProject);
            s.setMuted("click", true);
            std::string error;
            const std::string c = s.addAudioClip("rec", rampFile, 0.0, error);
            REQUIRE_MESSAGE(s.setClipWarp("rec", c, markers, error), error);  // turns on tempo following by itself
            CHECK(s.state().tracks[1].clips[0].stretch);
            OfflineDevice dev{s};
            s.play();
            dev.run(static_cast<int64_t>(2.5 * kRate));
            double early = 0.0, late = 0.0;
            for (int i = 6000; i < 18000; ++i) early += std::abs(dev.out[0][static_cast<size_t>(i)]);
            for (int i = 54000; i < 66000; ++i) late += std::abs(dev.out[0][static_cast<size_t>(i)]);
            CHECK(early / 12000.0 == doctest::Approx(k * level(0.5)).epsilon(0.1));
            CHECK(late / 12000.0 == doctest::Approx(k * level(1.5)).epsilon(0.1));
        }

        // Quantize audio: three late hits land on the beat.
        AudioData hits;
        hits.sampleRate = kRate;
        hits.channels.assign(1, std::vector<float>(static_cast<size_t>(2 * kRate), 0.0f));
        for (double at : {0.0, 0.53, 1.0, 1.56})
            for (int i = 0; i < 2400; ++i)
                hits.channels[0][static_cast<size_t>(at * kRate) + static_cast<size_t>(i)] =
                    0.8f * std::sin(static_cast<float>(i) * 0.3f) * std::exp(-static_cast<float>(i) / 500.0f);
        const std::string hitFile = (dir / "hits.wav").string();
        REQUIRE(writeWav(hitFile, hits, 32));
        const auto tight = render(hitFile, [&](Session& s, const std::string& c) {
            std::string error;
            const int moved = s.warpClipToGrid("rec", c, 1.0, 1.0, 0.5, error);
            CHECK_MESSAGE((moved == 2 || moved == 3), error);  // the hit at 1 s may be found a few samples off the line
            CHECK(s.undoLabel() == "Quantize audio");
        });
        auto onsetNear = [&](int64_t sample) {
            for (int64_t i = sample - 4000; i < sample + 4000; ++i)
                if (std::abs(tight[static_cast<size_t>(i)]) > 0.02f) return i;
            return int64_t{-1};
        };
        CHECK(std::abs(onsetNear(24000) - 24000) < 600);
        CHECK(std::abs(onsetNear(48000) - 48000) < 600);
        CHECK(std::abs(onsetNear(72000) - 72000) < 600);
    }

    TEST_CASE("audio editor: envelope, reverse, normalize, transients and slices") {
        const fs::path dir = tempDir("audioeditor");
        auto writeSource = [&](const std::string& name, auto&& value) {
            AudioData src;
            src.sampleRate = kRate;
            src.channels.assign(1, std::vector<float>(static_cast<size_t>(kRate)));
            for (size_t i = 0; i < src.channels[0].size(); ++i) src.channels[0][i] = value(static_cast<int64_t>(i));
            const std::string file = (dir / name).string();
            REQUIRE(writeWav(file, src));
            return file;
        };
        const std::string dc = writeSource("dc.wav", [](int64_t) { return 0.5f; });
        const std::string ramp = writeSource("ramp.wav", [](int64_t i) { return static_cast<float>(i) / 48000.0f; });
        // Three decaying noise bursts at 0.1, 0.4 and 0.7 s.
        const std::string hits = writeSource("hits.wav", [](int64_t i) {
            for (int64_t at : {4800, 19200, 33600})
                if (i >= at && i < at + 4800) {
                    const auto k = static_cast<uint32_t>(i * 2654435761u);
                    const float noise = static_cast<float>(k >> 8) / 16777216.0f * 2.0f - 1.0f;
                    return noise * 0.8f * std::exp(-static_cast<float>(i - at) / 600.0f);
                }
            return 0.0f;
        });

        struct Run {
            Session s;
            std::string clip;
        };
        auto setup = [&](Run& r, const std::string& file) {
            r.s.prepare(kRate, kBlock, 0, 2);
            loadOrFail(r.s, kRecordProject);
            r.s.setMuted("click", true);
            std::string error;
            r.clip = r.s.addAudioClip("rec", file, 1.0, error);  // starts at 0.5 s
            REQUIRE(!r.clip.empty());
        };
        auto play = [](Session& s) {
            OfflineDevice dev{s};
            s.play();
            dev.run(static_cast<int64_t>(2 * kRate));
            s.stop();
            s.stop();
            return dev.out[0];
        };
        auto clipOf = [](const Session& s, const std::string& id) {
            for (const auto& t : s.state().tracks)
                for (const auto& c : t.clips)
                    if (c.id == id) return c;
            return Clip{};
        };
        std::string error;

        SUBCASE("a gain envelope follows the source and undoes") {
            Run r;
            setup(r, dc);
            const auto plain = play(r.s);
            const float level = plain[48000];
            REQUIRE(level > 0.1f);
            // Full level at source 0 s, silent at 1 s, a straight line between.
            REQUIRE(r.s.setClipEnvelope("rec", r.clip, {{1.0, 0.0f}, {0.0, 1.0f}}, error));
            const auto shaped = play(r.s);
            CHECK(shaped[24000] == doctest::Approx(level).epsilon(0.001));
            CHECK(shaped[24000 + 12000] == doctest::Approx(level * 0.75f).epsilon(0.001));
            CHECK(shaped[24000 + 36000] == doctest::Approx(level * 0.25f).epsilon(0.002));
            // Trimming keeps the envelope on the sound, not on the clip start.
            REQUIRE(r.s.trimClip("rec", r.clip, 1.5, 2.5));
            const auto trimmed = play(r.s);
            CHECK(trimmed[36000] == doctest::Approx(level * 0.75f).epsilon(0.001));
            CHECK(nlohmann::json::parse(r.s.toJson())["tracks"].dump().find("\"envelope\"") != std::string::npos);
            r.s.undo();
            r.s.undo();
            CHECK(clipOf(r.s, r.clip).envelope.empty());
            CHECK(play(r.s) == plain);
            CHECK_FALSE(r.s.setClipEnvelope("rec", r.clip, {{-1.0, 1.0f}}, error));
            CHECK_FALSE(r.s.setClipEnvelope("rec", "nope", {}, error));
        }

        SUBCASE("reverse plays the same stretch of sound backwards") {
            Run r;
            setup(r, ramp);
            REQUIRE(r.s.trimClip("rec", r.clip, 1.5, 2.5));  // source 0.25 .. 0.75 s at 0.75 .. 1.25 s
            const auto forward = play(r.s);
            const float k = forward[36000] / (12000.0f / 48000.0f);
            REQUIRE(r.s.reverseClip("rec", r.clip, error));
            const Clip c = clipOf(r.s, r.clip);
            CHECK(fs::exists(c.file));
            CHECK(c.file.find("reversed") != std::string::npos);
            const auto backward = play(r.s);
            CHECK(backward[36000] == doctest::Approx(k * 35999.0f / 48000.0f).epsilon(0.001));
            CHECK(backward[59999] == doctest::Approx(k * 12000.0f / 48000.0f).epsilon(0.001));
            CHECK(std::abs(backward[35999]) < 1e-6f);
            CHECK(std::abs(backward[60000]) < 1e-6f);
            // Twice is the original again.
            REQUIRE(r.s.reverseClip("rec", r.clip, error));
            CHECK(play(r.s) == forward);
            r.s.undo();
            r.s.undo();
            CHECK(clipOf(r.s, r.clip).file == (dir / "ramp.wav").string());
        }

        SUBCASE("normalize sets the clip gain from the loudest sample") {
            Run r;
            setup(r, dc);
            REQUIRE(r.s.normalizeClip("rec", r.clip, 0.0, error));
            CHECK(clipOf(r.s, r.clip).gain == doctest::Approx(2.0f));
            REQUIRE(r.s.setClipEnvelope("rec", r.clip, {{0.0, 0.5f}}, error));
            REQUIRE(r.s.normalizeClip("rec", r.clip, -6.0206, error));
            CHECK(clipOf(r.s, r.clip).gain == doctest::Approx(2.0f).epsilon(0.001));
            CHECK_FALSE(r.s.normalizeClip("rec", r.clip, 20.0, error));
            Run quiet;
            setup(quiet, writeSource("silence.wav", [](int64_t) { return 0.0f; }));
            CHECK_FALSE(quiet.s.normalizeClip("rec", quiet.clip, 0.0, error));
            CHECK(error == "the clip is silent");
        }

        SUBCASE("transients are found and slicing there changes nothing audible") {
            Run r;
            setup(r, hits);
            const auto plain = play(r.s);
            const auto at = r.s.clipTransients("rec", r.clip, 0.5);
            CAPTURE(at);
            REQUIRE(at.size() == 3);
            // 120 bpm: source 0.1 s after a clip at quarter 1 is quarter 1.2.
            CHECK(at[0] == doctest::Approx(1.2).epsilon(0.005));
            CHECK(at[1] == doctest::Approx(1.8).epsilon(0.005));
            CHECK(at[2] == doctest::Approx(2.4).epsilon(0.005));
            const auto pieces = r.s.sliceClip("rec", r.clip, at, error);
            CHECK(pieces.size() == 4);
            CHECK(pieces.front() == r.clip);
            CHECK(play(r.s) == plain);
            r.s.undo();  // one step for the whole slice
            CHECK(r.s.state().tracks.back().clips.size() == 1);
            CHECK(r.s.sliceClip("rec", r.clip, {0.0, 99.0}, error).empty());

            // A clip that follows the tempo finds the same places.
            REQUIRE(r.s.setClipStretch("rec", r.clip, true, 120.0));
            const auto stretched = r.s.clipTransients("rec", r.clip, 0.5);
            REQUIRE(stretched.size() == 3);
            CHECK(stretched[1] == doctest::Approx(1.8).epsilon(0.005));
        }
    }

    TEST_CASE("clip edits survive save and open, and undo restores them") {
        const fs::path dir = tempDir("clipsave");
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        loadOrFail(s, kRecordProject);
        const std::string t = s.addTrack(TrackKind::Midi, "Keys");
        const std::string c = s.addMidiClip(t, 0.0, 4.0, {{0.0, 0.5, 60, 0.8f}});
        s.setClipLoop(t, c, 1.0);
        s.trimClip(t, c, 0.5, 6.0);
        const std::string before = s.toJson();
        std::string error;
        REQUIRE(s.save((dir / "Edits.signalbox").string(), error));
        Session o;
        o.prepare(kRate, kBlock, 0, 2);
        REQUIRE(o.open((dir / "Edits.signalbox").string(), error));
        CHECK(nlohmann::json::parse(o.toJson())["tracks"] == nlohmann::json::parse(before)["tracks"]);

        CHECK_FALSE(s.splitClip(t, c, 3.0).empty());
        CHECK(s.state().tracks.back().clips.size() == 2);
        s.undo();
        CHECK(s.state().tracks.back().clips.size() == 1);
        CHECK(nlohmann::json::parse(s.toJson())["tracks"] == nlohmann::json::parse(before)["tracks"]);
    }

    // ---- M7 audio that follows the tempo

    TEST_CASE("audio clips that follow the tempo keep their beats on the track's quarters") {
        const fs::path dir = tempDir("stretch");
        // 4 s of audio recorded at 120: a short 1 kHz blip on chosen quarters.
        auto makeSource = [&](const std::string& name, std::vector<double> beats) {
            AudioData src;
            src.sampleRate = kRate;
            src.channels.assign(1, std::vector<float>(static_cast<size_t>(4 * kRate), 0.0f));
            for (double q : beats)
                for (int i = 0; i < 480; ++i)
                    src.channels[0][static_cast<size_t>(q * 24000) + static_cast<size_t>(i)] =
                        0.5f * std::sin(static_cast<float>(i) * 2.0f * 3.14159265f * 1000.0f / 48000.0f);
            const std::string f = (dir / name).string();
            REQUIRE(writeWav(f, src));
            return f;
        };
        const std::string everyQuarter = makeSource("beats.wav", {0, 1, 2, 3, 4, 5, 6, 7});
        const std::string sparse = makeSource("sparse.wav", {0, 1, 3});

        // Onsets: where a 2 ms envelope first rises past half its peak.
        auto onsetsOf = [](const std::vector<float>& x) {
            std::vector<float> env(x.size());
            float e = 0.0f, peak = 0.0f;
            for (size_t i = 0; i < x.size(); ++i) {
                e = std::max(std::abs(x[i]), e * 0.99f);
                env[i] = e;
                peak = std::max(peak, e);
            }
            std::vector<int64_t> on;
            bool armed = true;
            for (size_t i = 0; i < env.size(); ++i) {
                if (armed && env[i] > 0.5f * peak) {
                    on.push_back(static_cast<int64_t>(i));
                    armed = false;
                } else if (!armed && env[i] < 0.1f * peak) {
                    armed = true;
                }
            }
            return on;
        };
        auto near = [](const std::vector<int64_t>& got, const std::vector<int64_t>& want) {
            if (got.size() != want.size()) return false;
            for (size_t i = 0; i < got.size(); ++i)
                if (std::abs(got[i] - want[i]) > 480) return false;  // 10 ms
            return true;
        };
        auto render = [&](const std::string& file, double bpm, auto&& edit, double seconds) {
            Session s;
            s.prepare(kRate, kBlock, 0, 2);
            loadOrFail(s, kRecordProject);
            s.setMuted("click", true);
            std::string error;
            const std::string c = s.addAudioClip("rec", file, 1.0, error);
            REQUIRE(!c.empty());
            REQUIRE(s.setClipStretch("rec", c, true, 120.0));
            s.setTempo("A", bpm);
            edit(s, c);
            OfflineDevice dev{s};
            s.play();
            dev.run(static_cast<int64_t>(seconds * kRate));
            return dev.out[0];
        };
        auto nothing = [](Session&, const std::string&) {};

        for (double bpm : {90.0, 120.0, 150.0}) {
            CAPTURE(bpm);
            const double quarter = 60.0 / bpm * kRate;
            std::vector<int64_t> want;
            for (int k = 0; k < 8; ++k) want.push_back(static_cast<int64_t>(std::llround((1 + k) * quarter)));
            const auto got = onsetsOf(render(everyQuarter, bpm, nothing, 9 * 60.0 / bpm + 0.5));
            CAPTURE(got);
            CHECK(near(got, want));
        }

        // Loop the first two quarters for six: beats on every quarter, never the one at 3.
        {
            const auto got = onsetsOf(render(sparse, 100.0, [](Session& s, const std::string& c) {
                CHECK(s.setClipLoop("rec", c, 2.0));
                CHECK(s.setClipLength("rec", c, 6.0));
            }, 8 * 0.6));
            std::vector<int64_t> want;
            for (int k = 0; k < 6; ++k) want.push_back(static_cast<int64_t>(std::llround((1 + k) * 28800.0)));
            CAPTURE(got);
            CHECK(near(got, want));
        }

        // The same project renders the same samples every time, and after save and open.
        {
            auto edit = [](Session& s, const std::string& c) { s.setClipFades("rec", c, 0.05, 0.2); };
            const auto a = render(everyQuarter, 97.0, edit, 3.0);
            const auto b = render(everyQuarter, 97.0, edit, 3.0);
            CHECK(a == b);
            Session s;
            s.prepare(kRate, kBlock, 0, 2);
            loadOrFail(s, kRecordProject);
            s.setMuted("click", true);
            std::string error;
            const std::string c = s.addAudioClip("rec", everyQuarter, 1.0, error);
            s.setClipStretch("rec", c, true, 120.0);
            s.setTempo("A", 97.0);
            edit(s, c);
            Session o;
            o.prepare(kRate, kBlock, 0, 2);
            REQUIRE(o.loadJson(s.toJson(), "", error));
            OfflineDevice dev{o};
            o.play();
            dev.run(static_cast<int64_t>(3.0 * kRate));
            CHECK(dev.out[0] == a);
        }
    }

    TEST_CASE("turning tempo-following on and off keeps the clip where it is") {
        const fs::path dir = tempDir("stretchtoggle");
        AudioData src;
        src.sampleRate = kRate;
        src.channels.assign(1, std::vector<float>(static_cast<size_t>(2 * kRate), 0.1f));
        const std::string file = (dir / "dc.wav").string();
        REQUIRE(writeWav(file, src));
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        loadOrFail(s, kRecordProject);
        std::string error;
        const std::string c = s.addAudioClip("rec", file, 2.0, error);
        CHECK(s.clipEnd("rec", c) == doctest::Approx(6.0));  // 2 s at 120 = 4 quarters
        CHECK(s.setClipStretch("rec", c, true));               // source tempo = 120, the tempo now
        CHECK(s.clipEnd("rec", c) == doctest::Approx(6.0));
        s.setTempo("A", 60.0);
        CHECK(s.clipEnd("rec", c) == doctest::Approx(6.0));    // still 4 quarters, now 4 s long
        CHECK(s.setClipStretch("rec", c, false));
        CHECK(s.clipEnd("rec", c) == doctest::Approx(4.0));    // back to 2 s of audio at 60
        s.undo();
        CHECK(s.clipEnd("rec", c) == doctest::Approx(6.0));
    }

    TEST_CASE("a varispeed track plays tempo-following clips like tape: pitch follows speed") {
        const fs::path dir = tempDir("varispeed");
        // 2 s of a 1 kHz sine, as if recorded at 120.
        AudioData src;
        src.sampleRate = kRate;
        src.channels.assign(1, std::vector<float>(static_cast<size_t>(2 * kRate)));
        for (size_t i = 0; i < src.channels[0].size(); ++i)
            src.channels[0][i] = 0.5f * std::sin(static_cast<float>(i) * 2.0f * 3.14159265f * 1000.0f / 48000.0f);
        const std::string file = (dir / "sine.wav").string();
        REQUIRE(writeWav(file, src));

        // Frequency from rising zero crossings over [a, b), and how long the sound lasts.
        auto freq = [](const std::vector<float>& x, size_t a, size_t b) {
            size_t first = 0, last = 0, n = 0;
            for (size_t i = a + 1; i < b && i < x.size(); ++i)
                if (x[i - 1] < 0.0f && x[i] >= 0.0f) {
                    if (n == 0) first = i;
                    last = i;
                    ++n;
                }
            return n < 2 ? 0.0 : (static_cast<double>(n - 1) * kRate) / static_cast<double>(last - first);
        };
        auto lastSound = [](const std::vector<float>& x) {
            for (size_t i = x.size(); i-- > 0;)
                if (std::abs(x[i]) > 1e-3f) return static_cast<int64_t>(i);
            return int64_t{-1};
        };
        auto render = [&](ClipPlayer player, double bpm, double seconds, std::string* json = nullptr) {
            Session s;
            s.prepare(kRate, kBlock, 0, 2);
            loadOrFail(s, kRecordProject);
            s.setMuted("click", true);
            REQUIRE(s.setPlayer("rec", player));
            std::string error;
            const std::string c = s.addAudioClip("rec", file, 0.0, error);
            REQUIRE(!c.empty());
            if (player == ClipPlayer::Stretch) REQUIRE(s.setClipStretch("rec", c, true, 120.0));
            s.setTempo("A", bpm);
            if (json) *json = s.toJson();
            OfflineDevice dev{s};
            s.play();
            dev.run(static_cast<int64_t>(seconds * kRate));
            return dev.out[0];
        };

        // On a varispeed track a new clip follows the tempo by itself, at the tempo it came in at.
        {
            Session s;
            s.prepare(kRate, kBlock, 0, 2);
            loadOrFail(s, kRecordProject);
            REQUIRE(s.setPlayer("rec", ClipPlayer::Varispeed));
            std::string error;
            const std::string c = s.addAudioClip("rec", file, 0.0, error);
            const TrackInfo* t = nullptr;
            const SessionState st = s.state();
            for (const auto& ti : st.tracks)
                if (ti.id == "rec") t = &ti;
            REQUIRE(t);
            CHECK(t->player == ClipPlayer::Varispeed);
            REQUIRE(t->clips.size() == 1);
            CHECK(t->clips[0].stretch);
            CHECK(t->clips[0].sourceBpm == doctest::Approx(120.0));
            CHECK(s.clipEnd("rec", c) == doctest::Approx(4.0));  // 2 s at 120
        }

        for (double bpm : {90.0, 120.0, 150.0}) {
            CAPTURE(bpm);
            const double speed = bpm / 120.0;
            const auto out = render(ClipPlayer::Varispeed, bpm, 3.0);
            CHECK(freq(out, 2400, 24000) == doctest::Approx(1000.0 * speed).epsilon(0.002));
            // The clip lasts its 4 quarters: 2 s of source at `speed`.
            CHECK(std::abs(lastSound(out) - static_cast<int64_t>(2.0 * kRate / speed)) < 64);
            // The stretch player keeps the pitch at the same tempo.
            CHECK(freq(render(ClipPlayer::Stretch, bpm, 3.0), 9600, 33600) == doctest::Approx(1000.0).epsilon(0.002));
        }

        // At the source tempo, varispeed gives back the source itself.
        {
            const auto out = render(ClipPlayer::Varispeed, 120.0, 2.5);
            float worst = 0.0f;
            for (size_t i = 0; i < static_cast<size_t>(2 * kRate); ++i)
                worst = std::max(worst, std::abs(out[i] - src.channels[0][i] * 0.8f));
            CHECK(worst < 1e-5f);
        }

        // Same samples every time, and the player is saved with the project.
        {
            std::string json;
            const auto a = render(ClipPlayer::Varispeed, 137.0, 2.0, &json);
            CHECK(a == render(ClipPlayer::Varispeed, 137.0, 2.0));
            CHECK(json.find("\"player\": \"varispeed\"") != std::string::npos);
            Session o;
            o.prepare(kRate, kBlock, 0, 2);
            std::string error;
            REQUIRE(o.loadJson(json, "", error));
            OfflineDevice dev{o};
            o.play();
            dev.run(static_cast<int64_t>(2.0 * kRate));
            CHECK(dev.out[0] == a);
        }

        // Swapping the player is an undo step; a stretch track writes nothing new to the file.
        {
            Session s;
            s.prepare(kRate, kBlock, 0, 2);
            loadOrFail(s, kRecordProject);
            CHECK(s.toJson().find("\"player\"") == std::string::npos);
            REQUIRE(s.setPlayer("rec", ClipPlayer::Varispeed));
            CHECK(s.toJson().find("\"player\"") != std::string::npos);
            REQUIRE(s.undo());
            CHECK(s.toJson().find("\"player\"") == std::string::npos);
        }
    }

    TEST_CASE("performance: load per track, late callbacks and dropouts, and a reset") {
        // An effect that sleeps through 8 ms on every other block: the callback
        // runs late (a block of 256 lasts 5.3 ms) without using CPU, so the
        // slot's CPU guard leaves it alone.
        struct Sleepy final : Processor {
            int n = 0;
            void prepare(double, int) override {}
            void process(float* const*, int, int, std::span<const MidiEvent>, const TimeInfo&) override {
                if (n++ % 2 == 1) std::this_thread::sleep_for(std::chrono::milliseconds(8));
            }
            const char* name() const override { return "sleepy"; }
        };
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        loadOrFail(s, kRecordProject);
        s.registerSlotLoader("sleepy", [](const SlotSpec&, double, int) {
            SlotLoadResult r;
            r.processor = std::make_unique<Sleepy>();
            return r;
        });
        PerformanceInfo p = s.performance();
        CHECK(p.blocks == 0);
        CHECK(p.dropouts == -1);
        REQUIRE(p.tracks.size() == 2);

        OfflineDevice dev{s};
        s.play();
        dev.run(kBlock * 20);
        p = s.performance();
        CHECK(p.blocks == 20);
        CHECK(p.blockSize == kBlock);
        // (No check that nothing ran late yet: CI machines pause threads.)
        const int64_t lateBefore = p.lateBlocks;

        SlotSpec spec;
        spec.kind = "sleepy";
        REQUIRE(s.setSlot("rec", 1, spec));
        for (int i = 0; i < 200 && s.state().tracks[1].slots[1].loadedName.empty(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            s.idle();
        }
        REQUIRE(s.state().tracks[1].slots[1].loadedName == "sleepy");
        dev.run(kBlock * 20);
        p = s.performance();
        CHECK(p.lateBlocks - lateBefore >= 8);
        CHECK(p.peakLoad > 1.4);
        double rec = 0;
        for (const auto& t : p.tracks)
            if (t.id == "rec") rec = t.peakLoad;
        CHECK(rec > 1.4);

        // The device's dropout count is reported from the last reset on.
        s.setDeviceDropouts(5);
        CHECK(s.performance().dropouts == 5);
        s.resetPerformance();
        p = s.performance();
        CHECK(p.blocks == 0);
        CHECK(p.lateBlocks == 0);
        CHECK(p.peakLoad == 0.0);
        CHECK(p.dropouts == 0);
        for (const auto& t : p.tracks) CHECK(t.peakLoad == 0.0);
        s.setDeviceDropouts(7);
        CHECK(s.performance().dropouts == 2);
    }

    TEST_CASE("an audio file at another sample rate plays at its own pitch and length") {
        const fs::path dir = tempDir("rates");
        AudioData src;
        src.sampleRate = 44100.0;
        src.channels.assign(1, std::vector<float>(44100));
        for (size_t i = 0; i < src.channels[0].size(); ++i)
            src.channels[0][i] = 0.5f * std::sin(static_cast<float>(i) * 2.0f * 3.14159265f * 1000.0f / 44100.0f);
        const std::string file = (dir / "sine44.wav").string();
        REQUIRE(writeWav(file, src));
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        loadOrFail(s, kRecordProject);
        s.setMuted("click", true);
        std::string error;
        const std::string c = s.addAudioClip("rec", file, 0.0, error);
        REQUIRE(!c.empty());
        CHECK(s.clipEnd("rec", c) == doctest::Approx(2.0));  // 1 s at 120
        OfflineDevice dev{s};
        s.play();
        dev.run(static_cast<int64_t>(1.5 * kRate));
        const auto& out = dev.out[0];
        size_t first = 0, last = 0, n = 0;
        for (size_t i = 4800; i < 43200; ++i)
            if (out[i - 1] < 0.0f && out[i] >= 0.0f) {
                if (n == 0) first = i;
                last = i;
                ++n;
            }
        REQUIRE(n > 10);
        CHECK(static_cast<double>(n - 1) * kRate / static_cast<double>(last - first) == doctest::Approx(1000.0).epsilon(0.002));
        int64_t end = -1;
        for (size_t i = out.size(); i-- > 0;)
            if (std::abs(out[i]) > 1e-3f) {
                end = static_cast<int64_t>(i);
                break;
            }
        CHECK(std::abs(end - static_cast<int64_t>(kRate)) < 8);
    }

    TEST_CASE("takes: recording over a clip makes a new take on its own lane, and comping picks what is heard") {
        Session s;
        s.prepare(kRate, kBlock, 2, 2);
        s.setScratchDirectory(tempDir("takes").string());
        loadOrFail(s, kRecordProject);
        s.setLatency(kBlock, 0);
        s.setMuted("click", true);
        s.setArmed("rec", true);
        OfflineDevice dev{s};
        // Take 1 is a steady 0.25, take 2 a steady 0.5, each 2 s (4 quarters at 120).
        float level = 0.25f;
        dev.input = [&](int64_t, int n, float* l, float*) { std::fill_n(l, n, level); };
        auto take = [&] {
            s.locateSeconds(0.0);
            s.record(true);
            dev.run(static_cast<int64_t>(2 * kRate));
            s.stop();
            dev.run(kBlock);
        };
        take();
        level = 0.5f;
        take();
        auto clips = [&] { return s.state().tracks[1].clips; };
        auto c = clips();
        REQUIRE(c.size() >= 2);
        // The new take sits on lane 1, heard; the first stays on lane 0, muted where they overlap.
        const Clip* second = nullptr;
        for (const auto& k : c)
            if (k.lane == 1) second = &k;
        REQUIRE(second);
        CHECK(!second->muted);
        for (const auto& k : c)
            if (k.lane == 0 && k.start < s.clipEnd("rec", second->id) - 1e-6 && s.clipEnd("rec", k.id) > second->start + 1e-6)
                CHECK(k.muted);

        // Playback hears take 2 only (gain 0.8 on the strip, centre pan).
        auto levelAt = [&](double seconds) {
            s.setArmed("rec", false);
            dev.input = nullptr;
            dev.clear();
            s.locateSeconds(0.0);
            s.play();
            dev.run(static_cast<int64_t>(2 * kRate));
            s.stop();
            return dev.out[0][static_cast<size_t>(seconds * kRate)];
        };
        const float takeTwo = levelAt(1.0);
        CHECK(takeTwo > 0.0f);

        // Comp: the first take for quarters 1 to 3 (0.5 s to 1.5 s).
        std::string first;
        for (const auto& k : clips())
            if (k.lane == 0 && first.empty()) first = k.id;
        std::string error;
        const std::string heard = s.compClip("rec", first, 1.0, 3.0, error);
        REQUIRE_MESSAGE(!heard.empty(), error);
        CHECK(levelAt(1.0) == doctest::Approx(takeTwo * 0.5f).epsilon(0.01));  // take 1 (half the level) in the middle
        CHECK(levelAt(1.75) == doctest::Approx(takeTwo).epsilon(0.01));       // take 2 after it
        CHECK(levelAt(0.25) == doctest::Approx(takeTwo).epsilon(0.01));       // and before it

        // One undo step puts the takes back; muted and lane survive save and open.
        const std::string beforeUndo = s.toJson();
        REQUIRE(s.undo());
        CHECK(levelAt(1.0) == doctest::Approx(takeTwo).epsilon(0.01));
        Session o;
        o.prepare(kRate, kBlock, 2, 2);
        REQUIRE(o.loadJson(beforeUndo, "", error));
        int muted = 0, lane1 = 0;
        const SessionState ost = o.state();
        for (const auto& k : ost.tracks[1].clips) {
            muted += k.muted ? 1 : 0;
            lane1 += k.lane == 1 ? 1 : 0;
        }
        CHECK(muted >= 2);
        CHECK(lane1 >= 1);
    }

    TEST_CASE("takes: MIDI takes layer as an overdub; mute and lanes work on any clip") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        loadOrFail(s, kRecordProject);
        const std::string a = s.addMidiClip("click", 0.0, 4.0, {{0.0, 0.5, 60, 0.8f}});
        // Clips on one lane never overlap, so the second goes on lane 1 first
        // and then over the first.
        const std::string b = s.addMidiClip("click", 8.0, 4.0, {{0.0, 0.5, 64, 0.8f}});
        REQUIRE(!a.empty());
        REQUIRE(!b.empty());
        CHECK(s.setClipLane("click", b, 1));
        CHECK(s.moveClip("click", b, 0.0));
        CHECK(!s.setClipLane("click", b, 64));
        CHECK(s.setClipMuted("click", a, true));
        auto find = [&](const std::string& id) {
            const SessionState st = s.state();
            for (const auto& k : st.tracks[0].clips)
                if (k.id == id) return k;
            return Clip{};
        };
        CHECK(find(a).muted);
        CHECK(find(b).lane == 1);
        std::string error;
        const std::string heard = s.compClip("click", a, 0.0, 1e9, error);  // the whole of a
        CHECK(heard == a);
        CHECK(!find(a).muted);
        CHECK(find(b).muted);
        CHECK(s.compClip("click", a, 9.0, 10.0, error).empty());  // outside the clip
    }

    TEST_CASE("loop recording: each pass is a take on its own lane, and the last pass is heard") {
        Session s;
        s.prepare(kRate, kBlock, 2, 2);
        s.setScratchDirectory(tempDir("looprec").string());
        loadOrFail(s, kRecordProject);
        const int latency = 300;
        s.setLatency(latency, 0);
        s.setMuted("click", true);
        s.setArmed("rec", true);
        s.setLoop(true, 0.0, 1.0);
        OfflineDevice dev{s};
        // Pass k (as heard on the timeline) records a steady 0.1 * (k + 1).
        dev.input = [&](int64_t frame, int n, float* l, float*) {
            for (int i = 0; i < n; ++i) {
                const int64_t heard = frame + i - latency;
                l[i] = heard < 0 ? 0.0f : 0.1f * static_cast<float>(1 + heard / static_cast<int64_t>(kRate));
            }
        };
        s.record(true);
        dev.run(static_cast<int64_t>(2.5 * kRate));
        s.stop();
        dev.run(kBlock);

        const SessionState st = s.state();
        const auto& clips = st.tracks[1].clips;
        // Three passes on lanes 0, 1, 2 (the second is split where the third covers it).
        int maxLane = 0;
        for (const auto& c : clips) maxLane = std::max(maxLane, c.lane);
        CHECK(maxLane == 2);
        for (const auto& c : clips) CHECK(c.start < 2.0 + 1e-6);  // all inside the 1 s (2 quarter) loop

        // Playback of the loop: the third pass where it exists, the second after it.
        s.setArmed("rec", false);
        s.setLoop(false, 0.0, 1.0);
        dev.input = nullptr;
        dev.clear();
        s.locateSeconds(0.0);
        s.play();
        dev.run(static_cast<int64_t>(1.0 * kRate));
        const float late = dev.out[0][static_cast<size_t>(0.75 * kRate)];
        const float early = dev.out[0][static_cast<size_t>(0.25 * kRate)];
        CHECK(late > 0.0f);
        CHECK(early / late == doctest::Approx(1.5f).epsilon(0.01));  // pass 3 (0.3) over pass 2 (0.2)
        CHECK(dev.out[0][static_cast<size_t>(0.45 * kRate)] == doctest::Approx(early).epsilon(0.01));
    }

    TEST_CASE("punch: record drops in at the punch-in point and out at punch-out, to the sample") {
        Session s;
        s.prepare(kRate, kBlock, 2, 2);
        s.setScratchDirectory(tempDir("punch").string());
        loadOrFail(s, kRecordProject);
        s.setLatency(0, 0);
        s.setMuted("click", true);
        s.setArmed("rec", true);
        CHECK_FALSE(s.setPunch(true, 2.0, 1.0));  // out before in
        REQUIRE(s.setPunch(true, 1.0, 2.0));
        OfflineDevice dev{s};
        // The input says where on the timeline it was heard.
        dev.input = [&](int64_t frame, int n, float* l, float*) {
            for (int i = 0; i < n; ++i) l[i] = 0.25f + 0.25f * static_cast<float>(frame + i) / static_cast<float>(3 * kRate);
        };
        s.record(true);
        dev.run(static_cast<int64_t>(0.5 * kRate));
        auto t = s.state().transport;
        CHECK(t.playing);
        CHECK_FALSE(t.recording);
        CHECK(t.recordWaiting);
        dev.run(static_cast<int64_t>(1.0 * kRate));
        t = s.state().transport;
        CHECK(t.recording);
        CHECK_FALSE(t.recordWaiting);
        dev.run(static_cast<int64_t>(1.0 * kRate));
        t = s.state().transport;
        CHECK_FALSE(t.recording);  // punched out
        CHECK(t.playing);          // and playing on
        s.stop();
        dev.run(kBlock);

        const auto st = s.state();
        REQUIRE(st.tracks[1].clips.size() == 1);
        const Clip& clip = st.tracks[1].clips[0];
        CHECK(clip.start == doctest::Approx(2.0));  // 1 s at 120 BPM
        REQUIRE(clip.audio);
        CHECK(clip.audio->channels[0].size() == static_cast<size_t>(kRate));  // exactly 1 s
        // Its first sample is the input heard at the punch-in point.
        CHECK(clip.audio->channels[0][0] == doctest::Approx(0.25f + 0.25f / 3.0f).epsilon(1e-4));

        // Past the punch-out point, Record records as if punch were off.
        s.locateSeconds(2.5);
        dev.run(kBlock);
        s.record(true);
        dev.run(static_cast<int64_t>(0.25 * kRate));
        CHECK(s.state().transport.recording);
        s.stop();
        dev.run(kBlock);

        // Saved with the project, and undoable.
        Session s2;
        s2.prepare(kRate, kBlock, 2, 2);
        std::string error;
        REQUIRE(s2.loadJson(s.toJson(), "", error));
        CHECK(s2.state().transport.punchEnabled);
        CHECK(s2.state().transport.punchInSeconds == doctest::Approx(1.0));
        CHECK(s2.state().transport.punchOutSeconds == doctest::Approx(2.0));
        REQUIRE(s2.setPunch(false, 1.0, 2.0));
        CHECK_FALSE(s2.state().transport.punchEnabled);
        REQUIRE(s2.undo());
        CHECK(s2.state().transport.punchEnabled);
    }

    TEST_CASE("count-in clicks its bars with the playhead standing, then records from the same spot") {
        Session s;
        s.prepare(kRate, kBlock, 2, 2);
        s.setScratchDirectory(tempDir("countin").string());
        loadOrFail(s, kRecordProject);
        s.setLatency(0, 0);
        s.setMuted("click", true);
        s.setArmed("rec", true);
        CHECK_FALSE(s.setCountIn(9));
        REQUIRE(s.setCountIn(1));  // one bar of 4/4 at 120: 2 s, a click every 24000 samples
        OfflineDevice dev{s};
        dev.input = [&](int64_t frame, int n, float* l, float*) {
            for (int i = 0; i < n; ++i) l[i] = static_cast<float>(frame + i) / static_cast<float>(4 * kRate);
        };
        s.record(true);
        dev.run(static_cast<int64_t>(1.0 * kRate));
        auto t = s.state().transport;
        CHECK_FALSE(t.playing);
        CHECK_FALSE(t.recording);
        CHECK(t.recordWaiting);
        CHECK(t.countInLeftSeconds == doctest::Approx(1.0).epsilon(0.02));
        CHECK(t.positionSamples == 0);
        dev.run(static_cast<int64_t>(1.5 * kRate));
        t = s.state().transport;
        CHECK(t.playing);
        CHECK(t.recording);
        CHECK(t.positionSamples == static_cast<int64_t>(0.5 * kRate));  // started on the sample the bar ended
        s.stop();
        dev.run(kBlock);
        // Four clicks, on the beat, and nothing after them (the metronome is off).
        CHECK(findOnsets(peaks(dev.out)) == std::vector<int64_t>{0, 24000, 48000, 72000});
        const auto st = s.state();
        REQUIRE(st.tracks[1].clips.size() == 1);
        CHECK(st.tracks[1].clips[0].start == doctest::Approx(0.0));
        // The recording starts with what came in as the count-in ended.
        REQUIRE(st.tracks[1].clips[0].audio);
        CHECK(st.tracks[1].clips[0].audio->channels[0][0] == doctest::Approx(0.5f).epsilon(1e-4));

        // Stop during the count cancels it.
        s.record(true);
        dev.run(static_cast<int64_t>(0.5 * kRate));
        CHECK(s.state().transport.recordWaiting);
        s.stop();
        dev.run(static_cast<int64_t>(3.0 * kRate));
        CHECK_FALSE(s.state().transport.recordWaiting);
        CHECK_FALSE(s.state().transport.playing);

        // The metronome clicks on while playing, in time with the count-in.
        s.setMetronome(true);
        s.setArmed("rec", false);
        s.setMuted("rec", true);  // what was just recorded stays out of the way
        dev.input = nullptr;
        dev.clear();
        s.locateSeconds(0.0);
        dev.run(kBlock);
        dev.clear();
        s.record(true);
        dev.run(static_cast<int64_t>(3.9 * kRate));
        CHECK(findOnsets(peaks(dev.out)) == std::vector<int64_t>{0, 24000, 48000, 72000, 96000, 120000, 144000, 168000});
        s.stop();
        dev.run(kBlock);
    }

    TEST_CASE("the click can go to another output pair, at its own level, following another clock") {
        Session s;
        s.prepare(kRate, kBlock, 0, 4);
        s.addClock(90.0, 4, 4, "B");  // 32000 samples a quarter; the first clock is 120 (24000)
        // Renders `seconds` of playing on four outputs; gives each channel's samples.
        auto render = [&](double seconds) {
            std::vector<std::vector<float>> out(4);
            std::vector<float> b0(kBlock), b1(kBlock), b2(kBlock), b3(kBlock);
            float* o[4] = {b0.data(), b1.data(), b2.data(), b3.data()};
            s.locateSeconds(0.0);
            s.process(nullptr, 0, o, 4, kBlock);
            s.idle();
            s.play();
            for (int64_t done = 0; done < static_cast<int64_t>(seconds * kRate); done += kBlock) {
                s.process(nullptr, 0, o, 4, kBlock);
                s.idle();
                for (int c = 0; c < 4; ++c) out[static_cast<size_t>(c)].insert(out[static_cast<size_t>(c)].end(), o[c], o[c] + kBlock);
            }
            s.stop();
            s.process(nullptr, 0, o, 4, kBlock);
            s.idle();
            return out;
        };
        auto peak = [](const std::vector<float>& v) {
            float p = 0.0f;
            for (float x : v) p = std::max(p, std::abs(x));
            return p;
        };
        s.setMetronome(true);
        auto out = render(1.4);
        const float usual = peak(out[0]);
        CHECK(usual > 0.3f);
        CHECK(peak(out[1]) == doctest::Approx(usual));
        CHECK(peak(out[2]) == 0.0f);
        CHECK(findOnsets(peaks({out[0], out[1]})) == std::vector<int64_t>{0, 24000, 48000});

        // Outputs 3-4, 6 dB down, on the beats of clock B.
        CHECK_FALSE(s.setClick(2, 0.0, ""));        // not the left of a pair
        CHECK_FALSE(s.setClick(3, 40.0, ""));       // far too loud
        CHECK_FALSE(s.setClick(3, 0.0, "nope"));    // no such clock
        REQUIRE(s.setClick(3, -6.0, "B"));
        out = render(1.4);
        CHECK(peak(out[0]) == 0.0f);
        CHECK(peak(out[1]) == 0.0f);
        CHECK(peak(out[2]) == doctest::Approx(usual * 0.5012f).epsilon(0.01));
        CHECK(findOnsets(peaks({out[2], out[3]})) == std::vector<int64_t>{0, 32000, 64000});
        const auto t = s.state().transport;
        CHECK(t.clickOutput == 3);
        CHECK(t.clickLevelDb == doctest::Approx(-6.0));
        CHECK(t.clickClock == "B");

        // Saved with the project; a project without it clicks where it always did.
        std::string error;
        Session s2;
        s2.prepare(kRate, kBlock, 0, 4);
        REQUIRE(s2.loadJson(s.toJson(), "", error));
        CHECK(s2.state().transport.clickOutput == 3);
        CHECK(s2.state().transport.clickClock == "B");
        REQUIRE(s.setClick(1, 0.0, ""));
        CHECK(s.toJson().find("\"click\"") == std::string::npos);
        // A pair the device does not have is silent, not an error.
        REQUIRE(s.setClick(7, 0.0, ""));
        out = render(0.6);
        for (const auto& ch : out) CHECK(peak(ch) == 0.0f);
    }

    // ---- M7 tempo and meter changes

    TEST_CASE("tempo changes and ramps along a clock move the notes with them") {
        auto run = [](auto&& setup, int quarters, double seconds) {
            Session s;
            s.prepare(kRate, kBlock, 0, 2);
            loadOrFail(s, kRecordProject);
            s.setMuted("click", true);
            const std::string t = s.addTrack(TrackKind::Midi, "Keys");
            SlotSpec click;
            click.kind = "builtin";
            click.name = "click";
            s.setSlot(t, 0, click);
            std::vector<ClipNote> notes;
            for (int q = 0; q < quarters; ++q) notes.push_back({static_cast<double>(q), 0.1, 60, 0.9f});
            s.addMidiClip(t, 0.0, quarters, notes);
            setup(s);
            OfflineDevice dev{s};
            s.play();
            dev.run(static_cast<int64_t>(seconds * kRate));
            std::vector<int64_t> want;
            const auto map = s.clockMap("A");
            for (int q = 0; q < quarters; ++q)
                want.push_back(static_cast<int64_t>(std::ceil(map->secondsAt(q) * kRate - 1e-6)));
            return std::pair{findOnsets(peaks(dev.out)), want};
        };
        {
            // A step from 120 to 60 at quarter 8.
            auto [got, want] = run([](Session& s) { CHECK(s.setTempoMap("A", {{0, 120}, {8, 60}})); }, 12, 9.0);
            CHECK(want.at(8) == 192000);
            CHECK(want.at(9) == 240000);
            CHECK(got == want);
        }
        {
            // A ramp from 120 up to 240 over 8 quarters, then 240.
            auto [got, want] = run([](Session& s) { CHECK(s.setTempoMap("A", {{0, 120, true}, {8, 240}})); }, 16, 6.0);
            CHECK(got == want);
            CHECK(want.at(9) - want.at(8) == 12000);
        }
    }

    TEST_CASE("the click track follows meter changes") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        loadOrFail(s, kRecordProject);
        // One bar of 4/4, then 7/8 (beats every half quarter).
        CHECK(s.setMeterMap("A", {{0, {4, 4}}, {1, {7, 8}}}));
        OfflineDevice dev{s};
        s.play();
        dev.run(static_cast<int64_t>(3.0 * kRate));
        const auto onsets = findOnsets(peaks(dev.out));
        std::vector<int64_t> want;
        for (double q = 0; q * 24000 < 3.0 * kRate; q += q < 4 ? 1.0 : 0.5) want.push_back(static_cast<int64_t>(q * 24000));
        CHECK(onsets == want);
        // The bar after the change starts 3.5 quarters later.
        const auto map = s.clockMap("A");
        CHECK(map->barQuarter(2) == doctest::Approx(7.5));
    }

    TEST_CASE("tempo and meter changes save, open and undo") {
        const fs::path dir = tempDir("tempomap");
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        loadOrFail(s, kRecordProject);
        const std::string before = s.toJson();
        CHECK(s.setTempoMap("A", {{0, 100, true}, {16, 140}, {32, 90}}));
        CHECK(s.setMeterMap("A", {{0, {4, 4}}, {4, {5, 4}}, {6, {6, 8}}}));
        const std::string after = s.toJson();
        std::string error;
        REQUIRE(s.save((dir / "Tempo.signalbox").string(), error));
        Session o;
        o.prepare(kRate, kBlock, 0, 2);
        REQUIRE(o.open((dir / "Tempo.signalbox").string(), error));
        CHECK(nlohmann::json::parse(o.toJson())["clocks"] == nlohmann::json::parse(after)["clocks"]);
        CHECK(o.clockMap("A")->tempos() == s.clockMap("A")->tempos());
        CHECK(o.clockMap("A")->meters() == s.clockMap("A")->meters());
        s.undo();
        s.undo();
        CHECK(nlohmann::json::parse(s.toJson())["clocks"] == nlohmann::json::parse(before)["clocks"]);
        CHECK(s.clockMap("A")->constantTempo());
        s.redo();
        s.redo();
        CHECK(nlohmann::json::parse(s.toJson())["clocks"] == nlohmann::json::parse(after)["clocks"]);
    }

    TEST_CASE("front ends keep their own state in the project's ui object") {
        Session s;
        CHECK(s.uiJson() == "{}");
        CHECK_FALSE(nlohmann::json::parse(s.toJson()).contains("ui"));
        s.setUiJson(R"({"trackHeights":{"t1":120}})");
        const auto saved = s.toJson();
        CHECK(nlohmann::json::parse(saved)["ui"]["trackHeights"]["t1"] == 120);
        Session again;
        std::string error;
        REQUIRE_MESSAGE(again.loadJson(saved, {}, error), error);
        CHECK(nlohmann::json::parse(again.uiJson())["trackHeights"]["t1"] == 120);
        again.newProject();
        CHECK(again.uiJson() == "{}");
    }

    TEST_CASE("markers are kept sorted, saved with the project and undone like other edits") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        const std::string chorus = s.addMarker(32.0, "Chorus");
        const std::string a = s.addMarker(4.0);
        CHECK(s.undoLabel() == "Add marker");
        REQUIRE(s.markers().size() == 2);
        CHECK(s.markers()[0].id == a);
        CHECK(s.markers()[0].name == "A");
        CHECK(s.markers()[1].name == "Chorus");

        MarkerInfo m = s.markers()[1];
        m.seconds = 2.0;
        std::string error;
        REQUIRE(s.updateMarker(m, error));
        CHECK(s.markers()[0].id == chorus);  // moved before A
        m.name = "";
        CHECK_FALSE(s.updateMarker(m, error));

        // Saved and read back.
        const std::string saved = s.toJson();
        Session again;
        again.prepare(kRate, kBlock, 0, 2);
        REQUIRE_MESSAGE(again.loadJson(saved, {}, error), error);
        REQUIRE(again.markers().size() == 2);
        CHECK(again.markers()[0].name == "Chorus");
        CHECK(again.addMarker(1.0) == "m3");  // ids keep counting

        // Undo the move, then both adds.
        const auto gen = s.markersGeneration();
        REQUIRE(s.undo());
        CHECK(s.markersGeneration() != gen);
        CHECK(s.markers()[1].id == chorus);
        REQUIRE(s.undo());
        REQUIRE(s.undo());
        CHECK(s.markers().empty());
        REQUIRE(s.redo());
        CHECK(s.markers().size() == 1);
        CHECK(s.removeMarker(chorus));
        CHECK(s.markers().empty());
        CHECK_FALSE(s.removeMarker("nope"));
    }
}

TEST_CASE("transpose and change speed: by semitones or in the key, the whole clip or chosen notes") {
    using namespace signalbox;
    // Semitones; a note that would leave the 128 notes stays.
    std::vector<ClipNote> notes = {{0.0, 1.0, 60, 0.8f}, {1.0, 1.0, 64, 0.8f}, {2.0, 2.0, 120, 0.8f}};
    CHECK(transposeNotes(notes, {}, 12) == 2);
    CHECK(notes[0].pitch == 72);
    CHECK(notes[1].pitch == 76);
    CHECK(notes[2].pitch == 120);
    CHECK(transposeNotes(notes, {0}, -24) == 1);
    CHECK(notes[0].pitch == 48);
    CHECK(transposeNotes(notes, {}, 0) == 0);
    // In C major: steps of the scale, and a note outside it counts from the nearest inside.
    const uint16_t major = findScale("major")->mask;
    std::vector<ClipNote> line = {{0.0, 1.0, 60, 0.8f}, {1.0, 1.0, 64, 0.8f}, {2.0, 1.0, 71, 0.8f}, {3.0, 1.0, 61, 0.8f}};
    CHECK(transposeNotes(line, {}, 2, 0, major) == 4);
    CHECK(line[0].pitch == 64);  // C to E
    CHECK(line[1].pitch == 67);  // E to G
    CHECK(line[2].pitch == 74);  // B to D
    CHECK(line[3].pitch == 64);  // C sharp counts as C
    CHECK(transposeNotes(line, {}, -7, 0, major) == 4);
    CHECK(line[0].pitch == 52);  // a seven-note scale: seven steps is an octave
    // In D major the same step lands on F sharp.
    std::vector<ClipNote> d = {{0.0, 1.0, 62, 0.8f}};
    CHECK(transposeNotes(d, {}, 2, 2, major) == 1);
    CHECK(d[0].pitch == 66);

    // Speed: every note from the clip's start, chosen notes from the earliest of them.
    std::vector<ClipNote> run = {{0.0, 1.0, 60, 0.8f}, {1.0, 1.0, 62, 0.8f}, {2.0, 2.0, 64, 0.8f}};
    run[2].expression = {{1.0, NoteExpression::Bend, 2.0f}};
    CHECK(scaleNoteTimes(run, {}, 2.0) == 3);
    CHECK(run[1].start == 2.0);
    CHECK(run[1].length == 2.0);
    CHECK(run[2].start == 4.0);
    CHECK(run[2].expression[0].at == 2.0);
    CHECK(scaleNoteTimes(run, {1, 2}, 0.5) == 2);
    CHECK(run[0].start == 0.0);
    CHECK(run[1].start == 2.0);  // the phrase stays where it begins
    CHECK(run[1].length == 1.0);
    CHECK(run[2].start == 3.0);
    CHECK(scaleNoteTimes(run, {}, 1.0) == 0);
    CHECK(scaleNoteTimes(run, {}, 100.0) == 0);

    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string t = s.addTrack(TrackKind::Midi, "Keys");
    const std::string clock = s.state().tracks.back().clock;
    const std::string c = s.addMidiClip(t, 4.0, 4.0, {{0.0, 1.0, 60, 0.8f}, {1.0, 1.0, 64, 0.8f}, {2.0, 2.0, 67, 0.8f}});
    auto clip = [&] { return s.state().tracks.back().clips[0]; };
    const size_t steps = s.history().undo.size();
    CHECK(s.transposeClip(t, c, 12) == 3);
    CHECK(clip().notes[0].pitch == 72);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Transpose");
    // No key on the clock: in key is refused, and nothing is recorded.
    CHECK(s.transposeClip(t, c, 1, true) == -1);
    CHECK(s.history().undo.size() == steps + 1);
    std::string error;
    REQUIRE_MESSAGE(s.setClockKey(clock, 7, "major", error), error);  // G major
    CHECK(s.transposeClip(t, c, 1, true) == 3);
    CHECK(clip().notes[0].pitch == 74);  // C to D
    CHECK(clip().notes[1].pitch == 78);  // E to F sharp
    CHECK(clip().notes[2].pitch == 81);  // G to A
    CHECK(s.transposeClip(t, "nothing", 1) == -1);

    // A harmony in the key: a third above each note in G major (D F# A get F# A C), softer, after the old notes.
    CHECK(s.harmonizeClip(t, c, 2, true) == 3);
    REQUIRE(clip().notes.size() == 6);
    CHECK(clip().notes[0].pitch == 74);
    CHECK(clip().notes[3].pitch == 78);  // F sharp over D: a major third
    CHECK(clip().notes[4].pitch == 81);  // A over F sharp: a minor third
    CHECK(clip().notes[5].pitch == 84);  // C over A
    CHECK(clip().notes[5].start == 2.0);
    CHECK(clip().notes[5].length == 2.0);
    CHECK(clip().notes[3].velocity == doctest::Approx(0.68f));
    CHECK(s.history().undo.back() == "Add harmony");
    // Only the first note, an octave below; a second time finds the place taken.
    CHECK(s.harmonizeClip(t, c, -12, false, {0}) == 1);
    CHECK(clip().notes.back().pitch == 62);
    CHECK(s.harmonizeClip(t, c, -12, false, {0}) == 0);
    s.undo();
    s.undo();
    REQUIRE(clip().notes.size() == 3);

    // Half speed: the clip plays the same music in twice the time.
    CHECK(s.scaleClipNotes(t, c, 2.0) == 3);
    CHECK(clip().length == doctest::Approx(8.0));
    CHECK(clip().start == doctest::Approx(4.0));
    CHECK(clip().notes[2].start == doctest::Approx(4.0));
    CHECK(clip().notes[2].length == doctest::Approx(4.0));
    CHECK(s.history().undo.back() == "Change speed");
    REQUIRE(s.undo());
    CHECK(clip().length == doctest::Approx(4.0));
    CHECK(clip().notes[2].start == doctest::Approx(2.0));
    // Chosen notes: the clip grows to hold them.
    CHECK(s.scaleClipNotes(t, c, 2.0, {1, 2}) == 2);
    CHECK(clip().notes[0].start == doctest::Approx(0.0));
    CHECK(clip().notes[1].start == doctest::Approx(1.0));
    CHECK(clip().notes[2].start == doctest::Approx(3.0));
    CHECK(clip().notes[2].length == doctest::Approx(4.0));
    CHECK(clip().length == doctest::Approx(7.0));
    CHECK(s.scaleClipNotes(t, c, 0.01) == -1);
    CHECK(s.scaleClipNotes(t, c, 1.0) == 0);
}

TEST_CASE("insert, delete and duplicate time move everything after a moment, on every track, in one undo step") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string t = s.addTrack(TrackKind::Midi, "Keys");
    const std::string u = s.addTrack(TrackKind::Midi, "Bass");
    const std::string clock = s.state().tracks.back().clock;
    // 120 a minute: a quarter is half a second, so seconds 2..4 are quarters 4..8.
    const std::string first = s.addMidiClip(t, 0.0, 4.0, {{0.0, 1.0, 60, 0.8f}});
    const std::string long_ = s.addMidiClip(t, 4.0, 8.0, {{0.0, 1.0, 62, 0.8f}, {5.0, 1.0, 65, 0.8f}});
    const std::string bass = s.addMidiClip(u, 8.0, 4.0, {{0.0, 1.0, 36, 0.8f}});
    std::string error;
    REQUIRE_MESSAGE(s.setAutomation(t, "gain", {{0.0, 0.0f}, {16.0, 1.0f}}, error), error);
    REQUIRE_MESSAGE(s.setChords(clock, {{0.0, 0, "maj"}, {6.0, 7, "maj"}, {12.0, 5, "maj"}}, error), error);
    REQUIRE_MESSAGE(s.setKeyChanges(clock, {{12.0, 2, "major"}}, error), error);
    const std::string verse = s.addMarker(1.0, "Verse");
    const std::string chorus = s.addMarker(3.0, "Chorus");
    const std::string end = s.addMarker(6.0, "End");
    // The loop reaches the engine with the next block of audio.
    auto block = [&] {
        std::vector<float> l(kBlock), r(kBlock);
        float* out[2] = {l.data(), r.data()};
        s.process(nullptr, 0, out, 2, kBlock);
    };
    s.setLoop(true, 2.0, 4.0);
    block();
    auto track = [&](const std::string& id) {
        for (const auto& tr : s.state().tracks)
            if (tr.id == id) return tr;
        return TrackInfo{};
    };
    auto clockInfo = [&] { return s.state().clocks.front(); };
    auto marker = [&](const std::string& id) {
        for (const auto& m : s.markers())
            if (m.id == id) return m.seconds;
        return -1.0;
    };
    auto gainLane = [&] {
        StripInfo info;
        REQUIRE(s.stripInfo(t, info));
        for (const auto& l : info.automation)
            if (l.target == "gain") return l.points;
        return std::vector<AutomationPoint>{};
    };
    auto starts = [&](const std::string& id) {
        std::vector<double> out;
        for (const auto& c : track(id).clips) out.push_back(c.start);
        std::sort(out.begin(), out.end());
        return out;
    };
    const std::string before = s.toJson();
    const size_t steps = s.history().undo.size();

    // Insert two seconds (four quarters) at second 3 (quarter 6), inside the long clip.
    REQUIRE_MESSAGE(s.insertTime(3.0, 2.0, error), error);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Insert time");
    CHECK(starts(t) == std::vector<double>{0.0, 4.0, 10.0});  // the long clip is cut, and its right part moves
    CHECK(starts(u) == std::vector<double>{12.0});
    CHECK(marker(verse) == doctest::Approx(1.0));
    CHECK(marker(chorus) == doctest::Approx(5.0));  // a marker right where time goes in moves with what follows
    CHECK(marker(end) == doctest::Approx(8.0));
    block();
    CHECK(s.state().transport.loopStartSeconds == doctest::Approx(2.0));
    CHECK(s.state().transport.loopEndSeconds == doctest::Approx(6.0));  // the edit fell inside the loop
    CHECK(clockInfo().chords[1].quarter == doctest::Approx(10.0));
    CHECK(clockInfo().chords[2].quarter == doctest::Approx(16.0));
    CHECK(clockInfo().keyChanges[0].quarter == doctest::Approx(16.0));
    // The volume line holds its value across the gap and ends where it ended, four quarters later.
    CHECK(automationValueAt(gainLane(), 6.0) == doctest::Approx(0.375f));
    CHECK(automationValueAt(gainLane(), 9.0) == doctest::Approx(0.375f));
    CHECK(automationValueAt(gainLane(), 12.0) == doctest::Approx(0.5f).epsilon(0.01));
    CHECK(automationValueAt(gainLane(), 20.0) == doctest::Approx(1.0f));
    REQUIRE(s.undo());
    block();
    CHECK(s.toJson() == before);

    // Delete seconds 2..4 (quarters 4..8): the left part of the long clip goes, the rest closes up.
    REQUIRE_MESSAGE(s.deleteTime(2.0, 4.0, error), error);
    CHECK(s.history().undo.back() == "Delete time");
    CHECK(starts(t) == std::vector<double>{0.0, 4.0});
    CHECK(track(t).clips.back().offset == doctest::Approx(4.0));  // what is left of the long clip starts four quarters in
    CHECK(track(t).clips.back().length == doctest::Approx(4.0));
    CHECK(starts(u) == std::vector<double>{4.0});
    CHECK(marker(verse) == doctest::Approx(1.0));
    CHECK(marker(chorus) == -1.0);  // a marker inside the cut goes with it
    CHECK(marker(end) == doctest::Approx(4.0));
    block();
    CHECK_FALSE(s.state().transport.loopEndSeconds > s.state().transport.loopStartSeconds);  // the loop was the cut
    REQUIRE(clockInfo().chords.size() == 3);
    CHECK(clockInfo().chords[1].quarter == doctest::Approx(4.0));  // G held at the end of the cut, so it holds after it
    CHECK(clockInfo().chords[1].root == 7);
    CHECK(clockInfo().chords[2].quarter == doctest::Approx(8.0));
    CHECK(clockInfo().keyChanges[0].quarter == doctest::Approx(8.0));
    CHECK(automationValueAt(gainLane(), 3.9) == doctest::Approx(0.24375f).epsilon(0.01));
    CHECK(automationValueAt(gainLane(), 4.0) == doctest::Approx(0.5f).epsilon(0.01));
    CHECK(automationValueAt(gainLane(), 12.0) == doctest::Approx(1.0f));
    REQUIRE(s.undo());
    block();
    CHECK(s.toJson() == before);

    // Duplicate seconds 2..4 (quarters 4..8: the first half of the long clip, where C turns to G).
    REQUIRE_MESSAGE(s.duplicateTime(2.0, 4.0, error), error);
    CHECK(s.history().undo.back() == "Duplicate time");
    CHECK(starts(t) == std::vector<double>{0.0, 4.0, 8.0, 12.0});  // first, half, its copy, the other half
    {
        std::set<std::string> ids;
        for (const auto& c : track(t).clips) ids.insert(c.id);
        CHECK(ids.size() == 4);
    }
    CHECK(starts(u) == std::vector<double>{12.0});
    CHECK(marker(verse) == doctest::Approx(1.0));
    CHECK(marker(chorus) == doctest::Approx(3.0));  // markers are not copied, and those inside stay
    CHECK(marker(end) == doctest::Approx(8.0));
    block();
    CHECK(s.state().transport.loopStartSeconds == doctest::Approx(2.0));  // the loop stays on the original
    CHECK(s.state().transport.loopEndSeconds == doctest::Approx(4.0));
    CHECK(automationValueAt(gainLane(), 6.0) == doctest::Approx(0.375f));
    CHECK(automationValueAt(gainLane(), 10.0) == doctest::Approx(0.375f).epsilon(0.01));  // the copy of quarter 6
    CHECK(automationValueAt(gainLane(), 12.0) == doctest::Approx(0.5f).epsilon(0.01));
    CHECK(automationValueAt(gainLane(), 20.0) == doctest::Approx(1.0f));
    // C, G at 6, then the copy: C again at 8, G at 10, and F four quarters later than it was.
    REQUIRE(clockInfo().chords.size() == 5);
    CHECK(clockInfo().chords[2].quarter == doctest::Approx(8.0));
    CHECK(clockInfo().chords[2].root == 0);
    CHECK(clockInfo().chords[3].quarter == doctest::Approx(10.0));
    CHECK(clockInfo().chords[3].root == 7);
    CHECK(clockInfo().chords[4].quarter == doctest::Approx(16.0));
    CHECK(clockInfo().keyChanges[0].quarter == doctest::Approx(16.0));
    REQUIRE(s.undo());
    block();
    CHECK(s.toJson() == before);

    // Nonsense is refused and records nothing.
    CHECK_FALSE(s.insertTime(1.0, 0.0, error));
    CHECK_FALSE(s.deleteTime(3.0, 2.0, error));
    CHECK_FALSE(s.duplicateTime(-1.0, 2.0, error));
    CHECK(s.history().undo.size() == steps);
}

TEST_CASE("reverse and invert and velocity tools: the whole clip or chosen notes in one undo step") {
    using namespace signalbox;
    std::vector<ClipNote> notes = {{0.0, 1.0, 60, 0.8f}, {1.0, 1.0, 64, 0.8f}, {2.0, 2.0, 67, 0.8f}};
    notes[2].expression = {{0.5, NoteExpression::Bend, 2.0f}};
    // Backwards within the four quarters they cover: the long last note comes first.
    CHECK(mirrorNotes(notes, {}, NoteMirror::Time) == 3);
    CHECK(notes[0].start == doctest::Approx(3.0));
    CHECK(notes[1].start == doctest::Approx(2.0));
    CHECK(notes[2].start == doctest::Approx(0.0));
    CHECK(notes[2].length == doctest::Approx(2.0));
    CHECK(notes[2].expression[0].at == doctest::Approx(1.5));
    CHECK(mirrorNotes(notes, {}, NoteMirror::Time) == 3);  // and back again
    CHECK(notes[0].start == doctest::Approx(0.0));
    CHECK(notes[2].start == doctest::Approx(2.0));
    CHECK(notes[2].expression[0].at == doctest::Approx(0.5));
    // Two chosen notes swap places and leave the third alone.
    CHECK(mirrorNotes(notes, {0, 1}, NoteMirror::Time) == 2);
    CHECK(notes[0].start == doctest::Approx(1.0));
    CHECK(notes[1].start == doctest::Approx(0.0));
    CHECK(notes[2].start == doctest::Approx(2.0));
    // Upside down around the middle of 60 and 67: the ends swap, 64 becomes 63.
    CHECK(mirrorNotes(notes, {}, NoteMirror::Pitch) == 3);
    CHECK(notes[0].pitch == 67);
    CHECK(notes[1].pitch == 63);
    CHECK(notes[2].pitch == 60);
    std::vector<ClipNote> one = {{0.0, 1.0, 60, 0.8f}};
    CHECK(mirrorNotes(one, {}, NoteMirror::Pitch) == 0);
    CHECK(mirrorNotes(one, {}, NoteMirror::Time) == 0);

    // Velocities: scale and offset, kept in range.
    std::vector<ClipNote> v = {{0.0, 1.0, 60, 0.5f}, {1.0, 1.0, 62, 0.9f}, {3.0, 1.0, 64, 0.2f}};
    CHECK(changeNoteVelocities(v, {}, {1.5, 0.0}) == 3);
    CHECK(v[0].velocity == doctest::Approx(0.75f));
    CHECK(v[1].velocity == doctest::Approx(1.0f));
    CHECK(v[2].velocity == doctest::Approx(0.3f));
    CHECK(changeNoteVelocities(v, {2}, {1.0, -0.5}) == 1);
    CHECK(v[2].velocity == doctest::Approx(0.01f));
    CHECK(changeNoteVelocities(v, {}, {1.0, 0.0}) == 0);
    // A ramp follows where the notes start, not how many there are.
    CHECK(changeNoteVelocities(v, {}, {1.0, 0.0, 0.2, 0.8}) == 3);
    CHECK(v[0].velocity == doctest::Approx(0.2f));
    CHECK(v[1].velocity == doctest::Approx(0.4f));
    CHECK(v[2].velocity == doctest::Approx(0.8f));
    CHECK(changeNoteVelocities(v, {}, {1.0, 0.0, 0.6, 0.6}) == 3);
    CHECK(v[1].velocity == doctest::Approx(0.6f));

    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string t = s.addTrack(TrackKind::Midi, "Keys");
    const std::string c = s.addMidiClip(t, 0.0, 4.0, {{0.0, 1.0, 60, 0.8f}, {1.0, 1.0, 64, 0.8f}, {2.0, 2.0, 67, 0.8f}});
    auto clip = [&] { return s.state().tracks.back().clips[0]; };
    const size_t steps = s.history().undo.size();
    CHECK(s.mirrorClip(t, c, NoteMirror::Time) == 3);
    CHECK(s.history().undo.back() == "Reverse");
    CHECK(clip().notes[2].start == doctest::Approx(0.0));
    CHECK(s.mirrorClip(t, c, NoteMirror::Pitch) == 3);
    CHECK(s.history().undo.back() == "Invert");
    CHECK(clip().notes[0].pitch == 67);
    VelocityChange softer;
    softer.scale = 0.5;
    CHECK(s.changeClipVelocities(t, c, softer, {0}) == 1);
    CHECK(s.history().undo.back() == "Velocity");
    CHECK(clip().notes[0].velocity == doctest::Approx(0.4f));
    CHECK(clip().notes[1].velocity == doctest::Approx(0.8f));
    CHECK(s.history().undo.size() == steps + 3);
    // Nothing to change: no undo step. No such clip: -1.
    CHECK(s.changeClipVelocities(t, c, VelocityChange{}) == 0);
    CHECK(s.history().undo.size() == steps + 3);
    CHECK(s.mirrorClip(t, "nothing", NoteMirror::Time) == -1);
    REQUIRE(s.undo());
    REQUIRE(s.undo());
    REQUIRE(s.undo());
    CHECK(clip().notes[0].start == doctest::Approx(0.0));
    CHECK(clip().notes[0].pitch == 60);
    CHECK(clip().notes[0].velocity == doctest::Approx(0.8f));
}

TEST_CASE("chords to a clip: the chord lane as block chords or a bass line or an arpeggio") {
    using namespace signalbox;
    // C for two bars, then F/A, a bar with no chord, then G7.
    std::vector<ChordPoint> chords = {{0.0, 0, "maj"}, {8.0, 5, "maj", 9}, {12.0, 0, "none"}, {16.0, 7, "7"}};
    auto block = notesFromChords(chords, 0.0, 20.0, ChordPart::Chords);
    // C is played at each of its two bars; every tone sits from F3 (53) up to E4 (64).
    REQUIRE(block.size() == 3 + 3 + 3 + 4);
    for (const auto& n : block) {
        CHECK(n.pitch >= 53);
        CHECK(n.pitch <= 64);
    }
    auto pitchesAt = [](const std::vector<ClipNote>& notes, double at) {
        std::vector<int> out;
        for (const auto& n : notes)
            if (std::abs(n.start - at) < 1e-9) out.push_back(n.pitch);
        std::sort(out.begin(), out.end());
        return out;
    };
    CHECK(pitchesAt(block, 0.0) == std::vector<int>{55, 60, 64});  // G3 C4 E4
    CHECK(pitchesAt(block, 4.0) == std::vector<int>{55, 60, 64});
    CHECK(pitchesAt(block, 8.0) == std::vector<int>{53, 57, 60});  // F3 A3 C4: two tones stay near
    CHECK(pitchesAt(block, 12.0).empty());                         // no chord
    CHECK(pitchesAt(block, 16.0) == std::vector<int>{53, 55, 59, 62});
    CHECK(block[0].length < 4.0);  // a breath before the next
    CHECK(block[0].length > 3.5);

    auto bass = notesFromChords(chords, 0.0, 20.0, ChordPart::Bass);
    REQUIRE(bass.size() == 4);
    CHECK(bass[0].pitch == 36);  // C2
    CHECK(bass[2].pitch == 33);  // the A under F/A
    CHECK(bass[3].pitch == 31);  // G1
    CHECK(bass[3].start == 16.0);

    // The rhythm parts over the first bar of C: a stab on each quarter, the offbeats between them,
    // the bass note in eighths, and root and fifth turn about.
    auto stabs = notesFromChords(chords, 0.0, 4.0, ChordPart::Stabs);
    REQUIRE(stabs.size() == 12);
    CHECK(stabs[3].start == doctest::Approx(1.0));
    CHECK(stabs[0].length == doctest::Approx(0.5));
    auto off = notesFromChords(chords, 0.0, 4.0, ChordPart::Offbeat);
    REQUIRE(off.size() == 12);
    CHECK(off[0].start == doctest::Approx(0.5));
    CHECK(off[11].start == doctest::Approx(3.5));
    auto eighths = notesFromChords(chords, 0.0, 4.0, ChordPart::BassEighths);
    REQUIRE(eighths.size() == 8);
    CHECK(eighths[7].pitch == 36);
    CHECK(eighths[7].start == doctest::Approx(3.5));
    auto fifths = notesFromChords(chords, 0.0, 4.0, ChordPart::BassFifths);
    REQUIRE(fifths.size() == 4);
    CHECK(fifths[0].pitch == 36);
    CHECK(fifths[1].pitch == 43);  // G above the C
    CHECK(fifths[2].pitch == 36);
    CHECK(fifths[3].pitch == 43);
    // A walk: up the chord in quarters, and on the last quarter a semitone from the next bass note.
    const std::vector<ChordPoint> two = {{0.0, 0, "maj", -1}, {4.0, 5, "7", -1}, {8.0, 5, "7", 9}, {12.0, 0, "none", -1}};
    auto walk = notesFromChords(two, 0.0, 12.0, ChordPart::BassWalk);
    REQUIRE(walk.size() == 12);
    CHECK(walk[0].pitch == 36);  // C
    CHECK(walk[1].pitch == 40);  // E
    CHECK(walk[2].pitch == 43);  // G
    CHECK(walk[3].pitch == 30);  // F#, a semitone above the low F that follows
    CHECK(walk[4].pitch == 29);  // F1
    CHECK(walk[5].pitch == 33);  // A
    CHECK(walk[6].pitch == 36);  // C
    CHECK(walk[7].pitch == 34);  // A# above the A that follows (F7/A)
    CHECK(walk[8].pitch == 33);  // the A under F7/A
    CHECK(walk[9].pitch == 36);   // then the chord's other tones above it: C, D#, F
    CHECK(walk[10].pitch == 39);
    CHECK(walk[11].pitch == 41);  // nothing follows: the walk goes on up the chord
    CHECK(walk[11].start == doctest::Approx(11.0));

    // A melody sketch: long notes on chord tones, short ones through the key, a rest on the root.
    {
        const std::vector<ChordPoint> song = {{0.0, 0, "maj", -1}, {4.0, 5, "maj", -1}, {8.0, 7, "maj", -1}, {12.0, 0, "maj", -1}};
        const uint16_t major = findScale("major")->mask;
        const auto tune = notesFromChords(song, 0.0, 16.0, ChordPart::Melody, 4.0, 0, major);
        REQUIRE(tune.size() == 15);
        CHECK(tune[0].pitch == 72);
        CHECK(tune[0].start == 0.0);
        const int roots[] = {0, 5, 7, 0};
        const uint16_t triad = findChord("maj")->mask;
        for (const auto& n : tune) {
            CHECK(n.pitch >= 64);
            CHECK(n.pitch <= 84);
            CHECK((major & (1u << (n.pitch % 12))) != 0);
            CHECK(n.start + n.length <= 16.0 + 1e-9);
            const int root = roots[static_cast<int>(n.start / 4.0)];
            if (n.velocity > 0.75f) CHECK((triad & (1u << ((n.pitch - root + 120) % 12))) != 0);
        }
        CHECK(tune.back().pitch % 12 == 0);
        CHECK(tune.back().start == doctest::Approx(14.0));
        bool moves = false;
        for (size_t k = 1; k < tune.size(); ++k) moves = moves || tune[k].pitch != tune[k - 1].pitch;
        CHECK(moves);
        const auto again = notesFromChords(song, 0.0, 16.0, ChordPart::Melody, 4.0, 0, major);
        REQUIRE(again.size() == tune.size());
        for (size_t k = 0; k < tune.size(); ++k) CHECK(again[k].pitch == tune[k].pitch);
        // Seven variations: each another tune, all with the same care (in range, in the key, chord tones on the
        // long notes, resting on the root), and each the same when asked for again.
        std::vector<std::vector<int>> tunes = {{}};
        for (const auto& n : tune) tunes[0].push_back(n.pitch * 1000 + static_cast<int>(n.start * 8.0));
        for (int v = 1; v < 8; ++v) {
            CAPTURE(v);
            const auto other = notesFromChords(song, 0.0, 16.0, ChordPart::Melody, 4.0, 0, major, v);
            REQUIRE(other.size() >= 12);
            std::vector<int> shape;
            for (const auto& n : other) {
                shape.push_back(n.pitch * 1000 + static_cast<int>(n.start * 8.0));
                CHECK(n.pitch >= 64);
                CHECK(n.pitch <= 84);
                CHECK((major & (1u << (n.pitch % 12))) != 0);
                const int root = roots[static_cast<int>(n.start / 4.0)];
                if (n.velocity > 0.75f) CHECK((triad & (1u << ((n.pitch - root + 120) % 12))) != 0);
            }
            CHECK(other.back().pitch % 12 == 0);
            for (const auto& seen : tunes) CHECK(shape != seen);
            tunes.push_back(shape);
            const auto same = notesFromChords(song, 0.0, 16.0, ChordPart::Melody, 4.0, 0, major, v);
            REQUIRE(same.size() == other.size());
            for (size_t k = 0; k < same.size(); ++k) CHECK(same[k].pitch == other[k].pitch);
        }
        // 8 to 15 are the solos: the same eight in eighth notes, every note in the key and on the eighth grid, at most
        // to the E two octaves above the tune's bottom; past 15 it wraps round.
        CHECK(notesFromChords(song, 0.0, 16.0, ChordPart::Melody, 4.0, 0, major, 16)[1].pitch == tune[1].pitch);
        for (int v = 8; v < 16; ++v) {
            const auto solo = notesFromChords(song, 0.0, 16.0, ChordPart::Melody, 4.0, 0, major, v);
            CHECK(solo.size() > tune.size() + 6);
            for (const auto& n : solo) {
                CHECK((major & (1u << (n.pitch % 12))) != 0);
                CHECK(std::abs(n.start * 2.0 - std::round(n.start * 2.0)) < 1e-9);
                CHECK(n.pitch >= 64);
                CHECK(n.pitch <= 88);
                CHECK(n.start + n.length <= 16.0 + 1e-9);
            }
        }
        {
            // In 12/8 a solo fills each bar with eighths and dotted beats.
            const auto solo = notesFromChords(song, 0.0, 24.0, ChordPart::Melody, 6.0, 0, major, 8, 1.5);
            const auto plain = notesFromChords(song, 0.0, 24.0, ChordPart::Melody, 6.0, 0, major, 0, 1.5);
            CHECK(solo.size() > plain.size());
            for (const auto& n : solo) CHECK(std::abs(n.start * 2.0 - std::round(n.start * 2.0)) < 1e-9);
        }
        // Without a key every note is a tone of its chord.
        for (const auto& n : notesFromChords(song, 0.0, 16.0, ChordPart::Melody)) {
            const int root = roots[static_cast<int>(n.start / 4.0)];
            CHECK((triad & (1u << ((n.pitch - root + 120) % 12))) != 0);
        }
        // From the middle of a bar: nothing before `from`, starts counted from it.
        const auto late = notesFromChords(song, 2.0, 8.0, ChordPart::Melody, 4.0, 0, major);
        REQUIRE(!late.empty());
        CHECK(late[0].start == 0.0);
        // In dotted beats (6/8: a bar of three quarters, a beat of one and a half) no note is held
        // across a beat it did not start on, a strong note lands on every beat that has one, and the
        // phrase still rests on the root.
        const std::vector<ChordPoint> six = {{0.0, 0, "maj", -1}, {3.0, 5, "maj", -1}, {6.0, 7, "maj", -1}, {9.0, 0, "maj", -1}};
        for (int v = 0; v < 8; ++v) {
            CAPTURE(v);
            const auto jig = notesFromChords(six, 0.0, 12.0, ChordPart::Melody, 3.0, 0, major, v, 1.5);
            REQUIRE(jig.size() >= 11);
            int onBeats = 0;
            for (const auto& n : jig) {
                const double beatAt = std::floor(n.start / 1.5 + 1e-9) * 1.5;
                CHECK(n.start + n.length <= beatAt + (n.start - beatAt < 1e-9 ? 3.0 : 1.5) + 1e-9);
                if (n.start - beatAt < 1e-9) ++onBeats;
                CHECK((major & (1u << (n.pitch % 12))) != 0);
            }
            CHECK(onBeats == 8);
            CHECK(jig.back().pitch % 12 == 0);
            CHECK(jig.back().start == doctest::Approx(10.5));
        }
        // 12/8: the bar's second half is written too, and the phrase ends on one long note.
        const std::vector<ChordPoint> blues = {{0.0, 0, "maj", -1}, {6.0, 5, "maj", -1}, {12.0, 7, "maj", -1}, {18.0, 0, "maj", -1}};
        const auto slow = notesFromChords(blues, 0.0, 24.0, ChordPart::Melody, 6.0, 0, major, 0, 1.5);
        int second = 0;
        for (const auto& n : slow)
            if (std::fmod(n.start, 6.0) >= 3.0 - 1e-9) ++second;
        CHECK(second >= 7);
        CHECK(slow.back().start == doctest::Approx(21.0));
        CHECK(slow.back().length == doctest::Approx(3.0 - 0.0625));
        CHECK(slow.back().pitch % 12 == 0);
        // The rhythm parts in dotted beats: stabs and the bass with its fifth on the beats, the offbeat
        // chords and the bass's upper octave on the two eighths after each, a walk that steps on the beats.
        const std::vector<ChordPoint> two = {{0.0, 0, "maj", -1}, {3.0, 5, "maj", -1}};
        const auto on = [](const std::vector<ClipNote>& notes) {
            std::vector<int> at;
            for (const auto& n : notes) {
                const int eighth = static_cast<int>(std::lround(n.start * 2.0));
                if (at.empty() || at.back() != eighth) at.push_back(eighth);
            }
            return at;
        };
        CHECK(on(notesFromChords(two, 0.0, 6.0, ChordPart::Stabs, 3.0, 0, 0, 0, 1.5)) == std::vector<int>{0, 3, 6, 9});
        CHECK(on(notesFromChords(two, 0.0, 6.0, ChordPart::Offbeat, 3.0, 0, 0, 0, 1.5)) == std::vector<int>{1, 2, 4, 5, 7, 8, 10, 11});
        const auto fifths = notesFromChords(two, 0.0, 6.0, ChordPart::BassFifths, 3.0, 0, 0, 0, 1.5);
        REQUIRE(fifths.size() == 4);
        CHECK(fifths[1].start == doctest::Approx(1.5));
        CHECK((fifths[1].pitch - fifths[0].pitch) == 7);
        const auto octaves = notesFromChords(two, 0.0, 3.0, ChordPart::BassOctaves, 3.0, 0, 0, 0, 1.5);
        REQUIRE(octaves.size() == 6);
        for (size_t k = 0; k < 6; ++k) CHECK(octaves[k].pitch - octaves[0].pitch == (k % 3 == 0 ? 0 : 12));
        const auto steps = notesFromChords(two, 0.0, 6.0, ChordPart::BassWalk, 3.0, 0, 0, 0, 1.5);
        REQUIRE(steps.size() == 4);
        CHECK(steps[1].start == doctest::Approx(1.5));
        CHECK(std::abs(steps[1].pitch - steps[2].pitch) == 1);  // a semitone from the F that follows
        CHECK(on(notesFromChords(two, 0.0, 3.0, ChordPart::Strum, 3.0, 0, 0, 0, 1.5)) == std::vector<int>{0, 2, 3, 5});
        // In four nothing changes.
        CHECK(on(notesFromChords(two, 0.0, 3.0, ChordPart::Stabs, 3.0)) == std::vector<int>{0, 2, 4});
        // A bar of five quarters is filled past its fourth.
        bool fifth = false;
        for (const auto& n : notesFromChords(song, 0.0, 10.0, ChordPart::Melody, 5.0, 0, major)) fifth = fifth || std::fmod(n.start, 5.0) >= 4.0 - 1e-9;
        CHECK(fifth);
    }

    // An arpeggio from the middle of the first chord: starts are counted from `from`.
    auto arp = notesFromChords(chords, 2.0, 4.0, ChordPart::Arpeggio);
    REQUIRE(arp.size() == 4);
    CHECK(arp[0].start == 0.0);
    CHECK(arp[0].pitch == 60);
    CHECK(arp[1].pitch == 64);
    CHECK(arp[2].pitch == 67);
    CHECK(arp[3].pitch == 60);
    CHECK(arp[3].start == doctest::Approx(1.5));
    CHECK(notesFromChords(chords, 4.0, 4.0, ChordPart::Chords).empty());
    CHECK(notesFromChords({}, 0.0, 8.0, ChordPart::Chords).empty());

    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string t = s.addTrack(TrackKind::Midi, "Keys");
    const std::string audio = s.addTrack(TrackKind::Audio, "Voice");
    const std::string clock = s.state().tracks.back().clock;
    std::string error;
    // No chords yet.
    CHECK(s.clipFromChords(t, ChordPart::Chords, -1.0, -1.0, error).empty());
    CHECK_FALSE(error.empty());
    REQUIRE_MESSAGE(s.setChords(clock, chords, error), error);
    const size_t steps = s.history().undo.size();
    auto track = [&] {
        for (const auto& tr : s.state().tracks)
            if (tr.id == t) return tr;
        return TrackInfo{};
    };
    // Every chord, to the end of the bar the last one starts in.
    const std::string id = s.clipFromChords(t, ChordPart::Chords, -1.0, -1.0, error);
    REQUIRE_MESSAGE(!id.empty(), error);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Chords to clip");
    REQUIRE(track().clips.size() == 1);
    CHECK(track().clips[0].name == "Chords");
    CHECK(track().clips[0].start == 0.0);
    CHECK(track().clips[0].length == doctest::Approx(20.0));
    CHECK(track().clips[0].notes.size() == 13);
    REQUIRE(s.undo());
    CHECK(track().clips.empty());
    // A stretch of it, as a bass line.
    const std::string low = s.clipFromChords(t, ChordPart::Bass, 8.0, 12.0, error);
    REQUIRE_MESSAGE(!low.empty(), error);
    CHECK(track().clips[0].name == "Bass line");
    CHECK(track().clips[0].start == 8.0);
    CHECK(track().clips[0].length == doctest::Approx(4.0));
    REQUIRE(track().clips[0].notes.size() == 1);
    CHECK(track().clips[0].notes[0].pitch == 33);
    // Refused: an audio track, a stretch where no chord sounds.
    CHECK(s.clipFromChords(audio, ChordPart::Chords, -1.0, -1.0, error).empty());
    CHECK(s.clipFromChords(t, ChordPart::Chords, 12.0, 16.0, error).empty());
    CHECK(s.clipFromChords("nothing", ChordPart::Chords, -1.0, -1.0, error).empty());
}

TEST_CASE("legato and humanize: note tools that edit a clip in one undo step") {
    std::vector<ClipNote> line = {{0.0, 0.25, 60, 0.8f}, {1.0, 3.0, 64, 0.8f}, {1.0, 0.1, 67, 0.8f}, {2.5, 0.25, 62, 0.8f}};
    CHECK(legatoNotes(line) == 3);
    CHECK(line[0].length == 1.0);
    CHECK(line[1].length == 1.5);  // both notes of the chord reach the next start
    CHECK(line[2].length == 1.5);
    CHECK(line[3].length == 0.25);  // the last keeps its length
    CHECK(legatoNotes(line) == 0);

    std::vector<ClipNote> a = {{0.0, 1.0, 60, 0.8f}, {1.0, 1.0, 62, 0.8f}, {2.0, 1.0, 64, 1.0f}}, b = a, c = a;
    CHECK(humanizeNotes(a, {}, 0.05, 0.1f, 42) == 3);
    humanizeNotes(b, {}, 0.05, 0.1f, 42);
    humanizeNotes(c, {}, 0.05, 0.1f, 43);
    bool sameAsB = true, sameAsC = true;
    for (size_t i = 0; i < a.size(); ++i) {
        sameAsB = sameAsB && a[i].start == b[i].start && a[i].velocity == b[i].velocity;
        sameAsC = sameAsC && a[i].start == c[i].start && a[i].velocity == c[i].velocity;
    }
    CHECK(sameAsB);        // the same seed, the same notes
    CHECK_FALSE(sameAsC);  // another seed, other notes
    CHECK(a[0].start >= 0.0);
    for (size_t i = 0; i < a.size(); ++i) {
        CHECK(std::abs(a[i].start - static_cast<double>(i)) <= 0.05 + 1e-9);
        CHECK(a[i].velocity <= 1.0f);
        CHECK(a[i].length == 1.0);
    }
    CHECK(humanizeNotes(a, {1}, 0.0, 0.0f, 1) == 0);

    Session s;
    s.prepare(48000.0, 256, 0, 2);
    std::string track;
    for (const auto& t : s.state().tracks)
        if (t.kind == "midi") track = t.id;
    REQUIRE(!track.empty());
    const std::string clip = s.addMidiClip(track, 0.0, 4.0, {{0.0, 0.25, 60, 0.8f}, {1.0, 0.25, 64, 0.8f}});
    REQUIRE(!clip.empty());
    CHECK(s.legatoClip(track, clip) == 1);
    CHECK(s.legatoClip(track, clip) == 0);
    CHECK(s.humanizeClip(track, clip, 0.02, 0.08f, 5) == 2);
    CHECK(s.humanizeClip(track, clip, -1.0, 0.08f, 5) == -1);
    CHECK(s.legatoClip(track, "nope") == -1);
    REQUIRE(s.undo());  // the humanize
    REQUIRE(s.undo());  // the legato
    bool found = false;
    for (const auto& t : s.state().tracks)
        for (const auto& c2 : t.clips)
            if (c2.id == clip) {
                found = true;
                CHECK(c2.notes.at(0).length == 0.25);
                CHECK(c2.notes.at(0).start == 0.0);
            }
    CHECK(found);
}

TEST_CASE("strum: the notes of a chord start one after another and end together") {
    // A C major chord (written out of order), a single note, and a very short chord.
    std::vector<ClipNote> notes = {{0.0, 2.0, 64, 0.8f}, {0.0, 2.0, 60, 0.8f}, {0.0, 2.0, 67, 0.8f}, {2.0, 1.0, 72, 0.8f},
                                   {3.0, 0.1, 60, 0.8f}, {3.0, 0.1, 64, 0.8f}, {3.0, 0.1, 67, 0.8f}};
    CHECK(strumNotes(notes) == 4);
    CHECK(notes[1].start == 0.0);  // the lowest leads
    CHECK(notes[0].start == doctest::Approx(0.0625));
    CHECK(notes[2].start == doctest::Approx(0.125));
    for (int i : {0, 1, 2}) CHECK(notes[static_cast<size_t>(i)].start + notes[static_cast<size_t>(i)].length == doctest::Approx(2.0));
    CHECK(notes[3].start == 2.0);  // not a chord
    // The short chord is strummed as far as it has room: every note keeps a step's worth... or all it had.
    CHECK(notes[5].start == doctest::Approx(3.0375));
    CHECK(notes[6].start == doctest::Approx(3.0375));
    CHECK(notes[6].length == doctest::Approx(0.0625));
    // Downward the highest leads; only the chosen notes are a chord.
    std::vector<ClipNote> down = {{0.0, 1.0, 60, 0.8f}, {0.0, 1.0, 64, 0.8f}, {0.0, 1.0, 67, 0.8f}};
    CHECK(strumNotes(down, {0, 2}, 0.25, true) == 1);
    CHECK(down[2].start == 0.0);
    CHECK(down[0].start == 0.25);
    CHECK(down[1].start == 0.0);
    CHECK(strumNotes(down, {}, 0.0) == 0);
}

TEST_CASE("glide: each note bends into the pitch of the note that follows it") {
    // A line: C for a beat, E for a beat, then G a whole bar later; and a chord tone under the E.
    std::vector<ClipNote> notes = {{0.0, 1.0, 60, 0.8f}, {1.0, 1.0, 64, 0.8f}, {1.0, 1.0, 55, 0.8f}, {6.0, 1.0, 67, 0.8f}};
    notes[0].expression = {{0.5, NoteExpression::Pressure, 0.7f}, {0.2, NoteExpression::Bend, 3.0f}};
    CHECK(glideNotes(notes) == 1);
    // The C slides up four semitones to the E (the nearer of the two that start next) over its last sixteenth,
    // its old bend is replaced and its pressure kept.
    REQUIRE(notes[0].expression.size() == 3);
    CHECK(notes[0].expression[0] == NoteExpression{0.5, NoteExpression::Pressure, 0.7f});
    CHECK(notes[0].expression[1] == NoteExpression{0.75, NoteExpression::Bend, 0.0f});
    CHECK(notes[0].expression[2] == NoteExpression{1.0, NoteExpression::Bend, 4.0f});
    // Nothing follows the E and the low G closely enough, and nothing follows the last note at all.
    CHECK(notes[1].expression.empty());
    CHECK(notes[3].expression.empty());
    // Again changes nothing; on chosen notes only those are looked at.
    CHECK(glideNotes(notes) == 0);
    std::vector<ClipNote> pair = {{0.0, 0.25, 60, 0.8f}, {0.25, 0.25, 62, 0.8f}, {0.5, 0.5, 48, 0.8f}};
    CHECK(glideNotes(pair, {1, 2}) == 1);
    CHECK(pair[0].expression.empty());
    // A short note glides over its second half at most.
    REQUIRE(pair[1].expression.size() == 2);
    CHECK(pair[1].expression[0].at == doctest::Approx(0.125));
    CHECK(pair[1].expression[1].value == -14.0f);
}

TEST_CASE("quantize: notes move to the timeline's grid, by strength, with swing, in one undo step") {
    using namespace signalbox;
    // The plain function.
    std::vector<ClipNote> notes = {{0.06, 0.5, 60, 0.8f}, {0.27, 0.2, 62, 0.8f}, {0.99, 0.48, 64, 0.8f}, {1.5, 0.5, 65, 0.8f}};
    QuantizeOptions o;
    o.grid = 0.25;
    auto a = notes;
    CHECK(quantizeNotes(a, o) == 3);  // the last one was on the grid already
    CHECK(a[0].start == doctest::Approx(0.0));
    CHECK(a[1].start == doctest::Approx(0.25));
    CHECK(a[2].start == doctest::Approx(1.0));
    CHECK(a[0].length == doctest::Approx(0.5));  // lengths stay unless ends is set

    auto half = notes;
    o.strength = 0.5;
    quantizeNotes(half, o);
    CHECK(half[0].start == doctest::Approx(0.03));
    CHECK(half[2].start == doctest::Approx(0.995));

    auto ends = notes;
    o.strength = 1.0;
    o.ends = true;
    quantizeNotes(ends, o);
    CHECK(ends[1].length == doctest::Approx(0.25));  // 0.47 -> 0.5, from 0.25
    CHECK(ends[2].length == doctest::Approx(0.5));

    auto only = notes;
    o.ends = false;
    CHECK(quantizeNotes(only, o, {2, 2, 99}) == 1);
    CHECK(only[0].start == doctest::Approx(0.06));
    CHECK(only[2].start == doctest::Approx(1.0));

    // Swing: every second eighth sits a third of a step late (the triplet).
    QuantizeOptions sw;
    sw.grid = 0.5;
    sw.swing = 1.0 / 3.0;
    CHECK(quantizeTarget(0.55, sw) == doctest::Approx(0.5 + 0.5 / 3.0));
    CHECK(quantizeTarget(0.95, sw) == doctest::Approx(1.0));
    CHECK(quantizeTarget(0.1, sw) == doctest::Approx(0.0));

    // In a session: a clip that starts off the grid lands on the timeline's grid.
    Session s;
    const std::string clip = s.addMidiClip("t2", 0.1, 4.0, {{0.0, 0.5, 60, 0.8f}, {1.0, 0.5, 62, 0.8f}});
    REQUIRE(!clip.empty());
    QuantizeOptions q;
    q.grid = 0.5;
    CHECK(s.quantizeClip("t2", clip, q) == 1);
    CHECK(s.undoLabel() == "Quantize");
    auto notesOf = [&] {
        for (const auto& t : s.state().tracks)
            if (t.id == "t2")
                for (const auto& c : t.clips)
                    if (c.id == clip) return c.notes;
        return std::vector<ClipNote>{};
    };
    // Timeline 0.1 -> 0 is before the clip, so the first note goes to the next line it can reach.
    CHECK(notesOf()[1].start == doctest::Approx(0.9));   // timeline 1.0
    CHECK(notesOf()[0].start == doctest::Approx(0.0));   // would be -0.1: held at the clip start
    CHECK(s.quantizeClip("t2", clip, q) == 0);  // already there: no second undo step
    s.undo();
    CHECK(s.undoLabel() != "Quantize");
    CHECK(notesOf()[1].start == doctest::Approx(1.0));
    CHECK(s.quantizeClip("t1", "nope", q) == -1);
    q.grid = 0.0;
    CHECK(s.quantizeClip("t2", clip, q) == -1);
}

TEST_CASE("undo history: steps are listed by name and several can be undone or redone at once") {
    using namespace signalbox;
    Session s;
    CHECK(s.history().undo.empty());
    const std::string a = s.addMidiClip("t2", 0.0, 4.0);
    const std::string b = s.addMidiClip("t2", 4.0, 4.0);
    REQUIRE(s.setClipNotes("t2", a, {{0.1, 0.5, 60, 0.8f}}));
    QuantizeOptions q;
    REQUIRE(s.quantizeClip("t2", a, q) == 1);
    auto clips = [&] { return s.state().tracks[1].clips; };
    CHECK(s.history().undo == std::vector<std::string>{"Add clip", "Add clip", "Edit notes", "Quantize"});
    CHECK(s.history().redo.empty());

    // Back three steps in one go: only the first clip is left, with no notes.
    CHECK(s.undoSteps(3) == 3);
    REQUIRE(clips().size() == 1);
    CHECK(clips()[0].notes.empty());
    CHECK(s.history().undo == std::vector<std::string>{"Add clip"});
    CHECK(s.history().redo == std::vector<std::string>{"Add clip", "Edit notes", "Quantize"});  // the next to redo first

    // Forward two: the second clip and the unquantized note.
    CHECK(s.redoSteps(2) == 2);
    REQUIRE(clips().size() == 2);
    REQUIRE(clips()[0].notes.size() == 1);
    CHECK(clips()[0].notes[0].start == doctest::Approx(0.1));
    // One at a time lands on the same states as the jump did.
    CHECK(s.redo());
    CHECK(clips()[0].notes[0].start == doctest::Approx(0.0));
    CHECK(s.undo());
    CHECK(clips()[0].notes[0].start == doctest::Approx(0.1));
    CHECK(s.history().redo == std::vector<std::string>{"Quantize"});

    // Asking for more than there is does them all; a new edit empties redo.
    CHECK(s.undoSteps(99) == 3);
    CHECK(clips().empty());
    CHECK(s.redoSteps(99) == 4);
    CHECK(s.undoSteps(1) == 1);
    s.addMidiClip("t2", 8.0, 4.0);
    CHECK(s.history().redo.empty());
    CHECK(s.undoSteps(0) == 0);
    (void)b;
}

TEST_CASE("fuzzy matching: letters in order, word starts and runs score higher") {
    using signalbox::fuzzyScore;
    CHECK(fuzzyScore("", "Anything") == 20);
    CHECK(fuzzyScore("xyz", "Bounce Selection") == -1);
    CHECK(fuzzyScore("ecnuob", "Bounce") == -1);  // order matters
    CHECK(fuzzyScore("BNC", "bounce selection in place") >= 0);  // case does not
    CHECK(fuzzyScore("bnc sel", "Bounce Selection in Place") > 0);
    // Initials beat letters scattered inside words.
    CHECK(fuzzyScore("bs", "Bounce Selection") > fuzzyScore("bs", "Tab Stops"));
    // A run at the start of the name beats the same letters later on.
    CHECK(fuzzyScore("quan", "Quantize") > fuzzyScore("quan", "Launch Quantize"));
    CHECK(fuzzyScore("metro", "Metronome") > fuzzyScore("metro", "Meter Options"));
}

TEST_CASE("duplicating a track copies its sounds, settings, strip and clips under a new name, as one undo step") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : s.state().tracks) s.removeTrack(t.id);  // a session starts with tracks of its own
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string drums = s.addTrack(TrackKind::Audio, "Drums 2");
    s.addMidiClip(keys, 0.0, 4.0, {{0.0, 0.5, 60, 0.8f}, {1.0, 0.5, 64, 0.7f}});
    s.addMidiClip(keys, 8.0, 2.0, {{0.0, 1.0, 67, 0.6f}});
    s.setGain(keys, 0.5f);
    s.setPan(keys, -0.25f);
    s.setSlot(keys, 1, {"builtin", "gain"});
    std::string groupError;
    const std::string bus = s.addGroup("Echoes", "sum", {}, groupError);
    REQUIRE_MESSAGE(!bus.empty(), groupError);
    REQUIRE(s.setSend(keys, 0, bus, 0.3f, false));
    const size_t steps = s.history().undo.size();

    const std::string copy = s.duplicateTrack(keys);
    REQUIRE_FALSE(copy.empty());
    CHECK(copy != keys);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Duplicate track");
    SessionState st = s.state();
    REQUIRE(st.tracks.size() == 3);
    // Right below the track it came from.
    CHECK(st.tracks[0].id == keys);
    CHECK(st.tracks[1].id == copy);
    CHECK(st.tracks[2].id == drums);
    const TrackInfo& a = st.tracks[0];
    const TrackInfo& b = st.tracks[1];
    CHECK(b.name == "Keys 2");
    CHECK(b.kind == a.kind);
    CHECK(b.clock == a.clock);
    CHECK(b.gain == doctest::Approx(0.5f));
    CHECK(b.pan == doctest::Approx(-0.25f));
    CHECK_FALSE(b.armed);
    REQUIRE(b.slots.size() == a.slots.size());
    CHECK(b.slots[0].spec.kind == a.slots[0].spec.kind);
    CHECK(b.slots[0].spec.name == a.slots[0].spec.name);
    CHECK(b.slots[1].spec.name == "gain");
    // The clips, with ids of their own.
    REQUIRE(b.clips.size() == 2);
    CHECK(b.clips[0].start == doctest::Approx(0.0));
    CHECK(b.clips[1].start == doctest::Approx(8.0));
    CHECK(b.clips[0].notes.size() == 2);
    for (const auto& c : b.clips)
        for (const auto& o : a.clips) CHECK(c.id != o.id);
    CHECK(b.clips[0].id != b.clips[1].id);
    // The strip: the same send.
    StripInfo strip;
    REQUIRE(s.stripInfo(copy, strip));
    CHECK(strip.sends[0].bus == bus);
    CHECK(strip.sends[0].level == doctest::Approx(0.3f));
    // Editing the copy leaves the first alone.
    REQUIRE(s.removeClip(copy, b.clips[1].id));
    CHECK(s.state().tracks[0].clips.size() == 2);

    // Without clips; a name that ends in a number counts on from it.
    const std::string bare = s.duplicateTrack(drums, false);
    st = s.state();
    REQUIRE(st.tracks.size() == 4);
    CHECK(st.tracks[3].id == bare);
    CHECK(st.tracks[3].name == "Drums 3");
    CHECK(st.tracks[3].clips.empty());
    // Again from the first: "Keys 2" is taken.
    const std::string third = s.duplicateTrack(keys);
    CHECK(s.state().tracks[1].name == "Keys 3");
    CHECK(s.state().tracks[1].id == third);

    // One undo each.
    REQUIRE(s.undo());
    CHECK(s.state().tracks.size() == 4);
    REQUIRE(s.undo());
    REQUIRE(s.undo());  // the removed clip
    REQUIRE(s.undo());
    st = s.state();
    REQUIRE(st.tracks.size() == 2);
    CHECK(st.tracks[0].id == keys);
    CHECK(st.tracks[0].clips.size() == 2);
    REQUIRE(s.redo());
    CHECK(s.state().tracks.size() == 3);
    CHECK(s.state().tracks[1].name == "Keys 2");

    CHECK(s.duplicateTrack("nothing").empty());
}

TEST_CASE("a track's own colour is set, undone, saved with the project and copied with the track") {
    using namespace signalbox;
    const auto dir = tempDir("track-colour");
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string id = s.addTrack(TrackKind::Midi, "Keys");
    auto colourOf = [&](Session& from, const std::string& track) {
        for (const auto& t : from.state().tracks)
            if (t.id == track) return t.colourIndex;
        return -99;
    };
    CHECK(colourOf(s, id) == -1);  // its kind's colour
    const size_t steps = s.history().undo.size();
    REQUIRE(s.setTrackColour(id, 4));
    CHECK(colourOf(s, id) == 4);
    CHECK(s.history().undo.size() == steps + 1);
    // The same colour again is not another step; out of range is refused.
    CHECK(s.setTrackColour(id, 4));
    CHECK(s.history().undo.size() == steps + 1);
    CHECK_FALSE(s.setTrackColour(id, 6));
    CHECK_FALSE(s.setTrackColour(id, -2));
    CHECK_FALSE(s.setTrackColour("nothing", 1));
    CHECK(colourOf(s, id) == 4);

    REQUIRE(s.undo());
    CHECK(colourOf(s, id) == -1);
    REQUIRE(s.redo());
    CHECK(colourOf(s, id) == 4);

    // A copy of the track has it too.
    const std::string copy = s.duplicateTrack(id);
    CHECK(colourOf(s, copy) == 4);
    REQUIRE(s.setTrackColour(copy, -1));
    CHECK(colourOf(s, copy) == -1);
    CHECK(colourOf(s, id) == 4);

    // Saved and read back; a track without one stays without.
    std::string error;
    REQUIRE_MESSAGE(s.save((dir / "Song.signalbox").string(), error), error);
    Session o;
    o.prepare(kRate, kBlock, 0, 2);
    REQUIRE_MESSAGE(o.open((dir / "Song.signalbox").string(), error), error);
    CHECK(colourOf(o, id) == 4);
    CHECK(colourOf(o, copy) == -1);
    fs::remove_all(dir);
}

TEST_CASE("templates: built-in and saved templates start a new unsaved project, saving one leaves the project as it was") {
    using namespace signalbox;
    const auto dir = tempDir("templates");
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    s.addBuiltinTemplate("starter", R"({"format":"signalbox-project","version":1,
        "template":{"name":"Starter","description":"One MIDI track."},
        "clocks":[{"id":"A","bpm":96,"meter":[3,4]}],
        "tracks":[{"id":"t1","name":"Keys","kind":"midi","clock":"A"}]})");
    // No folder: the built-in is listed, nothing can be saved.
    std::string error;
    REQUIRE(s.templates().size() == 1);
    CHECK(s.templates()[0].name == "Starter");
    CHECK(s.templates()[0].description == "One MIDI track.");
    CHECK(s.templates()[0].builtin);
    CHECK_FALSE(s.saveTemplate("Mine", false, error));

    REQUIRE_MESSAGE(s.newFromTemplate("starter", error), error);
    CHECK(s.state().tracks.size() == 1);
    CHECK(s.state().tracks[0].name == "Keys");
    CHECK(s.state().projectPath.empty());
    CHECK_FALSE(s.state().dirty);
    CHECK_FALSE(s.newFromTemplate("nothing", error));

    // Save the project, change it, then save it as a template: the project
    // keeps its folder and its unsaved change.
    s.setTemplateFolder((dir / "templates").string());
    REQUIRE_MESSAGE(s.save((dir / "Song.signalbox").string(), error), error);
    const std::string t = s.addTrack(TrackKind::Midi, "Bass");
    s.addMidiClip(t, 0.0, 4.0, {{0.0, 0.5, 40, 0.8f}});
    const std::string path = s.state().projectPath;
    std::string id;
    REQUIRE_MESSAGE(s.saveTemplate("  My / band ", false, error, &id), error);
    CHECK(id == "My _ band");
    CHECK(s.state().projectPath == path);
    CHECK(s.state().dirty);
    CHECK(fs::exists(dir / "templates" / "My _ band.signalbox" / "project.json"));
    CHECK_FALSE(s.saveTemplate("My _ band", false, error));
    CHECK(error.find("already") != std::string::npos);
    CHECK(s.saveTemplate("My _ band", true, error));
    CHECK_FALSE(s.saveTemplate("  ", false, error));

    const auto list = s.templates();
    REQUIRE(list.size() == 2);
    CHECK(list[0].id == "starter");
    CHECK(list[1].id == "My _ band");
    CHECK_FALSE(list[1].builtin);

    Session o;
    o.prepare(kRate, kBlock, 0, 2);
    o.setTemplateFolder((dir / "templates").string());
    REQUIRE_MESSAGE(o.newFromTemplate("My _ band", error), error);
    REQUIRE(o.state().tracks.size() == 2);
    CHECK(o.state().tracks[1].name == "Bass");
    CHECK(o.state().tracks[1].clips.size() == 1);
    CHECK(o.state().projectPath.empty());
    CHECK_FALSE(o.state().dirty);
    // A path is not a template id.
    CHECK_FALSE(o.newFromTemplate("../Song", error));
    fs::remove_all(dir);
}

TEST_CASE("a clip's own colour is set, undone, kept by its copies and pieces and saved with the project") {
    using namespace signalbox;
    const auto dir = tempDir("clip-colour");
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Keys");
    const std::string clip = s.addMidiClip(track, 0.0, 8.0, {});
    REQUIRE_FALSE(clip.empty());
    auto colourOf = [&](Session& from, const std::string& id) {
        for (const auto& t : from.state().tracks)
            for (const auto& c : t.clips)
                if (t.id == track && c.id == id) return c.colour;
        return -99;
    };
    CHECK(colourOf(s, clip) == -1);  // its track's colour
    const size_t steps = s.history().undo.size();
    REQUIRE(s.setClipColour(track, clip, 3));
    CHECK(colourOf(s, clip) == 3);
    CHECK(s.history().undo.size() == steps + 1);
    // The same colour again is not another step; out of range and unknown clips are refused.
    CHECK(s.setClipColour(track, clip, 3));
    CHECK(s.history().undo.size() == steps + 1);
    CHECK_FALSE(s.setClipColour(track, clip, 6));
    CHECK_FALSE(s.setClipColour(track, clip, -2));
    CHECK_FALSE(s.setClipColour(track, "nothing", 1));
    CHECK(colourOf(s, clip) == 3);

    REQUIRE(s.undo());
    CHECK(colourOf(s, clip) == -1);
    REQUIRE(s.redo());
    CHECK(colourOf(s, clip) == 3);

    // The piece split off and a copy have it; taking it from one leaves the others.
    const std::string piece = s.splitClip(track, clip, 4.0);
    REQUIRE_FALSE(piece.empty());
    CHECK(colourOf(s, piece) == 3);
    const std::string copy = s.duplicateClip(track, piece, 8.0);
    REQUIRE_FALSE(copy.empty());
    CHECK(colourOf(s, copy) == 3);
    REQUIRE(s.setClipColour(track, copy, -1));
    CHECK(colourOf(s, copy) == -1);
    CHECK(colourOf(s, piece) == 3);

    // Saved and read back; a clip without one stays without.
    std::string error;
    REQUIRE_MESSAGE(s.save((dir / "Song.signalbox").string(), error), error);
    Session o;
    o.prepare(kRate, kBlock, 0, 2);
    REQUIRE_MESSAGE(o.open((dir / "Song.signalbox").string(), error), error);
    CHECK(colourOf(o, clip) == 3);
    CHECK(colourOf(o, piece) == 3);
    CHECK(colourOf(o, copy) == -1);
    fs::remove_all(dir);
}

TEST_CASE("repeating a clip puts copies end to end as one undo step") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Keys");
    ClipNote n;
    n.start = 0.5;
    n.length = 1.0;
    n.pitch = 64;
    const std::string clip = s.addMidiClip(track, 2.0, 3.0, {n});
    REQUIRE(s.setClipColour(track, clip, 1));
    const std::string later = s.addMidiClip(track, 5.0, 2.0, {});
    auto clips = [&] {
        for (const auto& t : s.state().tracks)
            if (t.id == track) return t.clips;
        return std::vector<Clip>{};
    };
    auto find = [&](const std::string& id) {
        for (const auto& c : clips())
            if (c.id == id) return c;
        return Clip{};
    };
    const size_t steps = s.history().undo.size();
    const auto ids = s.repeatClip(track, clip, 3);
    REQUIRE(ids.size() == 3);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(clips().size() == 5);
    for (size_t i = 0; i < 3; ++i) {
        const Clip c = find(ids[i]);
        CHECK(c.start == doctest::Approx(5.0 + 3.0 * static_cast<double>(i)));
        CHECK(c.length == doctest::Approx(3.0));
        REQUIRE(c.notes.size() == 1);
        CHECK(c.notes[0].pitch == 64);
        CHECK(c.colour == 1);
    }
    // The clip that was where the copies went is after them now, as with any clip put on another.
    CHECK(find(later).start >= 14.0 - 1e-9);
    CHECK(find(clip).start == doctest::Approx(2.0));

    REQUIRE(s.undo());
    CHECK(clips().size() == 2);
    CHECK(find(later).start == doctest::Approx(5.0));

    CHECK(s.repeatClip(track, clip, 0).empty());
    CHECK(s.repeatClip(track, clip, 65).empty());
    CHECK(s.repeatClip(track, "nothing", 2).empty());
    CHECK(s.repeatClip("nothing", clip, 2).empty());
    CHECK(s.history().undo.size() == steps);
}

TEST_CASE("cropping clips keeps the part inside a stretch of time and leaves the rest alone") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == track) clock = t.clock;
    ClipNote early, late;
    early.start = 0.5;
    early.pitch = 60;
    late.start = 5.0;
    late.pitch = 67;
    const std::string across = s.addMidiClip(track, 0.0, 8.0, {early, late});
    const std::string inside = s.addMidiClip(track, 9.0, 1.0, {});
    const std::string outside = s.addMidiClip(track, 20.0, 4.0, {});
    auto find = [&](const std::string& id) {
        for (const auto& t : s.state().tracks)
            for (const auto& c : t.clips)
                if (t.id == track && c.id == id) return c;
        return Clip{};
    };
    // Quarters 4 to 12 of the track's clock, as seconds.
    const double from = s.secondsAt(clock, 4.0), to = s.secondsAt(clock, 12.0);
    const size_t steps = s.history().undo.size();
    const auto done = s.cropClips({{track, across}, {track, inside}, {track, outside}}, from, to);
    REQUIRE(done.size() == 1);
    CHECK(done[0].clip == across);
    CHECK(s.history().undo.size() == steps + 1);
    const Clip c = find(across);
    CHECK(c.start == doctest::Approx(4.0));
    CHECK(c.length == doctest::Approx(4.0));
    // The notes stay at the same moments: the content is read from quarter 4 on.
    CHECK(c.offset == doctest::Approx(4.0));
    CHECK(find(inside).start == doctest::Approx(9.0));
    CHECK(find(inside).length == doctest::Approx(1.0));
    CHECK(find(outside).start == doctest::Approx(20.0));
    CHECK(find(outside).length == doctest::Approx(4.0));

    REQUIRE(s.undo());
    CHECK(find(across).start == doctest::Approx(0.0));
    CHECK(find(across).length == doctest::Approx(8.0));

    // Nothing to do is not a step: a stretch that holds the clips whole, an empty stretch, no clips.
    CHECK(s.cropClips({{track, across}, {track, inside}}, 0.0, s.secondsAt(clock, 16.0)).empty());
    CHECK(s.cropClips({{track, across}}, to, from).empty());
    CHECK(s.cropClips({{track, "nothing"}, {"nothing", across}}, from, to).empty());
    CHECK(s.history().undo.size() == steps);
}

TEST_CASE("a section runs from its marker to the next and can be played twice or taken out") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == track) clock = t.clock;
    auto sec = [&](double quarter) { return s.secondsAt(clock, quarter); };
    ClipNote n;
    n.pitch = 60;
    const std::string verse = s.addMidiClip(track, 0.0, 8.0, {n});
    n.pitch = 72;
    const std::string chorus = s.addMidiClip(track, 8.0, 4.0, {n});
    const std::string a = s.addMarker(sec(0.0), "Verse", 2);
    const std::string b = s.addMarker(sec(8.0), "Chorus");
    auto clips = [&] {
        std::vector<Clip> out;
        for (const auto& t : s.state().tracks)
            if (t.id == track) out = t.clips;
        std::sort(out.begin(), out.end(), [](const Clip& x, const Clip& y) { return x.start < y.start; });
        return out;
    };
    auto marker = [&](const std::string& id) {
        for (const auto& m : s.markers())
            if (m.id == id) return m;
        return MarkerInfo{};
    };

    double from = -1.0, to = -1.0;
    REQUIRE(s.sectionRange(a, from, to));
    CHECK(from == doctest::Approx(sec(0.0)));
    CHECK(to == doctest::Approx(sec(8.0)));
    // The last marker's section ends with the last clip.
    REQUIRE(s.sectionRange(b, from, to));
    CHECK(from == doctest::Approx(sec(8.0)));
    CHECK(to == doctest::Approx(sec(12.0)));
    CHECK_FALSE(s.sectionRange("nothing", from, to));

    // The chorus twice: a copy of its clip after it and a marker with its name.
    const size_t steps = s.history().undo.size();
    std::string error;
    const std::string again = s.duplicateSection(b, error);
    REQUIRE_MESSAGE(!again.empty(), error);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(marker(again).name == "Chorus");
    CHECK(marker(again).seconds == doctest::Approx(sec(12.0)));
    auto now = clips();
    REQUIRE(now.size() == 3);
    CHECK(now[2].start == doctest::Approx(12.0));
    CHECK(now[2].length == doctest::Approx(4.0));
    REQUIRE(now[2].notes.size() == 1);
    CHECK(now[2].notes[0].pitch == 72);

    // The verse twice: both choruses and their markers move along; the copy has the verse's colour.
    const std::string verseAgain = s.duplicateSection(a, error);
    REQUIRE_MESSAGE(!verseAgain.empty(), error);
    CHECK(marker(verseAgain).seconds == doctest::Approx(sec(8.0)));
    CHECK(marker(verseAgain).colour == 2);
    CHECK(marker(b).seconds == doctest::Approx(sec(16.0)));
    CHECK(marker(again).seconds == doctest::Approx(sec(20.0)));
    now = clips();
    REQUIRE(now.size() == 4);
    CHECK(now[1].start == doctest::Approx(8.0));
    CHECK(now[1].notes[0].pitch == 60);
    CHECK(now[2].start == doctest::Approx(16.0));

    // Take the second verse out again: its marker goes and the rest comes back.
    REQUIRE_MESSAGE(s.deleteSection(verseAgain, error), error);
    CHECK(marker(verseAgain).id.empty());
    CHECK(marker(b).seconds == doctest::Approx(sec(8.0)));
    now = clips();
    REQUIRE(now.size() == 3);
    CHECK(now[1].start == doctest::Approx(8.0));
    CHECK(now[1].notes[0].pitch == 72);

    REQUIRE(s.undo());
    CHECK(clips().size() == 4);
    CHECK(marker(verseAgain).name == "Verse");

    // A marker with nothing after it has no section.
    const std::string end = s.addMarker(sec(400.0), "End");
    const size_t before = s.history().undo.size();
    CHECK(s.duplicateSection(end, error).empty());
    CHECK_FALSE(s.deleteSection(end, error));
    CHECK_FALSE(s.deleteSection("nothing", error));
    CHECK(s.history().undo.size() == before);
}

TEST_CASE("doubling a MIDI clip writes what it plays a second time") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Keys");
    auto find = [&](const std::string& id) {
        for (const auto& t : s.state().tracks)
            for (const auto& c : t.clips)
                if (t.id == track && c.id == id) return c;
        return Clip{};
    };
    ClipNote a, b;
    a.start = 0.0;
    a.length = 1.0;
    a.pitch = 60;
    b.start = 3.5;
    b.length = 2.0;  // rings past the clip's end
    b.pitch = 67;
    const std::string clip = s.addMidiClip(track, 4.0, 4.0, {a, b});
    ClipControl k;
    k.quarter = 2.0;
    k.cc = 1;
    k.value = 0.5f;
    REQUIRE(s.setClipControls(track, clip, {k}));
    const std::string after = s.addMidiClip(track, 8.0, 4.0, {});

    const size_t steps = s.history().undo.size();
    CHECK(s.doubleClip(track, clip) == 2);
    CHECK(s.history().undo.size() == steps + 1);
    Clip c = find(clip);
    CHECK(c.start == doctest::Approx(4.0));
    CHECK(c.length == doctest::Approx(8.0));
    REQUIRE(c.notes.size() == 4);
    CHECK(c.notes[2].start == doctest::Approx(4.0));
    CHECK(c.notes[2].pitch == 60);
    CHECK(c.notes[3].start == doctest::Approx(7.5));
    CHECK(c.notes[3].pitch == 67);
    // The copy of the note the clip's end cut lasts only as long as it sounded.
    CHECK(c.notes[3].length == doctest::Approx(0.5));
    REQUIRE(c.controls.size() == 2);
    CHECK(c.controls[1].quarter == doctest::Approx(6.0));
    // The clip that was next is pushed along.
    CHECK(find(after).start >= 12.0 - 1e-9);

    REQUIRE(s.undo());
    CHECK(find(clip).length == doctest::Approx(4.0));
    CHECK(find(clip).notes.size() == 2);
    CHECK(find(after).start == doctest::Approx(8.0));

    // A looping clip: the loop doubles; the clip keeps its length unless it showed one pass.
    const std::string looped = s.addMidiClip(track, 40.0, 8.0, {a});
    REQUIRE(s.setClipLoop(track, looped, 2.0));
    CHECK(s.doubleClip(track, looped) == 1);
    c = find(looped);
    CHECK(c.loopLength == doctest::Approx(4.0));
    CHECK(c.length == doctest::Approx(8.0));
    REQUIRE(c.notes.size() == 2);
    CHECK(c.notes[1].start == doctest::Approx(2.0));

    // Not for a pattern clip, an unknown clip or a clip that would be too long.
    const std::string pattern = s.addMidiClip(track, 60.0, 4.0, {});
    std::string error;
    REQUIRE(s.setClipPattern(track, pattern, "c e g", 4.0, error));
    CHECK(s.doubleClip(track, pattern) == -1);
    CHECK(s.doubleClip(track, "nothing") == -1);
    const std::string huge = s.addMidiClip(track, 100.0, 3000.0, {});
    CHECK(s.doubleClip(track, huge) == -1);
}

TEST_CASE("dividing notes turns each into equal parts in the same time") {
    using namespace signalbox;
    ClipNote a, b, tiny;
    a.start = 0.0;
    a.length = 1.0;
    a.pitch = 42;
    a.velocity = 0.6f;
    a.expression.push_back({});
    b.start = 2.0;
    b.length = 1.5;
    b.pitch = 60;
    tiny.start = 3.75;
    tiny.length = 1.0 / 64.0;
    tiny.pitch = 61;
    std::vector<ClipNote> notes{a, b, tiny};
    // Only the first: four sixteenths where the quarter was.
    CHECK(divideNotes(notes, {0}, 4) == 1);
    REQUIRE(notes.size() == 6);
    for (int k = 0; k < 4; ++k) {
        CHECK(notes[static_cast<size_t>(k)].start == doctest::Approx(0.25 * k));
        CHECK(notes[static_cast<size_t>(k)].length == doctest::Approx(0.25));
        CHECK(notes[static_cast<size_t>(k)].pitch == 42);
        CHECK(notes[static_cast<size_t>(k)].velocity == doctest::Approx(0.6f));
        CHECK(notes[static_cast<size_t>(k)].expression.empty());
    }
    CHECK(notes[4].start == doctest::Approx(2.0));
    CHECK(notes[4].length == doctest::Approx(1.5));
    // Every note: one too short to divide is left whole.
    notes = {b, tiny};
    CHECK(divideNotes(notes, {}, 3) == 1);
    REQUIRE(notes.size() == 4);
    CHECK(notes[1].start == doctest::Approx(2.5));
    CHECK(notes[2].length == doctest::Approx(0.5));
    CHECK(notes[3].pitch == 61);
    // Parts out of range change nothing.
    CHECK(divideNotes(notes, {}, 1) == 0);
    CHECK(divideNotes(notes, {}, 65) == 0);
    CHECK(notes.size() == 4);

    // On a clip: one undo step.
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Drums");
    const std::string clip = s.addMidiClip(track, 0.0, 4.0, {b});
    const size_t steps = s.history().undo.size();
    CHECK(s.divideClipNotes(track, clip, 2) == 1);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.divideClipNotes(track, clip, 0) == -1);
    CHECK(s.divideClipNotes(track, "nothing", 2) == -1);
    REQUIRE(s.undo());
    for (const auto& t : s.state().tracks)
        if (t.id == track) CHECK(t.clips[0].notes.size() == 1);
}

TEST_CASE("note lengths are scaled or set, and touching notes of one pitch are joined") {
    using namespace signalbox;
    auto note = [](double start, double length, int pitch, float velocity = 0.8f) {
        ClipNote n;
        n.start = start;
        n.length = length;
        n.pitch = pitch;
        n.velocity = velocity;
        return n;
    };
    std::vector<ClipNote> notes{note(0, 1, 60), note(1, 2, 64), note(3, 0.02, 67)};
    CHECK(changeNoteLengths(notes, {}, 0.5) == 3);
    CHECK(notes[0].length == doctest::Approx(0.5));
    CHECK(notes[1].length == doctest::Approx(1.0));
    CHECK(notes[2].length == doctest::Approx(1.0 / 64.0));  // never shorter than that
    CHECK(notes[1].start == doctest::Approx(1.0));
    // One length for the chosen notes; one already that long is not counted.
    CHECK(changeNoteLengths(notes, {0, 1}, 1.0, 1.0) == 1);
    CHECK(notes[0].length == doctest::Approx(1.0));
    CHECK(changeNoteLengths(notes, {}, 0.0) == 0);
    CHECK(changeNoteLengths(notes, {}, 1.0) == 0);

    // Join: a divided note comes back, overlapping doubles become one, other pitches and gaps stay.
    notes = {note(0, 0.5, 60, 0.3f), note(2, 1, 60), note(0.5, 0.5, 60, 0.9f), note(0, 1, 64), note(0.25, 1.5, 64), note(1.0, 0.5, 60)};
    CHECK(joinNotes(notes) == 3);
    REQUIRE(notes.size() == 3);
    CHECK(notes[0].pitch == 60);
    CHECK(notes[0].start == doctest::Approx(0.0));
    CHECK(notes[0].length == doctest::Approx(1.5));
    CHECK(notes[0].velocity == doctest::Approx(0.3f));  // the first one's
    CHECK(notes[1].start == doctest::Approx(2.0));       // after a gap: left alone
    CHECK(notes[2].pitch == 64);
    CHECK(notes[2].length == doctest::Approx(1.75));
    CHECK(joinNotes(notes) == 0);
    // Only among the chosen notes.
    notes = {note(0, 1, 60), note(1, 1, 60), note(2, 1, 60)};
    CHECK(joinNotes(notes, {1, 2}) == 1);
    REQUIRE(notes.size() == 2);
    CHECK(notes[1].length == doctest::Approx(2.0));

    // On a clip: divide then join gives the note back; each is one undo step.
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Keys");
    const std::string clip = s.addMidiClip(track, 0.0, 4.0, {note(0, 2, 60)});
    auto count = [&] {
        for (const auto& t : s.state().tracks)
            if (t.id == track) return t.clips[0].notes.size();
        return size_t{0};
    };
    REQUIRE(s.divideClipNotes(track, clip, 4) == 1);
    const size_t steps = s.history().undo.size();
    CHECK(s.joinClipNotes(track, clip) == 3);
    CHECK(count() == 1);
    CHECK(s.joinClipNotes(track, clip) == 0);
    CHECK(s.setClipNoteLengths(track, clip, 0.5, 0.0) == 1);
    CHECK(s.history().undo.size() == steps + 2);
    CHECK(s.setClipNoteLengths(track, clip, 0.0, 0.0) == -1);
    CHECK(s.setClipNoteLengths(track, clip, 1.0, -1.0) == -1);
    CHECK(s.joinClipNotes(track, "nothing") == -1);
}

TEST_CASE("moving a section swaps it with its neighbour and keeps the markers' ids") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == track) clock = t.clock;
    auto sec = [&](double quarter) { return s.secondsAt(clock, quarter); };
    ClipNote n;
    n.pitch = 60;
    s.addMidiClip(track, 0.0, 8.0, {n});
    n.pitch = 72;
    s.addMidiClip(track, 8.0, 4.0, {n});
    n.pitch = 84;
    s.addMidiClip(track, 12.0, 4.0, {n});
    const std::string verse = s.addMarker(sec(0.0), "Verse", 2);
    const std::string chorus = s.addMarker(sec(8.0), "Chorus");
    const std::string outro = s.addMarker(sec(12.0), "Outro");
    // Where the clip with this pitch starts, in quarters; -1 when there is not exactly one.
    auto startOf = [&](int pitch) {
        double at = -1.0;
        int found = 0;
        for (const auto& t : s.state().tracks)
            if (t.id == track)
                for (const auto& c : t.clips)
                    if (!c.notes.empty() && c.notes.front().pitch == pitch) {
                        at = c.start;
                        ++found;
                    }
        return found == 1 ? at : -1.0;
    };
    auto markerAt = [&](const std::string& id) {
        for (const auto& m : s.markers())
            if (m.id == id) return m.seconds;
        return -1.0;
    };

    std::string error;
    REQUIRE(s.moveSection(verse, true, error));
    // One step to undo.
    s.undo();
    CHECK(startOf(60) == doctest::Approx(0.0));
    CHECK(startOf(72) == doctest::Approx(8.0));
    CHECK(markerAt(verse) == doctest::Approx(sec(0.0)));
    REQUIRE(s.moveSection(verse, true, error));
    CHECK(startOf(72) == doctest::Approx(0.0));
    CHECK(startOf(60) == doctest::Approx(4.0));
    CHECK(startOf(84) == doctest::Approx(12.0));
    CHECK(markerAt(chorus) == doctest::Approx(sec(0.0)));
    CHECK(markerAt(verse) == doctest::Approx(sec(4.0)));
    CHECK(markerAt(outro) == doctest::Approx(sec(12.0)));
    CHECK(s.markers().size() == 3);

    // Earlier from the other side puts it back.
    REQUIRE(s.moveSection(verse, false, error));
    CHECK(startOf(60) == doctest::Approx(0.0));
    CHECK(startOf(72) == doctest::Approx(8.0));
    CHECK(markerAt(verse) == doctest::Approx(sec(0.0)));
    CHECK(markerAt(chorus) == doctest::Approx(sec(8.0)));

    // No neighbour on that side: refused, and no undo step is left behind.
    CHECK_FALSE(s.moveSection(verse, false, error));
    CHECK_FALSE(s.moveSection(outro, true, error));
    CHECK_FALSE(s.moveSection("nothing", true, error));
    s.undo();
    CHECK(startOf(72) == doctest::Approx(0.0));
    CHECK(startOf(60) == doctest::Approx(4.0));
}

TEST_CASE("transposing the song moves keys, chords and notes once each") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == track) clock = t.clock;
    std::string error;
    REQUIRE(s.setClockKey(clock, 0, "major", error));
    REQUIRE(s.setChords(clock, {ChordPoint{0.0, 0, "maj", -1}, ChordPoint{4.0, 7, "7", 11}}, error));

    ClipNote n;
    n.pitch = 60;
    const std::string plain = s.addMidiClip(track, 0.0, 4.0, {n});
    // Two linked clips share their notes.
    const std::string linkedA = s.addMidiClip(track, 4.0, 4.0, {n});
    const std::string linkedB = s.addMidiClip(track, 8.0, 4.0, {n});
    REQUIRE(s.linkClips({{track, linkedA}, {track, linkedB}}, error));
    // One pattern in steps of the key, one in note names.
    const std::string steps = s.addMidiClip(track, 12.0, 4.0, {});
    REQUIRE(s.setClipPattern(track, steps, "s1 s3", 4.0, error));
    const std::string names = s.addMidiClip(track, 16.0, 4.0, {});
    REQUIRE(s.setClipPattern(track, names, "c e", 4.0, error));

    auto clip = [&](const std::string& id) {
        for (const auto& t : s.state().tracks)
            if (t.id == track)
                for (const auto& c : t.clips)
                    if (c.id == id) return c;
        return Clip{};
    };
    auto first = [&](const std::string& id) { return clip(id).notes.empty() ? -1 : clip(id).notes.front().pitch; };
    const int stepsWas = first(steps), namesWas = first(names);
    CHECK(s.transposesWithSong(track));

    CHECK(s.transposeSong(2, {}, error) == 5);
    CHECK(first(plain) == 62);
    CHECK(first(linkedA) == 62);
    CHECK(first(linkedB) == 62);
    CHECK(first(steps) == stepsWas + 2);
    CHECK(first(names) == namesWas + 2);
    CHECK_FALSE(clip(steps).pattern.empty());  // still written in steps
    CHECK(clip(names).pattern.empty());        // plain notes now
    const auto info = s.state().clocks.front();
    CHECK(info.keyRoot == 2);
    CHECK(info.keyScale == "major");
    REQUIRE(info.chords.size() == 2);
    CHECK(info.chords[0].root == 2);
    CHECK(info.chords[1].root == 9);
    CHECK(info.chords[1].bass == 1);

    // One step to undo.
    s.undo();
    CHECK(first(plain) == 60);
    CHECK(first(linkedB) == 60);
    CHECK(first(names) == namesWas);
    CHECK_FALSE(clip(names).pattern.empty());
    CHECK(s.state().clocks.front().keyRoot == 0);
    CHECK(s.state().clocks.front().chords[1].root == 7);

    CHECK(s.transposeSong(0, {}, error) == -1);
    CHECK(s.transposeSong(30, {}, error) == -1);
    CHECK(s.transposeSong(1, {"nothing"}, error) == -1);
}

TEST_CASE("duplicating a group copies its tracks, clips and nested groups") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string kick = s.addTrack(TrackKind::Midi, "Kick");
    const std::string snare = s.addTrack(TrackKind::Midi, "Snare");
    const std::string other = s.addTrack(TrackKind::Midi, "Bass");
    ClipNote n;
    s.addMidiClip(kick, 0.0, 4.0, {n});
    s.addMidiClip(snare, 4.0, 4.0, {n});
    std::string error;
    const std::string inner = s.addGroup("Shells", "sum", {snare}, error);
    REQUIRE_FALSE(inner.empty());
    const std::string drums = s.addGroup("Drums", "sum", {kick, inner}, error);
    REQUIRE_FALSE(drums.empty());
    const size_t tracksWere = s.state().tracks.size();
    const size_t groupsWere = s.groups().size();

    const std::string copy = s.duplicateGroup(drums, true, error);
    REQUIRE_FALSE(copy.empty());
    CHECK(copy != drums);
    CHECK(s.state().tracks.size() == tracksWere + 2);
    CHECK(s.groups().size() == groupsWere + 2);
    GroupInfo was, made;
    REQUIRE(s.group(drums, was));
    REQUIRE(s.group(copy, made));
    CHECK(made.name == "Drums 2");
    CHECK(made.output == was.output);
    // Inside the copy: one track and one group, and that group holds one track.
    auto find = [&](const std::string& name) {
        for (const auto& t : s.state().tracks)
            if (t.name == name) return t;
        return TrackInfo{};
    };
    const TrackInfo kick2 = find("Kick 2"), snare2 = find("Snare 2");
    REQUIRE_FALSE(kick2.id.empty());
    REQUIRE_FALSE(snare2.id.empty());
    CHECK(kick2.clips.size() == 1);
    CHECK(snare2.clips.size() == 1);
    CHECK(snare2.clips.front().start == doctest::Approx(4.0));
    CHECK(kick2.clips.front().id != find("Kick").clips.front().id);
    std::string innerCopy;
    for (const auto& g : s.groups())
        if (g.name == "Shells 2") innerCopy = g.id;
    REQUIRE_FALSE(innerCopy.empty());
    GroupInfo shells2;
    REQUIRE(s.group(innerCopy, shells2));
    CHECK(shells2.output == copy);
    CHECK(std::find(made.members.begin(), made.members.end(), kick2.id) != made.members.end());
    CHECK(std::find(made.members.begin(), made.members.end(), innerCopy) != made.members.end());
    CHECK(std::find(shells2.members.begin(), shells2.members.end(), snare2.id) != shells2.members.end());
    // The originals are as they were.
    CHECK(was.members.size() == 2);
    CHECK(find("Bass").id == other);

    // One step to undo.
    s.undo();
    CHECK(s.state().tracks.size() == tracksWere);
    CHECK(s.groups().size() == groupsWere);

    // Without clips: the same tracks, empty.
    const std::string bare = s.duplicateGroup(drums, false, error);
    REQUIRE_FALSE(bare.empty());
    CHECK(find("Kick 2").clips.empty());
    CHECK(s.duplicateGroup("nothing", true, error).empty());
}

TEST_CASE("clearing a stretch of time leaves a gap and moves nothing") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string a = s.addTrack(TrackKind::Midi, "A");
    const std::string b = s.addTrack(TrackKind::Midi, "B");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == a) clock = t.clock;
    auto sec = [&](double quarter) { return s.secondsAt(clock, quarter); };
    ClipNote early, late;
    early.start = 1.0;
    early.pitch = 60;
    late.start = 13.0;
    late.pitch = 72;
    s.addMidiClip(a, 0.0, 16.0, {early, late});
    s.addMidiClip(b, 4.0, 4.0, {});
    auto clips = [&](const std::string& id) {
        std::vector<Clip> out;
        for (const auto& t : s.state().tracks)
            if (t.id == id) out = t.clips;
        std::sort(out.begin(), out.end(), [](const Clip& x, const Clip& y) { return x.start < y.start; });
        return out;
    };

    // Nothing there: nothing happens.
    CHECK(s.clearTime({b}, sec(20.0), sec(24.0)) == 0);
    CHECK(s.clearTime({}, sec(4.0), sec(4.0)) == -1);

    // One track: the long clip loses its middle and both ends stay in time.
    CHECK(s.clearTime({a}, sec(4.0), sec(8.0)) == 1);
    auto left = clips(a);
    REQUIRE(left.size() == 2);
    CHECK(left[0].start == doctest::Approx(0.0));
    CHECK(left[0].length == doctest::Approx(4.0));
    CHECK(left[1].start == doctest::Approx(8.0));
    CHECK(left[1].length == doctest::Approx(8.0));
    CHECK(clips(b).size() == 1);

    // Every track.
    s.undo();
    CHECK(clips(a).size() == 1);
    CHECK(s.clearTime({}, sec(4.0), sec(8.0)) == 2);
    CHECK(clips(a).size() == 2);
    CHECK(clips(b).empty());
    s.undo();
    CHECK(clips(a).size() == 1);
    CHECK(clips(b).size() == 1);
}

TEST_CASE("the grid's cuts through a clip follow bar lines or a step from the bar before") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Keys");
    const std::string clip = s.addMidiClip(track, 1.0, 10.0, {});  // quarters 1 to 11, in 4/4
    CHECK(s.gridCuts(track, clip) == std::vector<double>{4.0, 8.0});
    CHECK(s.gridCuts(track, clip, 2.0) == std::vector<double>{2.0, 4.0, 6.0, 8.0, 10.0});
    CHECK(s.gridCuts(track, clip, 16.0).empty());   // no line inside
    CHECK(s.gridCuts(track, clip, 0.001).empty());  // too fine
    CHECK(s.gridCuts(track, clip, 1.0 / 32.0).empty());  // more than 256 pieces
    CHECK(s.gridCuts(track, "nothing").empty());

    std::string error;
    const auto pieces = s.sliceClip(track, clip, s.gridCuts(track, clip), error);
    REQUIRE(pieces.size() == 3);
    CHECK(pieces.front() == clip);
    s.undo();
    for (const auto& t : s.state().tracks)
        if (t.id == track) CHECK(t.clips.size() == 1);
}

TEST_CASE("arranging clips puts them in a named order over the stretch they occupy") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Keys");
    const std::string a = s.addMidiClip(track, 0.0, 4.0, {});
    const std::string b = s.addMidiClip(track, 4.0, 2.0, {});
    const std::string c = s.addMidiClip(track, 8.0, 1.0, {});
    auto startOf = [&](const std::string& id) {
        for (const auto& t : s.state().tracks)
            if (t.id == track)
                for (const auto& x : t.clips)
                    if (x.id == id) return x.start;
        return -1.0;
    };
    std::string error;
    REQUIRE(s.arrangeClips(track, {c, b, a}, error));
    CHECK(startOf(c) == doctest::Approx(0.0));
    CHECK(startOf(b) == doctest::Approx(1.0));
    CHECK(startOf(a) == doctest::Approx(5.0));  // after b and the gap of two
    s.undo();
    CHECK(startOf(a) == doctest::Approx(0.0));
    CHECK(startOf(c) == doctest::Approx(8.0));

    CHECK_FALSE(s.arrangeClips(track, {c, a}, error));   // b lies among them
    CHECK_FALSE(s.arrangeClips(track, {a}, error));
    CHECK_FALSE(s.arrangeClips(track, {a, a}, error));
    CHECK_FALSE(s.arrangeClips(track, {a, "nothing"}, error));
    CHECK_FALSE(s.arrangeClips("nothing", {a, b}, error));
    // Refusals and the order they are in already leave nothing to undo: this undo takes away clip c.
    CHECK(s.arrangeClips(track, {a, b, c}, error));
    s.undo();
    CHECK(startOf(c) == doctest::Approx(-1.0));
}

TEST_CASE("repeating a clip up to a time fills the gap and cuts the last copy") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Keys");
    const std::string other = s.addTrack(TrackKind::Midi, "Bass");
    ClipNote n;
    n.start = 0.5;
    n.length = 1.0;
    n.pitch = 64;
    const std::string clip = s.addMidiClip(track, 0.0, 4.0, {n});
    std::string clock;
    auto clips = [&] {
        for (const auto& t : s.state().tracks)
            if (t.id == track) {
                clock = t.clock;
                return t.clips;
            }
        return std::vector<Clip>{};
    };
    clips();
    const size_t steps = s.history().undo.size();
    std::string error;

    // Up to quarter 14: three whole copies would pass it, so the third is cut to two quarters.
    auto ids = s.repeatClipUntil(track, clip, s.secondsAt(clock, 14.0), error);
    REQUIRE_MESSAGE(ids.size() == 3, error);
    CHECK(s.history().undo.size() == steps + 1);
    auto all = clips();
    REQUIRE(all.size() == 4);
    auto find = [&](const std::string& id) {
        for (const auto& c : clips())
            if (c.id == id) return c;
        return Clip{};
    };
    CHECK(find(ids[0]).start == doctest::Approx(4.0));
    CHECK(find(ids[1]).start == doctest::Approx(8.0));
    CHECK(find(ids[2]).start == doctest::Approx(12.0));
    CHECK(find(ids[2]).length == doctest::Approx(2.0));
    CHECK(find(ids[1]).length == doctest::Approx(4.0));
    REQUIRE(find(ids[2]).notes.size() == 1);
    REQUIRE(s.undo());
    CHECK(clips().size() == 1);

    // The next clip on the lane is a wall, and it stays where it is.
    const std::string wall = s.addMidiClip(track, 10.0, 2.0, {});
    ids = s.repeatClipUntil(track, clip, s.secondsAt(clock, 40.0), error);
    REQUIRE(ids.size() == 2);
    CHECK(find(ids[1]).start == doctest::Approx(8.0));
    CHECK(find(ids[1]).length == doctest::Approx(2.0));
    CHECK(find(wall).start == doctest::Approx(10.0));
    REQUIRE(s.undo());

    // To the end of the song: where the last clip of any track ends.
    REQUIRE(s.removeClip(track, wall));
    s.addMidiClip(other, 0.0, 9.0, {});
    ids = s.repeatClipUntil(track, clip, -1.0, error);
    REQUIRE(ids.size() == 2);
    CHECK(find(ids[1]).length == doctest::Approx(1.0));
    REQUIRE(s.undo());

    // Refused with nothing recorded: no room, or no such clip.
    const size_t before = s.history().undo.size();
    CHECK(s.repeatClipUntil(track, clip, s.secondsAt(clock, 4.0), error).empty());
    CHECK_FALSE(error.empty());
    CHECK(s.repeatClipUntil(track, "nothing", 100.0, error).empty());
    CHECK(s.repeatClipUntil("nothing", clip, 100.0, error).empty());
    CHECK(s.history().undo.size() == before);
}

TEST_CASE("a clip's chords are written along its track's clock over the clip's stretch") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == track) clock = t.clock;
    auto chords = [&] {
        for (const auto& c : s.state().clocks)
            if (c.id == clock) return c.chords;
        return std::vector<ChordPoint>{};
    };
    std::string error;
    // Chords that were there: one before the clip, one inside its stretch, one after.
    REQUIRE(s.setChords(clock, {{0.0, 2, "min", -1}, {10.0, 7, "7", -1}, {40.0, 5, "maj", -1}}, error));
    auto note = [](double start, double length, int pitch) {
        ClipNote n;
        n.start = start;
        n.length = length;
        n.pitch = pitch;
        return n;
    };
    // Two bars, looped over four: C then Am, heard twice.
    const std::string clip = s.addMidiClip(track, 8.0, 16.0,
                                           {note(0, 4, 48), note(0, 4, 52), note(0, 4, 55), note(4, 4, 45), note(4, 4, 48), note(4, 4, 52)});
    REQUIRE(s.setClipLoop(track, clip, 8.0));
    const size_t steps = s.history().undo.size();
    CHECK(s.chordsFromClip(track, clip, error) == 4);
    CHECK(s.history().undo.size() == steps + 1);
    const auto now = chords();
    REQUIRE(now.size() == 7);
    CHECK(now[0].quarter == doctest::Approx(0.0));
    CHECK(chordName(now[1].root, now[1].type, now[1].bass) == "C");
    CHECK(now[1].quarter == doctest::Approx(8.0));
    CHECK(chordName(now[2].root, now[2].type, now[2].bass) == "Am");
    CHECK(now[2].quarter == doctest::Approx(12.0));
    CHECK(chordName(now[3].root, now[3].type, now[3].bass) == "C");
    CHECK(now[4].quarter == doctest::Approx(20.0));
    // The G7 that was inside the clip's stretch held at its end, so it takes over again there.
    CHECK(now[5].quarter == doctest::Approx(24.0));
    CHECK(chordName(now[5].root, now[5].type, now[5].bass) == "G7");
    CHECK(now[6].quarter == doctest::Approx(40.0));
    REQUIRE(s.undo());
    CHECK(chords().size() == 3);

    // A chord that starts right where the clip ends is left as it is.
    REQUIRE(s.setChords(clock, {{0.0, 2, "min", -1}, {10.0, 7, "7", -1}, {24.0, 5, "maj", -1}}, error));
    CHECK(s.chordsFromClip(track, clip, error) == 4);
    REQUIRE(chords().size() == 6);
    CHECK(chordName(chords()[5].root, chords()[5].type, chords()[5].bass) == "F");
    REQUIRE(s.undo());
    REQUIRE(s.undo());
    CHECK(chords().size() == 3);

    // Nothing to read, or not a MIDI clip: refused, and nothing is recorded.
    const std::string tune = s.addMidiClip(track, 30.0, 4.0, {note(0, 1, 60), note(1, 1, 62)});
    const size_t before = s.history().undo.size();
    CHECK(s.chordsFromClip(track, tune, error) == 0);
    CHECK_FALSE(error.empty());
    CHECK(s.chordsFromClip(track, "nothing", error) == 0);
    CHECK(s.history().undo.size() == before);
    CHECK(chords().size() == 3);
}

TEST_CASE("a clip's key becomes the key of its track's clock") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == track) clock = t.clock;
    auto note = [](double start, double length, int pitch) {
        ClipNote n;
        n.start = start;
        n.length = length;
        n.pitch = pitch;
        return n;
    };
    // G major: the triad held, the scale over it.
    std::vector<ClipNote> notes = {note(0, 8, 43), note(0, 8, 47), note(0, 8, 50)};
    const int scale[] = {67, 69, 71, 72, 74, 76, 78, 79};
    for (int i = 0; i < 8; ++i) notes.push_back(note(i, 1, scale[i]));
    const std::string clip = s.addMidiClip(track, 0.0, 8.0, notes);
    const size_t steps = s.history().undo.size();
    std::string error;
    REQUIRE_MESSAGE(s.keyFromClip(track, clip, error), error);
    CHECK(s.history().undo.size() == steps + 1);
    for (const auto& c : s.state().clocks)
        if (c.id == clock) {
            CHECK(c.keyRoot == 7);
            CHECK(c.keyScale == "major");
        }
    const std::string thin = s.addMidiClip(track, 8.0, 4.0, {note(0, 1, 60)});
    const size_t before = s.history().undo.size();
    CHECK_FALSE(s.keyFromClip(track, thin, error));
    CHECK_FALSE(s.keyFromClip(track, "nothing", error));
    CHECK(s.history().undo.size() == before);
}

TEST_CASE("a song's form becomes markers on the bar lines of a clock") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string clock = s.state().clocks.front().id;
    // 120 BPM in 4/4: a bar is two seconds. A marker inside the stretch, one far after it.
    const std::string inside = s.addMarker(5.0, "Old");
    const std::string after = s.addMarker(500.0, "Far");
    const size_t steps = s.history().undo.size();
    std::string error;
    // From 3 seconds in: the next bar line is at 4 seconds.
    const auto ids = s.writeSongForm(clock, "Intro 2 | Verse 4 | Chorus 4 | Verse 4", 3.0, error);
    REQUIRE_MESSAGE(ids.size() == 5, error);
    CHECK(s.history().undo.size() == steps + 1);
    auto find = [&](const std::string& id) {
        for (const auto& m : s.markers())
            if (m.id == id) return m;
        return MarkerInfo{};
    };
    CHECK(find(ids[0]).name == "Intro");
    CHECK(find(ids[0]).seconds == doctest::Approx(4.0));
    CHECK(find(ids[1]).seconds == doctest::Approx(8.0));
    CHECK(find(ids[2]).seconds == doctest::Approx(16.0));
    CHECK(find(ids[3]).seconds == doctest::Approx(24.0));
    CHECK(find(ids[3]).name == "Verse");
    CHECK(find(ids[3]).colour == find(ids[1]).colour);
    CHECK(find(ids[2]).colour != find(ids[1]).colour);
    CHECK(find(ids[4]).name == "End");
    CHECK(find(ids[4]).seconds == doctest::Approx(32.0));
    CHECK(find(inside).id.empty());
    CHECK(find(after).seconds == doctest::Approx(500.0));
    CHECK(s.markers().size() == 6);
    // The sections are sections: the first Verse runs from its marker to the Chorus.
    double from = 0.0, to = 0.0;
    REQUIRE(s.sectionRange(ids[1], from, to));
    CHECK(to - from == doctest::Approx(8.0));

    REQUIRE(s.undo());
    CHECK(s.markers().size() == 2);
    const size_t before = s.history().undo.size();
    CHECK(s.writeSongForm(clock, " | ", 0.0, error).empty());
    CHECK(s.writeSongForm("nothing", "Verse 8", 0.0, error).empty());
    CHECK(s.history().undo.size() == before);
}

TEST_CASE("a section's clips are copied over the other sections of its name") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == track) clock = t.clock;
    auto sec = [&](double quarter) { return s.secondsAt(clock, quarter); };
    ClipNote n;
    n.pitch = 60;
    s.addMidiClip(track, 0.0, 6.0, {n});  // crosses the end of the first verse at quarter 4
    n.pitch = 72;
    s.addMidiClip(track, 8.0, 3.0, {n});   // what the second verse held
    s.addMidiClip(track, 12.0, 4.0, {n});  // after it, so the second verse has an end
    const std::string verse = s.addMarker(sec(0.0), "Verse");
    const std::string bridge = s.addMarker(sec(4.0), "Bridge");
    s.addMarker(sec(8.0), "Verse");
    const std::string unnamed = s.addMarker(sec(12.0), "");
    auto starts = [&] {
        std::vector<std::pair<double, int>> out;
        for (const auto& t : s.state().tracks)
            if (t.id == track)
                for (const auto& c : t.clips) out.push_back({c.start, c.notes.empty() ? -1 : c.notes[0].pitch});
        std::sort(out.begin(), out.end());
        return out;
    };

    const size_t steps = s.history().undo.size();
    std::string error;
    CHECK(s.fillSameSections(bridge, error) == -1);   // no other Bridge
    CHECK(s.fillSameSections(unnamed, error) == -1);  // no name to match
    CHECK(s.fillSameSections("nothing", error) == -1);
    CHECK(s.history().undo.size() == steps);

    REQUIRE_MESSAGE(s.fillSameSections(verse, error) == 1, error);
    CHECK(s.history().undo.size() == steps + 1);
    // The long clip is cut at the verse's end; its first part is copied to quarter 8, where the old clip went.
    const auto now = starts();
    REQUIRE(now.size() == 4);
    CHECK(now[0] == std::pair<double, int>{0.0, 60});
    CHECK(now[1].first == doctest::Approx(4.0));
    CHECK(now[2] == std::pair<double, int>{8.0, 60});
    CHECK(now[3] == std::pair<double, int>{12.0, 72});
    CHECK(s.markers().size() == 4);

    s.undo();
    CHECK(starts().size() == 3);
}

TEST_CASE("a section is transposed: its notes and its chords, with the rest left as it was") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == track) clock = t.clock;
    auto sec = [&](double quarter) { return s.secondsAt(clock, quarter); };
    ClipNote n;
    n.pitch = 60;
    n.length = 1.0;
    std::vector<ClipNote> notes;
    for (double at : {0.0, 4.0, 8.0}) {
        n.start = at;
        notes.push_back(n);
    }
    s.addMidiClip(track, 0.0, 12.0, notes);  // one clip over verse, chorus and what follows
    std::string error;
    // C from the start, F in the middle of the chorus.
    REQUIRE(s.setChords(clock, {ChordPoint{0.0, 0, "maj", -1}, ChordPoint{6.0, 5, "maj", -1}}, error));
    s.addMarker(sec(0.0), "Verse");
    const std::string chorus = s.addMarker(sec(4.0), "Chorus");
    s.addMarker(sec(8.0), "Outro");

    const size_t steps = s.history().undo.size();
    CHECK(s.transposeSection(chorus, 0, error) == -1);
    CHECK(s.transposeSection("nothing", 2, error) == -1);
    CHECK(s.history().undo.size() == steps);

    REQUIRE_MESSAGE(s.transposeSection(chorus, 2, error) == 1, error);
    CHECK(s.history().undo.size() == steps + 1);
    std::vector<std::pair<double, int>> heard;
    for (const auto& t : s.state().tracks)
        if (t.id == track)
            for (const auto& c : t.clips)
                for (const auto& note : c.notes)  // a piece of a cut clip keeps every note and shows its own stretch
                    if (note.start >= c.offset - 1e-9 && note.start < c.offset + c.length - 1e-9) heard.push_back({c.start, note.pitch});
    std::sort(heard.begin(), heard.end());
    REQUIRE(heard.size() == 3);
    CHECK(heard[0] == std::pair<double, int>{0.0, 60});
    CHECK(heard[1] == std::pair<double, int>{4.0, 62});
    CHECK(heard[2] == std::pair<double, int>{8.0, 60});
    // Chords: C, then D at the chorus, G where F was, and F again from the outro on.
    std::vector<ChordPoint> chords;
    for (const auto& c : s.state().clocks)
        if (c.id == clock) chords = c.chords;
    REQUIRE(chords.size() == 4);
    CHECK(chords[0] == ChordPoint{0.0, 0, "maj", -1});
    CHECK(chords[1] == ChordPoint{4.0, 2, "maj", -1});
    CHECK(chords[2] == ChordPoint{6.0, 7, "maj", -1});
    CHECK(chords[3] == ChordPoint{8.0, 5, "maj", -1});

    s.undo();
    for (const auto& c : s.state().clocks)
        if (c.id == clock) CHECK(c.chords.size() == 2);
}

TEST_CASE("a transposed section can take the key with it") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == track) clock = t.clock;
    auto sec = [&](double quarter) { return s.secondsAt(clock, quarter); };
    s.addMidiClip(track, 0.0, 12.0, {{0.0, 1.0, 60, 0.8f}, {4.0, 1.0, 60, 0.8f}, {8.0, 1.0, 60, 0.8f}});
    std::string error;
    REQUIRE(s.setClockKey(clock, 0, "major", error));
    const std::string verse = s.addMarker(sec(0.0), "Verse");
    const std::string chorus = s.addMarker(sec(4.0), "Chorus");
    s.addMarker(sec(8.0), "Outro");
    auto keys = [&] {
        for (const auto& c : s.state().clocks)
            if (c.id == clock) return std::pair<int, std::vector<KeyChange>>{c.keyRoot, c.keyChanges};
        return std::pair<int, std::vector<KeyChange>>{};
    };

    // Without the key (the default) the key stays.
    REQUIRE(s.transposeSection(chorus, 2, error) == 1);
    CHECK(keys().second.empty());
    s.undo();

    // With it: D major over the chorus, C major again from the outro. One undo step.
    const size_t steps = s.history().undo.size();
    REQUIRE(s.transposeSection(chorus, 2, error, true) == 1);
    CHECK(s.history().undo.size() == steps + 1);
    auto now = keys();
    CHECK(now.first == 0);
    REQUIRE(now.second.size() == 2);
    CHECK(now.second[0] == KeyChange{4.0, 2, "major"});
    CHECK(now.second[1] == KeyChange{8.0, 0, "major"});

    // The section that starts the song: the clock's own key moves and comes back at its end.
    REQUIRE(s.transposeSection(verse, -1, error, true) == 1);
    now = keys();
    CHECK(now.first == 11);
    REQUIRE(now.second.size() == 2);
    CHECK(now.second[0] == KeyChange{4.0, 2, "major"});  // the chorus's change is already there, and stays
    s.undo();
    s.undo();
    CHECK(keys().first == 0);
    CHECK(keys().second.empty());
}

TEST_CASE("a track is silenced over one section and brought back") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string drums = s.addTrack(TrackKind::Midi, "Drums");
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == drums) clock = t.clock;
    auto sec = [&](double quarter) { return s.secondsAt(clock, quarter); };
    s.addMidiClip(drums, 0.0, 12.0, {});  // one clip over intro, verse and what follows
    s.addMidiClip(keys, 0.0, 12.0, {});
    s.addMarker(sec(0.0), "Intro");
    const std::string verse = s.addMarker(sec(4.0), "Verse");
    s.addMarker(sec(8.0), "Chorus");
    auto clips = [&](const std::string& track) {
        std::vector<std::tuple<double, double, bool>> out;
        for (const auto& t : s.state().tracks)
            if (t.id == track)
                for (const auto& c : t.clips) out.emplace_back(c.start, c.length, c.muted);
        std::sort(out.begin(), out.end());
        return out;
    };

    std::string error;
    const size_t steps = s.history().undo.size();
    CHECK(s.muteSectionTrack("nothing", drums, true, error) == -1);
    CHECK(s.muteSectionTrack(verse, "nothing", true, error) == -1);
    CHECK(s.muteSectionTrack(verse, drums, false, error) == 0);  // already playing
    CHECK(s.history().undo.size() == steps);

    REQUIRE_MESSAGE(s.muteSectionTrack(verse, drums, true, error) == 1, error);
    CHECK(s.history().undo.size() == steps + 1);
    auto now = clips(drums);
    REQUIRE(now.size() == 3);  // cut at the verse's edges, the middle piece muted
    CHECK(now[0] == std::tuple<double, double, bool>{0.0, 4.0, false});
    CHECK(now[1] == std::tuple<double, double, bool>{4.0, 4.0, true});
    CHECK(now[2] == std::tuple<double, double, bool>{8.0, 4.0, false});
    CHECK(clips(keys).size() == 1);  // the other track is not touched
    CHECK(s.muteSectionTrack(verse, drums, true, error) == 0);  // nothing more to do
    CHECK(s.history().undo.size() == steps + 1);

    REQUIRE(s.muteSectionTrack(verse, drums, false, error) == 1);
    CHECK(std::get<2>(clips(drums)[1]) == false);
    s.undo();
    s.undo();
    CHECK(clips(drums).size() == 1);
}

TEST_CASE("a section fades out or in as volume automation on what reaches the mix") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == track) clock = t.clock;
    auto sec = [&](double quarter) { return s.secondsAt(clock, quarter); };
    s.addMidiClip(track, 0.0, 16.0, {});
    const std::string intro = s.addMarker(sec(0.0), "Intro");
    const std::string verse = s.addMarker(sec(4.0), "Verse");
    const std::string outro = s.addMarker(sec(12.0), "Outro");
    // The groups that reach the mix outputs, and the gain lane of the first.
    std::vector<BusInfo> reaching;
    for (const auto& bus : s.buses())
        if (bus.output == s.mixTarget()) reaching.push_back(bus);
    REQUIRE_FALSE(reaching.empty());
    const std::string main = reaching[0].id;
    const float level = reaching[0].gain;
    auto lane = [&] {
        StripInfo info;
        s.stripInfo(main, info);
        for (const auto& l : info.automation)
            if (l.target == "gain") return l.points;
        return std::vector<AutomationPoint>{};
    };
    const double qa = s.quarterAt(reaching[0].clock, sec(12.0)), qb = s.quarterAt(reaching[0].clock, sec(16.0));

    std::string error;
    const size_t steps = s.history().undo.size();
    CHECK(s.fadeSection("nothing", true, error) == -1);
    CHECK(s.history().undo.size() == steps);

    // Out of the last section: from the level down to silence, and it stays there.
    REQUIRE_MESSAGE(s.fadeSection(outro, true, error) >= 1, error);
    CHECK(s.history().undo.size() == steps + 1);
    auto points = lane();
    REQUIRE(points.size() == 2);
    CHECK(points[0].quarter == doctest::Approx(qa));
    CHECK(points[0].value == doctest::Approx(level));
    CHECK(points[1].quarter == doctest::Approx(qb).epsilon(0.001));
    CHECK(points[1].value == 0.0f);
    CHECK(automationValueAt(points, qa - 1.0) == doctest::Approx(level));  // before the fade: as it was
    CHECK(automationValueAt(points, (qa + qb) / 2.0) < level * 0.5f);      // falls fast, then eases
    CHECK(automationValueAt(points, qb + 4.0) == 0.0f);

    // Into the first section: silence at its start, the level at its end; the fade out later on stays.
    REQUIRE(s.fadeSection(intro, false, error) >= 1);
    points = lane();
    REQUIRE(points.size() == 4);
    CHECK(points[0].quarter == doctest::Approx(0.0));
    CHECK(points[0].value == 0.0f);
    CHECK(points[1].value == doctest::Approx(level));
    CHECK(automationValueAt(points, qa) == doctest::Approx(level));

    // Out of a section in the middle: the level comes back where the next section starts.
    REQUIRE(s.fadeSection(verse, true, error) >= 1);
    points = lane();
    const double verseEnd = s.quarterAt(reaching[0].clock, sec(12.0));
    CHECK(automationValueAt(points, verseEnd - 0.01) < 0.05f);
    CHECK(automationValueAt(points, verseEnd) == doctest::Approx(level));
    s.undo();
    s.undo();
    s.undo();
    CHECK(lane().empty());
}

TEST_CASE("a section is made twice as long by repeating it and half as long by cutting its second half") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == track) clock = t.clock;
    auto sec = [&](double q) { return s.secondsAt(clock, q); };
    ClipNote n;
    n.start = 0.0;
    n.length = 1.0;
    n.pitch = 60;
    s.addMidiClip(track, 0.0, 8.0, {n});
    n.pitch = 72;
    s.addMidiClip(track, 8.0, 8.0, {n});
    const std::string verse = s.addMarker(sec(0.0), "Verse");
    const std::string chorus = s.addMarker(sec(8.0), "Chorus");
    auto markerAt = [&](const std::string& id) {
        for (const auto& m : s.markers())
            if (m.id == id) return m.seconds;
        return -1.0;
    };
    auto starts = [&](int pitch) {
        std::vector<double> out;
        for (const auto& t : s.state().tracks)
            for (const auto& c : t.clips)
                if (!c.notes.empty() && c.notes.front().pitch == pitch) out.push_back(c.start);
        std::sort(out.begin(), out.end());
        return out;
    };
    std::string error;
    const size_t steps = s.history().undo.size();
    REQUIRE(s.resizeSection(verse, true, error));
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.markers().size() == 2);
    CHECK(markerAt(verse) == doctest::Approx(sec(0.0)));
    CHECK(markerAt(chorus) == doctest::Approx(sec(16.0)));
    CHECK(starts(60) == std::vector<double>{0.0, 8.0});
    CHECK(starts(72) == std::vector<double>{16.0});

    REQUIRE(s.resizeSection(verse, false, error));
    CHECK(markerAt(chorus) == doctest::Approx(sec(8.0)));
    CHECK(starts(60) == std::vector<double>{0.0});
    CHECK(starts(72) == std::vector<double>{8.0});

    // Six bars halve to three: the cut is on a bar line.
    s.undo();
    s.undo();
    CHECK(markerAt(chorus) == doctest::Approx(sec(8.0)));
    const std::string tag = s.addMarker(sec(20.0), "Tag");
    REQUIRE(s.resizeSection(chorus, false, error));
    CHECK(markerAt(tag) == doctest::Approx(sec(12.0)));
    CHECK_FALSE(s.resizeSection("nothing", true, error));
}

TEST_CASE("each pitch of a clip goes to a track of its own and the clip stays") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Drums");
    const size_t before = s.state().tracks.size();
    auto note = [](double start, int pitch) {
        ClipNote n;
        n.start = start;
        n.length = 0.5;
        n.pitch = pitch;
        return n;
    };
    // A kick on 1 and 3, a snare on 2 and 4, one hat.
    const std::string clip = s.addMidiClip(track, 4.0, 4.0, {note(0.0, 36), note(1.0, 38), note(2.0, 36), note(3.0, 38), note(0.5, 42)});
    std::string error;
    const size_t steps = s.history().undo.size();
    const std::vector<std::string> made = s.clipToTracksByPitch(track, clip, error);
    REQUIRE(made.size() == 3);
    CHECK(s.history().undo.size() == steps + 1);
    const auto tracks = s.state().tracks;
    REQUIRE(tracks.size() == before + 3);
    // Right below the track, the highest pitch first.
    size_t at = 0;
    while (at < tracks.size() && tracks[at].id != track) ++at;
    REQUIRE(at + 3 < tracks.size() + 0);
    const int pitches[] = {42, 38, 36};
    const char* names[] = {"Drums F#2", "Drums D2", "Drums C2"};
    const size_t counts[] = {1, 2, 2};
    for (size_t i = 0; i < 3; ++i) {
        const auto& t = tracks[at + 1 + i];
        CHECK(t.id == made[i]);
        CHECK(t.name == names[i]);
        REQUIRE(t.clips.size() == 1);
        CHECK(t.clips[0].start == doctest::Approx(4.0));
        CHECK(t.clips[0].length == doctest::Approx(4.0));
        CHECK(t.clips[0].notes.size() == counts[i]);
        for (const auto& n : t.clips[0].notes) CHECK(n.pitch == pitches[i]);
    }
    // The clip itself is untouched.
    CHECK(tracks[at].clips.size() == 1);
    CHECK(tracks[at].clips[0].notes.size() == 5);

    s.undo();
    CHECK(s.state().tracks.size() == before);

    const std::string one = s.addMidiClip(track, 12.0, 4.0, {note(0.0, 36), note(1.0, 36)});
    CHECK(s.clipToTracksByPitch(track, one, error).empty());
    CHECK(s.clipToTracksByPitch(track, "nothing", error).empty());
}

TEST_CASE("an empty section opens before a marker and what follows moves later") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == track) clock = t.clock;
    auto sec = [&](double q) { return s.secondsAt(clock, q); };
    ClipNote n;
    n.pitch = 60;
    s.addMidiClip(track, 0.0, 8.0, {n});
    n.pitch = 72;
    s.addMidiClip(track, 8.0, 8.0, {n});
    const std::string verse = s.addMarker(sec(0.0), "Verse");
    const std::string chorus = s.addMarker(sec(8.0), "Chorus");
    auto marker = [&](const std::string& id) {
        for (const auto& m : s.markers())
            if (m.id == id) return m;
        return MarkerInfo{};
    };
    auto startOf = [&](int pitch) {
        for (const auto& t : s.state().tracks)
            for (const auto& c : t.clips)
                if (!c.notes.empty() && c.notes.front().pitch == pitch) return c.start;
        return -1.0;
    };
    std::string error;
    const size_t steps = s.history().undo.size();
    const std::string bridge = s.insertSection(chorus, 2, "Bridge", error);
    REQUIRE_FALSE(bridge.empty());
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(marker(bridge).name == "Bridge");
    CHECK(marker(bridge).seconds == doctest::Approx(sec(8.0)));
    CHECK(marker(chorus).seconds == doctest::Approx(sec(16.0)));
    CHECK(marker(verse).seconds == doctest::Approx(sec(0.0)));
    CHECK(startOf(60) == doctest::Approx(0.0));
    CHECK(startOf(72) == doctest::Approx(16.0));
    double from = 0.0, to = 0.0;
    REQUIRE(s.sectionRange(bridge, from, to));
    CHECK(to - from == doctest::Approx(sec(8.0)));

    // Without a name it is called Section; before the first marker the whole song moves.
    const std::string intro = s.insertSection(verse, 1, "", error);
    REQUIRE_FALSE(intro.empty());
    CHECK(marker(intro).name == "Section");
    CHECK(marker(verse).seconds == doctest::Approx(sec(4.0)));
    CHECK(startOf(60) == doctest::Approx(4.0));

    CHECK(s.insertSection("nothing", 4, "", error).empty());
    CHECK(s.insertSection(verse, 0, "", error).empty());
    CHECK(s.insertSection(verse, 65, "", error).empty());
}

TEST_CASE("one section becomes the sketch of a song with parts sitting out") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    while (!s.state().tracks.empty()) s.removeTrack(s.state().tracks.front().id);
    const std::string kit = s.addTrack(TrackKind::Midi, "Kit");
    SlotSpec drumsSlot;
    drumsSlot.kind = "drums";
    drumsSlot.code = "boom";
    REQUIRE(s.setSlot(kit, 0, drumsSlot));
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string lead = s.addTrack(TrackKind::Midi, "Lead");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == kit) clock = t.clock;
    auto sec = [&](double q) { return s.secondsAt(clock, q); };
    auto part = [&](const std::string& track, int pitch) {
        ClipNote n;
        n.pitch = pitch;
        s.addMidiClip(track, 0.0, 8.0, {n});
    };
    part(kit, 36);
    part(bass, 40);
    part(keys, 60);
    part(lead, 79);
    const std::string loop = s.addMarker(sec(0.0), "Loop");
    std::string error;
    const size_t steps = s.history().undo.size();
    const std::vector<std::string> made = s.sketchSong(loop, error);
    REQUIRE(made.size() == 6);
    CHECK(made[0] == loop);
    CHECK(s.history().undo.size() == steps + 1);
    const char* names[] = {"Intro", "Verse", "Chorus", "Breakdown", "Chorus", "Outro"};
    // Which of kit, bass, keys, lead sound in each section.
    const bool sounding[6][4] = {{false, false, true, true}, {true, true, true, false}, {true, true, true, true},
                                 {false, true, true, false}, {true, true, true, true},  {false, true, true, true}};
    const std::string order[] = {kit, bass, keys, lead};
    for (size_t i = 0; i < 6; ++i) {
        MarkerInfo m;
        for (const auto& x : s.markers())
            if (x.id == made[i]) m = x;
        CHECK(m.name == names[i]);
        CHECK(m.seconds == doctest::Approx(sec(8.0 * static_cast<double>(i))));
        for (size_t k = 0; k < 4; ++k)
            for (const auto& t : s.state().tracks)
                if (t.id == order[k]) {
                    int found = 0;
                    for (const auto& c : t.clips)
                        if (std::abs(c.start - 8.0 * static_cast<double>(i)) < 1e-6) {
                            ++found;
                            CHECK(c.muted == !sounding[i][k]);
                        }
                    CHECK(found == 1);
                }
    }
    // The two choruses share a colour, as do the intro and the outro.
    auto colourOf = [&](size_t i) {
        for (const auto& x : s.markers())
            if (x.id == made[i]) return x.colour;
        return -2;
    };
    CHECK(colourOf(2) == colourOf(4));
    CHECK(colourOf(0) == colourOf(5));

    s.undo();
    CHECK(s.markers().size() == 1);
    for (const auto& t : s.state().tracks) CHECK(t.clips.size() == 1);

    // One track is not enough, and neither is no section.
    Session solo;
    solo.prepare(kRate, kBlock, 0, 2);
    const std::string only = solo.addTrack(TrackKind::Midi, "Only");
    while (solo.state().tracks.size() > 1)
        for (const auto& t : solo.state().tracks)
            if (t.id != only) {
                solo.removeTrack(t.id);
                break;
            }
    ClipNote n;
    solo.addMidiClip(only, 0.0, 4.0, {n});
    const std::string m = solo.addMarker(0.0, "Loop");
    CHECK(solo.sketchSong(m, error).empty());
    CHECK(solo.sketchSong("nothing", error).empty());
}

TEST_CASE("a song sketch in the long and the dance form names its sections and keeps the bass for the drop") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string kit = s.addTrack("trigger", "Kit");
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string lead = s.addTrack(TrackKind::Midi, "Lead");
    ClipNote n;
    n.start = 0.0;
    n.length = 1.0;
    n.velocity = 0.8f;
    s.addMidiClip(kit, 0.0, 4.0);
    int pitch = 36;
    for (const auto& t : {bass, keys, lead}) {
        n.pitch = pitch;
        pitch += 24;
        REQUIRE(s.setClipNotes(t, s.addMidiClip(t, 0.0, 4.0), {n}));
    }
    std::string error;
    const std::string loop = s.addMarker(0.0, "Loop");
    REQUIRE(!loop.empty());
    CHECK(s.sketchSong(loop, error, "waltz").empty());
    const size_t steps = s.history().undo.size();

    const auto names = [&](const std::vector<std::string>& ids) {
        std::vector<std::string> out;
        for (const auto& id : ids)
            for (const auto& m : s.markers())
                if (m.id == id) out.push_back(m.name);
        return out;
    };
    // Whether a track's clip in the nth section (each as long as the loop) is muted.
    const auto muted = [&](const std::string& track, int section) {
        double len = 0.0;
        for (const auto& t : s.state().tracks)
            if (t.id == kit) len = t.clips.front().length;
        for (const auto& t : s.state().tracks)
            if (t.id == track)
                for (const auto& c : t.clips)
                    if (std::abs(c.start - section * len) < 1e-6) return c.muted;
        return false;
    };
    const auto dance = s.sketchSong(loop, error, "dance");
    CHECK(names(dance) == std::vector<std::string>{"Intro", "Build", "Drop", "Break", "Build", "Drop", "Outro"});
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(muted(bass, 0));
    CHECK(muted(lead, 0));
    CHECK(!muted(kit, 0));
    CHECK(muted(bass, 1));
    CHECK(!muted(lead, 1));
    for (const auto& t : {kit, bass, keys, lead}) CHECK(!muted(t, 2));
    CHECK(muted(kit, 3));
    CHECK(!muted(keys, 3));
    s.undo();
    const auto longer = s.sketchSong(loop, error, "long");
    CHECK(names(longer) == std::vector<std::string>{"Intro", "Verse", "Chorus", "Verse", "Chorus", "Bridge", "Chorus", "Outro"});
    CHECK(muted(kit, 5));
    CHECK(muted(lead, 5));
    CHECK(!muted(bass, 5));
    s.undo();

    // A form of the caller's own: a section per name, thinned by what each name says.
    CHECK(s.sketchSong(loop, error, "song", {"Only one"}).empty());
    CHECK(s.sketchSong(loop, error, "song", {"Intro", ""}).empty());
    const auto own = s.sketchSong(loop, error, "song", {"Intro", "Verse 1", "Pre-chorus", "Chorus", "Solo", "Chorus", "Ending"});
    CHECK(names(own) == std::vector<std::string>{"Intro", "Verse 1", "Pre-chorus", "Chorus", "Solo", "Chorus", "Ending"});
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(muted(kit, 0));
    CHECK(muted(bass, 0));
    CHECK(muted(lead, 1));
    CHECK(!muted(kit, 1));
    CHECK(muted(bass, 2));
    CHECK(!muted(kit, 2));
    for (const auto& t : {kit, bass, keys, lead}) {
        CHECK(!muted(t, 3));
        CHECK(!muted(t, 4));  // a name with no rule keeps every part
    }
    CHECK(muted(kit, 6));
    CHECK(!muted(bass, 6));
    // The two choruses share a colour; the solo has its own.
    std::vector<int> colours;
    for (const auto& id : own)
        for (const auto& m : s.markers())
            if (m.id == id) colours.push_back(m.colour);
    REQUIRE(colours.size() == 7);
    CHECK(colours[3] == colours[5]);
    CHECK(colours[3] != colours[4]);
}

TEST_CASE("a style picks the beat, the chord player's part and the bass's together") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    const std::string lead = s.addTrack(TrackKind::Midi, "Lead");
    const std::string kit = s.addTrack(TrackKind::Midi, "Drum kit");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    std::string error;
    double end = 0.0;
    REQUIRE(s.writeChords(clock, "C F | G C", 0.0, end, error));
    const size_t steps = s.history().undo.size();
    struct Want {
        const char* style;
        const char* beat;
        const char* chords;
        const char* bass;
    };
    const Want wants[] = {{"", "Backbeat", "chords", "bassFifths"},   {"rock", "Backbeat", "chords", "bassFifths"},
                          {"Ballad", "Half-time", "chords", "bass"},  {"disco", "Disco", "offbeat", "bassOctaves"},
                          {"reggae", "One drop", "offbeat", "bass"},  {"bossa", "Bossa nova", "stabs", "bassFifths"},
                          {"swing", "Ride swing", "stabs", "bassWalk"},   {"house", "Four on the floor", "offbeat", "bassOctaves"},
                          {"hiphop", "Boom bap", "chords", "bass"},        {"shuffle", "Shuffle", "stabs", "bassWalk"},
                          {"motown", "Motown", "stabs", "bassFifths"}};
    for (const auto& want : wants) {
        const auto written = s.partsFromChords(clock, -1.0, -1.0, error, {}, want.style);
        REQUIRE_MESSAGE(written.size() == 4, want.style);
        CHECK(s.history().undo.size() == steps + 1);
        for (const auto& w : written) {
            if (w.track == keys) CHECK(w.part == want.chords);
            if (w.track == bass) CHECK(w.part == want.bass);
            if (w.track == lead) CHECK(w.part == "melody");  // the tune is the same in every style
            if (w.track != kit) continue;
            CHECK(w.part == "beat");
            for (const auto& t : s.state().tracks)
                if (t.id == kit)
                    for (const auto& c : t.clips)
                        if (c.id == w.clip) CHECK(c.name == want.beat);
        }
        s.undo();
    }
    // A beat named beside the style wins over the style's own.
    const auto own = s.partsFromChords(clock, -1.0, -1.0, error, "Motown", "reggae");
    REQUIRE(own.size() == 4);
    for (const auto& t : s.state().tracks)
        if (t.id == kit) CHECK(t.clips.front().name == "Motown");
    s.undo();
    // A style nobody knows writes nothing, and the error lists the ones there are.
    CHECK(s.partsFromChords(clock, -1.0, -1.0, error, {}, "polka").empty());
    CHECK(error.find("bossa") != std::string::npos);
    CHECK(s.history().undo.size() == steps);
    CHECK(Session::songStyles().size() == 18);
    CHECK(Session::songStyleForMeter(3, 4) == "waltz");
    CHECK(Session::songStyleForMeter(6, 8) == "sixeight");
    CHECK(Session::songStyleForMeter(12, 8) == "twelveeight");
    CHECK(Session::songStyleForMeter(5, 4) == "fivefour");
    CHECK(Session::songStyleForMeter(7, 8) == "seveneight");
    CHECK(Session::songStyleForMeter(4, 4) == "rock");
    CHECK(Session::songStyleForMeter(0, 0) == "rock");
    CHECK(Session::songStyleFitsMeter("waltz", 3, 4));
    CHECK_FALSE(Session::songStyleFitsMeter("waltz", 4, 4));
    CHECK_FALSE(Session::songStyleFitsMeter("rock", 3, 4));
    CHECK(Session::songStyleFitsMeter("funk", 7, 4));
    CHECK_FALSE(Session::songStyleFitsMeter("funk", 5, 4));
    CHECK(Session::songStyleFitsMeter("fivefour", 5, 4));
    CHECK_FALSE(Session::songStyleFitsMeter("fivefour", 4, 4));
    CHECK(Session::songStyleFitsMeter("seveneight", 7, 8));
    CHECK_FALSE(Session::songStyleFitsMeter("rock", 7, 8));
    CHECK_FALSE(Session::songStyleFitsMeter("polka", 4, 4));
    const auto styleRows = Session::songStyleList();
    REQUIRE(styleRows.size() == 18);
    CHECK(styleRows.front().id == "rock");
    CHECK(styleRows.front().beat == "Backbeat");
    CHECK(styleRows.front().bpm == 120);
    CHECK(styleRows[16].id == "fivefour");
    CHECK(styleRows[16].beats == 5);
    CHECK(styleRows[16].meter == "5/4");
    CHECK(styleRows[16].minor);
    CHECK(styleRows.back().id == "seveneight");
    CHECK(styleRows.back().beats == 7);
    CHECK(styleRows.back().meter == "7/8");
}

TEST_CASE("parts from the chords fill every empty track of the clock") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    const std::string kit = s.addTrack(TrackKind::Midi, "Drum kit");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    std::string error;
    CHECK(s.partsFromChords(clock, -1.0, -1.0, error).empty());
    CHECK(!error.empty());
    double end = 0.0;
    REQUIRE(s.writeChords(clock, "C F | G C", 0.0, end, error));
    const size_t steps = s.history().undo.size();
    const auto written = s.partsFromChords(clock, -1.0, -1.0, error);
    REQUIRE(written.size() == 3);
    CHECK(s.history().undo.size() == steps + 1);
    for (const auto& w : written) {
        if (w.track == keys) CHECK(w.part == "chords");
        if (w.track == bass) CHECK(w.part == "bassFifths");
        if (w.track == kit) CHECK(w.part == "beat");
    }
    // Everything is taken now: nothing is written and no undo step is left behind.
    CHECK(s.partsFromChords(clock, -1.0, -1.0, error).empty());
    CHECK(s.history().undo.size() == steps + 1);
    s.undo();
    CHECK(s.partsFromChords(clock, -1.0, -1.0, error).size() == 3);
    s.undo();
    // Another stock beat by name, in any case; a fill or an unknown name is refused with nothing written.
    CHECK(s.partsFromChords(clock, -1.0, -1.0, error, "Fill: tom run").empty());
    CHECK(error.find("Disco") != std::string::npos);
    CHECK(s.history().undo.size() == steps);
    const auto disco = s.partsFromChords(clock, -1.0, -1.0, error, "disco");
    REQUIRE(disco.size() == 3);
    for (const auto& w : disco) {
        if (w.track != kit) continue;
        for (const auto& t : s.state().tracks)
            if (t.id == kit)
                for (const auto& c : t.clips)
                    if (c.id == w.clip) CHECK(c.name == "Disco");
    }
    CHECK(s.partsFromChords("nothing", -1.0, -1.0, error).empty());
    // Names pick the strum and the slow line: a guitar strums, and an organ beside the keys plays a line.
    s.undo();
    const std::string guitar = s.addTrack(TrackKind::Midi, "Guitar");
    const std::string organ = s.addTrack(TrackKind::Midi, "Organ");
    const auto band = s.partsFromChords(clock, -1.0, -1.0, error);
    REQUIRE(band.size() == 5);
    for (const auto& w : band) {
        if (w.track == keys) CHECK(w.part == "chords");
        if (w.track == guitar) CHECK(w.part == "strum");
        if (w.track == organ) CHECK(w.part == "line");
    }
    s.undo();
    // An organ on its own plays the chords.
    s.removeTrack(keys);
    for (const auto& w : s.partsFromChords(clock, -1.0, -1.0, error))
        if (w.track == organ) CHECK(w.part == "chords");
}

TEST_CASE("a track is doubled an octave away with clips of its own") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string lead = s.addTrack(TrackKind::Midi, "Lead");
    ClipNote a, b;
    a.start = 0.0, a.length = 1.0, a.pitch = 60, a.velocity = 0.8f;
    b.start = 1.0, b.length = 1.0, b.pitch = 64, b.velocity = 0.8f;
    const std::string clip = s.addMidiClip(lead, 0.0, 4.0, {a, b});
    REQUIRE(!clip.empty());
    const size_t steps = s.history().undo.size();
    const size_t tracks = s.state().tracks.size();
    std::string error;
    CHECK(s.doubleTrack(lead, 0, error).empty());
    CHECK(s.doubleTrack("nothing", 12, error).empty());
    CHECK(s.history().undo.size() == steps);
    const std::string twin = s.doubleTrack(lead, 12, error);
    REQUIRE(!twin.empty());
    CHECK(s.history().undo.size() == steps + 1);
    bool found = false;
    for (const auto& t : s.state().tracks) {
        if (t.id == lead) {
            REQUIRE(t.clips.size() == 1);
            CHECK(t.clips[0].notes[0].pitch == 60);
        }
        if (t.id != twin) continue;
        found = true;
        CHECK(t.name == "Lead +12");
        REQUIRE(t.clips.size() == 1);
        REQUIRE(t.clips[0].notes.size() == 2);
        CHECK(t.clips[0].notes[0].pitch == 72);
        CHECK(t.clips[0].notes[1].pitch == 76);
        CHECK(t.clips[0].link.empty());
    }
    CHECK(found);
    s.undo();
    CHECK(s.state().tracks.size() == tracks);
    // An audio track holds no notes to move.
    const std::string voice = s.addTrack(TrackKind::Audio, "Voice");
    CHECK(s.doubleTrack(voice, 12, error).empty());
}

TEST_CASE("pan the tracks apart: drums and bass in the middle, the rest either side") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    std::string error;
    CHECK(s.spreadPans({}, 0.6, error).empty());
    CHECK(!error.empty());  // one track beside the bass is not enough
    const std::string guitar = s.addTrack(TrackKind::Audio, "Guitar");
    const std::string pad = s.addTrack(TrackKind::Midi, "Pad");
    const std::string low = s.addTrack(TrackKind::Midi, "Moog");
    ClipNote n;
    n.start = 0.0, n.length = 1.0, n.pitch = 36, n.velocity = 0.8f;
    s.addMidiClip(low, 0.0, 4.0, {n});
    s.setPan(bass, 0.3f);
    const size_t steps = s.history().undo.size();
    error.clear();
    const auto moved = s.spreadPans({}, 0.6, error);
    CHECK(error.empty());
    CHECK(moved.size() == 3);  // guitar, pad, and the bass back to the middle; keys, the odd one out, stays
    CHECK(s.history().undo.size() == steps + 1);
    const auto panOf = [&](const std::string& id) {
        for (const auto& t : s.state().tracks)
            if (t.id == id) return t.pan;
        return 99.0f;
    };
    CHECK(panOf(keys) == doctest::Approx(0.0f));
    CHECK(panOf(guitar) == doctest::Approx(-0.6f));
    CHECK(panOf(pad) == doctest::Approx(0.6f));
    CHECK(panOf(bass) == doctest::Approx(0.0f));
    CHECK(panOf(low) == doctest::Approx(0.0f));  // its notes lie low: a bass by what it plays
    // Again: nothing to change, no undo step.
    CHECK(s.spreadPans({}, 0.6, error).empty());
    CHECK(error.empty());
    CHECK(s.history().undo.size() == steps + 1);
    s.undo();
    CHECK(panOf(guitar) == doctest::Approx(0.0f));
    CHECK(panOf(bass) == doctest::Approx(0.3f));
    // Only the tracks named.
    CHECK(s.spreadPans({keys, pad}, 1.0, error).size() == 2);
    CHECK(panOf(keys) == doctest::Approx(-1.0f));
    CHECK(panOf(pad) == doctest::Approx(1.0f));
    CHECK(panOf(guitar) == doctest::Approx(0.0f));
    CHECK(s.spreadPans({"nothing"}, 0.6, error).empty());
    CHECK(s.spreadPans({}, 2.0, error).empty());
}

TEST_CASE("a break before a section: the bar or the beat before a marker goes silent") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string kit = s.addTrack("trigger", "Kit");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    auto sec = [&](double q) { return s.secondsAt(clock, q); };
    ClipNote n;
    n.pitch = 60, n.length = 1.0, n.velocity = 0.8f;
    s.addMidiClip(keys, 0.0, 16.0, {n});
    s.addMidiClip(kit, 0.0, 16.0, {n});
    const std::string verse = s.addMarker(sec(0.0), "Verse");
    const std::string chorus = s.addMarker(sec(8.0), "Chorus");
    // Whether anything of a track sounds in [a, b) quarters.
    auto plays = [&](const std::string& track, double a, double b) {
        for (const auto& t : s.state().tracks)
            if (t.id == track)
                for (const auto& c : t.clips)
                    if (c.start < b - 1e-6 && c.start + c.length > a + 1e-6) return true;
        return false;
    };
    std::string error;
    CHECK(s.breakBeforeSection("nothing", true, 0, error) == -1);
    CHECK(s.breakBeforeSection(verse, true, 0, error) == -1);  // nothing comes before the start
    const size_t steps = s.history().undo.size();
    // Only the drums stop for the bar.
    CHECK(s.breakBeforeSection(chorus, true, 1, error) == 1);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(!plays(kit, 4.0, 8.0));
    CHECK(plays(kit, 0.0, 4.0));
    CHECK(plays(kit, 8.0, 16.0));
    CHECK(plays(keys, 4.0, 8.0));
    // Again: nothing of the drums is left there, and no undo step is taken.
    CHECK(s.breakBeforeSection(chorus, true, 1, error) == 0);
    CHECK(s.history().undo.size() == steps + 1);
    s.undo();
    CHECK(plays(kit, 4.0, 8.0));
    // Everything stops for the last beat.
    CHECK(s.breakBeforeSection(chorus, false, 0, error) == 2);
    CHECK(!plays(keys, 7.0, 8.0));
    CHECK(!plays(kit, 7.0, 8.0));
    CHECK(plays(keys, 6.0, 7.0));
    s.undo();
    // A stop: everyone plays the last bar's first beat and leaves the rest of it empty.
    CHECK(s.breakBeforeSection(chorus, true, 0, error, true) == 2);
    CHECK(s.history().undo.back() == "Stop before a section");
    CHECK(plays(keys, 4.0, 5.0));
    CHECK(plays(kit, 4.0, 5.0));
    CHECK(!plays(keys, 5.0, 8.0));
    CHECK(!plays(kit, 5.0, 8.0));
    CHECK(plays(keys, 8.0, 9.0));
    s.undo();
    // Only the drums play the bar.
    CHECK(s.breakBeforeSection(chorus, true, 2, error) == 1);
    CHECK(!plays(keys, 4.0, 8.0));
    CHECK(plays(kit, 4.0, 8.0));
}

TEST_CASE("an ending: a held home chord after the last clip") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string bass = s.addTrack(TrackKind::Midi, "Moog");
    const std::string kit = s.addTrack("trigger", "Kit");
    const std::string empty = s.addTrack(TrackKind::Midi, "Spare");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    std::string error;
    CHECK(s.addEnding(clock, 2, error).empty());  // nothing to end yet
    ClipNote n;
    n.start = 0.0, n.length = 1.0, n.pitch = 64, n.velocity = 0.8f;
    s.addMidiClip(keys, 0.0, 6.0, {n});  // ends inside the second bar
    n.pitch = 33;
    s.addMidiClip(bass, 0.0, 4.0, {n});
    n.pitch = 36;
    s.addMidiClip(kit, 0.0, 4.0, {n});
    CHECK(s.addEnding(clock, 2, error).empty());  // no key and no chords
    CHECK(s.addEnding(clock, 0, error).empty());
    CHECK(s.addEnding("nothing", 2, error).empty());
    REQUIRE(s.setClockKey(clock, 9, "minor", error));
    const size_t steps = s.history().undo.size();
    const auto written = s.addEnding(clock, 2, error);
    REQUIRE(written.size() == 3);
    CHECK(s.history().undo.size() == steps + 1);
    for (const auto& w : written) {
        CHECK(w.track != empty);
        const Clip* clip = nullptr;
        const auto state = s.state();
        for (const auto& t : state.tracks)
            if (t.id == w.track)
                for (const auto& c : t.clips)
                    if (c.id == w.clip) clip = &c;
        REQUIRE(clip != nullptr);
        CHECK(clip->start == doctest::Approx(8.0));  // the bar line after the keys' clip
        CHECK(clip->name == "Ending");
        if (w.track == keys) {
            CHECK(w.part == "chord");
            CHECK(clip->length == doctest::Approx(8.0));
            REQUIRE(clip->notes.size() == 3);  // A minor, struck once
            for (const auto& note : clip->notes) {
                CHECK(note.start == 0.0);
                CHECK((note.pitch % 12 == 9 || note.pitch % 12 == 0 || note.pitch % 12 == 4));
            }
        }
        if (w.track == bass) {
            CHECK(w.part == "bass");
            REQUIRE(clip->notes.size() == 1);
            CHECK(clip->notes[0].pitch % 12 == 9);
        }
        if (w.track == kit) {
            CHECK(w.part == "hit");
            CHECK(clip->length == doctest::Approx(4.0));
        }
    }
    s.undo();
    for (const auto& t : s.state().tracks)
        if (t.id == keys) CHECK(t.clips.size() == 1);
}

TEST_CASE("transposing a track moves its notes once per link and leaves drums and other tracks alone") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string kit = s.addTrack("trigger", "Kit");
    const std::string a = s.addMidiClip(keys, 0.0, 4.0);
    const std::string b = s.addMidiClip(keys, 4.0, 4.0);
    ClipNote n;
    n.start = 0.0;
    n.length = 1.0;
    n.pitch = 60;
    n.velocity = 0.8f;
    REQUIRE(s.setClipNotes(keys, a, {n}));
    REQUIRE(s.setClipNotes(keys, b, {n}));
    std::string error;
    REQUIRE(s.linkClips({Session::ClipRef{keys, a}, Session::ClipRef{keys, b}}, error));
    const size_t steps = s.history().undo.size();
    CHECK(s.transposeTrack(keys, 0, error) == -1);
    CHECK(s.transposeTrack(kit, 12, error) == -1);
    CHECK(s.transposeTrack("nothing", 12, error) == -1);
    CHECK(s.history().undo.size() == steps);
    CHECK(s.transposeTrack(keys, 7, error) == 1);  // the linked pair moves once
    CHECK(s.history().undo.size() == steps + 1);
    for (const auto& t : s.state().tracks)
        if (t.id == keys)
            for (const auto& c : t.clips) {
                REQUIRE(c.notes.size() == 1);
                CHECK(c.notes[0].pitch == 67);
                CHECK(!c.link.empty());
            }
    s.undo();
    for (const auto& t : s.state().tracks)
        if (t.id == keys) CHECK(t.clips[0].notes[0].pitch == 60);
}

TEST_CASE("the song outline reads sections with their bars, chords and sounding tracks") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string kit = s.addTrack("trigger", "Kit");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    CHECK(s.songOutline(clock).empty());
    CHECK(s.songOutline("nothing").empty());
    s.addMidiClip(keys, 0.0, 16.0);
    const std::string beat = s.addMidiClip(kit, 8.0, 8.0);
    std::string error;
    double end = 0.0;
    REQUIRE(s.writeChords(clock, "C | F G | Am", 0.0, end, error));
    const std::string a = s.addMarker(0.0, "A");
    const std::string b = s.addMarker(s.secondsAt(clock, 8.0), "B");
    const size_t steps = s.history().undo.size();
    const auto outline = s.songOutline(clock);
    REQUIRE(outline.size() == 2);
    CHECK(outline[0].marker == a);
    CHECK(outline[0].name == "A");
    CHECK(outline[0].bar == 1);
    CHECK(outline[0].bars == 2);
    CHECK(outline[0].chords == "C | F G");
    CHECK(outline[0].tracks == std::vector<std::string>{keys});
    CHECK(outline[1].marker == b);
    CHECK(outline[1].bar == 3);
    CHECK(outline[1].bars == 2);
    CHECK(outline[1].chords == "Am | Am");
    CHECK(outline[1].tracks == std::vector<std::string>{keys, kit});
    CHECK(outline[1].to == doctest::Approx(s.secondsAt(clock, 16.0)));
    CHECK(s.history().undo.size() == steps);
    // A chord that starts inside a bar follows the one held into it.
    REQUIRE(s.writeChords(clock, "C", 0.0, end, error));
    std::vector<ChordPoint> chords = {{0.0, 0, "maj", -1}, {6.0, 7, "maj", -1}};
    REQUIRE(s.setChords(clock, chords, error));
    CHECK(s.songOutline(clock)[0].chords == "C | C G");
}

TEST_CASE("removing the empty tracks keeps the ones with clips and is one undo step") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string pad = s.addTrack(TrackKind::Midi, "Pad");
    const std::string kit = s.addTrack("trigger", "Kit");
    std::string error;
    CHECK(s.removeEmptyTracks(error).empty());  // all empty: nothing would be left
    CHECK(s.state().tracks.size() == 3);
    s.addMidiClip(keys, 0.0, 4.0);
    const size_t steps = s.history().undo.size();
    const auto removed = s.removeEmptyTracks(error);
    CHECK(removed == std::vector<std::string>{pad, kit});
    REQUIRE(s.state().tracks.size() == 1);
    CHECK(s.state().tracks[0].id == keys);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.removeEmptyTracks(error).empty());  // none is empty now
    CHECK(s.history().undo.size() == steps + 1);
    s.undo();
    CHECK(s.state().tracks.size() == 3);
}

TEST_CASE("fitting the parts to the chords moves every pitched part and leaves the drums") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    const std::string kit = s.addTrack("trigger", "Kit");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    const auto note = [](double start, int pitch) {
        ClipNote n;
        n.start = start;
        n.length = 1.0;
        n.pitch = pitch;
        n.velocity = 0.8f;
        return n;
    };
    const std::string chord = s.addMidiClip(keys, 0.0, 8.0, {note(0.0, 60), note(0.0, 64), note(4.0, 60), note(4.0, 64)});
    const std::string low = s.addMidiClip(bass, 4.0, 4.0, {note(0.0, 36)});
    const std::string beat = s.addMidiClip(kit, 0.0, 8.0, {note(0.0, 36), note(4.0, 37)});
    int clips = 0, notes = 0;
    std::string error;
    CHECK(!s.fitPartsToChords(clock, 0.0, 0.0, clips, notes, error));  // no chords yet
    CHECK(!s.fitPartsToChords("nothing", 0.0, 0.0, clips, notes, error));
    double end = 0.0;
    REQUIRE(s.writeChords(clock, "C | C", 0.0, end, error));
    const size_t steps = s.history().undo.size();
    REQUIRE(s.fitPartsToChords(clock, 0.0, 0.0, clips, notes, error));
    CHECK(notes == 0);  // everything fits already
    CHECK(s.history().undo.size() == steps);

    // The second bar becomes D minor: the notes there move, the drums and the first bar stay.
    REQUIRE(s.writeChords(clock, "C | Dm", 0.0, end, error));
    const size_t after = s.history().undo.size();
    REQUIRE(s.fitPartsToChords(clock, 0.0, 0.0, clips, notes, error));
    CHECK(clips == 2);
    CHECK(notes == 3);
    CHECK(s.history().undo.size() == after + 1);
    const uint16_t dm = (1u << 2) | (1u << 5) | (1u << 9);
    for (const auto& t : s.state().tracks)
        for (const auto& c : t.clips) {
            if (c.id == chord) {
                CHECK(c.notes[0].pitch == 60);
                CHECK(c.notes[1].pitch == 64);
                CHECK((dm & (1u << (c.notes[2].pitch % 12))) != 0);
                CHECK((dm & (1u << (c.notes[3].pitch % 12))) != 0);
            }
            if (c.id == low) CHECK((dm & (1u << (c.notes[0].pitch % 12))) != 0);
            if (c.id == beat) CHECK(c.notes[1].pitch == 37);
        }
    s.undo();
    // Only the clips in a stretch: the bass alone.
    REQUIRE(s.fitPartsToChords(clock, 4.0, 8.0, clips, notes, error));
    CHECK(clips == 2);  // the keys clip overlaps the stretch too
    s.undo();
    REQUIRE(s.fitPartsToChords(clock, 8.0, 12.0, clips, notes, error));
    CHECK(clips == 0);
}

TEST_CASE("slow down into the end: a tempo ramp over the last bars") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const auto keys = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    std::string error;

    // Nothing plays yet: refused, and no undo step is left behind.
    const size_t empty = s.history().undo.size();
    CHECK(s.slowIntoEnd(clock, 2, 70.0, error) < 0.0);
    CHECK(s.history().undo.size() == empty);

    const auto map = s.clockMap(clock);
    REQUIRE(map);
    const double bpm = map->bpmAt(0.0);
    const double bar = map->barQuarter(1);
    s.addMidiClip(keys, 0.0, bar * 4.0, {});
    const size_t steps = s.history().undo.size();
    CHECK(s.slowIntoEnd(clock, 0, 70.0, error) < 0.0);
    CHECK(s.slowIntoEnd(clock, 2, 20.0, error) < 0.0);
    CHECK(s.slowIntoEnd("nope", 2, 70.0, error) < 0.0);
    CHECK(s.history().undo.size() == steps);

    CHECK(s.slowIntoEnd(clock, 2, 70.0, error) == doctest::Approx(bar * 2.0));
    CHECK(s.history().undo.size() == steps + 1);
    const auto slowed = s.clockMap(clock);
    const auto& points = slowed->tempos();
    REQUIRE(points.size() == 3);
    CHECK(points[1].quarter == doctest::Approx(bar * 2.0));
    CHECK(points[1].bpm == doctest::Approx(bpm));
    CHECK(points[1].ramp);
    CHECK(points[2].quarter == doctest::Approx(bar * 4.0));
    CHECK(points[2].bpm == doctest::Approx(bpm * 0.7));
    CHECK(slowed->bpmAt(bar) == doctest::Approx(bpm));
    CHECK(slowed->bpmAt(bar * 3.0) < bpm);
    CHECK(slowed->bpmAt(bar * 3.0) > bpm * 0.7);

    // A second time is refused: the tempo changes there already.
    CHECK(s.slowIntoEnd(clock, 2, 70.0, error) < 0.0);
    CHECK(s.history().undo.size() == steps + 1);
    s.undo();
    CHECK(s.clockMap(clock)->tempos().size() == 1);
}

TEST_CASE("a build into a section: the bar before a marker grows louder") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const auto keys = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    const double bar = s.clockMap(clock)->barQuarter(1);
    std::vector<ClipNote> notes;
    for (int i = 0; i < 16; ++i) {
        ClipNote n;
        n.start = i * bar / 4.0;
        n.length = bar / 4.0;
        n.velocity = 0.8f;
        notes.push_back(n);
    }
    s.addMidiClip(keys, 0.0, bar * 4.0, notes);
    const auto chorus = s.addMarker(s.secondsAt(clock, bar * 2.0), "Chorus");
    const auto start = s.addMarker(0.0, "Intro");
    std::string error;

    const size_t steps = s.history().undo.size();
    CHECK(s.buildIntoSection("nope", 1, error) == -1);
    CHECK(s.buildIntoSection(chorus, 0, error) == -1);
    CHECK(s.buildIntoSection(chorus, 5, error) == -1);
    CHECK(s.buildIntoSection(start, 1, error) == -1);   // no room before the start
    CHECK(s.buildIntoSection(chorus, 3, error) == -1);  // only two bars lie before it
    CHECK(s.history().undo.size() == steps);

    CHECK(s.buildIntoSection(chorus, 1, error) == 4);
    CHECK(s.history().undo.size() == steps + 1);
    // What is heard from the second bar on: quieter at its start, louder at its end, untouched elsewhere.
    std::vector<float> heard(16, -1.0f);
    for (const auto& t : s.state().tracks)
        for (const auto& c : t.clips)
            for (const auto& n : c.notes)
                if (n.start >= c.offset - 1e-6 && n.start < c.offset + c.length - 1e-6)
                    heard[static_cast<size_t>(std::lround((c.start + n.start - c.offset) / (bar / 4.0)))] = n.velocity;
    for (int i = 0; i < 16; ++i) {
        if (i < 4 || i >= 8) CHECK(heard[static_cast<size_t>(i)] == doctest::Approx(0.8f));
    }
    CHECK(heard[4] == doctest::Approx(0.8 * 0.55));
    CHECK(heard[5] < heard[6]);
    CHECK(heard[7] == doctest::Approx(0.8 * (0.55 + 0.55 * 0.75)));

    s.undo();
    CHECK(s.history().undo.size() == steps);
    CHECK(s.state().tracks[0].clips.size() == 1);

    // Nothing but a pattern clip there: nothing changes and no undo step is taken.
    const auto kit = s.addTrack("trigger", "Kit");
    (void)kit;
    const size_t after = s.history().undo.size();
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks))
        if (t.id == keys) s.removeTrack(t.id);
    CHECK(s.buildIntoSection(chorus, 1, error) == 0);
    CHECK(s.history().undo.size() == after + 1);  // only the track's removal
}

TEST_CASE("arpeggio shapes from the chords: six orders for the same tones") {
    using namespace signalbox;
    const std::vector<ChordPoint> song = {{0.0, 0, "maj", -1}, {4.0, 7, "7", -1}};
    auto pitches = [&](int variation, size_t count) {
        std::vector<int> out;
        for (const auto& n : notesFromChords(song, 0.0, 8.0, ChordPart::Arpeggio, 4.0, -1, 0, variation))
            if (out.size() < count) out.push_back(n.pitch);
        return out;
    };
    CHECK(pitches(0, 4) == std::vector<int>{60, 64, 67, 60});
    CHECK(pitches(1, 4) == std::vector<int>{67, 64, 60, 67});
    CHECK(pitches(2, 5) == std::vector<int>{60, 64, 67, 64, 60});
    CHECK(pitches(3, 5) == std::vector<int>{60, 67, 64, 67, 60});
    CHECK(pitches(5, 7) == std::vector<int>{60, 64, 67, 72, 76, 79, 60});
    CHECK(pitches(6, 4) == pitches(0, 4));  // past the last shape it starts over
    // Sixteenths: twice the notes, each half as long, and the second chord starts on its own lowest tone.
    const auto fast = notesFromChords(song, 0.0, 8.0, ChordPart::Arpeggio, 4.0, -1, 0, 4);
    REQUIRE(fast.size() == 32);
    CHECK(fast[1].start == doctest::Approx(0.25));
    CHECK(fast[1].length == doctest::Approx(0.25));
    CHECK(fast[16].start == doctest::Approx(4.0));
    // Four tones up and down: the ends are not repeated.
    const auto seventh = notesFromChords(song, 4.0, 8.0, ChordPart::Arpeggio, 4.0, -1, 0, 2);
    REQUIRE(seventh.size() == 8);
    CHECK(seventh[4].pitch == seventh[2].pitch);
    CHECK(seventh[5].pitch == seventh[1].pitch);
    CHECK(seventh[6].pitch == seventh[0].pitch);
}

TEST_CASE("humanize the song: every part loosens, each clip by its own chances") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const auto keys = s.addTrack(TrackKind::Midi, "Keys");
    const auto bass = s.addTrack(TrackKind::Midi, "Bass");
    std::vector<ClipNote> notes;
    for (int i = 0; i < 8; ++i) {
        ClipNote n;
        n.start = 1.0 + i;
        n.length = 0.5;
        n.velocity = 0.7f;
        notes.push_back(n);
    }
    const auto a = s.addMidiClip(keys, 0.0, 16.0, notes);
    const auto b = s.addMidiClip(bass, 0.0, 16.0, notes);
    const auto copy = s.duplicateClip(keys, a, 16.0);
    std::string error;
    REQUIRE(s.linkClips({Session::ClipRef{keys, a}, Session::ClipRef{keys, copy}}, error));
    int changed = 0;

    const size_t steps = s.history().undo.size();
    CHECK(s.humanizeSong(0.0, 0.0f, 1, {}, changed, error) == -1);
    CHECK(s.humanizeSong(0.5, 0.1f, 1, {}, changed, error) == -1);
    CHECK(s.humanizeSong(0.02, 0.1f, 1, {"nope"}, changed, error) == -1);
    CHECK(s.history().undo.size() == steps);

    auto notesOf = [&](const std::string& track, const std::string& clip) {
        for (const auto& t : s.state().tracks)
            if (t.id == track)
                for (const auto& c : t.clips)
                    if (c.id == clip) return c.notes;
        return std::vector<ClipNote>{};
    };
    // The linked pair counts once; the two parts move differently.
    CHECK(s.humanizeSong(0.02, 0.08f, 5, {}, changed, error) == 2);
    CHECK(changed == 16);
    CHECK(s.history().undo.size() == steps + 1);
    const auto ka = notesOf(keys, a), kc = notesOf(keys, copy), kb = notesOf(bass, b);
    REQUIRE(ka.size() == 8);
    bool apart = false;
    for (size_t i = 0; i < 8; ++i) {
        CHECK(std::abs(ka[i].start - (1.0 + i)) <= 0.02 + 1e-9);
        CHECK(std::abs(ka[i].velocity - 0.7f) <= 0.08f + 1e-6f);
        CHECK(kc[i].start == doctest::Approx(ka[i].start));  // the link follows
        apart = apart || std::abs(ka[i].start - kb[i].start) > 1e-9;
    }
    CHECK(apart);
    s.undo();
    CHECK(notesOf(keys, a)[0].start == doctest::Approx(1.0));

    // Only the velocities, on one track.
    CHECK(s.humanizeSong(0.0, 0.1f, 5, {bass}, changed, error) == 1);
    CHECK(changed == 8);
    CHECK(notesOf(bass, b)[3].start == doctest::Approx(4.0));
    CHECK(notesOf(keys, a)[3].velocity == doctest::Approx(0.7f));
}

TEST_CASE("swing the song: one swing on every MIDI track in one step") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const auto keys = s.addTrack(TrackKind::Midi, "Keys");
    const auto kit = s.addTrack("trigger", "Kit");
    const auto voice = s.addTrack(TrackKind::Audio, "Voice");
    std::string error;
    auto swingOf = [&](const std::string& id) {
        for (const auto& t : s.state().tracks)
            if (t.id == id) return t.groove;
        return Groove{};
    };

    const size_t steps = s.history().undo.size();
    CHECK(s.swingSong(0.9, 0.5, {}, error) == -1);
    CHECK(s.swingSong(0.3, 0.33, {}, error) == -1);
    CHECK(s.swingSong(0.3, 0.5, {"nope"}, error) == -1);
    CHECK(s.swingSong(0.0, 0.5, {}, error) == 0);  // straight already
    CHECK(s.history().undo.size() == steps);

    CHECK(s.swingSong(0.25, 0.5, {}, error) == 2);  // the audio track is left out
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(swingOf(keys).swing == doctest::Approx(0.25));
    CHECK(swingOf(kit).grid == doctest::Approx(0.5));
    CHECK(!swingOf(voice).active());
    CHECK(s.swingSong(0.25, 0.5, {}, error) == 0);
    CHECK(s.history().undo.size() == steps + 1);

    // One track moves to sixteenths; then everything straight again.
    CHECK(s.swingSong(0.2, 0.25, {kit}, error) == 1);
    CHECK(swingOf(kit).grid == doctest::Approx(0.25));
    CHECK(swingOf(keys).grid == doctest::Approx(0.5));
    CHECK(s.swingSong(0.0, 0.25, {}, error) == 2);
    CHECK(!swingOf(keys).active());
    s.undo();
    CHECK(swingOf(keys).swing == doctest::Approx(0.25));
    CHECK(swingOf(kit).swing == doctest::Approx(0.2));
}

TEST_CASE("chords from the parts: the tracks together name the chords") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const auto bass = s.addTrack(TrackKind::Midi, "Bass");
    const auto pad = s.addTrack(TrackKind::Midi, "Pad");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == bass) clock = t.clock;
    std::string error;
    auto note = [](double start, double length, int pitch) {
        ClipNote n;
        n.start = start;
        n.length = length;
        n.pitch = pitch;
        return n;
    };
    const size_t empty = s.history().undo.size();
    CHECK(s.chordsFromParts("nope", error) == 0);
    CHECK(s.chordsFromParts(clock, error) == 0);  // nothing plays
    CHECK(s.history().undo.size() == empty);

    // Neither part holds a chord alone: the bass has the root, the pad two notes above it.
    s.addMidiClip(bass, 4.0, 8.0, {note(0.0, 4.0, 36), note(4.0, 4.0, 45)});
    s.addMidiClip(pad, 4.0, 8.0, {note(0.0, 4.0, 64), note(0.0, 4.0, 67), note(4.0, 4.0, 60), note(4.0, 4.0, 64)});
    // Chords outside the parts' stretch stay; the one inside goes.
    REQUIRE(s.setChords(clock, {ChordPoint{0.0, 5, "maj", -1}, ChordPoint{6.0, 2, "min", -1}, ChordPoint{12.0, 7, "7", -1}}, error));
    const size_t steps = s.history().undo.size();
    CHECK(s.chordsFromParts(clock, error) == 2);
    CHECK(s.history().undo.size() == steps + 1);
    std::vector<ChordPoint> chords;
    for (const auto& c : s.state().clocks)
        if (c.id == clock) chords = c.chords;
    REQUIRE(chords.size() == 4);
    CHECK(chords[0] == ChordPoint{0.0, 5, "maj", -1});
    CHECK(chords[1] == ChordPoint{4.0, 0, "maj", -1});
    CHECK(chords[2] == ChordPoint{8.0, 9, "min", -1});
    CHECK(chords[3] == ChordPoint{12.0, 7, "7", -1});
    s.undo();

    // A muted clip is not heard, and then no chord sounds anywhere.
    for (const auto& t : s.state().tracks)
        if (t.id == pad) REQUIRE(s.setClipMuted(pad, t.clips[0].id, true));
    CHECK(s.chordsFromParts(clock, error) == 0);
    CHECK(!error.empty());
}

TEST_CASE("the key from the parts reads every pitched part of the clock together") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    const std::string lead = s.addTrack(TrackKind::Midi, "Lead");
    const std::string kit = s.addTrack("trigger", "Kit");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == bass) clock = t.clock;
    auto note = [](double start, double length, int pitch) {
        ClipNote n;
        n.start = start;
        n.length = length;
        n.pitch = pitch;
        return n;
    };
    std::string error;
    const size_t empty = s.history().undo.size();
    CHECK_FALSE(s.keyFromParts(clock, error));
    CHECK_FALSE(s.keyFromParts("nothing", error));
    CHECK(s.history().undo.size() == empty);
    // G and D in the bass, the G major scale above; the kit's notes (all C sharp) are not read.
    s.addMidiClip(bass, 0.0, 8.0, {note(0, 6, 31), note(6, 2, 38)});
    const int scale[] = {67, 69, 71, 72, 74, 76, 78, 79};
    std::vector<ClipNote> tune;
    for (int i = 0; i < 8; ++i) tune.push_back(note(i, 1, scale[i]));
    s.addMidiClip(lead, 0.0, 8.0, tune);
    s.addMidiClip(kit, 0.0, 8.0, {note(0, 8, 37), note(0, 8, 49)});
    // A muted clip in another key is left out too.
    const std::string off = s.addMidiClip(lead, 8.0, 8.0, {note(0, 8, 61), note(0, 8, 65), note(0, 8, 68)});
    s.setClipMuted(lead, off, true);
    const size_t steps = s.history().undo.size();
    REQUIRE_MESSAGE(s.keyFromParts(clock, error), error);
    CHECK(s.history().undo.size() == steps + 1);
    for (const auto& c : s.state().clocks)
        if (c.id == clock) {
            CHECK(c.keyRoot == 7);
            CHECK(c.keyScale == "major");
        }
}

TEST_CASE("a slow line from the chords: thirds and sevenths, each the nearest to the last") {
    using namespace signalbox;
    // Dm7 G7 Cmaj7 A7: F holds over the first two, falls to E, then to C sharp.
    const std::vector<ChordPoint> song = {{0.0, 2, "m7", -1}, {4.0, 7, "7", -1}, {8.0, 0, "maj7", -1}, {12.0, 9, "7", -1}};
    const auto line = notesFromChords(song, 0.0, 16.0, ChordPart::Line, 4.0);
    REQUIRE(line.size() == 4);
    CHECK(line[0].pitch == 65);
    CHECK(line[1].pitch == 65);
    CHECK(line[2].pitch == 64);
    CHECK(line[3].pitch == 61);
    for (size_t i = 0; i < line.size(); ++i) {
        CHECK(line[i].start == doctest::Approx(4.0 * static_cast<double>(i)));
        CHECK(line[i].length == doctest::Approx(4.0 - 0.0625));
    }
    // Triads have no seventh: the fifth stands in, and no step is wider than a third.
    const std::vector<ChordPoint> plain = {{0.0, 0, "maj", -1}, {4.0, 5, "maj", -1}, {8.0, 7, "maj", -1}, {12.0, 9, "min", -1}};
    const auto simple = notesFromChords(plain, 0.0, 16.0, ChordPart::Line, 4.0);
    REQUIRE(simple.size() == 4);
    CHECK(simple[0].pitch == 64);  // E, the third of C
    for (size_t i = 1; i < simple.size(); ++i) CHECK(std::abs(simple[i].pitch - simple[i - 1].pitch) <= 4);
    // A stretch that starts inside a chord starts its note there.
    const auto part = notesFromChords(song, 2.0, 8.0, ChordPart::Line, 4.0);
    REQUIRE(part.size() == 2);
    CHECK(part[0].start == doctest::Approx(0.0));
    CHECK(part[1].start == doctest::Approx(2.0));
}

TEST_CASE("a section softer or louder: its notes scale, the rest of the song stays") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const auto keys = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    const double bar = s.clockMap(clock)->barQuarter(1);
    std::vector<ClipNote> notes;
    for (int i = 0; i < 16; ++i) {
        ClipNote n;
        n.start = i * bar / 4.0;
        n.length = bar / 4.0;
        n.velocity = 0.8f;
        notes.push_back(n);
    }
    s.addMidiClip(keys, 0.0, bar * 4.0, notes);
    const auto verse = s.addMarker(0.0, "Verse");
    const auto chorus = s.addMarker(s.secondsAt(clock, bar * 2.0), "Chorus");
    std::string error;
    const size_t steps = s.history().undo.size();
    CHECK(s.sectionDynamics("nope", 0.8, error) == -1);
    CHECK(s.sectionDynamics(verse, 1.0, error) == -1);
    CHECK(s.sectionDynamics(verse, 0.1, error) == -1);
    CHECK(s.sectionDynamics(verse, 2.5, error) == -1);
    CHECK(s.history().undo.size() == steps);

    auto heard = [&] {
        std::vector<float> out(16, -1.0f);
        for (const auto& t : s.state().tracks)
            for (const auto& c : t.clips)
                for (const auto& n : c.notes)
                    if (n.start >= c.offset - 1e-6 && n.start < c.offset + c.length - 1e-6)
                        out[static_cast<size_t>(std::lround((c.start + n.start - c.offset) / (bar / 4.0)))] = n.velocity;
        return out;
    };
    CHECK(s.sectionDynamics(verse, 0.5, error) == 8);
    CHECK(s.history().undo.size() == steps + 1);
    auto now = heard();
    for (int i = 0; i < 16; ++i) CHECK(now[static_cast<size_t>(i)] == doctest::Approx(i < 8 ? 0.4f : 0.8f));
    // Louder stops at full velocity.
    CHECK(s.sectionDynamics(chorus, 2.0, error) == 8);
    now = heard();
    for (int i = 8; i < 16; ++i) CHECK(now[static_cast<size_t>(i)] == doctest::Approx(1.0f));
    s.undo();
    s.undo();
    CHECK(s.history().undo.size() == steps);
    CHECK(s.state().tracks[0].clips.size() == 1);
}

TEST_CASE("a bass line on the kick drum: the chord's bass note wherever the kick hits") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    const std::string kit = s.addTrack("trigger", "Kit");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == bass) clock = t.clock;
    auto note = [](double start, double length, int pitch) {
        ClipNote n;
        n.start = start;
        n.length = length;
        n.pitch = pitch;
        return n;
    };
    std::string error;
    REQUIRE(s.setChords(clock, {{0.0, 0, "maj", -1}, {2.0, 5, "maj", 9}}, error));  // C, then F over A
    // No kick yet: refused, and no undo step.
    const size_t steps = s.history().undo.size();
    CHECK(s.clipFromChords(bass, ChordPart::BassKick, 0.0, 4.0, error).empty());
    CHECK(error.find("kick") != std::string::npos);
    CHECK(s.history().undo.size() == steps);
    // Kick on 1, the and of 2, 3 and the last sixteenth; snare on 2 and 4.
    s.addMidiClip(kit, 0.0, 4.0, {note(0, 0.25, 36), note(1, 0.25, 38), note(1.5, 0.25, 36), note(2, 0.25, 36), note(3, 0.25, 38), note(3.75, 0.25, 36)});
    const size_t before = s.history().undo.size();
    const std::string id = s.clipFromChords(bass, ChordPart::BassKick, 0.0, 4.0, error);
    REQUIRE_MESSAGE(!id.empty(), error);
    CHECK(s.history().undo.size() == before + 1);
    for (const auto& t : s.state().tracks) {
        if (t.id != bass) continue;
        REQUIRE(t.clips.size() == 1);
        const auto& c = t.clips[0];
        CHECK(c.name == "Bass line");
        REQUIRE(c.notes.size() == 4);
        CHECK(c.notes[0].start == doctest::Approx(0.0));
        CHECK(c.notes[0].pitch == 36);  // C
        CHECK(c.notes[0].length == doctest::Approx(0.9));
        CHECK(c.notes[1].start == doctest::Approx(1.5));
        CHECK(c.notes[1].pitch == 36);
        CHECK(c.notes[1].length == doctest::Approx(0.45));
        CHECK(c.notes[2].start == doctest::Approx(2.0));
        CHECK(c.notes[2].pitch == 33);  // A, the slash chord's bass note
        CHECK(c.notes[3].start == doctest::Approx(3.75));
        CHECK(c.notes[3].length == doctest::Approx(0.225));
    }
    // The pure helper: hits given twice count once, and hits outside the stretch are left out.
    const std::vector<ChordPoint> chords = {{0.0, 7, "7", -1}};
    const auto line = bassOnHits(chords, 4.0, 8.0, {4.0, 4.005, 6.0, 9.0, 2.0});
    REQUIRE(line.size() == 2);
    CHECK(line[0].start == doctest::Approx(0.0));
    CHECK(line[1].start == doctest::Approx(2.0));
    CHECK(line[0].pitch == 31);  // G
}

TEST_CASE("a pedal note under the chords: the key's first note, or the first chord's root") {
    using namespace signalbox;
    const std::vector<ChordPoint> song = {{0.0, 2, "m7", -1}, {4.0, 7, "7", -1}, {8.0, 0, "maj7", -1}};
    // No key: D, the first chord's root, under all three, struck again at each chord.
    const auto held = notesFromChords(song, 0.0, 12.0, ChordPart::Pedal, 4.0);
    REQUIRE(held.size() == 3);
    for (size_t i = 0; i < held.size(); ++i) {
        CHECK(held[i].pitch == 38);
        CHECK(held[i].start == doctest::Approx(4.0 * static_cast<double>(i)));
        CHECK(held[i].length == doctest::Approx(4.0 - 0.0625));
    }
    // In C major it is C, whatever the first chord.
    const auto inKey = notesFromChords(song, 0.0, 12.0, ChordPart::Pedal, 4.0, 0, 0xAB5);
    REQUIRE(inKey.size() == 3);
    for (const auto& n : inKey) CHECK(n.pitch == 36);
    // A stretch that starts inside the second chord takes that chord's root.
    const auto part = notesFromChords(song, 6.0, 12.0, ChordPart::Pedal, 4.0);
    REQUIRE(part.size() == 2);
    CHECK(part[0].pitch == 43);
    CHECK(part[0].start == doctest::Approx(0.0));
    CHECK(part[1].pitch == 43);
    CHECK(part[1].start == doctest::Approx(2.0));
}

TEST_CASE("a bass line in octaves: low on the beat, an octave up between the beats") {
    using namespace signalbox;
    const std::vector<ChordPoint> song = {{0.0, 0, "maj", -1}, {2.0, 9, "min", 4}};
    const auto line = notesFromChords(song, 0.0, 4.0, ChordPart::BassOctaves, 4.0);
    REQUIRE(line.size() == 8);
    const int want[] = {36, 48, 36, 48, 28, 40, 28, 40};  // C, then the E under A minor over E
    for (size_t i = 0; i < line.size(); ++i) {
        CHECK(line[i].pitch == want[i]);
        CHECK(line[i].start == doctest::Approx(0.5 * static_cast<double>(i)));
        CHECK(line[i].length == doctest::Approx(0.4375));
    }
}

TEST_CASE("a clip in a few facts: range, voices, grid, chords and key") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock, error;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    auto note = [](double start, double length, int pitch) {
        ClipNote n;
        n.start = start;
        n.length = length;
        n.pitch = pitch;
        return n;
    };
    // C major then A minor, a bar each, with one F sharp passing on an eighth.
    const std::string clip = s.addMidiClip(keys, 0.0, 8.0,
                                           {note(0, 4, 48), note(0, 4, 52), note(0, 4, 55), note(3.5, 0.5, 66), note(4, 4, 45),
                                            note(4, 4, 48), note(4, 4, 52)});
    Session::ClipSummary d;
    REQUIRE(s.describeClip(keys, clip, d, error));
    CHECK(d.notes == 7);
    CHECK(d.bars == doctest::Approx(2.0));
    CHECK(d.low == 45);
    CHECK(d.high == 66);
    CHECK(d.voices == 4);
    CHECK(d.grid == doctest::Approx(0.5));
    CHECK(!d.drums);
    REQUIRE(d.chords.size() == 2);
    CHECK(d.chords[0] == "C");
    CHECK(d.chords[1] == "Am");
    CHECK(d.outside == -1);  // the clock has no key yet
    CHECK(d.text.find("7 notes over 2 bars, A2 to F#4, up to 4 at once, starting on eighths.") != std::string::npos);
    CHECK(d.text.find("It plays C, Am.") != std::string::npos);

    REQUIRE(s.setClockKey(clock, 0, "major", error));
    REQUIRE(s.describeClip(keys, clip, d, error));
    CHECK(d.outside == 2);  // half a quarter of 24.5
    CHECK(d.text.find("2 percent of its note time is outside C Major.") != std::string::npos);
    const size_t steps = s.history().undo.size();
    REQUIRE(s.describeClip(keys, clip, d, error));
    CHECK(s.history().undo.size() == steps);

    // A drum track: the facts about the rhythm, nothing about harmony.
    const std::string kit = s.addTrack("trigger", "Kit");
    const std::string beat = s.addMidiClip(kit, 0.0, 4.0, {note(0, 0.25, 36), note(1, 0.25, 38), note(2, 0.25, 36), note(3, 0.25, 38)});
    REQUIRE(s.describeClip(kit, beat, d, error));
    CHECK(d.drums);
    CHECK(d.voices == 1);
    CHECK(d.grid == doctest::Approx(1.0));
    CHECK(d.chords.empty());
    CHECK(d.keyRoot == -1);
    // An empty clip, and a clip that is not there.
    const std::string empty = s.addMidiClip(keys, 8.0, 4.0, {});
    REQUIRE(s.describeClip(keys, empty, d, error));
    CHECK(d.notes == 0);
    CHECK(d.low == -1);
    CHECK(!s.describeClip(keys, "nope", d, error));
}

TEST_CASE("a section broken down to its drums and built back up") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string kit = s.addTrack("trigger", "Kit");
    const std::string low = s.addTrack(TrackKind::Midi, "Low");
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock, error;
    for (const auto& t : s.state().tracks)
        if (t.id == kit) clock = t.clock;
    auto note = [](int pitch) {
        ClipNote n;
        n.start = 0.0;
        n.length = 1.0;
        n.pitch = pitch;
        return std::vector<ClipNote>{n};
    };
    s.addMidiClip(kit, 0.0, 12.0, note(36));
    s.addMidiClip(low, 0.0, 12.0, note(36));
    s.addMidiClip(keys, 0.0, 12.0, note(64));
    s.addMarker(s.secondsAt(clock, 0.0), "Intro");
    const std::string verse = s.addMarker(s.secondsAt(clock, 4.0), "Verse");
    s.addMarker(s.secondsAt(clock, 8.0), "Chorus");
    // Which tracks sound in the verse: a part that was never silenced there is still one long clip.
    auto sounding = [&] {
        std::string out;
        for (const auto& t : s.state().tracks)
            for (const auto& c : t.clips)
                if (c.start < 4.0 + 1e-6 && c.start + c.length > 8.0 - 1e-6 && !c.muted) out += t.name + " ";
        return out;
    };
    const size_t steps = s.history().undo.size();
    CHECK(s.breakDownSection(verse, "some", error) == -1);
    CHECK(s.breakDownSection("nothing", "drums", error) == -1);
    CHECK(s.breakDownSection(verse, "all", error) == 0);  // everything plays already
    CHECK(s.history().undo.size() == steps);
    CHECK(s.breakDownSection(verse, "drums", error) == 2);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(sounding() == "Kit ");
    CHECK(s.breakDownSection(verse, "rhythm", error) == 1);
    CHECK(sounding() == "Kit Low ");
    CHECK(s.breakDownSection(verse, "noDrums", error) == 2);
    CHECK(sounding() == "Low Keys ");
    CHECK(s.breakDownSection(verse, "all", error) == 1);
    CHECK(sounding() == "Kit Low Keys ");
    s.undo();
    CHECK(sounding() == "Low Keys ");
    // Without a drum track there is nothing to break down to.
    s.removeTrack(kit);
    CHECK(s.breakDownSection(verse, "drums", error) == -1);
    CHECK(error.find("drum") != std::string::npos);
}

TEST_CASE("sections marked from where the playing tracks change") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string drums = s.addTrack("trigger", "Kit");
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock, error;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    CHECK(s.markSectionsFromClips(clock, error).empty());  // nothing plays yet
    // Keys alone for two bars, a bar of silence, both for two bars, keys alone again for one.
    s.addMidiClip(keys, 0.0, 8.0, {});
    s.addMidiClip(keys, 12.0, 12.0, {});
    s.addMidiClip(drums, 12.0, 8.0, {});
    CHECK(s.markSectionsFromClips("nope", error).empty());
    const size_t steps = s.history().undo.size();
    const auto ids = s.markSectionsFromClips(clock, error);
    REQUIRE(ids.size() == 3);
    CHECK(s.history().undo.size() == steps + 1);
    const auto markers = s.markers();
    REQUIRE(markers.size() == 3);
    const char* names[] = {"A", "B", "A"};
    const double bars[] = {0.0, 3.0, 5.0};
    for (size_t i = 0; i < 3; ++i) {
        CHECK(markers[i].name == names[i]);
        CHECK(markers[i].seconds == doctest::Approx(s.secondsAt(clock, bars[i] * 4.0)));
        CHECK(markers[i].colour == (i == 1 ? 1 : 0));
    }
    CHECK(s.markSectionsFromClips(clock, error).empty());  // there are markers now
    CHECK(error.find("markers already") != std::string::npos);
    s.undo();
    CHECK(s.markers().empty());
}

TEST_CASE("strummed chords: down, down up, up down up from the bar line") {
    using namespace signalbox;
    const std::vector<ChordPoint> song = {{0.0, 0, "maj7", -1}, {2.0, 9, "min", -1}};
    const auto strum = notesFromChords(song, 0.0, 4.0, ChordPart::Strum, 4.0);
    // Strokes at 0 and 1 (down, four notes of Cmaj7), 1.5 (up, three), then A minor: 2.5 up, 3 down, 3.5 up.
    std::vector<std::pair<double, int>> strokes;  // where each stroke starts, and how many notes it has
    for (const auto& n : strum) {
        const double at = std::round(n.start * 2.0) / 2.0;
        if (strokes.empty() || std::abs(strokes.back().first - at) > 1e-6) strokes.emplace_back(at, 0);
        ++strokes.back().second;
        CHECK(n.start - at >= -1e-9);
        CHECK(n.start - at < 0.1);
        CHECK(n.length >= 0.1);
    }
    const std::vector<std::pair<double, int>> want = {{0.0, 4}, {1.0, 4}, {1.5, 3}, {2.5, 3}, {3.0, 3}, {3.5, 3}};
    CHECK(strokes == want);
    // A down stroke rises and is louder than an up stroke, which falls.
    CHECK(strum[0].pitch < strum[1].pitch);
    CHECK(strum[8].pitch > strum[9].pitch);
    CHECK(strum[0].velocity > strum[8].velocity);
    CHECK(strum[0].start < strum[1].start);
    // No stroke of the first chord rings into the second.
    for (const auto& n : strum)
        if (n.start < 2.0) CHECK(n.start + n.length <= 2.0 + 1e-9);
    // A stretch that starts in the middle of a bar keeps the pattern's place in the bar.
    const auto late = notesFromChords(song, 3.0, 4.0, ChordPart::Strum, 4.0);
    REQUIRE(!late.empty());
    CHECK(late.front().start == doctest::Approx(0.0));
}

TEST_CASE("a section's drums go to half time or double time") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string kit = s.addTrack("trigger", "Kit");
    const std::string hats = s.addTrack("trigger", "Hats");
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock, error;
    for (const auto& t : s.state().tracks)
        if (t.id == kit) clock = t.clock;
    std::vector<ClipNote> beat;
    for (int q = 0; q < 12; ++q) {
        ClipNote n;
        n.start = q;
        n.length = 0.25;
        n.pitch = q % 2 == 0 ? 36 : 38;
        beat.push_back(n);
    }
    s.addMidiClip(kit, 0.0, 12.0, beat);
    const std::string hatClip = s.addMidiClip(hats, 0.0, 12.0, {});
    REQUIRE(s.setClipPattern(hats, hatClip, "hh*4", 4.0, error));
    ClipNote held;
    held.start = 0.0;
    held.length = 12.0;
    held.pitch = 60;
    s.addMidiClip(keys, 0.0, 12.0, {held});
    s.addMarker(s.secondsAt(clock, 0.0), "Intro");
    const std::string verse = s.addMarker(s.secondsAt(clock, 4.0), "Verse");
    s.addMarker(s.secondsAt(clock, 8.0), "Chorus");
    // What a track plays in the verse, as "quarter:pitch" from the verse's start.
    auto verseOf = [&](const std::string& track) {
        std::string out;
        for (const auto& t : s.state().tracks)
            if (t.id == track)
                for (const auto& c : t.clips)
                    if (std::abs(c.start - 4.0) < 1e-6 && std::abs(c.length - 4.0) < 1e-6)
                        for (const auto& n : c.notes)
                            if (n.start >= c.offset - 1e-9 && n.start < c.offset + c.length - 1e-9)
                                out += std::to_string(static_cast<int>(std::lround((n.start - c.offset) * 100))) + ":" + std::to_string(n.pitch) + " ";
        return out;
    };
    auto clipsOn = [&](const std::string& track) {
        for (const auto& t : s.state().tracks)
            if (t.id == track) return t.clips.size();
        return size_t{0};
    };
    const size_t steps = s.history().undo.size();
    CHECK(s.sectionDrumFeel("nothing", true, error) == -1);
    CHECK(s.history().undo.size() == steps);

    // Half time: the first two beats of the verse fill it, the snare on its third beat.
    CHECK(s.sectionDrumFeel(verse, true, error) == 2);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Half-time drums");
    CHECK(verseOf(kit) == "0:36 200:38 ");
    CHECK(clipsOn(kit) == 3);
    CHECK(clipsOn(keys) == 1);  // the other parts are not cut
    // The pattern keeps its text: four hats now take two bars, so the verse hears two of them.
    for (const auto& t : s.state().tracks)
        if (t.id == hats)
            for (const auto& c : t.clips)
                if (std::abs(c.start - 4.0) < 1e-6) {
                    CHECK(c.pattern == "hh*4");
                    CHECK(c.loopLength == doctest::Approx(8.0));
                }
    s.undo();
    CHECK(clipsOn(kit) == 1);

    // Double time: the verse's beat twice, each time in half the verse.
    CHECK(s.sectionDrumFeel(verse, false, error) == 2);
    CHECK(s.history().undo.back() == "Double-time drums");
    CHECK(verseOf(kit) == "0:36 50:38 100:36 150:38 200:36 250:38 300:36 350:38 ");
    s.undo();

    // No drums in the section: refused, with no undo step.
    s.removeTrack(kit);
    s.removeTrack(hats);
    const size_t after = s.history().undo.size();
    CHECK(s.sectionDrumFeel(verse, true, error) == -1);
    CHECK(error.find("drum") != std::string::npos);
    CHECK(s.history().undo.size() == after);
}

TEST_CASE("a clip is split into a call and an answer on two tracks") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string lead = s.addTrack(TrackKind::Midi, "Lead");
    std::vector<ClipNote> line;
    for (int q = 0; q < 16; ++q) {
        ClipNote n;
        n.start = q;
        n.length = 0.5;
        n.pitch = 60 + q;
        line.push_back(n);
    }
    const std::string clip = s.addMidiClip(lead, 8.0, 16.0, line);
    auto pitches = [&](const std::string& track) {
        std::string out;
        for (const auto& t : s.state().tracks)
            if (t.id == track)
                for (const auto& c : t.clips)
                    for (const auto& n : c.notes) out += std::to_string(n.pitch - 60) + " ";
        return out;
    };
    std::string error, answer;
    const size_t steps = s.history().undo.size();
    CHECK(s.callAndAnswer(lead, clip, 3, answer, error).empty());
    CHECK(s.callAndAnswer(lead, "nothing", 1, answer, error).empty());
    CHECK(s.history().undo.size() == steps);

    // Bar for bar: the clip keeps bars one and three, the new track right below it plays two and four.
    const std::string other = s.callAndAnswer(lead, clip, 1, answer, error);
    REQUIRE(!other.empty());
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(pitches(lead) == "0 1 2 3 8 9 10 11 ");
    CHECK(pitches(other) == "4 5 6 7 12 13 14 15 ");
    REQUIRE(s.state().tracks.size() == 2);
    CHECK(s.state().tracks[1].id == other);
    CHECK(s.state().tracks[1].name == "Lead answer");
    REQUIRE(s.state().tracks[1].clips.size() == 1);
    CHECK(s.state().tracks[1].clips[0].id == answer);
    CHECK(s.state().tracks[1].clips[0].start == doctest::Approx(8.0));
    CHECK(s.state().tracks[1].clips[0].length == doctest::Approx(16.0));
    s.undo();
    CHECK(s.state().tracks.size() == 1);
    CHECK(pitches(lead).size() > 30);

    // Two bars each.
    const std::string twos = s.callAndAnswer(lead, clip, 2, answer, error);
    REQUIRE(!twos.empty());
    CHECK(pitches(lead) == "0 1 2 3 4 5 6 7 ");
    CHECK(pitches(twos) == "8 9 10 11 12 13 14 15 ");
    s.undo();

    // Four bars each leaves the answer nothing in a clip of four bars: refused, nothing made.
    CHECK(s.callAndAnswer(lead, clip, 4, answer, error).empty());
    CHECK(error.find("trade") != std::string::npos);
    CHECK(s.state().tracks.size() == 1);
    CHECK(s.history().undo.size() == steps);
}

TEST_CASE("a count-in is a bar of clicks before the song") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock, error, clip;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    ClipNote n;
    n.start = 0.0;
    n.length = 1.0;
    n.pitch = 60;
    s.addMidiClip(keys, 0.0, 8.0, {n});
    const size_t steps = s.history().undo.size();
    // No drum track yet: refused, nothing moves.
    CHECK(s.addCountIn(clock, 1, clip, error).empty());
    CHECK(error.find("drum") != std::string::npos);
    CHECK(s.addCountIn(clock, 3, clip, error).empty());
    CHECK(s.addCountIn("nothing", 1, clip, error).empty());
    CHECK(s.history().undo.size() == steps);

    const std::string kit = s.addTrack("trigger", "Kit");
    const size_t withKit = s.history().undo.size();
    CHECK(s.addCountIn(clock, 2, clip, error) == kit);
    CHECK(s.history().undo.size() == withKit + 1);
    CHECK(s.history().undo.back() == "Add a count-in");
    for (const auto& t : s.state().tracks) {
        if (t.id == keys) {
            REQUIRE(t.clips.size() == 1);
            CHECK(t.clips[0].start == doctest::Approx(8.0));  // two bars later
        }
        if (t.id == kit) {
            REQUIRE(t.clips.size() == 1);
            CHECK(t.clips[0].id == clip);
            CHECK(t.clips[0].name == "Count-in");
            CHECK(t.clips[0].start == doctest::Approx(0.0));
            CHECK(t.clips[0].length == doctest::Approx(8.0));
            // "One, two" and then "one two three four".
            std::string at;
            for (const auto& note : t.clips[0].notes) at += std::to_string(static_cast<int>(std::lround(note.start))) + " ";
            CHECK(at == "0 2 4 5 6 7 ");
        }
    }
    s.undo();
    for (const auto& t : s.state().tracks) {
        if (t.id == keys) CHECK(t.clips[0].start == doctest::Approx(0.0));
        if (t.id == kit) CHECK(t.clips.empty());
    }
}


TEST_CASE("a count-in clicks on the meter's own beats") {
    using namespace signalbox;
    // meter, bars, where the clicks fall in quarters
    struct Row {
        int numerator, denominator, bars;
        std::vector<double> at;
    };
    const std::vector<Row> rows = {
        {3, 4, 1, {0, 1, 2}},
        {6, 8, 1, {0, 0.5, 1, 1.5, 2, 2.5}},            // the six eighths, not three quarters across the bar
        {6, 8, 2, {0, 1.5, 3, 3.5, 4, 4.5, 5, 5.5}},    // the two dotted beats, then the eighths
        {12, 8, 1, {0, 1.5, 3, 4.5}},                   // the four dotted beats
        {12, 8, 2, {0, 3, 6, 7.5, 9, 10.5}},
        {9, 8, 1, {0, 1.5, 3}},
        {7, 8, 1, {0, 0.5, 1, 1.5, 2, 2.5, 3}},
        {5, 4, 1, {0, 1, 2, 3, 4}},
    };
    for (const auto& row : rows) {
        CAPTURE(row.numerator);
        CAPTURE(row.bars);
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
        const std::string kit = s.addTrack("trigger", "Kit");
        std::string clock, error, clip;
        for (const auto& t : s.state().tracks)
            if (t.id == kit) clock = t.clock;
        REQUIRE(s.setMeter(clock, row.numerator, row.denominator));
        REQUIRE_MESSAGE(s.addCountIn(clock, row.bars, clip, error) == kit, error);
        for (const auto& t : s.state().tracks) {
            if (t.id != kit) continue;
            REQUIRE(t.clips.size() == 1);
            std::vector<double> at;
            for (const auto& note : t.clips[0].notes) at.push_back(note.start);
            std::sort(at.begin(), at.end());
            REQUIRE(at.size() == row.at.size());
            for (size_t i = 0; i < at.size(); ++i) CHECK(at[i] == doctest::Approx(row.at[i]));
        }
    }
}

TEST_CASE("a turnaround writes the dominant of a section's first chord in the bar before") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock, error;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    const std::string chorus = s.addMarker(s.secondsAt(clock, 8.0), "Chorus");
    const std::string intro = s.addMarker(0.0, "Intro");
    ChordPoint chord;
    const size_t steps = s.history().undo.size();
    // Neither chords nor key, no bar before the start, an unknown marker: refused without an undo step.
    CHECK(s.turnaroundBeforeSection(chorus, true, chord, error) == -1);
    CHECK(s.turnaroundBeforeSection(intro, true, chord, error) == -1);
    CHECK(s.turnaroundBeforeSection("nothing", true, chord, error) == -1);
    CHECK(s.history().undo.size() == steps);

    double end = 0.0;
    REQUIRE(s.writeChords(clock, "Dm | Bb | F", 0.0, end, error));
    const size_t written = s.history().undo.size();
    CHECK(s.turnaroundBeforeSection(chorus, true, chord, error) == 0);  // no notes there to move
    CHECK(chord.root == 0);  // C7 leads into F
    CHECK(chord.type == "7");
    CHECK(chord.quarter == doctest::Approx(4.0));
    CHECK(s.history().undo.size() == written + 1);
    CHECK(s.history().undo.back() == "Turnaround");
    std::string lane;
    for (const auto& c : s.state().clocks)
        if (c.id == clock)
            for (const auto& p : c.chords) lane += chordName(p.root, p.type) + "@" + std::to_string(static_cast<int>(p.quarter)) + " ";
    CHECK(lane == "Dm@0 C7@4 F@8 ");
    // The bar holds it now.
    CHECK(s.turnaroundBeforeSection(chorus, true, chord, error) == -1);
    CHECK(s.history().undo.size() == written + 1);
}

TEST_CASE("a section's tracks are brought in one by one") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string kit = s.addTrack("trigger", "Kit");
    std::string clock, error;
    for (const auto& t : s.state().tracks)
        if (t.id == kit) clock = t.clock;
    ClipNote n;
    n.start = 0.0;
    n.length = 1.0;
    n.pitch = 64;
    s.addMidiClip(keys, 0.0, 16.0, {n});
    const std::string intro = s.addMarker(0.0, "Intro");
    const size_t steps = s.history().undo.size();
    // One track is nothing to stagger.
    CHECK(s.staggerSection(intro, false, error) == -1);
    CHECK(s.staggerSection("nothing", false, error) == -1);
    CHECK(s.history().undo.size() == steps);
    n.pitch = 36;
    s.addMidiClip(kit, 0.0, 16.0, {n});
    const size_t withKit = s.history().undo.size();
    auto mutedUntil = [&](const std::string& track) {
        double until = 0.0;
        for (const auto& t : s.state().tracks)
            if (t.id == track)
                for (const auto& c : t.clips)
                    if (c.muted) until = std::max(until, c.start + c.length);
        return until;
    };
    // Four bars, two tracks: the kit plays from the start although it is the lower track, the keys wait two bars.
    CHECK(s.staggerSection(intro, false, error) == 1);
    CHECK(s.history().undo.size() == withKit + 1);
    CHECK(s.history().undo.back() == "Bring the tracks in");
    CHECK(mutedUntil(kit) == doctest::Approx(0.0));
    CHECK(mutedUntil(keys) == doctest::Approx(8.0));
    s.undo();
    CHECK(mutedUntil(keys) == doctest::Approx(0.0));
    // Out: the keys leave for the last two bars.
    CHECK(s.staggerSection(intro, true, error) == 1);
    CHECK(mutedUntil(keys) == doctest::Approx(16.0));
    CHECK(mutedUntil(kit) == doctest::Approx(0.0));
}

TEST_CASE("two tracks trade their parts") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    const std::string kit = s.addTrack("trigger", "Kit");
    ClipNote n;
    n.start = 0.0;
    n.length = 1.0;
    n.pitch = 64;
    const std::string high = s.addMidiClip(keys, 0.0, 4.0, {n});
    const std::string high2 = s.addMidiClip(keys, 8.0, 4.0, {n});
    n.pitch = 36;
    const std::string low = s.addMidiClip(bass, 4.0, 4.0, {n});
    s.addMidiClip(kit, 0.0, 4.0, {n});
    auto ids = [&](const std::string& track) {
        std::string out;
        for (const auto& t : s.state().tracks)
            if (t.id == track)
                for (const auto& c : t.clips) out += c.id + "@" + std::to_string(static_cast<int>(c.start)) + " ";
        return out;
    };
    std::string error;
    const size_t steps = s.history().undo.size();
    CHECK(s.swapTrackClips(keys, keys, error) == -1);
    CHECK(s.swapTrackClips(keys, "nothing", error) == -1);
    CHECK(s.swapTrackClips(keys, kit, error) == -1);  // notes and drums do not trade
    CHECK(s.history().undo.size() == steps);

    CHECK(s.swapTrackClips(keys, bass, error) == 3);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Trade parts");
    CHECK(ids(keys) == low + "@4 ");
    CHECK(ids(bass) == high + "@0 " + high2 + "@8 ");
    // Again trades them back; undo does too.
    CHECK(s.swapTrackClips(bass, keys, error) == 3);
    CHECK(ids(bass) == low + "@4 ");
    s.undo();
    s.undo();
    CHECK(ids(keys) == high + "@0 " + high2 + "@8 ");
}

TEST_CASE("a pickup walks up the scale into a section's first note") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string lead = s.addTrack(TrackKind::Midi, "Lead");
    const std::string kit = s.addTrack("trigger", "Kit");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == lead) clock = t.clock;
    std::string error, clip;
    // Bar one runs to the marker; the section starts on a rolled C major chord whose top note is G4.
    s.addMidiClip(lead, 0.0, 4.0, {{0.0, 4.0, 60, 0.8f}});
    s.addMidiClip(lead, 4.0, 4.0, {{0.0, 2.0, 60, 0.8f}, {0.03, 2.0, 64, 0.8f}, {0.06, 2.0, 67, 0.8f}, {2.0, 1.0, 72, 0.8f}});
    const std::string marker = s.addMarker(s.secondsAt(clock, 4.0), "Chorus");
    const std::string start = s.addMarker(0.0, "Verse");

    // Neither key nor chords: nothing to take the notes from.
    CHECK(s.pickupIntoSection(marker, lead, clip, error) == -1);
    CHECK(s.pickupIntoSection("nope", lead, clip, error) == -1);
    CHECK(s.pickupIntoSection(marker, kit, clip, error) == -1);
    REQUIRE(s.setClockKey(clock, 0, "major", error));
    CHECK(s.pickupIntoSection(start, lead, clip, error) == -1);  // no room before the start

    const size_t steps = s.history().undo.size();
    REQUIRE(s.pickupIntoSection(marker, lead, clip, error) == 3);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Pickup");
    const Clip* made = nullptr;
    const Clip* before = nullptr;
    for (const auto& t : s.state().tracks)
        if (t.id == lead)
            for (const auto& c : t.clips) {
                if (c.id == clip) made = &c;
                else if (c.start < 1e-9) before = &c;
            }
    REQUIRE(made);
    CHECK(made->name == "Pickup");
    CHECK(made->start == doctest::Approx(2.5));
    CHECK(made->length == doctest::Approx(1.5));
    REQUIRE(made->notes.size() == 3);
    CHECK(made->notes[0].pitch == 62);
    CHECK(made->notes[1].pitch == 64);
    CHECK(made->notes[2].pitch == 65);
    CHECK(made->notes[2].start == doctest::Approx(1.0));
    CHECK(made->notes[2].velocity > made->notes[0].velocity);
    CHECK(made->notes[2].velocity < 0.8f);
    // The long note before it was cut to make room.
    REQUIRE(before);
    CHECK(before->length == doctest::Approx(2.5));

    // Without a key the chord at the marker gives the scale: A minor has no F sharp but a G below A.
    s.undo();
    REQUIRE(s.setClockKey(clock, 0, "", error));
    double chordsEnd = 0.0;
    REQUIRE(s.writeChords(clock, "C | Am", 0.0, chordsEnd, error));
    REQUIRE(s.pickupIntoSection(marker, lead, clip, error) == 3);
    for (const auto& t : s.state().tracks)
        if (t.id == lead)
            for (const auto& c : t.clips)
                if (c.id == clip) {
                    REQUIRE(c.notes.size() == 3);
                    CHECK(c.notes[0].pitch == 62);
                    CHECK(c.notes[2].pitch == 65);
                }
}

TEST_CASE("chords typed as numerals are written in the key where the text starts") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string clock = s.state().clocks.front().id;
    std::string error;
    double end = 0.0;
    CHECK_FALSE(s.writeChords(clock, "I | V | vi | IV", 0.0, end, error));
    CHECK(error.find("no key") != std::string::npos);
    REQUIRE(s.setClockKey(clock, 7, "major", error));  // G major
    REQUIRE(s.writeChords(clock, "I | V | vi | IV", 0.0, end, error));
    std::vector<ChordPoint> chords;
    for (const auto& c : s.state().clocks)
        if (c.id == clock) chords = c.chords;
    REQUIRE(chords.size() == 4);
    CHECK(chordName(chords[0].root, chords[0].type) == "G");
    CHECK(chordName(chords[1].root, chords[1].type) == "D");
    CHECK(chordName(chords[2].root, chords[2].type) == "Em");
    CHECK(chordName(chords[3].root, chords[3].type) == "C");
    CHECK(end == doctest::Approx(16.0));
}

TEST_CASE("the chord chart lays the song's chords out by section, four bars to a line") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    std::string error;
    double end = 0.0;
    CHECK(s.chordChart(clock, false).empty());  // no chords yet
    CHECK(s.chordChart("nope", false).empty());
    REQUIRE(s.writeChords(clock, "C | C | F G | G | Am | Am | F | G7", 0.0, end, error));
    // No sections: the chord lane as it stands.
    const std::string plain = s.chordChart(clock, false);
    CHECK(plain.find("120 BPM, 4/4\n\n| C | % | F G | G |\n| Am | % | F | G7 |\n") != std::string::npos);

    REQUIRE(s.setClockKey(clock, 0, "major", error));
    s.addMidiClip(keys, 0.0, 24.0, {{0.0, 1.0, 60, 0.8f}});
    s.addMarker(0.0, "Verse");
    s.addMarker(s.secondsAt(clock, 16.0), "Chorus");
    const std::string chart = s.chordChart(clock, false);
    CHECK(chart.rfind("C Major, 120 BPM, 4/4\n", 0) == 0);
    CHECK(chart.find("\nVerse (4 bars)\n| C | % | F G | G |\n") != std::string::npos);
    // A section's first bar names its chord even when it is the one before.
    CHECK(chart.find("\nChorus (2 bars)\n| Am | % |\n") != std::string::npos);
    const std::string numbered = s.chordChart(clock, true);
    CHECK(numbered.find("\nVerse (4 bars)\n| I | % | IV V | V |\n") != std::string::npos);
    CHECK(numbered.find("\nChorus (2 bars)\n| vi | % |\n") != std::string::npos);
}

TEST_CASE("a chord chart typed as text becomes chords and section markers") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string clock = s.state().clocks.front().id;
    std::string error;
    std::vector<std::string> made;
    double end = 0.0;
    auto names = [&] {
        std::string out;
        for (const auto& c : s.state().clocks)
            if (c.id == clock)
                for (const auto& p : c.chords) out += std::to_string(static_cast<int>(p.quarter)) + ":" + chordName(p.root, p.type, p.bass) + " ";
        return out;
    };
    CHECK_FALSE(s.writeChordChart("nope", "C | G", 0.0, made, end, error));
    CHECK_FALSE(s.writeChordChart(clock, "Verse\n\nChorus:\n", 0.0, made, end, error));
    CHECK_FALSE(s.writeChordChart(clock, "| C | Xq |", 0.0, made, end, error));
    CHECK(error.find("'Xq'") != std::string::npos);
    CHECK(s.history().undo.empty());

    s.addMarker(s.secondsAt(clock, 4.0), "Old");
    const size_t steps = s.history().undo.size();
    const std::string chart = "C Major, 120 BPM, 4/4\n\nVerse (4 bars)\n| C | % | F G | G7 |\n\n[Chorus]\nAm F\nC G\n\nVerse:\n| C | % |\n";
    REQUIRE_MESSAGE(s.writeChordChart(clock, chart, 0.0, made, end, error), error);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Chord chart");
    CHECK(end == doctest::Approx(40.0));
    CHECK(names() == "0:C 8:F 10:G 12:G7 16:Am 20:F 24:C 28:G 32:C ");
    REQUIRE(made.size() == 3);
    const auto markers = s.markers();
    REQUIRE(markers.size() == 3);  // the old marker inside the stretch went
    std::vector<std::pair<double, std::string>> placed;
    for (const auto& m : markers) placed.emplace_back(s.quarterAt(clock, m.seconds), m.name);
    std::sort(placed.begin(), placed.end());
    CHECK(placed[0].second == "Verse");
    CHECK(placed[0].first == doctest::Approx(0.0));
    CHECK(placed[1].second == "Chorus");
    CHECK(placed[1].first == doctest::Approx(16.0));
    CHECK(placed[2].second == "Verse");
    CHECK(placed[2].first == doctest::Approx(32.0));
    int verseColour = -2, chorusColour = -2;
    for (const auto& m : markers) (m.name == "Verse" ? verseColour : chorusColour) = m.colour;
    CHECK(verseColour != chorusColour);

    // What chordChart writes reads back as the same chords; numerals need the key.
    s.addMidiClip(s.addTrack(TrackKind::Midi, "Keys"), 0.0, 40.0, {{0.0, 1.0, 60, 0.8f}});
    const std::string before = names();
    const std::string numbered = s.chordChart(clock, true);
    CHECK_FALSE(numbered.empty());
    REQUIRE(s.setClockKey(clock, 0, "major", error));
    const std::string numerals = s.chordChart(clock, true);
    CHECK(numerals.find("| I | % | IV V | V7 |") != std::string::npos);
    REQUIRE_MESSAGE(s.writeChordChart(clock, numerals, 0.0, made, end, error), error);
    CHECK(names() == before);
    CHECK(made.size() == 3);
    // A chart without section names leaves the markers alone.
    REQUIRE(s.writeChordChart(clock, "Dm G7\nC", 0.0, made, end, error));
    CHECK(made.empty());
    CHECK(s.markers().size() == 3);
    CHECK(names().rfind("0:Dm 4:G7 8:C ", 0) == 0);
}

TEST_CASE("parts sit out by what the sections are called") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string kit = s.addTrack("trigger", "Kit");
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string lead = s.addTrack(TrackKind::Midi, "Lead");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    std::vector<Session::SectionSitOut> rows;
    std::string error;
    CHECK(s.arrangeBySectionNames(rows, error) == -1);  // nothing plays
    // Everything plays through sixteen bars.
    s.addMidiClip(kit, 0.0, 64.0, {{0.0, 0.5, 36, 0.9f}});
    s.addMidiClip(bass, 0.0, 64.0, {{0.0, 1.0, 36, 0.8f}});
    s.addMidiClip(keys, 0.0, 64.0, {{0.0, 1.0, 60, 0.8f}});
    s.addMidiClip(lead, 0.0, 64.0, {{0.0, 1.0, 76, 0.8f}});
    CHECK(s.arrangeBySectionNames(rows, error) == -1);  // no named sections
    const std::string intro = s.addMarker(0.0, "Intro");
    const std::string verse = s.addMarker(s.secondsAt(clock, 16.0), "verse 1");
    const std::string chorus = s.addMarker(s.secondsAt(clock, 32.0), "Chorus");
    const std::string solo = s.addMarker(s.secondsAt(clock, 48.0), "Solo");
    const size_t steps = s.history().undo.size();
    const int clips = s.arrangeBySectionNames(rows, error);
    CHECK(clips == 3);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Arrange by section name");
    REQUIRE(rows.size() == 2);
    CHECK(rows[0].marker == intro);
    CHECK(rows[0].tracks == std::vector<std::string>{kit, bass});
    CHECK(rows[1].marker == verse);
    CHECK(rows[1].tracks == std::vector<std::string>{lead});
    // What sounds where: muted pieces inside the section, the rest as before.
    auto sounds = [&](const std::string& track, double q) {
        for (const auto& t : s.state().tracks)
            if (t.id == track)
                for (const auto& c : t.clips)
                    if (!c.muted && c.start <= q + 1e-9 && q < c.start + c.length - 1e-9) return true;
        return false;
    };
    CHECK_FALSE(sounds(kit, 4.0));
    CHECK_FALSE(sounds(bass, 4.0));
    CHECK(sounds(keys, 4.0));
    CHECK(sounds(lead, 4.0));
    CHECK(sounds(kit, 20.0));
    CHECK_FALSE(sounds(lead, 20.0));
    CHECK(sounds(lead, 36.0));
    CHECK(sounds(kit, 52.0));
    // Again: nothing more to take out, and no undo step.
    CHECK(s.arrangeBySectionNames(rows, error) == 0);
    CHECK(rows.empty());
    CHECK(s.history().undo.size() == steps + 1);
    s.undo();
    CHECK(sounds(kit, 4.0));
    CHECK(sounds(lead, 20.0));
}

TEST_CASE("sections with only letters are named by how many tracks play in them") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string drums = s.addTrack("trigger", "Kit");
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock, error;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    // Bars: keys alone for 2, with the bass for 4, everyone for 4, keys alone for 2, everyone for 4, keys and bass for 2.
    s.addMidiClip(keys, 0.0, 72.0, {});
    s.addMidiClip(bass, 8.0, 32.0, {});
    s.addMidiClip(bass, 48.0, 24.0, {});
    s.addMidiClip(drums, 24.0, 16.0, {});
    s.addMidiClip(drums, 48.0, 16.0, {});
    CHECK(s.nameSectionsByParts(clock, error).empty());  // no sections yet
    REQUIRE(s.markSectionsFromClips(clock, error).size() == 6);
    CHECK(s.nameSectionsByParts("nope", error).empty());

    const size_t steps = s.history().undo.size();
    CHECK(s.nameSectionsByParts(clock, error).size() == 6);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Name sections");
    const char* names[] = {"Intro", "Verse", "Chorus", "Breakdown", "Chorus", "Outro"};
    auto markers = s.markers();
    REQUIRE(markers.size() == 6);
    for (size_t i = 0; i < 6; ++i) CHECK(markers[i].name == names[i]);
    CHECK(markers[2].colour == markers[4].colour);
    CHECK(markers[0].colour != markers[1].colour);

    // Every section has a name now.
    CHECK(s.nameSectionsByParts(clock, error).empty());
    CHECK(error.find("names already") != std::string::npos);

    // A name somebody chose is kept; the letters around it are named.
    s.undo();
    markers = s.markers();
    CHECK(markers[1].name == "B");
    MarkerInfo mine = markers[1];
    mine.name = "First part";
    REQUIRE(s.updateMarker(mine, error));
    CHECK(s.nameSectionsByParts(clock, error).size() == 5);
    CHECK(s.markers()[1].name == "First part");
    CHECK(s.markers()[2].name == "Chorus");

    // With as many tracks in every section there is nothing to tell them apart by.
    Session same;
    same.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(same.state().tracks)) same.removeTrack(t.id);
    const std::string one = same.addTrack(TrackKind::Midi, "One");
    for (const auto& t : same.state().tracks)
        if (t.id == one) clock = t.clock;
    same.addMidiClip(one, 0.0, 16.0, {});
    same.addMarker(0.0, "A");
    same.addMarker(same.secondsAt(clock, 8.0), "B");
    CHECK(same.nameSectionsByParts(clock, error).empty());
    CHECK(error.find("as many tracks") != std::string::npos);
}

TEST_CASE("a drum fill takes the bar before a marker, or before every marker") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock, error;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    std::vector<Session::ClipRef> written;
    s.addMarker(0.0, "Intro");
    const std::string verse = s.addMarker(s.secondsAt(clock, 16.0), "Verse");
    const std::string chorus = s.addMarker(s.secondsAt(clock, 32.0), "Chorus");
    CHECK(s.fillBeforeSections(verse, "", -1, written, error) == -1);  // no drum track yet
    const std::string drums = s.addTrack("trigger", "Kit");
    const std::string beat = s.addMidiClip(drums, 0.0, 48.0, {});
    REQUIRE(s.setClipPattern(drums, beat, "bd*4", 4.0, error));
    CHECK(s.fillBeforeSections("nope", "", -1, written, error) == -1);
    CHECK(s.fillBeforeSections(verse, keys, -1, written, error) == -1);  // not a drum track
    CHECK(s.fillBeforeSections(verse, "", 99, written, error) == -1);
    CHECK(s.fillBeforeSections(s.markers().front().id, "", -1, written, error) == -1);  // nothing before the start

    const auto clipsOf = [&](const std::string& track) {
        for (const auto& t : s.state().tracks)
            if (t.id == track) return t.clips;
        return std::vector<Clip>{};
    };
    // One fill: bar 4 of the kit becomes a pattern clip of its own, and the beat goes on around it.
    const size_t steps = s.history().undo.size();
    REQUIRE(s.fillBeforeSections(verse, "", 1, written, error) == 1);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Add a fill");
    CHECK(written[0].track == drums);
    bool seen = false;
    for (const auto& c : clipsOf(drums))
        if (c.id == written[0].clip) {
            seen = true;
            CHECK(c.start == doctest::Approx(12.0));
            CHECK(c.length == doctest::Approx(4.0));
            CHECK(c.pattern.find("ht") != std::string::npos);  // the tom run
        }
    CHECK(seen);
    CHECK(clipsOf(drums).size() == 3);
    CHECK(clipsOf(keys).empty());
    s.undo();
    CHECK(clipsOf(drums).size() == 1);

    // Before every section: two markers after the start, two fills that differ.
    REQUIRE(s.fillBeforeSections("", drums, -1, written, error) == 2);
    CHECK(s.history().undo.back() == "Add fills");
    std::vector<std::string> patterns;
    for (const auto& w : written)
        for (const auto& c : clipsOf(drums))
            if (c.id == w.clip) patterns.push_back(c.pattern);
    REQUIRE(patterns.size() == 2);
    CHECK(patterns[0] != patterns[1]);
    s.undo();
    CHECK(clipsOf(drums).size() == 1);
    (void)chorus;
}

TEST_CASE("the song ends on its last section once more, fading out") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string track = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock, marker, error;
    for (const auto& t : s.state().tracks)
        if (t.id == track) clock = t.clock;
    auto sec = [&](double quarter) { return s.secondsAt(clock, quarter); };
    CHECK(s.endOnFadingRepeat(marker, error) == -1);  // no markers yet
    s.addMarker(sec(0.0), "Verse");
    CHECK(s.endOnFadingRepeat(marker, error) == -1);  // and no clips
    s.addMidiClip(track, 0.0, 16.0, {});
    const std::string chorus = s.addMarker(sec(8.0), "Chorus");
    s.addMarker(sec(16.0), "End");  // nothing plays after it: not the section to repeat

    const size_t steps = s.history().undo.size();
    const int strips = s.endOnFadingRepeat(marker, error);
    CHECK(strips >= 1);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Fade-out ending");
    REQUIRE(!marker.empty());
    CHECK(marker != chorus);
    // The repeat starts where the chorus ended, has its name, and the End marker moved behind it.
    bool found = false;
    for (const auto& m : s.markers()) {
        if (m.id == marker) {
            found = true;
            CHECK(m.name == "Chorus");
            CHECK(m.seconds == doctest::Approx(sec(16.0)));
        }
        if (m.name == "End") CHECK(m.seconds == doctest::Approx(sec(24.0)));
    }
    CHECK(found);
    double end = 0.0;
    for (const auto& t : s.state().tracks)
        if (t.id == track)
            for (const auto& c : t.clips) end = std::max(end, c.start + c.length);
    CHECK(end == doctest::Approx(24.0));
    // A gain lane on what reaches the mix.
    int lanes = 0;
    for (const auto& bus : s.buses()) {
        StripInfo info;
        s.stripInfo(bus.id, info);
        for (const auto& lane : info.automation)
            if (lane.target == "gain" && lane.points.size() >= 2) {
                ++lanes;
                // Down to silence at the repeat's end (the End marker after it gets the level back).
                bool silent = false;
                for (const auto& point : lane.points) silent = silent || point.value < 1e-6;
                CHECK(silent);
                CHECK(lane.points.front().value > 0.0);
            }
    }
    CHECK(lanes == strips);
    s.undo();
    CHECK(s.markers().size() == 3);
}

TEST_CASE("a key change from a section to the end of the song") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock, error;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    REQUIRE(s.setClockKey(clock, 0, "major", error));
    double end = 0.0;
    REQUIRE(s.writeChords(clock, "C | F | G | Am | F | G", 0.0, end, error));
    for (const double start : {0.0, 8.0, 16.0}) s.addMidiClip(keys, start, 8.0, {ClipNote{0.0, 1.0, 60, 0.8f}});
    s.addMarker(0.0, "Verse");
    const std::string chorus = s.addMarker(s.secondsAt(clock, 8.0), "Chorus");
    s.addMarker(s.secondsAt(clock, 16.0), "Outro");

    const size_t steps = s.history().undo.size();
    REQUIRE_MESSAGE(s.transposeSection(chorus, 2, error, true, true) == 2, error);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Key change to the end");
    // The verse stays; the chorus and the outro are a tone up.
    for (const auto& t : s.state().tracks)
        if (t.id == keys)
            for (const auto& c : t.clips) CHECK(c.notes.front().pitch == (c.start < 8.0 ? 60 : 62));
    for (const auto& c : s.state().clocks) {
        if (c.id != clock) continue;
        // C F | D(G+2) B(Am+2) G(F+2) A(G+2), and no chord added after the last.
        REQUIRE(c.chords.size() == 6);
        const int roots[] = {0, 5, 9, 11, 7, 9};
        for (size_t i = 0; i < 6; ++i) CHECK(c.chords[i].root == roots[i]);
        // One key change, to D at the chorus, and none back.
        REQUIRE(c.keyChanges.size() == 1);
        CHECK(c.keyChanges[0].quarter == doctest::Approx(8.0));
        CHECK(c.keyChanges[0].root == 2);
        CHECK(c.keyAt(20.0).first == 2);
        CHECK(c.keyAt(4.0).first == 0);
    }
    s.undo();
    for (const auto& c : s.state().clocks)
        if (c.id == clock) CHECK(c.keyChanges.empty());
}

TEST_CASE("a crash on the first beat of the sections the drums start") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string kit = s.addTrack("trigger", "Kit");
    const std::string clock = s.state().tracks.front().clock;
    std::string error;
    std::vector<Session::ClipRef> out;
    CHECK(s.crashOnSections({}, kit, out, error) == -1);  // no markers yet

    s.addMarker(0.0, "Intro");
    s.addMarker(s.secondsAt(clock, 16.0), "Verse");
    s.addMarker(s.secondsAt(clock, 32.0), "Chorus");
    // Drums from the verse on: a kick on every beat, and the chorus already starts with a crash.
    std::vector<ClipNote> notes;
    for (int i = 0; i < 32; ++i) notes.push_back(ClipNote{static_cast<double>(i), 0.25, 36, 0.7f});
    notes.push_back(ClipNote{16.0, 1.0, 49, 0.9f});
    s.addMidiClip(kit, 16.0, 32.0, notes);
    const size_t steps = s.history().undo.size();

    REQUIRE(s.crashOnSections({}, {}, out, error) == 1);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Add a crash");
    const Clip* crash = nullptr;
    for (const auto& t : s.state().tracks)
        for (const auto& c : t.clips)
            if (c.id == out.front().clip) crash = &c;
    REQUIRE(crash != nullptr);
    CHECK(crash->name == "Crash");
    CHECK(crash->start == doctest::Approx(16.0));
    CHECK(crash->length == doctest::Approx(1.0));
    REQUIRE(crash->notes.size() == 2);
    CHECK(crash->notes[0].pitch == 36);
    CHECK(crash->notes[1].pitch == 49);
    CHECK(crash->notes[1].velocity == doctest::Approx(0.8f));

    // Nothing left to do: no clips and no undo step.
    CHECK(s.crashOnSections({}, {}, out, error) == 0);
    CHECK(s.history().undo.size() == steps + 1);
    s.undo();
    CHECK(s.state().tracks.front().clips.size() == 1);

    // A pitched track is refused.
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    CHECK(s.crashOnSections({}, keys, out, error) == -1);
}

TEST_CASE("dynamics by section name bring the verses under the chorus") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string clock = s.state().tracks.front().clock;
    std::string error;
    std::vector<Session::SectionLevel> rows;
    CHECK(s.dynamicsBySectionNames(rows, error) == -1);  // no named sections

    // Intro, Verse, Chorus, each four bars; the verse already plays softly enough to be left.
    std::vector<ClipNote> notes;
    for (int i = 0; i < 48; ++i) {
        const float v = i < 16 ? (i % 2 ? 0.9f : 0.7f) : i < 32 ? 0.66f : 0.8f;
        notes.push_back(ClipNote{static_cast<double>(i), 0.5, 60 + i % 5, v});
    }
    s.addMidiClip(keys, 0.0, 48.0, notes);
    s.addMarker(0.0, "Intro");
    s.addMarker(s.secondsAt(clock, 16.0), "verse 1");
    s.addMarker(s.secondsAt(clock, 32.0), "Chorus");
    const size_t steps = s.history().undo.size();

    const int changed = s.dynamicsBySectionNames(rows, error);
    CHECK(changed == 16);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Dynamics by section name");
    REQUIRE(rows.size() == 1);
    CHECK(rows[0].name == "Intro");
    CHECK(rows[0].gain == doctest::Approx(0.75));  // mean 0.8 beside a chorus at 0.8
    // The accents keep their shape; the verse (0.66 beside 0.82 x 0.8) and the chorus are as they were.
    double low = 1.0, high = 0.0, verse = 0.0, chorus = 0.0;
    for (const auto& t : s.state().tracks)
        for (const auto& c : t.clips)
            for (const auto& n : c.notes) {
                // Each piece keeps every note and shows its own stretch.
                if (n.start < c.offset - 1e-6 || n.start >= c.offset + c.length - 1e-6) continue;
                const double on = c.start + n.start - c.offset;
                if (on < 16.0) low = std::min<double>(low, n.velocity), high = std::max<double>(high, n.velocity);
                else if (on < 32.0) verse = n.velocity;
                else chorus = n.velocity;
            }
    CHECK(low == doctest::Approx(0.525));
    CHECK(high == doctest::Approx(0.675));
    CHECK(verse == doctest::Approx(0.66));
    CHECK(chorus == doctest::Approx(0.8));

    // A second time nothing moves and no undo step is made.
    CHECK(s.dynamicsBySectionNames(rows, error) == 0);
    CHECK(s.history().undo.size() == steps + 1);
}

TEST_CASE("one part moves an octave over a section and the chords stay") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string lead = s.addTrack(TrackKind::Midi, "Lead");
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    const std::string kit = s.addTrack("trigger", "Kit");
    const std::string clock = s.state().tracks.front().clock;
    std::string error;
    double end = 0.0;
    REQUIRE(s.writeChords(clock, "C | F | G | C", 0.0, end, error));
    s.addMidiClip(lead, 0.0, 16.0, {ClipNote{0.0, 1.0, 72, 0.8f}, ClipNote{8.0, 1.0, 76, 0.8f}});
    s.addMidiClip(bass, 0.0, 16.0, {ClipNote{0.0, 1.0, 36, 0.8f}, ClipNote{8.0, 1.0, 43, 0.8f}});
    s.addMarker(0.0, "Verse");
    const std::string chorus = s.addMarker(s.secondsAt(clock, 8.0), "Chorus");
    const auto chordsBefore = s.state().clocks.front().chords.size();

    CHECK(s.transposeSection(chorus, 12, error, true, false, {kit}) == -1);
    CHECK(s.transposeSection(chorus, 12, error, true, false, {"nope"}) == -1);
    REQUIRE(s.transposeSection(chorus, 12, error, true, false, {lead}) == 1);
    CHECK(s.history().undo.back() == "Transpose a part");
    CHECK(s.state().clocks.front().chords.size() == chordsBefore);
    CHECK(s.state().clocks.front().keyChanges.empty());
    std::vector<int> leadPitches, bassPitches;
    for (const auto& t : s.state().tracks)
        for (const auto& c : t.clips)
            for (const auto& n : c.notes) {
                if (n.start < c.offset - 1e-6 || n.start >= c.offset + c.length - 1e-6) continue;
                (t.id == lead ? leadPitches : bassPitches).push_back(n.pitch);
            }
    std::sort(leadPitches.begin(), leadPitches.end());
    std::sort(bassPitches.begin(), bassPitches.end());
    CHECK(leadPitches == std::vector<int>{72, 88});
    CHECK(bassPitches == std::vector<int>{36, 43});
}

TEST_CASE("the last chorus repeats a tone up in one undo step") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string clock = s.state().tracks.front().clock;
    std::string error, made;
    s.addMidiClip(keys, 0.0, 16.0, {ClipNote{0.0, 1.0, 60, 0.8f}, ClipNote{8.0, 1.0, 64, 0.8f}});
    s.addMarker(0.0, "Verse");
    CHECK(s.repeatSectionLifted({}, 2, made, error) == -1);  // no chorus by name
    CHECK(s.repeatSectionLifted({}, 9, made, error) == -1);
    s.addMarker(s.secondsAt(clock, 8.0), "chorus 1");
    const size_t steps = s.history().undo.size();

    REQUIRE(s.repeatSectionLifted({}, 2, made, error) >= 1);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Lifted repeat");
    REQUIRE(s.markers().size() == 3);
    std::vector<std::pair<double, int>> heard;
    for (const auto& t : s.state().tracks)
        for (const auto& c : t.clips)
            for (const auto& n : c.notes)
                if (n.start >= c.offset - 1e-6 && n.start < c.offset + c.length - 1e-6) heard.emplace_back(c.start + n.start - c.offset, n.pitch);
    std::sort(heard.begin(), heard.end());
    REQUIRE(heard.size() == 3);
    CHECK(heard[1].second == 64);
    CHECK(heard[2].first == doctest::Approx(16.0));
    CHECK(heard[2].second == 66);
    s.undo();
    CHECK(s.markers().size() == 2);
}

TEST_CASE("a bridge opens before the last chorus with chords of the key and a part on each track") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string clock = s.state().tracks.front().clock;
    std::string error, chords;
    std::vector<Session::ChordPartClip> parts;
    s.addMidiClip(keys, 0.0, 32.0, {ClipNote{0.0, 1.0, 60, 0.8f}, ClipNote{16.0, 1.0, 64, 0.8f}});
    s.addMarker(0.0, "Verse");
    CHECK(s.addBridge({}, 8, parts, chords, error).empty());  // no chorus by name
    const std::string chorus = s.addMarker(s.secondsAt(clock, 16.0), "Chorus");
    CHECK(s.addBridge({}, 8, parts, chords, error).empty());  // no key
    REQUIRE(s.setClockKey(clock, 0, "major", error));
    CHECK(s.addBridge({}, 5, parts, chords, error).empty());  // 4, 8 or 16 bars
    const size_t steps = s.history().undo.size();

    const std::string bridge = s.addBridge({}, 8, parts, chords, error);
    REQUIRE(!bridge.empty());
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Add a bridge");
    CHECK(chords == "vi | vi | IV | IV | ii | ii | V | V");
    REQUIRE(parts.size() == 1);
    CHECK(parts[0].track == keys);
    REQUIRE(s.markers().size() == 3);
    for (const auto& m : s.markers()) {
        if (m.id == bridge) CHECK(m.seconds == doctest::Approx(s.secondsAt(clock, 16.0)));
        if (m.id == chorus) CHECK(m.seconds == doctest::Approx(s.secondsAt(clock, 48.0)));
    }
    bool found = false;
    for (const auto& c : s.state().tracks.front().clips)
        if (c.id == parts[0].clip) {
            found = true;
            CHECK(c.start == doctest::Approx(16.0));
            CHECK(c.length == doctest::Approx(32.0));
        }
    CHECK(found);
    s.undo();
    CHECK(s.markers().size() == 2);
}

TEST_CASE("a pre-chorus opens before every chorus that a verse leads into, with chords that climb") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string clock = s.state().tracks.front().clock;
    std::string error, chords;
    std::vector<Session::ChordPartClip> parts;
    s.addMidiClip(keys, 0.0, 80.0, {ClipNote{0.0, 1.0, 60, 0.8f}, ClipNote{16.0, 1.0, 64, 0.8f}, ClipNote{48.0, 1.0, 67, 0.8f}});
    s.addMarker(0.0, "Verse");
    REQUIRE(s.setClockKey(clock, 0, "major", error));
    CHECK(s.addPreChoruses(4, parts, chords, error).empty());  // no chorus by name
    const std::string first = s.addMarker(s.secondsAt(clock, 16.0), "Chorus");
    s.addMarker(s.secondsAt(clock, 32.0), "Verse 2");
    const std::string second = s.addMarker(s.secondsAt(clock, 48.0), "Chorus");
    const std::string third = s.addMarker(s.secondsAt(clock, 64.0), "Chorus out");  // follows a chorus: left alone
    CHECK(s.addPreChoruses(3, parts, chords, error).empty());  // 2 or 4 bars
    CHECK(s.addPreChoruses(4, parts, chords, error, "polka").empty());
    const size_t steps = s.history().undo.size();

    const auto made = s.addPreChoruses(4, parts, chords, error);
    REQUIRE_MESSAGE(made.size() == 2, error);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Add pre-choruses");
    CHECK(chords == "ii | IV | V | V");
    REQUIRE(parts.size() == 2);
    CHECK(s.markers().size() == 7);
    const auto at = [&](const std::string& id) {
        for (const auto& m : s.markers())
            if (m.id == id) return s.quarterAt(clock, m.seconds);
        return -1.0;
    };
    // Sixteen quarters of verse, a pre-chorus, the chorus; the second verse, its pre-chorus, two choruses.
    CHECK(at(made[0]) == doctest::Approx(16.0));
    CHECK(at(first) == doctest::Approx(32.0));
    CHECK(at(made[1]) == doctest::Approx(64.0));
    CHECK(at(second) == doctest::Approx(80.0));
    CHECK(at(third) == doctest::Approx(96.0));
    for (const auto& m : s.markers())
        if (m.id == made[0] || m.id == made[1]) CHECK(m.name == "Pre-chorus");
    for (size_t k = 0; k < 2; ++k)
        for (const auto& c : s.state().tracks.front().clips)
            if (c.id == parts[k].clip) {
                CHECK(c.start == doctest::Approx(k == 0 ? 16.0 : 64.0));
                CHECK(c.length == doctest::Approx(16.0));
            }
    // The chords: D minor, F, G, G where each pre-chorus is.
    const auto info = s.state().clocks.front();
    int found = 0;
    for (const auto& c : info.chords)
        if (std::abs(c.quarter - 16.0) < 1e-6 || std::abs(c.quarter - 64.0) < 1e-6) {
            ++found;
            CHECK(c.root == 2);
            CHECK(c.type == "min");
        }
    CHECK(found == 2);
    // Asked again, every chorus has one already.
    CHECK(s.addPreChoruses(4, parts, chords, error).empty());
    CHECK(error.find("already") != std::string::npos);
    s.undo();
    CHECK(s.markers().size() == 5);
    // Two bars in a minor key.
    REQUIRE(s.setClockKey(clock, 9, "minor", error));
    REQUIRE(s.addPreChoruses(2, parts, chords, error).size() == 2);
    CHECK(chords == "VI | V");
    CHECK(at(first) == doctest::Approx(24.0));
}

TEST_CASE("a solo opens before the last chorus over the first verse's chords, the lead playing another tune") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string lead = s.addTrack(TrackKind::Midi, "Lead");
    const std::string clock = s.state().tracks.front().clock;
    std::string error, chords;
    std::vector<Session::ChordPartClip> parts;
    s.addMarker(0.0, "Verse");
    CHECK(s.addSolo({}, parts, chords, error).empty());  // no chorus by name
    const std::string first = s.addMarker(s.secondsAt(clock, 16.0), "Chorus");
    const std::string last = s.addMarker(s.secondsAt(clock, 32.0), "Chorus");
    CHECK(s.addSolo({}, parts, chords, error).empty());  // the verse has no chords
    CHECK(error.find("chords") != std::string::npos);
    double end = 0.0;
    REQUIRE_MESSAGE(s.writeChords(clock, "C | Am | F | G | F | G | C | Am | F | G | C | C", 0.0, end, error), error);
    REQUIRE(s.partsFromChords(clock, 0.0, 48.0, error).size() == 2);
    CHECK(s.addSolo({}, parts, chords, error, "polka").empty());
    CHECK(s.addSolo("nope", parts, chords, error).empty());
    // The verse's tune, to tell the solo from.
    const auto tune = [&](double from, double to) {
        std::vector<std::pair<int, int>> heard;
        for (const auto& t : s.state().tracks)
            if (t.id == lead)
                for (const auto& c : t.clips)
                    for (const auto& n : c.notes) {
                        const double q = c.start - c.offset + n.start;
                        if (q >= from - 1e-6 && q < to - 1e-6) heard.emplace_back(static_cast<int>(std::lround((q - from) * 8.0)), n.pitch);
                    }
        std::sort(heard.begin(), heard.end());
        return heard;
    };
    const auto verseTune = tune(0.0, 16.0);
    REQUIRE(verseTune.size() > 4);
    const size_t steps = s.history().undo.size();

    const std::string made = s.addSolo({}, parts, chords, error);
    REQUIRE_MESSAGE(!made.empty(), error);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Add a solo");
    CHECK(chords == "C | Am | F | G");
    const auto at = [&](const std::string& id) {
        for (const auto& m : s.markers())
            if (m.id == id) return s.quarterAt(clock, m.seconds);
        return -1.0;
    };
    CHECK(at(first) == doctest::Approx(16.0));
    CHECK(at(made) == doctest::Approx(32.0));
    CHECK(at(last) == doctest::Approx(48.0));
    for (const auto& m : s.markers())
        if (m.id == made) CHECK(m.name == "Solo");
    REQUIRE(parts.size() == 2);
    bool named = false;
    for (const auto& part : parts)
        for (const auto& t : s.state().tracks)
            for (const auto& c : t.clips)
                if (c.id == part.clip) {
                    CHECK(c.start == doctest::Approx(32.0));
                    CHECK(c.length == doctest::Approx(16.0));
                    if (part.part == "melody") {
                        CHECK(t.id == lead);
                        CHECK(c.name == "Solo");
                        named = true;
                    }
                }
    CHECK(named);
    const auto solo = tune(32.0, 48.0);
    CHECK(solo.size() > 4);
    CHECK(solo != verseTune);
    CHECK(tune(0.0, 16.0) == verseTune);
    // The verse's second bar is A minor, and so is the solo's.
    bool minor = false;
    const auto clocksNow = s.state().clocks;
    for (const auto& c : clocksNow.front().chords)
        if (std::abs(c.quarter - 36.0) < 1e-6) minor = c.root == 9 && c.type == "min";
    CHECK(minor);
    s.undo();
    CHECK(s.markers().size() == 3);
    CHECK(at(last) == doctest::Approx(32.0));
    // Before a named section.
    REQUIRE(!s.addSolo(first, parts, chords, error).empty());
    CHECK(at(first) == doctest::Approx(32.0));
}

TEST_CASE("a section that is there already takes a solo: the lead's part makes way for another tune") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string lead = s.addTrack(TrackKind::Midi, "Lead");
    const std::string clock = s.state().tracks.front().clock;
    std::string error, on;
    s.addMarker(0.0, "Verse");
    const std::string middle = s.addMarker(s.secondsAt(clock, 16.0), "Solo");
    s.addMarker(s.secondsAt(clock, 32.0), "Chorus");
    CHECK(s.soloInSection("nope", {}, on, error).empty());
    CHECK(s.soloInSection(middle, {}, on, error).empty());  // no chords yet
    CHECK(error.find("chord") != std::string::npos);
    double end = 0.0;
    REQUIRE_MESSAGE(s.writeChords(clock, "C | Am | F | G | C | Am | F | G | F | G | C | C", 0.0, end, error), error);
    REQUIRE(s.partsFromChords(clock, 0.0, 48.0, error).size() == 2);
    const auto tune = [&](double from, double to) {
        std::vector<std::pair<int, int>> heard;
        for (const auto& t : s.state().tracks)
            if (t.id == lead)
                for (const auto& c : t.clips)
                    for (const auto& n : c.notes) {
                        const double q = c.start - c.offset + n.start;
                        if (q >= c.start - 1e-6 && q < c.start + c.length - 1e-6 && q >= from - 1e-6 && q < to - 1e-6)
                            heard.emplace_back(static_cast<int>(std::lround((q - from) * 8.0)), n.pitch);
                    }
        std::sort(heard.begin(), heard.end());
        return heard;
    };
    const auto verse = tune(0.0, 16.0), was = tune(16.0, 32.0), chorus = tune(32.0, 48.0);
    const size_t steps = s.history().undo.size();

    const std::string clip = s.soloInSection(middle, {}, on, error);
    REQUIRE_MESSAGE(!clip.empty(), error);
    CHECK(on == lead);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "A solo in this section");
    int clips = 0;
    for (const auto& t : s.state().tracks)
        if (t.id == lead)
            for (const auto& c : t.clips) {
                ++clips;
                if (c.id != clip) continue;
                CHECK(c.name == "Solo");
                CHECK(c.start == doctest::Approx(16.0));
                CHECK(c.length == doctest::Approx(16.0));
            }
    CHECK(clips == 3);  // the tune before, the solo, the tune after
    const auto solo = tune(16.0, 32.0);
    CHECK(solo.size() > was.size());  // a solo is busier than the tune it replaces
    CHECK(solo != was);
    CHECK(tune(0.0, 16.0) == verse);
    CHECK(tune(32.0, 48.0) == chorus);
    // Another number, another solo; and the keys can take one when asked by track.
    REQUIRE(!s.soloInSection(middle, {}, on, error, 2).empty());
    CHECK(tune(16.0, 32.0) != solo);
    std::vector<std::string> rested;
    REQUIRE(!s.soloInSection(middle, keys, on, error, 5, &rested).empty());
    CHECK(on == keys);
    // The lead had the solo there: it rests while the keys play theirs, and only there.
    CHECK(rested == std::vector<std::string>{lead});
    for (const auto& t : s.state().tracks)
        if (t.id == lead)
            for (const auto& c : t.clips) CHECK(c.muted == (std::abs(c.start - 16.0) < 1e-6));
    {
        // A bass takes its solo octaves lower than the lead's, the same tune otherwise.
        const size_t mark = s.history().undo.size();
        const std::string low = s.addTrack(TrackKind::Midi, "Bass");
        REQUIRE(!s.clipFromChords(low, ChordPart::Bass, 0.0, 48.0, error).empty());
        const auto mean = [&](const std::string& track, const std::string& clip) {
            double sum = 0.0;
            int count = 0;
            for (const auto& t : s.state().tracks)
                if (t.id == track)
                    for (const auto& c : t.clips)
                        if (clip.empty() ? c.name != "Solo" : c.id == clip)
                            for (const auto& n : c.notes) sum += n.pitch, ++count;
            return count ? sum / count : 0.0;
        };
        const double home = mean(low, {});
        const std::string theirs = s.soloInSection(middle, low, on, error, 5);
        REQUIRE_MESSAGE(!theirs.empty(), error);
        const double there = mean(low, theirs);
        CHECK(there > home);
        CHECK(there - home <= 18.0);
        const std::string lead5 = s.soloInSection(middle, lead, on, error, 5);
        const double diff = mean(lead, lead5) - there;
        CHECK(diff >= 12.0);
        CHECK(std::abs(diff / 12.0 - std::round(diff / 12.0)) < 1e-9);
        while (s.history().undo.size() > mark) s.undo();
    }
    s.undo();
    s.undo();
    s.undo();
    CHECK(tune(16.0, 32.0) == was);
    // With no track named for the tune, the highest part in the section takes it.
    s.renameTrack(lead, "Synth");
    REQUIRE(!s.soloInSection(middle, {}, on, error).empty());
    CHECK(on == lead);
}

TEST_CASE("a typed form in a key: the pre-chorus climbs, the bridge goes elsewhere and the solo is a new tune") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string lead = s.addTrack(TrackKind::Midi, "Lead");
    const std::string clock = s.state().tracks.front().clock;
    std::string error;
    double end = 0.0;
    REQUIRE_MESSAGE(s.writeChords(clock, "C | Am | F | G", 0.0, end, error), error);
    REQUIRE(s.partsFromChords(clock, 0.0, 16.0, error).size() == 3);
    const std::string loop = s.addMarker(0.0, "Loop");
    const std::vector<std::string> form = {"Verse", "Pre-chorus", "Chorus", "Bridge", "Solo", "Chorus"};
    const auto chordAt = [&](double q) {
        std::string name;
        const auto clocks = s.state().clocks;
        for (const auto& c : clocks.front().chords)
            if (c.quarter <= q + 1e-6) name = std::to_string(c.root) + c.type;
        return name;
    };
    const auto tune = [&](double from) {
        std::vector<std::pair<int, int>> heard;
        for (const auto& t : s.state().tracks)
            if (t.id == lead)
                for (const auto& c : t.clips)
                    for (const auto& n : c.notes) {
                        const double q = c.start - c.offset + n.start;
                        if (q >= c.start - 1e-6 && q < c.start + c.length - 1e-6 && q >= from - 1e-6 && q < from + 16.0 - 1e-6)
                            heard.emplace_back(static_cast<int>(std::lround((q - from) * 8.0)), n.pitch);
                    }
        std::sort(heard.begin(), heard.end());
        return heard;
    };
    // Without a key every section is a plain copy.
    REQUIRE(s.sketchSong(loop, error, "song", form).size() == 6);
    CHECK(chordAt(16.0) == "0maj");
    CHECK(tune(64.0) == tune(0.0));
    s.undo();
    REQUIRE(s.setClockKey(clock, 0, "major", error));
    const size_t steps = s.history().undo.size();

    REQUIRE(s.sketchSong(loop, error, "song", form).size() == 6);
    CHECK(s.history().undo.size() == steps + 1);
    // Verse 0, Pre-chorus 16, Chorus 32, Bridge 48, Solo 64, Chorus 80.
    CHECK(chordAt(0.0) == "0maj");
    CHECK(chordAt(16.0) == "2min");
    CHECK(chordAt(20.0) == "5maj");
    CHECK(chordAt(24.0) == "7maj");
    CHECK(chordAt(28.0) == "7maj");
    CHECK(chordAt(32.0) == "0maj");
    CHECK(chordAt(36.0) == "9min");
    CHECK(chordAt(48.0) == "9min");
    CHECK(chordAt(52.0) == "5maj");
    CHECK(chordAt(56.0) == "2min");
    CHECK(chordAt(60.0) == "7maj");
    CHECK(chordAt(64.0) == "0maj");
    CHECK(chordAt(68.0) == "9min");
    CHECK(chordAt(80.0) == "0maj");
    // The keys moved onto the pre-chorus's first chord: D, F and A, no C or E or G left from the loop.
    for (const auto& t : s.state().tracks)
        if (t.id == keys)
            for (const auto& c : t.clips)
                if (std::abs(c.start - 16.0) < 1e-6)
                    for (const auto& n : c.notes)
                        if (n.start < 3.9) CHECK((n.pitch % 12 == 2 || n.pitch % 12 == 5 || n.pitch % 12 == 9));
    // The solo: a clip named for it on the lead, another tune than the chorus's.
    bool named = false;
    for (const auto& t : s.state().tracks)
        if (t.id == lead)
            for (const auto& c : t.clips)
                if (std::abs(c.start - 64.0) < 1e-6) named = c.name == "Solo" && !c.muted;
    CHECK(named);
    CHECK(tune(64.0) != tune(32.0));
    CHECK(tune(80.0) == tune(32.0));
    s.undo();
    CHECK(s.markers().size() == 1);
    // A two-bar loop in a minor key: the pre-chorus is iv and V.
    s.undo();  // the key
    REQUIRE(s.setClockKey(clock, 9, "minor", error));
    REQUIRE(s.sketchSong(loop, error, "long").size() == 8);
    CHECK(chordAt(80.0) == "5maj");  // the long form's bridge starts on VI
}

TEST_CASE("a section takes other chords, repeated to fill it, and its parts move onto them") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string clock = s.state().tracks.front().clock;
    std::string error, written;
    double end = 0.0;
    REQUIRE(s.writeChords(clock, "C | G | Am | F | C | G | Am | F | C | C", 0.0, end, error));
    // A root on every bar: C G A F, twice, then two bars of C.
    std::vector<ClipNote> notes;
    const int roots[] = {60, 67, 69, 65, 60, 67, 69, 65, 60, 60};
    for (int bar = 0; bar < 10; ++bar) notes.push_back(ClipNote{bar * 4.0, 4.0, roots[bar], 0.8f});
    s.addMidiClip(keys, 0.0, 40.0, notes);
    s.addMarker(0.0, "Verse");
    const std::string chorus = s.addMarker(s.secondsAt(clock, 16.0), "Chorus");
    s.addMarker(s.secondsAt(clock, 32.0), "Outro");
    CHECK(s.setSectionChords("m99", "C", true, written, error) == -1);
    CHECK(s.setSectionChords(chorus, " | ", true, written, error) == -1);
    CHECK(s.setSectionChords(chorus, "I | V", true, written, error) == -1);  // a place in a key, and no key
    CHECK(written.empty());
    REQUIRE(s.setClockKey(clock, 0, "major", error));
    const size_t steps = s.history().undo.size();

    // Two bars of text fill the four-bar chorus; the verse and the outro keep their chords.
    const int moved = s.setSectionChords(chorus, "IV | ii", true, written, error);
    REQUIRE_MESSAGE(moved > 0, error);
    CHECK(written == "IV | ii | IV | ii");
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Section chords");
    ClockInfo info;
    for (const auto& c : s.state().clocks)
        if (c.id == clock) info = c;
    const auto rootAt = [&](double quarter) {
        int root = -1;
        for (const auto& c : info.chords)
            if (c.quarter <= quarter + 1e-9) root = c.root;
        return root;
    };
    CHECK(rootAt(12.0) == 5);  // the verse's last bar: F
    CHECK(rootAt(16.0) == 5);  // IV
    CHECK(rootAt(20.0) == 2);  // ii
    CHECK(rootAt(24.0) == 5);
    CHECK(rootAt(28.0) == 2);
    CHECK(rootAt(32.0) == 0);  // the outro: C again
    // Every note in the chorus now sits on a tone of its bar's chord; the others did not move.
    const auto played = s.state().tracks.front().clips.front().notes;
    REQUIRE(played.size() == 10);
    for (int bar = 0; bar < 10; ++bar) {
        const int pitch = played[static_cast<size_t>(bar)].pitch % 12;
        if (bar < 4 || bar >= 8) CHECK(pitch == roots[bar] % 12);
        else if (bar % 2 == 0) CHECK((pitch == 5 || pitch == 9 || pitch == 0));   // F A C
        else CHECK((pitch == 2 || pitch == 5 || pitch == 9));                      // D F A
    }
    s.undo();
    for (const auto& c : s.state().clocks)
        if (c.id == clock) info = c;
    CHECK(rootAt(20.0) == 7);
    // Without the fit the notes stay where they were.
    CHECK(s.setSectionChords(chorus, "F Dm", false, written, error) == 0);
    CHECK(written == "F Dm | F Dm | F Dm | F Dm");
    CHECK(s.state().tracks.front().clips.front().notes[5].pitch == 67);
}

TEST_CASE("a bridge is played the way the song's drums already play") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    const std::string kit = s.addTrack(TrackKind::Midi, "Drum kit");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    std::string error, chords;
    double end = 0.0;
    REQUIRE(s.setClockKey(clock, 0, "major", error));
    REQUIRE(s.writeChords(clock, "C F | G C | C F | G C", 0.0, end, error));
    CHECK(s.songStyleInUse(clock).empty());
    REQUIRE(s.partsFromChords(clock, -1.0, -1.0, error, {}, "swing").size() == 3);
    CHECK(s.songStyleInUse(clock) == "swing");
    s.addMarker(0.0, "Verse");
    s.addMarker(s.secondsAt(clock, 8.0), "Chorus");
    std::vector<Session::ChordPartClip> parts;
    const auto check = [&](const char* chordsPart, const char* bassPart, const char* beat) {
        REQUIRE(parts.size() == 3);
        for (const auto& w : parts) {
            if (w.track == keys) CHECK(w.part == chordsPart);
            if (w.track == bass) CHECK(w.part == bassPart);
            if (w.track != kit) continue;
            for (const auto& t : s.state().tracks)
                if (t.id == kit)
                    for (const auto& c : t.clips)
                        if (c.id == w.clip) CHECK(c.name == beat);
        }
    };
    CHECK(s.addBridge({}, 4, parts, chords, error, "polka").empty());
    CHECK(error.find("styles are") != std::string::npos);
    REQUIRE_MESSAGE(!s.addBridge({}, 4, parts, chords, error).empty(), error);
    check("stabs", "bassWalk", "Ride swing");
    s.undo();
    // A style asked for wins over the one the drums play.
    REQUIRE_MESSAGE(!s.addBridge({}, 4, parts, chords, error, "Disco").empty(), error);
    check("offbeat", "bassOctaves", "Disco");
}

TEST_CASE("every style has a chart to start from, in any key, that the chart reader takes whole") {
    using namespace signalbox;
    std::string error;
    CHECK(Session::stockChart("polka", -1, error).empty());
    CHECK(Session::stockChart("rock", 12, error).empty());
    CHECK(Session::stockChart("", -1, error) ==
          "C Major, 120 BPM, 4/4\nIntro:\nC | G | Am | F\nVerse:\nC | G | Am | F\nC | G | Am | F\nChorus:\nF | C | G | G\nF | C | G | G\n"
          "Verse:\nC | G | Am | F\nC | G | Am | F\nChorus:\nF | C | G | G\nF | C | G | G\nOutro:\nC | C\n");
    CHECK(Session::stockChart("House", -1, error).rfind("A Minor, 124 BPM, 4/4\nIntro:\nAm | F | C | G\n", 0) == 0);
    CHECK(Session::stockChart("shuffle", 4, error).rfind("E Major, 100 BPM, 4/4\nIntro:\nB7 | A7 | E7 | B7\nVerse:\nE7 | E7 | E7 | E7\nA7 | A7 | E7 | E7\nB7 | A7 | E7 | B7\nChorus:", 0) == 0);
    // A flat key's chart is written with flats, and the chart reader takes those too.
    CHECK(Session::stockChart("rock", 5, error).rfind("F Major, 120 BPM, 4/4\nIntro:\nF | C | Dm | Bb\n", 0) == 0);
    CHECK(Session::stockChart("house", 7, error).rfind("G Minor, 124 BPM, 4/4\nIntro:\nGm | Eb | Bb | F\n", 0) == 0);
    CHECK(Session::stockChart("rock", 6, error).rfind("F# Major, 120 BPM, 4/4\nIntro:\nF# | C# | D#m | B\n", 0) == 0);
    CHECK(keySpellsFlat(10, "major"));
    CHECK(keySpellsFlat(10, "dorian"));
    CHECK(!keySpellsFlat(9, "minor"));
    CHECK(!keySpellsFlat(5, ""));
    CHECK(keyName(3, "major") == "Eb Major");
    CHECK(chordName(10, "m7", 1, true) == "Bbm7/Db");
    CHECK(chordName(10, "m7", 1) == "A#m7/C#");
    // The longer form: a bridge and a third chorus before the outro; a blues has a solo there.
    CHECK(Session::stockChart("rock", -1, error, 0, true).find("Chorus:\nF | C | G | G\nF | C | G | G\nBridge:\nAm | F | Dm | G\nAm | F | Dm | G\nChorus:\nF | C | G | G\nF | C | G | G\nOutro:\nC | C\n") != std::string::npos);
    CHECK(Session::stockChart("house", -1, error, 0, true).find("Bridge:\nF | G | Dm | E\n") != std::string::npos);
    {
        const std::string blues = Session::stockChart("shuffle", -1, error, 0, true), plain = Session::stockChart("shuffle", -1, error);
        CHECK(blues.find("Bridge:") == std::string::npos);
        const auto verse = plain.find("Verse:\n"), chorus = plain.find("Chorus:\n");
        REQUIRE((verse != std::string::npos && chorus != std::string::npos && chorus > verse));
        // The solo goes once round the verse's twelve bars, before a third chorus.
        CHECK(blues.find("Solo:\n" + plain.substr(verse + 7, chorus - verse - 7) + "Chorus:\n") != std::string::npos);
        CHECK(blues.size() > plain.size());
    }
    {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        std::vector<std::string> markers;
        double end = 0.0;
        REQUIRE(s.writeChordChart(s.state().tracks.front().clock, Session::stockChart("waltz", 10, error, 1, true), 0.0, markers, end, error, true, true));
        CHECK(markers.size() == 8);
        CHECK(end == doctest::Approx((4 + 48 + 2) * 3.0));
    }
    // Three progressions a style: different songs, and past the last the first comes round again.
    CHECK(Session::stockChart("rock", -1, error, 1).rfind("C Major, 120 BPM, 4/4\nIntro:\nC | F | G | F\n", 0) == 0);
    CHECK(Session::stockChartCount("polka") == 0);
    for (const auto& style : Session::songStyles()) {
        CHECK_MESSAGE(Session::stockChartCount(style) == 3, style);
        CHECK(Session::stockChart(style, -1, error, 3) == Session::stockChart(style, -1, error));
        CHECK(Session::stockChart(style, -1, error, 1) != Session::stockChart(style, -1, error, 2));
        CHECK(Session::stockChart(style, -1, error, 1) != Session::stockChart(style, -1, error));
    }
    for (const auto& style : Session::songStyles())
        for (const int root : {-1, 1, 3, 6, 10, 11}) {
            Session s;
            s.prepare(kRate, kBlock, 0, 2);
            const std::string clock = s.state().tracks.front().clock;
            const std::string chart = Session::stockChart(style, root, error, root < 0 ? 0 : root % 3);
            REQUIRE_MESSAGE(!chart.empty(), style);
            std::vector<std::string> markers;
            double end = 0.0;
            REQUIRE_MESSAGE(s.writeChordChart(clock, chart, 0.0, markers, end, error, true, true), style << " " << root << ": " << error);
            CHECK(markers.size() == 6);
            // Intro 4, two verses and two choruses of 8 (12 in a blues), outro 2.
            CHECK(end == doctest::Approx(style == "shuffle" ? (4 + 48 + 2) * 4.0 : style == "twelveeight" ? (4 + 48 + 2) * 6.0 : (4 + 32 + 2) * (style == "waltz" || style == "sixeight" ? 3.0 : style == "fivefour" ? 5.0 : style == "seveneight" ? 3.5 : 4.0)));
        }
}

TEST_CASE("a waltz is the style in three: the chord after the beat, and only on bars of three quarters") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    const std::string kit = s.addTrack("trigger", "Kit");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    std::string error;
    double end = 0.0;
    CHECK(Session::songStyleBeats("waltz") == 3);
    CHECK(Session::songStyleBeats("rock") == 4);
    REQUIRE(s.writeChords(clock, "C | Am | F | G", 0.0, end, error));
    // In 4/4 it is refused, and nothing is written.
    CHECK(s.partsFromChords(clock, -1.0, -1.0, error, {}, "waltz").empty());
    CHECK(error.find("3/4") != std::string::npos);
    for (const auto& t : s.state().tracks) CHECK(t.clips.empty());
    REQUIRE(s.setMeter(clock, 3, 4));
    REQUIRE(s.writeChords(clock, "C | Am | F | G", 0.0, end, error));
    CHECK(end == doctest::Approx(12.0));
    const auto written = s.partsFromChords(clock, 0.0, 12.0, error, {}, "waltz");
    REQUIRE_MESSAGE(written.size() == 3, error);
    for (const auto& w : written) {
        if (w.track == keys) CHECK(w.part == "afterbeats");
        if (w.track == bass) CHECK(w.part == "bass");
        if (w.track == kit) CHECK(w.part == "beat");
    }
    for (const auto& t : s.state().tracks) {
        REQUIRE(t.clips.size() == 1);
        const auto& c = t.clips.front();
        if (t.id == kit) {
            CHECK(c.name == "Waltz");
            CHECK(c.patternCycle == doctest::Approx(3.0));
        }
        if (t.id == keys) {
            // Beats two and three of each of the four bars, never the one.
            std::set<double> starts;
            for (const auto& n : c.notes) {
                starts.insert(n.start);
                CHECK(std::fmod(n.start, 3.0) > 0.5);
            }
            CHECK(starts.size() == 8);
        }
        if (t.id == bass) {
            REQUIRE(c.notes.size() == 4);
            for (const auto& n : c.notes) CHECK(std::fmod(n.start, 3.0) == doctest::Approx(0.0));
        }
    }
    CHECK(s.songStyleInUse(clock) == "waltz");
    // A song in three takes no style in four, and a song in four no waltz (checked in the test below).
    std::vector<Session::ChordPartClip> changed;
    CHECK(s.restyleSong(clock, "rock", changed, error) == -1);
    CHECK(error.find("three") != std::string::npos);
    // Six eight is not a waltz: a bar of three quarters counted in eighths.
    CHECK(s.restyleSong(clock, "sixeight", changed, error) == -1);
    CHECK(error.find("6/8") != std::string::npos);
}

TEST_CASE("the six eight style rolls the chord in eighths over a kick on one and a snare on four, only in 6/8") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string harp = s.addTrack(TrackKind::Midi, "Harp");
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    const std::string kit = s.addTrack("trigger", "Kit");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    std::string error;
    double end = 0.0;
    CHECK(Session::songStyleBeats("sixeight") == 6);
    // Refused in 4/4 and in 3/4.
    REQUIRE(s.writeChords(clock, "C | Em | F | G", 0.0, end, error));
    CHECK(s.partsFromChords(clock, -1.0, -1.0, error, {}, "sixeight").empty());
    CHECK(error.find("6/8") != std::string::npos);
    REQUIRE(s.setMeter(clock, 3, 4));
    CHECK(s.partsFromChords(clock, -1.0, -1.0, error, {}, "sixeight").empty());
    REQUIRE(s.setMeter(clock, 6, 8));
    CHECK(s.partsFromChords(clock, -1.0, -1.0, error, {}, "waltz").empty());
    REQUIRE(s.writeChords(clock, "C | Em | F | G", 0.0, end, error));
    CHECK(end == doctest::Approx(12.0));
    const auto written = s.partsFromChords(clock, 0.0, 12.0, error, {}, "sixeight");
    REQUIRE_MESSAGE(written.size() == 4, error);
    for (const auto& w : written) {
        if (w.track == keys) CHECK(w.part == "arpeggio");
        if (w.track == harp) CHECK(w.part == "chords");  // the arpeggio player holds the chords when the keys roll them
        if (w.track == bass) CHECK(w.part == "bass");
        if (w.track == kit) CHECK(w.part == "beat");
    }
    for (const auto& t : s.state().tracks) {
        REQUIRE(t.clips.size() == 1);
        const auto& c = t.clips.front();
        if (t.id == kit) {
            CHECK(c.name == "Six eight");
            CHECK(c.patternCycle == doctest::Approx(3.0));
        }
        if (t.id == keys) {
            // Six eighths to each of the four bars.
            std::set<double> starts;
            for (const auto& n : c.notes) starts.insert(n.start);
            CHECK(starts.size() == 24);
        }
    }
    CHECK(s.songStyleInUse(clock) == "sixeight");
    // The slow blues is for 12/8 and nothing else; there the styles in four and six eight are refused.
    CHECK(Session::songStyleBeats("twelveeight") == 12);
    std::vector<Session::ChordPartClip> changed;
    CHECK(s.restyleSong(clock, "twelveeight", changed, error) == -1);
    CHECK(error.find("12/8") != std::string::npos);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks))
        for (const auto& c : decltype(t.clips)(t.clips)) s.removeClip(t.id, c.id);
    REQUIRE(s.setMeter(clock, 12, 8));
    REQUIRE(s.writeChords(clock, "C7 | F7", 0.0, end, error));
    CHECK(end == doctest::Approx(12.0));
    CHECK(s.partsFromChords(clock, 0.0, 12.0, error, {}, "sixeight").empty());
    REQUIRE_MESSAGE(s.partsFromChords(clock, 0.0, 12.0, error, {}, "twelveeight").size() == 4, error);
    for (const auto& t : s.state().tracks)
        if (t.id == kit) {
            REQUIRE(t.clips.size() == 1);
            CHECK(t.clips.front().name == "Slow blues");
            CHECK(t.clips.front().patternCycle == doctest::Approx(6.0));
        }
    CHECK(s.songStyleInUse(clock) == "twelveeight");
    CHECK(s.restyleSong(clock, "rock", changed, error) == -1);
    CHECK(error.find("12/8") != std::string::npos);
    // The five four style is for 5/4 and nothing else: its beat is three beats and two, the chords are
    // short on every beat, and the styles in four are refused there.
    CHECK(Session::songStyleBeats("fivefour") == 5);
    CHECK(s.restyleSong(clock, "fivefour", changed, error) == -1);
    CHECK(error.find("5/4") != std::string::npos);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks))
        for (const auto& c : decltype(t.clips)(t.clips)) s.removeClip(t.id, c.id);
    REQUIRE(s.setMeter(clock, 5, 4));
    REQUIRE(s.writeChords(clock, "Am | Em7", 0.0, end, error));
    CHECK(end == doctest::Approx(10.0));
    REQUIRE_MESSAGE(s.partsFromChords(clock, 0.0, 10.0, error, {}, "fivefour").size() == 4, error);
    for (const auto& t : s.state().tracks)
        if (t.id == kit) {
            REQUIRE(t.clips.size() == 1);
            CHECK(t.clips.front().name == "Five four");
            CHECK(t.clips.front().patternCycle == doctest::Approx(5.0));
        }
    CHECK(s.songStyleInUse(clock) == "fivefour");
    CHECK(s.restyleSong(clock, "swing", changed, error) == -1);
    // The seven eight style is for 7/8: its beat is seven eighths long and the chord rolls in eighths.
    CHECK(Session::songStyleBeats("seveneight") == 7);
    CHECK(s.restyleSong(clock, "seveneight", changed, error) == -1);
    CHECK(error.find("7/8") != std::string::npos);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks))
        for (const auto& c : decltype(t.clips)(t.clips)) s.removeClip(t.id, c.id);
    REQUIRE(s.setMeter(clock, 7, 8));
    REQUIRE(s.writeChords(clock, "C | F", 0.0, end, error));
    CHECK(end == doctest::Approx(7.0));
    REQUIRE_MESSAGE(s.partsFromChords(clock, 0.0, 7.0, error, {}, "seveneight").size() == 4, error);
    for (const auto& t : s.state().tracks)
        if (t.id == kit) {
            REQUIRE(t.clips.size() == 1);
            CHECK(t.clips.front().name == "Seven eight");
            CHECK(t.clips.front().patternCycle == doctest::Approx(3.5));
        }
    CHECK(s.songStyleInUse(clock) == "seveneight");
    CHECK(s.restyleSong(clock, "rock", changed, error) == -1);
}

TEST_CASE("a restyled song takes the style's tempo when asked, in the same undo step") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    s.addTrack(TrackKind::Midi, "Bass");
    s.addTrack("trigger", "Kit");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    std::string error;
    double end = 0.0;
    std::vector<Session::ChordPartClip> changed;
    REQUIRE(s.setTempo(clock, 120.0));
    REQUIRE(s.writeChords(clock, "C F | G C", 0.0, end, error));
    REQUIRE(!s.partsFromChords(clock, -1.0, -1.0, error).empty());
    const auto bpm = [&] { return s.state().clocks.front().baseBpm; };
    REQUIRE(s.restyleSong(clock, "disco", changed, error) > 0);
    CHECK(bpm() == doctest::Approx(120.0));  // not asked: the song keeps its tempo
    const size_t steps = s.history().undo.size();
    REQUIRE(s.restyleSong(clock, "ballad", changed, error, true) > 0);
    CHECK(bpm() == doctest::Approx(72.0));
    CHECK(s.history().undo.size() == steps + 1);
    REQUIRE(s.undo());
    CHECK(bpm() == doctest::Approx(120.0));
    CHECK(s.songStyleInUse(clock) == "disco");
    // A refused restyle leaves the tempo alone.
    CHECK(s.restyleSong(clock, "disco", changed, error, true) == -1);
    CHECK(bpm() == doctest::Approx(120.0));
}

TEST_CASE("a song that already plays is played in another style where it stands") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    const std::string lead = s.addTrack(TrackKind::Midi, "Lead");
    const std::string kit = s.addTrack("trigger", "Kit");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    std::string error;
    double end = 0.0;
    std::vector<Session::ChordPartClip> changed;
    CHECK(s.restyleSong(clock, "swing", changed, error) == -1);  // no chords
    REQUIRE(s.writeChords(clock, "C F | G C | Am F | G C", 0.0, end, error));
    CHECK(s.restyleSong(clock, "swing", changed, error) == -1);  // nothing a style decides
    REQUIRE(s.partsFromChords(clock, -1.0, -1.0, error).size() == 4);
    const std::string verse = s.addMarker(0.0, "Verse");
    s.addMarker(s.secondsAt(clock, 8.0), "Chorus");
    REQUIRE(s.simplerSectionDrums(verse, error) > 0);  // the verse's drums: kick and snare only
    const auto clipsOf = [&](const std::string& track) {
        for (const auto& t : s.state().tracks)
            if (t.id == track) return t.clips;
        return std::vector<Clip>{};
    };
    const auto tune = clipsOf(lead).front().notes;
    const auto held = clipsOf(keys).front().notes;
    CHECK(s.restyleSong(clock, "polka", changed, error) == -1);
    CHECK(s.restyleSong(clock, "rock", changed, error) == -1);  // already
    CHECK(s.restyleSong(clock, "waltz", changed, error) == -1);  // the song is in four
    const size_t steps = s.history().undo.size();

    REQUIRE_MESSAGE(s.restyleSong(clock, "Swing", changed, error) == 4, error);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Song style");
    CHECK(s.songStyleInUse(clock) == "swing");
    for (const auto& w : changed) {
        if (w.track == keys) CHECK(w.part == "stabs");
        if (w.track == bass) CHECK(w.part == "bassWalk");
        CHECK(w.track != lead);
    }
    // The verse keeps only the kick of the new beat; the chorus is the whole pattern.
    const auto drums = clipsOf(kit);
    REQUIRE(drums.size() == 2);
    for (const auto& c : drums) {
        CHECK(c.name == "Ride swing");
        if (c.start < 1.0) {
            CHECK(c.pattern.empty());
            REQUIRE(!c.notes.empty());
            for (const auto& n : c.notes) CHECK((n.pitch == 35 || n.pitch == 36));
        } else {
            CHECK(!c.pattern.empty());
        }
    }
    // A chord on every beat, a bass note on every beat, the tune untouched, the pitched tracks swung.
    CHECK(clipsOf(keys).front().notes.size() > held.size());
    const auto walk = clipsOf(bass).front().notes;
    CHECK(walk.size() == 16);
    for (const auto& n : walk) CHECK((n.start >= 0.0 && n.start < 16.0));
    CHECK(clipsOf(lead).front().notes.size() == tune.size());
    for (const auto& t : s.state().tracks) {
        if (t.id == kit) CHECK(!t.groove.active());
        else CHECK(t.groove.swing == doctest::Approx(1.0 / 3.0));
    }
    // A shuffle swings as well, so nothing straightens on the way there.
    REQUIRE_MESSAGE(s.restyleSong(clock, "shuffle", changed, error) == 4, error);
    for (const auto& t : s.state().tracks)
        if (t.id != kit) CHECK(t.groove.swing == doctest::Approx(1.0 / 3.0));
    s.undo();
    // To another style: the swing goes with it.
    REQUIRE_MESSAGE(s.restyleSong(clock, "disco", changed, error) == 4, error);
    for (const auto& t : s.state().tracks) CHECK(!t.groove.active());
    for (const auto& c : clipsOf(kit)) CHECK(c.name == "Disco");
    s.undo();
    s.undo();
    CHECK(s.songStyleInUse(clock) == "rock");
    CHECK(clipsOf(keys).front().notes.size() == held.size());
}

TEST_CASE("a section's drums thin to the kick and snare, a pattern clip too") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string kit = s.addTrack("trigger", "Kit");
    const std::string hats = s.addTrack("trigger", "Hats");
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    std::string clock, error;
    for (const auto& t : s.state().tracks)
        if (t.id == kit) clock = t.clock;
    std::vector<ClipNote> beat, ticks;
    for (int e = 0; e < 32; ++e) {
        if (e % 2 == 0) beat.push_back(ClipNote{e * 0.5, 0.25, e % 4 == 0 ? 36 : 38, 0.8f});
        beat.push_back(ClipNote{e * 0.5, 0.25, 42, 0.6f});
        ticks.push_back(ClipNote{e * 0.5, 0.25, 42, 0.6f});
    }
    s.addMidiClip(kit, 0.0, 16.0, beat);
    s.addMidiClip(hats, 0.0, 16.0, ticks);
    s.addMidiClip(keys, 0.0, 16.0, {ClipNote{0.0, 16.0, 60, 0.8f}});
    s.addMarker(0.0, "Verse");
    const std::string chorus = s.addMarker(s.secondsAt(clock, 8.0), "Chorus");
    s.addMarker(s.secondsAt(clock, 16.0), "End");
    CHECK(s.simplerSectionDrums("nothing", error) == -1);
    const size_t steps = s.history().undo.size();

    // The kit loses its hats in the chorus; the hats track would fall silent, so it stays.
    REQUIRE(s.simplerSectionDrums(chorus, error) == 1);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Simpler drums");
    for (const auto& t : s.state().tracks) {
        if (t.id == hats) CHECK(t.clips.size() == 1);
        if (t.id == keys) CHECK(t.clips.size() == 1);
        if (t.id != kit) continue;
        REQUIRE(t.clips.size() == 2);
        for (const auto& c : t.clips) {
            int heard = 0, hat = 0;
            for (const auto& n : c.notes)
                if (n.start >= c.offset - 1e-6 && n.start < c.offset + c.length - 1e-6) {
                    ++heard;
                    if (n.pitch == 42) ++hat;
                }
            if (c.start < 4.0) {
                CHECK(heard == 24);
                CHECK(hat == 16);
            } else {
                CHECK(c.start == doctest::Approx(8.0));
                CHECK(heard == 8);
                CHECK(hat == 0);
            }
        }
    }
    // Already thin: nothing to do and no undo step.
    CHECK(s.simplerSectionDrums(chorus, error) == 0);
    CHECK(s.history().undo.size() == steps + 1);
    s.undo();
    for (const auto& t : s.state().tracks)
        if (t.id == kit) CHECK(t.clips.size() == 1);

    // A beat written as a pattern becomes plain notes where it is thinned.
    const std::string pat = s.addMidiClip(hats, 16.0, 8.0, {});
    REQUIRE(s.setClipPattern(hats, pat, "[bd,hh] hh [sd,hh] hh", 4.0, error));
    const std::string last = s.addMarker(s.secondsAt(clock, 24.0), "After");
    std::string end;
    for (const auto& m : s.markers())
        if (m.name == "End") end = m.id;
    REQUIRE(s.simplerSectionDrums(end, error) == 1);
    for (const auto& t : s.state().tracks)
        if (t.id == hats)
            for (const auto& c : t.clips)
                if (c.id == pat) {
                    CHECK(c.pattern.empty());
                    CHECK(c.notes.size() == 4);
                }
    (void)last;
}

TEST_CASE("a section's parts are doubled an octave up, the bass and the drums left single") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    const std::string kit = s.addTrack("trigger", "Kit");
    const std::string clock = s.state().tracks.front().clock;
    std::string error;
    std::vector<ClipNote> chords, low, hits;
    for (int q = 0; q < 16; q += 4) {
        chords.push_back(ClipNote{double(q), 4.0, 60, 0.8f});
        chords.push_back(ClipNote{double(q), 4.0, 64, 0.8f});
        low.push_back(ClipNote{double(q), 4.0, 36, 0.8f});
        hits.push_back(ClipNote{double(q), 0.25, 36, 0.8f});
    }
    s.addMidiClip(keys, 0.0, 16.0, chords);
    s.addMidiClip(bass, 0.0, 16.0, low);
    s.addMidiClip(kit, 0.0, 16.0, hits);
    s.addMarker(0.0, "Verse");
    const std::string chorus = s.addMarker(s.secondsAt(clock, 8.0), "Chorus");
    CHECK(s.doubleSectionOctave("nothing", {}, error) == -1);
    CHECK(s.doubleSectionOctave(chorus, {kit}, error) == -1);
    const size_t steps = s.history().undo.size();

    REQUIRE(s.doubleSectionOctave(chorus, {}, error) == 4);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Octave doubling");
    for (const auto& t : s.state().tracks) {
        if (t.id != keys) {
            CHECK(t.clips.size() == 1);
            continue;
        }
        REQUIRE(t.clips.size() == 2);
        for (const auto& c : t.clips) {
            int heard = 0, high = 0;
            for (const auto& n : c.notes)
                if (n.start >= c.offset - 1e-6 && n.start < c.offset + c.length - 1e-6) {
                    ++heard;
                    if (n.pitch >= 72) {
                        ++high;
                        CHECK(n.velocity == doctest::Approx(0.64f));
                    }
                }
            CHECK(heard == (c.start < 4.0 ? 4 : 8));
            CHECK(high == (c.start < 4.0 ? 0 : 4));
        }
    }
    // A second run finds every note paired and takes no undo step.
    CHECK(s.doubleSectionOctave(chorus, {}, error) == 0);
    CHECK(s.history().undo.size() == steps + 1);
    // The bass only when it is asked for by name.
    CHECK(s.doubleSectionOctave(chorus, {bass}, error) == 2);
    s.undo();
    s.undo();
    for (const auto& t : s.state().tracks) CHECK(t.clips.size() == 1);
}

TEST_CASE("an intro is the song's opening bars once more, without the drums and the bass") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    const std::string kit = s.addTrack("trigger", "Kit");
    const std::string clock = s.state().tracks.front().clock;
    std::string error;
    std::vector<std::string> out;
    CHECK(s.addIntro(4, out, error).empty());  // nothing plays yet
    s.addMidiClip(keys, 0.0, 32.0, {ClipNote{0.0, 4.0, 60, 0.8f}, ClipNote{16.0, 4.0, 64, 0.8f}});
    s.addMidiClip(bass, 0.0, 32.0, {ClipNote{0.0, 4.0, 36, 0.8f}});
    s.addMidiClip(kit, 0.0, 32.0, {ClipNote{0.0, 0.25, 36, 0.8f}});
    const std::string verse = s.addMarker(0.0, "Verse");
    CHECK(s.addIntro(40, out, error).empty());
    const size_t steps = s.history().undo.size();

    const std::string intro = s.addIntro(4, out, error);
    REQUIRE(!intro.empty());
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Add an intro");
    CHECK(out == std::vector<std::string>{kit, bass});
    REQUIRE(s.markers().size() == 2);
    for (const auto& m : s.markers()) {
        if (m.id == intro) {
            CHECK(m.name == "Intro");
            CHECK(m.seconds == doctest::Approx(0.0));
        }
        if (m.id == verse) CHECK(m.seconds == doctest::Approx(s.secondsAt(clock, 16.0)));
    }
    // Each track: a piece over the intro, muted on the kit and the bass, and the song after it.
    for (const auto& t : s.state().tracks) {
        double end = 0.0;
        for (const auto& c : t.clips) {
            end = std::max(end, c.start + c.length);
            if (c.start < 16.0 - 1e-6) {
                CHECK(c.start + c.length <= 16.0 + 1e-6);
                CHECK(c.muted == (t.id != keys));
            } else {
                CHECK(!c.muted);
            }
        }
        CHECK(end == doctest::Approx(48.0));
    }
    // A song that starts with an intro does not get another.
    CHECK(s.addIntro(4, out, error).empty());
    s.undo();
    CHECK(s.markers().size() == 1);
    for (const auto& t : s.state().tracks) CHECK(t.clips.size() == 1);
}

TEST_CASE("a section's chords turn to another inversion, single notes and the other sections left") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    const std::string kit = s.addTrack("trigger", "Kit");
    const std::string clock = s.state().tracks.front().clock;
    std::string error;
    std::vector<ClipNote> chords, low;
    for (int q = 0; q < 16; q += 4) {
        for (const int pitch : {60, 64, 67}) chords.push_back(ClipNote{double(q), 4.0, pitch, 0.8f});
        low.push_back(ClipNote{double(q), 4.0, 36, 0.8f});
    }
    s.addMidiClip(keys, 0.0, 16.0, chords);
    s.addMidiClip(bass, 0.0, 16.0, low);
    s.addMarker(0.0, "Verse");
    const std::string second = s.addMarker(s.secondsAt(clock, 8.0), "Verse");
    CHECK(s.turnSectionChords("nothing", ChordTurn::Up, {}, error) == -1);
    CHECK(s.turnSectionChords(second, ChordTurn::Up, {kit}, error) == -1);
    // The bass plays single notes: nothing to turn, and no undo step.
    const size_t steps = s.history().undo.size();
    CHECK(s.turnSectionChords(second, ChordTurn::Up, {bass}, error) == 0);
    CHECK(s.history().undo.size() == steps);

    REQUIRE(s.turnSectionChords(second, ChordTurn::Up, {}, error) == 2);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Section voicings");
    for (const auto& t : s.state().tracks) {
        if (t.id == bass) CHECK(t.clips.size() == 1);
        if (t.id != keys) continue;
        REQUIRE(t.clips.size() == 2);
        for (const auto& c : t.clips) {
            std::vector<int> heard;
            for (const auto& n : c.notes)
                if (n.start >= c.offset - 1e-6 && n.start < c.offset + c.length - 1e-6) heard.push_back(n.pitch);
            std::sort(heard.begin(), heard.end());
            if (c.start < 4.0) CHECK(heard == std::vector<int>{60, 60, 64, 64, 67, 67});
            else CHECK(heard == std::vector<int>{64, 64, 67, 67, 72, 72});
        }
    }
    s.undo();
    for (const auto& t : s.state().tracks)
        if (t.id != kit) CHECK(t.clips.size() == 1);
}

TEST_CASE("fills for every section leave a stop alone") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string kit = s.addTrack("trigger", "Kit");
    const std::string clock = s.state().tracks.front().clock;
    std::string error;
    s.addMidiClip(kit, 0.0, 48.0, {ClipNote{0.0, 0.25, 36, 0.8f}});
    s.addMarker(0.0, "Intro");
    const std::string verse = s.addMarker(s.secondsAt(clock, 16.0), "Verse");
    const std::string chorus = s.addMarker(s.secondsAt(clock, 32.0), "Chorus");
    REQUIRE(s.breakBeforeSection(chorus, true, 0, error, true) == 1);
    std::vector<Session::ClipRef> written;
    // The verse gets its fill; the bar of the stop keeps its silence.
    REQUIRE(s.fillBeforeSections("", "", -1, written, error) == 1);
    bool inTheStop = false;
    for (const auto& c : s.state().tracks.front().clips) {
        if (c.id == written[0].clip) CHECK(c.start == doctest::Approx(12.0));
        if (c.start > 29.0 - 1e-6 && c.start < 32.0 - 1e-6) inTheStop = true;
    }
    CHECK(!inTheStop);
    // With only the stop left to fill, nothing is written and no undo step is taken.
    REQUIRE(s.breakBeforeSection(verse, true, 0, error, true) == 1);
    const size_t steps = s.history().undo.size();
    CHECK(s.fillBeforeSections("", "", -1, written, error) == 0);
    CHECK(s.history().undo.size() == steps);
    // Asked for by its marker, the fill is written all the same.
    CHECK(s.fillBeforeSections(chorus, "", 0, written, error) == 1);
}

TEST_CASE("the verses and the last chorus are set apart by their names in one undo step") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string kit = s.addTrack("trigger", "Kit");
    const std::string clock = s.state().tracks.front().clock;
    std::string error;
    std::vector<Session::SectionVariation> rows;
    std::vector<ClipNote> chords, beat;
    for (int q = 0; q < 32; q += 4)
        for (const int pitch : {60, 64, 67}) chords.push_back(ClipNote{double(q), 4.0, pitch, 0.8f});
    for (int e = 0; e < 64; ++e) {
        if (e % 2 == 0) beat.push_back(ClipNote{e * 0.5, 0.25, e % 4 == 0 ? 36 : 38, 0.8f});
        beat.push_back(ClipNote{e * 0.5, 0.25, 42, 0.6f});
    }
    s.addMidiClip(keys, 0.0, 32.0, chords);
    s.addMidiClip(kit, 0.0, 32.0, beat);
    s.addMarker(0.0, "Intro");
    CHECK(s.varySectionsByName(rows, error) == -1);  // nothing is named for a verse or a chorus
    for (const auto& m : std::vector<MarkerInfo>(s.markers())) s.removeMarker(m.id);
    const char* names[] = {"Verse", "Chorus", "Verse 2", "Chorus"};
    std::vector<std::string> ids;
    for (int i = 0; i < 4; ++i) ids.push_back(s.addMarker(s.secondsAt(clock, i * 8.0), names[i]));
    const size_t steps = s.history().undo.size();

    REQUIRE(s.varySectionsByName(rows, error) == 7);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Set sections apart");
    std::vector<std::pair<std::string, std::string>> made;
    for (const auto& r : rows) made.emplace_back(r.marker, r.change);
    CHECK(made == std::vector<std::pair<std::string, std::string>>{
                      {ids[0], "simpleDrums"}, {ids[2], "simpleDrums"}, {ids[2], "turnedChords"}, {ids[1], "rideCymbal"},
                      {ids[3], "rideCymbal"}, {ids[3], "stop"}, {ids[3], "doubled"}});
    // What is heard from a quarter on, by pitch.
    auto heard = [&](const std::string& track, double from, double to) {
        std::vector<int> pitches;
        for (const auto& t : s.state().tracks)
            if (t.id == track)
                for (const auto& c : t.clips)
                    for (const auto& n : c.notes) {
                        if (n.start < c.offset - 1e-6 || n.start >= c.offset + c.length - 1e-6) continue;
                        const double at = c.start + n.start - c.offset;
                        if (at >= from - 1e-6 && at < to - 1e-6) pitches.push_back(n.pitch);
                    }
        std::sort(pitches.begin(), pitches.end());
        return pitches;
    };
    CHECK(heard(kit, 0.0, 4.0) == std::vector<int>{36, 36, 38, 38});         // the first verse without its hats
    CHECK(heard(kit, 8.0, 9.0) == std::vector<int>{36, 51, 51});             // the chorus has them on the ride
    CHECK(heard(keys, 0.0, 4.0) == std::vector<int>{60, 64, 67});
    CHECK(heard(keys, 16.0, 20.0) == std::vector<int>{64, 67, 72});          // the second verse turned
    CHECK(heard(keys, 20.0, 21.0) == std::vector<int>{64, 67, 72});          // beat one before the stop
    CHECK(heard(keys, 21.0, 24.0).empty());
    CHECK(heard(kit, 21.0, 24.0).empty());
    CHECK(heard(keys, 24.0, 28.0) == std::vector<int>{60, 64, 67, 72, 76, 79});  // the last chorus doubled
    CHECK(heard(keys, 8.0, 12.0) == std::vector<int>{60, 64, 67});           // the first chorus as it was

    // Again: nothing is left to do, and no undo step is taken.
    CHECK(s.varySectionsByName(rows, error) == 0);
    CHECK(s.history().undo.size() == steps + 1);
    s.undo();
    CHECK(heard(keys, 16.0, 20.0) == std::vector<int>{60, 64, 67});
}

TEST_CASE("a section's hi-hats move to the ride cymbal") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string kit = s.addTrack("trigger", "Kit");
    const std::string clock = s.state().tracks.front().clock;
    std::string error;
    std::vector<ClipNote> beat;
    for (int e = 0; e < 32; ++e) {
        if (e % 2 == 0) beat.push_back(ClipNote{e * 0.5, 0.25, e % 4 == 0 ? 36 : 38, 0.8f});
        beat.push_back(ClipNote{e * 0.5, 0.25, 42, 0.6f});
    }
    s.addMidiClip(kit, 0.0, 16.0, beat);
    s.addMarker(0.0, "Verse");
    const std::string chorus = s.addMarker(s.secondsAt(clock, 8.0), "Chorus");
    const size_t steps = s.history().undo.size();
    CHECK(s.simplerSectionDrums(chorus, error, false, true) == 1);  // a look changes nothing
    CHECK(s.history().undo.size() == steps);

    REQUIRE(s.simplerSectionDrums(chorus, error, true, true) == 1);
    CHECK(s.history().undo.back() == "Ride cymbal");
    const auto clips = s.state().tracks.front().clips;
    REQUIRE(clips.size() == 2);
    for (const auto& c : clips) {
        int heard = 0, hats = 0, ride = 0;
        for (const auto& n : c.notes)
            if (n.start >= c.offset - 1e-6 && n.start < c.offset + c.length - 1e-6) {
                ++heard;
                hats += n.pitch == 42;
                ride += n.pitch == 51;
            }
        CHECK(heard == 24);
        CHECK(hats == (c.start < 4.0 ? 16 : 0));
        CHECK(ride == (c.start < 4.0 ? 0 : 16));
    }
    CHECK(s.simplerSectionDrums(chorus, error, true, true) == 0);
    CHECK(s.history().undo.size() == steps + 1);
}

TEST_CASE("an answering line: chord tones climb where the highest other part rests") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string lead = s.addTrack(TrackKind::Midi, "Lead");
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    std::string error;
    REQUIRE(s.setChords(clock, {{0.0, 0, "maj", -1}, {4.0, 5, "maj", -1}}, error));  // C, then F
    // Nothing to answer yet: refused, and no undo step.
    const size_t steps = s.history().undo.size();
    CHECK(s.clipFromChords(keys, ChordPart::Answer, 0.0, 8.0, error).empty());
    CHECK(error.find("melody") != std::string::npos);
    CHECK(s.history().undo.size() == steps);
    // The bass plays throughout; the lead, higher, sings two beats of the first bar and then waits until beat 2 of the next.
    s.addMidiClip(bass, 0.0, 8.0, {ClipNote{0.0, 8.0, 36, 0.8f}});
    s.addMidiClip(lead, 0.0, 8.0, {ClipNote{0.0, 1.0, 76, 0.8f}, ClipNote{1.0, 1.0, 79, 0.8f}, ClipNote{5.0, 0.5, 77, 0.8f}});
    const size_t before = s.history().undo.size();
    const std::string id = s.clipFromChords(keys, ChordPart::Answer, 0.0, 8.0, error);
    REQUIRE_MESSAGE(!id.empty(), error);
    CHECK(s.history().undo.size() == before + 1);
    for (const auto& t : s.state().tracks) {
        if (t.id != keys) continue;
        REQUIRE(t.clips.size() == 1);
        const auto& c = t.clips[0];
        CHECK(c.name == "Answer");
        // The rest from 2 to 5: four eighths (the most a phrase takes), up C and into F as the chord changes; the rest from 5.5 to 8: four more up F.
        REQUIRE(c.notes.size() == 8);
        CHECK(c.notes[0].start == doctest::Approx(2.0));
        CHECK(c.notes[0].pitch == 55);
        CHECK(c.notes[1].pitch == 60);
        CHECK(c.notes[2].pitch == 64);
        CHECK(c.notes[3].start == doctest::Approx(3.5));
        CHECK(c.notes[3].pitch == 67);
        CHECK(c.notes[3].start + c.notes[3].length <= 4.5 + 1e-9);
        CHECK(c.notes[4].start == doctest::Approx(5.5));
        CHECK(c.notes[4].pitch == 57);
        CHECK(c.notes[7].start + c.notes[7].length <= 7.5 + 1e-9);
    }
    s.undo();
    for (const auto& t : s.state().tracks)
        if (t.id == keys) CHECK(t.clips.empty());
}

TEST_CASE("two tracks trade parts in one section and keep them everywhere else") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string guitar = s.addTrack(TrackKind::Midi, "Guitar");
    const std::string kit = s.addTrack("trigger", "Kit");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == keys) clock = t.clock;
    // Keys play 60 through twelve bars; the guitar plays 72 only in the middle four.
    s.addMidiClip(keys, 0.0, 48.0, {ClipNote{0.0, 1.0, 60, 0.8f}, ClipNote{16.0, 1.0, 60, 0.8f}, ClipNote{32.0, 1.0, 60, 0.8f}});
    s.addMidiClip(guitar, 16.0, 16.0, {ClipNote{0.0, 1.0, 72, 0.8f}});
    s.addMidiClip(kit, 0.0, 48.0, {ClipNote{0.0, 0.25, 36, 0.8f}});
    s.addMarker(0.0, "Verse");
    const std::string bridge = s.addMarker(s.secondsAt(clock, 16.0), "Bridge");
    s.addMarker(s.secondsAt(clock, 32.0), "Verse");
    std::string error;
    // A drum track cannot trade with a track that plays notes, and nothing is recorded for the attempt.
    const size_t steps = s.history().undo.size();
    CHECK(s.swapSectionParts(bridge, keys, kit, error) == -1);
    CHECK(s.swapSectionParts(bridge, keys, keys, error) == -1);
    CHECK(s.swapSectionParts("nope", keys, guitar, error) == -1);
    CHECK(s.history().undo.size() == steps);
    REQUIRE_MESSAGE(s.swapSectionParts(bridge, keys, guitar, error) == 2, error);
    CHECK(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Trade parts in a section");
    for (const auto& t : s.state().tracks) {
        if (t.id == keys) {
            // The verses either side, and the guitar's line in the bridge.
            REQUIRE(t.clips.size() == 3);
            for (const auto& c : t.clips) {
                const bool middle = c.start == doctest::Approx(16.0);
                REQUIRE(!c.notes.empty());
                CHECK(c.notes[0].pitch == (middle ? 72 : 60));
            }
        }
        if (t.id == guitar) {
            REQUIRE(t.clips.size() == 1);
            CHECK(t.clips[0].start == doctest::Approx(16.0));
            CHECK(t.clips[0].length == doctest::Approx(16.0));
            CHECK(t.clips[0].notes[0].pitch == 60);
        }
    }
    s.undo();
    for (const auto& t : s.state().tracks) {
        if (t.id == keys) CHECK(t.clips.size() == 1);
        if (t.id == guitar) CHECK(t.clips.size() == 1);
    }
}

TEST_CASE("a harmony under the tune: chord tones a third to a sixth below, note for note") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string lead = s.addTrack(TrackKind::Midi, "Lead");
    const std::string voice = s.addTrack(TrackKind::Midi, "Voice");
    const std::string bass = s.addTrack(TrackKind::Midi, "Bass");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == voice) clock = t.clock;
    std::string error;
    REQUIRE(s.setChords(clock, {{0.0, 9, "min", -1}, {4.0, 7, "maj", -1}}, error));  // Am, then G
    const size_t steps = s.history().undo.size();
    CHECK(s.clipFromChords(voice, ChordPart::Harmony, 0.0, 8.0, error).empty());
    CHECK(s.history().undo.size() == steps);
    s.addMidiClip(bass, 0.0, 8.0, {ClipNote{0.0, 4.0, 33, 0.8f}, ClipNote{4.0, 4.0, 31, 0.8f}});
    // The tune: E5 D5 C5 over Am, then D5 B4 over G.
    s.addMidiClip(lead, 0.0, 8.0, {ClipNote{0.0, 1.0, 76, 0.8f}, ClipNote{1.0, 1.0, 74, 0.8f}, ClipNote{2.0, 2.0, 72, 0.8f}, ClipNote{4.0, 2.0, 74, 0.8f}, ClipNote{6.0, 2.0, 71, 0.8f}});
    const std::string id = s.clipFromChords(voice, ChordPart::Harmony, 0.0, 8.0, error);
    REQUIRE_MESSAGE(!id.empty(), error);
    CHECK(s.history().undo.size() == steps + 3);
    for (const auto& t : s.state().tracks) {
        if (t.id != voice) continue;
        REQUIRE(t.clips.size() == 1);
        const auto& c = t.clips[0];
        CHECK(c.name == "Harmony");
        REQUIRE(c.notes.size() == 5);
        const int expected[] = {72, 69, 69, 71, 67};  // C under E, A under D, A under C; B under D, G under B
        for (size_t i = 0; i < 5; ++i) CHECK(c.notes[i].pitch == expected[i]);
        CHECK(c.notes[2].start == doctest::Approx(2.0));
        CHECK(c.notes[2].length == doctest::Approx(2.0));
        CHECK(c.notes[0].velocity == doctest::Approx(0.68));
    }
}

TEST_CASE("simpler drums and the ride pass over a fill and a crash written before") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string kit = s.addTrack("trigger", "Kit");
    std::string clock;
    for (const auto& t : s.state().tracks)
        if (t.id == kit) clock = t.clock;
    // A verse of four bars: a crash clip on its first beat, three bars of kick, snare and hats, and a tom fill in its last bar.
    const std::string crash = s.addMidiClip(kit, 0.0, 1.0, {ClipNote{0.0, 0.25, 36, 0.8f}, ClipNote{0.0, 0.25, 42, 0.8f}, ClipNote{0.0, 0.25, 49, 0.8f}});
    s.renameClip(kit, crash, "Crash");
    s.addMidiClip(kit, 1.0, 11.0, {ClipNote{0.0, 0.25, 36, 0.8f}, ClipNote{1.0, 0.25, 38, 0.8f}, ClipNote{2.0, 0.25, 42, 0.8f}, ClipNote{3.0, 0.25, 42, 0.8f}});
    const std::string fill = s.addMidiClip(kit, 12.0, 4.0, {ClipNote{0.0, 0.25, 38, 0.8f}, ClipNote{1.0, 0.25, 45, 0.8f}, ClipNote{2.0, 0.25, 43, 0.8f}, ClipNote{3.0, 0.25, 41, 0.8f}});
    const std::string verse = s.addMarker(0.0, "Verse");
    s.addMarker(s.secondsAt(clock, 16.0), "Chorus");
    std::string error;
    REQUIRE_MESSAGE(s.simplerSectionDrums(verse, error) == 1, error);
    for (const auto& t : s.state().tracks)
        for (const auto& c : t.clips) {
            if (c.id == crash) CHECK(c.notes.size() == 3);
            if (c.id == fill) CHECK(c.notes.size() == 4);
            if (c.id != crash && c.id != fill) CHECK(c.notes.size() == 2);  // the hats went
        }
    // Nothing more to thin, and the ride finds no hat outside the crash.
    CHECK(s.simplerSectionDrums(verse, error) == 0);
    CHECK(s.simplerSectionDrums(verse, error, true, true) == 0);
}

TEST_CASE("a chart's first line gives a whole song its key, tempo and meter") {
    using namespace signalbox;
    int root = 0, numerator = 0, denominator = 0;
    std::string scale;
    double bpm = 0.0;
    CHECK(Session::chartHeader("\nBb Minor, 96.5 BPM, 3/4\n\nVerse:\ni | iv\n", root, scale, bpm, numerator, denominator));
    CHECK(root == 10);
    CHECK(scale == "minor");
    CHECK(bpm == doctest::Approx(96.5));
    CHECK(numerator == 3);
    CHECK(denominator == 4);
    CHECK(Session::chartHeader("84 BPM", root, scale, bpm, numerator, denominator));
    CHECK(root == -1);
    CHECK(scale.empty());
    CHECK(bpm == doctest::Approx(84.0));
    CHECK(numerator == 0);
    CHECK_FALSE(Session::chartHeader("Verse:\nC | F\n", root, scale, bpm, numerator, denominator));
    CHECK_FALSE(Session::chartHeader("C | F BPM\n", root, scale, bpm, numerator, denominator));

    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string clock = s.state().clocks.front().id;
    const std::string chart = "A Minor, 90 BPM, 3/4\n\nVerse:\ni | VII | VI | V\n\nChorus:\nIII | VII | i | i\n";
    std::vector<std::string> markers;
    double end = 0.0;
    std::string error;
    const double before = s.state().clocks.front().bpm;
    // Only a look: nothing changes, and the numerals are read in the chart's own key.
    const size_t steps = s.history().undo.size();
    REQUIRE(s.writeChordChart(clock, chart, 0.0, markers, end, error, false, true));
    CHECK(s.state().clocks.front().bpm == doctest::Approx(before));
    CHECK(s.history().undo.size() == steps);
    // Without the header's say the numerals have no key here.
    CHECK_FALSE(s.writeChordChart(clock, chart, 0.0, markers, end, error, false));
    REQUIRE(s.writeChordChart(clock, chart, 0.0, markers, end, error, true, true));
    const auto info = s.state().clocks.front();
    CHECK(info.bpm == doctest::Approx(90.0));
    CHECK(info.baseMeter.numerator == 3);  // the meter as set; what plays follows on the audio thread
    CHECK(info.baseMeter.denominator == 4);
    CHECK(info.numerator == 3);  // and read back at once, before the audio thread has run
    CHECK(info.denominator == 4);
    CHECK(info.keyAt(0.0).first == 9);
    CHECK(info.keyAt(0.0).second == "minor");
    CHECK(end == doctest::Approx(24.0));  // eight bars of three quarters
    REQUIRE(info.chords.size() >= 2);
    CHECK(info.chords[0].root == 9);
    CHECK(info.chords[1].root == 7);
    CHECK(info.chords[1].quarter == doctest::Approx(3.0));
    REQUIRE(markers.size() == 2);
    CHECK(s.markers()[1].seconds == doctest::Approx(12.0 * 60.0 / 90.0));
    // One step takes all of it back.
    CHECK(s.history().undo.size() == steps + 1);
    s.undo();
    CHECK(s.state().clocks.front().bpm == doctest::Approx(before));
    CHECK(s.state().clocks.front().baseMeter.numerator == 4);
    CHECK(s.markers().empty());
}

TEST_CASE("levels by listening put a quiet part and a loud one where their roles belong, in one undo step") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string lead = s.addTrack(TrackKind::Midi, "Lead");
    const std::string rest = s.addTrack(TrackKind::Midi, "Empty");
    std::string error;
    // One track alone is nothing to balance.
    s.addMidiClip(keys, 0.0, 8.0, {ClipNote{0.0, 4.0, 60, 0.9f}, ClipNote{4.0, 4.0, 64, 0.9f}});
    CHECK_FALSE(s.levelByListening({}, error));
    CHECK_FALSE(s.levelByListening({"nope"}, error));
    // The lead plays far softer than the keys, and for half the time.
    s.addMidiClip(lead, 0.0, 4.0, {ClipNote{0.0, 2.0, 72, 0.2f}, ClipNote{2.0, 2.0, 76, 0.2f}});
    const size_t steps = s.history().undo.size();
    error.clear();
    REQUIRE_MESSAGE(s.levelByListening({}, error), error);
    CHECK_FALSE(s.levelByListening({}, error));  // one at a time
    CHECK(s.listenStatus().running);
    for (int i = 0; i < 4000 && s.listenStatus().running; ++i) s.idle();
    auto status = s.listenStatus();
    REQUIRE(status.finished);
    CHECK(status.error.empty());
    REQUIRE(status.tracks.size() == 2);  // the empty track is passed over
    const auto& k = status.tracks[0];
    const auto& l = status.tracks[1];
    CHECK(k.id == keys);
    CHECK(k.role == "support");
    CHECK(l.role == "lead");
    CHECK(k.loudness > l.loudness + 3.0);  // the keys were heard as the louder part
    // The quiet lead needs the most fader, so it sits at the top; the keys come down under it.
    CHECK(l.gain == doctest::Approx(0.8f));
    CHECK(status.trim == 0.0);  // two quiet parts leave room at the top
    CHECK(status.peak < -1.0);
    CHECK(k.gain < 0.6f);
    // Behind the faders the lead now sits where a lead belongs against an accompaniment: 0.7 to 0.5.
    const double after = (l.loudness + 20.0 * std::log10(l.gain)) - (k.loudness + 20.0 * std::log10(k.gain));
    CHECK(after == doctest::Approx(20.0 * std::log10(0.7 / 0.5)).epsilon(0.05));
    for (const auto& t : s.state().tracks) {
        if (t.id == keys) CHECK(t.gain == doctest::Approx(k.gain));
        if (t.id == lead) CHECK(t.gain == doctest::Approx(l.gain));
    }
    REQUIRE(s.history().undo.size() == steps + 1);
    CHECK(s.history().undo.back() == "Levels by listening");

    // A second listen hears the same and moves nothing.
    REQUIRE(s.levelByListening({}, error));
    for (int i = 0; i < 4000 && s.listenStatus().running; ++i) s.idle();
    status = s.listenStatus();
    REQUIRE(status.tracks.size() == 2);
    CHECK_FALSE(status.tracks[0].changed);
    CHECK_FALSE(status.tracks[1].changed);
    CHECK(s.history().undo.size() == steps + 1);
    s.undo();
    for (const auto& t : s.state().tracks)
        if (t.id == keys) CHECK(t.gain != doctest::Approx(k.gain));
}

TEST_CASE("levels by listening to one section balance the tracks that play there and leave the rest") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    const std::string keys = s.addTrack(TrackKind::Midi, "Keys");
    const std::string lead = s.addTrack(TrackKind::Midi, "Lead");
    const std::string pad = s.addTrack(TrackKind::Midi, "Pad");
    const std::string clock = s.state().tracks.front().clock;
    // A verse with keys and a pad, then a chorus where the keys play on and a soft lead joins.
    s.addMidiClip(keys, 0.0, 16.0, {ClipNote{0.0, 8.0, 60, 0.9f}, ClipNote{8.0, 8.0, 64, 0.9f}});
    s.addMidiClip(pad, 0.0, 8.0, {ClipNote{0.0, 8.0, 55, 0.5f}});
    s.addMidiClip(lead, 8.0, 8.0, {ClipNote{0.0, 4.0, 72, 0.2f}, ClipNote{4.0, 4.0, 76, 0.2f}});
    const std::string verse = s.addMarker(0.0, "Verse");
    const std::string chorus = s.addMarker(s.secondsAt(clock, 8.0), "Chorus");
    std::string error;
    CHECK_FALSE(s.levelByListening({}, error, "nope"));
    // A section where one track alone plays is nothing to balance.
    const std::string after = s.addMarker(s.secondsAt(clock, 16.0), "After");
    CHECK_FALSE(s.levelByListening({}, error, after));
    s.removeMarker(after);
    float padGain = 0.0f;
    for (const auto& t : s.state().tracks)
        if (t.id == pad) padGain = t.gain;

    error.clear();
    REQUIRE_MESSAGE(s.levelByListening({}, error, chorus), error);
    for (int i = 0; i < 4000 && s.listenStatus().running; ++i) s.idle();
    const auto status = s.listenStatus();
    REQUIRE(status.finished);
    CHECK(status.error.empty());
    REQUIRE(status.tracks.size() == 2);  // the pad rests in the chorus
    CHECK(status.tracks[0].id == keys);
    CHECK(status.tracks[1].id == lead);
    CHECK(status.tracks[1].gain == doctest::Approx(0.8f));
    CHECK(status.tracks[0].gain < 0.6f);
    for (const auto& t : s.state().tracks)
        if (t.id == pad) CHECK(t.gain == doctest::Approx(padGain));
    CHECK(s.history().undo.back() == "Levels by listening");

    // The verse hears the keys and the pad, and the lead, which waits for the chorus, stays where it was put.
    REQUIRE_MESSAGE(s.levelByListening({}, error, verse), error);
    for (int i = 0; i < 4000 && s.listenStatus().running; ++i) s.idle();
    const auto second = s.listenStatus();
    REQUIRE(second.tracks.size() == 2);
    CHECK(second.tracks[0].id == keys);
    CHECK(second.tracks[1].id == pad);
    for (const auto& t : s.state().tracks)
        if (t.id == lead) CHECK(t.gain == doctest::Approx(0.8f));
}

TEST_CASE("levels by listening bring every fader down together when the parts would clip") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    for (const auto& t : std::vector<TrackInfo>(s.state().tracks)) s.removeTrack(t.id);
    // Six parts, each a full chord struck hard at the same moment.
    std::vector<std::string> ids;
    for (int i = 0; i < 6; ++i) {
        ids.push_back(s.addTrack(TrackKind::Midi, "Part " + std::to_string(i + 1)));
        std::vector<ClipNote> notes;
        for (int n = 0; n < 6; ++n) notes.push_back(ClipNote{0.0, 4.0, 48 + i + n * 4, 1.0f});
        s.addMidiClip(ids.back(), 0.0, 4.0, notes);
    }
    std::string error;
    REQUIRE_MESSAGE(s.levelByListening({}, error), error);
    for (int i = 0; i < 4000 && s.listenStatus().running; ++i) s.idle();
    const auto status = s.listenStatus();
    REQUIRE(status.finished);
    REQUIRE(status.tracks.size() == 6);
    MESSAGE("trim " << status.trim << " peak " << status.peak);
    CHECK(status.trim < -0.5);
    CHECK(status.peak == doctest::Approx(-1.0).epsilon(0.15));
    // The loudest fader is under 0.8 by the trim, and no fader is above it.
    float top = 0.0f;
    for (const auto& t : status.tracks) top = std::max(top, t.gain);
    CHECK(top == doctest::Approx(0.8 * std::pow(10.0, status.trim / 20.0)).epsilon(0.02));
    // Listening again finds the same room and moves nothing.
    const size_t steps = s.history().undo.size();
    REQUIRE(s.levelByListening({}, error));
    for (int i = 0; i < 4000 && s.listenStatus().running; ++i) s.idle();
    CHECK(s.history().undo.size() == steps);
    CHECK(s.listenStatus().trim == doctest::Approx(status.trim));
}

TEST_CASE("the key is read from the chords, and the opening chord settles major against its relative minor") {
    using namespace signalbox;
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    const std::string clock = s.state().clocks.front().id;
    std::string error;
    CHECK_FALSE(s.keyFromChords("nothing", error));
    CHECK_FALSE(s.keyFromChords(clock, error));  // no chords yet
    double end = 0.0;
    const auto key = [&] {
        const auto c = s.state().clocks.front();
        return std::to_string(c.keyRoot) + " " + c.keyScale;
    };
    // The same four chords: opening on C they are C major, opening on Am they are A minor.
    REQUIRE_MESSAGE(s.writeChords(clock, "C | Am | F | G", 0.0, end, error), error);
    const size_t steps = s.history().undo.size();
    REQUIRE_MESSAGE(s.keyFromChords(clock, error), error);
    CHECK(key() == "0 major");
    CHECK(s.history().undo.size() == steps + 1);
    REQUIRE(s.writeChords(clock, "Am | F | C | G", 0.0, end, error));
    REQUIRE(s.keyFromChords(clock, error));
    CHECK(key() == "9 minor");
    // Sharps and a seventh: E, A and B7 are E major; Em, C, G, D opening on G are G major.
    REQUIRE(s.writeChords(clock, "E | A | B7 | E", 0.0, end, error));
    REQUIRE(s.keyFromChords(clock, error));
    CHECK(key() == "4 major");
    REQUIRE(s.writeChords(clock, "G | D | Em | C", 0.0, end, error));
    REQUIRE(s.keyFromChords(clock, error));
    CHECK(key() == "7 major");
    // A minor song with its major dominant.
    REQUIRE(s.writeChords(clock, "Dm | Gm | A7 | Dm", 0.0, end, error));
    REQUIRE(s.keyFromChords(clock, error));
    CHECK(key() == "2 minor");
}
