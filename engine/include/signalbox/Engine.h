// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <array>
#include <algorithm>
#include <atomic>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <vector>

#include "signalbox/Spectrum.h"
#include "signalbox/AudioRing.h"
#include "signalbox/Clip.h"
#include "signalbox/Clock.h"
#include "signalbox/MidiEffects.h"
#include "signalbox/Mixer.h"
#include "signalbox/Processor.h"
#include "signalbox/Retire.h"
#include "signalbox/Ltc.h"
#include "signalbox/Sync.h"
#include "signalbox/Slot.h"
#include "signalbox/SpscQueue.h"

namespace signalbox {

class StretchPool;

// A note in a pattern, positioned in quarters from the pattern start.
struct Note {
    double start = 0.0;
    int pitch = 60;
    double length = 0.5;
    float velocity = 0.8f;
};

// A looping run of notes. Spike-level stand-in for clips.
struct Pattern {
    double lengthQuarters = 4.0;
    std::vector<Note> notes;
    // A metronome pattern follows its clock's current meter: one click per
    // meter beat, the bar line accented. Its notes list stays empty.
    bool followsMeter = false;

    static Pattern metronome(const Meter& meter);
};

// When a track hears its input: never, only while armed, or always.
enum class MonitorMode { Off = 0, Auto = 1, On = 2 };

// How a track turns its audio clips into sound when they follow the tempo
// (clips at their own speed play the same in every player):
//  - Stretch: the time stretcher keeps the pitch while the tempo moves.
//  - Varispeed: the clip is played faster or slower, like tape or a record,
//    so its pitch follows the tempo. Track kinds choose one; tracks can swap.
enum class ClipPlayer { Stretch = 0, Varispeed = 1 };

// A MIDI message a track sends out of the engine, to the output `port`
// (an index the Session gives each named destination).
struct OutgoingMidi {
    int port = 0;
    MidiEvent event;
};

// A MIDI message seen by a recording track, stamped with its timeline sample.
struct RecordedMidi {
    int64_t sample = 0;
    uint8_t status = 0;
    uint8_t data1 = 0;
    uint8_t data2 = 0;
};

// A MIDI message a track heard while it was not recording, kept so that what
// was just played can still be captured as a clip. `wall` counts the samples
// the track has rendered; `timeline` is the timeline sample, or -1 when the
// transport stood still.
struct HeardMidi {
    int64_t wall = 0;
    int64_t timeline = -1;
    uint8_t status = 0;
    uint8_t data1 = 0;
    uint8_t data2 = 0;
};

// Audio and MIDI arriving from the outside world for one span of frames.
struct EngineInput {
    const float* const* audio = nullptr;  // `numChannels` pointers, already offset to the span
    int numChannels = 0;
    std::span<const MidiEvent> midi;      // offsets relative to the span start
};

// One track: a clock to follow, clips and a pattern to play, an input,
// an instrument slot and insert slots for effects. Everything a track's
// processors are told about time comes from its own clock.
//
// Fields marked atomic may be changed from the message thread at any time.
class Track {
public:
    // Insert slots a new track starts with; any number can be added.
    static constexpr int kInsertSlots = 4;

    explicit Track(std::string id, int clockIndex = 0, Pattern pattern = {});
    ~Track();

    const std::string& id() const { return id_; }
    int clockIndex() const { return clockIndex_.load(std::memory_order_relaxed); }
    const Pattern& pattern() const { return pattern_; }

    Slot& instrument() { return instrument_; }
    // Setup time only: the instrument to start with. It is prepared and put
    // in the instrument slot when the track is prepared.
    void setInitialInstrument(std::unique_ptr<Processor> p) { initialInstrument_ = std::move(p); }
    Slot& insert(int i) { return inserts_.at(i); }
    SlotChain& inserts() { return inserts_; }
    // MIDI effects in front of the instrument (see MidiEffects.h).
    MidiChain& midiEffects() { return midiFx_; }

    std::atomic<float> gain{0.8f};
    std::atomic<float> pan{0.0f};  // -1 left .. +1 right
    std::atomic<bool> muted{false};
    std::atomic<bool> solo{false};
    std::atomic<bool> armed{false};
    std::atomic<int> monitor{static_cast<int>(MonitorMode::Auto)};
    std::atomic<int> inputLeft{-1};   // device input channel, -1 for none
    std::atomic<int> inputRight{-1};  // second channel for stereo input, -1 for mono
    std::atomic<bool> midiInput{false};
    // Frozen: the track plays its clip set (the frozen render) and skips its
    // instrument, inserts and inputs, which stay loaded for unfreezing.
    std::atomic<bool> frozen{false};
    // MIDI output: the track's notes and controllers (clips, live input it
    // monitors) also go to this output port, -1 for none. A channel of 1-16
    // puts every message on that channel; 0 keeps each message's own.
    std::atomic<int> midiOut{-1};
    std::atomic<int> midiOutChannel{0};
    std::atomic<int> player{static_cast<int>(ClipPlayer::Stretch)};
    // MPE: how many semitones a full pitch bend is on the channels notes with
    // their own expression play on (2 to 16). 48 is the MPE default.
    std::atomic<int> mpeBendRange{48};
    // Sidechain: tracks render in passes, lowest first, so a track whose
    // effects listen to another track's signal (its key) renders after it
    // and hears the same block. 0 for a track that listens to nobody.
    std::atomic<int> renderPass{0};
    // This track's signal after its inserts, before the fader: what it
    // offers as a key. Good from prepare() for as long as the track lives.
    const KeyTap* keyTap() const { return &keyTap_; }

    // The newest stretch of the same signal (after the inserts, before the
    // fader), for a spectrum analyzer.
    Spectrum spectrum;

    // Peak level of the last block after inserts and gain (for meters).
    std::atomic<float> peak{0.0f};
    // Peak of the live audio input over the last block, before anything else
    // (for input meters on armed tracks). 0 when the track has no input.
    std::atomic<float> inputPeak{0.0f};
    // How much of the audio callback's time this track's own work takes
    // (clips, instrument and inserts): 1 is the whole budget. `load` is
    // smoothed over about a tenth of a second; `peakLoad` is the highest
    // single block since it was last set to 0.
    std::atomic<float> load{0.0f};
    std::atomic<float> peakLoad{0.0f};
    // Input frames that did not fit in the record buffer (should stay 0).
    std::atomic<int64_t> recordOverflows{0};

    // Output routing, sends and automation (see Mixer.h).
    StripMix mix;

    // Engine internals.
    void prepare(double sampleRate, int maxBlockSize, int numChannels);
    void resetPosition();
    void render(const Clock& clock, int64_t startSample, int numFrames, bool playing, bool stopNotes,
                const EngineInput& input, bool recording);
    float* const* buffer() { return bufferPtrs_.data(); }
    // The MIDI the track's instrument got in the last render (span-relative).
    std::span<const MidiEvent> midiEvents() const { return midi_; }
    // Adds what this track sends to its MIDI output in the last render to
    // `out`. A note-off goes out only for a note it sent, so the stop-all
    // burst on stop becomes note-offs for the notes still sounding.
    void collectOutgoing(int offset, std::vector<OutgoingMidi>& out);
    int collectGarbage();
    // Audio thread: time spent rendering this track in the current block.
    void addRenderSeconds(double s) { renderSeconds_ += s; }
    void finishLoad(double budgetSeconds, float smoothing);
    void setClockIndex(int i) { clockIndex_.store(i, std::memory_order_relaxed); }
    std::atomic<ClipSet*>& clipsPointer() { return clips_; }
    // Message thread: makes this track's time stretchers if it has none yet.
    StretchPool* ensureStretch();
    std::atomic<AudioRing*>& audioRecordRing() { return audioRing_; }
    SpscQueue<RecordedMidi>& midiRecordQueue() { return midiRecord_; }
    SpscQueue<HeardMidi>& midiHeardQueue() { return midiHeard_; }
    int64_t heardSamples() const { return heardSamples_.load(std::memory_order_relaxed); }
    // Notes played into the track from the message thread (a screen keyboard,
    // the API): heard, recorded and captured like a keyboard's. One producer at a time.
    SpscQueue<MidiEvent>& midiPlayedQueue() { return midiPlayed_; }
    bool monitoring() const {
        const auto m = static_cast<MonitorMode>(monitor.load(std::memory_order_relaxed));
        return m == MonitorMode::On || (m == MonitorMode::Auto && armed.load(std::memory_order_relaxed));
    }

    int64_t notesFired() const { return notesFired_.load(); }

private:
    struct FlatEvent {
        double quarter;  // within [0, lengthQuarters)
        uint8_t status;
        uint8_t pitch;
        uint8_t velocity;
    };

    void gatherEvents(const Clock& clock, int64_t startSample, int numFrames);
    void gatherMetronome(const Clock& clock, int64_t startSample, int numFrames);
    void gatherClips(const ClipSet& clips, const Clock& clock, int64_t startSample, int numFrames);
    void renderAudioClips(const ClipSet& clips, const Clock& clock, int64_t startSample, int numFrames);
    void renderVarispeed(const ClipSet::AudioRegion& r, double s0, double s1, int64_t t, int64_t pieceEnd,
                         int64_t clipStart, int64_t clipEnd, int64_t startSample);
    void emit(int64_t sample, int64_t startSample, uint8_t status, uint8_t pitch, uint8_t velocity);

    std::string id_;
    std::atomic<int> clockIndex_;
    int lastClock_ = -1;
    bool wasFrozen_ = false;
    int bendRangeSent_ = 48;  // the bend range the instrument was last told
    bool mpeAnnounced_ = false;  // the MPE layout was told for the clips now on the track
    bool wasPlaying_ = false;
    std::array<uint16_t, 128> outHeld_{};  // per pitch, a bit per channel sent a note-on
    int outPort_ = -1;                     // the port those notes went to
    Pattern pattern_;
    std::vector<FlatEvent> events_;

    MidiChain midiFx_;
    Slot instrument_;
    std::unique_ptr<Processor> initialInstrument_;
    SlotChain inserts_{kInsertSlots};

    std::vector<std::vector<float>> buffers_;
    std::vector<float*> bufferPtrs_;
    KeyTap keyTap_;
    std::vector<MidiEvent> midi_;
    // The clock's tuning, applied to everything the track plays (see Retuner).
    Retuner retuner_;
    std::vector<MidiEvent> retuned_;
    bool tuned_ = false;
    std::array<float, 128> tunedPitch_{};
    bool mpeUsed_ = false;  // a clip set with note expression has played since the last stop

    // Last fired pattern event as (absolute quarter, index) so nothing fires
    // twice when a tempo change shifts the sample mapping.
    double lastQuarter_ = -1e300;
    int lastIndex_ = -1;

    std::atomic<ClipSet*> clips_{nullptr};
    const ClipSet* lastClips_ = nullptr;
    size_t clipCursor_ = 0;
    uint32_t rng_ = 0x2545F491u;          // for notes with a chance
    std::array<bool, 128> skipped_{};  // note-ons a chance skipped
    bool clipCursorValid_ = false;
    double sampleRate_ = 48000.0;
    int maxBlock_ = 512;
    // Time stretchers, made the first time this track gets a clip that
    // follows the tempo (message thread), then used by the audio thread.
    std::unique_ptr<StretchPool> stretchOwned_;
    std::atomic<StretchPool*> stretch_{nullptr};

    std::atomic<AudioRing*> audioRing_{nullptr};
    SpscQueue<RecordedMidi> midiRecord_{4096};
    SpscQueue<HeardMidi> midiHeard_{2048};
    SpscQueue<MidiEvent> midiPlayed_{256};
    std::atomic<int64_t> heardSamples_{0};

    std::atomic<int64_t> notesFired_{0};
    double renderSeconds_ = 0.0;
};

// The engine: clocks, tracks, a transport and a command queue.
//
// Setup calls (addClock, addTrack, prepare) may be made before or while audio
// runs, from one non-audio thread at a time (normally the message thread).
// While audio runs, the transport and clocks change only through the command
// methods, which go through a lock-free queue, and state is read back through
// atomics. Tracks and clip sets are swapped in as whole objects; the old ones
// are freed later by collectGarbage(), never on the audio thread.
class Engine {
public:
    static constexpr int kMaxClocks = 64;
    // How deep a chain of sidechains can go (A keys B, B keys C, ...).
    static constexpr int kMaxRenderPasses = 16;
    // Hardware inputs that can be a sidechain key (inputs 1 to this many).
    static constexpr int kMaxKeyInputs = 32;

    // A hardware input as a sidechain key: what comes in on audio input
    // `input` (1 is the first) during the block being rendered, on both
    // channels of the key, and silence when the device has no such input.
    // Good for as long as the engine lives. Null outside 1..kMaxKeyInputs.
    const KeyTap* inputKeyTap(int input) const {
        return input >= 1 && input <= kMaxKeyInputs ? &inKeyTaps_[static_cast<size_t>(input - 1)] : nullptr;
    }

    Engine();
    ~Engine();

    // ---- setup (message thread)
    int addClock(const std::string& id, Clock clock);
    int addTrack(std::unique_ptr<Track> track);
    // Removes a track; it is freed once the audio thread lets go of it.
    void removeTrack(int index);
    // Moves a track to a new position in the track list.
    void moveTrack(int from, int to);
    void setTrackClips(int index, const std::vector<Clip>& clips, const Groove& groove = {}, const Tuning* tuning = nullptr);
    // Arming allocates the track's record buffer the first time.
    void setTrackArmed(int index, bool armed);
    void prepare(double sampleRate, int maxBlockSize, int numChannels = 2);
    bool isPrepared() const { return prepared_; }

    int numClocks() const { return static_cast<int>(clockIds_.size()); }
    int numTracks() const { return static_cast<int>(owned_.size()); }
    // Setup time only (before audio runs); while running use the commands.
    Clock& clock(int i) { return clocks_[static_cast<size_t>(i)]; }
    const std::string& clockId(int i) const { return clockIds_[static_cast<size_t>(i)]; }
    int findClock(const std::string& id) const;
    int findTrack(const std::string& id) const;
    Track& track(int i) { return *owned_[static_cast<size_t>(i)]; }
    double sampleRate() const { return sampleRate_; }
    int maxBlockSize() const { return maxBlock_; }
    int numChannels() const { return channels_; }

    // ---- commands (message thread, any time). `atSample` < 0 means "as soon
    // as possible"; otherwise the command applies on that exact sample.
    enum class CommandType { Play, Stop, SetTempo, Link, Unlink, SetMeter, Locate, SetLoop, Record, ActivateClock, SetMap,
                             CueJump, CueCancel, SetKey, SetConcertPitch };
    struct Command {
        CommandType type = CommandType::Play;
        int clock = -1;
        int other = -1;
        double value = 0.0;
        int a = 0, b = 0;
        int64_t atSample = -1;
        int64_t s0 = 0, s1 = 0;
        const TimeMap* map = nullptr;
    };
    bool send(const Command& c) { return commands_.push(c); }
    void play() { send({CommandType::Play}); }
    // Stops and returns to where play started; stopping while stopped goes to 0.
    void stop() { send({CommandType::Stop}); }
    void setTempo(int clock, double bpm, int64_t atSample = -1);
    // Message thread: from now on the clock follows this map (tempo and
    // meter changes), keeping its current position. The engine keeps the map
    // alive while the audio thread can see it.
    void setClockMap(int clock, std::unique_ptr<TimeMap> map);
    // Link `child` to `parent` at tempo ratio `ratio`, starting at the
    // parent's next bar line (or at `atSample` if given).
    void link(int child, int parent, double ratio, int64_t atSample = -1);
    void unlink(int clock, int64_t atSample = -1);
    void setMeter(int clock, int numerator, int denominator);
    // The clock's key (see Clock::setKey); a mask of 0 clears it.
    void setKey(int clock, int root, int mask);
    // The clock's concert pitch in Hz, for processors that measure pitch (the tuner).
    void setConcertPitch(int clock, double hz);
    // Move the playhead to a timeline sample.
    void locate(int64_t sample);
    void setLoop(bool enabled, int64_t startSample, int64_t endSample);
    // Start recording armed tracks (starting playback if needed), or stop
    // recording while playback continues.
    void record(bool on);

    // ---- punch, count-in and metronome (message thread, any time)
    // Punch: with it on, Record only records between `in` and `out` on the
    // timeline. Pressing Record before `in` plays up to it and drops into
    // record there, on the exact sample; at `out` recording ends and playback
    // carries on. Pressing Record past `out` records as if punch were off.
    void setPunch(bool on, int64_t inSample, int64_t outSample) {
        punchIn_.store(inSample);
        punchOut_.store(outSample);
        punchOn_.store(on && outSample > inSample);
    }
    bool punchEnabled() const { return punchOn_.load(); }
    int64_t punchIn() const { return punchIn_.load(); }
    int64_t punchOut() const { return punchOut_.load(); }
    // Count-in: pressing Record while stopped first clicks this many bars of
    // the first clock (at the playhead's tempo and meter) with the playhead
    // standing still, then starts on the sample the last bar ends. 0 is off.
    void setCountInBars(int bars) { countInBars_.store(std::clamp(bars, 0, 8)); }
    int countInBars() const { return countInBars_.load(); }
    // Metronome: a click on every beat of the first clock while playing,
    // the bar line higher. It goes to outputs 1-2 (see setClick) and is never part of an
    // export or a freeze. The count-in clicks whether or not it is on.
    void setMetronome(bool on) { metronome_.store(on); }
    bool metronome() const { return metronome_.load(); }
    // Where the metronome and the count-in click, how loud, and which clock
    // the metronome follows: `firstChannel` is the left of an output pair
    // (0 = outputs 1-2). A pair the device does not have stays silent.
    void setClick(int firstChannel, float level, int clockIndex) {
        clickChannel_.store(std::max(0, firstChannel));
        clickLevel_.store(std::clamp(level, 0.0f, 4.0f));
        clickClock_.store(std::max(0, clockIndex));
    }
    int clickChannel() const { return clickChannel_.load(); }
    float clickLevel() const { return clickLevel_.load(); }
    int clickClock() const { return clickClock_.load(); }
    // Record was pressed and has not started yet: counting in, or playing up
    // to the punch-in point.
    bool recordWaiting() const { return recordWaiting_.load(); }
    // Samples of count-in left (0 when not counting in), and its length.
    int64_t countInLeft() const { return countInLeftOut_.load(); }
    int64_t countInLength() const { return countInTotalOut_.load(); }

    // ---- launch quantize. While playing, a locate (a click in the ruler),
    // Stop and a cue jump "now" wait for the next boundary of the first
    // clock: 1 = a quarter note, 2 = a half note, 3..6 = 1, 2, 4, 8 bars,
    // 0 = off. A locate's target is pulled back to the start of its own
    // grid step (bar, or note) so playback lands in time. A second Stop while
    // one is waiting stops at once. Starting from stopped is never delayed.
    void setLaunchQuantize(int mode) { quantize_.store(std::clamp(mode, 0, 6)); }
    int launchQuantize() const { return quantize_.load(); }
    struct PendingView {
        int kind = 0;           // 0 nothing, 1 locate, 2 stop
        int64_t at = -1;        // the sample it happens on
        int64_t target = -1;    // where a locate goes
    };
    PendingView pending() const;

    // ---- cue list (live playback)
    // A cue is a stretch of the timeline and what happens when the playhead
    // reaches its end. The message thread publishes the cues in play order as
    // a CuePlan; the audio thread follows it, so every jump, stop and loop
    // lands on the exact sample, whatever the tracks play (audio, MIDI,
    // signals for lights).
    enum class CueFollow : uint8_t {
        Next = 0,  // play the next cue in the list (no jump when it starts here)
        Stop = 1,  // stop, parked at the next cue's start
        Wait = 2,  // stop like Stop, then play the next cue after `wait` samples
        Loop = 3,  // play this cue again until a jump is queued (a vamp)
    };
    struct CueStep {
        int64_t start = -1;  // -1: the cue can't play (its marker is missing)
        int64_t end = -1;    // -1: no end, it plays on
        CueFollow follow = CueFollow::Next;
        int next = -1;       // the step after it, -1 at the end of the list
        int64_t wait = 0;    // samples, for Wait
        int64_t loopStart = -1;  // for Loop: where each pass starts again (-1: start)
    };
    struct CuePlan {
        std::vector<CueStep> steps;
    };
    // Message thread: from now on the audio thread follows `plan` (nullptr
    // turns cue following off). The old plan is freed in collectGarbage().
    void setCuePlan(std::unique_ptr<CuePlan> plan);
    enum class CueWhen { Now = 0, Bar = 1, End = 2 };
    // Goes to a step: now, at the next bar of the first clock, or at the end
    // of the cue playing now (which also releases a loop). When stopped it
    // goes now, and plays if `play` is true (otherwise it parks there).
    void cueJump(int step, CueWhen when, bool play);
    // Forgets a queued jump and a running wait.
    void cueCancel() { send({CommandType::CueCancel}); }
    struct CueView {
        int current = -1;    // the step the playhead is in (or parked at)
        int queued = -1;     // a jump waiting for its moment
        int64_t queuedAt = -1;   // its sample, -1 for "at the end of the cue"
        int64_t waitLeft = -1;   // samples until a Wait plays, -1 when not waiting
    };
    CueView cueView() const;

    // ---- sync (message thread, any time; -1 turns it off)
    // Send MIDI clock for this clock; the messages for each block are in
    // syncOutput() after process().
    void setMidiClockOut(int clock) { midiClockOut_.store(clock); }
    int midiClockOut() const { return midiClockOut_.load(); }
    // MIDI timecode for the timeline, in the same output: fps 24, 25 or 30
    // (0: off), and the time of day at the timeline's start, in seconds.
    void setTimecodeOut(int fps, double offsetSeconds) {
        timecodeOffset_.store(offsetSeconds);
        timecodeFps_.store(fps);
    }
    int timecodeFps() const { return timecodeFps_.load(); }
    double timecodeOffset() const { return timecodeOffset_.load(); }
    // Follow incoming MIDI clock (in process()'s MIDI input) on this clock.
    // Follow incoming MIDI timecode with the transport (see
    // MidiTimecodeFollower); the timeline's start is timecodeOffset().
    void setTimecodeIn(bool on) { timecodeIn_.store(on); }
    bool timecodeIn() const { return timecodeIn_.load(); }
    // The timecode last heard, packed as rate code << 24 | hours << 18 |
    // minutes << 12 | seconds << 6 | frames; -1 when none arrives.
    int timecodeInHeard() const { return timecodeHeard_.load(); }
    // Follow timecode that arrives as audio (LTC) on a hardware input:
    // 1 is the first input, 0 turns it off. Same rules as MIDI timecode in.
    void setLtcIn(int input) { ltcIn_.store(std::max(0, input)); }
    int ltcIn() const { return ltcIn_.load(); }
    // Timecode (MIDI or LTC) runs the transport; MIDI clock in then only sets the tempo.
    bool followsTimecode() const { return timecodeIn_.load(std::memory_order_relaxed) || ltcIn_.load(std::memory_order_relaxed) > 0; }
    void setMidiClockIn(int clock) { midiClockIn_.store(clock); }
    int midiClockIn() const { return midiClockIn_.load(); }
    // Follow an external tempo and phase source (Ableton Link) on this
    // clock. The source must outlive the engine or be cleared while no audio
    // runs.
    void setExternalClock(ExternalClock* source, int clock) {
        externalClockIndex_.store(clock);
        external_.store(source);
    }
    int externalClock() const { return external_.load() ? externalClockIndex_.load() : -1; }
    // Tempo heard on the MIDI clock input (0 when none is arriving).
    double midiClockInBpm() const { return midiInBpm_.load(); }

    // ---- audio thread
    void process(float* const* out, int numChannels, int numFrames);
    void process(const float* const* in, int numInputs, float* const* out, int numOutputs, int numFrames,
                 std::span<const MidiEvent> midiIn = {});

    // ---- state readable from any thread
    // Audio thread, after process(): MIDI clock messages for that block,
    // with their sample offsets in it.
    std::span<const MidiEvent> syncOutput() const { return clockOut_.messages(); }
    // MIDI that tracks send out (see Track::midiOut) during the last
    // process(), offsets within that block. Read after process().
    std::span<const OutgoingMidi> midiOutput() const { return midiOut_; }

    // When the last block was processed (Unix ms) and the playhead at its
    // end, for scheduling things outside the audio stream. wallMs is 0 until
    // audio runs.
    struct Timing {
        int64_t sample = 0;
        double wallMs = 0.0;
        bool playing = false;
    };
    Timing timing() const;

    bool isPlaying() const { return playing_.load(); }
    bool isRecording() const { return recording_.load(); }
    int64_t position() const { return position_.load(); }
    int64_t recordStartSample() const { return recordStart_.load(); }
    int64_t recordEndSample() const { return recordEnd_.load(); }
    // How many times the loop jumped back while recording (loop recording:
    // each pass becomes a take). Starts again at 0 with each recording.
    int recordWraps() const { return recordWraps_.load(); }
    // Increments each time a recording pass ends.
    int recordPasses() const { return recordPasses_.load(); }
    bool loopEnabled() const { return loopOn_.load(); }
    int64_t loopStart() const { return loopStart_.load(); }
    int64_t loopEnd() const { return loopEnd_.load(); }

    struct ClockView {
        double quarter = 0.0;
        double bpm = 120.0;
        int numerator = 4;
        int denominator = 4;
        int parent = -1;
        double ratio = 1.0;
    };
    // Last published state of a clock (updated after every audio block).
    ClockView clockView(int i) const;
    double clockQuarter(int i) const { return clockView(i).quarter; }
    double clockBpm(int i) const { return clockView(i).bpm; }

    // Master test tone, for checking the audio path (M0 demo).
    std::atomic<bool> testTone{false};
    // Round-trip latency in samples (input + output) to take off recordings.
    std::atomic<int> recordLatency{0};
    // Output latency in samples, taken off recorded MIDI.
    std::atomic<int> midiRecordLatency{0};

    // Message thread: free objects the audio thread is finished with.
    void collectGarbage();

    // Buses, sends, automation and delay compensation.
    Mixer& mixer() { return mixer_; }

private:
    struct TrackList {
        std::vector<Track*> tracks;
    };

    void applyCommand(const Command& c, int64_t at);
    void relocate(int64_t sample);
    void renderSpan(const TrackList& list, float* const* out, int numChannels, int offset, int numFrames,
                    int64_t start, const float* const* in, int numInputs, std::span<const MidiEvent> midiIn,
                    int midiOffset);
    void publishTracks();
    void publishClockViews();
    void followMidiClock(std::span<const MidiEvent> midiIn);
    void followMidiTimecode(std::span<const MidiEvent> midiIn, int numFrames);
    void followLtc(const float* const* in, int numInputs, int numFrames);
    // `at`: the sample in the block the action belongs to.
    void applyTimecodeAction(const MidiTimecodeFollower::Action& a, int at);
    void followExternalClock(int numFrames);
    void pauseInPlace();
    // Cues (audio thread).
    int cueFind(int64_t sample) const;
    void cueArrive(int64_t at, int frameOffset);
    void cueGoNow(int step, bool play);
    void publishCues();
    // Launch quantize (audio thread).
    int64_t nextQuantum(int64_t sample) const;
    int64_t gridQuantum(int64_t sample) const;
    int64_t snapToQuantum(int64_t sample) const;
    void doStop();
    void requantize();
    // Record, punch and count-in (audio thread).
    void beginRecording(int64_t at);
    void endRecording(int64_t at);
    void cancelRecordWait();
    void renderClicks(float* const* out, int numChannels, int numFrames, int64_t start, bool playing);

    std::array<Clock, kMaxClocks> clocks_;
    std::vector<std::string> clockIds_;
    std::atomic<int> activeClocks_{0};

    std::vector<std::unique_ptr<Track>> owned_;
    std::vector<std::unique_ptr<TimeMap>> maps_;  // message thread
    SpscQueue<const TimeMap*> retiredMaps_{256};    // audio -> message thread
    std::atomic<TrackList*> live_{nullptr};

    struct ClockAtomics {
        std::atomic<double> quarter{0.0};
        std::atomic<double> bpm{120.0};
        std::atomic<int> numerator{4};
        std::atomic<int> denominator{4};
        std::atomic<int> parent{-1};
        std::atomic<double> ratio{1.0};
    };
    std::array<ClockAtomics, kMaxClocks> views_;

    std::array<std::array<const float*, 2>, kMaxKeyInputs> inKeyPtrs_{};
    std::array<KeyTap, kMaxKeyInputs> inKeyTaps_{};
    std::vector<float> silence_;  // a block of zeros, for inputs that are not there

    std::mutex setupMutex_;
    bool prepared_ = false;
    double sampleRate_ = 48000.0;
    int maxBlock_ = 512;
    int channels_ = 2;

    SpscQueue<Command> commands_{1024};
    std::vector<Command> pending_;  // reserved, audio thread only
    std::vector<MidiEvent> spanMidi_;  // reserved, audio thread only

    std::atomic<bool> playing_{false};
    std::atomic<bool> recording_{false};
    std::atomic<int64_t> position_{0};
    int64_t playStart_ = 0;
    std::atomic<int64_t> recordStart_{0};
    std::atomic<int64_t> recordEnd_{0};
    std::atomic<int> recordWraps_{0};
    std::atomic<int> recordPasses_{0};
    std::atomic<bool> loopOn_{false};
    std::atomic<int64_t> loopStart_{0};
    std::atomic<int64_t> loopEnd_{0};
    bool stopNotes_ = false;

    // Punch, count-in and metronome.
    std::atomic<bool> punchOn_{false};
    std::atomic<int64_t> punchIn_{0};
    std::atomic<int64_t> punchOut_{0};
    std::atomic<int> countInBars_{0};
    std::atomic<bool> metronome_{false};
    std::atomic<int> clickChannel_{0};
    std::atomic<float> clickLevel_{1.0f};
    std::atomic<int> clickClock_{0};
    std::atomic<bool> recordWaiting_{false};
    std::atomic<int64_t> countInLeftOut_{0}, countInTotalOut_{0};
    // Audio thread only.
    bool punchActive_ = false;      // the recording running now ends at punch-out
    int64_t countInLeft_ = 0;       // device samples of count-in still to click
    int64_t countInTotal_ = 0;
    double countInBeat_ = 0.0;      // samples per count-in beat
    int countInBeatsPerBar_ = 4;
    double clickPhase_ = 0.0, clickStep_ = 0.0;
    float clickEnv_ = 0.0f, clickGain_ = 0.0f;

    std::unique_ptr<Processor> tone_;
    std::vector<std::vector<float>> toneBuf_;
    std::vector<float*> tonePtrs_;

    // Sync (audio thread state, apart from the atomics).
    std::atomic<int> midiClockOut_{-1};
    std::atomic<int> midiClockIn_{-1};
    std::atomic<int> externalClockIndex_{-1};
    std::atomic<ExternalClock*> external_{nullptr};
    std::atomic<double> midiInBpm_{0.0};
    MidiClockOut clockOut_;
    MidiTimecodeOut timecodeOut_;
    std::atomic<int> timecodeFps_{0};
    std::atomic<double> timecodeOffset_{0.0};
    int timecodeFor_ = 0;
    std::vector<OutgoingMidi> midiOut_;
    int clockOutFor_ = -1;
    MidiClockFollower clockIn_;
    MidiTimecodeFollower timecodeFollower_;
    std::atomic<bool> timecodeIn_{false};
    std::atomic<int> timecodeHeard_{-1};
    bool timecodeInWas_ = false;
    LtcReader ltcReader_;
    LtcFollower ltcFollower_;
    std::atomic<int> ltcIn_{0};
    int ltcInWas_ = 0;
    int clockInFor_ = -1;
    bool externalPlaying_ = false;
    int64_t deviceSamples_ = 0;  // samples processed since prepare, playing or not
    // Cue list: the plan (published by the message thread) and the audio
    // thread's own view of where it is in it.
    std::atomic<const CuePlan*> cuePlan_{nullptr};
    const CuePlan* cueSeen_ = nullptr;  // compared only, never read through
    int cueCur_ = -1;
    int cueQueued_ = -1;
    int64_t cueQueuedAt_ = -1;
    bool cueQueuedBar_ = false;  // a timed jump at the next bar (not a launch-quantize step)
    int64_t cueWaitUntil_ = -1;  // in deviceSamples_
    std::atomic<int> cueCurOut_{-1};
    std::atomic<int> quantize_{0};
    int64_t pendLocate_ = -1, pendLocateAt_ = -1, pendStopAt_ = -1;
    std::atomic<int> pendKindOut_{0};
    std::atomic<int64_t> pendAtOut_{-1}, pendTargetOut_{-1};
    std::atomic<int> cueQueuedOut_{-1};
    std::atomic<int64_t> cueQueuedAtOut_{-1};
    std::atomic<int64_t> cueWaitLeftOut_{-1};
    // Timing() as a seqlock: odd while being written.
    std::atomic<uint32_t> timingSeq_{0};
    std::atomic<int64_t> timingSample_{0};
    std::atomic<double> timingWall_{0.0};
    std::atomic<bool> timingPlaying_{false};

    AudioEpoch epoch_;
    RetireList retired_{epoch_};
    Mixer mixer_{epoch_};
};

}  // namespace signalbox
