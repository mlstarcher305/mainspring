// SPDX-License-Identifier: AGPL-3.0-or-later
// MIDI clock out and in, and following an external clock (Ableton Link's
// role), run offline through the engine.
#include <doctest/doctest.h>

#include <cmath>
#include <vector>

#include "signalbox/Engine.h"
#include "signalbox/Session.h"
#include "signalbox/Sync.h"

using namespace signalbox;

namespace {

constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

struct Rig {
    Engine e;
    std::vector<float> l = std::vector<float>(kBlock), r = std::vector<float>(kBlock);
    int64_t frames = 0;
    explicit Rig(double bpm = 120.0) {
        e.addClock("A", Clock(kRate, bpm, Meter{4, 4}));
        e.prepare(kRate, kBlock, 2);
    }
    // Runs `n` blocks; `in` gives the MIDI input of each block.
    template <typename In>
    void run(int n, In in, std::vector<std::pair<int64_t, MidiEvent>>* out = nullptr) {
        float* o[2] = {l.data(), r.data()};
        for (int b = 0; b < n; ++b) {
            std::vector<MidiEvent> midi = in(frames);
            e.process(nullptr, 0, o, 2, kBlock, midi);
            if (out)
                for (const auto& m : e.syncOutput()) out->push_back({frames + m.offset, m});
            frames += kBlock;
        }
    }
    void run(int n, std::vector<std::pair<int64_t, MidiEvent>>* out = nullptr) {
        run(n, [](int64_t) { return std::vector<MidiEvent>{}; }, out);
    }
};

// MIDI clock ticks a sender at `bpm` puts in the block starting at `frame`,
// with transport bytes queued for given sample times.
struct Sender {
    double bpm;
    double startAt;  // sample of tick 0
    std::vector<std::pair<int64_t, uint8_t>> extra;
    std::vector<MidiEvent> block(int64_t frame) const {
        std::vector<MidiEvent> v;
        for (const auto& [at, st] : extra)
            if (at >= frame && at < frame + kBlock) v.push_back({static_cast<int>(at - frame), st, 0, 0});
        const double step = 60.0 * kRate / (bpm * 24.0);
        for (int64_t k = static_cast<int64_t>(std::ceil((static_cast<double>(frame) - startAt) / step)); ; ++k) {
            if (k < 0) continue;
            const double s = startAt + k * step;
            if (s >= static_cast<double>(frame + kBlock)) break;
            v.push_back({static_cast<int>(std::floor(s) - frame), midisync::kTick, 0, 0});
        }
        std::sort(v.begin(), v.end(), [](const MidiEvent& a, const MidiEvent& b) { return a.offset < b.offset; });
        return v;
    }
};

}  // namespace

TEST_SUITE("sync") {
    TEST_CASE("MIDI clock out: Start, then a tick every 1/24 quarter on the exact sample, then Stop") {
        Rig rig(120.0);  // a quarter is 24000 samples, a tick 1000
        rig.e.setMidiClockOut(0);
        std::vector<std::pair<int64_t, MidiEvent>> out;
        rig.run(4, &out);
        CHECK(out.empty());  // nothing while stopped
        rig.e.play();
        const int64_t playAt = rig.frames;
        rig.run(static_cast<int>(kRate / kBlock), &out);  // about a second
        REQUIRE(out.size() > 3);
        CHECK(out[0].second.status == midisync::kSongPosition);
        CHECK(out[1].second.status == midisync::kStart);
        std::vector<int64_t> ticks;
        for (const auto& [at, m] : out)
            if (m.status == midisync::kTick) ticks.push_back(at - playAt);
        REQUIRE(ticks.size() >= 47);
        for (size_t i = 0; i < ticks.size(); ++i) CHECK(ticks[i] == static_cast<int64_t>(i) * 1000);
        out.clear();
        rig.e.stop();
        rig.run(2, &out);
        REQUIRE(out.size() == 1);
        CHECK(out[0].second.status == midisync::kStop);
    }

    TEST_CASE("MIDI clock out: a jump sends Stop, the new position and Continue") {
        Rig rig(120.0);
        rig.e.setMidiClockOut(0);
        rig.e.play();
        rig.run(10);
        std::vector<std::pair<int64_t, MidiEvent>> out;
        rig.e.locate(static_cast<int64_t>(8 * 24000));  // quarter 8 = sixteenth 32
        rig.run(1, &out);
        REQUIRE(out.size() >= 3);
        CHECK(out[0].second.status == midisync::kStop);
        CHECK(out[1].second.status == midisync::kSongPosition);
        CHECK(out[1].second.data1 == 32);
        CHECK(out[2].second.status == midisync::kContinue);
    }

    TEST_CASE("MIDI clock in: follows the sender's tempo and stays in phase") {
        Rig rig(120.0);
        rig.e.setMidiClockIn(0);
        Sender s{131.0, 10000.5, {{9000, midisync::kStart}}};
        rig.run(static_cast<int>(12 * kRate / kBlock), [&](int64_t f) { return s.block(f); });
        CHECK(rig.e.isPlaying());
        CHECK(rig.e.midiClockInBpm() == doctest::Approx(131.0).epsilon(0.002));
        // Where the sender is now, in quarters since its tick 0.
        const double senderQ = (static_cast<double>(rig.frames) - s.startAt) * 131.0 / (60.0 * kRate);
        const double ours = rig.e.clockQuarter(0);
        INFO("sender " << senderQ << " ours " << ours);
        CHECK(std::abs(ours - senderQ) < 0.02);  // within 10 ms
        // Stop pauses where it is; Continue picks up.
        const double before = rig.e.clockQuarter(0);
        s.extra = {{rig.frames + 100, midisync::kStop}};
        rig.run(2, [&](int64_t f) { return s.block(f); });
        CHECK_FALSE(rig.e.isPlaying());
        CHECK(rig.e.clockQuarter(0) >= before);
    }

    TEST_CASE("following an external clock locks tempo and phase modulo the quantum") {
        struct Fake final : ExternalClock {
            double bpm = 97.0;
            double beat = 2.6;  // where the source is at the next block
            ExternalTime read(int numFrames, double sr) override {
                ExternalTime t;
                t.valid = true;
                t.bpm = bpm;
                t.beat = beat;
                t.quantum = 4.0;
                beat += numFrames * bpm / (60.0 * sr);
                return t;
            }
        } src;
        Rig rig(120.0);
        rig.e.setExternalClock(&src, 0);
        rig.e.play();
        rig.run(static_cast<int>(4 * kRate / kBlock));
        const double phaseErr = std::fmod(rig.e.clockQuarter(0) - src.beat + 400.0, 4.0);
        INFO("phase error " << phaseErr);
        CHECK((phaseErr < 0.005 || phaseErr > 3.995));
        CHECK(rig.e.clockBpm(0) == doctest::Approx(97.0).epsilon(0.002));
        rig.e.setExternalClock(nullptr, -1);
    }

    TEST_CASE("sync settings survive opening another project") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        const std::string clock = s.state().clocks[0].id;
        REQUIRE(s.setMidiClockOut(clock));
        CHECK_FALSE(s.setMidiClockIn("nope"));
        s.newProject();
        CHECK(s.syncInfo().midiClockOut == clock);
        std::vector<float> l(kBlock), r(kBlock);
        float* o[2] = {l.data(), r.data()};
        s.play();
        for (int i = 0; i < 4; ++i) s.process(nullptr, 0, o, 2, kBlock);
        CHECK(s.syncOutput().size() >= 1);
    }
}
