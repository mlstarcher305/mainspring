// SPDX-License-Identifier: AGPL-3.0-or-later
// Tests for racks: parallel chains, macros, zones, the chain selector, and
// changing a rack's structure without reloading the devices that stay.
#include <doctest/doctest.h>

#include <atomic>
#include <cmath>
#include <vector>

#include <filesystem>

#include "signalbox/Rack.h"

using namespace signalbox;

namespace {

std::atomic<int> loads{0};
std::atomic<int> alive{0};

// Multiplies by its "gain" parameter.
class Gain final : public Processor {
public:
    explicit Gain(float g) : g_(g) { ++alive; }
    ~Gain() override { --alive; }
    void prepare(double, int) override {}
    void process(float* const* audio, int ch, int n, std::span<const MidiEvent>, const TimeInfo&) override {
        for (int c = 0; c < ch; ++c)
            for (int i = 0; i < n; ++i) audio[c][i] *= g_;
    }
    std::vector<ParameterInfo> parameters() const override { return {{"gain", "Gain", 0.0f, 4.0f, 1.0f}}; }
    void setParameter(int index, float value) override {
        if (index == 0) g_ = value;
    }
    std::vector<ReadoutInfo> readouts() const override { return {{"level", "Level", 0.0f, 4.0f, "", {}}}; }
    float readout(int index) const override { return index == 0 ? g_ : 0.0f; }
    const char* name() const override { return "Gain"; }
    std::string saveState() const override { return std::to_string(g_); }
    void loadState(const std::string& s) override { g_ = std::stof(s); }
    float g_;
};

// Adds 1.0 to every sample for each note it is holding.
class Beeper final : public Processor {
public:
    void prepare(double, int) override {}
    bool isInstrument() const override { return true; }
    void process(float* const* audio, int ch, int n, std::span<const MidiEvent> midi, const TimeInfo&) override {
        for (const auto& e : midi) {
            if (e.isNoteOn()) ++held;
            else if (e.isNoteOff()) --held;
        }
        for (int c = 0; c < ch; ++c)
            for (int i = 0; i < n; ++i) audio[c][i] += static_cast<float>(held);
    }
    int held = 0;
};

Rack::Load loader() {
    return [](const SlotSpec& s) {
        ++loads;
        SlotLoadResult r;
        if (s.name == "beeper") r.processor = std::make_unique<Beeper>();
        else if (s.name.rfind("gain", 0) == 0) r.processor = std::make_unique<Gain>(std::stof(s.name.substr(4)));
        else r.error = "unknown " + s.name;
        return r;
    };
}

SlotSpec spec(const std::string& name) {
    SlotSpec s;
    s.kind = "builtin";
    s.name = name;
    return s;
}

struct Block {
    std::vector<float> l, r;
    float* ptrs[2];
    explicit Block(int n, float v) : l(static_cast<size_t>(n), v), r(static_cast<size_t>(n), v), ptrs{l.data(), r.data()} {}
};

float run(Rack& rack, float in, std::span<const MidiEvent> midi = {}, const TimeInfo& time = TimeInfo{}) {
    Block b(64, in);
    rack.process(b.ptrs, 2, 64, midi, time);
    return b.l[63];
}

TimeInfo playingAt(double quarter) {
    TimeInfo t;
    t.playing = true;
    t.quarterPosition = quarter;
    return t;
}

// A rack with one gain device whose gain macro 1 moves from 0 to 4, and one
// modulator of this type on macro 1 with this amount.
RackSpec modRack(const std::string& type, float amount) {
    RackSpec s = RackSpec::empty("audio");
    const std::string d = s.newId("d");
    s.chains[0].devices.push_back({d, spec("gain1")});
    s.macros[0].maps.push_back({d, "gain", 0.0f, 4.0f});
    RackSpec::Modulator m;
    m.id = "m1";
    m.type = type;
    m.targets.push_back({0, amount});
    s.modulators.push_back(m);
    return s;
}

int index(const Rack& r, const std::string& id) {
    const auto infos = r.parameters();
    for (size_t i = 0; i < infos.size(); ++i)
        if (infos[i].id == id) return static_cast<int>(i);
    return -1;
}

}  // namespace

TEST_SUITE("rack") {
    TEST_CASE("parallel chains add up; empty rack is a wire") {
        Rack rack;
        rack.prepare(48000.0, 64);
        RackSpec s = RackSpec::empty("audio");
        std::string error;
        REQUIRE(rack.apply(s, loader(), error));
        CHECK(run(rack, 0.5f) == doctest::Approx(0.5f));  // one chain, no devices: dry
        s.chains[0].devices.push_back({s.newId("d"), spec("gain2")});
        RackSpec::Chain c2;
        c2.id = s.newId("c");
        c2.devices.push_back({s.newId("d"), spec("gain3")});
        s.chains.push_back(c2);
        REQUIRE(rack.apply(s, loader(), error));
        CHECK(run(rack, 1.0f) == doctest::Approx(5.0f));  // 2 + 3
        s.chains.clear();
        REQUIRE(rack.apply(s, loader(), error));
        CHECK(run(rack, 0.7f) == doctest::Approx(0.7f));
    }

    TEST_CASE("a rack shows what its devices show, in chain and device order") {
        Rack rack;
        rack.prepare(48000.0, 64);
        RackSpec s = RackSpec::empty("audio");
        std::string error;
        REQUIRE(rack.apply(s, loader(), error));
        CHECK(rack.readouts().empty());
        s.chains[0].devices.push_back({s.newId("d"), spec("gain2")});
        s.chains[0].devices.push_back({s.newId("d"), spec("nothing")});  // fails to load: a gap
        RackSpec::Chain c2;
        c2.id = s.newId("c");
        c2.devices.push_back({s.newId("d"), spec("gain3")});
        s.chains.push_back(c2);
        REQUIRE(rack.apply(s, loader(), error));
        const auto shown = rack.readouts();
        REQUIRE(shown.size() == 2);
        CHECK(shown[0].id == s.chains[0].devices[0].id + ".level");
        CHECK(shown[0].name == "Gain: Level");
        CHECK(shown[1].id == c2.devices[0].id + ".level");
        CHECK(rack.readout(0) == 2.0f);
        CHECK(rack.readout(1) == 3.0f);
        CHECK(rack.readout(2) == 0.0f);
        CHECK(rack.readout(-1) == 0.0f);
        // Taking the first device out leaves the other's readout first.
        s.chains[0].devices.clear();
        REQUIRE(rack.apply(s, loader(), error));
        REQUIRE(rack.readouts().size() == 1);
        CHECK(rack.readout(0) == 3.0f);
    }

    TEST_CASE("devices that stay are not reloaded and keep their settings") {
        Rack rack;
        rack.prepare(48000.0, 64);
        RackSpec s = RackSpec::empty("audio");
        s.chains[0].devices.push_back({s.newId("d"), spec("gain1")});
        std::string error;
        loads = 0;
        REQUIRE(rack.apply(s, loader(), error));
        CHECK(loads == 1);
        rack.setParameter(index(rack, "d2.gain"), 0.25f);
        s.chains[0].devices.push_back({s.newId("d"), spec("gain2")});
        REQUIRE(rack.apply(s, loader(), error));
        CHECK(loads == 2);
        CHECK(run(rack, 1.0f) == doctest::Approx(0.5f));  // 0.25 kept, then x2
        // Removed devices are freed once no audio callback can hold them.
        const int before = alive;
        s.chains[0].devices.pop_back();
        REQUIRE(rack.apply(s, loader(), error));
        rack.collectGarbage();
        CHECK(alive == before - 1);
    }

    TEST_CASE("chain volume, pan and on; device on") {
        Rack rack;
        rack.prepare(48000.0, 64);
        RackSpec s = RackSpec::empty("audio");
        s.chains[0].devices.push_back({s.newId("d"), spec("gain2")});
        std::string error;
        REQUIRE(rack.apply(s, loader(), error));
        const std::string c = s.chains[0].id, d = s.chains[0].devices[0].id;
        rack.setParameter(index(rack, d + ".on"), 0.0f);
        CHECK(run(rack, 1.0f) == doctest::Approx(1.0f));  // bypassed device
        rack.setParameter(index(rack, c + ".vol"), 0.5f);
        run(rack, 1.0f);  // glide
        CHECK(run(rack, 1.0f) == doctest::Approx(0.5f));
        rack.setParameter(index(rack, c + ".pan"), 1.0f);
        Block b(64, 1.0f);
        rack.process(b.ptrs, 2, 64, {}, TimeInfo{});
        rack.process(b.ptrs, 2, 64, {}, TimeInfo{});
        CHECK(b.l[63] == doctest::Approx(0.0f));
        rack.setParameter(index(rack, c + ".on"), 0.0f);
        CHECK(run(rack, 1.0f) == doctest::Approx(0.0f));  // the only chain is off: silence
    }

    TEST_CASE("macros move mapped parameters over their range") {
        Rack rack;
        rack.prepare(48000.0, 64);
        RackSpec s = RackSpec::empty("audio");
        const std::string d = s.newId("d");
        s.chains[0].devices.push_back({d, spec("gain1")});
        s.macros[0].name = "Drive";
        s.macros[0].maps.push_back({d, "gain", 1.0f, 3.0f});
        std::string error;
        REQUIRE(rack.apply(s, loader(), error));
        CHECK(rack.parameters()[0].id == "macro1");
        CHECK(rack.parameters()[0].name == "Drive");
        rack.setParameter(index(rack, "macro1"), 0.5f);
        CHECK(run(rack, 1.0f) == doctest::Approx(2.0f));
        rack.setParameter(index(rack, "macro1"), 1.0f);
        CHECK(run(rack, 1.0f) == doctest::Approx(3.0f));
    }

    TEST_CASE("chain selector turns on matching chains") {
        Rack rack;
        rack.prepare(48000.0, 64);
        RackSpec s = RackSpec::empty("audio");
        s.chains[0].selectHi = 63;
        s.chains[0].devices.push_back({s.newId("d"), spec("gain2")});
        RackSpec::Chain c2;
        c2.id = s.newId("c");
        c2.selectLo = 64;
        c2.devices.push_back({s.newId("d"), spec("gain3")});
        s.chains.push_back(c2);
        std::string error;
        REQUIRE(rack.apply(s, loader(), error));
        CHECK(run(rack, 1.0f) == doctest::Approx(2.0f));
        rack.setParameter(index(rack, "select"), 100.0f);
        run(rack, 1.0f);
        CHECK(run(rack, 1.0f) == doctest::Approx(3.0f));
    }

    TEST_CASE("instrument rack splits the keyboard by zones") {
        Rack rack;
        rack.prepare(48000.0, 64);
        RackSpec s = RackSpec::empty("instrument");
        s.chains[0].keyHi = 59;
        s.chains[0].devices.push_back({s.newId("d"), spec("beeper")});
        RackSpec::Chain c2;
        c2.id = s.newId("c");
        c2.keyLo = 60;
        c2.devices.push_back({s.newId("d"), spec("beeper")});
        c2.devices.push_back({s.newId("d"), spec("gain10")});
        s.chains.push_back(c2);
        std::string error;
        REQUIRE(rack.apply(s, loader(), error));
        CHECK(rack.isInstrument());
        const MidiEvent low{0, 0x90, 40, 100}, high{0, 0x90, 72, 100};
        CHECK(run(rack, 0.0f, std::span<const MidiEvent>(&low, 1)) == doctest::Approx(1.0f));
        CHECK(run(rack, 0.0f, std::span<const MidiEvent>(&high, 1)) == doctest::Approx(11.0f));  // low note still held (1) + high note x10
    }

    TEST_CASE("spec round-trips through JSON and rejects bad input") {
        RackSpec s = RackSpec::empty("instrument");
        s.chains[0].keyLo = 10;
        s.chains[0].devices.push_back({s.newId("d"), spec("beeper")});
        s.macros[2].maps.push_back({"d2", "gain", 0.0f, 0.5f});
        RackSpec back;
        std::string error;
        REQUIRE(RackSpec::parse(s.toJson(), back, error));
        CHECK(back.toJson() == s.toJson());
        CHECK_FALSE(RackSpec::parse("[]", back, error));
        CHECK_FALSE(RackSpec::parse(R"({"type":"video"})", back, error));
        CHECK_FALSE(RackSpec::parse(R"({"chains":[{"id":"c1"},{"id":"c1"}]})", back, error));
        CHECK_FALSE(RackSpec::parse(R"({"chains":[{"id":"c1","devices":[{"id":"d2","spec":{"kind":"rack"}}]}]})", back, error));
    }

    TEST_CASE("state of each device is saved and restored") {
        Rack rack;
        rack.prepare(48000.0, 64);
        RackSpec s = RackSpec::empty("audio");
        s.chains[0].devices.push_back({s.newId("d"), spec("gain1")});
        std::string error;
        REQUIRE(rack.apply(s, loader(), error));
        static_cast<Gain*>(rack.device("d2"))->g_ = 0.5f;
        const std::string state = rack.saveState();
        Rack other;
        other.prepare(48000.0, 64);
        REQUIRE(other.apply(s, loader(), error));
        other.loadState(state);
        CHECK(run(other, 1.0f) == doctest::Approx(0.5f));
    }
}

// ------------------------------------------------------------------ in a Session

namespace {

constexpr int kBlock = 256;

struct Dc final : Processor {
    void prepare(double, int) override {}
    void process(float* const* audio, int ch, int n, std::span<const MidiEvent>, const TimeInfo&) override {
        for (int c = 0; c < ch; ++c)
            for (int i = 0; i < n; ++i) audio[c][i] += 0.01f;
    }
    bool isInstrument() const override { return true; }
    const char* name() const override { return "dc"; }
};

void addLoaders(Session& s) {
    s.registerSlotLoader("dc", [](const SlotSpec&, double, int) {
        SlotLoadResult r;
        r.processor = std::make_unique<Dc>();
        return r;
    }, true);
    s.registerSlotLoader("gain", [](const SlotSpec& spec, double, int) {
        ++loads;
        SlotLoadResult r;
        r.processor = std::make_unique<Gain>(std::stof(spec.name));
        return r;
    }, true);
}

SlotSpec dcSpec() {
    SlotSpec d;
    d.kind = "dc";
    return d;
}

float level(Session& s) {
    std::vector<float> a(kBlock), b(kBlock);
    float* o[2] = {a.data(), b.data()};
    for (int i = 0; i < 40; ++i) {
        s.process(nullptr, 0, o, 2, kBlock);
        s.idle();
    }
    return a[kBlock - 1];
}

}  // namespace

TEST_SUITE("rack") {
    TEST_CASE("group a slot into a rack, add a parallel chain, undo") {
        Session s;
        addLoaders(s);
        s.prepare(48000.0, kBlock, 0, 2);
        const std::string t = s.addTrack(TrackKind::Midi, "Rack test");
        REQUIRE(s.setSlot(t, 0, dcSpec()));
        SlotSpec g;
        g.kind = "gain";
        g.name = "2";
        REQUIRE(s.setSlot(t, 1, g));
        std::string error;
        REQUIRE(s.setParameter(t, 1, "gain", 3.0f, error));
        const float dry = level(s) / 3.0f;
        REQUIRE(dry > 0.0f);

        // Grouping keeps the sound and moves the parameter value inside.
        REQUIRE_MESSAGE(s.groupIntoRack(t, 1, error), error);
        RackSpec rs;
        REQUIRE(s.rack(t, 1, rs));
        REQUIRE(rs.chains.size() == 1);
        REQUIRE(rs.chains[0].devices.size() == 1);
        const std::string dev = rs.chains[0].devices[0].id;
        CHECK(level(s) == doctest::Approx(dry * 3.0f).epsilon(0.001));
        bool found = false;
        for (const auto& p : s.parameters(t, 1))
            if (p.info.id == dev + ".gain") {
                found = true;
                CHECK(p.value == 3.0f);
            }
        CHECK(found);

        // A second chain in parallel: the first device is not reloaded.
        loads = 0;
        RackSpec::Chain c;
        c.id = rs.newId("c");
        g.name = "1";
        c.devices.push_back({rs.newId("d"), g});
        rs.chains.push_back(c);
        REQUIRE_MESSAGE(s.setRack(t, 1, rs, error), error);
        CHECK(loads == 1);
        CHECK(level(s) == doctest::Approx(dry * 4.0f).epsilon(0.001));

        // Macro 1 drives the new device from 0 to 5.
        rs.macros[0].maps.push_back({c.devices[0].id, "gain", 0.0f, 5.0f});
        REQUIRE(s.setRack(t, 1, rs, error));
        REQUIRE(s.setParameter(t, 1, "macro1", 1.0f, error));
        CHECK(level(s) == doctest::Approx(dry * 8.0f).epsilon(0.001));

        // Undo steps back through the rack changes, and the grouping.
        s.undo();  // macro value
        s.undo();  // mapping
        s.undo();  // second chain
        CHECK(level(s) == doctest::Approx(dry * 3.0f).epsilon(0.001));
        REQUIRE(s.rack(t, 1, rs));
        CHECK(rs.chains.size() == 1);
        s.undo();  // grouping
        CHECK_FALSE(s.rack(t, 1, rs));
        CHECK(level(s) == doctest::Approx(dry * 3.0f).epsilon(0.001));
        CHECK(s.parameters(t, 1).at(0).value == 3.0f);
    }

    TEST_CASE("a rack saves and opens with its devices' settings") {
        const auto dir = std::filesystem::temp_directory_path() / "signalbox-rack-test";
        std::filesystem::remove_all(dir);
        std::string error;
        {
            Session s;
            addLoaders(s);
            s.prepare(48000.0, kBlock, 0, 2);
            const std::string t = s.addTrack(TrackKind::Midi, "Saved");
            REQUIRE(s.setSlot(t, 0, dcSpec()));
            SlotSpec rack;
            rack.kind = "rack";
            rack.name = "audio";
            REQUIRE(s.setSlot(t, 1, rack));
            RackSpec rs;
            REQUIRE(s.rack(t, 1, rs));
            SlotSpec g;
            g.kind = "gain";
            g.name = "1";
            rs.chains[0].devices.push_back({rs.newId("d"), g});
            REQUIRE(s.setRack(t, 1, rs, error));
            REQUIRE(s.setParameter(t, 1, rs.chains[0].devices[0].id + ".gain", 2.5f, error));
            REQUIRE_MESSAGE(s.save(dir.string(), error), error);
        }
        Session s;
        addLoaders(s);
        s.prepare(48000.0, kBlock, 0, 2);
        REQUIRE_MESSAGE(s.open(dir.string(), error), error);
        const std::string t = s.state().tracks.back().id;
        RackSpec rs;
        REQUIRE(s.rack(t, 1, rs));
        CHECK(rs.chains[0].devices.size() == 1);
        CHECK(level(s) == doctest::Approx(0.01f * 2.5f * 0.8f).epsilon(0.001));  // a new track's fader is at 0.8
        std::filesystem::remove_all(dir);
    }

    TEST_CASE("a signal modulator moves its macro on top of the knob") {
        Rack rack;
        rack.prepare(48000.0, 64);
        std::string error;
        REQUIRE(rack.apply(modRack("signal", 1.0f), loader(), error));
        CHECK(index(rack, "m1.value") >= 0);
        CHECK(index(rack, "m1.on") >= 0);
        rack.setParameter(index(rack, "macro1"), 0.25f);
        CHECK(run(rack, 1.0f) == doctest::Approx(1.0f));  // signal at 0
        rack.setParameter(index(rack, "m1.value"), 0.5f);
        CHECK(run(rack, 1.0f) == doctest::Approx(3.0f));  // (0.25 + 0.5) * 4
        CHECK(rack.macroNow(0) == doctest::Approx(0.75f));
        CHECK(rack.modulatorNow(0) == doctest::Approx(0.5f));
        rack.setParameter(index(rack, "m1.depth"), 0.5f);
        CHECK(run(rack, 1.0f) == doctest::Approx(2.0f));  // (0.25 + 0.25) * 4
        rack.setParameter(index(rack, "m1.on"), 0.0f);
        CHECK(run(rack, 1.0f) == doctest::Approx(1.0f));
        // Turning the knob while modulated keeps the modulation.
        rack.setParameter(index(rack, "m1.on"), 1.0f);
        run(rack, 1.0f);
        rack.setParameter(index(rack, "macro1"), 0.5f);
        CHECK(run(rack, 1.0f) == doctest::Approx(3.0f));
    }

    TEST_CASE("a tempo LFO follows the track's clock") {
        Rack rack;
        rack.prepare(48000.0, 64);
        std::string error;
        REQUIRE(rack.apply(modRack("lfo", 0.25f), loader(), error));
        rack.setParameter(index(rack, "m1.shape"), 4.0f);     // square
        rack.setParameter(index(rack, "m1.division"), 4.0f);  // 1/4
        rack.setParameter(index(rack, "macro1"), 0.5f);
        CHECK(run(rack, 1.0f, {}, playingAt(0.1)) == doctest::Approx(3.0f));  // (0.5 + 0.25) * 4
        CHECK(run(rack, 1.0f, {}, playingAt(2.6)) == doctest::Approx(1.0f));  // (0.5 - 0.25) * 4
        // Free: rate in Hz, running from where it was.
        rack.setParameter(index(rack, "m1.sync"), 0.0f);
        rack.setParameter(index(rack, "m1.rate"), 2.0f);
        const float a = run(rack, 1.0f);
        CHECK((a == doctest::Approx(3.0f) || a == doctest::Approx(1.0f)));
    }

    TEST_CASE("steps play their values on the clock") {
        Rack rack;
        rack.prepare(48000.0, 64);
        RackSpec s = modRack("steps", 1.0f);
        s.modulators[0].steps = 2;
        std::string error;
        REQUIRE(rack.apply(s, loader(), error));
        CHECK(index(rack, "m1.s2") >= 0);
        CHECK(index(rack, "m1.s3") < 0);
        rack.setParameter(index(rack, "m1.division"), 4.0f);  // 1/4
        rack.setParameter(index(rack, "m1.s1"), 0.75f);
        rack.setParameter(index(rack, "m1.s2"), 0.25f);
        CHECK(run(rack, 1.0f, {}, playingAt(0.5)) == doctest::Approx(3.0f));
        CHECK(run(rack, 1.0f, {}, playingAt(1.5)) == doctest::Approx(1.0f));
        CHECK(run(rack, 1.0f, {}, playingAt(2.5)) == doctest::Approx(3.0f));
    }

    TEST_CASE("an envelope opens on notes and closes after") {
        Rack rack;
        rack.prepare(48000.0, 64);
        std::string error;
        REQUIRE(rack.apply(modRack("envelope", 1.0f), loader(), error));
        rack.setParameter(index(rack, "m1.attack"), 0.0f);
        rack.setParameter(index(rack, "m1.sustain"), 1.0f);
        rack.setParameter(index(rack, "m1.release"), 0.0f);
        CHECK(run(rack, 1.0f) == doctest::Approx(0.0f));
        const MidiEvent on{0, 0x90, 60, 100}, off{0, 0x80, 60, 0};
        CHECK(run(rack, 1.0f, std::span<const MidiEvent>(&on, 1)) == doctest::Approx(4.0f));
        CHECK(run(rack, 1.0f) == doctest::Approx(4.0f));  // held
        CHECK(run(rack, 1.0f, std::span<const MidiEvent>(&off, 1)) == doctest::Approx(0.0f));
    }

    TEST_CASE("a follower tracks the input level") {
        Rack rack;
        rack.prepare(48000.0, 64);
        std::string error;
        REQUIRE(rack.apply(modRack("follower", 1.0f), loader(), error));
        rack.setParameter(index(rack, "m1.attack"), 0.0f);
        rack.setParameter(index(rack, "m1.release"), 0.0f);
        CHECK(run(rack, 0.5f) == doctest::Approx(0.5f * 2.0f));  // macro 0.5 -> gain 2
        CHECK(run(rack, 0.25f) == doctest::Approx(0.25f * 1.0f));
    }

    TEST_CASE("modulators round-trip through JSON and are checked") {
        RackSpec s = modRack("lfo", -0.5f);
        s.modulators[0].name = "Wobble";
        RackSpec back;
        std::string error;
        REQUIRE(RackSpec::parse(s.toJson(), back, error));
        REQUIRE(back.modulators.size() == 1);
        CHECK(back.modulators[0].id == "m1");
        CHECK(back.modulators[0].name == "Wobble");
        CHECK(back.modulators[0].targets[0].macro == 0);
        CHECK(back.modulators[0].targets[0].amount == doctest::Approx(-0.5f));
        CHECK(back.newId("m") == "m3");
        CHECK_FALSE(RackSpec::parse(R"({"modulators":[{"id":"m1","type":"wobbler"}]})", back, error));
        CHECK_FALSE(RackSpec::parse(R"({"modulators":[{"id":"m1","type":"lfo","targets":[{"macro":9}]}]})", back, error));
        CHECK_FALSE(RackSpec::parse(R"({"modulators":[{"id":"x1","type":"lfo"}]})", back, error));
    }
}
