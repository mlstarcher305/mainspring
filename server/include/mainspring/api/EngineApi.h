// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "mainspring/Engine.h"
#include "mainspring/api/Api.h"

namespace mainspring::api {

class Server;

// Connects the API's transport, clock and track methods to an engine.
//
// Everything here runs on the owner thread (the one that calls
// Server::pump()), which must be the only thread sending engine commands.
class EngineApi {
public:
    EngineApi(Api& api, Engine& engine, std::string appVersion, std::vector<std::string> capabilities = {});

    // Owner thread, about 20 times a second: sends clocks.tick while playing,
    // and transport.changed / clocks.changed when the engine's state moves
    // on its own (a link taking effect, the app's own controls).
    void publish(Server& server);

    // Tell the API about a change made outside it (the app's own controls),
    // so state reads and events stay right.
    void noteMeterChanged(int clock, int numerator, int denominator);
    void noteLinked(int clock, int parent, double ratio);
    void noteUnlinked(int clock);

    // Bar and beat (from 1) of a position in quarters under a meter.
    static std::pair<int, int> barAndBeat(double quarter, const Meter& meter);

private:
    struct ClockMirror {
        Meter meter;
        std::optional<std::pair<int, double>> link;  // parent index, ratio
        double lastBpm = 0.0;
    };

    int clockIndex(const json& id) const;
    int trackIndex(const json& id) const;
    json clockState(int i) const;
    json trackState(int i) const;
    json transportState(bool playing) const;
    bool wouldCycle(int clock, int parent) const;

    Api& api_;
    Engine& engine_;
    std::string appVersion_;
    std::vector<std::string> capabilities_;
    std::vector<ClockMirror> clocks_;
    std::vector<int> changedClocks_;
    std::vector<int> changedTracks_;
    bool lastPlaying_ = false;
    bool sentStopTick_ = true;
};

}  // namespace mainspring::api
