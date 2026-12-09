// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Plain values the Session's mixer methods take and return.
#pragma once

#include <string>
#include <vector>

#include "signalbox/Mixer.h"
#include "signalbox/Processor.h"

namespace signalbox {

struct SendInfo {
    std::string bus;  // empty: unused
    float level = 0.0f;
    bool preFader = false;
};

// An automation lane. `target` is "gain", "pan", "mute", "send:N" (N 0..3)
// or "param:SLOT:ID" (a parameter of a slot, by its id).
struct AutomationLaneInfo {
    std::string target;
    std::vector<AutomationPoint> points;
};

struct ParameterValueInfo {
    int slot = 0;
    ParameterInfo info;
    float value = 0.0f;
};

// Routing and automation of a track, a bus or the master bus.
struct StripInfo {
    std::string id;
    std::string output;  // "master" for tracks and buses that feed it; empty for the master bus
    std::vector<SendInfo> sends;  // tracks only, kMaxSends entries
    bool automationOn = true;
    std::vector<AutomationLaneInfo> automation;
    int latency = 0;      // samples its own slots add
    float gainNow = 0.0f; // after automation
    float panNow = 0.0f;
    std::vector<bool> slotBypass;  // per slot (tracks: 0 is the instrument)
    std::vector<float> slotMix;    // per slot, 0 dry .. 1 wet
};

struct BusSlotInfo {
    int index = 0;
    std::string kind, name, path, code, pluginId;
    std::string loadedName;
    std::string error;
};

struct BusInfo {
    std::string id;  // "master" for the master bus
    std::string name;
    float gain = 1.0f;
    float pan = 0.0f;
    bool muted = false;
    std::string clock;
    float peak = 0.0f;
    std::vector<BusSlotInfo> slots;  // 4 insert slots
};

// ---- controls: what a mixer strip shows and what MIDI/OSC can move.
//
// Every strip (track, bus, master, VCA) has a list of controls. Audio and
// MIDI tracks start with a gain fader in dB, a pan knob, mute, solo and a
// knob per send in use; buses and master the same without solo and sends;
// a VCA its fader and mute. Anyone can pin more (any parameter of a slot),
// and an extension's own track kind declares its own list, with its own
// units: intensity in %, speed in rpm.

struct ControlSpec {
    std::string id;     // unique on the strip; default: the target
    std::string label;  // default: from the target
    std::string kind = "knob";  // "fader", "knob" or "toggle"
    std::string unit;   // "dB" (value is a linear gain shown in dB), "%", "Hz", "rpm", ... or ""
    float min = 0.0f, max = 1.0f, defaultValue = 0.0f;
    float mid = -1.0f;  // value at the middle of the travel (for skewed ranges); < min: linear
    std::string target;  // gain, pan, mute, solo, send:N, param:SLOT:ID, port:PORT:NAME, value:NAME
    bool main = false;   // the strip's main fader
};

struct ControlInfo {
    ControlSpec spec;
    float value = 0.0f;      // now (after automation, while it plays)
    bool automated = false;  // automation is moving it
    std::string source;      // "built-in", "pinned" or "declared"
    std::string learned;     // the MIDI control that moves it, e.g. "ch1 cc7", or ""
};

// A group of strips. A "vca" group has its own fader and mute that scale
// and mute every member (members keep their own faders). A "link" group
// moves its members together: moving one member's fader moves the others by
// the same number of dB, and mute and solo follow too.
struct GroupInfo {
    std::string id;
    std::string name;
    std::string kind = "vca";  // "vca" or "link"
    std::vector<std::string> members;  // track and bus ids
    float gain = 1.0f;  // vca only, linear
    bool muted = false;  // vca only
    int colour = 0;      // index into the theme's clock colours
};

struct StripMeter {
    std::string id;
    float peak[2] = {0.0f, 0.0f};  // linear, held and falling
    float rms[2] = {0.0f, 0.0f};   // linear, about 300 ms
    bool clipped = false;          // went over 0 dBFS since resetMeters()
};

struct LoudnessInfo {  // the master output, LUFS (-144 = nothing measured yet)
    float momentary = -144.0f, shortTerm = -144.0f, integrated = -144.0f, maxMomentary = -144.0f;
    float maxPeak = -144.0f;  // dBFS
};

struct ExportOptions {
    std::string folder;              // where the files go (created if needed)
    std::string name = "mix";        // file name stem
    std::string format = "wav24";    // wav16, wav24, wav32f, flac16, flac24
    bool mix = true;                 // the master output
    bool stems = false;              // one file per track and bus, lined up with the mix
    double startSeconds = 0.0;
    double endSeconds = -1.0;        // < 0: the end of the last clip, plus the tail
    double tailSeconds = 2.0;
};

struct ExportStatus {
    bool running = false;
    bool finished = false;  // the last export finished (successfully or not)
    double progress = 0.0;  // 0..1
    std::string error;
    std::vector<std::string> files;
    double seconds = 0.0;   // length rendered
};

}  // namespace signalbox
