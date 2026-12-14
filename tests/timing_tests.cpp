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
