// SPDX-License-Identifier: AGPL-3.0-or-later
// Timing tests: render scenes offline and check that every click lands on the
// sample predicted by hand-worked clock arithmetic. The expected positions are
// computed here independently of the engine's Clock class, so a mistake in
// the engine cannot hide behind the same mistake in the test.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "signalbox/Quantize.h"
#include "signalbox/Scales.h"
#include "signalbox/SongForm.h"
#include "signalbox/Scene.h"
#include "signalbox/TapTempo.h"

using namespace signalbox;

namespace {

std::string scenePath(const char* name) { return std::string(SIGNALBOX_SCENES_DIR) + "/" + name + ".json"; }

// Loudest channel at each sample, so panning cannot hide a click.
std::vector<float> peakSignal(const AudioData& a) {
    std::vector<float> s(a.numFrames());
    for (size_t i = 0; i < s.size(); ++i) {
        float m = 0;
        for (const auto& ch : a.channels) m = std::max(m, std::abs(ch[i]));
        s[i] = m;
    }
    return s;
}

std::vector<int64_t> soloOnsets(const char* scene, const char* track, int blockSize = 256) {
    Scene s = loadSceneFile(scenePath(scene));
    RenderOptions o;
    o.soloTrack = track;
    o.blockSize = blockSize;
    return findOnsets(peakSignal(renderScene(s, o)));
}

std::vector<int64_t> grid(int64_t start, int64_t step, int64_t endExclusive) {
    std::vector<int64_t> v;
    for (int64_t s = start; s < endExclusive; s += step) v.push_back(s);
    return v;
}

void append(std::vector<int64_t>& a, const std::vector<int64_t>& b) { a.insert(a.end(), b.begin(), b.end()); }

void checkSame(const std::vector<int64_t>& actual, const std::vector<int64_t>& expected) {
    CHECK(actual.size() == expected.size());
    const size_t n = std::min(actual.size(), expected.size());
    size_t firstMismatch = n;
    for (size_t i = 0; i < n; ++i)
        if (actual[i] != expected[i]) { firstMismatch = i; break; }
    INFO("first mismatch at onset #" << firstMismatch);
    if (firstMismatch < n) {
        INFO("actual " << actual[firstMismatch] << " expected " << expected[firstMismatch]);
        CHECK(false);
    }
}

}  // namespace

TEST_SUITE("timing") {
    TEST_CASE("two clocks: A at 120 in 4/4 clicks every 24000 samples") {
        checkSame(soloOnsets("two-clocks", "A-click"), grid(0, 24000, 14 * 48000));
    }

    TEST_CASE("two clocks: B at 90 in 7/8 clicks every eighth, 16000 samples") {
        checkSame(soloOnsets("two-clocks", "B-click"), grid(0, 16000, 14 * 48000));
    }

    TEST_CASE("tempo changes land notes on the new grid, including a change exactly on a beat") {
        // 120 BPM until 3.1 s (sample 148800, quarter 6.2). At 90 BPM a quarter
        // is 32000 samples, so beat 7 is at 148800 + 0.8 * 32000 = 174400.
        // The change at 6.3 s (302400) falls exactly on beat 11. At 140 BPM a
        // quarter is 144000/7 samples; each click is on the first sample at or
        // after its exact position.
        std::vector<int64_t> expected = grid(0, 24000, 148800);
        append(expected, grid(174400, 32000, 302400));
        for (int64_t k = 0;; ++k) {
            const int64_t s = 302400 + (k * 144000 + 6) / 7;
            if (s >= 9 * 48000) break;
            expected.push_back(s);
        }
        checkSame(soloOnsets("tempo-changes", "A-click"), expected);
    }

    TEST_CASE("link: B jumps to its next bar on A's bar line, then follows A's tempo at 3:4") {
        // B runs free at 100 BPM (eighth = 14400 samples). The link is asked
        // for at 5 s (240000); it takes effect on A's next bar line, 288000.
        // There B jumps to its own next bar (quarter 10.5) and runs at
        // 120 * 0.75 = 90 BPM (eighth = 16000). At 10 s (480000) A changes to
        // 100 BPM, so B follows at 75 BPM (eighth = 19200).
        std::vector<int64_t> expected = grid(0, 14400, 288000);
        append(expected, grid(288000, 16000, 480000));
        append(expected, grid(480000, 19200, 14 * 48000));
        checkSame(soloOnsets("link-and-follow", "B-click"), expected);
    }

    TEST_CASE("link: A is not disturbed by B linking to it") {
        std::vector<int64_t> expected = grid(0, 24000, 480000);
        append(expected, grid(480000, 28800, 14 * 48000));
        checkSame(soloOnsets("link-and-follow", "A-click"), expected);
    }

    TEST_CASE("link: after the link both clocks start a bar together") {
        Scene s = loadSceneFile(scenePath("link-and-follow"));
        RenderOptions o;
        o.soloTrack = "B-click";
        const auto sig = peakSignal(renderScene(s, o));
        // Accented clicks (bar lines) are louder than the others.
        const float barLine = sig[288000];
        const float offBeat = sig[288000 + 16000];
        CHECK(barLine > offBeat * 1.3f);
        // Next B bar lines: quarter 14 at 400000, quarter 17.5 at 518400.
        CHECK(sig[400000] == doctest::Approx(barLine).epsilon(0.001));
        CHECK(sig[518400] == doctest::Approx(barLine).epsilon(0.001));
        CHECK(sig[480000] == doctest::Approx(offBeat).epsilon(0.001));
    }

    TEST_CASE("results do not depend on the audio block size") {
        for (const char* scene : {"two-clocks", "link-and-follow", "tempo-changes"}) {
            Scene ref = loadSceneFile(scenePath(scene));
            RenderOptions o;
            o.blockSize = 256;
            const AudioData base = renderScene(ref, o);
            for (int block : {17, 64, 1000, 4096}) {
                Scene s = loadSceneFile(scenePath(scene));
                o.blockSize = block;
                const auto r = compareAudio(renderScene(s, o), base, 1e-6);
                INFO(scene << " block " << block << " max difference " << r.maxDifference);
                CHECK(r.sameShape);
                CHECK(r.framesOver == 0);
            }
        }
    }
}

TEST_CASE("tap tempo takes the tempo from the last taps and starts over after a pause") {
    signalbox::TapTempo t;
    CHECK(t.tap(10.0) == 0.0);  // one tap is not a tempo
    CHECK(t.tap(10.5) == doctest::Approx(120.0));
    CHECK(t.tap(11.0) == doctest::Approx(120.0));
    // Uneven taps average out: three beats in 1.6 s.
    CHECK(t.tap(11.6) == doctest::Approx(112.5));
    // A pause of more than two seconds starts over.
    CHECK(t.tap(14.0) == 0.0);
    CHECK(t.taps() == 1);
    CHECK(t.tap(15.0) == doctest::Approx(60.0));
    // Only the last eight taps count, so the tempo follows a change.
    t.reset();
    double now = 0.0;
    for (int i = 0; i < 8; ++i) t.tap(now += 1.0);
    double bpm = 0.0;
    for (int i = 0; i < 7; ++i) bpm = t.tap(now += 0.5);
    CHECK(bpm == doctest::Approx(120.0));
    // Out of range taps are held to 20..400, and a tap that goes back in time starts over.
    t.reset();
    t.tap(0.0);
    CHECK(t.tap(0.01) == doctest::Approx(400.0));
    CHECK(t.tap(0.005) == 0.0);
}

TEST_CASE("keeping one line takes the top or the bottom note of what sounds together") {
    using namespace signalbox;
    auto note = [](double start, double length, int pitch) {
        ClipNote n;
        n.start = start;
        n.length = length;
        n.pitch = pitch;
        return n;
    };
    // Two chords, a lone note, and a note that only touches the chord before it.
    const std::vector<ClipNote> part{note(0, 2, 60), note(0, 2, 64), note(0, 2, 67), note(2, 2, 62), note(2, 2, 69),
                                     note(4, 1, 50), note(5, 1, 40)};
    auto pitches = [](const std::vector<ClipNote>& notes) {
        std::vector<int> out;
        for (const auto& n : notes) out.push_back(n.pitch);
        return out;
    };
    auto top = part;
    CHECK(keepNoteLine(top, {}, NoteLine::Top) == 3);
    CHECK(pitches(top) == std::vector<int>{67, 69, 50, 40});
    auto bottom = part;
    CHECK(keepNoteLine(bottom, {}, NoteLine::Bottom) == 3);
    CHECK(pitches(bottom) == std::vector<int>{60, 62, 50, 40});
    // Only the chosen notes are compared: the first chord's lower two.
    auto some = part;
    CHECK(keepNoteLine(some, {0, 1}, NoteLine::Top) == 1);
    CHECK(pitches(some) == std::vector<int>{64, 67, 62, 69, 50, 40});
    // A single line has nothing to lose.
    auto line = std::vector<ClipNote>{note(0, 1, 60), note(1, 1, 62)};
    CHECK(keepNoteLine(line, {}, NoteLine::Top) == 0);
    CHECK(line.size() == 2);
}

TEST_CASE("chords are named from the notes that sound together") {
    using namespace signalbox;
    auto note = [](double start, double length, int pitch) {
        ClipNote n;
        n.start = start;
        n.length = length;
        n.pitch = pitch;
        return n;
    };
    std::vector<ClipNote> notes = {
        // C major, root low.
        note(0.0, 4.0, 48), note(0.0, 4.0, 64), note(0.0, 4.0, 67),
        // A minor seventh over A: the same notes as C6, named from the lowest.
        note(4.0, 4.0, 45), note(4.0, 4.0, 60), note(4.0, 4.0, 64), note(4.0, 4.0, 67),
        // C over E, strummed: the starts are a little apart and count as one place.
        note(8.0, 4.0, 52), note(8.04, 3.9, 60), note(8.08, 3.9, 67),
        // The same chord again says nothing new; a lone note and two notes leave it standing.
        note(12.0, 1.0, 52), note(12.0, 1.0, 60), note(12.0, 1.0, 67),
        note(13.0, 1.0, 72), note(14.0, 1.0, 60), note(14.0, 1.0, 67),
        // G7 played without its fifth is still G7; a cluster fits no chord and is passed over.
        note(16.0, 1.0, 43), note(16.0, 1.0, 59), note(16.0, 1.0, 65),
        note(17.0, 1.0, 60), note(17.0, 1.0, 61), note(17.0, 1.0, 62),
        // F major, then a melody note over the held notes: read with them, F major seventh.
        note(18.0, 4.0, 53), note(18.0, 4.0, 57), note(18.0, 4.0, 60), note(20.02, 1.0, 76),
    };
    const auto chords = chordsFromNotes(notes);
    REQUIRE(chords.size() == 6);
    CHECK(chordName(chords[0].root, chords[0].type, chords[0].bass) == "C");
    CHECK(chords[0].quarter == doctest::Approx(0.0));
    CHECK(chordName(chords[1].root, chords[1].type, chords[1].bass) == "Am7");
    CHECK(chords[1].quarter == doctest::Approx(4.0));
    CHECK(chordName(chords[2].root, chords[2].type, chords[2].bass) == "C/E");
    CHECK(chords[2].quarter == doctest::Approx(8.0));
    CHECK(chordName(chords[3].root, chords[3].type, chords[3].bass) == "G7");
    CHECK(chords[3].quarter == doctest::Approx(16.0));
    CHECK(chordName(chords[4].root, chords[4].type, chords[4].bass) == "F");
    CHECK(chords[4].quarter == doctest::Approx(18.0));
    CHECK(chordName(chords[5].root, chords[5].type, chords[5].bass) == "Fmaj7");
    CHECK(chords[5].quarter == doctest::Approx(20.0));
    // A chord with no fifth of its own is read too: B diminished.
    const auto dim = chordsFromNotes({note(0, 1, 59), note(0, 1, 62), note(0, 1, 65)});
    REQUIRE(dim.size() == 1);
    CHECK(chordName(dim[0].root, dim[0].type, dim[0].bass) == "Bdim");
    CHECK(chordsFromNotes({}).empty());
    CHECK(chordsFromNotes({note(0, 1, 60), note(0, 1, 72), note(0, 1, 84)}).empty());
}

TEST_CASE("chord inversion moves one note of each chord past the others") {
    using namespace signalbox;
    auto note = [](double start, int pitch) {
        ClipNote n;
        n.start = start;
        n.length = 1.0;
        n.pitch = pitch;
        return n;
    };
    // C major, a strummed F major an octave and a half wide, a single note, and a chord at the top of the range.
    std::vector<ClipNote> notes = {note(0, 60), note(0, 64), note(0, 67), note(2.0, 53), note(2.05, 69), note(2.1, 72),
                                   note(4, 62), note(6, 120), note(6, 124), note(6, 127)};
    auto pitches = [&] {
        std::vector<int> out;
        for (const auto& n : notes) out.push_back(n.pitch);
        return out;
    };
    CHECK(turnChords(notes, {}, ChordTurn::Up) == 2);
    // The low F goes up two octaves to clear the C above; the chord at the top has nowhere to go.
    CHECK(pitches() == std::vector<int>{72, 64, 67, 77, 69, 72, 62, 120, 124, 127});
    CHECK(turnChords(notes, {}, ChordTurn::Down) == 3);
    CHECK(pitches() == std::vector<int>{60, 64, 67, 65, 69, 72, 62, 120, 124, 115});
    // Only the notes named: the first chord's top two.
    CHECK(turnChords(notes, {1, 2}, ChordTurn::Up) == 1);
    CHECK(pitches()[1] == 76);
    CHECK(turnChords(notes, {6}, ChordTurn::Up) == 0);
}

TEST_CASE("one part in another's rhythm: its pitches where the other plays") {
    using namespace signalbox;
    auto note = [](double start, double length, int pitch, float velocity = 0.8f) {
        ClipNote n;
        n.start = start;
        n.length = length;
        n.pitch = pitch;
        n.velocity = velocity;
        return n;
    };
    // Two bars of held chords: C then F; a gap in the last beat.
    const std::vector<ClipNote> chords = {note(0, 4, 60), note(0, 4, 64), note(0, 4, 67), note(4, 3, 60), note(4, 3, 65), note(4, 3, 69)};
    // A one-bar rhythm: the beat, the and of two (two hits together), and four.
    const std::vector<ClipNote> rhythm = {note(0, 0.5, 36, 0.9f), note(1.5, 0.25, 36, 0.5f), note(1.5, 0.75, 42, 0.7f), note(3, 1.5, 38, 0.6f)};
    const auto out = notesInRhythm(chords, rhythm, 4.0, 8.0);
    REQUIRE(out.size() == 18);  // three places a bar, two bars, three pitches each
    CHECK(out[0].start == doctest::Approx(0.0));
    CHECK(out[0].pitch == 60);
    CHECK(out[0].velocity == doctest::Approx(0.9f));
    CHECK(out[3].start == doctest::Approx(1.5));
    CHECK(out[3].length == doctest::Approx(0.75));   // the longer of the two hits there
    CHECK(out[3].velocity == doctest::Approx(0.7f));  // and the louder
    CHECK(out[6].start == doctest::Approx(3.0));
    CHECK(out[6].length == doctest::Approx(1.5));
    CHECK(out[9].start == doctest::Approx(4.0));
    CHECK(out[10].pitch == 65);
    // In the gap at beat four of the second bar the F chord is played again, cut at the end.
    CHECK(out[15].start == doctest::Approx(7.0));
    CHECK(out[15].pitch == 60);
    CHECK(out[16].pitch == 65);
    CHECK(out[15].length == doctest::Approx(1.0));
    // Before the first note: what starts first.
    const auto late = notesInRhythm({note(2, 2, 72)}, {note(0, 1, 36)}, 4.0, 4.0);
    REQUIRE(late.size() == 1);
    CHECK(late[0].start == doctest::Approx(0.0));
    CHECK(late[0].pitch == 72);
    CHECK(notesInRhythm(chords, {}, 4.0, 8.0).empty());
    CHECK(notesInRhythm({}, rhythm, 4.0, 8.0).empty());
    CHECK(notesInRhythm(chords, rhythm, 0.0, 8.0).empty());
}

TEST_CASE("notes come into a range by octaves and keep their names") {
    using namespace signalbox;
    auto note = [](int pitch) {
        ClipNote n;
        n.length = 1.0;
        n.pitch = pitch;
        return n;
    };
    std::vector<ClipNote> notes = {note(36), note(48), note(26), note(55), note(100), note(28), note(43)};
    CHECK(foldNotes(notes, {}, 28, 43) == 4);
    const int expect[] = {36, 36, 38, 43, 40, 28, 43};
    for (size_t i = 0; i < notes.size(); ++i) CHECK(notes[i].pitch == expect[i]);
    CHECK(foldNotes(notes, {}, 28, 43) == 0);
    // Only the notes named.
    CHECK(foldNotes(notes, {0}, 60, 71) == 1);
    CHECK(notes[0].pitch == 60);
    CHECK(notes[1].pitch == 36);
    // Too narrow for every note name, or outside the MIDI range.
    CHECK(foldNotes(notes, {}, 60, 70) == -1);
    CHECK(foldNotes(notes, {}, -1, 40) == -1);
    CHECK(foldNotes(notes, {}, 120, 131) == -1);
}

TEST_CASE("open and close voicings spread a chord and gather it again") {
    using namespace signalbox;
    auto note = [](double start, int pitch) {
        ClipNote n;
        n.start = start;
        n.length = 1.0;
        n.pitch = pitch;
        return n;
    };
    // Cmaj7 close, a two-note chord, and a triad with its root doubled on top.
    std::vector<ClipNote> notes = {note(0, 60), note(0, 64), note(0, 67), note(0, 71), note(4, 60), note(4, 67),
                                   note(8, 60), note(8, 64), note(8, 67), note(8, 72)};
    auto pitches = [&] {
        std::vector<int> out;
        for (const auto& n : notes) out.push_back(n.pitch);
        return out;
    };
    CHECK(turnChords(notes, {}, ChordTurn::Open) == 2);
    // The G of Cmaj7 and the G under the doubled C drop an octave; two notes are not a chord to open.
    CHECK(pitches() == std::vector<int>{60, 64, 55, 71, 60, 67, 60, 64, 55, 72});
    CHECK(turnChords(notes, {}, ChordTurn::Close) == 1);
    // Gathered above each chord's lowest note, now a G: only the B has to come down. The doubled C would land on
    // the C that is there, so it stays.
    CHECK(pitches() == std::vector<int>{60, 64, 55, 59, 60, 67, 60, 64, 55, 72});
    // A chord spread over three octaves comes into one.
    std::vector<ClipNote> wide = {note(0, 48), note(0, 64), note(0, 79), note(0, 84)};
    CHECK(turnChords(wide, {}, ChordTurn::Close) == 3);
    CHECK(wide[1].pitch == 52);
    CHECK(wide[2].pitch == 55);
    CHECK(wide[3].pitch == 60);  // the doubled root, an octave above the lowest
}

TEST_CASE("smooth chord inversion keeps each chord close to the one before") {
    using namespace signalbox;
    auto note = [](double start, int pitch) {
        ClipNote n;
        n.start = start;
        n.length = 1.0;
        n.pitch = pitch;
        return n;
    };
    // C (C4 E4 G4), F in root position a fourth up, G a fifth up, then a single note.
    std::vector<ClipNote> notes = {note(0, 60), note(0, 64), note(0, 67), note(4, 65), note(4, 69), note(4, 72),
                                   note(8, 67), note(8, 71), note(8, 74), note(12, 84)};
    auto pitches = [&] {
        std::vector<int> out;
        for (const auto& n : notes) out.push_back(n.pitch);
        return out;
    };
    CHECK(turnChords(notes, {}, ChordTurn::Smooth) == 3);
    // The first chord's middle is 63.7: F's C comes down to C4. That chord's middle is 64.7: G's B and D come down.
    CHECK(pitches() == std::vector<int>{60, 64, 67, 65, 69, 60, 67, 59, 62, 84});
    // Close already: nothing moves.
    CHECK(turnChords(notes, {}, ChordTurn::Smooth) == 0);
    // A doubled root an octave apart stays apart, because its place is taken.
    std::vector<ClipNote> wide = {note(0, 60), note(0, 64), note(0, 67), note(4, 48), note(4, 60), note(4, 64), note(4, 67)};
    CHECK(turnChords(wide, {}, ChordTurn::Smooth) == 0);
}

TEST_CASE("the key is guessed from how long each note name sounds") {
    using namespace signalbox;
    auto note = [](double start, double length, int pitch) {
        ClipNote n;
        n.start = start;
        n.length = length;
        n.pitch = pitch;
        return n;
    };
    int root = -1;
    bool minor = false;
    // Up the C major scale with the triad held under it.
    std::vector<ClipNote> c = {note(0, 8, 48), note(0, 8, 52), note(0, 8, 55)};
    const int scale[] = {60, 62, 64, 65, 67, 69, 71, 72};
    for (int i = 0; i < 8; ++i) c.push_back(note(i, 1, scale[i]));
    REQUIRE(keyFromNotes(c, root, minor));
    CHECK(root == 0);
    CHECK_FALSE(minor);
    // The same notes resting on A, C and E: A minor.
    std::vector<ClipNote> a = {note(0, 8, 45), note(0, 8, 48), note(0, 8, 52)};
    for (int i = 0; i < 8; ++i) a.push_back(note(i, 1, scale[i]));
    REQUIRE(keyFromNotes(a, root, minor));
    CHECK(root == 9);
    CHECK(minor);
    // Every note a fourth higher: F major.
    for (auto& n : c) n.pitch += 5;
    REQUIRE(keyFromNotes(c, root, minor));
    CHECK(root == 5);
    CHECK_FALSE(minor);
    // Two note names say too little.
    CHECK_FALSE(keyFromNotes({note(0, 1, 60), note(1, 1, 67), note(2, 1, 72)}, root, minor));
    CHECK_FALSE(keyFromNotes({}, root, minor));
}

TEST_CASE("notes are fitted to the chord in force where each starts") {
    using namespace signalbox;
    auto note = [](double start, int pitch) {
        ClipNote n;
        n.start = start;
        n.length = 1.0;
        n.pitch = pitch;
        return n;
    };
    // On the clock: C from quarter 4, F over A from 8, no chord from 12.
    const std::vector<ChordPoint> chords = {{4.0, 0, "maj", -1}, {8.0, 5, "maj", 9}, {12.0, 0, "none", -1}};
    // The clip starts at quarter 2, so its notes are two quarters later on the clock.
    std::vector<ClipNote> notes = {note(0, 61), note(2, 62), note(3, 64), note(6, 64), note(7, 67), note(10, 61)};
    CHECK(fitNotesToChords(notes, {}, chords, 2.0) == 3);
    std::vector<int> pitches;
    for (const auto& n : notes) pitches.push_back(n.pitch);
    // Before the first chord: stays. D over C goes down to C; E is a tone. E and G over F go to F. Under no chord: stays.
    CHECK(pitches == std::vector<int>{61, 60, 64, 65, 65, 61});
    // Only the notes named, and nothing more to do the second time.
    std::vector<ClipNote> two = {note(2, 62), note(2, 66)};
    CHECK(fitNotesToChords(two, {1}, chords, 2.0) == 1);
    CHECK(two[0].pitch == 62);
    CHECK(two[1].pitch == 67);
    CHECK(fitNotesToChords(notes, {}, chords, 2.0) == 0);
    CHECK(fitNotesToChords(notes, {}, {}, 0.0) == 0);
}

TEST_CASE("a key offers a chord on each step of its scale") {
    using namespace signalbox;
    auto names = [](int root, const char* scale, bool sevenths) {
        std::string out;
        for (const auto& c : chordsOfKey(root, findScale(scale)->mask, sevenths)) out += chordName(c.root, c.type) + " ";
        return out;
    };
    CHECK(names(0, "major", false) == "C Dm Em F G Am Bdim ");
    CHECK(names(0, "major", true) == "Cmaj7 Dm7 Em7 Fmaj7 G7 Am7 Bm7b5 ");
    CHECK(names(9, "minor", false) == "Am Bdim C Dm Em F G ");
    CHECK(names(2, "dorian", false) == "Dm Em F G Am Bdim C ");
    // Harmonic minor: the third step is augmented and the fifth is major.
    CHECK(names(9, "harmonicMinor", false) == "Am Bdim Caug Dm E F G#dim ");
    // Scales that do not have seven notes offer none.
    CHECK(chordsOfKey(0, findScale("majorPentatonic")->mask).empty());
    CHECK(chordsOfKey(0, findScale("chromatic")->mask).empty());
    const auto steps = chordsOfKey(7, findScale("major")->mask);
    REQUIRE(steps.size() == 7);
    CHECK(steps[4].quarter == doctest::Approx(5.0));
    CHECK(steps[4].root == 2);
}

TEST_CASE("a song's form is read from text") {
    using namespace signalbox;
    std::vector<FormSection> sections;
    std::string error;
    REQUIRE_MESSAGE(parseSongForm("Intro 4 | Verse 8, Chorus x8\nVerse 2: 8 bars; Bridge | Chorus2 | Outro: 1 bar |", sections, error), error);
    const std::vector<FormSection> want = {{"Intro", 4}, {"Verse", 8}, {"Chorus", 8}, {"Verse 2", 8},
                                           {"Bridge", 8}, {"Chorus2", 8}, {"Outro", 1}};
    CHECK(sections == want);
    CHECK_FALSE(parseSongForm("  |  ", sections, error));
    CHECK_FALSE(parseSongForm("Verse 0", sections, error));
    CHECK_FALSE(parseSongForm("Verse 1000", sections, error));
    CHECK_FALSE(parseSongForm("8", sections, error));
    CHECK_FALSE(parseSongForm(std::string(61, 'a') + " 4", sections, error));
    CHECK_FALSE(error.empty());
}

TEST_CASE("arpeggiate plays each chord one note at a time and leaves single notes alone") {
    using namespace signalbox;
    auto note = [](double start, double length, int pitch, float velocity = 0.8f) {
        ClipNote n;
        n.start = start;
        n.length = length;
        n.pitch = pitch;
        n.velocity = velocity;
        return n;
    };
    // C major held for two quarters (the E a little late and louder), then a single D.
    std::vector<ClipNote> notes = {note(0.0, 2.0, 67), note(0.0, 2.0, 60), note(0.05, 1.95, 64, 0.5f), note(2.0, 1.0, 62)};
    auto up = notes;
    REQUIRE(arpeggiateNotes(up, {}, 0.5, ArpOrder::Up) == 1);
    REQUIRE(up.size() == 5);
    CHECK(up[0].pitch == 62);  // what stays comes first
    const int goingUp[] = {60, 64, 67, 60};
    for (int k = 0; k < 4; ++k) {
        CHECK(up[static_cast<size_t>(k + 1)].pitch == goingUp[k]);
        CHECK(up[static_cast<size_t>(k + 1)].start == doctest::Approx(0.5 * k));
        CHECK(up[static_cast<size_t>(k + 1)].length == doctest::Approx(0.5));
    }
    CHECK(up[2].velocity == doctest::Approx(0.5f));  // each note keeps its own loudness

    auto down = notes;
    REQUIRE(arpeggiateNotes(down, {}, 0.5, ArpOrder::Down) == 1);
    CHECK(down[1].pitch == 67);
    CHECK(down[2].pitch == 64);

    // Up and back does not repeat the top or the bottom; the last note is cut where the chord ends.
    auto both = notes;
    REQUIRE(arpeggiateNotes(both, {}, 0.375, ArpOrder::UpDown) == 1);
    REQUIRE(both.size() == 7);
    const int round[] = {60, 64, 67, 64, 60, 64};
    for (int k = 0; k < 6; ++k) CHECK(both[static_cast<size_t>(k + 1)].pitch == round[k]);
    CHECK(both[6].length == doctest::Approx(2.0 - 5 * 0.375));

    // Only chosen notes count: two of the chord's notes make a two-note figure and the third stays.
    auto some = notes;
    REQUIRE(arpeggiateNotes(some, {1, 2}, 1.0, ArpOrder::Up) == 1);
    REQUIRE(some.size() == 4);
    CHECK(some[0].pitch == 67);
    CHECK(some[2].pitch == 60);
    CHECK(some[3].pitch == 64);

    // Nothing to do: a step as long as the chord, a single note, a step of nothing.
    auto same = notes;
    CHECK(arpeggiateNotes(same, {}, 2.0, ArpOrder::Up) == 0);
    CHECK(arpeggiateNotes(same, {3}, 0.5, ArpOrder::Up) == 0);
    CHECK(arpeggiateNotes(same, {}, 0.0, ArpOrder::Up) == 0);
    CHECK(same.size() == 4);
}

TEST_CASE("stock progressions are written in the key, a bar a chord") {
    using namespace signalbox;
    const auto& list = progressions();
    REQUIRE(list.size() >= 8);
    CHECK(progressionText(list[0], 0, findScale("major")->mask) == "C | G | Am | F");
    CHECK(progressionText(list[0], 7, findScale("major")->mask) == "G | D | Em | C");
    CHECK(progressionText(list[4], 9, findScale("minor")->mask) == "Am | G | F | Em");
    CHECK(progressionText(list[5], 0, findScale("major")->mask) == "Dm7 | G7 | Cmaj7 | Am7");
    // Every one can be written in the major and the minor key and read back as chords.
    for (const auto& progression : list)
        for (const char* scale : {"major", "minor"}) {
            const std::string text = progressionText(progression, 2, findScale(scale)->mask);
            CAPTURE(text);
            REQUIRE(!text.empty());
            std::vector<ChordPoint> chords;
            double end = 0.0;
            std::string error;
            REQUIRE_MESSAGE(parseChordText(text, 0.0, 4.0, chords, end, error), error);
            CHECK(end == doctest::Approx(4.0 * static_cast<double>(progression.steps.size())));
        }
    // A scale without seven notes offers no chords, so no progression.
    CHECK(progressionText(list[0], 0, findScale("majorPentatonic")->mask).empty());
}

TEST_CASE("chords from a place on are spread out or pulled together") {
    using namespace signalbox;
    std::vector<ChordPoint> chords = {{0.0, 0, "maj", -1}, {4.0, 7, "maj", -1}, {8.0, 9, "min", -1}, {12.0, 5, "maj", -1}};
    auto slow = chords;
    CHECK(scaleChordTimes(slow, 4.0, 2.0) == 2);
    CHECK(slow[1].quarter == doctest::Approx(4.0));  // the chord at the place stays
    CHECK(slow[2].quarter == doctest::Approx(12.0));
    CHECK(slow[3].quarter == doctest::Approx(20.0));
    auto fast = chords;
    CHECK(scaleChordTimes(fast, 0.0, 0.5) == 3);
    CHECK(fast[1].quarter == doctest::Approx(2.0));
    CHECK(fast[3].quarter == doctest::Approx(6.0));
    CHECK(scaleChordTimes(fast, 0.0, 0.0) == 0);
    CHECK(scaleChordTimes(fast, 100.0, 2.0) == 0);
}

TEST_CASE("step bass: inversions where the bass line then moves by step") {
    using namespace signalbox;
    std::vector<ChordPoint> chords = {{0.0, 0, "maj", -1}, {4.0, 7, "maj", -1}, {8.0, 9, "min", -1}, {12.0, 5, "maj", -1}, {16.0, 0, "maj", -1}};
    auto walked = chords;
    CHECK(stepBass(walked, 0.0, 1e18) == 1);
    CHECK(walked[1].bass == 11);  // G/B between C and Am
    CHECK(walked[2].bass == -1);
    CHECK(walked[3].bass == -1);  // F to C: no inversion of F lies a step from both A and C
    CHECK(stepBass(walked, 0.0, 1e18) == 0);  // nothing more to do
    // Only inside the stretch.
    auto later = chords;
    CHECK(stepBass(later, 8.0, 1e18) == 0);
    // C Em F: the fifth of Em, B, is a step from C but not from F, so it stays.
    std::vector<ChordPoint> other = {{0.0, 0, "maj", -1}, {4.0, 4, "min", -1}, {8.0, 5, "maj", -1}};
    CHECK(stepBass(other, 0.0, 1e18) == 0);
    // F C Dm: C/E joins F and D.
    std::vector<ChordPoint> third = {{0.0, 5, "maj", -1}, {4.0, 0, "maj", -1}, {8.0, 2, "min", -1}};
    CHECK(stepBass(third, 0.0, 1e18) == 1);
    CHECK(third[1].bass == 4);
    // The roots back, and a chord with a bass note of its own is not touched by the walk.
    CHECK(stepBass(walked, 0.0, 1e18, true) == 1);
    CHECK(walked[1].bass == -1);
    std::vector<ChordPoint> own = {{0.0, 0, "maj", -1}, {4.0, 7, "maj", 2}, {8.0, 9, "min", -1}};
    CHECK(stepBass(own, 0.0, 1e18) == 0);
    CHECK(own[1].bass == 2);
}

TEST_CASE("repeat chords: a stretch of the chord lane again and again") {
    using namespace signalbox;
    // C and G in the first two bars, an old F in bar four, an Am that starts the next section at bar five.
    std::vector<ChordPoint> chords = {{0.0, 0, "maj", -1}, {4.0, 7, "maj", -1}, {12.0, 5, "maj", -1}, {16.0, 9, "min", -1}};
    auto all = chords;
    CHECK(repeatChords(all, 0.0, 8.0, 16.0) == 2);
    REQUIRE(all.size() == 5);  // C G C G, and the Am where it was
    CHECK(all[2].quarter == doctest::Approx(8.0));
    CHECK(all[2].root == 0);
    CHECK(all[3].quarter == doctest::Approx(12.0));
    CHECK(all[3].root == 7);
    CHECK(all[4].root == 9);

    // Up to a place inside the old F: the last pass is cut short and the F comes back there.
    auto cut = chords;
    CHECK(repeatChords(cut, 0.0, 8.0, 14.0) == 2);
    REQUIRE(cut.size() == 6);
    CHECK(cut[3].root == 7);
    CHECK(cut[4].quarter == doctest::Approx(14.0));
    CHECK(cut[4].root == 5);

    // A stretch that starts inside a chord opens each pass with that chord.
    auto inside = chords;
    CHECK(repeatChords(inside, 2.0, 6.0, 12.0) == 3);  // C at 6, G at 8, C at 10
    CHECK(inside[2].quarter == doctest::Approx(6.0));
    CHECK(inside[2].root == 0);
    CHECK(inside[3].quarter == doctest::Approx(8.0));
    CHECK(inside[3].root == 7);
    CHECK(inside[4].quarter == doctest::Approx(10.0));
    CHECK(inside[5].quarter == doctest::Approx(12.0));  // the F, untouched

    auto none = chords;
    CHECK(repeatChords(none, 0.0, 8.0, 8.0) == 0);
    CHECK(repeatChords(none, 8.0, 8.0, 16.0) == 0);
    CHECK(none == chords);
    std::vector<ChordPoint> empty;
    CHECK(repeatChords(empty, 0.0, 4.0, 16.0) == 0);
}

TEST_CASE("chord swaps and a lead into the next chord") {
    using namespace signalbox;
    const auto names = [](const ChordPoint& c) {
        std::vector<std::string> out;
        for (const auto& s : chordSwaps(c)) out.push_back(chordName(s.root, s.type));
        return out;
    };
    const auto holds = [](const std::vector<std::string>& all, const std::string& name) {
        return std::find(all.begin(), all.end(), name) != all.end();
    };
    const auto c = names({0.0, 0, "maj", -1});
    CHECK(c[0] == "Am");  // the relative minor first
    CHECK(holds(c, "Cm"));
    CHECK(holds(c, "Csus4"));
    CHECK(holds(c, "Cmaj7"));
    CHECK(holds(c, "C7"));
    CHECK_FALSE(holds(c, "C"));  // never the chord itself
    const auto am7 = names({0.0, 9, "m7", -1});
    CHECK(am7[0] == "Cmaj7");
    CHECK(holds(am7, "Am9"));
    CHECK(holds(am7, "Am"));
    const auto g7 = names({0.0, 7, "7", -1});
    CHECK(g7[0] == "C#7");  // a tritone away
    CHECK(holds(g7, "G7sus4"));
    CHECK(holds(g7, "G"));
    CHECK_FALSE(holds(g7, "Em"));  // a dominant has no relative
    CHECK(holds(names({0.0, 11, "dim", -1}), "Bm7b5"));
    CHECK(names({0.0, 0, "none", -1}).empty());
    for (const auto& def : kChords)  // every swap is a chord that exists, and none repeats
        for (int root = 0; root < 12; ++root) {
            const auto all = chordSwaps({0.0, root, def.id, -1});
            for (size_t i = 0; i < all.size(); ++i) {
                CHECK(findChord(all[i].type) != nullptr);
                CHECK_FALSE((all[i].root == root && all[i].type == def.id));
                for (size_t k = 0; k < i; ++k) CHECK_FALSE((all[k].root == all[i].root && all[k].type == all[i].type));
            }
        }

    std::vector<ChordPoint> chords = {{0.0, 0, "maj", -1}, {4.0, 9, "min", -1}, {8.0, 7, "7", -1}, {8.5, 0, "maj", -1}, {12.0, 0, "none", -1}};
    CHECK(leadIntoNext(chords, 0) == 1);  // E7 half way to Am
    CHECK(chords.size() == 6);
    CHECK(chords[1].quarter == doctest::Approx(2.0));
    CHECK(chordName(chords[1].root, chords[1].type) == "E7");
    CHECK(leadIntoNext(chords, 3) == -1);  // under a quarter of room
    CHECK(leadIntoNext(chords, 4) == -1);  // nothing leads into no chord
    CHECK(leadIntoNext(chords, 5) == -1);  // the last chord
    std::vector<ChordPoint> already = {{0.0, 7, "7", -1}, {4.0, 0, "maj", -1}};
    CHECK(leadIntoNext(already, 0) == -1);  // G7 already leads into C
    already[0].type = "13";
    CHECK(leadIntoNext(already, 0) == -1);  // and so does G13
}

TEST_CASE("echo: each note comes again softer, stops at the end and skips a taken place") {
    using namespace signalbox;
    auto note = [](double start, int pitch, float velocity) {
        ClipNote n;
        n.start = start;
        n.length = 0.25;
        n.pitch = pitch;
        n.velocity = velocity;
        return n;
    };
    std::vector<ClipNote> notes = {note(0.0, 60, 0.8f), note(1.0, 60, 0.8f), note(3.0, 64, 1.0f)};
    // Halves apart, three times, half as loud each time, in a clip of four quarters.
    CHECK(echoNotes(notes, {}, 0.5, 3, 0.5, 4.0) == 5);
    REQUIRE(notes.size() == 8);
    // The first note: 0.5 and 1.5; its echo at 1.0 is where the second note already is.
    CHECK(notes[3].start == doctest::Approx(0.5));
    CHECK(notes[3].velocity == doctest::Approx(0.4));
    CHECK(notes[4].start == doctest::Approx(1.5));
    CHECK(notes[4].velocity == doctest::Approx(0.1));
    // The second note: 1.5 is taken by now, so 2.0 and 2.5.
    CHECK(notes[5].start == doctest::Approx(2.0));
    CHECK(notes[6].start == doctest::Approx(2.5));
    // The last note has room for one echo before the end.
    CHECK(notes[7].pitch == 64);
    CHECK(notes[7].start == doctest::Approx(3.5));
    CHECK(notes[7].length == doctest::Approx(0.25));
    // Only the chosen notes, and nothing for a step or count that makes no sense.
    std::vector<ClipNote> one = {note(0.0, 60, 0.8f), note(0.0, 67, 0.8f)};
    CHECK(echoNotes(one, {1}, 1.0, 2, 0.6) == 2);
    CHECK(one[2].pitch == 67);
    CHECK(echoNotes(one, {}, 0.0, 2, 0.6) == 0);
    CHECK(echoNotes(one, {}, 1.0, 0, 0.6) == 0);
}

TEST_CASE("thin: every other place goes with its chord, or only the notes on the beat stay") {
    using namespace signalbox;
    auto note = [](double start, int pitch) {
        ClipNote n;
        n.start = start;
        n.length = 0.25;
        n.pitch = pitch;
        return n;
    };
    // Eighths, the second one a chord played a hair apart, out of order in the list.
    std::vector<ClipNote> notes = {note(1.0, 60), note(0.0, 60), note(0.5, 64), note(0.505, 67), note(1.5, 62)};
    CHECK(thinNotes(notes, {}, NoteThin::EveryOther) == 3);
    REQUIRE(notes.size() == 2);
    CHECK(notes[0].start == doctest::Approx(1.0));
    CHECK(notes[1].start == doctest::Approx(0.0));

    // On the beat: the clip's notes start half a quarter into the clock, so 0.5 and 1.5 are the beats.
    std::vector<ClipNote> hats = {note(0.0, 42), note(0.5, 42), note(1.0, 42), note(1.52, 42), note(2.25, 42)};
    CHECK(thinNotes(hats, {}, NoteThin::OnBeats, 0.5) == 3);
    REQUIRE(hats.size() == 2);
    CHECK(hats[0].start == doctest::Approx(0.5));
    CHECK(hats[1].start == doctest::Approx(1.52));
    // Only the chosen notes are counted and thinned.
    std::vector<ClipNote> some = {note(0.0, 60), note(1.0, 60), note(2.0, 60), note(3.0, 60)};
    CHECK(thinNotes(some, {1, 2, 3}, NoteThin::EveryOther) == 1);
    REQUIRE(some.size() == 3);
    CHECK(some[2].start == doctest::Approx(3.0));
    CHECK(thinNotes(some, {0}, NoteThin::EveryOther) == 0);
}

TEST_CASE("velocity accents lift the notes on the beat and soften the rest") {
    using namespace signalbox;
    auto note = [](double start) {
        ClipNote n;
        n.start = start;
        n.length = 0.25;
        n.pitch = 42;
        n.velocity = 0.6f;
        return n;
    };
    std::vector<ClipNote> notes = {note(0.0), note(0.5), note(1.01), note(1.5), note(4.0)};
    VelocityChange beats;
    beats.accent = 0.2;
    CHECK(changeNoteVelocities(notes, {}, beats) == 5);
    CHECK(notes[0].velocity == doctest::Approx(0.8));
    CHECK(notes[1].velocity == doctest::Approx(0.5));
    CHECK(notes[2].velocity == doctest::Approx(0.8));
    CHECK(notes[3].velocity == doctest::Approx(0.5));
    // Every four quarters, with the notes' zero one quarter into the bar: only 3.0 would be a downbeat.
    std::vector<ClipNote> bars = {note(0.0), note(3.0), note(4.0)};
    VelocityChange bar;
    bar.accent = 0.2;
    bar.accentEvery = 4.0;
    bar.accentOffset = 1.0;
    changeNoteVelocities(bars, {}, bar);
    CHECK(bars[0].velocity == doctest::Approx(0.5));
    CHECK(bars[1].velocity == doctest::Approx(0.8));
    CHECK(bars[2].velocity == doctest::Approx(0.5));
}

TEST_CASE("rotate: notes move round the clip and come in at the other end") {
    using namespace signalbox;
    auto note = [](double start, double length, int pitch) {
        ClipNote n;
        n.start = start;
        n.length = length;
        n.pitch = pitch;
        return n;
    };
    std::vector<ClipNote> notes = {note(0.0, 0.5, 36), note(1.0, 0.5, 38), note(3.5, 0.5, 42)};
    CHECK(rotateNotes(notes, {}, 0.5, 4.0) == 3);
    CHECK(notes[0].start == doctest::Approx(0.5));
    CHECK(notes[1].start == doctest::Approx(1.5));
    CHECK(notes[2].start == doctest::Approx(0.0));
    CHECK(rotateNotes(notes, {}, -0.5, 4.0) == 3);
    CHECK(notes[0].start == doctest::Approx(0.0));
    CHECK(notes[2].start == doctest::Approx(3.5));
    // A long note that lands near the end is cut there; a full turn moves nothing.
    std::vector<ClipNote> held = {note(0.0, 2.0, 60)};
    CHECK(rotateNotes(held, {}, 3.0, 4.0) == 1);
    CHECK(held[0].start == doctest::Approx(3.0));
    CHECK(held[0].length == doctest::Approx(1.0));
    CHECK(rotateNotes(held, {}, 4.0, 4.0) == 0);
    CHECK(rotateNotes(held, {}, 1.0, 0.0) == 0);
    // Only the chosen notes.
    std::vector<ClipNote> two = {note(0.0, 0.5, 36), note(1.0, 0.5, 38)};
    CHECK(rotateNotes(two, {1}, 1.0, 4.0) == 1);
    CHECK(two[0].start == doctest::Approx(0.0));
    CHECK(two[1].start == doctest::Approx(2.0));
}

TEST_CASE("chords are made richer or plainer, by the key when there is one") {
    using namespace signalbox;
    auto chord = [](double quarter, int root, const char* type, int bass = -1) {
        ChordPoint c;
        c.quarter = quarter;
        c.root = root;
        c.type = type;
        c.bass = bass;
        return c;
    };
    const uint16_t major = findScale("major")->mask;
    // C, G/B, Em, Bdim, Fsus4 and a rest, in C major.
    std::vector<ChordPoint> chords = {chord(0, 0, "maj"), chord(4, 7, "maj", 11), chord(8, 4, "min"),
                                      chord(12, 11, "dim"), chord(16, 5, "sus4"), chord(20, 0, "none")};
    CHECK(colourChords(chords, 0.0, 1e18, 1, 0, major) == 4);
    CHECK(chords[0].type == "maj7");
    CHECK(chords[1].type == "7");
    CHECK(chords[1].bass == 11);
    CHECK(chords[2].type == "m7");
    CHECK(chords[3].type == "m7b5");
    CHECK(chords[4].type == "sus4");
    CHECK(chords[5].type == "none");
    // Ninths: E minor's ninth is outside C major, so it stays a seventh.
    CHECK(colourChords(chords, 0.0, 1e18, 2, 0, major) == 2);
    CHECK(chords[0].type == "maj9");
    CHECK(chords[1].type == "9");
    CHECK(chords[2].type == "m7");
    // Back to triads, only from the second chord to the fourth.
    CHECK(colourChords(chords, 4.0, 12.0, 0, 0, major) == 2);
    CHECK(chords[0].type == "maj9");
    CHECK(chords[1].type == "maj");
    CHECK(chords[2].type == "min");
    CHECK(chords[3].type == "m7b5");
    // Without a key a major chord takes a major seventh and a seventh chord keeps its kind.
    std::vector<ChordPoint> free = {chord(0, 7, "maj"), chord(4, 7, "7"), chord(8, 9, "min")};
    CHECK(colourChords(free, 0.0, 1e18, 2) == 3);
    CHECK(free[0].type == "maj9");
    CHECK(free[1].type == "9");
    CHECK(free[2].type == "m9");
}

TEST_CASE("chord numerals: a chord's place in its key") {
    using namespace signalbox;
    const uint16_t major = findScale("major")->mask, minor = findScale("minor")->mask;
    auto numeral = [&](int root, const char* type, int keyRoot, uint16_t mask) { return chordNumeral(ChordPoint{0.0, root, type, -1}, keyRoot, mask); };
    CHECK(numeral(0, "maj", 0, major) == "I");
    CHECK(numeral(7, "7", 0, major) == "V7");
    CHECK(numeral(9, "min", 0, major) == "vi");
    CHECK(numeral(2, "m9", 0, major) == "ii9");
    CHECK(numeral(5, "maj7", 0, major) == "IVmaj7");
    CHECK(numeral(11, "dim", 0, major) == "vii\xC2\xB0");
    CHECK(numeral(11, "m7b5", 0, major) == "vii\xC3\xB8" "7");
    CHECK(numeral(10, "maj", 0, major) == "bVII");
    CHECK(numeral(6, "dim7", 0, major) == "bv\xC2\xB0" "7");
    CHECK(numeral(4, "aug", 0, major) == "III+");
    CHECK(numeral(7, "sus4", 0, major) == "Vsus4");
    // The key's own steps: in A minor, C is III and E major is V.
    CHECK(numeral(0, "maj", 9, minor) == "III");
    CHECK(numeral(9, "m7", 9, minor) == "i7");
    CHECK(numeral(4, "maj", 9, minor) == "V");
    CHECK(numeral(10, "maj", 9, minor) == "bII");
    // Another key root, a scale without seven notes (counted as major), no chord.
    CHECK(numeral(9, "7", 2, major) == "V7");
    CHECK(numeral(7, "min", 0, findScale("minorPentatonic") ? findScale("minorPentatonic")->mask : uint16_t{0x4A9}) == "v");
    CHECK(numeral(0, "none", 0, major).empty());
    // In the key or not, the bass note of a slash chord included.
    bool in = false;
    chordNumeral(ChordPoint{0.0, 7, "7", -1}, 0, major, &in);
    CHECK(in);
    chordNumeral(ChordPoint{0.0, 2, "7", -1}, 0, major, &in);  // D7 has an F sharp
    CHECK(!in);
    chordNumeral(ChordPoint{0.0, 0, "maj", 10}, 0, major, &in);  // C over B flat
    CHECK(!in);
}

TEST_CASE("chords by the bar: a chart from parts playing together") {
    using namespace signalbox;
    auto note = [](double start, double length, int pitch) {
        ClipNote n;
        n.start = start;
        n.length = length;
        n.pitch = pitch;
        return n;
    };
    std::vector<ClipNote> notes;
    // Bar 1: a C major pad over a bass that walks C, E, G, A: the passing A writes no chord of its own.
    for (int p : {60, 64, 67}) notes.push_back(note(0.0, 4.0, p));
    for (int k = 0; k < 4; ++k) notes.push_back(note(k, 1.0, std::vector<int>{36, 40, 43, 45}[static_cast<size_t>(k)]));
    // Bar 2: two beats of F, two of G7.
    for (int p : {41, 60, 65, 69}) notes.push_back(note(4.0, 2.0, p));
    for (int p : {43, 59, 62, 65}) notes.push_back(note(6.0, 2.0, p));
    // Bar 3: only two note names, so the chord before it stands. Bar 4: A minor seventh.
    notes.push_back(note(8.0, 4.0, 43));
    notes.push_back(note(8.0, 4.0, 50));
    for (int p : {45, 60, 64, 67}) notes.push_back(note(12.0, 4.0, p));
    // Bar 5: C again after A minor, bar 6 the same chord: written once.
    for (int p : {48, 64, 67}) notes.push_back(note(16.0, 8.0, p));

    const auto chart = chordsByBar(notes, {0.0, 4.0, 8.0, 12.0, 16.0, 20.0, 24.0});
    REQUIRE(chart.size() == 5);
    CHECK(chart[0] == ChordPoint{0.0, 0, "maj", -1});
    CHECK(chart[1] == ChordPoint{4.0, 5, "maj", -1});
    CHECK(chart[2] == ChordPoint{6.0, 7, "7", -1});
    CHECK(chart[3] == ChordPoint{12.0, 9, "m7", -1});
    CHECK(chart[4] == ChordPoint{16.0, 0, "maj", -1});
    CHECK(chordsByBar(notes, {}).empty());
    CHECK(chordsByBar({}, {0.0, 4.0}).empty());
}

TEST_CASE("pushed chords: each change an eighth early, and back on the beat") {
    using namespace signalbox;
    std::vector<ChordPoint> chords = {{0.0, 0, "maj", -1}, {4.0, 5, "maj", -1}, {8.0, 7, "maj", -1}, {10.0, 9, "min", -1}};
    CHECK(pushChords(chords, -1.0, 1e18, 0.5) == 3);  // the chord at the very start has nowhere to go
    CHECK(chords[0].quarter == doctest::Approx(0.0));
    CHECK(chords[1].quarter == doctest::Approx(3.5));
    CHECK(chords[2].quarter == doctest::Approx(7.5));
    CHECK(chords[3].quarter == doctest::Approx(9.5));
    CHECK(pushChords(chords, -1.0, 1e18, 0.5) == 0);  // already off the beat
    CHECK(pushChords(chords, 7.5, 1e18, 0.0) == 1);   // from the third chord on: only the fourth goes back
    CHECK(chords[2].quarter == doctest::Approx(7.5));
    CHECK(chords[3].quarter == doctest::Approx(10.0));
    CHECK(pushChords(chords, -1.0, 1e18, 0.0) == 2);
    CHECK(chords[1].quarter == doctest::Approx(4.0));
    CHECK(chords[2].quarter == doctest::Approx(8.0));
    // A stretch, a sixteenth, and a chord that would land on the one before it.
    std::vector<ChordPoint> close = {{0.0, 0, "maj", -1}, {3.5, 5, "maj", -1}, {4.0, 7, "maj", -1}, {8.0, 0, "maj", -1}};
    CHECK(pushChords(close, 0.0, 8.0, 0.5) == 0);
    CHECK(pushChords(close, 0.0, 9.0, 0.25) == 2);
    CHECK(close[2].quarter == doctest::Approx(3.75));
    CHECK(close[3].quarter == doctest::Approx(7.75));
}

TEST_CASE("thin to every other bar, counted from where the clip starts") {
    using namespace signalbox;
    auto note = [](double start, int pitch) {
        ClipNote n;
        n.start = start;
        n.length = 0.5;
        n.pitch = pitch;
        return n;
    };
    // A note a quarter, four bars of 4/4; the note just before bar 3 leads into it.
    std::vector<ClipNote> line;
    for (int k = 0; k < 16; ++k) line.push_back(note(k == 8 ? 7.97 : k, 60 + k));
    auto odd = line, even = line;
    CHECK(thinNotes(odd, {}, NoteThin::OddBars) == 8);
    REQUIRE(odd.size() == 8);
    CHECK(odd[3].start == doctest::Approx(3.0));
    CHECK(odd[4].start == doctest::Approx(7.97));
    CHECK(thinNotes(even, {}, NoteThin::EvenBars) == 8);
    REQUIRE(even.size() == 8);
    CHECK(even[0].start == doctest::Approx(4.0));
    CHECK(even[4].start == doctest::Approx(12.0));
    // Bars of three, and a clip whose shown part starts two quarters into its notes.
    auto waltz = line;
    CHECK(thinNotes(waltz, {}, NoteThin::OddBars, 0.0, 3.0) == 7);  // bars 2, 4 and 6: quarters 3 to 5, 9 to 11 and 15
    auto shifted = line;
    CHECK(thinNotes(shifted, {}, NoteThin::EvenBars, -2.0) == 8);
    CHECK(shifted[2].start == doctest::Approx(6.0));  // the two hidden notes before the clip's start come first
    // Only the chosen notes.
    auto some = line;
    CHECK(thinNotes(some, {4, 5}, NoteThin::OddBars) == 2);
    CHECK(some.size() == 14);
}
