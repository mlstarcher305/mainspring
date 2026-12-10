// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cstdint>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace signalbox {

// Signals that are not audio or MIDI: values that change over time (curves)
// and things that happen at a moment (cues). A signal track holds lanes of
// them on its own clock; an output port (usually an extension's driver, such
// as DMX lighting) receives what the lanes say, scheduled ahead of time.
//
// The core knows nothing about what a lane drives. A lane's `address` is
// opaque text for the port ("1/12" might be DMX universe 1, channel 12).

struct SignalPoint {
    double quarter = 0.0;  // on the track's clock, within the lane's loop if it has one
    double value = 0.0;
    bool step = false;  // hold this value until the next point instead of ramping to it
    bool operator==(const SignalPoint&) const = default;
};

struct SignalCue {
    double quarter = 0.0;
    std::string name;
    std::string data;  // JSON text, passed through
    bool operator==(const SignalCue&) const = default;
};

enum class SignalLaneKind { Curve, Cues };

struct SignalLane {
    std::string id;
    std::string name;
    SignalLaneKind kind = SignalLaneKind::Curve;
    double min = 0.0, max = 1.0, defaultValue = 0.0;
    std::string address;
    // A level (a dimmer, a volume): the intensity of the groups the track
    // sits in scales it toward min. Other lanes (pan, colour) are left alone.
    bool level = false;
    std::vector<SignalPoint> points;  // sorted by quarter
    std::vector<SignalCue> cues;      // sorted by quarter

    // A curve's value at a position (already folded into the loop). Before
    // the first point it holds the first value; with no points, the default.
    double valueAt(double quarter) const;
    bool operator==(const SignalLane&) const = default;
};

struct SignalTrack {
    std::string type;  // the track type it was made from, e.g. "org.signalbox.dmx/light"
    std::string port;  // output port id; "" for the port of the group it sits in, if any
    double loop = 0.0;  // repeat every this many quarters; 0 plays once
    std::vector<SignalLane> lanes;
    std::string controls;  // the track type's control declarations, JSON text, kept for the mixer
    bool operator==(const SignalTrack&) const = default;

    // Fold a track position into the loop.
    double fold(double quarter) const;
};

// Sorts points and cues and clamps values into the lane's range.
void normalise(SignalLane& lane);

// What an extension's driver registers to receive signals.
struct PortInfo {
    std::string id;
    std::string name;
    std::string owner;       // the extension or client that registered it
    double rateHz = 40.0;    // frames per second
    double latencyMs = 0.0;  // how long the device takes to show a frame; frames are sent this much earlier
    double leadMs = 120.0;   // how far ahead frames are computed and handed over
    std::string mirror;      // if set, receive the frames of the tracks routed to this other port (a preview, a logger)
};

// A track type an extension offers, so "Add track" can list it.
struct TrackTypeInfo {
    std::string id;
    std::string name;
    std::string owner;
    std::string port;  // default port for new tracks
    std::vector<SignalLane> lanes;  // template lanes for a new track
    double loop = 0.0;
    std::string controls;  // JSON text, for the mixer strip
};

// One frame for a port: the value of every lane routed to it, as heard at
// `atMs` (Unix time in milliseconds), and the cues that fall since the
// previous frame.
struct PortFrame {
    struct Value {
        std::string track, lane, address;
        double value = 0.0;
    };
    struct Cue {
        std::string track, lane, address, name, data;
        double quarter = 0.0;
    };
    std::string port;
    double atMs = 0.0;      // when the frame should be visible
    double sendAtMs = 0.0;  // atMs minus the port's latency
    bool playing = false;
    std::vector<Value> values;
    std::vector<Cue> cues;
};

// JSON forms, as in project files and the API (SessionSignals.cpp). The
// FromJson functions throw on missing ids and normalise lanes.
nlohmann::json signalLaneToJson(const SignalLane& lane);
SignalLane signalLaneFromJson(const nlohmann::json& j);
nlohmann::json signalTrackToJson(const SignalTrack& t);
SignalTrack signalTrackFromJson(const nlohmann::json& j);

}  // namespace signalbox
