// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Plain values the Session's mixer methods take and return.
#pragma once

#include <string>
#include <vector>

#include "mainspring/Mixer.h"
#include "mainspring/Processor.h"

namespace mainspring {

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

}  // namespace mainspring
