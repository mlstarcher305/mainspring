// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <chrono>
#include <map>
#include <string>
#include <vector>

#include "signalbox/Session.h"
#include "signalbox/api/Api.h"

namespace signalbox::api {

class Server;

// Loads the kind packages in `folder` (one subfolder each) and its
// settings.json (kinds turned off) into a session; problems go in `errors`.
int loadKindsFolder(Session& session, const std::string& folder, std::vector<std::string>& errors);
// Writes which kinds are turned off to the folder's settings.json.
void saveKindSettings(const Session& session, const std::string& folder);

// Connects every API method to a Session, and turns Session events into API
// events.
//
// Runs on the owner thread (the one that calls Server::pump() and
// Session::idle()), which is the Session's message thread.
class SessionApi {
public:
    SessionApi(Api& api, Session& session, std::string appVersion, std::vector<std::string> capabilities = {});
    ~SessionApi();
    SessionApi(const SessionApi&) = delete;
    SessionApi& operator=(const SessionApi&) = delete;

    // Sends the events gathered since the last call, and clocks.tick while
    // playing. Call about 20 times a second, after Session::idle().
    void publish(Server& server);
    // The server bus.post publishes through (none in tests that have no server).
    void attachServer(Server* server) { server_ = server; }
    // Sends output port frames to the connections that registered the ports.
    // Call on every tick, not throttled like publish().
    void flushPorts(Server& server);
    // A connection closed: its ports, track types and track kinds go.
    void connectionClosed(uint64_t connection);
    // The folder of kind packages (~/.signalbox/kinds) that kinds.reload
    // reads and whose settings.json kinds.setEnabled writes.
    void setKindsFolder(std::string folder) { kindsFolder_ = std::move(folder); }

    // Bar and beat (from 1) of a position in quarters under a meter.
    static std::pair<int, int> barAndBeat(double quarter, int numerator, int denominator);

    // JSON forms of Session state, as the schema describes them.
    static json clockJson(const ClockInfo& c);
    static json trackJson(const TrackInfo& t);
    static json trackSummaryJson(const TrackInfo& t);
    static json clipJson(const Clip& c, double sampleRate, double bpm);
    static json slotJson(const SlotInfo& s);
    static json midiEffectJson(const MidiEffectInfo& fx);
    static json drumPadJson(const Session::PadInfo& p);

private:
    const ClockInfo& clock(const SessionState& s, const json& id) const;
    const TrackInfo& track(const SessionState& s, const json& id) const;
    json transportJson(const SessionState& s) const;
    json projectJson(const SessionState& s, bool withDocument) const;
    json clipById(const std::string& track, const std::string& clip) const;
    SlotSpec slotSpecFrom(const json& params, const CallContext& ctx) const;
    // A rack's spec and its devices' load errors (throws NotFound when the slot holds no rack).
    json rackJson(const std::string& strip, int slot) const;
    static json busToJson(const BusInfo& b);
    json busJson(const std::string& id) const;  // throws NotFound
    json mixerJson() const;
    json stripJson(const std::string& id) const;  // throws NotFound
    static json parameterJson(const ParameterValueInfo& v);
    static json exportJson(const ExportStatus& s);
    double clockBpm(const SessionState& s, const std::string& clock) const;
public:
    void requireLocal(const CallContext& ctx, const std::string& what) const;

private:
    void onSessionEvent(const SessionEvent& e);
    void bindControls();  // SessionApiControls.cpp
    void bindClips();     // SessionApiClips.cpp: clip editing and the audio editor
    void bindKinds();     // SessionApiKinds.cpp: track kinds
    void bindMarkers();   // SessionApiMarkers.cpp: markers on the timeline
    void bindMidiFx();    // SessionApiMidiFx.cpp: the MIDI-effect chain
    void bindDrums();     // SessionApiDrums.cpp: drum racks and pads
    void publishDrumLights(Server& server);
    std::map<std::string, json> lastLights_;  // drums.pads: what each rack's pads last showed
    json markersJson() const;
    uint64_t markersSent_ = 0;  // Session::markersGeneration() last announced
    void bindCues();  // SessionApiCues.cpp: the cue list for live playback
    json cuesJson() const;
    json cueStateJson() const;
    void settleCues();
    uint64_t cuesSent_ = ~0ull;  // Session::cuesGeneration() last announced
    uint64_t cueMarkersSent_ = ~0ull;  // markers generation with it (cue spans follow markers)
    json lastCueState_;
    json pendingJson() const;
    json lastPending_;  // the quantized locate or stop last announced
    json kindJson(const TrackKindDef& d) const;
    std::string kindsFolder_;
    // OSC learn: what each learned address last sent or was sent, so only changes go back to the controller.
    std::map<std::string, float> oscSent_;
    json controlsJson(const std::string& strip) const;  // throws NotFound
    json groupJson(const std::string& id) const;        // throws NotFound
    static json groupToJson(const GroupInfo& g);
    bool isGroup(const std::string& id) const;

    Api& api_;
    Session& session_;
    std::string appVersion_;
    std::vector<std::string> capabilities_;
    int listener_ = 0;
    std::vector<PortFrame> pendingFrames_;

    // Gathered from Session events, sent by publish().
    bool transportChanged_ = false, clocksChanged_ = false, tracksChanged_ = false, projectChanged_ = false;
    std::vector<std::string> changedTracks_, changedClips_;
    std::vector<std::pair<std::string, int>> changedSlots_;
    std::vector<std::string> recorded_;
    std::vector<std::string> changedStrips_;
    bool exportChanged_ = false;
    int listenSerial_ = 0;
    std::vector<json> errors_;
    std::map<std::string, json> lastClocks_;  // to send clocks.changed only for clocks that changed
    bool lastPlaying_ = false;
    // Set by play/stop until the engine shows that state (see publish()).
    void expectPlaying(bool playing);
    json preloadJson() const;
    Server* server_ = nullptr;
    json showJson() const;
    json lastShow_ = json{{"safe", false}, {"preload", nullptr}};
    int expectedPlaying_ = -1;
    std::chrono::steady_clock::time_point expectedSince_;
    bool sentStopTick_ = true;
    json performanceJson() const;
    int64_t lastLate_ = 0, lastDropouts_ = 0;
    std::chrono::steady_clock::time_point lastDropoutEvent_{};
};

}  // namespace signalbox::api
