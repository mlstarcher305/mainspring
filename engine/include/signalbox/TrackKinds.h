// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cstdint>
#include <map>
#include <nlohmann/json_fwd.hpp>
#include <set>
#include <string>
#include <vector>

#include "signalbox/Signals.h"

namespace signalbox {

// A track kind says what a kind of track is: what it holds, what it listens
// to, what it starts with, and how front ends show and edit it. Audio, MIDI
// and signal tracks are three kinds like any other. They come as bundled
// packages in the same format anyone can write (kinds/*/signalbox-kind.json),
// and can be turned off or replaced by a package with the same id.
//
// The core keeps the parts every kind is built from, and plays them the same
// way for every kind: clips (audio and MIDI), inputs, the instrument and
// insert slots (where real-time code runs: built-ins, Faust, WebAssembly,
// plugins), signal lanes sent to output ports, and the mixer strip. A kind
// picks and sets up those parts; it never adds native code to the core.
struct TrackKindDef {
    std::string id;           // "audio", "midi", "signal", "com.example.tape"
    std::string name;         // "Audio"; new tracks are called "<name> 1", "<name> 2", ...
    std::string description;  // one sentence for menus and browsers

    // What its tracks hold: clip types "audio" and "midi", or "signal" for
    // lanes of curves and cues sent to an output port. Front ends offer
    // these; the core plays whatever a track holds.
    std::vector<std::string> holds;
    // Inputs a new track listens to: the first audio input, all MIDI inputs.
    bool audioInput = false;
    bool midiInput = false;
    std::string monitor = "auto";  // "off", "auto" or "on"
    float gain = 0.8f;             // starting fader, linear
    // How its tracks play audio clips that follow the tempo: "stretch"
    // (pitch kept) or "varispeed" (pitch follows speed, like tape). A part
    // of the core every kind can pick, as it picks slots and inputs.
    std::string player = "stretch";

    // What a new track starts with in its slots (0 the instrument, 1..4 the
    // inserts). A relative `path` is inside the kind's folder.
    struct StartSlot {
        int slot = 0;
        std::string kind;  // as SlotSpec: builtin, faust, wasm, plugin
        std::string name;
        std::string path;
        std::string code;
        std::string pluginId;
    };
    std::vector<StartSlot> slots;
    // Whether its tracks have a MIDI-effect chain in front of the
    // instrument ("midiEffects": true/false, or a list of effects new tracks
    // start with, in order; `slot` is unused there). Defaults to on for
    // kinds that hold MIDI.
    bool midiEffectChain = false;
    std::vector<StartSlot> midiEffects;

    // For kinds that hold signal lanes: the lanes, port and loop a new track
    // starts with.
    SignalTrack signal;

    // How front ends show it. `editor` is what opens on a clip or lane:
    // "piano-roll", "audio", "signal-lanes", "none", or "panel:<extension id>"
    // for an extension's own panel. `lane` is how the arrange lane is drawn:
    // "notes", "waveform", "signal" or "blocks". `colour` is "#rrggbb", or ""
    // for the theme's colour for what it holds.
    std::string editor;
    std::string lane;
    std::string colour;

    // The mixer strip's controls, as mixer.declareControls takes them (JSON
    // text of an array); "" for the standard gain, pan, mute, solo and sends.
    std::string controls;

    // Where it came from. Filled in by the registry, not by the package.
    std::string owner;   // "bundled", "folder" or the extension that registered it
    std::string folder;  // the package folder, "" when none

    bool holdsSignal() const;
    bool holdsAudio() const;
    bool holdsMidi() const;
};

// The kinds a Session offers. Bundled kinds are always there underneath;
// folders and extensions add kinds on top, and a kind with an id already
// taken replaces it (until its owner goes away). Turning a kind off hides it
// from "Add track" without touching tracks that already use it.
class TrackKinds {
public:
    TrackKinds();

    // The JSON form of a package's signalbox-kind.json. parse() fills `error`
    // and returns false when something is wrong; unknown keys are ignored.
    static bool parse(const nlohmann::json& j, TrackKindDef& out, std::string& error);
    static nlohmann::json toJson(const TrackKindDef& def);
    static bool validId(const std::string& id);

    // Says why a definition is not a track kind at all, or "" when it is one.
    // A kind is for a new sort of content or a new way to edit it. One that
    // holds the same things as a bundled kind and opens the same editor is
    // that kind with a different starting setup (an effect, an instrument, a
    // strip): the sound belongs in an instrument, effect or MIDI-effect
    // module that loads on any track. The text names where each part goes.
    // A definition with a bundled kind's own id replaces it and is fine.
    // docs/EXTENDING.md has the whole rule.
    std::string misfit(const TrackKindDef& def) const;

    // Adds a kind on top of the others. The same owner adding the same id
    // again replaces its own definition in place. Refuses a misfit (above).
    bool add(TrackKindDef def, std::string& error);
    // Removes every kind an owner added; anything it covered shows again.
    // Returns true if anything changed.
    bool removeOwned(const std::string& owner);
    // Removes one owner's layer of one kind.
    bool remove(const std::string& id, const std::string& owner);
    // Reads each subfolder of `dir` that has a signalbox-kind.json. Kinds
    // from an earlier call with the same folder are replaced. Problems go in
    // `errors`; good packages still load.
    int loadFolder(const std::string& dir, std::vector<std::string>& errors);
    // Packages the last loadFolder found and did not take: unreadable ones
    // and ones that are not a track kind (misfit). Front ends list them with
    // the reason, so a person can see why a package is missing from "Add
    // track" and remove it.
    struct Refused {
        std::string folder;  // the package folder
        std::string id;      // its id when it could be read, else the folder's name
        std::string name;
        std::string error;
    };
    const std::vector<Refused>& refused() const { return refused_; }

    // The kind in effect for an id, or null. Disabled kinds are still found:
    // tracks that use them keep working.
    const TrackKindDef* find(const std::string& id) const;
    // Every kind in effect, bundled ones first, then in the order added.
    std::vector<TrackKindDef> list() const;
    // The definition an id would fall back to without its top layer, if any
    // (what a replaced bundled kind was).
    const TrackKindDef* replaced(const std::string& id) const;

    bool setEnabled(const std::string& id, bool on);
    bool enabled(const std::string& id) const { return disabled_.count(id) == 0; }
    std::vector<std::string> disabled() const { return {disabled_.begin(), disabled_.end()}; }
    void setDisabled(const std::vector<std::string>& ids) { disabled_ = {ids.begin(), ids.end()}; }

    // Goes up whenever the list changes, so front ends can rebuild menus.
    uint64_t revision() const { return revision_; }

private:
    std::vector<std::string> order_;                         // ids, first seen first
    std::map<std::string, std::vector<TrackKindDef>> layers_;  // bottom .. top
    std::set<std::string> disabled_;
    std::vector<Refused> refused_;
    uint64_t revision_ = 1;
};

}  // namespace signalbox
