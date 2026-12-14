// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <array>
#include "signalbox/Tuning.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "signalbox/Wav.h"

namespace signalbox {

// A note inside a MIDI clip, in quarters from the clip start.
// A point of one note's own expression (MPE): how its pitch bends, how hard
// it is pressed or how its timbre moves while it sounds. `at` is in quarters
// from the note's start; values move in a straight line between points of
// the same kind and hold after the last.
struct NoteExpression {
    enum Kind { Bend = 0, Pressure = 1, Timbre = 2 };
    double at = 0.0;
    int kind = Bend;
    // Bend: semitones (-48..48). Pressure: 0..1. Timbre (MIDI CC 74): 0..1, 0.5 in the middle.
    float value = 0.0f;
    bool operator==(const NoteExpression&) const = default;
    static constexpr float kBendRange = 48.0f;
};

struct ClipNote {
    double start = 0.0;
    double length = 0.5;
    int pitch = 60;
    float velocity = 0.8f;
    // How likely it is to play each time it comes round, 0..1 (drum machine
    // probability). 1 always plays.
    float chance = 1.0f;
    // The note's own expression, sorted by time. A clip with any plays every
    // note on a MIDI channel of its own (MPE), so each can bend by itself.
    std::vector<NoteExpression> expression;
};

// Puts a note's expression in order (by time; at one time bend, pressure,
// timbre) and its values in range. Points before the note starts move to its start.
void tidyExpression(std::vector<NoteExpression>& points);

// The value of one kind of expression at `at` quarters into a note; `rest` when it has no points of that kind.
inline float expressionAt(const std::vector<NoteExpression>& points, int kind, double at, float rest) {
    const NoteExpression* before = nullptr;
    for (const auto& p : points) {
        if (p.kind != kind) continue;
        if (p.at <= at) {
            before = &p;
            continue;
        }
        if (!before) return p.value;
        const double span = p.at - before->at;
        return span > 0.0 ? before->value + (p.value - before->value) * static_cast<float>((at - before->at) / span) : p.value;
    }
    return before ? before->value : rest;
}

// A controller value inside a MIDI clip, in quarters from the clip start:
// a MIDI control change (cc 0..127, value 0..1 of 0..127), pitch bend
// (cc = kPitchBend, value 0..1 with 0.5 in the middle) or channel pressure
// (cc = kPressure). Each point sends one message; the value holds until the
// next point.
struct ClipControl {
    static constexpr int kPitchBend = 128;
    static constexpr int kPressure = 129;
    double quarter = 0.0;
    int cc = 1;
    float value = 0.0f;
};

// A point of an audio clip's gain envelope. `time` is in seconds of the
// source audio (source frame / sample rate), so the envelope stays with the
// sound when the clip is trimmed, split, moved or stretched. Gain is linear
// (1 = unchanged) and moves in a straight line between points; before the
// first point and after the last, the nearest point's gain holds.
struct GainPoint {
    double time = 0.0;
    float gain = 1.0f;
};

// The envelope's gain at `time` seconds of source. `cursor` remembers where
// the last lookup ended, so a run of rising times costs O(1) each.
inline float envelopeGain(const std::vector<GainPoint>& e, double time, size_t& cursor) {
    if (e.empty()) return 1.0f;
    if (time <= e.front().time) return e.front().gain;
    if (time >= e.back().time) return e.back().gain;
    if (cursor >= e.size() - 1 || e[cursor].time > time) cursor = 0;
    while (cursor + 1 < e.size() - 1 && e[cursor + 1].time <= time) ++cursor;
    const GainPoint& a = e[cursor];
    const GainPoint& b = e[cursor + 1];
    const double span = b.time - a.time;
    if (span <= 0.0) return b.gain;
    return a.gain + static_cast<float>((time - a.time) / span) * (b.gain - a.gain);
}

// A warp marker of a tempo-following audio clip: the moment `time` (seconds
// into the source file) plays at content quarter `quarter`. Between two
// markers the audio is stretched evenly; before the first and after the last
// it runs at the clip's source tempo. With no markers the whole clip does.
struct WarpPoint {
    double quarter = 0.0;
    double time = 0.0;
};

// Where content quarter `cq` is in the source (frames, may be fractional),
// and back. `frame0` is the source frame at content quarter 0 when there are
// no markers; `framesPerQuarter` is the source tempo. Both are straight
// lines between markers, so they are exact inverses.
double warpFrameAt(const std::vector<WarpPoint>& warp, double sampleRate, double frame0, double framesPerQuarter, double cq);
double warpQuarterAt(const std::vector<WarpPoint>& warp, double sampleRate, double frame0, double framesPerQuarter,
                     double frame);

// A clip on a track. Clip positions are in quarters of the track's own clock,
// so a clip stays on its bar when that clock's tempo changes.
//
// MIDI clips hold notes. Audio clips either play their source at its own
// speed (only the start moves with tempo; length comes from sourceFrames),
// or, with `stretch` on, follow the track's tempo: the source was played at
// `sourceBpm`, and the clip then has a length, offset and loop in quarters
// exactly like a MIDI clip, with content quarter 0 at source frame
// `sourceOffset`.
//
// A MIDI clip shows a window of its content: content quarter `offset` plays
// at the clip start. With `loopLength` > 0 the content [0, loopLength)
// repeats for as long as the clip lasts. Notes are cut at the clip end and at
// each loop end.
struct Clip {
    enum class Type { Midi, Audio };
    Type type = Type::Midi;
    std::string id;
    std::string name;
    // Takes: a muted clip stays on its track but isn't heard. `lane` is the
    // row front ends draw it in (0 the first); clips on different lanes may
    // overlap, and recording over a clip puts the new take on a lane of its own.
    bool muted = false;
    int lane = 0;
    // The clip's own colour: one of the theme's six (0..5), or -1 for its track's.
    int colour = -1;
    double start = 0.0;   // quarters on the track's clock
    double length = 4.0;  // quarters (MIDI clips); audio clips derive it from frames
    std::vector<ClipNote> notes;
    std::vector<ClipControl> controls;  // MIDI clips: CC, pitch bend and pressure, by time
    double offset = 0.0;      // MIDI and stretched audio: content quarter heard at the clip start
    double loopLength = 0.0;  // MIDI and stretched audio: > 0 repeats content [0, loopLength)
    // MIDI clips with the same link share their notes, controller points and
    // loop length: editing one edits them all. Empty = on its own.
    std::string link;
    // A MIDI clip written as a text pattern (see PatternText.h): its notes
    // were made from this text, one cycle lasting `patternCycle` quarters.
    // Empty once the notes are edited any other way.
    std::string pattern;
    double patternCycle = 0.0;

    // Audio clips.
    std::shared_ptr<const AudioData> audio;
    std::string file;          // path, relative to the project folder when saved
    int64_t sourceOffset = 0;  // first source frame played
    int64_t sourceFrames = 0;  // frames played
    float gain = 1.0f;
    double fadeIn = 0.0;   // seconds
    double fadeOut = 0.0;  // seconds
    // Crossfade into the next clip on the lane, in seconds: the clip keeps
    // playing its source this long past its end while it fades out, under
    // the next clip's fade-in. Only own-speed clips (not `stretch`), and only
    // while the next clip starts where this one ends.
    double crossfade = 0.0;
    std::vector<GainPoint> envelope;  // by source time; empty = flat
    bool stretch = false;  // follow the track's tempo
    std::vector<WarpPoint> warp;  // tempo-following clips: warp markers, sorted, both fields rising
    double sourceBpm = 120.0;
    bool missing = false;  // the file was not found when the project opened: silence

    // Clips measured in quarters: MIDI, and audio that follows the tempo.
    bool inQuarters() const { return type == Type::Midi || stretch; }
    // Tempo-following audio clips: content quarter <-> source frame, through the warp markers.
    double framesPerQuarter() const { return audio ? 60.0 / sourceBpm * audio->sampleRate : 0.0; }
    double sourceFrameAt(double contentQuarter) const {
        return warpFrameAt(warp, audio ? audio->sampleRate : 48000.0, static_cast<double>(sourceOffset), framesPerQuarter(),
                           contentQuarter);
    }
    double contentQuarterAt(double sourceFrame) const {
        return warpQuarterAt(warp, audio ? audio->sampleRate : 48000.0, static_cast<double>(sourceOffset), framesPerQuarter(),
                             sourceFrame);
    }
};

// Swing for a track's MIDI: every second step of `grid` quarters (0.5 =
// eighths, 0.25 = sixteenths) is played late. `swing` 0 is straight; at
// 1/3 the late step lands on the triplet; the most is 0.75. Steps count from
// quarter 0 of the track's clock.
struct Groove {
    double swing = 0.0;
    double grid = 0.5;
    static constexpr double kMaxSwing = 0.75;
    bool active() const { return swing > 0.0 && grid > 0.0; }
    // Where a straight position plays (a piecewise-linear, monotonic warp).
    double warp(double q) const;
};

// Everything the audio thread needs to play a track's clips, built on the
// message thread and published as one immutable object.
struct ClipSet {
    struct Event {
        double quarter;  // absolute, on the track's clock
        uint8_t status;
        uint8_t pitch;
        uint8_t velocity;
        uint8_t chance = 255;  // note-ons: out of 255 how often it plays
    };
    struct AudioRegion {
        double startQuarter;
        const AudioData* audio;  // kept alive by `sources`
        int64_t sourceOffset;
        int64_t frames;
        float gain;
        double fadeIn = 0.0;  // seconds
        double fadeOut = 0.0;
        // Stretched regions follow the clock instead of `frames`.
        bool stretch = false;
        double lengthQuarters = 0.0;
        double offsetQuarters = 0.0;
        double loopQuarters = 0.0;
        double framesPerQuarter = 0.0;  // source frames per content quarter
        std::vector<WarpPoint> warp;    // see Clip::warp
        uint64_t key = 0;               // the same while the clip isn't moved
        std::vector<GainPoint> envelope;
    };

    std::vector<Event> events;  // sorted by quarter, note-offs first at a tie
    std::vector<AudioRegion> regions;
    std::vector<std::shared_ptr<const AudioData>> sources;

    // `bendRange`: how many semitones a full bend is on the channels of notes
    // with their own expression (see Track::mpeBendRange).
    // `tuning`: when it is active, the set carries where each key sounds, and the track retunes
    // everything it plays from that (see Retuner in Tuning.h).
    static std::unique_ptr<ClipSet> build(const std::vector<Clip>& clips, const Groove& groove = {},
                                          float bendRange = NoteExpression::kBendRange, const Tuning* tuning = nullptr);

    // At most this many MIDI events on one track; past it, later notes are
    // dropped rather than let a tiny loop on a long clip eat all memory.
    static constexpr size_t kMaxEvents = size_t{1} << 21;
    // True when a clip plays notes on channels of their own (note expression), or the track is in a tuning.
    bool mpe = false;
    // The track's clock has a tuning: where each key sounds, as a MIDI pitch with a fraction.
    bool tuned = false;
    std::array<float, 128> tunedPitch{};

    // The note events one MIDI clip produces, in quarters from the clip start,
    // up to `maxEvents` of them.
    static void midiEvents(const Clip& clip, std::vector<Event>& out, size_t maxEvents = kMaxEvents,
                           float bendRange = NoteExpression::kBendRange);
};

}  // namespace signalbox
