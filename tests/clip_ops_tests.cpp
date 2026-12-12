// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Split, join and bounce in place: each must leave the song sounding as it
// did, and each is one undo step.

#include <doctest/doctest.h>

#include <cmath>
#include <filesystem>
#include <random>

#include "signalbox/Session.h"

using namespace signalbox;
namespace fs = std::filesystem;

namespace {

constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

// Two clocks (120 and 90 bpm), a synth with an insert that halves the level,
// and an audio track.
const char* kProject = R"({
  "format": "signalbox-project", "version": 1,
  "clocks": [{"id": "A", "bpm": 120, "meter": [4, 4]}, {"id": "B", "bpm": 90, "meter": [4, 4]}],
  "tracks": [
    {"id": "keys", "name": "Keys", "kind": "midi", "clock": "A", "gain": 0.5, "pan": -0.3,
     "slots": [{"slot": 0, "kind": "builtin", "name": "synth"}, {"slot": 1, "kind": "half"}],
     "clips": [{"id": "k1", "type": "midi", "start": 0, "length": 4,
                "notes": [{"at": 0, "pitch": 60, "length": 1, "velocity": 0.8},
                          {"at": 2, "pitch": 67, "length": 1.5, "velocity": 0.6}]},
               {"id": "k2", "type": "midi", "start": 6, "length": 3, "offset": 1, "loop": 2,
                "notes": [{"at": 0, "pitch": 64, "length": 0.5, "velocity": 0.7},
                          {"at": 1, "pitch": 69, "length": 1.5, "velocity": 0.5}]}]},
    {"id": "other", "name": "Other", "kind": "midi", "clock": "B",
     "slots": [{"slot": 0, "kind": "builtin", "name": "synth"}],
     "clips": [{"id": "o1", "type": "midi", "start": 0, "length": 8,
                "notes": [{"at": 1, "pitch": 55, "length": 4, "velocity": 0.5}]}]},
    {"id": "rec", "name": "Rec", "kind": "audio", "clock": "A"}
  ]})";

struct Half final : Processor {
    void prepare(double, int) override {}
    void process(float* const* audio, int ch, int n, std::span<const MidiEvent>, const TimeInfo&) override {
        for (int c = 0; c < ch; ++c)
            for (int i = 0; i < n; ++i) audio[c][i] *= 0.5f;
    }
    const char* name() const override { return "half"; }
};

using Buffers = std::vector<std::vector<float>>;

Buffers render(Session& s, double seconds) {
    s.stop();
    s.stop();  // the second stop goes back to 0
    s.idle();
    s.play();
    Buffers out(2);
    std::vector<float> a(kBlock), b(kBlock);
    float* o[2] = {a.data(), b.data()};
    const auto frames = static_cast<int64_t>(seconds * kRate);
    for (int64_t done = 0; done < frames; done += kBlock) {
        s.process(nullptr, 0, o, 2, kBlock);
        out[0].insert(out[0].end(), a.begin(), a.end());
        out[1].insert(out[1].end(), b.begin(), b.end());
        s.idle();
    }
    s.stop();
    s.idle();
    return out;
}

float maxDiff(const Buffers& x, const Buffers& y, size_t from = 0) {
    float d = 0.0f;
    for (size_t c = 0; c < 2; ++c)
        for (size_t i = from; i < std::min(x[c].size(), y[c].size()); ++i) d = std::max(d, std::abs(x[c][i] - y[c][i]));
    return d;
}

float peak(const Buffers& x) {
    float p = 0.0f;
    for (const auto& ch : x)
        for (float v : ch) p = std::max(p, std::abs(v));
    return p;
}

const TrackInfo* find(const SessionState& st, const std::string& id) {
    for (const auto& t : st.tracks)
        if (t.id == id) return &t;
    return nullptr;
}

const Clip* clipOf(const TrackInfo& t, const std::string& id) {
    for (const auto& c : t.clips)
        if (c.id == id) return &c;
    return nullptr;
}

void waitRendered(Session& s) {
    for (int i = 0; i < 4000; ++i) {
        s.idle();
        bool busy = false;
        for (const auto& t : s.state().tracks) busy = busy || t.freezing >= 0.0;
        if (!busy) return;
    }
    FAIL("render did not finish");
}

void prepared(Session& s) {
    s.registerSlotLoader("half", [](const SlotSpec&, double, int) {
        SlotLoadResult r;
        r.processor = std::make_unique<Half>();
        return r;
    }, true);
    s.prepare(kRate, kBlock, 0, 2);
    std::string error;
    REQUIRE_MESSAGE(s.loadJson(kProject, {}, error), error);
    for (int i = 0; i < 50; ++i) s.idle();
}

// A mono WAV of a few tones, so any shift or gain mistake shows.
std::string tonesFile(double seconds) {
    AudioData src;
    src.sampleRate = kRate;
    const auto n = static_cast<size_t>(seconds * kRate);
    src.channels.assign(1, std::vector<float>(n));
    for (size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / kRate;
        src.channels[0][i] = static_cast<float>(0.3 * std::sin(2 * M_PI * 220 * t) + 0.2 * std::sin(2 * M_PI * 347 * t * (1 + t)));
    }
    const fs::path f = fs::temp_directory_path() / ("signalbox-clipops-" + std::to_string(std::random_device{}()) + ".wav");
    REQUIRE(writeWav(f.string(), src));
    return f.string();
}

}  // namespace

TEST_SUITE("clipops") {
    TEST_CASE("one split cuts clips on tracks with different clocks at the same moment, as one undo step") {
        Session s;
        prepared(s);
        s.setMuted("other", true);
        const auto before = render(s, 4.0);
        // 0.75 s is quarter 1.5 on A (120 bpm) and quarter 1.125 on B (90 bpm).
        const auto made = s.splitClipsAt({{"keys", "k1"}, {"other", "o1"}, {"keys", "nope"}}, {0.75});
        REQUIRE(made.size() == 2);
        const auto st = s.state();
        const TrackInfo* keys = find(st, "keys");
        const TrackInfo* other = find(st, "other");
        CHECK(clipOf(*keys, "k1")->length == doctest::Approx(1.5));
        CHECK(clipOf(*keys, made[0].clip)->start == doctest::Approx(1.5));
        CHECK(clipOf(*other, "o1")->length == doctest::Approx(1.125));
        CHECK(clipOf(*other, made[1].clip)->start == doctest::Approx(1.125));
        CHECK(maxDiff(before, render(s, 4.0)) < 1e-4f);
        REQUIRE(s.undo());
        CHECK(find(s.state(), "keys")->clips.size() == 2);
        CHECK(find(s.state(), "other")->clips.size() == 1);
    }

    TEST_CASE("several cut points make several pieces; clipsBetween finds what a range touches") {
        Session s;
        prepared(s);
        // A: 0.5 s = q1, 1.0 s = q2. k2 (q6..q9) is outside [0.5, 1.0).
        const auto in = s.clipsBetween({"keys"}, 0.5, 1.0);
        REQUIRE(in.size() == 1);
        CHECK(in[0].clip == "k1");
        const auto made = s.splitClipsAt(in, {1.0, 0.5, 9.0});
        CHECK(made.size() == 2);
        const auto st = s.state();
        CHECK(find(st, "keys")->clips.size() == 4);
        CHECK(clipOf(*find(st, "keys"), "k1")->length == doctest::Approx(1.0));
    }

    TEST_CASE("joining MIDI clips keeps every note as heard, gaps included") {
        Session s;
        prepared(s);
        s.setMuted("other", true);
        // Cut k1 so one note is cut short by the clip end, then join it all.
        REQUIRE_FALSE(s.splitClip("keys", "k1", 0.5).empty());
        const auto before = render(s, 5.0);
        REQUIRE(peak(before) > 0.02f);
        std::vector<std::string> ids;
        const auto split = s.state();
        for (const auto& c : find(split, "keys")->clips) ids.push_back(c.id);
        REQUIRE(ids.size() == 3);
        std::string error;
        const std::string joined = s.joinClips("keys", ids, error);
        REQUIRE_MESSAGE(!joined.empty(), error);
        const auto st = s.state();
        const TrackInfo* keys = find(st, "keys");
        REQUIRE(keys->clips.size() == 1);
        const Clip& j = keys->clips[0];
        CHECK(j.start == doctest::Approx(0.0));
        CHECK(j.length == doctest::Approx(9.0));
        CHECK(j.loopLength == 0.0);
        CHECK(j.offset == 0.0);
        CHECK(maxDiff(before, render(s, 5.0)) < 1e-4f);
        REQUIRE(s.undo());
        CHECK(find(s.state(), "keys")->clips.size() == 3);
    }

    TEST_CASE("joining audio clips renders their gain and fades into one file with silence in the gaps") {
        Session s;
        prepared(s);
        s.setMuted("keys", true);
        s.setMuted("other", true);
        const std::string file = tonesFile(2.0);
        std::string error;
        const std::string a = s.addAudioClip("rec", file, 1.0, error);  // 0.5 s .. 2.5 s
        const std::string b = s.addAudioClip("rec", file, 6.0, error);  // 3.0 s .. 5.0 s, then trimmed
        REQUIRE(!a.empty());
        REQUIRE(!b.empty());
        REQUIRE(s.trimClip("rec", b, 6.5, 9.0));  // 3.25 s .. 4.5 s, 0.25 s into the file
        REQUIRE(s.setClipGain("rec", a, 0.5f));
        REQUIRE(s.setClipFades("rec", a, 0.1, 0.3));
        REQUIRE(s.setClipFades("rec", b, 0.05, 0.0));
        const auto before = render(s, 5.5);
        REQUIRE(peak(before) > 0.1f);

        CHECK(s.joinClips("rec", {a}, error).empty());  // one clip is not a join
        const std::string j = s.joinClips("rec", {b, a}, error);
        REQUIRE_MESSAGE(!j.empty(), error);
        const auto st = s.state();
        const TrackInfo* rec = find(st, "rec");
        REQUIRE(rec->clips.size() == 1);
        const Clip& c = rec->clips[0];
        CHECK(c.start == doctest::Approx(1.0));
        CHECK(c.sourceFrames == static_cast<int64_t>(4.0 * kRate));
        CHECK(c.gain == 1.0f);
        CHECK(c.fadeIn == 0.0);
        CHECK(fs::exists(c.file));
        CHECK(maxDiff(before, render(s, 5.5)) < 1e-4f);
        REQUIRE(s.undo());
        CHECK(find(s.state(), "rec")->clips.size() == 2);
        CHECK(maxDiff(before, render(s, 5.5)) < 1e-6f);
        fs::remove(file);
    }

    TEST_CASE("joining refuses mixed types, muted takes and clips from elsewhere") {
        Session s;
        prepared(s);
        std::string error;
        const std::string file = tonesFile(0.5);
        const std::string a = s.addAudioClip("keys", file, 12.0, error);
        REQUIRE(!a.empty());
        CHECK(s.joinClips("keys", {"k1", a}, error).empty());
        CHECK(error.find("MIDI and audio") != std::string::npos);
        CHECK(s.joinClips("keys", {"k1", "o1"}, error).empty());
        REQUIRE(s.setClipMuted("keys", "k2", true));
        CHECK(s.joinClips("keys", {"k1", "k2"}, error).empty());
        CHECK(error.find("muted") != std::string::npos);
        fs::remove(file);
    }

    TEST_CASE("bouncing a time range to a new track sounds the same and mutes only the source inside it") {
        Session s;
        prepared(s);
        s.setMuted("other", true);
        const auto live = render(s, 5.0);
        std::string error;
        Session::BounceRange r;
        r.from = 0.75;  // q1.5 .. q8 on A: cuts k1 and k2
        r.to = 4.0;
        REQUIRE_MESSAGE(s.bounceRange("keys", r, error), error);
        CHECK(find(s.state(), "keys")->freezing >= 0.0);
        CHECK_FALSE(s.bounceRange("keys", r, error));  // already rendering
        waitRendered(s);
        const auto st = s.state();
        REQUIRE(st.tracks.size() == 4);
        const TrackInfo& keys = st.tracks[0];
        CHECK_FALSE(keys.muted);  // only the clips inside the range are
        int heard = 0, muted = 0;
        for (const auto& c : keys.clips) {
            if (c.muted) {
                ++muted;
                CHECK(c.start >= 1.5 - 1e-6);
            } else {
                ++heard;
            }
        }
        CHECK(muted == 2);  // k1 from q1.5, k2 up to q8
        CHECK(heard == 2);  // k1 before q1.5, k2 after q8
        const TrackInfo& b = st.tracks[1];
        CHECK(b.kind == "audio");
        CHECK(b.name == "Keys bounce");
        CHECK(b.gain == doctest::Approx(0.5f));
        REQUIRE(b.clips.size() == 1);
        CHECK(b.clips[0].start == doctest::Approx(1.5));
        CHECK(b.clips[0].sourceFrames == static_cast<int64_t>(3.25 * kRate));
        CHECK(maxDiff(live, render(s, 5.0)) < 1e-3f);
        REQUIRE(s.undo());
        CHECK(s.state().tracks.size() == 3);
        CHECK(find(s.state(), "keys")->clips.size() == 2);
    }

    TEST_CASE("bouncing clips on the same track skips the inserts, which then play the render") {
        Session s;
        prepared(s);
        s.setMuted("other", true);
        const auto live = render(s, 5.0);
        std::string error;
        Session::BounceRange r;
        r.clips = {"k1"};
        r.sameTrack = true;
        r.source = Session::BounceRange::Source::Keep;
        CHECK_FALSE(s.bounceRange("keys", r, error));  // would play twice
        r.source = Session::BounceRange::Source::Mute;
        r.tail = 0.5;
        REQUIRE_MESSAGE(s.bounceRange("keys", r, error), error);
        waitRendered(s);
        const auto st = s.state();
        REQUIRE(st.tracks.size() == 3);
        const TrackInfo* keys = find(st, "keys");
        REQUIRE(keys->clips.size() == 3);
        const Clip* k1 = clipOf(*keys, "k1");
        CHECK(k1->muted);
        CHECK(k1->lane == 1);
        CHECK_FALSE(clipOf(*keys, "k2")->muted);
        const Clip* audio = nullptr;
        for (const auto& c : keys->clips)
            if (c.type == Clip::Type::Audio) audio = &c;
        REQUIRE(audio);
        CHECK(audio->start == 0.0);
        CHECK(audio->sourceFrames == static_cast<int64_t>(2.5 * kRate));
        // The synth's release past k1's end is in the render, so compare
        // what is heard: the same, not doubled by the insert.
        CHECK(maxDiff(live, render(s, 5.0)) < 1e-3f);
        REQUIRE(s.undo());
        CHECK(find(s.state(), "keys")->clips.size() == 2);
    }

    TEST_CASE("bouncing can delete or keep the source, and needs something to bounce") {
        Session s;
        prepared(s);
        std::string error;
        Session::BounceRange r;
        r.clips = {"k2"};
        r.source = Session::BounceRange::Source::Delete;
        REQUIRE(s.bounceRange("keys", r, error));
        waitRendered(s);
        CHECK(find(s.state(), "keys")->clips.size() == 1);
        CHECK(s.state().tracks.size() == 4);

        r.clips = {"k1"};
        r.source = Session::BounceRange::Source::Keep;
        REQUIRE(s.bounceRange("keys", r, error));
        waitRendered(s);
        CHECK(find(s.state(), "keys")->clips.size() == 1);
        CHECK_FALSE(find(s.state(), "keys")->clips[0].muted);

        r.clips = {"nope"};
        CHECK_FALSE(s.bounceRange("keys", r, error));
        const std::string empty = s.addTrack(TrackKind::Midi, "Empty");
        CHECK_FALSE(s.bounceRange(empty, {}, error));
        CHECK(error.find("nothing to bounce") != std::string::npos);
    }

    TEST_CASE("linked audio clips of one file share their gain and gain envelope") {
        Session s;
        prepared(s);
        const std::string file = tonesFile(2.0);
        const std::string other = tonesFile(1.0);
        std::string error;
        const std::string a = s.addAudioClip("rec", file, 0.0, error);
        const std::string b = s.addAudioClip("rec", file, 8.0, error);
        const std::string c = s.addAudioClip("rec", file, 16.0, error);
        const std::string d = s.addAudioClip("rec", other, 24.0, error);
        REQUIRE(!d.empty());
        auto clip = [&](const std::string& id) {
            const auto st = s.state();
            for (const auto& x : find(st, "rec")->clips)
                if (x.id == id) return x;
            return Clip{};
        };
        const std::string midi = find(s.state(), "keys")->clips.at(0).id;

        // What cannot link: another file, or a MIDI clip with an audio clip.
        CHECK_FALSE(s.linkClips({{"rec", a}, {"rec", d}}, error));
        CHECK(error.find("same file") != std::string::npos);
        CHECK_FALSE(s.linkClips({{"rec", a}, {"keys", midi}}, error));
        CHECK_FALSE(s.linkClips({{"keys", midi}, {"rec", a}}, error));
        CHECK(clip(a).link.empty());

        // The first clip's gain becomes everyone's; each keeps its own trim and fades.
        REQUIRE(s.setClipGain("rec", a, 0.5f));
        REQUIRE(s.trimClip("rec", b, 8.5, 9.5));
        REQUIRE(s.setClipFades("rec", c, 0.1, 0.2));
        const auto trimmed = clip(b);
        REQUIRE_MESSAGE(s.linkClips({{"rec", a}, {"rec", b}, {"rec", c}}, error), error);
        CHECK(clip(b).gain == doctest::Approx(0.5f));
        CHECK(clip(c).gain == doctest::Approx(0.5f));
        CHECK(clip(b).sourceOffset == trimmed.sourceOffset);
        CHECK(clip(b).sourceFrames == trimmed.sourceFrames);
        CHECK(clip(c).fadeOut == doctest::Approx(0.2));
        CHECK(clip(a).fadeOut == doctest::Approx(0.0));
        REQUIRE(s.undo());  // linking is one step, the gain goes back with it
        CHECK(clip(a).link.empty());
        CHECK(clip(b).gain == doctest::Approx(1.0f));
        REQUIRE(s.redo());

        // An edit to any of them is an edit to all.
        REQUIRE(s.setClipGain("rec", c, 0.25f));
        CHECK(clip(a).gain == doctest::Approx(0.25f));
        CHECK(clip(b).gain == doctest::Approx(0.25f));
        REQUIRE(s.setClipEnvelope("rec", b, {{0.0, 1.0f}, {0.5, 0.2f}, {1.0, 1.0f}}, error));
        CHECK(clip(a).envelope.size() == 3);
        CHECK(clip(c).envelope.at(1).gain == doctest::Approx(0.2f));
        CHECK(clip(d).envelope.empty());
        REQUIRE(s.undo());
        CHECK(clip(a).envelope.empty());
        CHECK(clip(c).envelope.empty());
        REQUIRE(s.redo());
        REQUIRE(s.setClipFades("rec", a, 0.3, 0.0));  // fades are not shared
        CHECK(clip(b).fadeIn == doctest::Approx(0.0));
        CHECK(clip(c).fadeIn == doctest::Approx(0.1));

        // Saved and opened again.
        {
            Session again;
            prepared(again);
            REQUIRE(again.loadJson(s.toJson(), "", error));
            CHECK(again.linkedClips("rec", a).size() == 3);
            REQUIRE(again.setClipGain("rec", a, 0.75f));
            const auto st = again.state();
            for (const auto& x : find(st, "rec")->clips)
                if (x.id == b || x.id == c) CHECK(x.gain == doctest::Approx(0.75f));
        }

        // A clip that plays another sound now leaves the link; one left alone is unlinked too.
        REQUIRE(s.unlinkClips({{"rec", c}}));
        CHECK(s.linkedClips("rec", a).size() == 2);
        REQUIRE_MESSAGE(s.reverseClip("rec", b, error), error);
        CHECK(clip(b).link.empty());
        CHECK(clip(a).link.empty());
        REQUIRE(s.setClipGain("rec", a, 1.0f));
        CHECK(clip(b).gain == doctest::Approx(0.25f));
    }

    TEST_CASE("linked clips share their notes: an edit to one, on any track, is an edit to all") {
        Session s;
        prepared(s);
        std::string error;
        auto clip = [&](const char* track, const std::string& id) {
            const auto st = s.state();
            for (const auto& c : find(st, track)->clips)
                if (c.id == id) return c;
            return Clip{};
        };
        auto pitches = [&](const char* track, const std::string& id) {
            std::vector<int> p;
            for (const auto& n : clip(track, id).notes) p.push_back(n.pitch);
            return p;
        };

        // What cannot link.
        CHECK_FALSE(s.linkClips({{"keys", "k1"}}, error));
        CHECK_FALSE(s.linkClips({{"keys", "k1"}, {"keys", "k1"}}, error));
        CHECK_FALSE(s.linkClips({{"keys", "k1"}, {"keys", "nope"}}, error));
        CHECK(clip("keys", "k1").link.empty());

        // The first clip's content becomes everyone's; place, length and offset stay their own.
        REQUIRE_MESSAGE(s.linkClips({{"keys", "k1"}, {"keys", "k2"}, {"other", "o1"}}, error), error);
        const std::string link = clip("keys", "k1").link;
        CHECK_FALSE(link.empty());
        CHECK(clip("keys", "k2").link == link);
        CHECK(clip("other", "o1").link == link);
        CHECK(pitches("keys", "k2") == std::vector<int>{60, 67});
        CHECK(pitches("other", "o1") == std::vector<int>{60, 67});
        CHECK(clip("keys", "k2").loopLength == 0.0);
        CHECK(clip("keys", "k2").start == 6.0);
        CHECK(clip("keys", "k2").offset == 1.0);
        CHECK(clip("other", "o1").length == 8.0);
        CHECK(s.linkedClips("other", "o1").size() == 3);

        // Linking was one step.
        REQUIRE(s.undo());
        CHECK(clip("keys", "k2").link.empty());
        CHECK(pitches("keys", "k2") == std::vector<int>{64, 69});
        CHECK(clip("keys", "k2").loopLength == 2.0);
        REQUIRE(s.redo());
        CHECK(pitches("other", "o1") == std::vector<int>{60, 67});

        // Editing the one on the other track changes what the keys track plays.
        s.setMuted("other", true);
        const auto before = render(s, 2.0);
        REQUIRE(s.setClipNotes("other", "o1", {{0.0, 1.0, 72, 0.9f}, {1.0, 1.0, 76, 0.9f}, {2.0, 1.0, 79, 0.9f}}));
        CHECK(pitches("keys", "k1") == std::vector<int>{72, 76, 79});
        CHECK(pitches("keys", "k2") == std::vector<int>{72, 76, 79});
        const auto after = render(s, 2.0);
        CHECK(before != after);
        // Other ways of editing count too: a loop length, controller points, a quantize.
        REQUIRE(s.setClipLoop("keys", "k2", 3.0));
        CHECK(clip("other", "o1").loopLength == 3.0);
        REQUIRE(s.setClipControls("keys", "k1", {{0.5, 1, 0.25f}}));
        REQUIRE(clip("other", "o1").controls.size() == 1);
        CHECK(clip("keys", "k2").controls[0].value == doctest::Approx(0.25f));
        // And undoing the edit takes it back everywhere.
        REQUIRE(s.undo());
        CHECK(clip("other", "o1").controls.empty());
        CHECK(clip("keys", "k2").controls.empty());
        // After an undo the link still works.
        REQUIRE(s.setClipNotes("keys", "k2", {{0.0, 1.0, 50, 0.9f}}));
        CHECK(pitches("other", "o1") == std::vector<int>{50});
        CHECK(pitches("keys", "k1") == std::vector<int>{50});

        // Copies and split pieces of a linked clip are linked.
        const std::string copy = s.duplicateClip("keys", "k1", 12.0);
        REQUIRE_FALSE(copy.empty());
        CHECK(clip("keys", copy).link == link);
        const std::string right = s.splitClip("other", "o1", 4.0);
        REQUIRE_FALSE(right.empty());
        CHECK(clip("other", right).link == link);
        REQUIRE(s.setClipNotes("other", right, {{0.0, 1.0, 40, 0.9f}, {5.0, 1.0, 41, 0.9f}}));
        CHECK(pitches("keys", copy) == std::vector<int>{40, 41});
        CHECK(pitches("other", "o1") == std::vector<int>{40, 41});
        CHECK(s.linkedClips("keys", "k1").size() == 5);

        // Saved with the project.
        const std::string saved = s.toJson();
        {
            Session again;
            again.prepare(kRate, kBlock, 0, 2);
            REQUIRE_MESSAGE(again.loadJson(saved, {}, error), error);
            CHECK(again.linkedClips("keys", "k1").size() == 5);
            REQUIRE(again.setClipNotes("keys", "k1", {{0.0, 1.0, 33, 0.9f}}));
            const auto st = again.state();
            CHECK(find(st, "other")->clips[0].notes[0].pitch == 33);
            CHECK(again.toJson() != saved);
        }

        // An unlinked clip keeps its notes and goes its own way.
        REQUIRE(s.unlinkClips({{"keys", "k2"}}));
        CHECK(clip("keys", "k2").link.empty());
        CHECK(pitches("keys", "k2") == std::vector<int>{40, 41});
        REQUIRE(s.setClipNotes("keys", "k1", {{0.0, 1.0, 90, 0.9f}}));
        CHECK(pitches("keys", "k2") == std::vector<int>{40, 41});
        CHECK(pitches("other", "o1") == std::vector<int>{90});
        CHECK_FALSE(s.unlinkClips({{"keys", "k2"}}));  // nothing to do
        // Deleting a linked clip leaves the others linked; the last two parting leaves none.
        REQUIRE(s.removeClip("keys", copy));
        REQUIRE(s.removeClip("other", right));
        CHECK(s.linkedClips("keys", "k1").size() == 2);
        REQUIRE(s.unlinkClips({{"other", "o1"}}));
        CHECK(clip("keys", "k1").link.empty());
        CHECK(clip("other", "o1").link.empty());

        // Audio clips do not link.
        CHECK_FALSE(s.linkClips({{"keys", "k1"}, {"rec", "nope"}}, error));
    }

}
