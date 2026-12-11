// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/Scene.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>
#include <stdexcept>

#include "signalbox/Instruments.h"

namespace signalbox {

using nlohmann::json;

namespace {

[[noreturn]] void fail(const std::string& msg) { throw std::runtime_error("scene: " + msg); }

Meter parseMeter(const json& j) {
    if (!j.is_array() || j.size() != 2) fail("meter must be [numerator, denominator], e.g. [7, 8]");
    Meter m{j[0].get<int>(), j[1].get<int>()};
    if (m.numerator <= 0 || m.denominator <= 0) fail("meter values must be positive");
    return m;
}

Pattern parsePattern(const json& j, const Meter& meter) {
    if (j.is_string()) {
        if (j.get<std::string>() == "metronome") return Pattern::metronome(meter);
        fail("unknown pattern name '" + j.get<std::string>() + "'");
    }
    if (!j.is_object()) fail("pattern must be \"metronome\" or an object with lengthQuarters and notes");
    Pattern p;
    p.lengthQuarters = j.value("lengthQuarters", 4.0);
    if (j.contains("lengthBars")) p.lengthQuarters = j["lengthBars"].get<double>() * meter.quartersPerBar();
    for (const auto& n : j.value("notes", json::array())) {
        Note note;
        note.start = n.at("at").get<double>();
        note.pitch = n.at("pitch").get<int>();
        note.length = n.value("length", 0.5);
        note.velocity = n.value("velocity", 0.8f);
        p.notes.push_back(note);
    }
    return p;
}

}  // namespace

Pattern patternFromJson(const json& j, const Meter& meter) { return parsePattern(j, meter); }

json patternToJson(const Pattern& p) {
    if (p.followsMeter) return "metronome";
    json notes = json::array();
    for (const auto& n : p.notes)
        notes.push_back({{"at", n.start}, {"pitch", n.pitch}, {"length", n.length}, {"velocity", n.velocity}});
    return {{"lengthQuarters", p.lengthQuarters}, {"notes", notes}};
}

Scene loadScene(const std::string& jsonText) {
    json j;
    try {
        j = json::parse(jsonText);
    } catch (const json::exception& e) {  // syntax errors, and numbers too big for a double
        fail(std::string("invalid JSON: ") + e.what());
    }

    Scene s;
    s.name = j.value("name", "untitled");
    s.sampleRate = j.value("sampleRate", 48000.0);
    s.seconds = j.value("seconds", 8.0);
    s.engine = std::make_unique<Engine>();

    try {
        for (const auto& c : j.at("clocks")) {
            const Meter meter = c.contains("meter") ? parseMeter(c["meter"]) : Meter{};
            Clock clock(s.sampleRate, c.value("bpm", 120.0), meter);
            s.engine->addClock(c.at("id").get<std::string>(), clock);
        }
        for (const auto& t : j.at("tracks")) {
            const std::string clockId = t.at("clock").get<std::string>();
            const int ci = s.engine->findClock(clockId);
            if (ci < 0) fail("track '" + t.value("id", "?") + "' uses unknown clock '" + clockId + "'");
            const Meter meter = s.engine->clock(ci).meter();
            auto track = std::make_unique<Track>(t.at("id").get<std::string>(), ci,
                                                 parsePattern(t.value("pattern", json("metronome")), meter));
            track->gain.store(t.value("gain", 0.8f));
            track->pan.store(t.value("pan", 0.0f));
            track->muted.store(t.value("muted", false));
            const std::string instrument = t.value("instrument", "synth");
            auto proc = makeBuiltinInstrument(instrument);
            if (!proc) fail("unknown instrument '" + instrument + "'");
            track->setInitialInstrument(std::move(proc));
            s.engine->addTrack(std::move(track));
        }
        for (const auto& c : j.value("commands", json::array())) {
            SceneCommand sc;
            const auto& at = c.at("at");
            sc.atSeconds = at.is_number() ? at.get<double>() : at.value("seconds", 0.0);
            const std::string type = c.at("type").get<std::string>();
            const auto clockIndex = [&](const char* key) {
                const std::string id = c.at(key).get<std::string>();
                const int i = s.engine->findClock(id);
                if (i < 0) fail("command refers to unknown clock '" + id + "'");
                return i;
            };
            if (type == "tempo") {
                sc.command.type = Engine::CommandType::SetTempo;
                sc.command.clock = clockIndex("clock");
                sc.command.value = c.at("bpm").get<double>();
            } else if (type == "link") {
                sc.command.type = Engine::CommandType::Link;
                sc.command.clock = clockIndex("clock");
                sc.command.other = clockIndex("to");
                sc.command.value = c.at("ratio").get<double>();
                sc.resolveAtNextBar = true;
            } else if (type == "unlink") {
                sc.command.type = Engine::CommandType::Unlink;
                sc.command.clock = clockIndex("clock");
            } else {
                fail("unknown command type '" + type + "'");
            }
            s.commands.push_back(sc);
        }
    } catch (const json::exception& e) {
        fail(e.what());
    }
    std::stable_sort(s.commands.begin(), s.commands.end(),
                     [](const SceneCommand& a, const SceneCommand& b) { return a.atSeconds < b.atSeconds; });
    return s;
}

Scene loadSceneFile(const std::string& path) {
    std::ifstream f(path);
    if (!f) throw std::runtime_error("scene: cannot open " + path);
    std::stringstream ss;
    ss << f.rdbuf();
    return loadScene(ss.str());
}

AudioData renderScene(Scene& scene, const RenderOptions& options) {
    Engine& engine = *scene.engine;
    if (!options.soloTrack.empty()) {
        if (engine.findTrack(options.soloTrack) < 0) throw std::runtime_error("render: no track '" + options.soloTrack + "'");
        for (int i = 0; i < engine.numTracks(); ++i) engine.track(i).muted.store(engine.track(i).id() != options.soloTrack);
    }
    engine.prepare(scene.sampleRate, options.blockSize, options.numChannels);
    engine.play();

    const auto total = static_cast<int64_t>(std::llround(scene.seconds * scene.sampleRate));
    AudioData out;
    out.sampleRate = scene.sampleRate;
    out.channels.assign(options.numChannels, std::vector<float>(static_cast<size_t>(total), 0.0f));
    std::vector<float*> ptrs(options.numChannels);

    size_t nextCommand = 0;
    int64_t pos = 0;
    while (pos < total) {
        // Deliver commands due at this position. Timed commands are sent with
        // their exact sample; links resolve to the parent's next bar line.
        int64_t limit = std::min<int64_t>(total, pos + options.blockSize);
        while (nextCommand < scene.commands.size()) {
            const auto& sc = scene.commands[nextCommand];
            const auto at = static_cast<int64_t>(std::llround(sc.atSeconds * scene.sampleRate));
            if (at > pos) {
                if (sc.resolveAtNextBar) limit = std::min(limit, at);  // send exactly when due
                break;
            }
            Engine::Command c = sc.command;
            c.atSample = sc.resolveAtNextBar ? -1 : std::max<int64_t>(at, pos);
            engine.send(c);
            ++nextCommand;
        }
        // Timed (non-link) commands can be sent early with their exact sample.
        for (size_t i = nextCommand; i < scene.commands.size(); ++i) {
            const auto& sc = scene.commands[i];
            if (sc.resolveAtNextBar) break;
            const auto at = static_cast<int64_t>(std::llround(sc.atSeconds * scene.sampleRate));
            if (at >= limit) break;
            Engine::Command c = sc.command;
            c.atSample = at;
            engine.send(c);
            nextCommand = i + 1;
        }
        const int n = static_cast<int>(limit - pos);
        for (int c = 0; c < options.numChannels; ++c) ptrs[c] = out.channels[c].data() + pos;
        OfflineRenderScope offline;
        engine.process(ptrs.data(), options.numChannels, n);
        engine.collectGarbage();
        pos = limit;
    }
    return out;
}

AudioComparison compareAudio(const AudioData& actual, const AudioData& expected, double tolerance) {
    AudioComparison r;
    if (actual.channels.size() != expected.channels.size() || actual.numFrames() != expected.numFrames() ||
        actual.sampleRate != expected.sampleRate) {
        r.sameShape = false;
        return r;
    }
    bool seen = false;
    for (size_t c = 0; c < actual.channels.size(); ++c) {
        for (size_t i = 0; i < actual.numFrames(); ++i) {
            const double d = std::abs(static_cast<double>(actual.channels[c][i]) - expected.channels[c][i]);
            r.maxDifference = std::max(r.maxDifference, d);
            if (d > tolerance) {
                ++r.framesOver;
                if (!seen || i < r.firstFrameOver) r.firstFrameOver = i;
                seen = true;
            }
        }
    }
    return r;
}

std::vector<int64_t> findOnsets(const std::vector<float>& signal, float threshold, int minSilence) {
    std::vector<int64_t> onsets;
    int silent = minSilence;
    for (size_t i = 0; i < signal.size(); ++i) {
        if (std::abs(signal[i]) > threshold) {
            if (silent >= minSilence) onsets.push_back(static_cast<int64_t>(i));
            silent = 0;
        } else {
            ++silent;
        }
    }
    return onsets;
}

}  // namespace signalbox
