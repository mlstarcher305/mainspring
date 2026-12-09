// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Session's mixer and export state, shared by Session.cpp,
// SessionMixing.cpp and SessionExport.cpp. Not a public header.
#pragma once

#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "mainspring/Session.h"
#include "mainspring/Wav.h"

namespace mainspring {

// Routing, automation and parameter values of one strip, by name: what is
// saved in the project and pushed into the engine.
struct StripModel {
    std::string output = "master";
    std::array<SendInfo, kMaxSends> sends{};
    bool automationOn = true;
    std::vector<AutomationLaneInfo> lanes;
    std::map<std::string, float> params;  // "slot:id" -> value
    std::array<std::vector<ParameterInfo>, 5> paramInfos;  // what each slot's processor offers
};

struct BusModel {
    std::string id;
    std::string name;
    int key = -1;  // in the engine's mixer; -1 until created there
    float gain = 1.0f;
    float pan = 0.0f;
    bool muted = false;
    std::string clock;  // empty: the first clock
    std::array<SlotSpec, Bus::kInsertSlots> slots{};
    std::array<std::string, Bus::kInsertSlots> errors{};
    std::array<std::string, Bus::kInsertSlots> loadedNames{};
    StripModel strip;
};

struct SessionMixer {
    SessionMixer() {
        master.id = "master";
        master.name = "Master";
        master.key = kMasterBus;
        master.strip.output.clear();
    }
    std::map<std::string, StripModel> tracks;
    BusModel master;
    std::vector<BusModel> buses;
    int busCounter = 0;
    const Engine* appliedTo = nullptr;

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
    static void push(Session& s, const std::string& id);
    static void pushAll(Session& s);
    static bool loadBusSlot(Session& s, BusModel& b, int slot, const SlotSpec& spec, std::string& error);
};

struct SessionExporter {
    // Collects every strip's signal while rendering.
    struct Tap : MixTap {
        struct Stream {
            std::vector<float> l, r;
            int latency = -1;
        };
        std::map<std::string, Stream> streams;  // "master", "track:<id>", "bus:<id>"
        std::vector<std::string> trackIds;
        std::map<int, std::string> busIds;
        bool stems = false;
        void strip(int kind, int index, const float* const* audio, int, int n, int latency) override {
            std::string key;
            if (kind == 2) key = "master";
            else if (!stems) return;
            else if (kind == 0 && index >= 0 && index < static_cast<int>(trackIds.size()))
                key = "track:" + trackIds[static_cast<size_t>(index)];
            else if (kind == 1 && busIds.count(index)) key = "bus:" + busIds[index];
            else return;
            Stream& s = streams[key];
            if (s.latency < 0) s.latency = latency;
            s.l.insert(s.l.end(), audio[0], audio[0] + n);
            s.r.insert(s.r.end(), audio[1], audio[1] + n);
        }
    };

    ExportOptions options;
    ExportStatus status;
    std::unique_ptr<Session> offline;
    Tap tap;
    std::map<std::string, std::string> names;  // stream key -> file label
    bool rendering = false;
    int64_t frames = 0;    // to keep, from the start
    int64_t rendered = 0;  // so far
    int latency = 0;
};

}  // namespace mainspring
