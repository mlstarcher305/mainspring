// SPDX-License-Identifier: AGPL-3.0-or-later
// MIDI clock out and in, and following an external clock (Ableton Link's
// role), run offline through the engine.
#include <doctest/doctest.h>

#include <tuple>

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

    TEST_CASE("MIDI timecode: quarter frames spell the time on the right samples, full frames mark starts and jumps") {
        CHECK(timecodeOfFrame(0, 25) == Timecode{0, 0, 0, 0});
        CHECK(timecodeOfFrame(25 * 3661 + 7, 25) == Timecode{1, 1, 1, 7});
        CHECK(timecodeOfFrame(int64_t{30} * 86400 + 30, 30) == Timecode{0, 0, 1, 0});  // hours wrap at 24

        Rig rig;
        rig.e.setTimecodeOut(25, 3600.0);  // the timeline starts at 01:00:00:00
        std::vector<std::pair<int64_t, MidiEvent>> out;
        // Stopped: one full frame says where the playhead is, and nothing more while it stands.
        rig.run(4, &out);
        REQUIRE(out.size() == 2);
        uint8_t bytes[10];
        MidiTimecodeOut::fullFrameBytes(out[0].second, out[1].second, bytes);
        const uint8_t atOneHour[10] = {0xF0, 0x7F, 0x7F, 0x01, 0x01, (1 << 5) | 1, 0, 0, 0, 0xF7};  // rate code 1 = 25 fps
        CHECK(std::equal(bytes, bytes + 10, atOneHour));

        out.clear();
        rig.e.play();
        rig.frames = 0;
        const int blocks = static_cast<int>(2.0 * kRate / kBlock);  // two seconds
        rig.run(blocks, &out);
        // A full frame at the start, then 100 quarter frames a second, evenly spaced.
        REQUIRE(out.size() > 10);
        CHECK(out[0].second.status == 0xF0);
        CHECK(out[1].second.status == 0xF7);
        std::vector<std::pair<int64_t, uint8_t>> qf;
        for (const auto& [at, m] : out)
            if (m.status == 0xF1) qf.push_back({at, m.data1});
        CHECK(static_cast<int>(qf.size()) >= 198);
        CHECK(static_cast<int>(qf.size()) <= 200);
        const double spacing = kRate / 100.0;
        for (size_t i = 1; i < qf.size(); ++i) CHECK(std::abs(static_cast<double>(qf[i].first - qf[i - 1].first) - spacing) <= 1.0);
        // Pieces count 0..7 round and round; eight of them spell the frame at which piece 0 was sent.
        for (size_t i = 0; i < qf.size(); ++i) CHECK((qf[i].second >> 4) == static_cast<int>(i % 8));
        auto spell = [&](size_t first) {
            int n[8];
            for (int k = 0; k < 8; ++k) n[k] = qf[first + static_cast<size_t>(k)].second & 0x0F;
            return std::tuple{((n[7] & 1) << 4) | n[6], (n[5] << 4) | n[4], (n[3] << 4) | n[2], (n[1] << 4) | n[0], n[7] >> 1};
        };
        CHECK(spell(0) == std::tuple{1, 0, 0, 0, 1});     // 01:00:00:00 at 25 fps
        CHECK(spell(8) == std::tuple{1, 0, 0, 2, 1});     // two frames on
        CHECK(spell(104) == std::tuple{1, 0, 1, 1, 1});   // 104 quarter frames = 26 frames = 1 s and 1 frame
        CHECK(qf[104].first == static_cast<int64_t>(std::llround(1.04 * kRate)));

        // A jump while playing sends a full frame for the new place.
        out.clear();
        rig.e.locate(static_cast<int64_t>(10.0 * kRate));
        rig.run(2, &out);
        REQUIRE(out.size() >= 2);
        size_t f = 0;
        while (f + 1 < out.size() && out[f].second.status != 0xF0) ++f;
        REQUIRE(out[f].second.status == 0xF0);
        CHECK(out[f + 1].second.data1 == 10);  // seconds
        // Off: nothing more is sent.
        rig.e.setTimecodeOut(0, 0.0);
        out.clear();
        rig.run(4, &out);
        CHECK(out.empty());
    }

    TEST_CASE("timecode seconds: plain rates and drop frame") {
        CHECK(timecodeSeconds({1, 0, 0, 12}, 0) == doctest::Approx(3600.5));
        CHECK(timecodeSeconds({0, 0, 1, 5}, 1) == doctest::Approx(1.2));
        CHECK(timecodeSeconds({0, 0, 2, 15}, 3) == doctest::Approx(2.5));
        // Drop frame keeps up with the clock: 00:10:00;00 is frame 17982, which is 599.9994 s,
        // and one hour of timecode is one hour of time to within 4 ms.
        CHECK(timecodeSeconds({0, 1, 0, 2}, 2) == doctest::Approx(1800 * 1001.0 / 30000.0));
        CHECK(timecodeSeconds({0, 10, 0, 0}, 2) == doctest::Approx(17982 * 1001.0 / 30000.0));
        CHECK(std::abs(timecodeSeconds({1, 0, 0, 0}, 2) - 3600.0) < 0.004);
    }

    TEST_CASE("MIDI timecode in: the transport plays, jumps, pauses and locates with the sender") {
        // One engine sends timecode for its timeline; a second one follows it.
        Rig sender, chaser;
        sender.e.setTimecodeOut(25, 3600.0);
        chaser.e.setTimecodeOut(0, 3600.0);  // the same start time; it sends nothing
        chaser.e.setTimecodeIn(true);
        auto step = [&](int blocks) {
            for (int b = 0; b < blocks; ++b) {
                std::vector<std::pair<int64_t, MidiEvent>> out;
                sender.run(1, &out);
                std::vector<MidiEvent> in;
                for (const auto& [at, m] : out) in.push_back(m);
                chaser.run(1, [&](int64_t) { return in; });
            }
        };
        const auto apart = [&] { return std::abs(static_cast<double>(chaser.e.position() - sender.e.position())) / kRate; };
        const int second = static_cast<int>(kRate / kBlock);

        // Stopped: the sender's full frame puts the chaser at the same place.
        sender.e.locate(static_cast<int64_t>(5.0 * kRate));
        step(4);
        CHECK_FALSE(chaser.e.isPlaying());
        CHECK(chaser.e.position() == static_cast<int64_t>(5.0 * kRate));
        CHECK(chaser.e.timecodeInHeard() == ((1 << 24) | (1 << 18) | (0 << 12) | (5 << 6) | 0));  // 01:00:05:00 at 25

        // Play: the chaser starts once it has heard a whole timecode (two frames) and is then within a few samples.
        sender.e.play();
        step(second);
        CHECK(chaser.e.isPlaying());
        CHECK(apart() < 0.002);
        // It stays there without being moved again: no drift between two engines on one clock.
        const int64_t gap = chaser.e.position() - sender.e.position();
        step(2 * second);
        CHECK(chaser.e.position() - sender.e.position() == gap);

        // The sender jumps while playing: the chaser follows.
        sender.e.locate(static_cast<int64_t>(60.0 * kRate));
        step(second / 2);
        CHECK(chaser.e.isPlaying());
        CHECK(apart() < 0.002);
        CHECK(chaser.e.position() > static_cast<int64_t>(60.0 * kRate));

        // The sender stops: the chaser pauses within a quarter of a second and ends on the sender's place.
        sender.e.stop();
        step(second / 4);
        CHECK_FALSE(chaser.e.isPlaying());
        step(4);
        CHECK(chaser.e.position() == sender.e.position());

        // Timecode before the start of the timeline is ignored.
        Rig early;
        early.e.setTimecodeOut(25, 0.0);  // sends 00:00:00:00 onwards; the chaser's timeline starts at one hour
        early.e.play();
        const int64_t before = chaser.e.position();
        for (int b = 0; b < second / 2; ++b) {
            std::vector<std::pair<int64_t, MidiEvent>> out;
            early.run(1, &out);
            std::vector<MidiEvent> in;
            for (const auto& [at, m] : out) in.push_back(m);
            chaser.run(1, [&](int64_t) { return in; });
        }
        CHECK_FALSE(chaser.e.isPlaying());
        CHECK(chaser.e.position() == before);

        // Off: timecode is not followed.
        chaser.e.setTimecodeIn(false);
        sender.e.play();
        step(second / 2);
        CHECK_FALSE(chaser.e.isPlaying());
        CHECK(chaser.e.timecodeInHeard() == -1);
    }

    TEST_CASE("sync settings survive opening another project") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        const std::string clock = s.state().clocks[0].id;
        REQUIRE(s.setMidiClockOut(clock));
        CHECK_FALSE(s.setMidiClockIn("nope"));
        CHECK(s.setTimecodeOut(30, 3600.0));
        CHECK_FALSE(s.setTimecodeOut(29, 0.0));
        CHECK_FALSE(s.setTimecodeOut(25, 90000.0));
        s.setTimecodeIn(true);
        CHECK(s.setLtcInput(3));
        CHECK_FALSE(s.setLtcInput(65));
        CHECK_FALSE(s.setLtcInput(-1));
        s.newProject();
        CHECK(s.syncInfo().timecodeIn);
        CHECK(s.syncInfo().ltcInput == 3);
        CHECK(s.syncInfo().timecodeInHeard.empty());  // nothing has arrived
        CHECK(s.syncInfo().midiClockOut == clock);
        CHECK(s.syncInfo().timecodeFps == 30);
        CHECK(s.syncInfo().timecodeOffset == 3600.0);
        std::vector<float> l(kBlock), r(kBlock);
        float* o[2] = {l.data(), r.data()};
        s.play();
        for (int i = 0; i < 4; ++i) s.process(nullptr, 0, o, 2, kBlock);
        CHECK(s.syncOutput().size() >= 1);
    }
}
