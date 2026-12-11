// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Track kinds: audio, MIDI and signal tracks are bundled kind packages, and
// other packages add, replace or turn off kinds without changing the core.

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>

#include "signalbox/Session.h"
#include "signalbox/Instruments.h"
#include "signalbox/TrackKinds.h"

using namespace signalbox;
namespace fs = std::filesystem;
using nlohmann::json;

namespace {

fs::path tempDir(const std::string& name) {
    const fs::path p = fs::temp_directory_path() / ("signalbox-kinds-" + name);
    fs::remove_all(p);
    fs::create_directories(p);
    return p;
}

void writeKind(const fs::path& folder, const json& j) {
    fs::create_directories(folder);
    std::ofstream(folder / "signalbox-kind.json") << j.dump(2);
}

const TrackInfo* trackById(const SessionState& st, const std::string& id) {
    for (const auto& t : st.tracks)
        if (t.id == id) return &t;
    return nullptr;
}

const ControlInfo* control(const std::vector<ControlInfo>& list, const std::string& id) {
    for (const auto& c : list)
        if (c.spec.id == id) return &c;
    return nullptr;
}

json readJson(const fs::path& p) {
    std::ifstream in(p);
    std::stringstream ss;
    ss << in.rdbuf();
    return json::parse(ss.str());
}

}  // namespace

TEST_SUITE("kinds") {
    TEST_CASE("audio, midi, signal and trigger are the bundled packages, compiled in from kinds/") {
        TrackKinds k;
        const auto list = k.list();
        REQUIRE(list.size() == 4);
        CHECK(list[0].id == "audio");
        CHECK(list[1].id == "midi");
        CHECK(list[2].id == "signal");
        CHECK(list[3].id == "trigger");
        for (const auto& d : list) {
            CHECK(d.owner == "bundled");
            // Exactly what the package file says: the same format anyone writes.
            TrackKindDef fromFile;
            std::string error;
            REQUIRE(TrackKinds::parse(readJson(fs::path(SIGNALBOX_KINDS_DIR) / d.id / "signalbox-kind.json"), fromFile,
                                      error));
            fromFile.owner = "bundled";
            CHECK(TrackKinds::toJson(fromFile) == TrackKinds::toJson(d));
        }
        CHECK(k.find("audio")->holdsAudio());
        CHECK(k.find("audio")->audioInput);
        CHECK(k.find("midi")->midiInput);
        REQUIRE(k.find("midi")->slots.size() == 1);
        CHECK(k.find("midi")->slots[0].name == "synth");
        REQUIRE(k.find("trigger")->slots.size() == 1);
        CHECK(k.find("trigger")->slots[0].kind == "drums");
        CHECK(k.find("trigger")->slots[0].code == "boom");
        CHECK(k.find("trigger")->editor == "triggers");
        CHECK(k.find("signal")->holdsSignal());
        REQUIRE(k.find("signal")->signal.lanes.size() == 1);
        CHECK(k.find("signal")->signal.lanes[0].id == "value");
    }

    TEST_CASE("the bundled kinds build the same tracks as before") {
        Session s;
        const std::string a = s.addTrack("audio");
        const std::string m = s.addTrack("midi");
        const std::string g = s.addTrack("signal");
        const auto st = s.state();
        const TrackInfo* at = trackById(st, a);
        const TrackInfo* mt = trackById(st, m);
        const TrackInfo* gt = trackById(st, g);
        REQUIRE((at && mt && gt));
        CHECK(at->name == "Audio 2");  // the new project already has "Audio 1"
        CHECK(at->inputLeft == 0);
        CHECK(!at->midiInput);
        CHECK(at->editor == "audio");
        CHECK(at->lane == "waveform");
        CHECK(mt->name == "MIDI 2");
        CHECK(mt->midiInput);
        CHECK(mt->inputLeft == -1);
        CHECK(mt->slots[0].spec.kind == "builtin");
        CHECK(mt->slots[0].spec.name == "synth");
        CHECK(mt->editor == "piano-roll");
        CHECK(gt->name == "Signal 1");
        CHECK(gt->holdsSignal);
        REQUIRE(gt->signal.lanes.size() == 1);
        CHECK(gt->signal.lanes[0].id == "value");
        CHECK(gt->editor == "signal-lanes");
        // The enum shorthand names the same kinds.
        CHECK(s.state().tracks.size() == 5);
        CHECK(!s.addTrack(TrackKind::Midi, "Keys").empty());
        CHECK(s.state().tracks.back().kind == "midi");
        CHECK(s.addTrack("no-such-kind").empty());
    }

    TEST_CASE("a kind package from a folder: its own inputs, slots, look and mixer strip") {
        const fs::path root = tempDir("folder");
        writeKind(root / "tape",
                  {{"id", "test.tape"},
                   {"name", "Tape"},
                   {"holds", {"audio"}},
                   {"inputs", {{"audio", true}}},
                   {"monitor", "on"},
                   {"gain", 0.5},
                   {"player", "varispeed"},
                   {"slots", {{{"slot", 1}, {"kind", "pathcheck"}, {"path", "saturate.dsp"}}}},
                   {"editor", "audio"},
                   {"lane", "waveform"},
                   {"colour", "#c2410c"},
                   {"controls",
                    {{{"id", "level"}, {"label", "Level"}, {"kind", "fader"}, {"unit", "dB"}, {"min", 0}, {"max", 4},
                      {"default", 0.5}, {"target", "gain"}},
                     {{"id", "drive"}, {"label", "Drive"}, {"kind", "knob"}, {"min", 0}, {"max", 1}, {"target", "value:drive"}}}}});
        writeKind(root / "broken", {{"id", "bad id!"}});
        Session s;
        std::string seenPath;
        s.registerSlotLoader(
            "pathcheck",
            [&](const SlotSpec& spec, double, int) {
                seenPath = spec.path;
                SlotLoadResult r;
                r.processor = makeBuiltinInstrument("click");
                return r;
            },
            true);
        std::vector<std::string> errors;
        CHECK(s.loadKindFolder(root.string(), errors) == 1);
        REQUIRE(errors.size() == 1);
        CHECK(errors[0].find("broken") != std::string::npos);

        const std::string id = s.addTrack("test.tape");
        REQUIRE(!id.empty());
        s.idle();
        const auto st = s.state();
        const TrackInfo* t = trackById(st, id);
        REQUIRE(t);
        CHECK(t->name == "Tape 1");
        CHECK(t->kind == "test.tape");
        CHECK(t->player == ClipPlayer::Varispeed);
        CHECK(t->kindName == "Tape");
        CHECK(t->colour == "#c2410c");
        CHECK(t->monitor == MonitorMode::On);
        CHECK(t->gain == doctest::Approx(0.5f));
        CHECK(t->inputLeft == 0);
        // A relative path is inside the package folder.
        CHECK(fs::path(t->slots[1].spec.path) == (root / "tape" / "saturate.dsp").lexically_normal());
        CHECK(fs::path(seenPath) == (root / "tape" / "saturate.dsp").lexically_normal());

        const auto controls = s.controls(id);
        REQUIRE(controls.size() == 2);
        CHECK(control(controls, "level")->source == "kind");
        CHECK(control(controls, "level")->spec.main);
        CHECK(control(controls, "drive"));
        CHECK(!control(controls, "pan"));
        // Code that declares controls for a track still wins over its kind.
        std::string error;
        ControlSpec only;
        only.id = "only";
        only.kind = "knob";
        REQUIRE(s.declareControls(id, {only}, error));
        CHECK(s.controls(id).size() == 1);

        // Saved with its kind's id; loads without the package (contents are in the file).
        const std::string text = s.toJson();
        Session bare;
        REQUIRE(bare.loadJson(text, root.string(), error));
        const auto st2 = bare.state();
        const TrackInfo* t2 = trackById(st2, id);
        REQUIRE(t2);
        CHECK(t2->kind == "test.tape");
        CHECK(t2->kindName == "test.tape");
        CHECK(t2->monitor == MonitorMode::On);
        CHECK(t2->editor == "piano-roll");  // no clips yet: nothing says audio
        CHECK(json::parse(bare.toJson())["tracks"][2]["kind"] == "test.tape");
        // Without the package its strip falls back to the standard controls.
        CHECK(control(bare.controls(id), "pan"));

        // Reloading the folder without the package takes it away.
        fs::remove_all(root / "tape");
        errors.clear();
        CHECK(s.loadKindFolder(root.string(), errors) == 0);
        CHECK(!s.kinds().find("test.tape"));
        fs::remove_all(root);
    }

    TEST_CASE("a package can replace a bundled kind, and the bundled one comes back") {
        Session s;
        TrackKindDef mine;
        std::string error;
        REQUIRE(TrackKinds::parse({{"id", "audio"}, {"name", "Stereo audio"}, {"holds", {"audio"}}, {"inputs", {{"audio", true}}}},
                                  mine, error));
        mine.owner = "org.example.stereo";
        REQUIRE(s.registerKind(mine, error));
        CHECK(s.kinds().find("audio")->name == "Stereo audio");
        CHECK(s.kinds().replaced("audio")->owner == "bundled");
        CHECK(s.kinds().list().size() == 4);  // still one audio kind, in its place
        CHECK(s.kinds().list()[0].name == "Stereo audio");
        const std::string id = s.addTrack("audio");
        CHECK(trackById(s.state(), id)->name == "Stereo audio 1");
        s.removeOwned("org.example.stereo");
        CHECK(s.kinds().find("audio")->name == "Audio");
        CHECK(trackById(s.state(), id));  // its tracks stay
    }

    TEST_CASE("a turned-off kind is not offered, and its tracks keep working") {
        Session s;
        REQUIRE(s.setKindEnabled("midi", false));
        CHECK(!s.kinds().enabled("midi"));
        CHECK(s.addTrack("midi").empty());
        CHECK(s.addClickTrack().size() > 0);  // a click is built in, not a kind choice
        const auto st = s.state();
        CHECK(st.tracks[1].kind == "midi");  // the new project's MIDI track is untouched
        CHECK(st.tracks[1].editor == "piano-roll");
        REQUIRE(s.setKindEnabled("midi", true));
        CHECK(!s.addTrack("midi").empty());
        CHECK(!s.setKindEnabled("nope", false));
        s.setDisabledKinds({"signal"});
        CHECK(s.addSignalTrack("").empty());
    }

    TEST_CASE("a kind package is checked") {
        TrackKindDef d;
        std::string error;
        CHECK(!TrackKinds::parse(json::array(), d, error));
        CHECK(!TrackKinds::parse({{"id", ""}}, d, error));
        CHECK(!TrackKinds::parse({{"id", "x"}, {"holds", {"video"}}}, d, error));
        CHECK(error.find("video") != std::string::npos);
        CHECK(!TrackKinds::parse({{"id", "x"}, {"holds", {"audio", "signal"}}}, d, error));
        CHECK(!TrackKinds::parse({{"id", "x"}, {"slots", {{{"slot", 200}, {"kind", "builtin"}}}}}, d, error));
        CHECK(!TrackKinds::parse({{"id", "x"}, {"colour", "red"}}, d, error));
        CHECK(!TrackKinds::parse({{"id", "x"}, {"monitor", "loud"}}, d, error));
        CHECK(!TrackKinds::parse({{"id", "x"}, {"player", "granular"}}, d, error));
        CHECK(error.find("player") != std::string::npos);
        CHECK(!TrackKinds::parse({{"id", "x"}, {"controls", {{"a", 1}}}}, d, error));
        REQUIRE(TrackKinds::parse({{"id", "x"}, {"futureKey", 1}}, d, error));  // unknown keys are fine
        CHECK(d.name == "x");
    }

    TEST_CASE("projects saved before kinds existed open the same") {
        Session s;
        std::string error;
        const json old = {{"version", 1},
                          {"clocks", {{{"id", "A"}, {"bpm", 120}}}},
                          {"tracks",
                           {{{"id", "t1"}, {"name", "Vox"}, {"kind", "audio"}, {"clock", "A"}},
                            {{"id", "t2"}, {"name", "Keys"}, {"kind", "midi"}, {"clock", "A"}, {"instrument", "synth"}},
                            {{"id", "t3"}, {"name", "Lights"}, {"kind", "signal"}, {"clock", "A"}},
                            {{"id", "t4"}, {"name", "Old"}, {"clock", "A"}}}}};
        REQUIRE(s.loadJson(old.dump(), ".", error));
        const auto st = s.state();
        REQUIRE(st.tracks.size() == 4);
        CHECK(st.tracks[0].inputLeft == 0);
        CHECK(st.tracks[1].midiInput);
        CHECK(st.tracks[2].holdsSignal);
        CHECK(st.tracks[3].kind == "midi");
        CHECK(st.tracks[3].midiInput);
    }
}
