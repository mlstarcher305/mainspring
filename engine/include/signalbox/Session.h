// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <span>
#include <string>
#include <thread>
#include <vector>

#include "signalbox/Quantize.h"
#include "signalbox/Clip.h"
#include "signalbox/DrumRack.h"
#include "signalbox/Scales.h"
#include "signalbox/TimeMap.h"
#include "signalbox/Engine.h"
#include "signalbox/MixerTypes.h"
#include "signalbox/Preview.h"
#include "signalbox/Retire.h"
#include "signalbox/Signals.h"
#include "signalbox/TrackKinds.h"

namespace signalbox {

struct RackSpec;

// What goes in a slot. `kind` picks the loader that builds it:
//   ""        empty slot
//   "builtin" a built-in instrument by `name` (synth, click, test-tone)
//   "faust"   Faust code from `path` (a .dsp file, reloaded when it changes
//             if `watch` is set) or from `code`
//   "plugin"  a VST3 or AudioUnit, identified by `pluginId` (the app's loader);
//             with `sandbox` it runs in its own process (crash-safe)
// Front ends can register more kinds.
struct SlotSpec {
    std::string kind;
    std::string name;
    std::string path;
    std::string code;
    std::string pluginId;
    bool watch = true;
    bool sandbox = false;  // plugins: run in a separate process
    // Saved internal state (Processor::saveState), applied when it loads.
    // Not part of what makes two specs "the same" slot contents.
    std::string state;

    bool empty() const { return kind.empty(); }
};

// What a device holds, to copy it somewhere else: its spec with its saved
// state, the parameter values set (by parameter id), on/off and wet/dry.
struct DeviceCopy {
    SlotSpec spec;
    std::map<std::string, float> params;
    bool bypass = false;
    float mix = 1.0f;
    bool instrument = false;  // it makes sound from notes (goes in an instrument slot)
};

struct SlotLoadResult {
    std::unique_ptr<Processor> processor;
    std::string error;
};
using SlotLoader = std::function<SlotLoadResult(const SlotSpec&, double sampleRate, int maxBlockSize)>;

// Shorthand for the ids of the three bundled track kinds. Tracks carry their
// kind as a string id (see TrackKinds.h); any registered kind works.
enum class TrackKind { Audio, Midi, Signal };

const char* trackKindName(TrackKind k);
const char* monitorModeName(MonitorMode m);
const char* clipPlayerName(ClipPlayer p);
// "stretch" or "varispeed"; false for anything else.
bool clipPlayerFromString(const std::string& s, ClipPlayer& out);

// ---- State snapshot. Plain values, safe to copy and keep.

struct SlotInfo {
    int index = 0;  // 0 is the instrument slot, 1..4 the inserts
    SlotSpec spec;
    std::string loadedName;  // processor name once loaded
    std::string error;       // last load error, if any
    bool loading = false;
    bool bypassedForCpu = false;
};

// One effect in a track's MIDI-effect chain (in front of the instrument).
// Its spec is a SlotSpec like any slot's: "builtin" (arpeggiator, chord,
// scale, note-length), "wasm" (a module with "midiEffect": true in its
// meta), "plugin" (an AU MIDI FX or a VST3 that plays MIDI out).
struct MidiEffectInfo {
    int index = 0;
    SlotSpec spec;
    bool bypass = false;
    std::string loadedName;  // the effect's name once loaded
    std::string error;       // last load error, if any
    bool loading = false;
    struct Param {
        ParameterInfo info;
        float value = 0.0f;
    };
    std::vector<Param> params;
};

struct TrackInfo {
    std::string id;
    std::string name;
    std::string kind = "midi";  // the track kind's id
    // From the track kind, for front ends (see TrackKindDef). When the kind
    // is not installed these are worked out from what the track holds.
    std::string kindName;
    std::string editor;
    std::string lane;
    std::string colour;
    bool holdsSignal = false;  // signal lanes rather than clips
    std::vector<std::string> holds;  // what it holds: "audio", "midi" or "signal"
    bool holdsType(const char* what) const { return std::find(holds.begin(), holds.end(), what) != holds.end(); }
    std::string clock;
    float gain = 0.8f;
    float pan = 0.0f;
    bool muted = false;
    bool solo = false;
    bool armed = false;
    MonitorMode monitor = MonitorMode::Auto;
    int inputLeft = -1;
    int inputRight = -1;
    bool midiInput = false;
    ClipPlayer player = ClipPlayer::Stretch;  // how tempo-following audio clips play
    Groove groove;  // swing on the track's MIDI
    int mpeBendRange = 48;  // semitones of a full bend for notes with their own expression
    // The track's own colour: 0 to 5, one of the theme's six (the ones clocks,
    // groups and markers use), or -1 for its kind's colour.
    int colourIndex = -1;
    std::string midiOutput;     // MIDI output the track also plays into ("" for none)
    int midiOutputChannel = 0;  // 1-16 forces a channel, 0 keeps each message's own
    float peak = 0.0f;
    float inputPeak = 0.0f;  // the live audio input, before anything else (input meters)
    std::vector<Clip> clips;  // audio clips share their sample data
    std::vector<SlotInfo> slots;
    // The MIDI-effect chain. `midiEffectChain` says whether the track's kind
    // offers one (kinds that hold MIDI do unless they say otherwise).
    bool midiEffectChain = false;
    std::vector<MidiEffectInfo> midiEffects;
    SignalTrack signal;  // lanes, for signal tracks
    // Freezing (SessionFreeze.cpp): a frozen track plays a render of itself
    // and its instrument and inserts stop running. `frozenClip` is that render.
    bool frozen = false;
    bool frozenStale = false;   // clips or slots changed since it was frozen
    double freezing = -1.0;     // 0..1 while a freeze or bounce renders, else -1
    std::optional<Clip> frozenClip;
};

// How hard the audio callback is working. Loads are fractions of the time
// one block lasts (1 = all of it, so above 1 the audio can't keep up).
struct PerformanceInfo {
    double sampleRate = 48000.0;
    int blockSize = 0;          // frames in the last callback
    double load = 0.0;          // whole callback, smoothed over about 0.1 s
    double peakLoad = 0.0;      // worst single callback since the last reset
    int64_t blocks = 0;         // callbacks since the last reset
    int64_t lateBlocks = 0;     // callbacks that took longer than they last
    int64_t dropouts = -1;      // the device's own count of dropouts, -1 when it doesn't say
    struct TrackLoad {
        std::string id;
        double load = 0.0;      // clips, instrument and inserts of this track
        double peakLoad = 0.0;
    };
    std::vector<TrackLoad> tracks;
};

// A change of key along a clock: from `quarter` on, this root (0-11) and
// scale id hold. An empty scale means no key from there.
struct KeyChange {
    double quarter = 0.0;
    int root = 0;
    std::string scale;
    bool operator==(const KeyChange&) const = default;
};

struct ClockInfo {
    std::string id;
    double bpm = 120.0;      // tempo now (follows tempo changes and links)
    double baseBpm = 120.0;  // the clock's own first tempo
    int numerator = 4;       // meter now
    int denominator = 4;
    Meter baseMeter;
    // Tempo and meter changes along the clock (the first of each is the base).
    // A linked clock takes its tempo from its parent; its meters still apply.
    std::vector<TempoPoint> tempos;
    std::vector<MeterPoint> meters;
    std::shared_ptr<const TimeMap> map;  // the same, ready to ask about bars
    std::string linkedTo;  // empty when free
    double ratio = 1.0;
    double quarter = 0.0;  // position now
    // The key content on this clock is in: root 0-11 (C = 0) and a scale id
    // from Scales.h. An empty scale means the clock has no key.
    int keyRoot = 0;
    std::string keyScale;
    // Key changes after the start, by quarter; each holds until the next.
    std::vector<KeyChange> keyChanges;
    // The tuning notes on this clock play in (see Tuning.h); not active = twelve equal steps.
    Tuning tuning;
    // The chords along the clock, by quarter; each lasts until the next.
    std::vector<ChordPoint> chords;
    // The key in force at a quarter: root, and the scale id ("" = none).
    std::pair<int, std::string> keyAt(double q) const {
        std::pair<int, std::string> key{keyRoot, keyScale};
        for (const auto& k : keyChanges)
            if (k.quarter <= q + 1e-9) key = {k.root, k.scale};
        return key;
    }
    // Whether names at a quarter are written with flats (see keySpellsFlat).
    bool flatsAt(double q) const {
        const auto key = keyAt(q);
        return keySpellsFlat(key.first, key.second);
    }
};

struct TransportInfo {
    bool playing = false;
    bool recording = false;
    int64_t positionSamples = 0;
    double positionSeconds = 0.0;
    bool loopEnabled = false;
    double loopStartSeconds = 0.0;
    double loopEndSeconds = 0.0;
    // Punch: Record only records inside this range (see Engine::setPunch).
    bool punchEnabled = false;
    double punchInSeconds = 0.0;
    double punchOutSeconds = 0.0;
    int countInBars = 0;     // bars clicked before a recording starts from stopped
    bool metronome = false;  // a click on each beat of the first clock while playing
    // Where the metronome and count-in click: the left output of the pair
    // (1 = outputs 1-2), its level in dB, and the clock the metronome
    // follows (empty: the first).
    int clickOutput = 1;
    double clickLevelDb = 0.0;
    std::string clickClock;
    // Record was pressed and has not started: counting in, or playing up to
    // the punch-in point. `countInLeftSeconds` is above 0 while counting in.
    bool recordWaiting = false;
    double countInLeftSeconds = 0.0;
};

struct SessionState {
    double sampleRate = 48000.0;
    TransportInfo transport;
    std::vector<ClockInfo> clocks;
    std::vector<TrackInfo> tracks;
    std::string projectPath;  // the project folder, empty if never saved
    bool dirty = false;
};

// A named place on the timeline ("Verse", "Chorus"), in seconds from the
// start, so it means the same on every clock. Saved as "markers" in
// project.json, sorted by time.
// A project template: see Session::templates().
struct TemplateInfo {
    std::string id;    // built-in: its file name; a person's: the folder's name
    std::string name;
    std::string description;
    bool builtin = false;
};

struct MarkerInfo {
    std::string id;
    std::string name;
    double seconds = 0.0;
    int colour = -1;  // index into the theme's clock colours; -1 for the default
    // Its end marker, when it has one: its section (and cue) ends here rather
    // than at the next marker. -1 for none (a classic marker). Always after
    // `seconds`; sections with ends may leave gaps or overlap.
    double end = -1.0;
};

// A cue in the cue list (live playback): it plays from its marker to its
// end (another marker, or by default the next marker in time), then does its
// follow action. Markers and cues are one thing to the user: every marker has
// at least one cue (adding a marker adds its cue, in time order), and removing
// a marker's last cue removes the marker. The list's order is the play order,
// so a song can be played in another order than the timeline's or repeat a
// section (more cues for one marker). Saved as "cues" in project.json.
enum class CueFollow {
    Next,  // play the next cue in the list
    Stop,  // stop, ready at the next cue
    Wait,  // stop, then play the next cue after `wait` seconds
    Loop,  // play this cue (or bars loopFrom..loopTo of it) again until Go (a vamp)
};
struct CueInfo {
    std::string id;
    std::string marker;     // where it starts
    std::string endMarker;  // where it ends; "" for the next marker in time
    std::string name;       // "" to show the marker's name
    CueFollow follow = CueFollow::Next;
    double wait = 0.0;      // seconds, for Wait
    bool skip = false;      // stays in the list (its marker stays a cue) but Go and follow pass over it
    // For Loop: vamp bars loopFrom..loopTo (counted from 1, the bar its marker
    // is in, on the first clock; both ends included) instead of the whole cue.
    // The cue plays from its start to the end of bar loopTo, then repeats
    // loopFrom..loopTo until Go. 0 and 0 loop the whole cue.
    int loopFrom = 0, loopTo = 0;
};
// Where the playhead is in the cue list.
struct CueState {
    std::string current;  // the cue playing (or ready to play), "" for none
    std::string queued;   // a jump waiting for its moment
    std::string queuedWhen;  // "bar" or "end"
    double waitLeft = -1.0;  // seconds until a Wait plays, -1 when not waiting
    bool playing = false;
    double startSeconds = -1.0, endSeconds = -1.0;  // the current cue's span (-1: none / no end)
    double positionSeconds = 0.0;
};

// A recording in progress on one armed track, so front ends can draw it as
// it grows (Session::liveTakes). Times are seconds on the timeline.
struct LiveTake {
    std::string trackId;
    bool audio = false;        // records the audio input (else only MIDI)
    double startSeconds = 0.0; // where this take, or the current pass of a loop recording, starts
    double endSeconds = 0.0;   // where recording is now
    int pass = 1;              // loop recording: the pass being recorded, from 1
    bool looping = false;      // the loop was on when recording started
    double loopStartSeconds = 0.0, loopEndSeconds = 0.0;
    // Audio of the current pass from startSeconds: the loudest sample in each
    // `peakSeconds`, over both channels.
    std::vector<float> peaks;
    double peakSeconds = 0.0;
    struct Note {
        double start = 0.0;
        double end = -1.0;  // -1 while the key is still down
        int pitch = 60;
        float velocity = 0.0f;
    };
    // Every note so far. A loop recording plays its passes over the same
    // stretch of time, so their notes overlap there (they become one clip).
    std::vector<Note> notes;
};

// Something changed. Listeners are called on the message thread.
struct SessionEvent {
    enum class Kind { Transport, Clocks, Tracks, Track, Clips, Slot, Project, Recorded, Error, Mixer, Export, Show };
    Kind kind = Kind::Project;
    std::string trackId;
    int slot = -1;
    std::string message;
};

// The one place front ends drive Signalbox from: the desktop app, the public
// API server and tests all go through a Session.
//
// A Session owns the engine and a model of the project: clocks, tracks,
// clips, slot contents. Every method is for the message thread (one thread),
// except process(), which the audio callback calls. Slow work (compiling
// Faust, loading audio files is synchronous for now) happens off the audio
// thread; results arrive in idle(), which the front end calls every 20 to
// 50 ms, together with recordings and garbage collection.
//
// Tracks, clocks and clips are named by string ids that stay the same while
// the project is open and are saved in the project file.
class Session {
public:
    static constexpr int kInstrumentSlot = 0;
    // Slots a new track starts with (the instrument and four inserts). A
    // track can have any number up to kMaxSlots: setting a slot past the
    // last adds slots, removeSlot() takes one out.
    static constexpr int kNumSlots = 1 + Track::kInsertSlots;
    static constexpr int kMaxSlots = 128;

    Session();
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    // ---- audio device
    // Call when the device starts or changes; audio must not be running.
    void prepare(double sampleRate, int maxBlockSize, int numInputs, int numOutputs);
    // Audio thread.
    void process(const float* const* in, int numInputs, float* const* out, int numOutputs, int numFrames,
                 std::span<const MidiEvent> midiIn = {});
    // Round-trip latency of the device, taken off audio recordings, and its
    // output latency, taken off MIDI recordings.
    void setLatency(int roundTripSamples, int outputSamples);
    // The device's dropout count since it opened (from the audio device; -1
    // when it doesn't report one). Front ends call it now and then.
    void setDeviceDropouts(int64_t total);
    // CPU load, late callbacks and dropouts; see PerformanceInfo.
    PerformanceInfo performance() const;
    // Starts the peaks and counts again (dropouts count from here too).
    void resetPerformance();
    int numInputs() const { return numInputs_; }

    // ---- message thread housekeeping
    void idle();
    int addListener(std::function<void(const SessionEvent&)> listener);
    void removeListener(int id);
    void registerSlotLoader(const std::string& kind, SlotLoader loader, bool runOnMessageThread = false);

    SessionState state() const;
    Engine& engine() { return *engine_; }

    // ---- transport
    void play();
    void stop();
    void record(bool on);
    // Punch in and out: with it on, Record only records between the two
    // points; before the first it plays and waits, after the second it plays
    // on. Saved with the project and undoable, like the loop.
    bool setPunch(bool enabled, double inSeconds, double outSeconds);
    // Bars counted in before a recording that starts from stopped (0 to 8,
    // 0 for none), and the metronome. Both are saved with the project.
    bool setCountIn(int bars);
    void setMetronome(bool on);
    // Routes the click: `output` is the left output of a pair (1 = outputs
    // 1-2, 3 = outputs 3-4: in-ears, a monitor mix), `levelDb` from -60 to
    // 12, `clockId` the clock the metronome follows (empty: the first).
    // Saved with the project. False when a value is out of range or the clock unknown.
    bool setClick(int output, double levelDb, const std::string& clockId);
    // The takes being recorded right now (empty when not recording).
    std::vector<LiveTake> liveTakes() const;
    void locateSeconds(double seconds);
    void setLoop(bool enabled, double startSeconds, double endSeconds);
    // Launch quantize: "none", "1/4", "1/2", "1bar", "2bars", "4bars" or
    // "8bars". While playing, locates, Stop and cue jumps wait for the next
    // boundary of the first clock (see Engine::setLaunchQuantize). Saved with
    // the project; not an undo step.
    bool setLaunchQuantize(const std::string& mode);
    std::string launchQuantize() const;
    // A quantized locate or stop waiting for its boundary.
    struct PendingTransport {
        std::string kind;            // "", "locate" or "stop"
        double atSeconds = -1.0;     // when it happens
        double targetSeconds = -1.0; // where a locate goes
    };
    PendingTransport pendingTransport() const;

    // ---- clocks
    std::string addClock(double bpm = 120.0, int numerator = 4, int denominator = 4, const std::string& id = {});
    bool setTempo(const std::string& clock, double bpm);
    bool setMeter(const std::string& clock, int numerator, int denominator);
    // The key of everything on a clock: a root (0-11, C = 0) and a scale id
    // from Scales.h. An empty scale clears the key. Scale effects set to
    // follow the clock use it, and the piano roll shows it.
    bool setClockKey(const std::string& clock, int root, const std::string& scale, std::string& error);
    // The tuning of everything on a clock (see Tuning.h): what its tracks play (clips, MIDI effects, live
    // notes) sounds where the tuning puts it, each note on a channel of its own with a bend, the way notes
    // with expression do. A tuning that is not active goes back to twelve equal steps.
    bool setClockTuning(const std::string& clock, Tuning tuning, std::string& error);
    // Key changes along a clock: from each one's quarter (more than 0) on,
    // that key holds; an empty scale is a stretch with no key. The key from
    // setClockKey holds from the start. The whole list is replaced; an empty
    // one clears it. Scale effects that follow the clock change with it.
    bool setKeyChanges(const std::string& clock, std::vector<KeyChange> changes, std::string& error);
    static constexpr int kMaxKeyChanges = 1024;
    // The chords along a clock: each holds from its quarter until the next
    // (type "none" is a stretch with no chord). The whole list is replaced;
    // an empty one clears it. Scale effects set to Chord follow them and
    // editors show them. One undo step.
    bool setChords(const std::string& clock, std::vector<ChordPoint> chords, std::string& error);
    // Writes chords by name from `at` (a quarter of the clock) on: "C Am | F G7".
    // See parseChordText. The bars are as long as the clock's meter at `at`
    // makes them. Chords already inside the stretch the text covers are
    // replaced; the rest stay, and with chords further on, a chord the stretch
    // cut into picks up again where the text ends. One undo step. `end` is where the text ended.
    bool writeChords(const std::string& clock, const std::string& text, double at, double& end, std::string& error);
    static constexpr int kMaxChords = 4096;
    // Links `clock` to `parent` at a tempo ratio from the parent's next bar.
    bool link(const std::string& clock, const std::string& parent, double ratio);
    bool unlink(const std::string& clock);
    // Tempo and meter changes along a clock. Each list is complete: its
    // first point is the clock's base tempo (or meter) at quarter 0 (bar 0).
    // Tempo points may ramp to the next point. Meter points sit on bars,
    // counted from 0.
    bool setTempoMap(const std::string& clock, std::vector<TempoPoint> points);
    // A ritardando: over the last `bars` (1 to 8) bars before the end of the
    // clock's last clip the tempo falls in a straight line to `percent` (30
    // to 95) of what it is where the slowing starts, as two tempo points
    // (a ramp). Refuses a linked clock, a clock with no clips, and a clock
    // whose tempo already changes in or after those bars. Markers are in
    // seconds: one that lies after the start of the slowing no longer sits on
    // its bar. Returns the quarter the slowing starts at, or -1 and an error.
    // One undo step, "Slow down into the end".
    double slowIntoEnd(const std::string& clock, int bars, double percent, std::string& error);
    bool setMeterMap(const std::string& clock, std::vector<MeterPoint> points);
    // The map a clock follows for bars and meters (and tempo, when free).
    std::shared_ptr<const TimeMap> clockMap(const std::string& clock) const;

    // ---- tracks
    // Adds a track of a registered, enabled kind ("audio", "midi", "signal",
    // or any other kind's id). Returns "" for an unknown or disabled kind.
    std::string addTrack(const std::string& kind, const std::string& name = {}, const std::string& clock = {});
    std::string addTrack(TrackKind kind, const std::string& name = {}, const std::string& clock = {}) {
        return addTrack(std::string(trackKindName(kind)), name, clock);
    }
    // A metronome: a MIDI track that clicks every beat of its clock's meter.
    std::string addClickTrack(const std::string& clock = {});
    bool removeTrack(const std::string& id);
    bool moveTrack(const std::string& id, int newIndex);
    // A copy of a track right below it: the same kind, clock, sounds and
    // their settings, MIDI effects, mix strip (level, pan, output, sends,
    // automation, modulators) and, unless `withClips` is false, its clips
    // (linked clips stay linked to the ones they were copied from). The copy
    // is named after the track with the next free number, is not armed and
    // not frozen. One undo step. Returns the new id, or empty when there is
    // no such track.
    std::string duplicateTrack(const std::string& id, bool withClips = true);
    // A double: a copy of a track that plays notes (see transposesWithSong),
    // with its clips, every note moved by `semitones` (1 to 48 either way; 12
    // is an octave up). The copies are unlinked from the clips they came from
    // and the track is named for the move ("Lead +12"). One undo step.
    // Returns the new track's id, or nothing and an error.
    std::string doubleTrack(const std::string& id, int semitones, std::string& error);
    // Moves every note in a track's MIDI clips by `semitones` (1 to 48 either
    // way): a part an octave lower, say. Linked clips move once per link; a
    // clip linked to one on another track is unlinked first, so the other
    // track stays as it is. The key and chords stay. Returns how many clips
    // moved, or -1 and an error (no such track, a drum or audio track, no
    // notes). One undo step, "Transpose track".
    int transposeTrack(const std::string& id, int semitones, std::string& error);
    // Two tracks trade their parts: every clip of one goes to the other, in
    // the same place, so the bass line can be heard on the keys or the
    // arpeggio on another instrument. Sounds, effects, strips and automation
    // stay with their tracks. Both must follow the same clock and both be
    // pitched MIDI tracks or both drum tracks, with MIDI clips only. One undo
    // step, "Trade parts". Returns the clips moved, or -1 with `error`.
    int swapTrackClips(const std::string& a, const std::string& b, std::string& error);
    // Tidies up after a template or a sketch: removes every track that has no
    // clip and no take, in one undo step ("Remove empty tracks"). Refuses,
    // with an error, when no track is empty or when every track is (a project
    // keeps what it has until something is on the timeline). Returns the ids.
    std::vector<std::string> removeEmptyTracks(std::string& error);
    bool renameTrack(const std::string& id, const std::string& name);
    bool setTrackClock(const std::string& id, const std::string& clock);
    bool setGain(const std::string& id, float gain);
    bool setPan(const std::string& id, float pan);
    // A first stereo picture: the tracks named (every track when none are)
    // are panned apart, turn about left and right, the first ones nearest the
    // middle (an odd one out in it) and the last at `width` (0.1 to 1). Drums, the bass (by name, or
    // a MIDI track whose notes lie low), kicks, snares, leads and voices go to
    // the middle. Signal tracks are passed over. One undo step. Returns each
    // track whose pan changed with its new pan; nothing and an error when
    // fewer than two tracks are left to put on the sides.
    // With `apply` false nothing moves: the list says what would.
    std::vector<std::pair<std::string, float>> spreadPans(const std::vector<std::string>& trackIds, double width, std::string& error,
                                                          bool apply = true);
    // A first balance by what each part is, for a sketch whose faders nobody
    // has touched: drum tracks at 0.8, the bass (by name, or a MIDI track
    // whose notes lie low) and a track named Lead, Vox, Vocal, Voice, Melody
    // or Solo at 0.7, and every other track with clips at 0.5. Tracks named
    // in `trackIds` only, or every track; signal tracks and tracks without
    // clips are passed over. One undo step, "Rough levels". Returns each track
    // whose gain changed with its role; nothing and an error when fewer than
    // two tracks have clips. It goes by names and notes, not by listening.
    struct RoughLevel {
        std::string id, role;
        float gain = 0.8f;
    };
    // With `apply` false nothing moves: the list says what would.
    std::vector<RoughLevel> roughLevels(const std::vector<std::string>& trackIds, std::string& error, bool apply = true);
    // The same balance by ear. The song is rendered offline, a slice per
    // idle() like an export, and each track's loudness while it plays is
    // measured before its fader; the faders are then set so the parts sit as
    // roughLevels means them to (drums in front, bass and lead just under,
    // the rest further back) however loud each instrument happens to be. The
    // loudest fader ends at 0.8, or lower when the parts together would pass
    // -1 dB at their loudest moment (`trim`). Muted tracks, tracks that stay silent,
    // signal tracks and tracks without clips are left alone. One undo step
    // ("Levels by listening") when the render ends. False with `error` when
    // fewer than two tracks have clips or a render or export is running.
    struct HeardLevel {
        std::string id, role;
        double loudness = -144.0;  // dB, of the track before its fader while it plays
        float gain = 0.8f;         // where its fader was put
        bool changed = false;
    };
    struct ListenStatus {
        bool running = false;
        bool finished = false;  // the last listen ended (with levels or an error)
        double progress = 0.0;  // 0..1
        std::string error;
        std::vector<HeardLevel> tracks;  // filled when finished
        double trim = 0.0;               // dB every fader came down to leave room at the top (0 or less)
        double peak = -144.0;            // dB, the mix's loudest moment at the new faders, as estimated
        int serial = 0;                  // goes up when a listen starts and when it ends
    };
    // With a marker only its section is heard: the tracks sounding there are balanced
    // against each other as they are in it (a chorus says more than the whole song).
    bool levelByListening(const std::vector<std::string>& trackIds, std::string& error, const std::string& markerId = {});
    ListenStatus listenStatus() const;
    bool setMuted(const std::string& id, bool muted);
    bool setSolo(const std::string& id, bool solo);
    bool setArmed(const std::string& id, bool armed);
    bool setMonitor(const std::string& id, MonitorMode mode);
    // How the track plays audio clips that follow the tempo (see ClipPlayer).
    // On a varispeed track new audio clips (recorded or added) follow the
    // tempo from the start.
    bool setPlayer(const std::string& id, ClipPlayer player);
    // Swing for the track's MIDI clips (undoable). swing 0..0.75, grid 0.5
    // (eighths) or 0.25 (sixteenths); anything else is refused.
    // MPE: how far a full pitch bend goes, in semitones (1 to 96, 48 is the
    // MPE default), on the channels of notes with their own expression. Set
    // it to what the instrument or controller uses. Undoable.
    bool setMpeBendRange(const std::string& id, int semitones);
    // The track's own colour: 0 to 5 (one of the theme's six), or -1 to go
    // back to its kind's colour. Saved with the project. Undoable.
    bool setTrackColour(const std::string& id, int colour);
    bool setSwing(const std::string& id, double swing, double grid);
    // Sends the track's MIDI (clip notes and controllers, monitored live
    // input) to a named MIDI output as well as its instrument; "" for none.
    // The host opens the outputs: see midiOutput() and midiOutputName().
    bool setMidiOutput(const std::string& id, const std::string& device, int channel);
    // Audio input channels (-1 for none; right -1 for mono) and MIDI input.
    bool setInput(const std::string& id, int left, int right, bool midi);

    // ---- MIDI effects (SessionMidiFx.cpp). Index 0 is the first effect the
    // notes meet. `index` -1 (or past the end) adds at the end. Loading
    // finishes later, like a slot; a Track event reports each change.
    bool addMidiEffect(const std::string& trackId, int index, const SlotSpec& spec, std::string& error);
    bool setMidiEffect(const std::string& trackId, int index, const SlotSpec& spec, std::string& error);
    bool removeMidiEffect(const std::string& trackId, int index, std::string& error);
    bool moveMidiEffect(const std::string& trackId, int from, int to, std::string& error);
    // A MIDI effect's copy (spec with state, values, on/off), and pasting
    // one in at `index` (-1: the end).
    bool copyMidiEffect(const std::string& trackId, int index, DeviceCopy& out) const;
    bool pasteMidiEffect(const std::string& trackId, int index, const DeviceCopy& copy, std::string& error);
    bool setMidiEffectBypass(const std::string& trackId, int index, bool bypass, std::string& error);
    bool setMidiEffectParameter(const std::string& trackId, int index, const std::string& paramId, float value,
                                std::string& error);
    // Several of a MIDI effect's parameters in one undo step ("Preset").
    // With `othersToDefault` the ones `values` does not name go back to how
    // they start. Returns how many named values were set, or -1 with `error`.
    int setMidiEffectParameters(const std::string& trackId, int index, const std::map<std::string, float>& values,
                                bool othersToDefault, std::string& error);
    std::vector<MidiEffectInfo> midiEffects(const std::string& trackId) const;

    // The processor in that place (for opening a plugin's editor); null
    // while it loads. Valid until the chain changes.
    Processor* midiEffectProcessor(const std::string& trackId, int index) const;

    // ---- Drum racks (SessionDrums.cpp): slot kind "drums", a DrumRack whose
    // kit (DrumKit JSON) is the slot's SlotSpec::code. Pad sounds (tune,
    // decay, ...) are the slot's parameters ("p1.tune"), so they automate,
    // MIDI-learn and save like any parameter.
    struct PadInfo {
        int index = 0;
        DrumPad pad;  // its sound values are the parameters' values now
        std::string error;  // a sample that could not be read
        uint32_t hits = 0;  // changes each time it is hit
        int playing = 0;    // sounds ringing now
        float peak = 0.0f;  // loudest since the last call
    };
    // The first slot of a track that holds a drum rack, or -1.
    int drumSlot(const std::string& trackId) const;
    // The kit as it plays now (structure from the slot, sound values from the parameters).
    bool drumKit(const std::string& trackId, int slot, DrumKit& out) const;
    // Puts a kit in the slot. A drum rack already there stays loaded (sounds
    // ringing go on); with `resetSound` the pads' hand-set and automated-by-hand
    // values are dropped so the kit's own values play (loading a preset).
    // One undo step.
    bool setDrumKit(const std::string& trackId, int slot, const DrumKit& kit, bool resetSound, std::string& error);
    // Changes one pad (what it plays and how it sounds) as one undo step.
    bool setDrumPad(const std::string& trackId, int slot, int index, const DrumPad& pad, std::string& error);
    std::vector<PadInfo> pads(const std::string& trackId, int slot) const;
    // Plays a pad now (velocity 0..1), or releases a gated one (velocity 0).
    bool hitPad(const std::string& trackId, int slot, int pad, float velocity);

    // ---- the instrument a new note track starts with. An instrument is a
    // plugin in slot 0, not part of the track kind: a kind that holds notes
    // and names no slot 0 gets this one (the built-in synth unless changed).
    // An empty spec starts such tracks with no instrument.
    const SlotSpec& defaultInstrument() const { return defaultInstrument_; }
    void setDefaultInstrument(const SlotSpec& spec) { defaultInstrument_ = spec; }

    // ---- slots. Loading finishes later; a Slot event (or Error) reports it.
    // A slot at or past the end adds slots (up to kMaxSlots), empty ones
    // filling any gap.
    bool setSlot(const std::string& trackId, int slot, const SlotSpec& spec);
    // The processor last put in a slot (for opening a plugin editor). Valid
    // until the slot changes again.
    Processor* slotProcessor(const std::string& trackId, int slot) const;

    // ---- clips
    std::string addMidiClip(const std::string& trackId, double start, double length,
                            const std::vector<ClipNote>& notes = {});
    std::string addAudioClip(const std::string& trackId, const std::string& file, double start, std::string& error);
    // Warp markers of an audio clip (replaces them all; empty removes them):
    // each pins a moment of the source to a content quarter, and the audio
    // between two markers is stretched evenly. A clip at its own speed starts
    // following the tempo, sounding the same at today's tempo. Sorted here;
    // refused when two markers cross, lie outside the file or stretch the
    // audio more than 8 times. Undoable.
    bool setClipWarp(const std::string& trackId, const std::string& clipId, std::vector<WarpPoint> points, std::string& error);
    // Quantize audio: puts a warp marker on every hit (transient, at
    // `sensitivity` 0..1) and moves each toward the nearest grid line of the
    // timeline by `strength`. Replaces the clip's markers. Returns how many
    // hits moved, or -1 with `error`.
    int warpClipToGrid(const std::string& trackId, const std::string& clipId, double grid, double strength,
                       double sensitivity, std::string& error);
    // Crossfades an own-speed audio clip into the audio clip that starts
    // where it ends, on the same lane: the clip plays `seconds` more of its
    // source past its end, fading out, while the next clip fades in over the
    // same time (equal power). Shortened to the source left after the clip's
    // end and to the next clip's length. 0 removes it. A crossfade goes away
    // when an edit parts the two clips. Undoable.
    bool crossfadeClip(const std::string& trackId, const std::string& clipId, double seconds, std::string& error);
    bool setClipNotes(const std::string& trackId, const std::string& clipId, const std::vector<ClipNote>& notes);
    // Pulls a MIDI clip's notes toward the grid (undoable, "Quantize"): all
    // of them, or the note indices in `which`. Grid lines count from quarter
    // 0 of the track's clock, wherever the clip starts (options.origin is
    // filled in here). Returns how many notes changed, or -1 when there is no
    // such MIDI clip or the grid is not above 0.
    int quantizeClip(const std::string& trackId, const std::string& clipId, QuantizeOptions options,
                     const std::vector<int>& which = {});
    // Slides each note of a MIDI clip into the one after it with a bend of
    // its own over its last `glide` quarters (see glideNotes; undoable,
    // "Glide"). Returns how many notes changed, or -1 when there is no such
    // MIDI clip.
    int glideClip(const std::string& trackId, const std::string& clipId, double glide = 0.25, const std::vector<int>& which = {});
    // Legato and humanize on a MIDI clip's notes (see legatoNotes and
    // humanizeNotes; undoable, "Legato" and "Humanize"). Each returns how
    // many notes changed, or -1 when there is no such MIDI clip.
    int legatoClip(const std::string& trackId, const std::string& clipId, const std::vector<int>& which = {});
    int humanizeClip(const std::string& trackId, const std::string& clipId, double timing, float velocity, uint32_t seed,
                     const std::vector<int>& which = {});
    // Transposes a MIDI clip's notes (see transposeNotes; undoable,
    // "Transpose"): by semitones, or with `inKey` by steps of the key the
    // track's clock is in where the clip starts. Returns how many notes
    // changed, or -1 when there is no such MIDI clip, or `inKey` is asked for
    // and the clock has no key there.
    // Adds a harmony to a MIDI clip's notes (harmonizeNotes): `steps` in the
    // key at the clip's start when `inKey`, in semitones otherwise. Returns
    // how many notes were added, or -1 (no such MIDI clip, or no key).
    int harmonizeClip(const std::string& trackId, const std::string& clipId, int steps, bool inKey = true,
                      const std::vector<int>& which = {});
    // Echoes a MIDI clip's notes (echoNotes); copies stop at the end of the
    // clip's content (its loop when it loops). Returns how many notes were
    // added, or -1 when there is no such MIDI clip.
    int echoClip(const std::string& trackId, const std::string& clipId, double step, int repeats, double decay,
                 const std::vector<int>& which = {});
    int transposeClip(const std::string& trackId, const std::string& clipId, int steps, bool inKey = false,
                      const std::vector<int>& which = {});
    // Plays a MIDI clip's notes backwards or turns them upside down (see
    // mirrorNotes; undoable, "Reverse" or "Invert"), and changes their
    // velocities (see changeNoteVelocities; undoable, "Velocity"). Each
    // returns how many notes changed, or -1 when there is no such MIDI clip.
    // Accents count beats and bars on the track's clock; a negative
    // `accentEvery` means one bar of it.
    int mirrorClip(const std::string& trackId, const std::string& clipId, NoteMirror axis, const std::vector<int>& which = {});
    int changeClipVelocities(const std::string& trackId, const std::string& clipId, const VelocityChange& change,
                             const std::vector<int>& which = {});
    // Half speed, double speed and anything between (see scaleNoteTimes;
    // undoable, "Change speed"). With `which` empty the whole clip is
    // stretched: its notes, controller points, length, loop and offset, so
    // it plays the same music in `factor` times the time. With notes chosen
    // only they move, and the clip grows if they pass its end. Returns how
    // many notes changed, or -1 when there is no such MIDI clip or the
    // factor is not from 1/16 to 16.
    int scaleClipNotes(const std::string& trackId, const std::string& clipId, double factor, const std::vector<int>& which = {});
    // Divides notes of a MIDI clip into equal parts (see divideNotes; undoable,
    // "Divide notes"). Returns how many notes were divided, or -1 when there
    // is no such MIDI clip or parts is not from 2 to 64.
    int divideClipNotes(const std::string& trackId, const std::string& clipId, int parts, const std::vector<int>& which = {});
    // Note lengths of a MIDI clip (see changeNoteLengths; undoable, "Note
    // lengths") and joining touching notes of one pitch (see joinNotes;
    // undoable, "Join notes"). Each returns how many notes changed or went
    // away, or -1 when there is no such MIDI clip or the values make no sense.
    int setClipNoteLengths(const std::string& trackId, const std::string& clipId, double scale, double fixed, const std::vector<int>& which = {});
    int joinClipNotes(const std::string& trackId, const std::string& clipId, const std::vector<int>& which = {});
    // Keeps the top or the bottom line of a MIDI clip's notes (keepNoteLine).
    // Returns how many notes went away, -1 when it is not a MIDI clip.
    int keepClipNoteLine(const std::string& trackId, const std::string& clipId, NoteLine line, const std::vector<int>& which = {});
    // Thins a MIDI clip's notes out (thinNotes): every other place, or only
    // the notes on the clock's beats, or only every other bar counted from
    // the clip's start (in bars of the meter there). Returns how many notes
    // went away, -1 when it is not a MIDI clip.
    // Rotates a MIDI clip's notes (rotateNotes) within its content: the loop
    // when it loops, else offset plus length. Returns how many notes moved,
    // -1 when it is not a MIDI clip.
    int rotateClipNotes(const std::string& trackId, const std::string& clipId, double by, const std::vector<int>& which = {});
    int thinClipNotes(const std::string& trackId, const std::string& clipId, NoteThin keep, const std::vector<int>& which = {});
    // Plays one MIDI clip in the rhythm of another (notesInRhythm): the clip
    // keeps its pitches where they sound and takes the other clip's note
    // starts, lengths and velocities, as that clip is heard and repeated over
    // this one's length. The other clip may be on any track (a drum clip gives
    // its hits). One undo step. Returns the notes written, or -1 with `error`.
    int clipInRhythm(const std::string& trackId, const std::string& clipId, const std::string& rhythmTrack,
                     const std::string& rhythmClip, std::string& error);
    // Brings a MIDI clip's notes (or `which`) into the pitches low..high by
    // octaves (foldNotes). One undo step when a note moves. Returns the notes
    // moved, or -1 (not a MIDI clip, or a range narrower than 11 semitones).
    int foldClipNotes(const std::string& trackId, const std::string& clipId, int low, int high, const std::vector<int>& which = {});
    // Fit to the chords: moves a MIDI clip's notes onto the chords along its
    // track's clock (see fitNotesToChords). One undo step. Returns how many
    // moved; -1 when there is no such MIDI clip or the clock has no chords.
    int fitClipToChords(const std::string& trackId, const std::string& clipId, const std::vector<int>& which = {});
    // The same for every part at once, after the chords changed: each MIDI
    // clip on the clock's tracks that play notes (not drums) and overlaps
    // [from, to) quarters (every clip when `to` is not after `from`) has its
    // notes moved onto the chords. Linked clips are done once. One undo step,
    // "Fit the parts to the chords"; none when nothing has to move. `clips`
    // and `notes` count what moved; false with an error when the clock is
    // unknown or has no chords.
    bool fitPartsToChords(const std::string& clockId, double from, double to, int& clips, int& notes, std::string& error);
    // Chord inversion on a MIDI clip's notes (see turnChords). One undo step; -1 when there is no such MIDI clip.
    int turnClipChords(const std::string& trackId, const std::string& clipId, ChordTurn turn, const std::vector<int>& which = {});
    // Plays the chords of a MIDI clip one note at a time (see arpeggiateNotes). One undo step; returns how many
    // chords changed, -1 when there is no such MIDI clip.
    int arpeggiateClip(const std::string& trackId, const std::string& clipId, double step, ArpOrder order, const std::vector<int>& which = {});
    // Makes a MIDI clip twice as long by writing what it plays a second time
    // after itself, ready to vary: the notes and controller points of its
    // content (its loop when it loops, else the part the clip shows) are
    // copied one content length later, and the loop or the clip doubles.
    // Returns how many notes were added, or -1 when there is no such MIDI
    // clip, it is a pattern clip (its text writes the notes), or the result
    // would pass 4096 quarters. Undoable, "Double clip".
    int doubleClip(const std::string& trackId, const std::string& clipId);
    // Strums the chords of a MIDI clip (see strumNotes; undoable, "Strum").
    // Returns how many notes changed, or -1 when there is no such MIDI clip
    // or the step is not above 0.
    int strumClip(const std::string& trackId, const std::string& clipId, double step = 0.0625, bool down = false,
                  const std::vector<int>& which = {});
    // Moves a clip; the automation under it goes along when
    // automationFollowsClips() is on (and `withAutomation` is true: a drag
    // passes false while it moves and shifts the automation once at the end).
    bool moveClip(const std::string& trackId, const std::string& clipId, double start);
    bool moveClip(const std::string& trackId, const std::string& clipId, double start, bool withAutomation);
    // Replaces a MIDI clip's controller points (CC, pitch bend, pressure).
    bool setClipControls(const std::string& trackId, const std::string& clipId, std::vector<ClipControl> controls);
    bool setClipLength(const std::string& trackId, const std::string& clipId, double length);
    bool removeClip(const std::string& trackId, const std::string& clipId);
    // Clip editing. Positions are quarters on the track's clock. Trimming
    // keeps the content where it is in time: a new start reveals or hides
    // content at the front. Split returns the id of the new right-hand clip.
    bool trimClip(const std::string& trackId, const std::string& clipId, double start, double end);
    std::string splitClip(const std::string& trackId, const std::string& clipId, double at);
    std::string duplicateClip(const std::string& trackId, const std::string& clipId, double start);
    // `times` copies (1..64) one after another from the clip's end, as one undo
    // step. Returns the copies' ids in order, empty when refused.
    std::vector<std::string> repeatClip(const std::string& trackId, const std::string& clipId, int times);
    // Copies of the clip one after another from its end up to a time (seconds
    // from the timeline start; negative: where the last clip of the project
    // ends), or up to the next clip on its lane when that comes first. The last
    // copy is cut short to end there. At most 256 copies, one undo step.
    // Returns the copies' ids in order; empty with `error` set when refused.
    std::vector<std::string> repeatClipUntil(const std::string& trackId, const std::string& clipId, double untilSeconds,
                                             std::string& error);
    bool setClipLoop(const std::string& trackId, const std::string& clipId, double loopLength);  // MIDI; 0 = off
    // Writes a MIDI clip as a text pattern (PatternText.h): the text becomes
    // its notes and the clip loops over the pattern's cycles. `cycleQuarters`
    // 0 keeps the clip's cycle, or takes one bar of the track's clock. Empty
    // text makes it an ordinary clip again (the notes stay). False with
    // `error` (and where in the text, `errorAt`) when it cannot be read. One undo step.
    bool setClipPattern(const std::string& trackId, const std::string& clipId, const std::string& text, double cycleQuarters,
                        std::string& error, int* errorAt = nullptr);
    bool setClipFades(const std::string& trackId, const std::string& clipId, double fadeIn, double fadeOut);  // seconds
    bool setClipGain(const std::string& trackId, const std::string& clipId, float gain);
    // Audio clips: follow the track's tempo (time-stretched; the source was
    // played at sourceBpm, 0 = the tempo at the clip now, so nothing changes
    // until the tempo does), or play at the source's own speed again.
    bool setClipStretch(const std::string& trackId, const std::string& clipId, bool on, double sourceBpm = 0.0);
    // Sets the tempo of the track's clock so that an audio clip lasts `bars`
    // bars (of the meter where it starts): the way to start a song from a
    // loop. A clip that follows the tempo is given that tempo as its source
    // tempo too, so it plays at its own speed and fills the bars exactly. One
    // undo step. Returns the tempo, or 0 with `error` (not an audio clip, a
    // clock with tempo changes, a tempo outside 20 to 400 BPM).
    double tempoFromClip(const std::string& trackId, const std::string& clipId, int bars, std::string& error);
    // The tempo of a clock at a quarter, in quarters per minute.
    double tempoAt(const std::string& clock, double quarter) const;
    bool renameClip(const std::string& trackId, const std::string& clipId, const std::string& name);

    // ---- takes and comping (SessionTakes.cpp). Each is one undo step.
    bool setClipMuted(const std::string& trackId, const std::string& clipId, bool muted);
    // A clip's own colour, 0..5 (the theme's six), or -1 for its track's. Undoable.
    bool setClipColour(const std::string& trackId, const std::string& clipId, int colour);
    bool setClipLane(const std::string& trackId, const std::string& clipId, int lane);  // 0..63
    // Comping: makes `clipId` the one heard over [start, end) (quarters;
    // end <= start means the whole clip). Clips of the same type that
    // overlap it are split at the range's edges and the pieces inside are
    // muted; the chosen clip is split the same way and its piece inside is
    // unmuted. Returns the id of the piece now heard, "" when refused.
    std::string compClip(const std::string& trackId, const std::string& clipId, double start, double end,
                         std::string& error);
    static constexpr int kMaxLanes = 64;
    // Clips on one lane of a track never overlap. When an edit (move,
    // lengthen, add, paste, duplicate, join, lane change) would make them,
    // the clip that starts later moves later, and the ones after it ripple
    // along as far as needed, in the same undo step. A clip dropped inside an
    // earlier clip lands at that clip's end; a clip whose start is dragged
    // earlier stops at the end of the clip before it. Different lanes (takes)
    // may overlap. Inside beginEdit/endEdit (a drag) clips pushed aside go
    // back to where they were once the edited clip no longer needs the room.

    // ---- audio clip editing (the audio editor). Each is one undo step.
    // Replaces an audio clip's gain envelope (points by source seconds,
    // linear gain 0..8, sorted here).
    bool setClipEnvelope(const std::string& trackId, const std::string& clipId, std::vector<GainPoint> points,
                         std::string& error);
    // Plays the clip's audio backwards: writes a reversed copy of the source
    // next to the project's audio (or into the scratch folder) and points the
    // clip at it, so the same stretch of sound plays in the same place.
    bool reverseClip(const std::string& trackId, const std::string& clipId, std::string& error);
    // Sets the clip gain so its loudest sample (after the envelope) reaches
    // `peakDb` dBFS. The audio itself is not changed.
    bool normalizeClip(const std::string& trackId, const std::string& clipId, double peakDb, std::string& error);
    // Where sounds start inside an audio clip, as quarters on the track's
    // clock, in order. Sensitivity 0 (strong hits only) .. 1.
    std::vector<double> clipTransients(const std::string& trackId, const std::string& clipId,
                                       double sensitivity = 0.5) const;
    // Audio to MIDI (AudioToMidi.h): listens to an audio clip and writes what
    // it hears as a MIDI clip at the same place, on `toTrack` (a track that
    // holds notes) or, when that is empty, on a new track beside it: a MIDI
    // track for mode "melody" (one note at a time), a trigger track with the
    // Drum Machine for "drums" (kick 36, snare 38, hat 42). The audio clip
    // stays. One undo step.
    struct ClipToMidi {
        std::string track, clip;
        int notes = 0;
    };
    bool clipToMidi(const std::string& trackId, const std::string& clipId, const std::string& mode,
                    const std::string& toTrack, double sensitivity, ClipToMidi& out, std::string& error);
    // Splits a clip at each position (quarters on the track's clock) that
    // falls inside it. Returns the ids of every piece, left to right.
    std::vector<std::string> sliceClip(const std::string& trackId, const std::string& clipId, std::vector<double> at,
                                       std::string& error);
    // ---- split, join and bounce in place (SessionClipOps.cpp).
    struct ClipRef {
        std::string track, clip;
    };
    // Keeps what a Looper in a track's slot holds as an audio clip (and a
    // WAV file in the project's audio folder): on `toTrack`, or on the
    // looper's own track when that is an audio track, or else on a new audio
    // track. The clip starts at `start` (quarters; negative: the bar line at
    // or before the playhead) and follows the tempo from the tempo it was
    // looped at. The looper keeps its loop. One undo step.
    bool looperToClip(const std::string& trackId, int slot, const std::string& toTrack, double start, ClipRef& out,
                      std::string& error);
    // Linked clips: MIDI clips that share one set of notes, controller points
    // and loop length, so an edit to one is an edit to all (a chorus written
    // once). Each keeps its own place, length, offset, name and mute.
    // linkClips gives the others the first clip's content (one undo step); a
    // clip already in a link brings the rest into it. Copies of a linked clip
    // are linked too.
    bool linkClips(const std::vector<ClipRef>& clips, std::string& error);
    // Each listed clip keeps its notes and goes its own way.
    bool unlinkClips(const std::vector<ClipRef>& clips);
    // Every clip that shares content with this one, itself included; empty when it is not linked.
    std::vector<ClipRef> linkedClips(const std::string& trackId, const std::string& clipId) const;
    // Cuts each listed clip at each time (seconds from the timeline start)
    // that falls inside it: clips on tracks with different clocks cut at the
    // same moment. One undo step. Returns the new right-hand pieces.
    std::vector<ClipRef> splitClipsAt(const std::vector<ClipRef>& clips, std::vector<double> seconds);
    // Trims each listed clip to the part of it between two times (seconds from
    // the timeline start); clips wholly outside or already inside are left
    // alone. One undo step. Returns the clips that were trimmed.
    std::vector<ClipRef> cropClips(const std::vector<ClipRef>& clips, double fromSeconds, double toSeconds);
    // Writes the chords along the track's clock into a new MIDI clip on the
    // track: block chords, a bass line or an arpeggio (see notesFromChords).
    // `from` and `to` are quarters of that clock; a negative `from` starts at
    // the first chord, and a `to` at or before `from` ends with the bar the
    // last chord starts in. One undo step. Returns the clip's id, or empty
    // with `error` (no chords, not a MIDI track, nothing sounds there).
    // `variation` (0 to 7) picks one of eight tunes for the Melody part.
    std::string clipFromChords(const std::string& trackId, ChordPart part, double from, double to, std::string& error,
                               int variation = 0);
    // A part on every empty track of a clock from its chords, in one undo
    // step: a bass line on the track named for one, block chords, an arpeggio
    // and a melody sketch on up to three other pitched tracks (a name such as
    // "Lead", "Pad" or "Pluck" picks which; the rest go in track order) and a
    // stock beat on the first drum track (a trigger track, one with the Drum
    // Machine, or one named for drums). A track with a clip in the stretch
    // is left alone. `from` and `to` as for clipFromChords. Returns what was
    // written, or nothing and an error.
    struct ChordPartClip {
        std::string track, clip, part;
    };
    // `beat` names the stock beat for the drum track (StarterBeats.h, any
    // case; fills are not offered); empty is the Backbeat, or the style's.
    // `style` picks the beat, what the chord player does and how the bass
    // moves together: "rock" (or empty: backbeat, held chords, roots and
    // fifths), "ballad" (half-time, held chords, held roots), "disco" (disco
    // beat, chords on the offbeats, octaves), "reggae" (one drop, offbeat
    // chords, held roots), "bossa" (bossa nova, a chord on every beat, roots
    // and fifths) and "swing" (ride swing, a chord on every beat, a walking
    // bass); "house" (four on the floor, offbeat chords, octaves), "hiphop"
    // (boom bap, held chords, held roots), "shuffle" (shuffle beat, a chord
    // on every beat, a walking bass) and "motown" (the Motown beat, a chord
    // on every beat, roots and fifths). An unknown style is an error.
    // songStyles() lists them; songStyleSwings says whether a style's beat
    // plays long-short eighths (swing and shuffle), which the callers that
    // sketch a whole song pass on to the pitched tracks.
    std::vector<ChordPartClip> partsFromChords(const std::string& clockId, double from, double to, std::string& error,
                                               const std::string& beat = {}, const std::string& style = {});
    static std::vector<std::string> songStyles();
    // What each style is, for a menu or an agent choosing one: its stock
    // beat, the parts the chord player and the bass get, the bar it needs
    // (beats 4 = any bar but three quarters), and the tempo, meter and mode
    // of the chart stockChart writes for it.
    struct SongStyleInfo {
        std::string id, beat, chords, bass, meter;
        bool swung = false, minor = false;
        int beats = 4, bpm = 120;
    };
    static std::vector<SongStyleInfo> songStyleList();
    static bool songStyleSwings(const std::string& style);
    // "waltz" (the Waltz beat, the chord on beats two and three, the root
    // on one) is the style in three: it is refused unless the clock's bars
    // are three quarters long, and restyleSong refuses the other styles on
    // such a clock. "sixeight" (the Six eight beat, the chord rolled in
    // eighths) belongs in 6/8 the same way. songStyleBeats gives 3 for
    // the waltz, 6 for six eight and 4 for the rest.
    static int songStyleBeats(const std::string& style);
    // Whether a style plays in a meter (a waltz only in 3/4, the styles in
    // four in any bar that is not three quarters long), and the style to
    // reach for when a chart names its meter and no style: waltz for 3/4,
    // sixeight for 6/8, twelveeight for 12/8, fivefour for 5/4, seveneight for 7/8, rock for the rest.
    static bool songStyleFitsMeter(const std::string& style, int numerator, int denominator);
    static std::string songStyleForMeter(int numerator, int denominator);
    // A chord chart to start from when there is none: a first line with the
    // key, a tempo that suits the style and 4/4, then Intro, Verse, Chorus,
    // Verse, Chorus and Outro with a progression the style is known for
    // (rock: I V vi IV; shuffle: a twelve-bar blues; house and hiphop are in
    // a minor key, and so is disco). `root` is the key's first note, 0..11
    // (C..B); -1 takes C for a major style and A for a minor one. The text
    // is what writeChordChart and project.fromChart read. Empty with `error`
    // for an unknown style or root.
    // `variation` picks among the style's progressions (stockChartCount of
    // them, 0 = the one the style is known for); past the last it wraps.
    // With `bridge` an eight-bar Bridge (vi IV ii V, or VI VII iv V in a
    // minor key) and a third Chorus follow the second; a twelve-bar blues
    // gets a Solo over the verse's twelve bars there instead, which
    // project.fromChart hands to the lead (soloInSection).
    static std::string stockChart(const std::string& style, int root, std::string& error, int variation = 0, bool bridge = false);
    static int stockChartCount(const std::string& style);
    // The style a song on this clock is played in, told by its drums: the
    // style whose stock beat names a clip on one of the clock's MIDI tracks
    // (a song sketched as a swing tune has a clip named "Ride swing"). Empty
    // when no clip is named for a style's beat.
    std::string songStyleInUse(const std::string& clockId) const;
    // A song that already plays, played another way: every part a style
    // decides is written again in `style` where it stands. On the clock's
    // MIDI tracks, a drum clip named for a stock beat a style uses gets the
    // new style's beat (a clip thinned to its kick and snare, or with its
    // hats on the ride, is thinned or moved the same way again); a clip
    // named "Chords" gets the style's chord part and one named "Bass line"
    // its bass, from the chords under it. Looped, linked and pattern
    // clips on pitched tracks are left, and so is every other clip
    // (the tune, a strum, fills, crashes). Going to "swing" gives the
    // clock's pitched tracks that play straight swung eighths (a third),
    // and so does "shuffle"; leaving them for a straight style straightens
    // the ones swung that way. One undo step, "Song
    // style". `changed` lists the clips written. Returns how many, or -1
    // with `error` for an unknown style, a clock without chords, a song
    // already in that style, or one with nothing a style decides.
    // With `tempo` the clock also takes the tempo the style's stock chart
    // has (a ballad 72, a trap beat 140), in the same undo step, when the
    // clock keeps one tempo of its own (no tempo changes, link or sync).
    int restyleSong(const std::string& clockId, const std::string& style, std::vector<ChordPartClip>& changed, std::string& error,
                    bool tempo = false);
    // An ending: at the bar line after the last MIDI clip on the clock, every
    // track that plays MIDI clips gets one last clip `bars` (1 to 8) long. The
    // pitched ones hold the home chord (the tonic chord of the key there, or
    // without a key the first chord of the chord lane; a part whose notes lie
    // low holds its root), the drum tracks (as partsFromChords tells them)
    // play one kick with a crash. `part` in what is
    // returned is "chord", "bass" or "hit". One undo step; nothing and an
    // error when the clock has neither key nor chords, or no MIDI clips.
    std::vector<ChordPartClip> addEnding(const std::string& clockId, int bars, std::string& error);
    // A count-in: `bars` (1 or 2) bars of the clock's first meter are inserted
    // at the start of the song (insertTime, so clips, markers, chords and
    // automation everywhere move later) and the first drum track on the
    // clock (as partsFromChords tells it) gets a pattern clip "Count-in" there:
    // rim clicks on every beat of the meter (the dotted beats of 9/8 and 12/8,
    // the six eighths of 6/8), or over two bars on every other beat and then
    // on every beat (in 6/8 the two dotted beats, then the six eighths). Returns the drum track with its clip in `clip`; empty
    // with `error` when there is no such clock, `bars` is not 1 or 2, or the
    // clock has no drum track. One undo step, "Add a count-in".
    std::string addCountIn(const std::string& clockId, int bars, std::string& clip, std::string& error);
    // The other way round: reads the chords a MIDI clip plays (as it is heard,
    // loops unrolled; see chordsFromNotes) and writes them along the track's
    // clock over the clip's stretch, in place of the chords that were there.
    // Chords before and after the clip stay, and a chord that held where the
    // clip ends takes over again there. One undo step. Returns how many
    // chords were written, or 0 with `error` (not a MIDI clip, no chords in it).
    int chordsFromClip(const std::string& trackId, const std::string& clipId, std::string& error);
    // A chord chart for a whole clock from what the pitched parts play
    // together (every MIDI clip that is not muted on tracks that
    // transposesWithSong and follow the clock, as heard): one chord a bar, or
    // two when the halves differ (see chordsByBar). Written over the bars
    // those clips cover, in place of the chords there. One undo step. Returns
    // how many chords were written, or 0 with `error`.
    int chordsFromParts(const std::string& clockId, std::string& error);
    // A MIDI clip in a few facts, for a script or an agent that wants to know
    // what a clip plays without reading every note: the notes as heard (loops
    // unrolled). `low`/`high` are -1 and `voices` 0 without notes; `grid` is
    // the coarsest of 4, 2, 1, 1/2, 1/4, 1/8 quarters every note starts on
    // (0 when they fit none); `chords` are the chords it plays in order (see
    // chordsFromNotes); `keyRoot` is -1 when the notes are too few to tell a
    // key; `outside` is the percent of note time outside the clock's key at
    // the clip's start, -1 when the clock has no key or the track is a drum
    // track. `text` says the same in a sentence or two. Changes nothing.
    struct ClipSummary {
        int notes = 0, low = -1, high = -1, voices = 0;
        double bars = 0.0, grid = 0.0;
        std::vector<std::string> chords;
        int keyRoot = -1;
        bool keyMinor = false;
        int outside = -1;
        bool drums = false;
        std::string text;
    };
    bool describeClip(const std::string& trackId, const std::string& clipId, ClipSummary& out, std::string& error);
    // Guesses the key of a MIDI clip from its notes as they are heard (see
    // keyFromNotes) and makes it the key of the track's clock. One undo step.
    // False with `error` when it is not a MIDI clip or holds too few notes.
    bool keyFromClip(const std::string& trackId, const std::string& clipId, std::string& error);
    // The same guess from every pitched part of a clock together (the clips
    // chordsFromParts reads), which is steadier than one clip: a bass line or
    // a short riff alone often names too few notes. One undo step. False with
    // `error` when there is no such clock or the parts hold too few notes.
    bool keyFromParts(const std::string& clockId, std::string& error);
    // The same guess from the clock's chords, for a song that has a chart and
    // no notes yet: every chord's tones count for as long as the chord lasts
    // (its root twice, the first and the last chord twice again), and of a
    // relative major and minor, which share their notes, the one the song
    // opens on wins. One undo step. False with `error` when there is no such
    // clock or the chords name fewer than three notes.
    bool keyFromChords(const std::string& clockId, std::string& error);
    // Puts each pitch of a MIDI clip on a track of its own: a copy of the
    // clip's track (sounds, settings and strip, no clips) per pitch, named
    // after the note, right below it, highest first, each with a clip in the
    // same place holding that pitch's notes as they are heard. The clip
    // itself stays. Returns the new tracks from the top; empty with `error`
    // when it is not a MIDI clip or has fewer than 2 or more than 16
    // pitches. One undo step.
    std::vector<std::string> clipToTracksByPitch(const std::string& trackId, const std::string& clipId, std::string& error);
    // A part split into a call and an answer: a copy of the clip's track
    // (sounds, settings and strip, no clips) is made right below it, named
    // "<name> answer", and the two trade phrases of `bars` (1, 2 or 4) bars,
    // counted from the clip's start in bars of the meter there: the clip
    // keeps what it plays in the first, third, fifth phrase and the new
    // track gets a clip in the same place with the phrases between. Both
    // hold the notes as they were heard (loops unrolled; a linked clip is
    // unlinked, a pattern clip becomes plain notes). Returns the new track,
    // with its clip in `answerClip`; empty with `error` when it is not a MIDI
    // clip, `bars` is not 1, 2 or 4, or one side would be left with no
    // notes. One undo step, "Call and answer".
    std::string callAndAnswer(const std::string& trackId, const std::string& clipId, int bars, std::string& answerClip,
                              std::string& error);
    // ---- time edits across the whole arrangement (SessionTimeEdit.cpp).
    // Times are seconds from the timeline start, so tracks on different
    // clocks move together. Each cuts clips that an edge falls inside, then
    // moves clips, automation, markers, signal points, chords, key changes
    // and the loop that come after. Tempo and meter changes stay where they
    // are. One undo step each.
    // Opens a gap of `length` seconds at `at`: everything from there on moves later.
    bool insertTime(double atSeconds, double lengthSeconds, std::string& error);
    // Removes [from, to) and closes the gap.
    bool deleteTime(double fromSeconds, double toSeconds, std::string& error);
    // Repeats [from, to) right after itself; what came after moves later.
    bool duplicateTime(double fromSeconds, double toSeconds, std::string& error);
    // A section is the stretch from a marker to the next marker, or to the end
    // of the last clip when the marker is the last one. False when the marker
    // is unknown or nothing comes after it.
    bool sectionRange(const std::string& markerId, double& fromSeconds, double& toSeconds) const;
    // Plays a section twice (duplicateTime over it) and gives the copy a
    // marker with the section's name and colour. Returns that marker's id, ""
    // with `error` when refused. One undo step.
    std::string duplicateSection(const std::string& markerId, std::string& error);
    // Copies the clips of a marker's section over every other section whose
    // marker has the same name: each of those is cleared first, the copies
    // sit as far into it as they sit into this one, and a section shorter
    // than this one gets as much as fits. Clips that cross this section's
    // edges are cut there. Markers, chords and tempo stay. One undo step.
    // Returns how many sections were filled, or -1 with a reason.
    int fillSameSections(const std::string& markerId, std::string& error);
    // Moves one section up or down by semitones (1..24 either way): the notes
    // of the MIDI clips in it on the tracks that transpose with the song (not
    // drums), and the chords over it on every clock. Clips that cross the
    // section's edges are cut there, a linked clip in it becomes its own, and
    // the chord lane gets a chord at each edge where one is needed so the
    // chords outside read as before. Keys stay. One undo step. Returns how
    // many clips moved, or -1 with a reason.
    // With `withKey` the key moves too over the section, on every clock that
    // has one: a key change at its start and one back at its end (the clock's
    // own key when the section starts the song), so what follows the key
    // (the Scale effect, in-key tools, the piano roll's tint) follows the move.
    // With `toEnd` everything from the marker to the end of the song moves,
    // not only its section: the lift into the last chorus that stays up. No
    // chord or key is put back afterwards.
    // With `onlyTracks` only those tracks' notes move (one part up an octave
    // for the last chorus): chords and keys stay, and a drum track is refused.
    int transposeSection(const std::string& markerId, int semitones, std::string& error, bool withKey = false, bool toEnd = false,
                         const std::vector<std::string>& onlyTracks = {});
    // Silences (or brings back) one track over a section: its clips are cut
    // at the section's edges and those inside are muted or unmuted. Returns
    // how many clips changed (0 when they were already so), or -1 with
    // `error` when the marker starts no section or the track is unknown.
    // A fade over a section, as volume automation on everything that reaches
    // the mix outputs directly (groups and tracks sent straight there): out
    // falls from the level at the section's start to silence at its end, in
    // rises from silence to the level at its end. Automation outside the
    // section reads as before; a fade out of the last section stays silent,
    // so tails do not come back. Returns how many strips got a fade, or -1
    // with `error` when the marker starts no section or nothing reaches the
    // mix outputs.
    int fadeSection(const std::string& markerId, bool out, std::string& error);
    // The record ending: the last section that has clips is played once
    // more (duplicateSection) and the repeat fades out (fadeSection). One
    // undo step. Returns how many strips got the fade and the repeat's marker
    // in `marker`; -1 with `error` when there are no markers, no section
    // holds clips, or nothing reaches the mix outputs.
    int endOnFadingRepeat(std::string& marker, std::string& error);
    // The last chorus once more and higher: the section at `markerId` (empty:
    // the last section named Chorus, Refrain or Hook that has clips) is
    // played again right after itself (duplicateSection) and everything from
    // the repeat to the end of the song moves up by `semitones` (1 to 4),
    // chords and key with it (transposeSection with the key, to the end). One
    // undo step, "Lifted repeat". Returns the clips transposed and the
    // repeat's marker in `marker`; -1 with `error` when no section is named
    // for a chorus, the marker starts no section, or it holds no clips.
    int repeatSectionLifted(const std::string& markerId, int semitones, std::string& marker, std::string& error);
    // An intro made of the song's own opening: its first `bars` (1 to 16, of
    // the first clock) are played once more before the song (duplicateTime)
    // under a new marker "Intro", and in that copy the drum tracks and the
    // lowest pitched part rest (muteSectionTrack), unless that would leave
    // it silent. The marker the song started with moves to where the song now
    // starts; without one a marker "Section" is put there. One undo step,
    // "Add an intro". Returns the intro's marker id and the resting tracks in
    // `out`; empty with `error` when nothing plays in those bars or the song
    // already starts with a section named Intro.
    std::string addIntro(int bars, std::vector<std::string>& out, std::string& error);
    // A bridge before a chorus: an empty section of `bars` bars (4, 8 or 16)
    // named Bridge opens before the marker (`beforeMarkerId`; empty: the last
    // marker named Chorus, Refrain or Hook), gets four chords of the key that
    // go somewhere else and end on the dominant ("vi | IV | ii | V" in a
    // major key, "VI | VII | iv | V" in a minor one, each for a quarter of
    // the bridge), and every track gets a part from them (partsFromChords).
    // One undo step, "Add a bridge". Returns the bridge's marker, with the
    // chords as written in `chords` and the clips in `parts`; empty with
    // `error` when no section is named for a chorus, the first clock has no
    // key at the marker, or its scale has no such chords. The parts are
    // played in `style` (see partsFromChords); left empty, in the style the
    // song's drums already play (songStyleInUse), else the default. An
    // unknown style is an error.
    std::string addBridge(const std::string& beforeMarkerId, int bars, std::vector<ChordPartClip>& parts, std::string& chords,
                          std::string& error, const std::string& style = {});
    // A pre-chorus before every chorus: an empty section of `bars` bars (2
    // or 4) named Pre-chorus opens before each marker named Chorus, Refrain
    // or Hook that has something before it other than a chorus or a
    // pre-chorus, gets chords of the key that climb to the dominant
    // ("ii | IV | V | V" in a major key, "iv | VI | VII | V" in a minor one;
    // "IV | V" and "VI | V" for two bars) and a part on every track, in
    // `style` or the style the song's drums already play (see addBridge).
    // One undo step, "Add pre-choruses". Returns the new markers in song
    // order, with the chords as written in `chords` and the clips in
    // `parts`; empty with `error` when no chorus can take one, the first
    // clock has no key there, or its scale has no such chords.
    std::vector<std::string> addPreChoruses(int bars, std::vector<ChordPartClip>& parts, std::string& chords, std::string& error,
                                            const std::string& style = {});
    // A solo before a chorus: an empty section named Solo, as long as the
    // first section named Verse, opens before the marker (`beforeMarkerId`;
    // empty: the last marker named Chorus, Refrain or Hook), gets that
    // verse's chords bar for bar, and every track gets a part from them as
    // in addBridge; the track that would play the verse's tune gets another
    // tune instead, in a clip named Solo. One undo step, "Add a solo".
    // Returns the solo's marker, with the chords by name in `chords` and
    // the clips in `parts`; empty with `error` when no section is named for
    // a verse or a chorus, or the first verse has no chord at its start.
    std::string addSolo(const std::string& beforeMarkerId, std::vector<ChordPartClip>& parts, std::string& chords, std::string& error,
                        const std::string& style = {});
    // A solo in a section that is there already: what `trackId` plays in
    // the section is cut out at its edges and replaced by a tune over the
    // section's chords, in a clip named Solo (`variation` 0 to 7 picks the
    // tune). With no track the one whose name says it carries the tune
    // (lead, melody, solo, flute, vocal, voice) is taken, else the pitched
    // MIDI track that sits highest in the section; `track` says which. A
    // track whose notes lie far below the tune (a bass) gets it octaves
    // lower, within an octave and a half above where it usually plays. One
    // undo step, "A solo in this section". Returns the clip; empty with
    // `error` when the marker starts no section, no track fits, the track
    // holds something other than MIDI there, or no chord sounds in it.
    // Another track that carried a tune in the section (an unmuted clip
    // named Melody or Solo) rests there, so two tunes do not play at once:
    // its clips in the section are muted as muteSectionTrack does, and
    // `rested` lists those tracks.
    std::string soloInSection(const std::string& markerId, const std::string& trackId, std::string& track, std::string& error, int variation = 5,
                              std::vector<std::string>* rested = nullptr);
    int muteSectionTrack(const std::string& markerId, const std::string& trackId, bool muted, std::string& error);
    // A section thinned to some of its parts in one step, each of the others
    // muted there as muteSectionTrack does and the kept ones brought back:
    // `keep` is "drums" (the drum tracks alone), "rhythm" (drums and the
    // bass: the pitched part with the lowest notes, as sketchSong tells it),
    // "noDrums" (everything else) or "all" (every track plays again). One
    // undo step; 0 and none when the section is already so. -1 with `error`
    // when the marker starts no section, `keep` is unknown, or nothing would
    // be left playing (no drum track there, or only drums).
    int breakDownSection(const std::string& markerId, const std::string& keep, std::string& error);
    // A section's tracks brought in one by one (or, with `out`, taken out
    // one by one): the tracks playing in it are put in order, drums first,
    // then the bass (as breakDownSection tells them), then the rest from the
    // top, and the section's bars of the first clock are shared out evenly,
    // a whole number of bars a step. Coming in, the first track plays from
    // the start and each next one is muted until its step; going out, the
    // last in that order leaves first and the first plays to the end. Clips
    // are cut at those bar lines and the pieces muted, as muteSectionTrack
    // does; nothing is removed. One undo step, "Bring the tracks in" or "Take
    // the tracks out". Returns the pieces muted, or -1 with `error` when the
    // marker starts no section, fewer than two tracks play in it, or it is
    // shorter than two bars.
    int staggerSection(const std::string& markerId, bool out, std::string& error);
    // The drums of a section in half time or double time: on each drum track
    // (trigger tracks and MIDI tracks whose instrument does not follow the
    // song's key) the clips are cut at the section's edges and what they play
    // there is spread over twice the time, the second half falling away, or
    // played twice in half the time each. A clip written as a pattern keeps
    // its text and gets a cycle twice or half as long; other clips are
    // unlinked and rewritten as plain notes. One undo step, "Half-time drums"
    // or "Double-time drums". Returns the clips changed, or -1 with `error`
    // when the marker starts no section or no drum clip plays in it.
    int sectionDrumFeel(const std::string& markerId, bool halfTime, std::string& error);
    // A section's drums thinned to the beat's bones: on each drum track the
    // clips are cut at the section's edges and only the kick, rim, snare and
    // clap (notes 35 to 40) and a crash (49, 57) stay; the hats, rides, toms
    // and the rest go. A clip written as a pattern, a looped or a linked one
    // becomes plain notes there. A clip that would fall silent, or has nothing
    // to lose, is left alone. One undo step, "Simpler drums". Returns the
    // clips changed (0 and no undo step when none), or -1 with `error` when
    // the marker starts no section or no drum clip plays in it.
    // A fill (a clip of a bar or less that runs up to the section's end without starting it) and a clip
    // named Crash are passed over, so fills and crashes written earlier stay as they are.
    // With `apply` false nothing changes and the clips that would be thinned are counted.
    // With `toRide` nothing is taken out: the closed and pedal hi-hats (42, 44) move to the ride cymbal (51)
    // instead, the lift a chorus gets from a drummer's right hand (undo step "Ride cymbal").
    int simplerSectionDrums(const std::string& markerId, std::string& error, bool apply = true, bool toRide = false);
    // Two tracks trade what they play in one section: the keys take the
    // guitar's line for the bridge and the guitar takes the keys' part. Both
    // tracks' clips are cut at the section's edges and the pieces inside
    // change tracks; everything outside the section stays. The tracks must
    // hold MIDI, follow one clock and both play notes or both be drum tracks,
    // as for swapTrackClips. One undo step, "Trade parts in a section".
    // Returns the clips that changed tracks, or -1 with `error` when the
    // marker starts no section, the tracks cannot trade, or neither has a
    // clip in the section.
    int swapSectionParts(const std::string& markerId, const std::string& a, const std::string& b, std::string& error);
    // Takes a section out with its marker (deleteTime over it). One undo step.
    bool deleteSection(const std::string& markerId, std::string& error);
    // Swaps a section with the one after it (`later`) or before it, with
    // everything in them. Both markers keep their ids. False with `error`
    // when there is no section on that side. One undo step.
    bool moveSection(const std::string& markerId, bool later, std::string& error);
    // Makes a section twice as long by repeating what is in it (`longer`), or
    // half as long by taking its second half out; the cut sits on the bar
    // line of the first clock nearest the middle. The marker stays, what
    // comes after moves. One undo step.
    bool resizeSection(const std::string& markerId, bool longer, std::string& error);
    // Opens an empty section of `bars` bars (1..64, of the first clock)
    // where the marker is: everything from the marker on moves later
    // (insertTime) and a new marker called `name` ("Section" when empty)
    // starts the gap. Returns the new marker's id, empty with `error` when
    // the marker is unknown or the bars are out of range. One undo step.
    std::string insertSection(const std::string& beforeMarkerId, int bars, const std::string& name, std::string& error);
    // A break: silence in the last beat or bar (of the first clock) before a
    // marker, so the section after it lands harder. `who` picks what stops:
    // 0 every track, 1 only the drum tracks (trigger tracks and those with
    // the Drum Machine), 2 every track but the drums. Clips are cut at the
    // edges and what lies inside is removed, as clearTime does; automation
    // stays. Returns how many clips or pieces went, -1 with `error` when the
    // marker is unknown or at the start, 0 when nothing played there. With
    // `afterOne` it is a stop: the last bar keeps its first beat, so everyone
    // lands on it together, and the rest of the bar is silent (undo step
    // "Stop before a section").
    // With `apply` false nothing changes: 1 says something would go.
    int breakBeforeSection(const std::string& markerId, bool wholeBar, int who, std::string& error, bool afterOne = false, bool apply = true);
    // A drum fill in the bar that ends at a marker, or before every marker
    // that is not at the start when `markerId` is empty. `trackId` is the
    // drum track (a trigger track or one with the Drum Machine); empty takes
    // the first. `fill` counts the fills of kStarterBeats from 0; -1 lets
    // them take turns so no two sections in a row start alike. What the track
    // held in that bar goes and a pattern clip takes its place. Asked for
    // every marker, a break or a stop is left alone: where the drums were
    // cut off within the two bars before a marker and nothing of theirs
    // plays in its last beat, no fill is written (name the marker to write
    // one anyway). One undo step. Returns the clips written in `out` and their number; -1 with
    // `error` when the marker, track or fill is unknown, there is no drum
    // track, or no marker has a bar before it.
    int fillBeforeSections(const std::string& markerId, const std::string& trackId, int fill, std::vector<ClipRef>& out, std::string& error);
    /// A crash cymbal on the first beat of a section (`markerId`), or of every section where the drums come
    /// in on that beat (empty). The drum track is `trackId`, or the first drum track. What the drums play in
    /// that beat stays under the crash, in a one-beat clip named "Crash". Returns the clips written: 0, with
    /// no undo step, when every section already starts with one; -1 with `error` on a refusal.
    int crashOnSections(const std::string& markerId, const std::string& trackId, std::vector<ClipRef>& out, std::string& error);
    // A turnaround before a section: the last bar of the first clock before
    // the marker gets the dominant seventh of the chord the section starts on
    // (the chord sounding at the marker, or without chords the tonic of the
    // key there), so the harmony pulls into the section. Chords inside that
    // bar are replaced, the section's first chord is written at the marker
    // when none starts there, and with `fitParts` the pitched parts playing
    // in the bar are moved onto the new chord (fitPartsToChords). `chord`
    // gets the chord written. One undo step, "Turnaround". Returns the notes
    // moved, or -1 with `error` when the marker is unknown or at the start,
    // the clock has neither chords nor key, or the bar already holds that
    // dominant in any colour (a seventh chord on the same root).
    int turnaroundBeforeSection(const std::string& markerId, bool fitParts, ChordPoint& chord, std::string& error);
    // Other chords for one section: `progression` is chords bar by bar,
    // separated by "|", by name or by their place in the key ("I V vi IV",
    // read in the key at the marker). It is repeated to fill the section's
    // bars on the first clock (cut short where the section ends) and written
    // over the chords that were there; the rest of the song keeps its chords.
    // With `fitParts` the notes the pitched parts play in the section are
    // moved onto the new chords (fitPartsToChords). `written` gets the bars
    // as written. One undo step, "Section chords". Returns the notes moved,
    // or -1 with `error` when the marker starts no section, the section is
    // shorter than a bar, or the text is not chords (numerals need a key).
    int setSectionChords(const std::string& markerId, const std::string& progression, bool fitParts, std::string& written,
                         std::string& error);
    // A pickup into a section on one pitched MIDI track: three eighth notes
    // in the last beat and a half before the marker that walk up the scale
    // into the first note the track plays in the section (the highest of the
    // notes that start first, within the section's first bar). The scale is
    // the key there, or without a key the major or minor scale of the chord
    // sounding at the marker. What the track played in that stretch is cut
    // away and the notes go in a new clip named "Pickup", whose id `clip`
    // gets. One undo step, "Pickup". Returns the notes written, or -1 with
    // `error` when the marker or track is unknown, the track is not a
    // pitched MIDI track, it plays nothing in the section's first bar, there
    // is no room before the marker, or the clock has neither key nor chords.
    int pickupIntoSection(const std::string& markerId, const std::string& trackId, std::string& clip, std::string& error);
    // A build into a section: the notes in the `bars` (1..4) bars of the first
    // clock before the marker grow louder, from 55 percent of their velocity at
    // the start to 110 percent just before the marker. MIDI clips there are cut
    // at the stretch's edges and unlinked; clips written as a pattern stay as
    // they are. Returns the notes changed, 0 when none play there (no undo
    // step), or -1 with `error`.
    int buildIntoSection(const std::string& markerId, int bars, std::string& error);
    // A whole section softer or louder: every note in it (from the marker to
    // the next, or to the end of the last clip) has its velocity multiplied by
    // `factor` (0.25..2, not 1), kept between 0.02 and 1. Clips are cut at the
    // section's edges and unlinked as for a build; pattern clips stay. Returns
    // the notes changed, 0 when none play there (no undo step), or -1 with
    // `error`.
    int sectionDynamics(const std::string& markerId, double factor, std::string& error);
    // A bigger section without new parts: on the tracks named (or, with none,
    // every pitched MIDI track whose notes there average middle range or
    // higher, so the bass stays single) each note in the section gets a copy
    // an octave above, a little softer. A note that already has its octave
    // above, or is itself the upper note of such a pair, is left, so a second
    // run adds nothing. Clips are cut at the section's edges and unlinked;
    // pattern and looped clips stay. One undo step, "Octave doubling". Returns
    // the notes added, 0 when none (no undo step), or -1 with `error` when
    // the marker starts no section or a named track is not a pitched one.
    // With `apply` false nothing changes and the clips that would gain notes are counted.
    int doubleSectionOctave(const std::string& markerId, const std::vector<std::string>& trackIds, std::string& error, bool apply = true);
    // The same chords in another shape for one section, so a second verse
    // does not sound like the first: on the tracks named (or every pitched
    // MIDI track) the chords in the section are turned as turnClipChords
    // does (an inversion up or down, opened out, closed up, or each moved
    // the least from the one before). Single notes stay, so a bass line or a
    // melody is untouched. Clips are cut at the section's edges and unlinked;
    // pattern and looped clips stay. One undo step, "Section voicings".
    // Returns the notes moved, 0 when no chord plays there (no undo step), or
    // -1 with `error`.
    // With `apply` false nothing changes and the clips whose chords would turn are counted.
    int turnSectionChords(const std::string& markerId, ChordTurn turn, const std::vector<std::string>& trackIds, std::string& error,
                          bool apply = true);
    // Turns one section, a loop with every part playing, into the sketch of
    // a song: five copies follow it and the six sections are named Intro,
    // Verse, Chorus, Breakdown, Chorus and Outro, with parts sitting out
    // (their clips muted, as muteSectionTrack does): no drums and no bass in
    // the intro, no lead in the verse, no drums and no lead in the
    // breakdown, no drums in the outro. Drums are trigger tracks and tracks
    // with a Drum Machine; the bass is the MIDI track with the lowest notes
    // (mean under C3), the lead the one with the highest when two other
    // pitched parts remain. A section is never left silent. Returns the six
    // markers in order; empty with `error` when there is no such section or
    // fewer than two tracks play in it. One undo step.
    // `form` picks the layout: "song" (the six above), "long" (Intro, Verse,
    // Chorus, Verse, Chorus, Bridge, Chorus, Outro) or "dance" (Intro, Build,
    // Drop, Break, Build, Drop, Outro, where the bass waits for the drop).
    // With `names` (2 to 24 of them) the layout is the caller's own: one
    // section per name, in order, and parts sit out by the word each name
    // starts with, as arrangeBySectionNames reads them ("Pre-chorus" has no
    // bass, "Solo" and "Chorus 2" keep every part). Same name, same colour.
    // When the first clock has a key and chords sound under the section,
    // three names get more than a copy: a section named Pre... takes
    // chords that climb to the dominant (ii IV V V; minor iv VI VII V,
    // spread over its bars) and one named Bridge or Middle the bridge's
    // (vi IV ii V; minor VI VII iv V), the parts moved onto them as
    // setSectionChords does; in one named Solo the lead plays another tune
    // (soloInSection). The stock forms follow the same rule.
    std::vector<std::string> sketchSong(const std::string& markerId, std::string& error, const std::string& form = "song",
                                        const std::vector<std::string>& names = {});
    // The arrangement a song's section names ask for, on a song where every
    // part plays throughout (a chart pasted in and a part written on every
    // track): in each section whose marker's name starts with one of these
    // words, any case, parts sit out as sketchSong has them. Intro: no drums,
    // no bass. Verse: no lead. Breakdown, Bridge, Break: no drums, no lead.
    // Build, Pre: no bass. Outro, Ending: no drums. Chorus, Hook, Drop,
    // Refrain and names it does not know: everything plays. The parts are
    // told over the whole song: the drum tracks, the pitched MIDI track
    // with the lowest notes (mean under C3) as the bass and the one with the
    // highest as the lead (only when a third pitched part is left to carry
    // a verse). Parts are only ever taken out (muteSectionTrack), never
    // brought back, and a section is never left silent. One undo step,
    // "Arrange by section name". `out` gets a row per section changed.
    // Returns the clips muted: 0 when every section already is so, -1 with
    // `error` when the song has no named sections or fewer than two parts.
    struct SectionSitOut {
        std::string marker, name;
        std::vector<std::string> tracks;
    };
    int arrangeBySectionNames(std::vector<SectionSitOut>& out, std::string& error);
    // Sets the sections apart by their names, with the section tools above in
    // one step: every Verse has its drums thinned to the kick and snare
    // (`simpleDrums`), a later Verse whose pitched parts play note for note
    // what the first Verse plays gets its chords an inversion higher
    // (`turnedChords`), every Chorus, Refrain or Hook has its hi-hats moved
    // to the ride cymbal (`rideCymbal`), and, when the song has two or more sections named
    // Chorus, Refrain or Hook, the last of them gets a stop before it (`stop`)
    // and its parts doubled an octave up (`doubled`). Each row of `out` is one
    // change made. A second run finds nothing left to do. One undo step,
    // "Set sections apart". Returns the changes made: 0 with no undo step
    // when there are none, -1 with `error` when no section is named for a
    // verse or a chorus.
    struct SectionVariation {
        std::string marker, name, change;
    };
    // With `apply` false nothing changes: `out` gets the changes that would be made.
    int varySectionsByName(std::vector<SectionVariation>& out, std::string& error, bool apply = true);
    // Sets how hard each section plays by its name: the choruses (and any section whose name has no rule) are
    // the measure, and an Intro, Verse, Pre-chorus, Build, Bridge, Breakdown or Outro has its note velocities
    // scaled so that it sits a set step below them. Only plain notes move; clips written as a pattern stay.
    // A section already within a few percent of its level is left, so a second run changes nothing. One undo
    // step, "Dynamics by section name". `out` gets a row per section changed. Returns the notes changed: 0
    // when every section already sits right, -1 with `error` when no section name has a rule or no section
    // at full level has notes.
    struct SectionLevel {
        std::string marker, name;
        double gain = 1.0;
        double mean = 0.0;  // the mean velocity of its plain notes before the change
    };
    // With `apply` false nothing changes: `out` gets every section with notes (gain 1 where it would be left)
    // and the count of sections that would change is returned.
    int dynamicsBySectionNames(std::vector<SectionLevel>& out, std::string& error, bool apply = true);
    // Whether arrangeBySectionNames has a rule for a section of this name.
    static bool sectionNameSitsOut(const std::string& name);
    // Moves the whole song to another key: every clock's key, key changes and
    // chords, and the notes of every MIDI clip on `trackIds`, by `semitones`
    // (-24 to 24, not 0). With no tracks named, every track that
    // transposesWithSong. A pattern clip written in steps of the key follows
    // the key; any other pattern clip becomes plain notes. A note that would
    // leave the 128 MIDI notes stays. Returns how many clips changed, -1 with
    // `error` when refused. One undo step.
    int transposeSong(int semitones, const std::vector<std::string>& trackIds, std::string& error);
    // Loosens the whole song: the notes of every MIDI clip on `trackIds` (with
    // none named, every track) start up to `timing` quarters (0..0.25) early
    // or late and play up to `velocity` (0..0.5) louder or softer, by chance
    // fixed by `seed`. Linked clips share their notes, so one of each link is
    // changed; clips written as a pattern stay as written. `notes` gets the
    // number of notes changed. Returns how many clips changed (0 and no undo
    // step when none), -1 with `error` when refused. One undo step.
    int humanizeSong(double timing, float velocity, uint32_t seed, const std::vector<std::string>& trackIds, int& notes,
                     std::string& error);
    // One swing for the whole song: every MIDI and trigger track (or only
    // `trackIds`) gets `swing` (0 straight .. 0.75) on `grid` (0.5 eighths or
    // 0.25 sixteenths), as setSwing does for one. Returns how many tracks
    // changed (0 and no undo step when all were there already), -1 with
    // `error` when refused. One undo step.
    int swingSong(double swing, double grid, const std::vector<std::string>& trackIds, std::string& error);
    // A MIDI track whose notes are pitches: not a trigger track, and no drum
    // rack in its slots.
    bool transposesWithSong(const std::string& trackId) const;
    // Puts clips of one track in a new order across the stretch they
    // occupy: the first named starts where the earliest of them starts now,
    // each follows the one before, and the gaps between them stay where they
    // were. The clips must be on one lane with no other clip of that lane
    // among them. Automation does not move. One undo step; false with
    // `error` when refused.
    bool arrangeClips(const std::string& trackId, const std::vector<std::string>& order, std::string& error);
    // Where the grid crosses a clip, for sliceClip: every bar line inside it
    // (`everyQuarters` 0, following meter changes), or every so many quarters
    // counted from the bar line before the clip. In quarters on the track's
    // clock; empty when none falls inside or there would be more than 256.
    std::vector<double> gridCuts(const std::string& trackId, const std::string& clipId, double everyQuarters = 0.0) const;
    // Empties a stretch of time (seconds) on these tracks, or on every track
    // when none are named: clips are cut at its edges and the pieces inside
    // removed. Nothing moves, so a gap is left. One undo step. Returns how
    // many pieces were removed, -1 when the stretch is not one.
    int clearTime(std::vector<std::string> trackIds, double fromSeconds, double toSeconds);
    // The clips on these tracks that overlap [from, to) seconds.
    std::vector<ClipRef> clipsBetween(const std::vector<std::string>& tracks, double fromSeconds,
                                      double toSeconds) const;
    // Joins clips of one type on a track into one clip that sounds the same,
    // from the first start to the last end. MIDI: the notes and controllers
    // as heard (windows, loops and cut notes applied). Audio: rendered with
    // gain, envelopes and fades to a new file; gaps become silence and
    // overlaps mix. Muted takes are refused. One undo step; returns the new
    // clip's id, or "" with `error`.
    std::string joinClips(const std::string& trackId, const std::vector<std::string>& clipIds, std::string& error);
    // Bounce in place of part of a track: renders it, through its instrument
    // and inserts, like tracks.bounce, in the background (the track's
    // `freezing` shows progress). When done, in one undo step: on a new audio
    // track after this one (same fader, pan and output), or on this track
    // (made without the inserts, which it then plays through), and the
    // source inside the range is muted, kept or deleted.
    struct BounceRange {
        double from = 0.0, to = 0.0;     // seconds; to <= from: the extent of the clips
        std::vector<std::string> clips;  // only these clips (empty: every clip)
        bool sameTrack = false;
        enum class Source { Mute, Keep, Delete };
        Source source = Source::Mute;  // Keep is refused on the same track
        double tail = 0.0;             // seconds rendered past `to`
    };
    bool bounceRange(const std::string& trackId, const BounceRange& range, std::string& error);

    // ---- missing audio. A project whose audio files have moved still opens:
    // their clips play silence and are listed here until relinked.
    struct MissingAudio {
        std::string file;  // the path the project expects
        int64_t frames = 0;  // what the clips need, to tell candidates apart
        std::vector<std::pair<std::string, std::string>> clips;  // (track, clip)
    };
    std::vector<MissingAudio> missingAudio() const;
    // Points every clip that uses `from` at `to` (a WAV file), keeping where
    // each clip starts and which part of the source it plays. One undo step.
    // Returns how many clips changed, or -1 with `error`.
    int relinkAudio(const std::string& from, const std::string& to, std::string& error);

    // ---- capture: what was just played, without having recorded it.
    // Every track remembers the MIDI it heard while it was not recording (the
    // last five minutes). captureMidi makes a clip of the last phrase on one
    // track, or on every track that heard one (`trackId` empty), and forgets
    // it. Played while the transport ran, notes land where they sounded;
    // played with it stopped, the first note starts the clip at the bar the
    // playhead is in. One undo step. Empty with `error` when nothing was played.
    std::vector<ClipRef> captureMidi(const std::string& trackId, std::string& error);
    bool canCaptureMidi(const std::string& trackId = {}) const;
    // Plays one MIDI message into a track as a keyboard would (a screen
    // keyboard, a web page, an agent): it sounds whether or not the track is
    // armed, is recorded while recording and can be captured. Channel voice
    // messages only (0x80..0xEF).
    bool playMidi(const std::string& trackId, uint8_t status, uint8_t data1, uint8_t data2);

    // ---- auditioning (the sample browser), mixed after everything else.
    Preview& preview() { return *preview_; }

    // Where a clip ends, in quarters on its track's clock.
    double clipEnd(const std::string& trackId, const std::string& clipId) const;

    // Seconds from the timeline start to a quarter on a clock, and back,
    // assuming the clock keeps its current tempo (what the arrange view shows).
    double secondsAt(const std::string& clock, double quarter) const;
    double quarterAt(const std::string& clock, double seconds) const;

    // ---- undo. Every edit made through a Session (by the app, the API or a
    // script) can be undone. Several calls can be grouped into one step.
    bool undo();
    bool redo();
    // The undo history. `undo` lists the steps that can be undone, oldest
    // first (the last one is what undo() takes back); `redo` lists what was
    // undone, the next one to redo first.
    struct History {
        std::vector<std::string> undo, redo;
    };
    History history() const;
    // Several steps at once (the project is rebuilt once, not once a step).
    // Returns how many were done.
    int undoSteps(int steps);
    int redoSteps(int steps);
    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    std::string undoLabel() const { return undo_.empty() ? std::string() : undo_.back().label; }
    std::string redoLabel() const { return redo_.empty() ? std::string() : redo_.back().label; }
    void beginEdit(const std::string& label);
    void endEdit();
    // Hook for project state a Session does not know itself (the mixer):
    // called with the whole project JSON after an undo or redo.
    void setApplyExtraJson(std::function<void(const nlohmann::json&)> fn) { applyExtraJson_ = std::move(fn); }

    // ---- project
    // A new empty project: one clock, one audio track, one MIDI track.
    void newProject();
    // Saves to a project folder (created if needed): project.json plus an
    // audio/ folder that every clip's audio is copied into.
    bool save(const std::string& folder, std::string& error);
    // Opens a project folder, a project.json, or a scene .json file.
    bool open(const std::string& path, std::string& error);
    // Performance mode. preload() reads the next project, its audio files
    // and its Faust modules and plugins ahead of time, while this one keeps
    // playing; open() of the same path then starts at once. Preloading
    // another path replaces it; open() of a different path drops it.
    struct PreloadInfo {
        std::string path;        // "" when nothing is preloaded
        bool ready = false;      // every slot has loaded (or failed)
        int slots = 0;           // slots that load in the background
        int slotsReady = 0;
        int audioFiles = 0;
        std::vector<std::string> errors;
    };
    bool preload(const std::string& path, std::string& error);
    PreloadInfo preloadInfo() const;
    // Show-safe mode: a flag for front ends to lock editing during a show
    // (the API refuses structural edits; the app hides editing). Transport,
    // tempo, mixing and opening projects stay available.
    void setShowSafe(bool on);
    bool showSafe() const { return showSafe_; }
    bool loadJson(const std::string& jsonText, const std::string& baseDir, std::string& error);
    std::string toJson() const;
    // What front ends want to keep with the project but the engine doesn't
    // use, such as track heights: a JSON object saved as "ui" in project.json.
    // Not part of undo, and setting it doesn't mark the project edited.
    const std::string& uiJson() const { return uiJson_; }
    void setUiJson(const std::string& text) { uiJson_ = text; }
    // ---- project templates (SessionTemplates.cpp). A template is a project
    // to start a new one from. Built-in ones are project documents the host
    // registers; a person's own are project folders (<name>.signalbox, audio
    // included) in the templates folder.
    void setTemplateFolder(const std::string& folder);  // empty: no folder (nothing to list or save)
    const std::string& templateFolder() const { return templateFolder_; }
    // `jsonText` is a project document; its "template" object gives the name and description.
    void addBuiltinTemplate(const std::string& id, const std::string& jsonText);
    // The rack presets that come with Signalbox (racks/*.json), registered at
    // start-up with their devices' paths made whole. `rack` is a RackSpec as
    // JSON text. Adding one with a name that is there replaces it.
    struct RackPreset {
        std::string name, description, type;  // type: "audio" or "instrument"
        std::string rack;
    };
    void addRackPreset(const RackPreset& preset);
    const std::vector<RackPreset>& rackPresets() const { return rackPresets_; }
    std::vector<TemplateInfo> templates() const;  // built-in first, then the person's by name
    // Starts a new, unsaved project from a template (like newProject: the undo history starts empty).
    bool newFromTemplate(const std::string& id, std::string& error);
    // Saves the open project as a template called `name` without changing
    // which project is open. `replace` overwrites one of the same name.
    bool saveTemplate(const std::string& name, bool replace, std::string& error, std::string* id = nullptr);

    // ---- markers (SessionMarkers.cpp). Undoable; ids are "m1", "m2", ...
    const std::vector<MarkerInfo>& markers() const { return markers_; }
    // Adds one; an empty name picks the next free letter ("A", "B", ...). Returns its id.
    std::string addMarker(double seconds, const std::string& name = {}, int colour = -1);
    // Moving a marker moves its end with it, unless `endAsGiven` (then `end`
    // is taken as it is; -1 removes the end). An end at or before the marker
    // is refused.
    bool updateMarker(const MarkerInfo& marker, std::string& error, bool endAsGiven = false);
    // Marks the sections of a song that was arranged without markers, from
    // where the set of sounding tracks changes: bar by bar of `clock`, the
    // tracks with a clip that is not muted are taken, and a marker goes on
    // each bar line where that set differs from the bar before. Stretches
    // with the same tracks get the same letter (A, B, A, C) and colour; a
    // stretch where nothing plays gets no marker. One undo step. Returns the
    // new markers' ids in order; empty with `error` when the song has markers
    // already, holds no clips, or the same tracks play from start to end.
    std::vector<std::string> markSectionsFromClips(const std::string& clock, std::string& error);
    // Gives sections that have only a letter (or "Section 3", "Marker 2") a
    // name from how many tracks play in them, read on `clock`: the fullest
    // are "Chorus", thinner ones "Verse", a thinner first section "Intro", a
    // thinner last one "Outro", and a middle section with half the tracks or
    // fewer after a chorus "Breakdown". Markers with a name of their own keep
    // it. Same name, same colour. One undo step. Returns the ids of the
    // markers renamed; empty with `error` when there are fewer than two
    // sections, every section has as many tracks, or every one has a name.
    std::vector<std::string> nameSectionsByParts(const std::string& clock, std::string& error);
    // Lays a song's form out as markers: one at the start of each section of
    // `text` (see parseSongForm in SongForm.h), counted in bars of `clock`
    // from the bar line at or after `atSeconds`, and one named "End" where the
    // last section ends. Markers that were inside that stretch go. Sections of
    // the same name share a colour. One undo step. Returns the new markers'
    // ids in order (the End marker last); empty with `error` when refused.
    // With `replaceLater`, every marker from the form's start on goes, also
    // those after its end: the way to write a changed form over the old one.
    std::vector<std::string> writeSongForm(const std::string& clock, const std::string& text, double atSeconds, std::string& error,
                                           bool replaceLater = false);
    // The other way round: the markers read back as a form, "Intro 4 | Verse
    // 8", in bars of `clock` (to the nearest bar, one at least). A last marker
    // named "End" closes the form and is not a section; without it the last
    // section runs to the end of the last clip, or has no number when nothing
    // follows it. `atSeconds` is where the first marker is. Empty when there
    // are no markers or no such clock.
    std::string songForm(const std::string& clock, double& atSeconds) const;
    // The song read as sections, for a person or an agent to take in at once:
    // each marker's section (and what lies before the first marker, with no
    // marker id; the whole song as one section when there are no markers) with
    // where it is, its first bar (counted from 1) and length in bars of
    // `clock`, the chords sounding in it written bar by bar ("Am F | C G"),
    // and the tracks that sound in it (a clip there that is not muted).
    // Empty when the clock is unknown or nothing is on the timeline.
    struct SectionOutline {
        std::string marker, name;
        double from = 0.0, to = 0.0;
        int bar = 1, bars = 0;
        std::string chords;
        std::vector<std::string> tracks;
        double level = -1.0;  // mean velocity (0..1) of the notes that start in it; -1 without notes
    };
    std::vector<SectionOutline> songOutline(const std::string& clock) const;
    // The song's chords as a chart to read from, play from or paste into a
    // message: a first line with the key, tempo and meter, then each section
    // (as songOutline finds them) by name with its length, and its bars four
    // to a line between bar lines: "| Dm9 | G13 | Cmaj9 | A7b13 |". A bar
    // that repeats the single chord of the bar before is written "%". With
    // `numerals` the chords are written by their place in the key at each
    // chord ("ii9", "V13"), which reads the same in any key and goes back in
    // through writeChords; a chord where there is no key keeps its name.
    // Without sections the chart covers the chord lane to the end of its
    // last chord's bar. Empty when the clock is unknown or has no chords.
    std::string chordChart(const std::string& clock, bool numerals) const;
    // The other way: a chart as text becomes chords and section markers.
    // Each line is a row of chords as writeChords reads them ("| C | % | F G |",
    // or without bar lines a bar per chord; numerals in the key at `at`), or
    // a section's name: a line that is not chords, or one that ends in ":",
    // stands in [brackets] or carries a "(4 bars)" note, which also makes a
    // section of a name that could be a chord ("A:", "[B]"). Blank lines and
    // a first line that tells the tempo ("... BPM ...") are skipped, so what
    // chordChart writes reads back in. The chords are written from quarter
    // `at` of the clock as by writeChords, and each named section gets a
    // marker where its first row starts (the same name, the same colour);
    // markers that were inside the stretch are replaced when the chart names
    // any section. One undo step, "Chord chart". `markers` gets the new
    // markers' ids and `end` the quarter where the chart ends. False with
    // `error` when the clock is unknown, the chart has no chords, or a word
    // in a row of chords is not a chord.
    // With `apply` false the chart is only read: true when it could be written, and nothing changes.
    bool writeChordChart(const std::string& clock, const std::string& text, double at, std::vector<std::string>& markers, double& end,
                         std::string& error, bool apply = true, bool header = false);
    // What a chart's first line says ("G Major, 96 BPM, 3/4", as chordChart writes it): the key, the tempo
    // and the meter, each left at -1, empty or 0 when the line does not give it. False when there is no such line.
    static bool chartHeader(const std::string& text, int& root, std::string& scale, double& bpm, int& numerator, int& denominator);
    bool removeMarker(const std::string& id);
    // Bumped by every marker change (to notice them without a listener).
    uint64_t markersGeneration() const { return markersGen_; }
    // ---- cue list (SessionCues.cpp). Edits are undoable; ids are "q1", "q2", ...
    const std::vector<CueInfo>& cues() const { return cues_; }
    // Inserts at `index` (-1 or past the end appends). Returns the id, or "" with `error`.
    std::string addCue(const CueInfo& cue, int index, std::string& error);
    bool updateCue(const CueInfo& cue, std::string& error);
    // Removing a marker's last cue removes the marker too (they are one thing).
    bool removeCue(const std::string& id);
    bool moveCue(const std::string& id, int index);
    // Puts the list back in time order: one cue per marker, each keeping the
    // follow action of that marker's first cue (repeats are dropped).
    void cuesFromMarkers();
    // The cue that stands for a marker: its first in the list ("" for none).
    std::string cueForMarker(const std::string& markerId) const;
    uint64_t cuesGeneration() const { return cuesGen_; }
    // Each cue's span on the timeline, in list order (-1 where it has none).
    struct CueSpan {
        double start = -1.0, end = -1.0;
        // Bars loopFrom..loopTo of a Loop cue, in seconds (-1: it loops whole).
        double loopStart = -1.0, loopEnd = -1.0;
    };
    std::vector<CueSpan> cueSpans() const;
    // How many bars of the first clock a cue covers, counted as loopFrom and
    // loopTo count them (the bar its marker is in is 1; a bar it only
    // starts counts). 0 when it has no end or no clock.
    int cueBars(const std::string& id) const;
    CueState cueState() const;
    // Go: stopped, plays the current cue (or the first); waiting, plays now;
    // playing, goes on to the next cue at the end of this one (which also
    // ends a loop and skips a stop).
    bool cueGo(std::string& error);
    // Goes to a cue: when is "now", "bar" or "end" (of the cue playing).
    // Stopped, it goes there and plays if `play`, else waits there ready.
    bool cueJump(const std::string& id, const std::string& when, bool play, std::string& error);
    // Forgets a queued jump and a running wait.
    void cueCancel();
    // Where recordings go while the project has not been saved yet.
    void setScratchDirectory(const std::string& dir) { scratchDir_ = dir; }

    // ---- mixer (SessionMixing.cpp). A strip is a track or a group (see
    // GroupInfo: groups nest, the tree is the routing, and there is no
    // required master). "master" still names the main group: the first one
    // going straight to the mix outputs. Mixer changes send a Mixer event
    // with the strip's id in trackId.
    std::vector<BusInfo> buses() const;  // the sum groups, in order
    // A sum group with no children, going to the main group (old name).
    std::string addBus(const std::string& name = {});
    bool removeBus(const std::string& id);  // removeGroup
    bool renameBus(const std::string& id, const std::string& name);
    bool setBusGain(const std::string& id, float gain);  // any group
    bool setBusPan(const std::string& id, float pan);
    bool setBusMuted(const std::string& id, bool muted);
    bool setBusClock(const std::string& id, const std::string& clock);
    // Effects on a sum group (slot 0..3). Loads on this thread.
    bool setBusSlot(const std::string& id, int slot, const SlotSpec& spec, std::string& error);
    // Where a track or group goes: a group id, a pair of outputs ("out:1-2",
    // "out:3-4", ...) or "none". Putting a strip in a group is this. A group
    // cannot go into itself or a group inside it.
    bool setOutput(const std::string& strip, const std::string& output);
    bool setOutput(const std::string& strip, const std::string& output, std::string& error);
    bool checkOutput(const std::string& strip, const std::string& output, std::string& error) const;
    // The outputs that are "the mix": what the loudness meter measures and
    // what export renders as the mix. Default out:1-2.
    bool setMixTarget(const std::string& output, std::string& error);
    std::string mixTarget() const;
    // A track's send `index` (0..3) to a sum group; an empty bus turns it off.
    bool setSend(const std::string& trackId, int index, const std::string& bus, float level, bool preFader);
    bool stripInfo(const std::string& id, StripInfo& out) const;
    // Replaces a lane (points sorted by quarter on the strip's clock); no points removes it.
    bool setAutomation(const std::string& strip, const std::string& target, std::vector<AutomationPoint> points,
                       std::string& error);
    bool setAutomationEnabled(const std::string& strip, bool on);  // read or off

    // ---- automation modes, overrides and recording (SessionAutomation.cpp).
    // See AutomationMode. Hand moves reach automation through every way a
    // control changes: setControl (on-screen controls, MIDI learn, the API)
    // and the plain setters (setGain, setParameter, setSend, ...).
    bool setAutomationMode(const std::string& strip, AutomationMode mode, std::string& error);
    // Lets overridden lanes play again: one target, every target of a strip
    // (target ""), or every strip (strip ""). False when nothing was overridden.
    bool reenableAutomation(const std::string& strip = {}, const std::string& target = {});
    // Whether any lane anywhere is overridden (the arrange view's re-enable button).
    bool automationOverridden() const;
    // A front end holds (down) or lets go of a control, for touch and latch.
    // Without it a control counts as held while it keeps moving, and let go
    // after about half a second without a change (MIDI knobs, the API).
    void touchControl(const std::string& strip, const std::string& target, bool down);
    // Moving or duplicating a clip takes the automation under it along
    // (saved with the project; on by default).
    void setAutomationFollowsClips(bool on);
    bool automationFollowsClips() const;
    // Moves the points of every lane of a strip in [from, to) by `delta`
    // quarters, replacing what was at the destination; with `copy` the
    // originals stay. One undo step.
    bool shiftAutomation(const std::string& strip, double from, double to, double delta, bool copy);
    // The device chain: bypass a slot (an effect passes audio through, an
    // instrument goes silent), set its wet/dry mix (0..1), or move a slot's
    // contents to another position (track inserts 1..4, bus slots 0..3),
    // shifting the slots between. Moving reloads the processors that move.
    bool setSlotBypass(const std::string& strip, int slot, bool bypass, std::string& error);
    bool setSlotMix(const std::string& strip, int slot, float mix, std::string& error);
    // Sidechain: the device in this slot (a compressor, a gate, any effect
    // that takes a key) listens to track `source`, after that track's own
    // effects and before its fader, so a muted track can still be a key.
    // "" disconnects it. Refused when it would make a loop of tracks
    // listening to each other. The setting stays with the slot whether or
    // not what is loaded there uses it (StripInfo::slotTakesSidechain).
    // A source written "in:3" is hardware audio input 3 instead (in:1 up to
    // in:32): a talk microphone can duck the music without being on a track.
    bool setSlotSidechain(const std::string& strip, int slot, const std::string& source, std::string& error);
    // The input a key source names ("in:3" gives 3), or 0 when it names a track.
    static int keyInput(const std::string& source);

    // ---- modulation (SessionModulation.cpp; docs/MODULATION.md)
    // Modulators on a track or group move its gain, pan, sends and any
    // parameter of its devices by themselves, on top of where the control
    // sits or its automation.
    std::vector<ModulatorInfo> modulators(const std::string& strip) const;
    // Replaces a strip's modulators (at most kMaxStripMods). A modulator with
    // an empty id gets a new one. One undo step.
    bool setModulators(const std::string& strip, std::vector<ModulatorInfo> mods, std::string& error);
    // Adds one of a type ("lfo", ...) with default settings; returns its id, "" with a reason.
    std::string addModulator(const std::string& strip, const std::string& type, std::string& error);
    bool removeModulator(const std::string& strip, const std::string& id, std::string& error);
    // Changes one setting ("rate", "depth", "on", "s3", ...).
    // A modulator's own setting as a target, "mod:ID:SETTING" ("mod:m1:rate"): the setting's range and
    // where it is set by hand. False when the strip has no such modulator or setting.
    bool modTarget(const std::string& strip, const std::string& target, ParameterInfo& info, float& value,
                   std::string* modName = nullptr) const;
    bool setModulatorSetting(const std::string& strip, const std::string& id, const std::string& setting, float value,
                             std::string& error);
    // Points a modulator at a target ("gain", "pan", "send:N", "param:SLOT:ID")
    // with an amount -1..1; amount 0 takes the route away.
    bool routeModulator(const std::string& strip, const std::string& id, const std::string& target, float amount,
                        std::string& error);
    bool moveSlot(const std::string& strip, int from, int to, std::string& error);
    // Puts every slot in a new order in one step: order[newIndex] = oldIndex,
    // listing each slot once (a track's instrument slot stays first).
    // Parameters, automation, overrides and controls follow their device.
    bool reorderSlots(const std::string& strip, const std::vector<int>& order, std::string& error);
    // Copy and paste a device: copyDevice reads what a track's or group's
    // slot holds (false when empty); pasteDevice loads a copy into a slot
    // (at or past the end grows the chain), replacing what was there, with
    // the copied parameter values, on/off and wet/dry. One undo step.
    bool copyDevice(const std::string& strip, int slot, DeviceCopy& out) const;
    bool pasteDevice(const std::string& strip, int slot, const DeviceCopy& copy, std::string& error);
    // Takes a slot out of a track (inserts, not the instrument) or a sum
    // group: what it held stops, the slots after it move up one with what
    // they hold still running, and its parameters, automation and controls
    // go with it. One undo step.
    bool removeSlot(const std::string& strip, int slot, std::string& error);
    // Parameters of the processor in a slot (track slots 0..4, bus slots 0..3).
    std::vector<ParameterValueInfo> parameters(const std::string& strip, int slot) const;
    // A value of one of those parameters in the device's own words (see
    // Processor::parameterText), or empty.
    std::string parameterText(const std::string& strip, int slot, const std::string& paramId, float value) const;
    // What the device in a slot shows but nobody sets (a compressor's gain
    // reduction, a looper's place in its loop), read now. Empty for a device
    // with nothing to show. Cheap: made to be read many times a second.
    std::vector<ReadoutValueInfo> readouts(const std::string& strip, int slot) const;
    bool setParameter(const std::string& strip, int slot, const std::string& paramId, float value, std::string& error);
    // Sets several parameters of one slot as one undo step (a preset). Ids
    // the device does not have are skipped; with `othersToDefault` every
    // parameter not named goes back to where the device starts. Returns how
    // many were named and set, or -1 with `error` when there is no such slot.
    int setParameters(const std::string& strip, int slot, const std::map<std::string, float>& values,
                      bool othersToDefault, std::string& error);
    // Moves the knobs of the device in a slot a random way from where they
    // are, each by at most `amount` (0..1) of its travel, as one undo step.
    // See variedParameters for what is left alone. The same `seed` moves
    // them the same way. Returns how many moved, or -1 with `error`.
    int varyParameters(const std::string& strip, int slot, float amount, std::uint32_t seed, std::string& error);
    // Samples from the timeline to the outputs (delay compensation).
    int mixLatency() const;

    // ---- sync. Clocks by id; "" turns it off. Kept when a project opens
    // (applied to a clock with the same id) and not saved in projects: they
    // describe the studio, not the song.
    struct SyncInfo {
        std::string midiClockOut;   // clock sending MIDI clock
        std::string midiClockIn;    // clock following incoming MIDI clock
        std::string externalClock;  // clock following the external source (Ableton Link)
        double midiClockInBpm = 0;  // tempo heard on the input, 0 when none arrives
        int timecodeFps = 0;        // MIDI timecode out: 24, 25 or 30 frames a second; 0 is off
        double timecodeOffset = 0;  // the time of day at the timeline's start, in seconds
        bool timecodeIn = false;    // the transport follows incoming MIDI timecode
        int ltcInput = 0;           // the hardware input timecode as audio (LTC) is followed on; 0 is off
        std::string timecodeInHeard;  // the timecode last heard, "hh:mm:ss:ff" (";ff" for drop frame); "" when none
        double timecodeInFps = 0;     // its rate: 24, 25, 29.97 or 30; 0 when none
    };
    // Follow MIDI timecode arriving on any MIDI input. The timeline's start is the offset of setTimecodeOut.
    void setTimecodeIn(bool on);
    // Follow LTC (timecode as audio) on a hardware input, 1 to 64; 0 turns it off.
    bool setLtcInput(int input);
    // MIDI timecode goes to the same device as MIDI clock out.
    bool setTimecodeOut(int fps, double offsetSeconds);
    bool setMidiClockOut(const std::string& clock);
    bool setMidiClockIn(const std::string& clock);
    // The host (app, signalboxd) registers its external clock source once,
    // such as Ableton Link; it must outlive the session. Null: none here.
    void registerExternalClock(ExternalClock* source);
    // Follow the registered source on this clock ("" leaves the network).
    bool setExternalClock(const std::string& clock);
    bool hasExternalClock() const { return externalSource_ != nullptr; }
    int externalClockPeers() const { return externalSource_ ? externalSource_->peers() : 0; }
    SyncInfo syncInfo() const;
    // Audio thread, right after process(): the MIDI clock messages of that
    // block, with sample offsets into it.
    std::span<const MidiEvent> syncOutput() const { return {syncOut_.data(), syncOutSize_}; }
    // Audio thread, right after process(): MIDI that tracks send to outputs
    // in that block, in time order, with sample offsets into it. `port` is
    // an index; midiOutputName(port) (main thread) says which output.
    std::span<const OutgoingMidi> midiOutput() const { return {midiOut_.data(), midiOutSize_}; }
    std::string midiOutputName(int port) const;
    // The outputs tracks send to now, for a host to open.
    std::vector<std::string> midiOutputsInUse() const;

    // ---- track kinds. Bundled kinds are always present; a host loads kind
    // folders (~/.signalbox/kinds) and extensions register more at run time.
    // Kinds are not saved in projects: a track saves its kind's id and its
    // whole contents, so it loads even where its kind is not installed.
    const TrackKinds& kinds() const { return kinds_; }
    // Adds or replaces a kind (owner: an extension id, or "" for the host).
    bool registerKind(TrackKindDef def, std::string& error);
    bool unregisterKind(const std::string& id, const std::string& owner);
    int loadKindFolder(const std::string& dir, std::vector<std::string>& errors);
    bool setKindEnabled(const std::string& id, bool on);
    void setDisabledKinds(const std::vector<std::string>& ids);

    // ---- signals and ports (SessionSignals.cpp). Signal tracks hold curve
    // and cue lanes on their clock; output ports (registered at run time by
    // extensions, not saved) receive frames computed ahead of time.
    std::string addSignalTrack(const std::string& typeId, const std::string& name = {},
                               const std::string& clock = {});
    bool setSignalTrack(const std::string& trackId, SignalTrack signal, std::string& error);
    bool setSignalLane(const std::string& trackId, SignalLane lane, std::string& error);
    bool registerPort(PortInfo port, std::string& error);
    bool unregisterPort(const std::string& id);
    std::vector<PortInfo> ports() const;
    bool registerTrackType(TrackTypeInfo type, std::string& error);
    std::vector<TrackTypeInfo> trackTypes() const;
    // Drops every port and track type an owner registered (it disconnected).
    void removeOwned(const std::string& owner);
    // Where frames go. Called on the message thread from idle().
    void setPortSink(std::function<void(const PortFrame&)> sink) { portSink_ = std::move(sink); }
    // Computes and hands over every frame due before nowMs + lead. idle()
    // calls it with the current time; tests call it directly.
    void pumpSignals(double nowMs);
    // Unix time in milliseconds, the clock frames are stamped with.
    static double wallMs();

    // ---- controls, groups and meters (SessionControls.cpp)
    // The controls a strip shows. Strips are tracks and groups.
    std::vector<ControlInfo> controls(const std::string& strip) const;
    // Moves a control (undoable; follows link groups). Values outside the range are clamped.
    bool setControl(const std::string& strip, const std::string& control, float value, std::string& error);
    // Adds a control to a strip: a parameter of one of its slots (param:SLOT:ID;
    // range and label come from the parameter unless given), or any target.
    bool pinControl(const std::string& strip, ControlSpec spec, std::string& error);
    bool unpinControl(const std::string& strip, const std::string& control);
    // The controls an extension's track kind declares; replaces the built-in
    // list of that strip. Not undoable; the declaring code sets it again on load.
    bool declareControls(const std::string& strip, std::vector<ControlSpec> controls, std::string& error);
    // Called for controls whose target the Session does not know itself
    // ("port:..." and "value:..."), with the new value. Return false to refuse it.
    void setControlHook(std::function<bool(const std::string& strip, const std::string& target, float value)> hook) {
        controlHook_ = std::move(hook);
    }
    // Every group, parents before their children.
    std::vector<GroupInfo> groups() const;
    bool group(const std::string& id, GroupInfo& out) const;
    // A new group around `members` (tracks and groups): it goes where they
    // went if they all went to the same place, else to the main group, and
    // they move into it. kind: "sum", "vca" or "link" (a vca group with link on).
    std::string addGroup(const std::string& name, const std::string& kind, const std::vector<std::string>& members,
                         std::string& error);
    // A second copy of a group with everything inside it: its tracks (with
    // their clips unless `withClips` is false), the groups nested in it, and
    // each one's sounds, settings, sends and automation. The copy goes where
    // the original goes; names get the next free number ("Drums 2"). Returns
    // the new group's id, "" with `error` when refused. One undo step.
    std::string duplicateGroup(const std::string& id, bool withClips, std::string& error);
    // Ungroups: the children move to where the group went; sends to it stop.
    bool removeGroup(const std::string& id);
    // Deletes tracks and groups; a group goes with everything inside it.
    // Unknown ids are skipped. One undo step. Returns how many tracks and
    // groups were removed.
    int removeTracksAndGroups(const std::vector<std::string>& ids);
    // Sets name, kind (sum or vca), link, members (children not listed move
    // out to where the group goes), output, port, gain, pan, muted,
    // intensity and colour.
    bool updateGroup(const GroupInfo& group, std::string& error);
    // MIDI learn: the next control change that reaches handleMidiControl()
    // moves this control from then on. An empty strip cancels.
    void learnControl(const std::string& strip, const std::string& control);
    bool unlearnControl(const std::string& strip, const std::string& control);
    std::pair<std::string, std::string> learning() const { return learning_; }
    // Where every control that follows an OSC address stands now, as the 0..1 that address would send to put
    // it there (for sending the value back to the controller).
    std::vector<std::pair<std::string, float>> oscControlPositions() const;
    // The same for controls that follow a MIDI controller: the control change that would put each where it
    // stands now (for motor faders, LED rings and lit buttons).
    struct MidiControlPosition {
        int channel = 1;  // 1..16
        int cc = 0;
        int value = 0;  // 0..127
    };
    std::vector<MidiControlPosition> midiControlPositions() const;
    // A MIDI control change from any input (channel 1..16, value 0..127).
    // Returns true when it moved a control or was learned.
    bool handleMidiControl(int channel, int cc, int value);
    // The same for OSC: a message at an address that is not one of the API's
    // own, with a value from 0 to 1. While learning it becomes the control's
    // source; after that it moves the control over its whole range.
    bool handleOscControl(const std::string& address, float value);
    std::vector<StripMeter> meters() const;
    LoudnessInfo loudness() const;  // the mix outputs
    // Loudness of the mix outputs (strip "", "mix") or of a sum group (by id;
    // "master" is the main group). False for tracks, vca groups (no audio of
    // their own) and unknown ids.
    bool loudness(const std::string& strip, LoudnessInfo& out) const;
    // The spectrum of the same signal now: `bands` (8 to 256) levels in dBFS,
    // evenly spaced in pitch from 20 Hz to 20 kHz, over the last 4096 samples.
    struct SpectrumInfo {
        double sampleRate = 48000.0;
        std::vector<float> frequencies;  // each band's centre, Hz
        std::vector<float> levels;       // dBFS; a full-scale sine reads 0, silence -120
    };
    bool spectrum(const std::string& strip, int bands, SpectrumInfo& out) const;
    // Clears clip lights and starts every loudness measurement again.
    void resetMeters();
    // Starts one loudness measurement again (integrated, range and maxima):
    // the mix ("" or "mix") or a sum group. False when there is none.
    bool resetLoudness(const std::string& strip);

    // ---- export (SessionExport.cpp). Renders offline, a slice per idle().
    bool startExport(const ExportOptions& options, std::string& error);
    ExportStatus exportStatus() const;
    void cancelExport();

    // ---- freeze and bounce in place (SessionFreeze.cpp). A track is
    // rendered offline from its start, before its fader and pan, `tail`
    // seconds past its last clip (or for `seconds` when given). Freezing
    // then plays that render in place of the track's instrument and inserts
    // (they stay loaded, so unfreezing is instant); bouncing puts it on a new
    // audio track after this one and mutes this one. Renders run a slice per
    // idle(); TrackInfo.freezing shows progress. Signal tracks make no audio
    // and cannot be frozen.
    bool freezeTrack(const std::string& id, double tail, double seconds, std::string& error);
    bool bounceTrack(const std::string& id, double tail, double seconds, std::string& error);
    bool unfreezeTrack(const std::string& id, std::string& error);
    bool cancelFreeze(const std::string& id);

    // ---- racks (SessionRacks.cpp; see Rack.h). A rack is a slot of kind
    // "rack" whose SlotSpec::code holds its RackSpec as JSON; a new one can
    // be loaded with empty code and name "audio" or "instrument".
    // The rack in a slot (false when the slot holds no rack).
    bool rack(const std::string& strip, int slot, RackSpec& out) const;
    // Changes a rack's chains, devices, zones or macros. Devices that stay
    // keep running; new ones load now. One undo step ("Rack").
    bool setRack(const std::string& strip, int slot, const RackSpec& spec, std::string& error);
    // Puts what a slot holds into a new rack (one chain), keeping its
    // settings, parameter values, automation and controls. One undo step.
    bool groupIntoRack(const std::string& strip, int slot, std::string& error);
    // Load errors of a rack's devices, by device id.
    std::map<std::string, std::string> rackErrors(const std::string& strip, int slot) const;
    // The processor in a track's or group's slot (nullptr when empty).
    Processor* stripSlotProcessor(const std::string& strip, int slot) const;

private:
    // The notes of non-pattern MIDI clips between two times get their velocity
    // multiplied by a gain that runs from `gainFrom` to `gainTo` across the
    // stretch. Shared by buildIntoSection and sectionDynamics.
    int shapeSectionVelocities(double from, double at, double gainFrom, double gainTo, const char* label);
    // Runs `edit` on a copy of a MIDI clip's notes and keeps the result as one undo step when it
    // changed something. Returns what `edit` returned, or -1 when there is no such MIDI clip.
    int editClipNotes(const std::string& trackId, const std::string& clipId, const char* undoName,
                      const std::function<int(std::vector<ClipNote>&)>& edit);
    friend struct SessionMixer;
    friend struct SessionExporter;
    friend struct SessionControls;
    // Racks: a slot loader for kind "rack", and changing a loaded rack in place.
    SlotLoadResult loadRack(const SlotSpec& spec, double sampleRate, int maxBlock);
    bool reconcileRack(Processor* p, const SlotSpec& spec, std::string& error);
    friend struct SessionAutomation;
    // Automation (SessionAutomation.cpp): recording, message-thread lanes.
    void automationIdle();
    // A control was set by hand (not by automation, undo or loading):
    // overrides its lane, or records it in touch, latch and write.
    void handMoved(const std::string& strip, const std::string& target, float value, float before);
    // Mixer and export hooks for the rest of Session.
    void onSlotInstalled(const std::string& trackId, int slot, Processor* p);
    std::string mixerJson() const;
    void applyMixerJson(const std::string& text);
    void controlsToJson(nlohmann::json& mixer) const;
    void controlsFromJson(const nlohmann::json& mixer);
    std::function<bool(const std::string&, const std::string&, float)> controlHook_;
    std::pair<std::string, std::string> learning_;
    bool handleLearnedSource(int channel, int cc, const std::string& osc, float pos);
    std::string uiJson_ = "{}";
    std::vector<MarkerInfo> markers_;
    int markerCounter_ = 0;
    uint64_t markersGen_ = 0;
    void markersFromJson(const nlohmann::json& project);
    nlohmann::json markersToJson() const;
    std::vector<CueInfo> cues_;
    int cueCounter_ = 0;
    uint64_t cuesGen_ = 0;
    // What the engine's cue plan was built from, to rebuild it when it changes.
    uint64_t cuePlanCues_ = ~0ull, cuePlanMarkers_ = ~0ull;
    double cuePlanRate_ = 0.0;
    int quantize_ = 0;  // Engine::setLaunchQuantize's mode
    static int quantizeMode(const std::string& name);  // -1 when unknown
    const Engine* cuePlanEngine_ = nullptr;
    const TimeMap* cuePlanMap_ = nullptr;
    void cuesFromJson(const nlohmann::json& project);
    nlohmann::json cuesToJson() const;
    void syncCuePlan(bool force = false);
    int cueIndex(const std::string& id) const;
    CueSpan cueSpanOf(const CueInfo& q) const;  // ignores skip
    // Gives every marker without a cue one, placed after the cue of the marker
    // before it in time. Returns whether the list changed (bumps cuesGen_).
    bool ensureMarkerCues();
    void exportIdle();
    void listenIdle();
    // drums, bass, lead or support: a part's place in a first balance, by its kind, name and notes.
    std::string balanceRole(const TrackInfo& t) const;

    struct TrackModel {
        std::string id;
        std::string name;
        std::string kind = "midi";
        bool holdsSignal = false;
        std::string clock;
        SignalTrack signal;
        std::vector<Clip> clips;
        // Per slot, all the same length (fitSlots()).
        std::vector<SlotSpec> slots = std::vector<SlotSpec>(kNumSlots);
        std::vector<std::string> slotErrors = std::vector<std::string>(kNumSlots);
        std::vector<std::string> loadedNames = std::vector<std::string>(kNumSlots);
        std::vector<Processor*> processors = std::vector<Processor*>(kNumSlots, nullptr);
        std::vector<int> loading = std::vector<int>(kNumSlots, 0);
        std::vector<int64_t> fileTimes = std::vector<int64_t>(kNumSlots, 0);
        // Names each slot for background loads, so a load still finds its
        // slot after slots before it are removed. 0 until fitTrackSlots().
        std::vector<uint64_t> slotIds = std::vector<uint64_t>(kNumSlots, 0);
        int numSlots() const { return static_cast<int>(slots.size()); }
        void fitSlots(size_t n) {
            slots.resize(n);
            slotErrors.resize(n);
            loadedNames.resize(n);
            processors.resize(n, nullptr);
            loading.resize(n, 0);
            fileTimes.resize(n, 0);
            slotIds.resize(n, 0);
        }
        Pattern pattern;
        bool hasPattern = false;
        Groove groove;
        int mpeBendRange = 48;
        int colourIndex = -1;
        std::string midiOut;          // MIDI output device name, "" for none
        int midiOutChannel = 0;
        struct MidiFx {
            int uid = 0;  // finds it again when a background load finishes
            SlotSpec spec;
            bool bypass = false;
            std::map<std::string, float> params;  // values set, by parameter id
            std::vector<ParameterInfo> paramInfos;
            std::string error;
            std::string loadedName;
            int loading = 0;
            Processor* processor = nullptr;
            int64_t fileTime = 0;
        };
        std::vector<MidiFx> midiFx;
        std::optional<Clip> frozen;   // the render a frozen track plays
        std::string frozenSource;     // its clips and slots when frozen, to tell if it is stale
    };
    std::string freezeSource(const TrackModel& m) const;
    bool startTrackRender(const std::string& id, double tail, double seconds, bool bounce, std::string& error);
    void freezeIdle();
    void finishTrackRender(struct FreezeJob& job);
    void finishRangeBounce(struct FreezeJob& job, Clip render);
    nlohmann::json clipJson(const Clip& c) const;
    std::unique_ptr<struct SessionFreezer> freezer_;
    struct ClockModel {
        std::string id;
        double bpm = 120.0;  // base tempo
        Meter meter;         // base meter
        std::string linkedTo;
        double ratio = 1.0;
        bool baseRamp = false;
        std::vector<TempoPoint> tempoChanges;  // after the base, quarter > 0
        std::vector<MeterPoint> meterChanges;  // after the base, bar > 0
        std::shared_ptr<const TimeMap> map;
        int keyRoot = 0;
        std::string keyScale;  // a scale id; empty = no key
        std::vector<KeyChange> keyChanges;  // sorted, quarter > 0
        // Whether names at a quarter are written with flats (see keySpellsFlat).
        bool flatsAt(double q) const {
            int root = keyRoot;
            std::string_view scale = keyScale;
            for (const auto& k : keyChanges)
                if (k.quarter <= q + 1e-9) root = k.root, scale = k.scale;
            return keySpellsFlat(root, scale);
        }
        Tuning tuning;
        std::vector<ChordPoint> chords;  // sorted by quarter
        void rebuildMap();
    };
    void pushMap(ClockModel& c);
    void pushKey(const ClockModel& c);
    static void clockKeyFromJson(const nlohmann::json& c, ClockModel& cm);
    static void keyChangesFromJson(const nlohmann::json& c, ClockModel& cm);
    static void clockMapsFromJson(const nlohmann::json& c, ClockModel& cm);
    struct TrackSettings {
        float gain = 0.8f, pan = 0.0f;
        bool muted = false, solo = false, midi = false;
        int left = -1, right = -1;
        MonitorMode monitor = MonitorMode::Auto;
        ClipPlayer player = ClipPlayer::Stretch;
    };
    TrackModel parseTrackJson(const nlohmann::json& t, const std::vector<ClockModel>& clocks,
                              const std::string& baseDir, TrackSettings& settings);
    static void applySettings(Track& t, const TrackSettings& st);
    void followTempoIfVarispeed(const TrackModel& m, Clip& c);
    std::vector<Clip> clipsFromJson(const nlohmann::json& t, const std::string& trackName, const std::string& baseDir);
    // A missing file gives `missingFrames` of silence (a second when 0) instead of an error.
    std::shared_ptr<const AudioData> loadAudio(const std::string& file, int64_t missingFrames = 0);
    std::unique_ptr<Preview> preview_;
    struct Take {
        std::string trackId;
        int64_t startSample = 0;
        int latency = 0;
        int midiLatency = 0;
        bool audio = false;
        // The loop when recording started; with wraps > 0 each pass is a take.
        int64_t loopStart = 0, loopEnd = 0;
        std::vector<std::vector<float>> data;
        std::vector<RecordedMidi> midi;
        // Running peaks of `data` (kLivePeakFrames each), for liveTakes().
        std::vector<float> peaks;
        size_t peakedFrames = 0;
    };
    static constexpr size_t kLivePeakFrames = 256;
    std::map<std::string, std::deque<HeardMidi>> heard_;  // by track: MIDI heard while not recording
    void drainHeard();
    int clickOutput_ = 1;
    double clickLevelDb_ = 0.0;
    std::string clickClock_;
    void pushClick();
    void clickFromJson(const nlohmann::json& j);
    std::vector<HeardMidi> heardPhrase(const std::string& trackId) const;
    void notesFromPlayedMidi(const std::vector<RecordedMidi>& midi, int midiLatency, const std::string& clock, double qs, double qe,
                             bool looped, std::vector<ClipNote>& notes, std::vector<ClipControl>& controls, float bendRange = 48.0f) const;
    struct LoadJob {
        uint64_t generation = 0;
        bool preload = false;  // for preload_: kept, not installed
        std::string trackId;
        int slot = 0;
        int midiFx = -1;  // the MidiFx uid when loading a MIDI effect
        uint64_t slotId = 0;  // TrackModel::slotIds: finds the slot even if it moved
        SlotSpec spec;
        SlotLoader loader;
        double sampleRate = 48000.0;
        int maxBlock = 512;
        SlotLoadResult result;
    };
    struct LoaderEntry {
        SlotLoader loader;
        bool onMessageThread = false;
    };

    TrackModel* findModel(const std::string& id);
    const TrackModel* findModel(const std::string& id) const;
    int engineTrack(const std::string& id) const;
    int engineClock(const std::string& id) const;
    void midiEffectsMoved(const std::string& trackId, const std::function<int(int)>& newIndexOf);
    // A MIDI-effect parameter as an automation target ("midifx:INDEX:ID" on
    // a track): the effect's place in the chain and the parameter's in the
    // effect. False when there is no such effect or parameter (now).
    bool midiFxTarget(const std::string& trackId, const std::string& target, int& index, int& param) const;
    // The knob's own value for such a target (what plays when no lane does).
    float midiFxHand(const std::string& trackId, const std::string& target) const;
    // Sends the engine a lane's value for such a target, or with `lane` null
    // the knob's own value again.
    void playMidiFx(const std::string& trackId, const std::string& target, const float* lane);
    ClockModel* findClockModel(const std::string& id);
    const ClockModel* findClockModel(const std::string& id) const;
    std::string newId(const std::string& prefix, int& counter, const std::function<bool(const std::string&)>& taken);
    void notify(SessionEvent::Kind kind, const std::string& trackId = {}, int slot = -1, const std::string& message = {});
    void pushClips(TrackModel& m);
    struct LinkContent {
        std::vector<ClipNote> notes;
        std::vector<ClipControl> controls;
        double loopLength = 0.0;
        std::string pattern;
        double patternCycle = 0.0;
        // Audio clips share their gain and gain envelope instead.
        float gain = 1.0f;
        std::vector<GainPoint> envelope;
        bool holds(const Clip& c) const;
        void take(const Clip& c);
        void give(Clip& c) const;
    };
    std::map<std::string, LinkContent> links_;  // by link id: what its clips hold
    void rememberLinks();
    void syncLinks(TrackModel& m);
    // Drops the pattern text of clips whose notes no longer come from it (they were edited by hand).
    void checkPatterns(TrackModel& m);
    // The key a track's patterns read their scale steps in: its clock's, or C major.
    // The key a pattern clip's steps are read in: the clock's key where the clip starts.
    struct PatternKey patternKey(const std::string& clock, double quarter) const;
    std::vector<struct PatternKey> patternKeys(const std::string& clock) const;  // every key along the clock, and none
    // Pattern clips whose notes are still the ones their text makes; taken before a key edit, given to
    // renderPatterns after it.
    std::vector<std::string> intactPatterns(const TrackModel& m) const;
    void renderPatterns(TrackModel& m, const std::vector<std::string>& intact);
    std::string newClipId();
    void clipsChanged(TrackModel& m);
    double clipEndQuarter(const TrackModel& m, const Clip& c) const;
    // A new take: on a lane above every clip it overlaps; for audio, older
    // takes under it are muted where it plays.
    void placeTake(TrackModel& m, const std::string& clipId);
    // Keeps `clipId`'s lane free of overlaps (see kMaxLanes above).
    void keepLaneClear(TrackModel& m, const std::string& clipId);
    // The earliest start `c` may take on its lane without running into the
    // clips that end at or before `oldStart`.
    double laneFloor(const TrackModel& m, const Clip& c, double oldStart) const;
    struct LanePush {
        std::string track, anchor;
        double rest = 0.0;  // where the clip was before the anchor pushed it
    };
    std::map<std::string, LanePush> lanePushes_;  // by clip id, during one edit group
    int64_t audioFramesBetween(const TrackModel& m, const Clip& c, double from, double to) const;
    void installSlot(TrackModel& m, int slot, std::unique_ptr<Processor> p);
    // MIDI effects (SessionMidiFx.cpp).
    bool loadMidiFx(TrackModel& m, size_t index, std::string& error);
    void installMidiFx(TrackModel& m, int uid, std::unique_ptr<Processor> p, const std::string& error);
    void finishMidiFxJob(LoadJob& job);
    void watchMidiFxFiles();
    nlohmann::json midiFxToJson(const TrackModel& m) const;
    static std::vector<TrackModel::MidiFx> midiFxFromJson(const nlohmann::json& t);
    void applyMidiFx(TrackModel& m, const std::vector<TrackModel::MidiFx>& want);
    int midiFxCounter_ = 0;
    // Makes a track `n` slots long in the model, the engine and the mixer.
    void fitTrackSlots(TrackModel& m, int n);
    uint64_t slotIdCounter_ = 0;
    void applySync();
    // Asks every loaded processor for its state (Processor::saveState) and
    // keeps it in the slot specs, so the next toJson() carries it.
    void captureSlotStates();
    // Inputs, monitoring and gain a new track of this kind starts with.
    void applyTrackDefaults(Track& t, const TrackKindDef& kind);
    // Builds a new track of a kind (not yet added); "" name picks "<Name> N".
    std::string addKindTrack(const TrackKindDef& kind, const std::string& name, const std::string& clock,
                             const SignalTrack* signal);
    std::string uniqueTrackName(const std::string& base) const;
    void startTakes();
    void drainTakes();
    void finishTakes();
    void watchFiles();
    void worker();
    double samplesToSeconds(int64_t s) const { return static_cast<double>(s) / sampleRate_; }
    // Replace the running engine with one built from models (open / new).
    void adoptEngine(std::unique_ptr<Engine> next);
    void markDirty();
    // Every edit opens an EditScope before changing anything. The outermost
    // scope takes the undo snapshot; edits made inside it (a new MIDI track
    // getting its synth) belong to the same step.
    void recordEdit(const std::string& label);
    struct EditScope {
        Session& s;
        EditScope(Session& session, const char* label) : s(session) {
            s.recordEdit(label);
            ++s.editDepth_;
        }
        ~EditScope() { --s.editDepth_; }
        EditScope(const EditScope&) = delete;
        EditScope& operator=(const EditScope&) = delete;
    };
    int editDepth_ = 0;
    void applyProjectJson(const std::string& text);
    void editTime(int kind, double a, double b, const char* label);

    std::unique_ptr<struct SessionMixer> mixer_;
    std::unique_ptr<struct SessionExporter> exporter_;
    std::unique_ptr<Engine> engine_;
    std::atomic<Engine*> live_{nullptr};
    // Written by the audio thread in process(), read by performance().
    std::atomic<double> perfLoad_{0.0};
    std::atomic<double> perfPeak_{0.0};
    std::atomic<int64_t> perfBlocks_{0};
    std::atomic<int64_t> perfLate_{0};
    std::atomic<int> perfBlockSize_{0};
    std::atomic<int64_t> deviceDropouts_{-1};
    int64_t dropoutsAtReset_ = 0;
    AudioEpoch epoch_;
    RetireList retired_{epoch_};

    double sampleRate_ = 48000.0;
    int maxBlock_ = 512;
    int numInputs_ = 0;
    int numOutputs_ = 2;
    bool devicePrepared_ = false;

    std::vector<ClockModel> clocks_;
    std::vector<TrackModel> tracks_;
    int trackCounter_ = 0, clockCounter_ = 0, clipCounter_ = 0, takeCounter_ = 0;
    std::string projectPath_;
    std::string scratchDir_;
    std::string templateFolder_;
    std::vector<std::pair<TemplateInfo, std::string>> builtinTemplates_;
    std::vector<RackPreset> rackPresets_;
    bool dirty_ = false;
    uint64_t generation_ = 1;

    // Performance mode.
    struct Preloaded {
        std::string path;     // resolved project file
        std::string baseDir;  // for relative audio paths
        std::string projectDir;
        std::string text;
        int64_t fileTime = 0;
        uint64_t id = 0;      // jobs from an older preload are dropped
        int pending = 0;
        int slots = 0;
        int audioFiles = 0;
        std::vector<std::string> errors;
        std::map<std::string, std::pair<SlotSpec, std::unique_ptr<Processor>>> processors;  // "track#slot"
    };
    Preloaded preload_;
    uint64_t preloadIds_ = 0;
    bool adoptPreload_ = false;
    bool showSafe_ = false;
    static bool resolveProject(const std::string& path, std::string& file, std::string& projectDir);
    void pruneAudioCache();

    std::map<std::string, LoaderEntry> loaders_;
    // Loads an effect on a drum pad with the same loaders as slots.
    DrumRack::LoadEffect padEffectLoader(double sampleRate, int maxBlock);
    std::map<int, std::function<void(const SessionEvent&)>> listeners_;
    int nextListener_ = 1;

    // Undo.
    struct UndoStep {
        std::string label;
        std::string json;
    };
    std::vector<UndoStep> undo_, redo_;
    int groupDepth_ = 0;
    bool applying_ = false;
    std::string lastEditLabel_;
    int64_t lastEditMs_ = 0;
    std::function<void(const nlohmann::json&)> applyExtraJson_;
    std::map<std::string, std::shared_ptr<const AudioData>> audioCache_;

    // Recording.
    std::vector<Take> takes_;
    bool takesActive_ = false;
    int handledPasses_ = 0;

    // Background loading.
    std::thread worker_;
    std::mutex jobMutex_;
    std::condition_variable jobCv_;
    std::deque<std::unique_ptr<LoadJob>> jobs_;
    std::vector<std::unique_ptr<LoadJob>> done_;
    bool quit_ = false;
    int64_t lastWatch_ = 0;

    // Sync settings (by clock id) and the audio thread's copy of the last
    // block's MIDI clock messages.
    SyncInfo sync_;
    ExternalClock* externalSource_ = nullptr;
    std::vector<MidiEvent> syncOut_ = std::vector<MidiEvent>(1024);
    std::vector<OutgoingMidi> midiOut_ = std::vector<OutgoingMidi>(4096);
    size_t midiOutSize_ = 0;
    std::vector<std::string> midiPorts_;  // port index -> device name; only grows
    int midiPort(const std::string& device);
    void pushMidiOut(const TrackModel& m, Track& t);
    size_t syncOutSize_ = 0;

    // Signals (SessionSignals.cpp).
    struct PortRun {
        double nextAtMs = 0.0;
    };
    struct LaneRun {
        double lastQuarter = 0.0;
        bool valid = false;
    };
    TrackKinds kinds_;
    SlotSpec defaultInstrument_ = [] {
        SlotSpec s;
        s.kind = "builtin";
        s.name = "synth";
        return s;
    }();
    std::vector<PortInfo> ports_;
    std::vector<TrackTypeInfo> trackTypes_;
    std::map<std::string, PortRun> portRuns_;
    std::map<std::string, LaneRun> laneRuns_;  // "track/lane"
    std::function<void(const PortFrame&)> portSink_;
    double heardQuarter(const std::string& clock, double atMs, bool& playing) const;
};

}  // namespace signalbox
