// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "mainspring/Wav.h"

namespace mainspring {

// A note inside a MIDI clip, in quarters from the clip start.
struct ClipNote {
    double start = 0.0;
    double length = 0.5;
    int pitch = 60;
    float velocity = 0.8f;
};

// A clip on a track. Clip positions are in quarters of the track's own clock,
// so a clip stays on its bar when that clock's tempo changes.
//
// MIDI clips hold notes. Audio clips play a stretch of an audio source at
// its own speed (no time stretching yet): only the start moves with tempo.
struct Clip {
    enum class Type { Midi, Audio };
    Type type = Type::Midi;
    std::string id;
    std::string name;
    double start = 0.0;   // quarters on the track's clock
    double length = 4.0;  // quarters (MIDI clips); audio clips derive it from frames
    std::vector<ClipNote> notes;

    // Audio clips.
    std::shared_ptr<const AudioData> audio;
    std::string file;          // path, relative to the project folder when saved
    int64_t sourceOffset = 0;  // first source frame played
    int64_t sourceFrames = 0;  // frames played
    float gain = 1.0f;
};

// Everything the audio thread needs to play a track's clips, built on the
// message thread and published as one immutable object.
struct ClipSet {
    struct Event {
        double quarter;  // absolute, on the track's clock
        uint8_t status;
        uint8_t pitch;
        uint8_t velocity;
    };
    struct AudioRegion {
        double startQuarter;
        const AudioData* audio;  // kept alive by `sources`
        int64_t sourceOffset;
        int64_t frames;
        float gain;
    };

    std::vector<Event> events;  // sorted by quarter, note-offs first at a tie
    std::vector<AudioRegion> regions;
    std::vector<std::shared_ptr<const AudioData>> sources;

    static std::unique_ptr<ClipSet> build(const std::vector<Clip>& clips);
};

}  // namespace mainspring
