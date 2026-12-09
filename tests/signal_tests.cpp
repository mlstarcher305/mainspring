// SPDX-License-Identifier: AGPL-3.0-or-later
// Signal tracks (curves and cues), output ports and the frame scheduler.
#include <doctest/doctest.h>

#include <chrono>
#include <cmath>
#include <filesystem>
#include <thread>
#include <vector>

#include "signalbox/Session.h"

using namespace signalbox;
namespace fs = std::filesystem;

namespace {
SignalLane curve(const std::string& id, std::vector<SignalPoint> pts, double max = 1.0) {
    SignalLane l;
    l.id = id;
    l.name = id;
    l.max = max;
    l.points = std::move(pts);
    return l;
}
}  // namespace

TEST_SUITE("signal") {
    TEST_CASE("curves ramp, hold on steps and fold into the loop") {
        SignalLane l = curve("dim", {{0.0, 0.0}, {2.0, 1.0}, {3.0, 0.25, true}, {3.5, 0.75}});
        CHECK(l.valueAt(-1.0) == 0.0);
        CHECK(l.valueAt(1.0) == doctest::Approx(0.5));
        CHECK(l.valueAt(3.2) == doctest::Approx(0.25));  // step holds
        CHECK(l.valueAt(10.0) == doctest::Approx(0.75));
        SignalTrack t;
        t.loop = 3.5;  // a 7/8 bar
        CHECK(t.fold(7.0 + 1.0) == doctest::Approx(1.0));
        SignalLane empty;
        empty.defaultValue = 0.3;
        CHECK(empty.valueAt(5.0) == doctest::Approx(0.3));
    }

    TEST_CASE("signal tracks save, open and undo") {
        Session s;
        TrackTypeInfo type;
        type.id = "test/light";
        type.name = "Light";
        type.port = "dmx";
        type.lanes = {curve("r", {}, 255.0), curve("g", {}, 255.0)};
        type.lanes[0].address = "1/1";
        std::string error;
        REQUIRE(s.registerTrackType(type, error));
        const std::string id = s.addSignalTrack("test/light");
        REQUIRE(!id.empty());
        CHECK(s.addSignalTrack("no/such") .empty());
        REQUIRE(s.setSignalLane(id, curve("r", {{0.0, 0.0}, {1.0, 300.0}}, 255.0), error));
        auto st = s.state();
        const TrackInfo& t = st.tracks.back();
        CHECK(t.kind == TrackKind::Signal);
        CHECK(t.name == "Light 1");
        REQUIRE(t.signal.lanes.size() == 2);
        CHECK(t.signal.lanes[0].points[1].value == 255.0);  // clamped to the lane's range
        CHECK(t.signal.lanes[0].address.empty());  // replaced lane carries its own address
        CHECK(s.undo());
        CHECK(s.state().tracks.back().signal.lanes[0].points.empty());
        CHECK(s.redo());
        const fs::path dir = fs::temp_directory_path() / "signalbox-signal-test";
        fs::remove_all(dir);
        REQUIRE_MESSAGE(s.save((dir / "Lights.signalbox").string(), error), error);
        Session o;
        REQUIRE_MESSAGE(o.open((dir / "Lights.signalbox").string(), error), error);
        CHECK(o.toJson() == s.toJson());
        CHECK(o.state().tracks.back().signal.type == "test/light");
    }

    TEST_CASE("ports get frames at their rate, ahead of time, with lane values") {
        Session s;
        std::string error;
        PortInfo p;
        p.id = "dmx";
        p.owner = "me";
        p.rateHz = 40.0;
        p.latencyMs = 10.0;
        p.leadMs = 100.0;
        REQUIRE(s.registerPort(p, error));
        PortInfo other = p;
        other.owner = "someone else";
        CHECK_FALSE(s.registerPort(other, error));
        const std::string id = s.addSignalTrack("");
        SignalTrack sig = s.state().tracks.back().signal;
        sig.port = "dmx";
        sig.lanes[0] = curve("value", {{0.0, 0.4}});
        sig.lanes[0].address = "1/7";
        REQUIRE(s.setSignalTrack(id, sig, error));
        std::vector<PortFrame> frames;
        s.setPortSink([&](const PortFrame& f) { frames.push_back(f); });
        s.pumpSignals(1000.0);
        REQUIRE(frames.size() >= 4);
        CHECK(frames[0].atMs == doctest::Approx(1010.0));
        CHECK(frames[0].sendAtMs == doctest::Approx(1000.0));
        CHECK(frames[1].atMs - frames[0].atMs == doctest::Approx(25.0));
        CHECK(frames.back().atMs <= 1000.0 + 110.0);
        REQUIRE(frames[0].values.size() == 1);
        CHECK(frames[0].values[0].address == "1/7");
        CHECK(frames[0].values[0].value == doctest::Approx(0.4));
        // Nothing new until time moves on; then only the new frames.
        const size_t n = frames.size();
        s.pumpSignals(1000.0);
        CHECK(frames.size() == n);
        s.pumpSignals(1050.0);
        CHECK(frames.size() == n + 2);
        // A muted track sends its defaults.
        s.setMuted(id, true);
        s.pumpSignals(1100.0);
        CHECK(frames.back().values[0].value == doctest::Approx(0.0));
        s.removeOwned("me");
        CHECK(s.ports().empty());
    }

    TEST_CASE("cues fire once per loop while playing, on the track's own clock") {
        Session s;
        s.prepare(48000.0, 480, 0, 2);
        std::string error;
        PortInfo p;
        p.id = "lights";
        p.owner = "me";
        p.rateHz = 100.0;
        p.leadMs = 20.0;
        REQUIRE(s.registerPort(p, error));
        const std::string clock = s.addClock(240.0, 7, 8);  // 4 quarters a second; a bar is 3.5 quarters
        const std::string id = s.addSignalTrack("", "Chase", clock);
        SignalTrack sig = s.state().tracks.back().signal;
        sig.port = "lights";
        sig.loop = 3.5;
        SignalLane cues;
        cues.id = "cues";
        cues.kind = SignalLaneKind::Cues;
        cues.cues = {{1.0, "flash", "{\"colour\":\"red\"}"}};
        sig.lanes.push_back(cues);
        REQUIRE(s.setSignalTrack(id, sig, error));
        std::vector<PortFrame::Cue> fired;
        double lastQ = -1;
        s.setPortSink([&](const PortFrame& f) {
            for (const auto& c : f.cues) fired.push_back(c);
            (void)lastQ;
        });
        std::vector<float> l(480), r(480);
        float* o[2] = {l.data(), r.data()};
        s.play();
        // Run audio in real time for 2.2 s: 8.8 quarters, so cues at 1, 4.5 and 8.
        // A busy machine can deliver the last cue a little late, so allow up to
        // 2.8 s (11.2 quarters, still before the next cue at 11.5).
        const auto start = std::chrono::steady_clock::now();
        for (int b = 0; b < 280 && (b < 220 || fired.size() < 3); ++b) {
            s.process(nullptr, 0, o, 2, 480);
            s.pumpSignals(Session::wallMs());
            std::this_thread::sleep_until(start + std::chrono::microseconds(10000 * (b + 1)));
        }
        REQUIRE(fired.size() == 3);
        CHECK(fired[0].quarter == doctest::Approx(1.0));
        CHECK(fired[1].quarter == doctest::Approx(4.5));
        CHECK(fired[2].quarter == doctest::Approx(8.0));
        CHECK(fired[0].data == "{\"colour\":\"red\"}");
    }
}
