// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Pattern clips: the mini-notation becomes the notes it describes, and a
// clip keeps its text only while its notes are the ones the text makes.

#include <set>
#include <doctest/doctest.h>

#include <cmath>
#include <string>
#include <vector>

#include "signalbox/PatternText.h"
#include "signalbox/StarterBeats.h"
#include "signalbox/Session.h"

using namespace signalbox;

namespace {

// "start:pitch" of every note, starts in sixteenths of a 4-quarter cycle.
std::string shape(const std::string& text, double cycle = 4.0) {
    const PatternNotes p = patternNotes(text, cycle);
    if (!p.ok) return "error at " + std::to_string(p.errorAt) + ": " + p.error;
    std::string out;
    for (const auto& n : p.notes) {
        const double sixteenths = n.start * 4.0;
        char buf[48];
        if (std::fabs(sixteenths - std::round(sixteenths)) < 1e-9) std::snprintf(buf, sizeof buf, "%d:%d ", static_cast<int>(std::lround(sixteenths)), n.pitch);
        else std::snprintf(buf, sizeof buf, "%.3f:%d ", sixteenths, n.pitch);
        out += buf;
    }
    if (!out.empty()) out.pop_back();
    return out;
}

}  // namespace

TEST_SUITE("patterns") {

TEST_CASE("pattern text: steps share the cycle, groups subdivide, rests are silent") {
    CHECK(shape("bd sn bd sn") == "0:36 4:38 8:36 12:38");
    CHECK(shape("bd [sn sn] ~ hh") == "0:36 4:38 6:38 12:42");
    CHECK(shape("bd*2 [~ sn]") == "0:36 4:36 12:38");
    CHECK(shape("  bd   ") == "0:36");
    CHECK(shape("") == "");
    CHECK(shape("~ ~") == "");
    // Each note fills its step.
    const auto p = patternNotes("bd [sn hh]", 4.0);
    REQUIRE(p.notes.size() == 3);
    CHECK(p.notes[0].length == doctest::Approx(2.0));
    CHECK(p.notes[1].length == doctest::Approx(1.0));
    CHECK(p.notes[1].velocity == doctest::Approx(0.8f));
    CHECK(p.cycles == 1);
    // A cycle of another length scales everything.
    CHECK(patternNotes("bd sn", 2.0).notes[1].start == doctest::Approx(1.0));
}

TEST_CASE("pattern text: notes by name, by number, sharps, flats, octaves and chords") {
    CHECK(shape("c4 e4 g4 60") == "0:60 4:64 8:67 12:60");
    CHECK(shape("c a3 c#5 eb2") == "0:60 4:57 8:73 12:39");
    CHECK(shape("cs4 ef4 C4 c-1") == "0:61 4:63 8:60 12:0");
    CHECK(shape("[c4,e4,g4] ~") == "0:60 0:64 0:67");
    CHECK(shape("c4'min7") == "0:60 0:63 0:67 0:70");
    CHECK(shape("d'maj ~") == "0:62 0:66 0:69");
    // Layers at the top run side by side over the same cycle.
    CHECK(shape("bd bd, hh hh hh hh") == "0:36 0:42 4:42 8:36 8:42 12:42");
}

TEST_CASE("pattern text: faster, slower, turns, holds, repeats and Euclidean rhythms") {
    CHECK(shape("hh*4") == "0:42 4:42 8:42 12:42");
    CHECK(shape("bd@3 sn") == "0:36 12:38");
    CHECK(shape("bd _ _ sn") == "0:36 12:38");
    CHECK(patternNotes("bd _ _ sn", 4.0).notes[0].length == doctest::Approx(3.0));
    CHECK(shape("bd!3 sn") == "0:36 4:36 8:36 12:38");
    CHECK(shape("bd ! sn !") == "0:36 4:36 8:38 12:38");
    CHECK(shape("bd(3,8)") == "0:36 6:36 12:36");
    CHECK(shape("bd(3,8,2)") == "2:36 8:36 12:36");  // turned two steps to the left
    CHECK(shape("bd(0,4) sn(4,4)") == "8:38 10:38 12:38 14:38");
    CHECK(shape("bd(5,8)") == "0:36 4:36 6:36 10:36 12:36");
    // <a b> takes turns, so the pattern needs two cycles to come round.
    const auto turns = patternNotes("bd <sn cp>", 4.0);
    CHECK(turns.cycles == 2);
    CHECK(shape("bd <sn cp>") == "0:36 8:38 16:36 24:39");
    CHECK(shape("<c4 e4 g4>") == "0:60 16:64 32:67");
    CHECK(shape("<c4 e4>*2") == "0:60 8:64");
    // /2 spreads a group over two cycles.
    CHECK(patternNotes("[c4 d4 e4 f4]/2", 4.0).cycles == 2);
    CHECK(shape("[c4 d4 e4 f4]/2") == "0:60 8:62 16:64 24:65");
    // Turns inside turns multiply; a long pattern stops at 64 cycles.
    CHECK(patternNotes("<a <b c>> <d e f>", 4.0).cycles == 12);
    CHECK(patternNotes("<a b c d e>/7 <a b c>/11", 4.0).cycles == kMaxPatternCycles);
    // A note held over the end of the last cycle stops there.
    const auto slow = patternNotes("c4/3 ~", 1.0);
    CHECK(slow.cycles == 3);
    REQUIRE(slow.notes.size() == 1);
    CHECK(slow.notes[0].length == doctest::Approx(1.5));
}

TEST_CASE("pattern text: a dot on its own splits the steps into groups") {
    // "bd sn . hh hh hh hh" is "[bd sn] [hh hh hh hh]": two halves of the cycle.
    CHECK(shape("bd sn . hh hh hh hh") == shape("[bd sn] [hh hh hh hh]"));
    CHECK(shape("bd sn . hh hh hh hh") == "0:36 4:38 8:42 10:42 12:42 14:42");
    // A foot of one step is that step; three feet share the cycle; layers and choices each have their own.
    CHECK(shape("bd . sn sn", 3.0) == shape("bd [sn sn]", 3.0));
    CHECK(shape("bd . sn . hh hh", 3.0) == shape("bd sn [hh hh]", 3.0));
    CHECK(shape("bd bd . sn, hh hh hh") == shape("[bd bd] sn, hh hh hh"));
    CHECK(shape("[bd . sn sn] hh") == shape("[bd [sn sn]] hh"));
    // Weights inside a foot stay inside it, and numbers with a point are still numbers.
    CHECK(shape("bd@3 sn . hh") == shape("[bd@3 sn] hh"));
    CHECK(shape("bd?0.5 . sn") == shape("bd?0.5 sn"));
    // A dot with nothing on one side says so.
    CHECK(shape(". bd").rfind("error at 0", 0) == 0);
    CHECK(shape("bd . . sn").rfind("error at 5", 0) == 0);
    CHECK(shape("bd .").rfind("error", 0) == 0);
}

TEST_CASE("pattern text: {a b c}%4 is a polymeter, steps that go round at their own length") {
    // Four steps a cycle from three: each cycle starts one step further on, round again after three.
    const auto poly = patternNotes("{bd sn hh}%4", 4.0);
    REQUIRE(poly.ok);
    CHECK(poly.cycles == 3);
    CHECK(shape("{bd sn hh}%4") == "0:36 4:38 8:42 12:36 16:38 20:42 24:36 28:38 32:42 36:36 40:38 44:42");
    // With no %n the first layer sets the pace, and the layers after a comma keep to it.
    CHECK(shape("{bd sn}") == "0:36 8:38");
    const auto two = patternNotes("{bd sn hh, c4 e4}", 3.0);
    CHECK(two.cycles == 2);
    std::vector<int> melody;
    for (const auto& n : two.notes)
        if (n.pitch >= 60) melody.push_back(n.pitch);
    CHECK(melody == std::vector<int>{60, 64, 60, 64, 60, 64});
    CHECK(two.notes.size() == 12);
    // A group in square brackets is one step; turns inside move on each time round.
    CHECK(shape("{[bd bd] sn}%2") == "0:36 4:36 8:38");
    CHECK(patternNotes("{bd <sn cp>}%2", 4.0).cycles == 2);
    CHECK(shape("{bd <sn cp>}%2") == "0:36 8:38 16:36 24:39");
    // It is a step like any other.
    CHECK(shape("bd {hh oh}%4") == "0:36 8:42 10:46 12:42 14:46");
    CHECK(shape("{}") == "");
    CHECK(shape("{bd sn hh}%4*2").substr(0, 22) == "0:36 2:38 4:42 6:36 8:");

    CHECK(patternNotes("{bd sn", 4.0).error == "'{' is never closed");
    CHECK(patternNotes("bd sn}", 4.0).error == "'}' closes nothing");
    CHECK_FALSE(patternNotes("{bd _ sn}", 4.0).ok);
    CHECK_FALSE(patternNotes("{bd sn}%0", 4.0).ok);
    CHECK_FALSE(patternNotes("{bd sn}%", 4.0).ok);
}

TEST_CASE("pattern text: ? gives a note a chance, as drum steps have") {
    const auto p = patternNotes("hh hh? hh?0.75 [hh hh]?", 4.0);
    REQUIRE(p.notes.size() == 5);
    CHECK(p.notes[0].chance == doctest::Approx(1.0f));
    CHECK(p.notes[1].chance == doctest::Approx(0.5f));
    CHECK(p.notes[2].chance == doctest::Approx(0.25f));
    CHECK(p.notes[3].chance == doctest::Approx(0.5f));
    CHECK(p.notes[4].chance == doctest::Approx(0.5f));
}

TEST_CASE("pattern text: a|b takes one of them each cycle, by chance but the same every time") {
    // One step that is a kick or a snare: eight cycles, one note in each, and both turn up.
    const auto p = patternNotes("hh [bd|sn]", 4.0);
    REQUIRE(p.ok);
    CHECK(p.cycles == 8);
    REQUIRE(p.notes.size() == 16);
    int kicks = 0, snares = 0;
    for (size_t c = 0; c < 8; ++c) {
        CHECK(p.notes[c * 2].pitch == 42);
        CHECK(p.notes[c * 2].start == doctest::Approx(4.0 * static_cast<double>(c)));
        const int hit = p.notes[c * 2 + 1].pitch;
        CHECK((hit == 36 || hit == 38));
        (hit == 36 ? kicks : snares) += 1;
    }
    CHECK(kicks > 0);
    CHECK(snares > 0);
    // The same text gives the same notes.
    const auto again = patternNotes("hh [bd|sn]", 4.0);
    REQUIRE(again.notes.size() == p.notes.size());
    for (size_t i = 0; i < p.notes.size(); ++i) CHECK(again.notes[i].pitch == p.notes[i].pitch);

    // A choice can be a whole run of steps, at the top level too, and can stack layers.
    const auto runs = patternNotes("bd bd | sn sn sn | hh, cp", 4.0);
    REQUIRE(runs.ok);
    CHECK(runs.cycles == 8);
    for (int c = 0; c < 8; ++c) {
        std::vector<int> pitches;
        for (const auto& n : runs.notes)
            if (n.start >= 4.0 * c - 1e-9 && n.start < 4.0 * (c + 1) - 1e-9) pitches.push_back(n.pitch);
        const bool kicksOnly = pitches == std::vector<int>{36, 36};
        const bool snaresOnly = pitches == std::vector<int>{38, 38, 38};
        const bool both = pitches.size() == 2 && ((pitches[0] == 42 && pitches[1] == 39) || (pitches[0] == 39 && pitches[1] == 42));
        CHECK((kicksOnly || snaresOnly || both));
    }

    // Repeated in its step, it chooses again each time; two choices in one text do not move together.
    const auto fast = patternNotes("[36|38|40|41]*8", 4.0);
    REQUIRE(fast.ok);
    std::set<int> heard;
    for (const auto& n : fast.notes) heard.insert(n.pitch);
    CHECK(heard.size() >= 3);
    const auto two = patternNotes("[36|38] [36|38]", 4.0);
    bool differ = false;
    for (size_t i = 0; i + 1 < two.notes.size(); i += 2) differ = differ || two.notes[i].pitch != two.notes[i + 1].pitch;
    CHECK(differ);

    // An empty side is a rest some of the time.
    const auto gaps = patternNotes("[bd|]", 4.0);
    REQUIRE(gaps.ok);
    CHECK(gaps.notes.size() > 0);
    CHECK(gaps.notes.size() < 8);
}

TEST_CASE("pattern text: ^ accents a step or sets its velocity") {
    const auto p = patternNotes("bd^ hh hh^0.4 [sn sn^]^0.3 hh*2^.5", 5.0);
    REQUIRE(p.ok);
    REQUIRE(p.notes.size() == 7);
    CHECK(p.notes[0].velocity == doctest::Approx(1.0f));   // an accent
    CHECK(p.notes[1].velocity == doctest::Approx(0.8f));   // as before
    CHECK(p.notes[2].velocity == doctest::Approx(0.4f));
    CHECK(p.notes[3].velocity == doctest::Approx(0.3f));   // from the group
    CHECK(p.notes[4].velocity == doctest::Approx(1.0f));   // its own mark wins
    CHECK(p.notes[5].velocity == doctest::Approx(0.5f));
    CHECK(p.notes[6].velocity == doctest::Approx(0.5f));
    // With a chance and a hold, in any order.
    const auto q = patternNotes("c4^0.6?@3 e4", 4.0);
    REQUIRE(q.notes.size() == 2);
    CHECK(q.notes[0].velocity == doctest::Approx(0.6f));
    CHECK(q.notes[0].chance == doctest::Approx(0.5f));
    CHECK(q.notes[0].length == doctest::Approx(3.0));
    const auto bad = patternNotes("bd^1.5", 4.0);
    CHECK_FALSE(bad.ok);
    CHECK(bad.errorAt == 3);
    CHECK_FALSE(patternNotes("bd^0", 4.0).ok);
}

TEST_CASE("pattern text: what cannot be read says why and where") {
    auto bad = [](const std::string& text, int at, const char* part) {
        const auto p = patternNotes(text, 4.0);
        CHECK_FALSE(p.ok);
        CHECK(p.errorAt == at);
        CHECK(p.error.find(part) != std::string::npos);
        CHECK(p.notes.empty());
    };
    bad("bd [sn", 3, "never closed");
    bad("bd sn]", 5, "closes nothing");
    bad("bd <sn", 3, "never closed");
    bad("bd zz", 3, "not a note or a drum name");
    bad("bd*0", 3, "whole number");
    bad("bd*", 3, "number is expected");
    bad("bd(9,8)", 3, "no more than the steps");
    bad("bd(3", 2, "(hits,steps)");
    bad("c4'wat", 0, "No chord");
    bad("200", 0, "0 to 127");
    bad("_ bd", 0, "needs a step before");
    bad("bd %", 3, "Unexpected");
    bad("bd?3", 3, "0 to 1");
    CHECK_FALSE(patternNotes("bd", 0.0).ok);
    CHECK_FALSE(patternNotes(std::string(kMaxPatternText + 1, ' '), 4.0).ok);
    // Deep nesting and huge repeats are refused or capped, never run away.
    CHECK_FALSE(patternNotes(std::string(40, '[') + "bd" + std::string(40, ']'), 4.0).ok);
    const auto many = patternNotes("[[[bd*64]*64]*64]*64", 4.0);
    CHECK(many.ok);
    CHECK(many.notes.size() <= kMaxPatternNotes);
}

TEST_CASE("a clip written as a pattern keeps its text until its notes are edited by hand") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    const std::string clipId = s.addMidiClip("t2", 0.0, 8.0, {{0.0, 1.0, 72, 1.0f}});
    REQUIRE_FALSE(clipId.empty());
    auto clip = [&](const Session& x) {
        for (const auto& t : x.state().tracks)
            for (const auto& c : t.clips)
                if (c.id == clipId) return c;
        return Clip{};
    };
    std::string error;
    int at = -1;
    // One bar of the clock (4/4) is the cycle when none is given.
    REQUIRE(s.setClipPattern("t2", clipId, "  bd sn <hh oh> sn ", 0.0, error, &at));
    Clip c = clip(s);
    CHECK(c.pattern == "bd sn <hh oh> sn");
    CHECK(c.patternCycle == doctest::Approx(4.0));
    CHECK(c.loopLength == doctest::Approx(8.0));  // two cycles until it comes round
    REQUIRE(c.notes.size() == 8);
    CHECK(c.notes[2].pitch == 42);
    CHECK(c.notes[6].pitch == 46);
    CHECK(c.length == doctest::Approx(8.0));

    // A pattern that cannot be read changes nothing and says where.
    CHECK_FALSE(s.setClipPattern("t2", clipId, " bd [sn", 0.0, error, &at));
    CHECK(error.find("never closed") != std::string::npos);
    CHECK(at == 4);
    CHECK(clip(s).pattern == "bd sn <hh oh> sn");
    CHECK_FALSE(s.setClipPattern("t1", "nope", "bd", 0.0, error));

    // A new cycle length keeps the text and rewrites the notes.
    REQUIRE(s.setClipPattern("t2", clipId, "bd sn", 2.0, error));
    c = clip(s);
    CHECK(c.patternCycle == doctest::Approx(2.0));
    CHECK(c.loopLength == doctest::Approx(2.0));
    REQUIRE(c.notes.size() == 2);
    CHECK(c.notes[1].start == doctest::Approx(1.0));
    // With no cycle given the clip's own is kept.
    REQUIRE(s.setClipPattern("t2", clipId, "bd sn hh", 0.0, error));
    CHECK(clip(s).patternCycle == doctest::Approx(2.0));

    // Saved with the project, and back again.
    Session s2;
    s2.prepare(48000.0, 256, 0, 2);
    REQUIRE(s2.loadJson(s.toJson(), "", error));
    CHECK(clip(s2).pattern == "bd sn hh");
    CHECK(clip(s2).patternCycle == doctest::Approx(2.0));
    CHECK(clip(s2).notes.size() == 3);

    // Moving and trimming the clip leave it a pattern; editing its notes does not.
    REQUIRE(s.moveClip("t2", clipId, 4.0));
    CHECK(clip(s).pattern == "bd sn hh");
    auto notes = clip(s).notes;
    notes[0].velocity = 0.3f;
    REQUIRE(s.setClipNotes("t2", clipId, notes));
    CHECK(clip(s).pattern.empty());
    CHECK(clip(s).notes.size() == 3);
    CHECK(s.undo());
    CHECK(clip(s).pattern == "bd sn hh");
    // Changing the loop by hand also makes it an ordinary clip.
    REQUIRE(s.setClipLoop("t2", clipId, 1.0));
    CHECK(clip(s).pattern.empty());
    CHECK(s.undo());

    // Empty text makes it ordinary and keeps the notes; one undo brings the pattern back.
    REQUIRE(s.setClipPattern("t2", clipId, "   ", 0.0, error));
    CHECK(clip(s).pattern.empty());
    CHECK(clip(s).notes.size() == 3);
    CHECK(s.undo());
    CHECK(clip(s).pattern == "bd sn hh");
    CHECK(s.undo());  // the move
    CHECK(s.undo());  // back to "bd sn"
    CHECK(clip(s).pattern == "bd sn");
}

TEST_CASE("a linked copy of a pattern clip follows its text") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    const std::string a = s.addMidiClip("t2", 0.0, 4.0, {});
    const std::string b = s.addMidiClip("t2", 4.0, 4.0, {});
    std::string error;
    REQUIRE(s.linkClips({{"t2", a}, {"t2", b}}, error));
    REQUIRE(s.setClipPattern("t2", a, "c4 e4 g4", 0.0, error));
    auto clip = [&](const std::string& id) {
        for (const auto& t : s.state().tracks)
            for (const auto& c : t.clips)
                if (c.id == id) return c;
        return Clip{};
    };
    CHECK(clip(b).pattern == "c4 e4 g4");
    CHECK(clip(b).notes.size() == 3);
    // Editing the copy's notes by hand makes both ordinary, with the same notes.
    auto notes = clip(b).notes;
    notes.pop_back();
    REQUIRE(s.setClipNotes("t2", b, notes));
    CHECK(clip(b).pattern.empty());
    CHECK(clip(a).pattern.empty());
    CHECK(clip(a).notes.size() == 2);
}

TEST_CASE("steps of the key: s1 s3 s5 follow the key the pattern is read in") {
    auto pitches = [](const std::string& text, PatternKey key = {}) {
        const auto p = patternNotes(text, 4.0, 0.8f, key);
        REQUIRE_MESSAGE(p.ok, p.error);
        std::vector<int> v;
        for (const auto& n : p.notes) v.push_back(n.pitch);
        return v;
    };
    // C major unless told.
    CHECK(pitches("s1 s3 s5 s8") == std::vector<int>{60, 64, 67, 72});
    CHECK(pitches("s0 s-1 s-6") == std::vector<int>{59, 57, 48});
    CHECK(pitches("s15") == std::vector<int>{84});
    // A minor: 0 2 3 5 7 8 10 above A.
    const PatternKey aMinor{9, 0x05AD};
    CHECK(pitches("s1 s3 s5 s7", aMinor) == std::vector<int>{69, 72, 76, 79});
    // The key's own chords: every other note of the scale.
    CHECK(pitches("s1'") == std::vector<int>{60, 64, 67});
    CHECK(pitches("s2'") == std::vector<int>{62, 65, 69});      // D minor
    CHECK(pitches("s5'7") == std::vector<int>{67, 71, 74, 77});  // G7
    CHECK(pitches("s1'9").size() == 5);
    CHECK(pitches("s1'", aMinor) == std::vector<int>{69, 72, 76});
    // A scale of five notes comes round after five steps.
    const PatternKey cPenta{0, 0x0295};  // 0 2 4 7 9
    CHECK(pitches("s1 s5 s6", cPenta) == std::vector<int>{60, 69, 72});
    // The other marks work on steps as on any note, and drum names starting with s still are drums.
    CHECK(pitches("s1*2 [s3,s5] sn sd sh") == std::vector<int>{60, 60, 64, 67, 38, 38, 70});
    CHECK_FALSE(patternNotes("s", 4.0).ok);
    CHECK_FALSE(patternNotes("s1'maj", 4.0).ok);
    CHECK_FALSE(patternNotes("s123", 4.0).ok);
    CHECK_FALSE(patternNotes("s99", 4.0).ok);
    CHECK_FALSE(patternNotes("s-", 4.0).ok);
}

TEST_CASE("a pattern in steps is read again when its clock's key changes") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    std::string error;
    const std::string steps = s.addMidiClip("t2", 0.0, 4.0, {});
    const std::string plain = s.addMidiClip("t2", 4.0, 4.0, {});
    const std::string edited = s.addMidiClip("t2", 8.0, 4.0, {});
    REQUIRE(s.setClipPattern("t2", steps, "s1 s3 s5", 0.0, error));
    REQUIRE(s.setClipPattern("t2", plain, "c4 e4 g4", 0.0, error));
    auto clip = [&](const std::string& id) {
        for (const auto& t : s.state().tracks)
            for (const auto& c : t.clips)
                if (c.id == id) return c;
        return Clip{};
    };
    auto pitches = [&](const std::string& id) {
        std::vector<int> v;
        for (const auto& n : clip(id).notes) v.push_back(n.pitch);
        return v;
    };
    CHECK(pitches(steps) == std::vector<int>{60, 64, 67});  // no key yet: C major

    const std::string clock = s.state().clocks.front().id;
    REQUIRE_MESSAGE(s.setClockKey(clock, 2, "minor", error), error);  // D minor
    CHECK(pitches(steps) == std::vector<int>{62, 65, 69});
    CHECK(clip(steps).pattern == "s1 s3 s5");
    CHECK(pitches(plain) == std::vector<int>{60, 64, 67});  // note names stay where they are
    CHECK(clip(plain).pattern == "c4 e4 g4");
    // One undo step takes the key and the notes back together.
    REQUIRE(s.undo());
    CHECK(pitches(steps) == std::vector<int>{60, 64, 67});
    CHECK(clip(steps).pattern == "s1 s3 s5");
    REQUIRE(s.redo());
    CHECK(pitches(steps) == std::vector<int>{62, 65, 69});

    // A new pattern is read in the key at once, and taking the key away goes back to C major.
    REQUIRE(s.setClipPattern("t2", edited, "s1'", 0.0, error));
    CHECK(pitches(edited) == std::vector<int>{62, 65, 69});
    REQUIRE(s.setClockKey(clock, 0, "", error));
    CHECK(pitches(edited) == std::vector<int>{60, 64, 67});
    CHECK(pitches(steps) == std::vector<int>{60, 64, 67});
}

TEST_CASE("a pattern in steps is read in the key where its clip starts") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    std::string error;
    const std::string first = s.addMidiClip("t2", 0.0, 4.0, {});
    const std::string later = s.addMidiClip("t2", 8.0, 4.0, {});
    const std::string names = s.addMidiClip("t2", 12.0, 4.0, {});
    REQUIRE(s.setClipPattern("t2", first, "s1 s3 s5", 0.0, error));
    REQUIRE(s.setClipPattern("t2", later, "s1 s3 s5", 0.0, error));
    REQUIRE(s.setClipPattern("t2", names, "c4 e4 g4", 0.0, error));
    auto clip = [&](const std::string& id) {
        for (const auto& t : s.state().tracks)
            for (const auto& c : t.clips)
                if (c.id == id) return c;
        return Clip{};
    };
    auto pitches = [&](const std::string& id) {
        std::vector<int> v;
        for (const auto& n : clip(id).notes) v.push_back(n.pitch);
        return v;
    };
    const std::vector<int> cMajor{60, 64, 67}, dMinor{62, 65, 69}, aMajor{69, 73, 76};
    const std::string clock = s.state().clocks.front().id;

    // D minor from quarter 8: only the clip that starts there is read again.
    REQUIRE_MESSAGE(s.setKeyChanges(clock, {{8.0, 2, "minor"}}, error), error);
    CHECK(pitches(first) == cMajor);
    CHECK(pitches(later) == dMinor);
    CHECK(clip(later).pattern == "s1 s3 s5");
    CHECK(pitches(names) == cMajor);
    REQUIRE(s.undo());
    CHECK(pitches(later) == cMajor);
    REQUIRE(s.redo());
    CHECK(pitches(later) == dMinor);

    // Moving a clip across the change reads it in the key it lands in, and keeps its text.
    REQUIRE(s.moveClip("t2", first, 16.0));
    CHECK(pitches(first) == dMinor);
    CHECK(clip(first).pattern == "s1 s3 s5");
    REQUIRE(s.moveClip("t2", first, 0.0));
    CHECK(pitches(first) == cMajor);
    CHECK(clip(first).pattern == "s1 s3 s5");

    // The key at the start changes only what starts before the key change.
    REQUIRE_MESSAGE(s.setClockKey(clock, 9, "major", error), error);
    CHECK(pitches(first) == aMajor);
    CHECK(pitches(later) == dMinor);

    // A pattern set after the change is read in that key at once.
    const std::string fresh = s.addMidiClip("t2", 20.0, 4.0, {});
    REQUIRE(s.setClipPattern("t2", fresh, "s1'", 0.0, error));
    CHECK(pitches(fresh) == dMinor);

    // Notes edited by hand still end the pattern, wherever the clip sits.
    auto notes = clip(later).notes;
    notes[0].pitch = 61;
    REQUIRE(s.setClipNotes("t2", later, notes));
    CHECK(clip(later).pattern.empty());

    // Taking the key changes away brings every pattern back to the clock's key.
    REQUIRE(s.setKeyChanges(clock, {}, error));
    CHECK(pitches(fresh) == aMajor);
    CHECK(pitches(first) == aMajor);
}

}  // TEST_SUITE

TEST_CASE("the stock beats keep their places: Backbeat second, fills last, names all different") {
    using namespace signalbox;
    CHECK(std::string(kStarterBeats[1].name) == "Backbeat");  // the beat partsFromChords writes
    bool fills = false;
    int beats = 0;
    std::vector<std::string> names;
    for (const auto& beat : kStarterBeats) {
        if (beat.fill) fills = true;
        else {
            CHECK(!fills);  // no beat after the first fill
            ++beats;
        }
        CHECK(std::find(names.begin(), names.end(), beat.name) == names.end());
        names.emplace_back(beat.name);
    }
    CHECK(beats == 21);
    // Each beat is offered for the bars counted its way; a fill for every bar.
    const auto fits = [](int numerator, int denominator) {
        std::vector<std::string> out;
        for (const auto& beat : kStarterBeats)
            if (!beat.fill && beatFitsMeter(beat, numerator, denominator)) out.emplace_back(beat.name);
        return out;
    };
    CHECK(fits(3, 4) == std::vector<std::string>{"Waltz"});
    CHECK(fits(6, 8) == std::vector<std::string>{"Six eight"});
    CHECK(fits(12, 8) == std::vector<std::string>{"Twelve-eight", "Slow blues"});
    CHECK(fits(4, 4).size() == 15);
    CHECK(fits(5, 4) == std::vector<std::string>{"Five four"});
    CHECK(fits(7, 8) == std::vector<std::string>{"Seven eight"});
    CHECK(fits(7, 4).size() == 15);
    for (const auto& beat : kStarterBeats)
        if (beat.fill) CHECK(beatFitsMeter(beat, 6, 8));
}

TEST_CASE("the fills for bars in three, 5/4, 6/8, 7/8 and 12/8 are a bar of drum notes that ends busy") {
    using namespace signalbox;
    for (const auto& m : kMeterFills) {
        const double bar = m.numerator * 4.0 / m.denominator;
        for (int i = 0; i < 4; ++i) {
            CAPTURE(m.numerator);
            CAPTURE(i);
            CHECK(fillForMeter(i, m.numerator, m.denominator) == m.patterns[i]);
            const auto read = patternNotes(m.patterns[i], bar);
            REQUIRE_MESSAGE(read.ok, read.error);
            CHECK(read.cycles == 1);
            int first = 0, last = 0;
            bool kickOnOne = false;
            for (const auto& n : read.notes) {
                CHECK(n.start >= 0.0);
                CHECK(n.start < bar);
                CHECK(n.pitch >= 35);
                CHECK(n.pitch <= 70);
                kickOnOne = kickOnOne || (n.pitch == 36 && n.start < 1e-9);
                // Every hit sits on the bar's own grid: eighths or their halves and quarters, never a four-beat step squeezed in.
                const double steps = n.start * 8.0;
                CHECK(std::abs(steps - std::round(steps)) < 1e-6);
                (n.start < bar / 2.0 ? first : last) += n.pitch == 42 ? 0 : 1;
            }
            CHECK(kickOnOne);
            CHECK(last > first);  // the drums other than the hat crowd the end of the bar
        }
    }
    // A bar in four, or in a meter with no fills of its own, gets the stock fill; there are four fills.
    CHECK(fillForMeter(0, 4, 4) == "bd ~ ~ ~, hh*4 ~ ~, ~ ~ sn*4 sn*8");
    CHECK(fillForMeter(1, 7, 4).find("[ht ht mt mt]") != std::string::npos);
    CHECK(fillForMeter(4, 3, 4).empty());
    CHECK(fillForMeter(-1, 3, 4).empty());
}

TEST_CASE("every stock beat reads as one bar of drum notes with a kick or a rim in it") {
    using namespace signalbox;
    for (const auto& beat : kStarterBeats) {
        CAPTURE(beat.name);
        const auto read = patternNotes(beat.pattern, 4.0);
        REQUIRE_MESSAGE(read.ok, read.error);
        CHECK(read.cycles == 1);
        CHECK(read.notes.size() >= 4);
        bool low = false;
        for (const auto& n : read.notes) {
            CHECK(n.start >= 0.0);
            CHECK(n.start < 4.0);
            CHECK(n.pitch >= 35);
            CHECK(n.pitch <= 70);
            if (n.pitch == 36) low = true;
        }
        CHECK(low);
    }
}

TEST_CASE("a beat with a fill every fourth bar plays the beat three times and then the fill") {
    using namespace signalbox;
    const std::string beat = kStarterBeats[1].pattern;
    std::string fill;
    for (const auto& b : kStarterBeats)
        if (b.fill && fill.empty()) fill = b.pattern;
    REQUIRE(!fill.empty());
    const auto plain = patternNotes(beat, 4.0);
    const auto filled = patternNotes(fill, 4.0);
    REQUIRE(plain.ok);
    REQUIRE(filled.ok);
    for (int every : {2, 4, 8}) {
        CAPTURE(every);
        const std::string text = beatWithFill(beat, fill, every);
        CHECK(text.size() <= kMaxPatternText);
        const auto read = patternNotes(text, 4.0);
        REQUIRE_MESSAGE(read.ok, read.error);
        CHECK(read.cycles == every);
        CHECK(read.notes.size() == plain.notes.size() * static_cast<size_t>(every - 1) + filled.notes.size());
        // The last bar is the fill, note for note.
        std::vector<ClipNote> last;
        for (const auto& n : read.notes)
            if (n.start >= 4.0 * (every - 1) - 1e-9) last.push_back(n);
        REQUIRE(last.size() == filled.notes.size());
        for (size_t i = 0; i < last.size(); ++i) {
            CHECK(last[i].pitch == filled.notes[i].pitch);
            CHECK(last[i].start == doctest::Approx(filled.notes[i].start + 4.0 * (every - 1)));
        }
        CHECK(beatWithoutFill(text) == beat);
        const BeatAndFill parts = beatAndFill(text);
        CHECK(parts.beat == beat);
        CHECK(parts.fill == fill);
        CHECK(parts.every == every);
    }
    // Every stock beat with every fill stays within what a pattern may hold, eight bars long.
    for (const auto& b : kStarterBeats)
        for (const auto& f : kStarterBeats)
            if (!b.fill && f.fill) CHECK(patternNotes(beatWithFill(b.pattern, f.pattern, 8), 4.0).ok);
    // Text of another shape is left alone.
    CHECK(beatWithoutFill(beat) == beat);
    CHECK(beatAndFill(beat).every == 0);
    CHECK(beatWithoutFill("<bd sn>") == "<bd sn>");
    CHECK(beatWithoutFill("<[bd sn] hh>") == "<[bd sn] hh>");
    CHECK(beatWithoutFill("<[bd*4] hh [sn]>") == "<[bd*4] hh [sn]>");
    CHECK(beatWithoutFill("<[bd*4] [sn] [hh]>") == "<[bd*4] [sn] [hh]>");
    CHECK(beatWithoutFill("<[bd*4] [bd*4] [sn [sn sn]]>") == "bd*4");
}
