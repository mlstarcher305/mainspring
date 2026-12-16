// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Plain values the Session's mixer methods take and return.
#pragma once

#include <cstdint>
#include <map>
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
// or "param:SLOT:ID" (a parameter of a slot, by its id), played with the
// audio; or "intensity", "mix:SLOT", "bypass:SLOT", "port:PORT:NAME" or
// "value:NAME" (any control a strip shows), set from the message thread as
// the transport moves.
struct AutomationLaneInfo {
    std::string target;
    std::vector<AutomationPoint> points;
};

// One thing a modulator moves: "gain", "pan", "send:N" or "param:SLOT:ID",
// and how far (-1..1; see ModulationSet in Mixer.h for what that means).
struct ModRouteInfo {
    std::string target;
    float amount = 0.5f;
};

// A modulator on a track or a group (types and settings: Modulator.h).
struct ModulatorInfo {
    std::string id;    // "m1", "m2", ...; never reused on the strip
    std::string type;  // "lfo", "random", "steps", "envelope", "follower", "signal"
    std::string name;  // "" shows the type and number
    int steps = 8;     // steps: how many (1 .. 32)
    // Settings that differ from their defaults, by id ("rate", "depth", "s3", ...).
    std::map<std::string, float> settings;
    // follower: the track or group it listens to ("" for its own strip).
    // signal: a curve lane of a signal track to follow, as "TRACK:LANE" ("" for
    // the "value" setting).
    std::string source;
    std::vector<ModRouteInfo> routes;
    float now = 0.0f;  // its output now (read back, not saved)
};

struct ParameterValueInfo {
    int slot = 0;
    ParameterInfo info;
    float value = 0.0f;
};

// New values for a device's knobs, each moved a random way by at most
// `amount` (0..1) of its travel (along the knob's curve when it has one), and
// kept in range. Left alone, and not in the answer: parameters that pick one
// of a few things (a switch or a list), and the ones that set how loud the
// device is or how much of it is heard (volume, level, gain, output, mix), so
// a roll of the dice never jumps in level.
std::map<std::string, float> variedParameters(const std::vector<ParameterValueInfo>& now, float amount, std::uint32_t seed);

// Values part of the way from where a device's knobs are to a preset:
// `amount` 0 is where they are, 1 the preset, 0.5 halfway along each knob's
// travel (along its curve when it has one). `preset` holds the values the
// preset names; a parameter it does not name heads for its default. A
// parameter that picks one of a few things changes over at a half.
std::map<std::string, float> blendedParameters(const std::vector<ParameterValueInfo>& now, const std::map<std::string, float>& preset, float amount);

// A readout of the device in a slot and what it reads now.
struct ReadoutValueInfo {
    int slot = 0;
    ReadoutInfo info;
    float value = 0.0f;
};

// Routing and automation of a track or a group.
struct StripInfo {
    std::string id;
    // Where it goes: a group id, a pair of hardware outputs ("out:1-2",
    // "out:3-4", ...) or "none".
    std::string output;
    std::vector<SendInfo> sends;  // tracks only, kMaxSends entries
    bool automationOn = true;  // mode is not off
    AutomationMode automationMode = AutomationMode::Read;
    std::vector<AutomationLaneInfo> automation;
    // Targets whose lane was overridden by hand (holding the hand-set value
    // until re-enabled), and those recording now.
    std::vector<std::string> overridden;
    std::vector<std::string> recording;
    int latency = 0;      // samples its own slots add
    float gainNow = 0.0f; // after automation
    float panNow = 0.0f;
    std::vector<bool> slotBypass;  // per slot (tracks: 0 is the instrument)
    std::vector<float> slotMix;    // per slot, 0 dry .. 1 wet
    // Sidechain, per slot: the track whose signal the device listens to ("" for
    // none), and whether what is loaded there listens to one at all.
    std::vector<std::string> slotSidechain;
    std::vector<bool> slotTakesSidechain;
    std::vector<ModulatorInfo> modulators;
};

struct BusSlotInfo {
    int index = 0;
    std::string kind, name, path, code, pluginId;
    std::string loadedName;
    std::string error;
};

// The audio side of a group that sums its children (mode "sum"). Kept for
// the mixer.get answer; GroupInfo describes every group.
struct BusInfo {
    std::string id;
    std::string name;
    std::string output;  // a group id, "out:N-M" or "none"
    float gain = 1.0f;
    float pan = 0.0f;
    bool muted = false;
    std::string clock;
    float peak = 0.0f;
    std::vector<BusSlotInfo> slots;  // 4 insert slots
};

// ---- controls: what a mixer strip shows and what MIDI/OSC can move.
//
// Every strip (track or group) has a list of controls. Audio and
// MIDI tracks start with a gain fader in dB, a pan knob, mute, solo and a
// knob per send in use; sum groups the same without solo and sends; vca
// groups their fader and mute; groups holding signal tracks an intensity
// (a group of lights only: intensity and mute). Anyone can pin more (any parameter of a slot),
// and an extension's own track kind declares its own list, with its own
// units: intensity in %, speed in rpm.

struct ControlSpec {
    std::string id;     // unique on the strip; default: the target
    std::string label;  // default: from the target
    std::string kind = "knob";  // "fader", "knob" or "toggle"
    std::string unit;   // "dB" (value is a linear gain shown in dB, unless `plain`), "%", "Hz", "rpm", ... or ""
    bool plain = false; // with unit "dB": the value already is the number of dB (a threshold), not a gain
    bool gainInDb() const { return unit == "dB" && !plain && kind != "meter"; }
    float min = 0.0f, max = 1.0f, defaultValue = 0.0f;
    float mid = kNoMid;  // value at the middle of the travel (for skewed ranges); kNoMid or outside the range: linear
    bool skewed() const { return mid > min && mid < max; }
    // Takes range, default, middle and unit from a parameter. A parameter in
    // dB already holds the number of dB, so the control is marked `plain`.
    void rangeFrom(const ParameterInfo& p) {
        min = p.min;
        max = p.max > p.min ? p.max : p.min + 1.0f;
        defaultValue = p.defaultValue;
        mid = p.mid;
        if (unit.empty()) {
            unit = p.unit;
            plain = unit == "dB";
        }
    }
    std::string target;  // gain, pan, mute, solo, intensity, send:N, param:SLOT:ID, port:PORT:NAME, value:NAME
    bool main = false;   // the strip's main fader
};

struct ControlInfo {
    ControlSpec spec;
    float value = 0.0f;      // now (after automation, while it plays)
    bool automated = false;  // automation is moving it
    std::string source;      // "built-in", "pinned" or "declared"
    std::string learned;     // the MIDI control that moves it, e.g. "ch1 cc7", or ""
};

// A group: a strip that holds tracks and other groups. Groups nest, and the
// tree is the routing: a track or group sits in the group its output goes to.
// Mode "sum" (the default) runs the children's audio through the group's own
// effects and fader. Mode "vca" has no audio of its own: its fader scales the
// children, whose audio passes on to wherever the group goes. With `link`,
// moving one child's fader moves the others by the same number of dB, and
// mute and solo follow too. A group holding signal tracks (lights, motors)
// has an intensity that scales their level lanes, and mute sends their
// defaults. There is no built-in master: new projects start with one group,
// "Main", going to outputs 1-2.
struct GroupInfo {
    std::string id;
    std::string name;
    std::string kind = "sum";  // "sum" or "vca" ("link" when adding: a vca group with link on)
    bool link = false;
    std::vector<std::string> members;  // its children, tracks and groups, in order
    std::string output = "out:1-2";    // a group id, "out:N-M" or "none"
    std::string port;                  // signal port for children that have none of their own
    float gain = 1.0f;  // linear
    float pan = 0.0f;   // sum groups
    bool muted = false;
    float intensity = 1.0f;  // 0..1, scales the level lanes of signal tracks inside
    int colour = 0;          // index into the theme's clock colours
    bool holdsAudio = false;   // something inside makes sound
    bool holdsSignal = false;  // something inside is a signal track
    std::string clock;         // the clock its automation and effects follow
};

struct StripMeter {
    std::string id;
    float peak[2] = {0.0f, 0.0f};  // linear, held and falling
    float rms[2] = {0.0f, 0.0f};   // linear, about 300 ms
    bool clipped = false;          // went over 0 dBFS since resetMeters()
};

// Loudness, true peak and stereo image of the mix (the project's mix
// outputs) or of a sum group's post-fader signal. LUFS and dB values are
// -144 until something has been measured.
struct LoudnessInfo {
    float momentary = -144.0f, shortTerm = -144.0f, integrated = -144.0f;  // LUFS
    float maxMomentary = -144.0f, maxShortTerm = -144.0f;                    // LUFS, since the reset
    float range = 0.0f;           // loudness range (LRA), LU
    float maxPeak = -144.0f;      // highest sample peak since the reset, dBFS
    float truePeak = -144.0f;     // true peak now (held, falling), dBTP
    float maxTruePeak = -144.0f;  // highest true peak since the reset, dBTP
    float correlation = 0.0f;     // -1..1 over 400 ms (0 when silent)
    float width = 0.0f;           // 0 mono, 0.5 unrelated sides, 1 opposite phase
    float balance = 0.0f;         // left minus right, dB
};

struct ExportOptions {
    std::string folder;              // where the files go (created if needed)
    std::string name = "mix";        // file name stem
    std::string format = "wav24";    // wav16, wav24, wav32f, flac16, flac24
    bool mix = true;                 // the mix outputs (the project's mix target)
    bool stems = false;              // one file per track and group, lined up with the mix
    std::vector<std::string> groups; // groups to bounce, one file each (with or without stems)
    double startSeconds = 0.0;
    double endSeconds = -1.0;        // < 0: the end of the last clip, plus the tail
    double tailSeconds = 2.0;
    bool normalize = false;          // turn every file up or down by one gain so the mix peaks at normalizeDb
    double normalizeDb = -1.0;       // dBFS, 0 or lower
    // One gain for every file so the mix's integrated loudness (BS.1770) comes
    // to loudnessLufs, held back where that would lift the mix's highest
    // sample over normalizeDb (-1 dBFS unless normalize says otherwise).
    bool loudness = false;
    double loudnessLufs = -14.0;     // -40 to -5
    // Render and measure the mix, write nothing: the status then has the
    // loudness and the peak and no files. `folder` and `format` are not used.
    bool measureOnly = false;
};

struct ExportStatus {
    bool running = false;
    bool finished = false;  // the last export finished (successfully or not)
    double progress = 0.0;  // 0..1
    std::string error;
    std::vector<std::string> files;
    double seconds = 0.0;   // length rendered
    double gainDb = 0.0;    // what normalize or loudness turned the files up (or down) by; 0 without them
    bool measured = false;  // the mix was measured (it is on every export that sounds)
    double lufs = 0.0;      // the written mix's integrated loudness (BS.1770), when measured
    double peakDb = 0.0;    // and its highest sample in dBFS
};

}  // namespace signalbox
