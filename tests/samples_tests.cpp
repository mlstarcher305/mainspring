// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The sample library: what analysis reads from names and sound, the index of
// the user's folders, projects whose audio moved, and the audition player.

#include <doctest/doctest.h>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <random>
#include <thread>
#include <chrono>

#include "signalbox/SampleLibrary.h"
#include "signalbox/Session.h"

using namespace signalbox;
namespace fs = std::filesystem;

namespace {

constexpr double kRate = 44100.0;
constexpr double kPi = 3.14159265358979323846;

fs::path tempDir(const char* name) {
    auto d = fs::temp_directory_path() / ("signalbox-samples-" + std::string(name) + "-" + std::to_string(std::random_device{}()));
    fs::remove_all(d);
    fs::create_directories(d);
    return d;
}

// Noise bursts that decay quickly, one per beat (a simple drum loop).
AudioData drumLoop(double bpm, int beats, double rate = kRate) {
    AudioData a;
    a.sampleRate = rate;
    const auto perBeat = static_cast<size_t>(std::lround(rate * 60.0 / bpm));
    a.channels.assign(2, std::vector<float>(perBeat * static_cast<size_t>(beats), 0.0f));
    std::mt19937 rng(7);
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);
    for (int b = 0; b < beats; ++b) {
        const float accent = b % 4 == 0 ? 0.9f : 0.5f;
        for (size_t i = 0; i < perBeat; ++i) {
            const float env = accent * std::exp(-static_cast<float>(i) / static_cast<float>(rate * 0.03));
            const float v = u(rng) * env;
            a.channels[0][static_cast<size_t>(b) * perBeat + i] = v;
            a.channels[1][static_cast<size_t>(b) * perBeat + i] = v;
        }
    }
    return a;
}

AudioData tones(const std::vector<double>& hz, double seconds, double decay = 0.0) {
    AudioData a;
    a.sampleRate = kRate;
    const auto n = static_cast<size_t>(seconds * kRate);
    a.channels.assign(1, std::vector<float>(n, 0.0f));
    for (size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / kRate;
        double v = 0.0;
        for (double f : hz) v += std::sin(2.0 * kPi * f * t) + 0.3 * std::sin(4.0 * kPi * f * t);
        const double env = decay > 0.0 ? std::exp(-t / decay) : 1.0;
        a.channels[0][i] = static_cast<float>(0.25 * v / static_cast<double>(hz.size()) * env);
    }
    return a;
}

double note(int midi) { return 440.0 * std::pow(2.0, (midi - 69) / 12.0); }

void writeFile(const fs::path& p, const AudioData& a) {
    fs::create_directories(p.parent_path());
    REQUIRE(writeWav(p.string(), a, 16));
}

}  // namespace

TEST_SUITE("samples") {
    TEST_CASE("names: tempo, key, loop or one-shot and category") {
        auto h = readNameHints("Funk_Drums_124bpm_Loop");
        CHECK(h.bpm == 124);
        CHECK(h.type == "loop");
        CHECK(h.category == "drums");

        h = readNameHints("Bass Loop Cmin 98 BPM");
        CHECK(h.bpm == 98);
        CHECK(h.key == "Cm");
        CHECK(h.category == "bass");

        h = readNameHints("Kick 808 Long");
        CHECK(h.bpm == 0);
        CHECK(h.category == "kick");
        CHECK(h.key.empty());

        h = readNameHints("pad_F#_minor_120");
        CHECK(h.key == "F#m");

        h = readNameHints("Chord Stab Ebmaj", "");
        CHECK(h.key == "D#");
        CHECK(h.category == "synth");

        h = readNameHints("Guitar Loop 92 A", "");
        CHECK(h.bpm == 92);
        CHECK(h.key == "A");

        // A bare letter at the start is a word, not a key.
        CHECK(readNameHints("A Kick").key.empty());
        CHECK(readNameHints("snap").category == "clap");

        // The folder tells what the file doesn't.
        h = readNameHints("01", "Drums/Snares");
        CHECK(h.category == "snare");
        h = readNameHints("thing 3", "Loops/Pads");
        CHECK(h.category == "pad");
        CHECK(h.type == "loop");
    }

    TEST_CASE("keys are spelled one way") {
        CHECK(normaliseKey("C") == "C");
        CHECK(normaliseKey("c minor") == "Cm");
        CHECK(normaliseKey("Bb") == "A#");
        CHECK(normaliseKey("bbm") == "A#m");
        CHECK(normaliseKey("Dbmaj") == "C#");
        CHECK(normaliseKey("F sharp min") == "F#m");
        CHECK(normaliseKey("H").empty());
        CHECK(normaliseKey("Cdim").empty());
    }

    TEST_CASE("a drum loop is a loop at its tempo") {
        const auto loop = drumLoop(120, 16);  // 4 bars, 8 seconds
        CHECK(detectLoopBpm(loop) == doctest::Approx(120).epsilon(0.001));
        const auto a = analyseSample(loop, "groove");
        CHECK(a.type == "loop");
        CHECK(a.bpm == doctest::Approx(120).epsilon(0.001));
        CHECK(a.bpmFrom == "audio");
        CHECK(a.onsets >= 12);
        CHECK(a.key.empty());  // drums have no key
        CHECK(a.overview.size() == static_cast<size_t>(SampleAnalysis::kOverviewPoints));

        const auto slow = drumLoop(87, 8);
        CHECK(analyseSample(slow, "beat").bpm == doctest::Approx(87).epsilon(0.002));
        const auto fast = drumLoop(172, 32);
        CHECK(analyseSample(fast, "dnb").bpm == doctest::Approx(172).epsilon(0.002));
    }

    TEST_CASE("a single decaying hit is a one-shot") {
        const auto hit = tones({note(36)}, 1.6, 0.15);
        const auto a = analyseSample(hit, "boom");
        CHECK(a.type == "one-shot");
        CHECK(a.bpm == 0);
        CHECK(analyseSample(drumLoop(120, 1), "Kick").type == "one-shot");
    }

    TEST_CASE("key from the sound of a chord") {
        // C major and A minor triads, with the tonic doubled an octave down.
        const auto cmaj = tones({note(48), note(60), note(64), note(67), note(72)}, 3.0);
        CHECK(detectKey(cmaj) == "C");
        const auto amin = tones({note(45), note(57), note(60), note(64), note(69)}, 3.0);
        CHECK(detectKey(amin) == "Am");
        const auto a = analyseSample(amin, "pad texture");
        CHECK(a.key == "Am");
        CHECK(a.keyFrom == "audio");
        // The name wins when it says.
        CHECK(analyseSample(amin, "pad Dmin").key == "Dm");
    }

    TEST_CASE("library: scan, search, tag, survive a restart") {
        const auto dir = tempDir("lib");
        const auto data = dir / "data";
        const auto root = dir / "Samples";
        writeFile(root / "Drums" / "Kicks" / "Kick Hard.wav", tones({note(36)}, 0.5, 0.1));
        writeFile(root / "Drums" / "Loops" / "Groove 120.wav", drumLoop(120, 8));
        writeFile(root / "Keys" / "Rhodes Chord Am.wav", tones({note(57), note(60), note(64)}, 2.0));
        writeFile(root / "Drums" / ".hidden" / "x.wav", tones({440}, 0.2));
        std::ofstream(root / "readme.txt") << "not audio";

        {
            SampleLibrary lib(data.string());
            std::string error;
            REQUIRE(lib.addRoot(root.string(), error));
            lib.waitForScan();
            CHECK(lib.status().samples == 3);
            CHECK_FALSE(lib.addRoot((root / "Drums").string(), error));  // already inside

            SampleQuery q;
            CHECK(lib.search(q).total == 3);
            q.type = "loop";
            auto r = lib.search(q);
            REQUIRE(r.total == 1);
            CHECK(r.samples[0].name == "Groove 120");
            CHECK(r.samples[0].bpm() == 120);
            CHECK(r.samples[0].folder == "Drums/Loops");

            q = {};
            q.text = "kick";
            REQUIRE(lib.search(q).total == 1);
            CHECK(lib.search(q).samples[0].category() == "kick");
            q.text = "drums -kick";
            CHECK(lib.search(q).total == 1);

            q = {};
            q.key = "C";
            q.keyRelative = true;  // A minor is C major's relative
            CHECK(lib.search(q).total == 1);
            q.keyRelative = false;
            CHECK(lib.search(q).total == 0);

            q = {};
            q.bpmMin = 100;
            q.bpmMax = 130;
            CHECK(lib.search(q).total == 1);

            const auto kick = (root / "Drums" / "Kicks" / "Kick Hard.wav").string();
            SampleLibrary::Change c;
            c.favorite = true;
            c.tags = std::vector<std::string>{"punchy", " punchy ", "techno"};
            c.collections = std::vector<std::string>{"Song 1"};
            c.bpm = std::optional<double>(128.0);
            auto s = lib.update(kick, c, error);
            REQUIRE(s);
            CHECK(s->tags == std::vector<std::string>{"punchy", "techno"});
            CHECK(s->bpm() == 128);
            lib.markUsed(kick);

            // The same file named through a symlink (macOS's /var is /private/var)
            // is the same sample, not a new one.
            std::error_code linkError;
            fs::create_directory_symlink(root, dir / "link", linkError);
            if (!linkError) {
                const auto viaLink = (dir / "link" / "Drums" / "Kicks" / "Kick Hard.wav").string();
                REQUIRE(lib.get(viaLink));
                CHECK(lib.get(viaLink)->favorite);
                c = {};
                c.favorite = true;
                REQUIRE(lib.update(viaLink, c, error));
            }

            const auto f = lib.facets();
            CHECK(f.total == 3);
            CHECK(f.loops == 1);
            CHECK(f.favorites == 1);
            REQUIRE(f.collections.size() == 1);
            CHECK(f.collections[0].name == "Song 1");

            CHECK(lib.findByName("kick hard.WAV").size() == 1);
        }
        {
            // A new library object reads it all back, without analysing again.
            SampleLibrary lib(data.string());
            CHECK(lib.roots().size() == 1);
            SampleQuery q;
            q.favorites = true;
            auto r = lib.search(q);
            REQUIRE(r.total == 1);
            CHECK(r.samples[0].tags.size() == 2);
            CHECK(r.samples[0].uses == 1);
            q = {};
            q.collection = "Song 1";
            CHECK(lib.search(q).total == 1);
            q = {};
            q.sort = "recent";
            CHECK(lib.search(q).samples[0].name == "Kick Hard");

            // Rescans notice new and deleted files.
            fs::remove(root / "Keys" / "Rhodes Chord Am.wav");
            writeFile(root / "FX" / "Riser.wav", tones({220, 330}, 1.5));
            lib.scan();
            lib.waitForScan();
            CHECK(lib.status().samples == 3);
            CHECK(lib.status().analysed == 1);  // only the new one
            q = {};
            q.category = "fx";
            CHECK(lib.search(q).total == 1);

            CHECK(lib.removeRoot(root.string()));
            CHECK(lib.status().samples == 0);
        }
        fs::remove_all(dir);
    }

    TEST_CASE("a Splice folder: found, packs become collections") {
        const auto dir = tempDir("splice");
        const auto home = dir / "home";
        const auto sounds = home / "Splice" / "sounds";
        writeFile(sounds / "packs" / "Lo-Fi Keys" / "loops" / "LK_90_keys_Am.wav", tones({note(57), note(60), note(64)}, 2.0));
        writeFile(sounds / "packs" / "Lo-Fi Keys" / "one_shots" / "LK_kick.wav", tones({note(36)}, 0.4, 0.1));
        writeFile(sounds / "packs" / "Dusty Drums" / "DD_snare.wav", tones({note(50)}, 0.3, 0.05));

        const auto sources = knownSampleSources(home.string());
        REQUIRE(sources.size() == 2);
        CHECK(sources[0].id == "splice");
        CHECK(sources[0].exists);
        CHECK(sources[0].path == sounds.string());
        CHECK_FALSE(sources[1].exists);  // no Ableton library here

        CHECK(samplePackOf("Splice/sounds/packs/Lo-Fi Keys/loops") == "Lo-Fi Keys");
        CHECK(samplePackOf("Samples/Drums/Kicks").empty());
        CHECK(samplePackOf("Stuff/packs").empty());

        SampleLibrary lib("");
        std::string error;
        REQUIRE(lib.addRoot(sources[0].path, error));
        lib.waitForScan();
        const auto loop = lib.get(fs::weakly_canonical(sounds / "packs" / "Lo-Fi Keys" / "loops" / "LK_90_keys_Am.wav").string());
        REQUIRE(loop);
        CHECK(loop->pack == "Lo-Fi Keys");
        CHECK(loop->collections == std::vector<std::string>{"Lo-Fi Keys"});
        CHECK(loop->bpm() == 90);
        CHECK(loop->key() == "Am");

        SampleQuery q;
        q.collection = "Lo-Fi Keys";
        CHECK(lib.search(q).total == 2);
        q = {};
        q.text = "dusty";
        CHECK(lib.search(q).total == 1);
        const auto f = lib.facets();
        REQUIRE(f.collections.size() == 2);
        CHECK(f.collections[0].name == "Dusty Drums");
        CHECK(f.collections[1].count == 2);

        // The user's own collections sit beside the pack, and the pack is not saved as theirs.
        SampleLibrary::Change c;
        c.collections = std::vector<std::string>{"Lo-Fi Keys", "Song 1"};
        auto s = lib.update(loop->path, c, error);
        REQUIRE(s);
        CHECK(s->collections == std::vector<std::string>{"Lo-Fi Keys", "Song 1"});
        c.collections = std::vector<std::string>{};
        s = lib.update(loop->path, c, error);
        REQUIRE(s);
        CHECK(s->collections == std::vector<std::string>{"Lo-Fi Keys"});
        fs::remove_all(dir);
    }

    TEST_CASE("a watched folder takes in new downloads by itself") {
        const auto dir = tempDir("watch");
        const auto root = dir / "Samples";
        writeFile(root / "A" / "one.wav", tones({440}, 0.3));
        SampleLibrary lib("");
        std::string error;
        REQUIRE(lib.addRoot(root.string(), error));
        lib.waitForScan();
        CHECK(lib.status().samples == 1);
        lib.setWatch(0.05);
        std::this_thread::sleep_for(std::chrono::milliseconds(200));  // the watch has looked once
        writeFile(root / "B" / "two.wav", tones({330}, 0.3));
        bool seen = false;
        for (int i = 0; i < 100 && !seen; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            seen = lib.status().samples == 2;
        }
        CHECK(seen);
        fs::remove(root / "A" / "one.wav");
        seen = false;
        for (int i = 0; i < 100 && !seen; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            seen = lib.status().samples == 1;
        }
        CHECK(seen);
        lib.setWatch(0.0);
        fs::remove_all(dir);
    }

    TEST_CASE("away samples: listed, searched, fetched, and kept over a restart") {
        const auto dir = tempDir("away");
        const auto data = dir / "data";
        const auto root = dir / "Samples";
        writeFile(root / "here.wav", tones({440}, 0.3));
        const auto rootPath = fs::weakly_canonical(root).string();
        const auto awayPath = (fs::path(rootPath) / "packs" / "Far Pack" / "Far Loop 100.wav").string();
        {
            SampleLibrary lib(data.string());
            std::string error;
            REQUIRE(lib.addRoot(root.string(), error));
            lib.waitForScan();

            SampleInfo far;
            far.path = awayPath;
            far.bytes = 1234;
            far.analysis.seconds = 4.8;
            far.analysis.bpm = 100;
            far.analysis.type = "loop";
            SampleInfo relative;
            relative.path = "not/absolute.wav";
            SampleInfo present;
            present.path = (fs::path(rootPath) / "here.wav").string();
            CHECK(lib.addRemote("org.example.store", {far, relative, present}) == 1);
            const auto before = lib.generation();
            CHECK(lib.addRemote("org.example.store", {far}) == 1);
            CHECK(lib.generation() == before);  // the same listing again changes nothing

            auto s = lib.get(awayPath);
            REQUIRE(s);
            CHECK(s->remote);
            CHECK(s->provider == "org.example.store");
            CHECK(s->root == rootPath);
            CHECK(s->folder == "packs/Far Pack");
            CHECK(s->pack == "Far Pack");
            CHECK(s->bpm() == 100);
            CHECK_FALSE(lib.get(present.path)->remote);

            SampleQuery q;
            CHECK(lib.search(q).total == 2);
            q.where = "away";
            CHECK(lib.search(q).total == 1);
            q.where = "here";
            CHECK(lib.search(q).total == 1);
            CHECK(lib.facets().away == 1);

            // It can be starred before it is here, and a scan does not forget it.
            SampleLibrary::Change c;
            c.favorite = true;
            REQUIRE(lib.update(awayPath, c, error));
            lib.scan();
            lib.waitForScan();
            REQUIRE(lib.get(awayPath));
            CHECK(lib.get(awayPath)->favorite);

            std::string provider;
            CHECK_FALSE(lib.requestFetch(present.path, provider));
            REQUIRE(lib.requestFetch(awayPath, provider));
            CHECK(provider == "org.example.store");
            CHECK(lib.get(awayPath)->fetching);

            // A fetch that failed says why, and the sample stays away.
            s = lib.arrived(awayPath, "the store is unreachable", error);
            REQUIRE(s);
            CHECK(s->remote);
            CHECK_FALSE(s->fetching);
            CHECK(s->error == "the store is unreachable");
            CHECK_FALSE(lib.arrived((root / "nothing.wav").string(), "", error));
        }
        {
            SampleLibrary lib(data.string());
            auto s = lib.get(awayPath);
            REQUIRE(s);
            CHECK(s->remote);
            CHECK(s->favorite);

            // The file arrives: an ordinary sample, analysed, still starred.
            std::string error;
            writeFile(awayPath, drumLoop(100, 8));
            s = lib.arrived(awayPath, "", error);
            REQUIRE(s);
            CHECK_FALSE(s->remote);
            CHECK(s->favorite);
            CHECK(s->analysis.seconds == doctest::Approx(4.8).epsilon(0.01));
            CHECK(lib.facets().away == 0);

            // Forgetting a store's samples leaves the ones that arrived.
            SampleInfo other;
            other.path = (fs::path(rootPath) / "other.wav").string();
            CHECK(lib.addRemote("org.example.store", {other}) == 1);
            CHECK(lib.removeRemote("someone.else") == 0);
            CHECK(lib.removeRemote("org.example.store") == 1);
            CHECK(lib.status().samples == 2);
        }
        fs::remove_all(dir);
    }

    TEST_CASE("a project whose audio moved opens, and relinks") {
        const auto dir = tempDir("relink");
        const auto audioFile = dir / "elsewhere" / "vox.wav";
        writeFile(audioFile, tones({440}, 1.0));
        const std::string project = R"({
          "format": "signalbox-project", "version": 1,
          "clocks": [{"id": "A", "bpm": 120, "meter": [4, 4]}],
          "tracks": [{"id": "v", "name": "Vox", "kind": "audio", "clock": "A",
            "clips": [{"id": "c1", "type": "audio", "start": 0, "file": ")" +
                                    (dir / "gone" / "vox.wav").string() + R"(", "offset": 100, "frames": 22000}]}]})";
        Session s;
        s.prepare(kRate, 256, 0, 2);
        std::string error;
        REQUIRE_MESSAGE(s.loadJson(project, {}, error), error);
        auto missing = s.missingAudio();
        REQUIRE(missing.size() == 1);
        CHECK(fs::path(missing[0].file).filename() == "vox.wav");
        CHECK(missing[0].frames == 22100);
        CHECK(missing[0].clips.size() == 1);

        // Saving keeps the path it looks for.
        REQUIRE(s.save((dir / "project").string(), error));
        {
            std::ifstream f(dir / "project" / "project.json");
            std::string text((std::istreambuf_iterator<char>(f)), {});
            CHECK(text.find((dir / "gone" / "vox.wav").string()) != std::string::npos);
        }

        CHECK(s.relinkAudio(missing[0].file, (dir / "nope.wav").string(), error) == -1);
        CHECK(s.relinkAudio(missing[0].file, audioFile.string(), error) == 1);
        CHECK(s.missingAudio().empty());
        const auto t = s.state().tracks.front();
        CHECK(s.toJson().find(audioFile.string()) != std::string::npos);
        const auto saved = s.toJson();
        CHECK((saved.find("\"offset\":100") != std::string::npos || saved.find("\"offset\": 100") != std::string::npos));
        (void)t;

        REQUIRE(s.undo());
        CHECK(s.missingAudio().size() == 1);
        REQUIRE(s.redo());
        CHECK(s.missingAudio().empty());
        fs::remove_all(dir);
    }

    TEST_CASE("preview plays on the first outputs, with or without the transport") {
        Session s;
        constexpr int kBlock = 256;
        s.prepare(48000.0, kBlock, 0, 2);
        std::vector<float> l(kBlock), r(kBlock);
        float* out[2] = {l.data(), r.data()};
        auto block = [&] {
            s.process(nullptr, 0, out, 2, kBlock);
            float m = 0.0f;
            for (int i = 0; i < kBlock; ++i) m = std::max({m, std::abs(l[static_cast<size_t>(i)]), std::abs(r[static_cast<size_t>(i)])});
            return m;
        };
        CHECK(block() == 0.0f);

        auto audio = std::make_shared<AudioData>(tones({440}, 0.2));
        Preview::Options o;
        o.gain = 1.0f;
        s.preview().play(audio, "tone", o);
        CHECK(block() > 0.05f);
        auto st = s.preview().state();
        CHECK(st.playing);
        CHECK(st.name == "tone");
        CHECK(st.seconds > 0.0);

        // It ends by itself, and stop fades out.
        for (int i = 0; i < 60; ++i) block();
        s.idle();
        CHECK_FALSE(s.preview().state().playing);
        CHECK(block() == 0.0f);

        o.loop = true;
        o.speed = 1.5;  // tempo-synced: stretched, same pitch
        s.preview().play(audio, "tone", o);
        for (int i = 0; i < 60; ++i) block();
        CHECK(s.preview().state().playing);
        CHECK(block() > 0.01f);
        s.preview().stop();
        block();
        block();
        CHECK(block() == 0.0f);
        s.idle();
        CHECK_FALSE(s.preview().state().playing);
    }
}
