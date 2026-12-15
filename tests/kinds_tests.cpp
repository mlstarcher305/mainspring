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
        // The MIDI kind names no sound: its instrument is a plugin the track
        // holds, the session's default instrument when the track is new.
        CHECK(k.find("midi")->slots.empty());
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

    TEST_CASE("a new MIDI track starts with the default instrument, not one its kind names") {
        Session s;
        // The built-in synth unless changed. (Added first: the order of a
        // call's arguments is up to the compiler.)
        const std::string first = s.addTrack("midi");
        const auto st0 = s.state();
        const TrackInfo* t = trackById(st0, first);
        REQUIRE(t);
        CHECK(t->slots[0].spec.kind == "builtin");
        CHECK(t->slots[0].spec.name == "synth");

        SlotSpec drums;
        drums.kind = "drums";
        drums.name = "Drum Machine";
        drums.code = "boom";
        s.setDefaultInstrument(drums);
        const std::string m = s.addTrack("midi");
        const std::string au = s.addTrack("audio");
        const auto st = s.state();
        t = trackById(st, m);
        REQUIRE(t);
        CHECK(t->slots[0].spec.kind == "drums");
        // Audio tracks hold no notes, so get no instrument.
        const TrackInfo* a = trackById(st, au);
        REQUIRE(a);
        CHECK(a->slots[0].spec.empty());
        // A kind that names its own instrument keeps it (the trigger kind's Drum Machine).
        s.setDefaultInstrument({});
        const std::string tr = s.addTrack("trigger");
        const std::string none = s.addTrack("midi");
        const auto st2 = s.state();
        CHECK(trackById(st2, tr)->slots[0].spec.kind == "drums");
        CHECK(trackById(st2, none)->slots[0].spec.empty());
    }

    TEST_CASE("a kind package from a folder: its own inputs, slots, look and mixer strip") {
        const fs::path root = tempDir("folder");
        writeKind(root / "cart",
                  {{"id", "test.cart"},
                   {"name", "Cart"},
                   {"holds", {"audio"}},
                   {"inputs", {{"audio", true}}},
                   {"monitor", "on"},
                   {"gain", 0.5},
                   {"player", "varispeed"},
                   {"slots", {{{"slot", 1}, {"kind", "pathcheck"}, {"path", "saturate.dsp"}}}},
                   {"editor", "none"},
                   {"lane", "blocks"},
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

        const std::string id = s.addTrack("test.cart");
        REQUIRE(!id.empty());
        s.idle();
        const auto st = s.state();
        const TrackInfo* t = trackById(st, id);
        REQUIRE(t);
        CHECK(t->name == "Cart 1");
        CHECK(t->kind == "test.cart");
        CHECK(t->player == ClipPlayer::Varispeed);
        CHECK(t->kindName == "Cart");
        CHECK(t->colour == "#c2410c");
        CHECK(t->monitor == MonitorMode::On);
        CHECK(t->gain == doctest::Approx(0.5f));
        CHECK(t->inputLeft == 0);
        // A relative path is inside the package folder.
        CHECK(fs::path(t->slots[1].spec.path) == (root / "cart" / "saturate.dsp").lexically_normal());
        CHECK(fs::path(seenPath) == (root / "cart" / "saturate.dsp").lexically_normal());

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
        CHECK(t2->kind == "test.cart");
        CHECK(t2->kindName == "test.cart");
        CHECK(t2->monitor == MonitorMode::On);
        CHECK(t2->editor == "piano-roll");  // no clips yet: nothing says audio
        CHECK(json::parse(bare.toJson())["tracks"][2]["kind"] == "test.cart");
        // Without the package its strip falls back to the standard controls.
        CHECK(control(bare.controls(id), "pan"));

        // Reloading the folder without the package takes it away.
        fs::remove_all(root / "cart");
        errors.clear();
        CHECK(s.loadKindFolder(root.string(), errors) == 0);
        CHECK(!s.kinds().find("test.cart"));
        fs::remove_all(root);
    }

    TEST_CASE("a bundled kind with a sound loaded is not a track kind: the error says what it is instead") {
        Session s;
        std::string error;
        // Tape: the audio kind with an insert and a strip. It is an audio effect.
        TrackKindDef tape;
        REQUIRE(TrackKinds::parse({{"id", "org.example.tape"},
                                   {"name", "Tape"},
                                   {"holds", {"audio"}},
                                   {"inputs", {{"audio", true}}},
                                   {"player", "varispeed"},
                                   {"slots", {{{"slot", 1}, {"kind", "faust"}, {"path", "/x/tape.dsp"}}}},
                                   {"lane", "waveform"},
                                   {"colour", "#c2410c"},
                                   {"controls", {{{"id", "drive"}, {"kind", "knob"}, {"target", "param:1:drive"}}}}},
                                  tape, error));
        tape.owner = "org.example";
        CHECK(!s.registerKind(tape, error));
        CHECK(error.find("Audio track type") != std::string::npos);
        CHECK(error.find("audio effect") != std::string::npos);
        CHECK(error.find("modules/effects") != std::string::npos);
        CHECK(error.find("docs/EXTENDING.md") != std::string::npos);
        CHECK(!s.kinds().find("org.example.tape"));

        // A drum machine: the MIDI kind with an instrument. It is an instrument.
        TrackKindDef drums;
        REQUIRE(TrackKinds::parse({{"id", "org.example.drums"},
                                   {"holds", {"midi"}},
                                   {"slots", {{{"slot", 0}, {"kind", "faust"}, {"path", "/x/drums.dsp"}}}},
                                   {"midiEffects", {{{"kind", "builtin"}, {"name", "arpeggiator"}}}},
                                   {"colour", "#b45309"}},
                                  drums, error));
        drums.owner = "org.example";
        CHECK(!s.registerKind(drums, error));
        CHECK(error.find("MIDI track type") != std::string::npos);
        CHECK(error.find("instrument") != std::string::npos);
        CHECK(error.find("modules/midi-effects") != std::string::npos);

        // A different lane style or colour alone does not make a kind.
        TrackKindDef look;
        REQUIRE(TrackKinds::parse({{"id", "org.example.look"}, {"holds", {"midi"}}, {"lane", "blocks"}}, look, error));
        look.owner = "org.example";
        CHECK(!s.registerKind(look, error));

        // New content or a new editor does: clips with no editor, both clip
        // types on one track, signal lanes of its own.
        TrackKindDef ok;
        REQUIRE(TrackKinds::parse({{"id", "org.example.cart"}, {"holds", {"audio"}}, {"editor", "none"}}, ok, error));
        ok.owner = "org.example";
        CHECK(s.registerKind(ok, error));
        REQUIRE(TrackKinds::parse({{"id", "org.example.both"}, {"holds", {"audio", "midi"}}}, ok, error));
        ok.owner = "org.example";
        CHECK(s.registerKind(ok, error));
        REQUIRE(TrackKinds::parse({{"id", "org.example.axis"},
                                   {"holds", {"signal"}},
                                   {"signal", {{"lanes", {{{"id", "position"}, {"name", "Position"}}}}}}},
                                  ok, error));
        ok.owner = "org.example";
        CHECK(s.registerKind(ok, error));
        REQUIRE(TrackKinds::parse({{"id", "org.example.signal2"}, {"holds", {"signal"}}}, ok, error));
        ok.owner = "org.example";
        CHECK(!s.registerKind(ok, error));
        CHECK(error.find("signals.registerType") != std::string::npos);

        // A folder package that is a misfit is reported by the reload and not offered.
        const fs::path root = tempDir("misfit");
        writeKind(root / "tape", {{"id", "org.signalbox.examples.tape"}, {"holds", {"audio"}},
                                  {"slots", {{{"slot", 1}, {"kind", "faust"}, {"path", "tape.dsp"}}}}});
        std::vector<std::string> errors;
        CHECK(s.loadKindFolder(root.string(), errors) == 0);
        REQUIRE(errors.size() == 1);
        CHECK(errors[0].find("audio effect") != std::string::npos);
        fs::remove_all(root);
    }

    TEST_CASE("tracks saved with the old Tape and Faust drums example kinds open as audio and MIDI tracks") {
        Session s;
        const std::string a = s.addTrack("audio");
        const std::string m = s.addTrack("midi");
        json j = json::parse(s.toJson());
        for (auto& t : j["tracks"]) {
            if (t["id"] == a) t["kind"] = "org.signalbox.examples.tape";
            if (t["id"] == m) t["kind"] = "org.signalbox.examples.drums";
        }
        Session loaded;
        std::string error;
        REQUIRE(loaded.loadJson(j.dump(), "", error));
        const auto st = loaded.state();
        CHECK(trackById(st, a)->kind == "audio");
        CHECK(trackById(st, m)->kind == "midi");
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
