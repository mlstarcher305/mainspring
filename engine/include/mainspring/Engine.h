// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <memory>
#include <string>
#include <vector>

#include "mainspring/Clock.h"
#include "mainspring/Processor.h"
#include "mainspring/Slot.h"
#include "mainspring/SpscQueue.h"

namespace mainspring {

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

// One track: a clock to follow, a pattern, an instrument slot and insert
// slots for effects. Everything a track's processors are told about time
// comes from its own clock.
class Track {
public:
    static constexpr int kInsertSlots = 4;

    Track(std::string id, int clockIndex, Pattern pattern);

    const std::string& id() const { return id_; }
    int clockIndex() const { return clockIndex_; }
    const Pattern& pattern() const { return pattern_; }

    Slot& instrument() { return instrument_; }
    // Setup time only: the instrument to start with. It is prepared and put
    // in the instrument slot when the engine is prepared.
    void setInitialInstrument(std::unique_ptr<Processor> p) { initialInstrument_ = std::move(p); }
    Slot& insert(int i) { return *inserts_[static_cast<size_t>(i)]; }

    std::atomic<float> gain{0.8f};
    std::atomic<float> pan{0.0f};  // -1 left .. +1 right
    std::atomic<bool> muted{false};

    // Engine internals.
    void prepare(double sampleRate, int maxBlockSize, int numChannels);
    void resetPosition();
    void render(const Clock& clock, int64_t startSample, int numFrames, bool playing, bool stopNotes);
    float* const* buffer() { return bufferPtrs_.data(); }
    int collectGarbage();

    // Note-on sample positions fired since the last call (test and debug aid).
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
    void emit(int64_t sample, int64_t startSample, uint8_t status, uint8_t pitch, uint8_t velocity);

    std::string id_;
    int clockIndex_;
    Pattern pattern_;
    std::vector<FlatEvent> events_;

    Slot instrument_;
    std::unique_ptr<Processor> initialInstrument_;
    std::array<std::unique_ptr<Slot>, kInsertSlots> inserts_;

    std::vector<std::vector<float>> buffers_;
    std::vector<float*> bufferPtrs_;
    std::vector<MidiEvent> midi_;

    // Last fired event as (absolute quarter, index) so nothing fires twice
    // when a tempo change shifts the sample mapping.
    double lastQuarter_ = -1e300;
    int lastIndex_ = -1;
    std::atomic<int64_t> notesFired_{0};
};

// The engine: clocks, tracks, a transport and a command queue.
//
// Setup (addClock, addTrack, prepare) happens on the message thread before
// audio starts. While audio runs, the message thread talks to the engine only
// through the command methods, which go through a lock-free queue, and reads
// state through atomics.
class Engine {
public:
    Engine();
    ~Engine();

    // ---- setup (not while audio runs)
    int addClock(const std::string& id, Clock clock);
    int addTrack(std::unique_ptr<Track> track);
    void prepare(double sampleRate, int maxBlockSize, int numChannels = 2);

    int numClocks() const { return static_cast<int>(clocks_.size()); }
    int numTracks() const { return static_cast<int>(tracks_.size()); }
    Clock& clock(int i) { return clocks_[static_cast<size_t>(i)]; }
    const std::string& clockId(int i) const { return clockIds_[static_cast<size_t>(i)]; }
    int findClock(const std::string& id) const;
    int findTrack(const std::string& id) const;
    Track& track(int i) { return *tracks_[static_cast<size_t>(i)]; }
    double sampleRate() const { return sampleRate_; }

    // ---- commands (message thread, any time). `atSample` < 0 means "as soon
    // as possible"; otherwise the command applies on that exact sample.
    enum class CommandType { Play, Stop, SetTempo, Link, Unlink, SetMeter };
    struct Command {
        CommandType type = CommandType::Play;
        int clock = -1;
        int other = -1;
        double value = 0.0;
        int a = 0, b = 0;
        int64_t atSample = -1;
    };
    bool send(const Command& c) { return commands_.push(c); }
    void play() { send({CommandType::Play}); }
    void stop() { send({CommandType::Stop}); }
    void setTempo(int clock, double bpm, int64_t atSample = -1);
    // Link `child` to `parent` at tempo ratio `ratio`, starting at the
    // parent's next bar line (or at `atSample` if given).
    void link(int child, int parent, double ratio, int64_t atSample = -1);
    void unlink(int clock, int64_t atSample = -1);
    void setMeter(int clock, int numerator, int denominator);

    // ---- audio thread
    void process(float* const* out, int numChannels, int numFrames);

    // ---- state readable from any thread
    bool isPlaying() const { return playing_.load(); }
    int64_t position() const { return position_.load(); }
    double clockQuarter(int i) const { return clockQuarters_[static_cast<size_t>(i)].load(); }
    double clockBpm(int i) const { return clockBpms_[static_cast<size_t>(i)].load(); }

    // Master test tone, for checking the audio path (M0 demo).
    std::atomic<bool> testTone{false};

    // Message thread: free objects the audio thread is finished with.
    void collectGarbage();

private:
    void applyCommand(const Command& c, int64_t at);
    void renderSpan(float* const* out, int numChannels, int offset, int numFrames, int64_t start);

    std::vector<Clock> clocks_;
    std::vector<std::string> clockIds_;
    std::vector<std::unique_ptr<Track>> tracks_;
    std::unique_ptr<std::atomic<double>[]> clockQuarters_;
    std::unique_ptr<std::atomic<double>[]> clockBpms_;

    double sampleRate_ = 48000.0;
    int maxBlock_ = 512;
    int channels_ = 2;

    SpscQueue<Command> commands_{256};
    std::vector<Command> pending_;  // reserved, audio thread only

    std::atomic<bool> playing_{false};
    std::atomic<int64_t> position_{0};
    bool stopNotes_ = false;

    std::unique_ptr<Processor> tone_;
    std::vector<std::vector<float>> toneBuf_;
    std::vector<float*> tonePtrs_;
};

}  // namespace mainspring
