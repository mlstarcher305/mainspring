// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Session's mixer and export state, shared by Session.cpp,
// SessionMixing.cpp and SessionExport.cpp. Not a public header.
#pragma once

#include <algorithm>
#include <array>
#include <cstdio>
#include <deque>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

#include "signalbox/Session.h"
#include "signalbox/Wav.h"

namespace signalbox {

// Routing, automation and parameter values of one strip, by name: what is
// saved in the project and pushed into the engine.
// How one list of slots became another by a single slot going in or coming
// out (an undo or redo of adding or removing one), so the slots around it can
// keep running instead of being loaded again. `from` is the list now, `to` the
// list wanted; trailing empty slots don't count. Returns {+1, k} when a slot
// goes in at k, {-1, k} when slot k comes out, {0, 0} otherwise. Slots before
// `first` never move.
std::pair<int, int> slotListChange(const std::vector<SlotSpec>& from, const std::vector<SlotSpec>& to, int first);

// Drum racks (SessionDrums.cpp): the loader of slot kind "drums", and
// changing a loaded one in place (false when `p` is not a drum rack or the
// kit is unusable, so the slot loads afresh).
// `load` loads the effects on pads.
SlotLoadResult loadDrumSlot(const SlotSpec& spec, const DrumRack::LoadEffect& load);
bool applyDrumSlot(Processor* p, const SlotSpec& spec, const DrumRack::LoadEffect& load);

// The most slots a track or group may have (instrument and inserts).
inline constexpr size_t kMaxStripSlots = 128;

struct StripModel {
    std::string output;  // a group id, "out:N-M", "none"; "" goes to the main group
    std::array<SendInfo, kMaxSends> sends{};
    AutomationMode mode = AutomationMode::Read;
    bool automationOn() const { return mode != AutomationMode::Off; }
    std::vector<AutomationLaneInfo> lanes;
    // Lanes moved by hand while they played: they hold the hand-set value
    // until automation is re-enabled (saved with the project).
    std::set<std::string> overridden;
    std::map<std::string, float> params;  // "slot:id" -> value
    // Per slot (as many as the strip has; see fit()).
    std::vector<std::vector<ParameterInfo>> paramInfos;  // what each slot's processor offers
    std::vector<char> bypass;                            // 1 when bypassed
    std::vector<float> wet;                              // 0 dry .. 1 wet
    std::vector<std::string> key;                        // sidechain: the track whose signal it hears, "" for none
    std::vector<ModulatorInfo> modulators;               // see SessionModulation.cpp
    int nextModId = 1;
    // Makes the per-slot lists `n` long (new slots: not bypassed, fully wet).
    void fit(size_t n) {
        paramInfos.resize(n);
        bypass.resize(n, 0);
        wet.resize(n, 1.0f);
        key.resize(n);
    }
    // Takes slot `i` out of the per-slot lists.
    void eraseSlot(size_t i) {
        if (i < paramInfos.size()) paramInfos.erase(paramInfos.begin() + static_cast<long>(i));
        if (i < bypass.size()) bypass.erase(bypass.begin() + static_cast<long>(i));
        if (i < wet.size()) wet.erase(wet.begin() + static_cast<long>(i));
        if (i < key.size()) key.erase(key.begin() + static_cast<long>(i));
    }
};

// A group (see GroupInfo). Sum groups have a bus in the engine's mixer.
struct BusModel {
    std::string id;
    std::string name;
    std::string mode = "sum";  // "sum" or "vca"
    bool link = false;
    float intensity = 1.0f;
    int colour = 0;
    std::string port;
    int key = -1;  // in the engine's mixer; -1 until created there, and for vca groups
    float gain = 1.0f;
    float pan = 0.0f;
    bool muted = false;
    std::string clock;  // empty: the first clock
    // Per insert slot; as long as the bus's slot chain (see fitSlots()).
    std::vector<SlotSpec> slots = std::vector<SlotSpec>(Bus::kInsertSlots);
    std::vector<std::string> errors = std::vector<std::string>(Bus::kInsertSlots);
    std::vector<std::string> loadedNames = std::vector<std::string>(Bus::kInsertSlots);
    std::vector<Processor*> processors = std::vector<Processor*>(Bus::kInsertSlots);  // for saveState()
    void fitSlots(size_t n) {
        slots.resize(n);
        errors.resize(n);
        loadedNames.resize(n);
        processors.resize(n, nullptr);
    }
    StripModel strip;
};

// Modulators as saved in a project (SessionModulation.cpp). modulatorsFrom
// checks them; false with a reason when one is unusable.
nlohmann::json modulatorsJson(const std::vector<ModulatorInfo>& mods);
bool modulatorsFrom(const nlohmann::json& j, std::vector<ModulatorInfo>& out, int& nextId, std::string& error);

struct SessionMixer {
    std::map<std::string, StripModel> tracks;
    std::vector<BusModel> buses;  // every group, in the order they were made
    int busCounter = 0;    // ids b1.. (buses of old projects)
    int groupCounter = 0;  // ids g1..
    std::string mixTarget = "out:1-2";  // the outputs that are "the mix"
    const Engine* appliedTo = nullptr;

    BusModel* group(const std::string& id);  // "master" means the main group
    const BusModel* group(const std::string& id) const;
    // The group that new tracks go to: the first one going straight to the
    // mix outputs (normally "Main"); "" when there is none.
    std::string mainGroup() const;
    // Where a strip's output goes, with "" resolved to the main group.
    std::string outputOf(const std::string& strip) const;
    std::string resolvedOutput(const std::string& output) const;
    // Whether `child` is inside `group`, at any depth.
    bool inside(const std::string& child, const std::string& group) const;
    // Direct children of a group: tracks (in track order), then groups.
    std::vector<std::string> children(const Session& s, const std::string& group) const;

    // Controls (SessionControls.cpp).
    std::map<std::string, std::vector<ControlSpec>> pinned;    // strip -> controls added by hand
    std::map<std::string, std::vector<ControlSpec>> declared;  // strip -> an extension track kind's list
    std::map<std::string, std::map<std::string, float>> values;  // strip -> target -> value (port:, value:)

    // Automation (SessionAutomation.cpp).
    // What message-thread lanes last set: strip -> target -> value.
    std::map<std::string, std::map<std::string, float>> autoNow;
    // A lane being recorded from a control moved by hand.
    struct Recording {
        std::string strip, target;
        double startQ = 0.0, lastQ = 0.0;
        float startValue = 0.0f;  // what the strip had before (the lane, or the hand-set value)
        float value = 0.0f;       // the control's value now
        std::vector<AutomationPoint> points;
        bool held = false;        // a front end holds the control (touchControl)
        int64_t lastChangeMs = 0;
        bool changed = false;     // moved since it started (write mode records untouched lanes too)
    };
    std::map<std::string, Recording> recordings;  // "strip\ntarget"
    std::set<std::string> held;                   // "strip\ntarget" held by a front end
    bool wasPlaying = false;
    bool followClips = true;  // moving or copying a clip takes the automation under it along
    struct Learned {
        std::string strip, control;
        int channel = 1, cc = 0;
        // An OSC address instead of a MIDI controller ("/1/fader1"); empty for MIDI.
        std::string osc;
    };
    std::vector<Learned> learned;

    // A strip resolved against the running engine.
    struct Ref {
        StripModel* model = nullptr;
        BusModel* bus = nullptr;  // for buses and master
        StripMix* mix = nullptr;
        std::vector<Slot*> slots;
        int clockIndex = 0;
        bool isTrack = false;
    };
    static Ref find(Session& s, const std::string& id);
    // A group's intensity now: its lane's while one plays, else the hand value.
    float intensityOf(const BusModel& b) const;
    // What modulators add to groups' intensities now (routes "intensity:GROUP"
    // on any strip), by group id.
    static std::map<std::string, float> intensityShifts(Session& s);
    static void push(Session& s, const std::string& id);
    // Modulation (SessionModulation.cpp): what a strip's modulators come to
    // in the engine, and pushing again the strips whose modulators listen to
    // or follow `source` after it changed.
    static std::unique_ptr<ModulationSet> modulation(Session& s, const Ref& r, const std::string& id);
    static void pushModulationOf(Session& s, const std::string& source);
    static void pushAll(Session& s);
    // Sidechain: the order tracks render in, so each key renders before the
    // tracks that listen to it.
    static void pushRenderOrder(Session& s);
    // Before a group's bus goes away: every device listening to it lets go
    // (the setting stays unless `forget`, which also clears it).
    static void unhookGroupKey(Session& s, const std::string& group, bool forget);
    // Would `listener` hearing `source` make a loop (through other keys)?
    bool keyLoop(const std::string& listener, const std::string& source) const;
    // Outputs, VCA gains and the mix pair of every strip.
    static void pushRouting(Session& s);
    // Where a strip's audio really goes: past vca groups (which have no audio
    // of their own) to the first sum group, a pair of outputs, or nowhere;
    // and the gain of the vca groups on the way.
    static void routeOne(Session& s, const std::string& id, StripMix& mix);
    // Makes a bus `n` insert slots long, in the engine and the model.
    static void fitBusSlots(Session& s, BusModel& b, int n);
    static bool loadBusSlot(Session& s, BusModel& b, int slot, const SlotSpec& spec, std::string& error,
                            bool inPlace = true);
};

struct SessionExporter {
    // Collects every strip's signal while rendering, spooled to raw float
    // files (interleaved stereo) so long exports don't sit in memory.
    struct Tap : MixTap {
        struct Stream {
            std::FILE* file = nullptr;
            std::string path;
            int latency = -1;
        };
        std::map<std::string, Stream> streams;  // "mix", "track:<id>", "group:<id>"
        std::vector<std::string> trackIds;
        std::map<int, std::string> busIds;
        bool stems = false;
        std::vector<std::string> groups;  // bounced even without stems
        int mixPair = 0;
        std::string spoolDir;
        bool failed = false;
        std::vector<float> interleaved;
        void strip(int kind, int index, const float* const* audio, int, int n, int latency) override {
            std::string key;
            if (kind == 2 && index == mixPair) key = "mix";
            else if (kind == 1 && busIds.count(index) &&
                     (stems || std::find(groups.begin(), groups.end(), busIds[index]) != groups.end()))
                key = "group:" + busIds[index];
            else if (!stems) return;
            else if (kind == 0 && index >= 0 && index < static_cast<int>(trackIds.size()))
                key = "track:" + trackIds[static_cast<size_t>(index)];
            else return;
            Stream& s = streams[key];
            if (s.latency < 0) s.latency = latency;
            if (!s.file) {
                s.path = spoolDir + "/" + std::to_string(streams.size()) + ".f32";
                s.file = std::fopen(s.path.c_str(), "wb");
                if (!s.file) {
                    failed = true;
                    return;
                }
            }
            interleaved.resize(static_cast<size_t>(n) * 2);
            for (int i = 0; i < n; ++i) {
                interleaved[static_cast<size_t>(i) * 2] = audio[0][i];
                interleaved[static_cast<size_t>(i) * 2 + 1] = audio[1][i];
            }
            if (std::fwrite(interleaved.data(), sizeof(float), interleaved.size(), s.file) != interleaved.size())
                failed = true;
        }
        void close() {
            for (auto& [k, s] : streams)
                if (s.file) {
                    std::fclose(s.file);
                    s.file = nullptr;
                }
        }
        void removeSpool();  // closes and deletes the spool folder
        ~Tap() override { removeSpool(); }
        Tap() = default;
        Tap(const Tap&) = delete;
        Tap& operator=(const Tap&) = delete;
    };

    // Listening instead of exporting (levelByListening): how loud each track
    // is before its fader, over the blocks where it sounds at all.
    struct Ear : MixTap {
        struct Heard {
            double sum = 0.0;  // of the mean squares of the blocks that count
            int64_t blocks = 0;
            std::vector<float> peaks;  // the highest sample of every block, silent ones too
        };
        std::vector<Heard> tracks;
        void strip(int kind, int index, const float* const* audio, int, int n, int) override {
            if (kind != 3 || index < 0 || index >= static_cast<int>(tracks.size()) || n <= 0) return;
            double energy = 0.0;
            float peak = 0.0f;
            for (int i = 0; i < n; ++i) {
                energy += 0.5 * (double(audio[0][i]) * audio[0][i] + double(audio[1][i]) * audio[1][i]);
                peak = std::max(peak, std::max(std::abs(audio[0][i]), std::abs(audio[1][i])));
            }
            tracks[static_cast<size_t>(index)].peaks.push_back(peak);
            energy /= n;
            if (energy < 1e-6) return;  // under -60 dB: the track rests here
            tracks[static_cast<size_t>(index)].sum += energy;
            ++tracks[static_cast<size_t>(index)].blocks;
        }
    };
    std::unique_ptr<Ear> ear;
    std::vector<std::string> earIds;   // the offline session's tracks, in the tap's order
    std::vector<std::string> earOnly;  // the tracks to level; empty for all
    double earFrom = 0.0;              // seconds, where the listen starts
    Session::ListenStatus listen;

    ExportOptions options;
    ExportStatus status;
    std::unique_ptr<Session> offline;
    std::unique_ptr<Tap> tap = std::make_unique<Tap>();
    std::map<std::string, std::string> names;  // stream key -> file label
    bool rendering = false;
    int64_t frames = 0;    // to keep, from the start
    int64_t rendered = 0;  // so far
    int latency = 0;
};

// Live-coded modules (Faust code, WebAssembly): watched for changes on disk
// and given a CPU budget, so one that runs too long is bypassed.
inline bool isLiveModule(const std::string& kind) { return kind == "faust" || kind == "wasm"; }

// Freezing and bouncing (SessionFreeze.cpp).
// Collects one track's signal before its fader, in memory.
struct FreezeTap : MixTap {
    std::vector<float> left, right;
    int latency = -1;
    void strip(int kind, int index, const float* const* audio, int, int n, int lat) override {
        if (kind != 3 || index != 0) return;
        if (latency < 0) latency = lat;
        left.insert(left.end(), audio[0], audio[0] + n);
        right.insert(right.end(), audio[1], audio[1] + n);
    }
};

struct FreezeJob {
    std::string trackId;
    bool bounce = false;
    std::unique_ptr<Session> offline;
    FreezeTap tap;
    int64_t frames = 0;  // to keep, from the start
    bool rendering = false;
    double progress = 0.0;
    // Bounce in place of part of a track (SessionClipOps.cpp): renders from
    // `from` seconds; [from, to) is the range its source is cut out of.
    bool range = false;
    double from = 0.0, to = 0.0;
    std::vector<std::string> clips;  // only these clips; empty: all
    bool sameTrack = false;
    int source = 0;  // Session::BounceRange::Source
};

struct SessionFreezer {
    std::deque<FreezeJob> jobs;  // the first one renders
    FreezeJob* find(const std::string& id) {
        for (auto& j : jobs)
            if (j.trackId == id) return &j;
        return nullptr;
    }
};


// The notes and controllers of a MIDI clip as they are heard, in quarters
// from the clip start (SessionClipOps.cpp).
void heardContent(const Clip& c, std::vector<ClipNote>& notes, std::vector<ClipControl>& controls);

}  // namespace signalbox
