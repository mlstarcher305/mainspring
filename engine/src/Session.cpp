// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/Session.h"
#include "signalbox/PatternText.h"
#include "signalbox/Scales.h"
#include "signalbox/Looper.h"
#include "signalbox/MidiEffects.h"

#include <cstdio>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <set>

#include "SessionInternal.h"
#include <sstream>

#include "signalbox/Instruments.h"
#include "signalbox/Sampler.h"
#include "signalbox/Scene.h"
#include "signalbox/Wav.h"

namespace signalbox {

namespace fs = std::filesystem;
using nlohmann::json;

const char* trackKindName(TrackKind k) {
    return k == TrackKind::Audio ? "audio" : k == TrackKind::Signal ? "signal" : "midi";
}

const char* monitorModeName(MonitorMode m) {
    switch (m) {
        case MonitorMode::Off: return "off";
        case MonitorMode::On: return "on";
        default: return "auto";
    }
}

const char* clipPlayerName(ClipPlayer p) { return p == ClipPlayer::Varispeed ? "varispeed" : "stretch"; }

bool clipPlayerFromString(const std::string& s, ClipPlayer& out) {
    if (s == "stretch") out = ClipPlayer::Stretch;
    else if (s == "varispeed") out = ClipPlayer::Varispeed;
    else return false;
    return true;
}

namespace {

MonitorMode monitorFromString(const std::string& s) {
    if (s == "off") return MonitorMode::Off;
    if (s == "on") return MonitorMode::On;
    return MonitorMode::Auto;
}

int64_t fileTime(const std::string& path) {
    std::error_code ec;
    const auto t = fs::last_write_time(path, ec);
    if (ec) return 0;
    return static_cast<int64_t>(t.time_since_epoch().count());
}

int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

std::string safeFileName(std::string s) {
    for (auto& ch : s)
        if (!(std::isalnum(static_cast<unsigned char>(ch)) || ch == '-' || ch == '_' || ch == ' ')) ch = '_';
    return s.empty() ? std::string("take") : s;
}

SlotSpec builtinSpec(const std::string& name) {
    SlotSpec s;
    s.kind = "builtin";
    s.name = name;
    return s;
}

bool sameSource(const SlotSpec& a, const SlotSpec& b) {
    return a.kind == b.kind && a.name == b.name && a.path == b.path && a.code == b.code && a.pluginId == b.pluginId &&
           a.sandbox == b.sandbox;
}

}  // namespace

// ------------------------------------------------------------------ lifetime

Session::Session() {
    preview_ = std::make_unique<Preview>();
    mixer_ = std::make_unique<SessionMixer>();
    // Undo and redo restore the mixer from the project JSON too.
    setApplyExtraJson([this](const nlohmann::json& j) {
        applyMixerJson(j.contains("mixer") ? j["mixer"].dump() : std::string("{}"));
    });
    exporter_ = std::make_unique<SessionExporter>();
    freezer_ = std::make_unique<SessionFreezer>();
    registerSlotLoader(
        "drums",
        [this](const SlotSpec& spec, double sampleRate, int maxBlock) {
            return loadDrumSlot(spec, padEffectLoader(sampleRate, maxBlock));
        },
        true);
    registerSlotLoader(
        "rack", [this](const SlotSpec& spec, double sampleRate, int maxBlock) { return loadRack(spec, sampleRate, maxBlock); },
        true);
    registerSlotLoader(
        "builtin",
        [](const SlotSpec& spec, double, int) {
            SlotLoadResult r;
            if (spec.name == "sampler") {
                r.processor = Sampler::load(spec.path, r.error);
                return r;
            }
            r.processor = makeBuiltinInstrument(spec.name);
            if (!r.processor) r.processor = makeBuiltinMidiEffect(spec.name);
            if (!r.processor) r.processor = makeBuiltinEffect(spec.name);
            if (!r.processor) r.error = "no built-in instrument or MIDI effect called '" + spec.name + "'";
            return r;
        },
        true);
    scratchDir_ = (fs::temp_directory_path() / "signalbox-recordings").string();
    worker_ = std::thread([this] { worker(); });
    newProject();
}

Session::~Session() {
    {
        std::lock_guard<std::mutex> lock(jobMutex_);
        quit_ = true;
    }
    jobCv_.notify_all();
    if (worker_.joinable()) worker_.join();
    retired_.freeAll();
}

void Session::worker() {
    while (true) {
        std::unique_ptr<LoadJob> job;
        {
            std::unique_lock<std::mutex> lock(jobMutex_);
            jobCv_.wait(lock, [this] { return quit_ || !jobs_.empty(); });
            if (quit_) return;
            job = std::move(jobs_.front());
            jobs_.pop_front();
        }
        try {
            job->result = job->loader(job->spec, job->sampleRate, job->maxBlock);
        } catch (const std::exception& e) {
            job->result.processor.reset();
            job->result.error = e.what();
        }
        std::lock_guard<std::mutex> lock(jobMutex_);
        done_.push_back(std::move(job));
    }
}

// ------------------------------------------------------------------ audio

void Session::prepare(double sampleRate, int maxBlockSize, int numInputs, int numOutputs) {
    sampleRate_ = sampleRate;
    maxBlock_ = maxBlockSize;
    numInputs_ = numInputs;
    numOutputs_ = numOutputs;
    devicePrepared_ = true;
    engine_->prepare(sampleRate, maxBlockSize, 2);
    preview_->prepare(sampleRate, maxBlockSize);
    takes_.clear();
    takesActive_ = false;
    handledPasses_ = engine_->recordPasses();
    notify(SessionEvent::Kind::Transport);
}

void Session::process(const float* const* in, int numInputs, float* const* out, int numOutputs, int numFrames,
                      std::span<const MidiEvent> midiIn) {
    const auto began = std::chrono::steady_clock::now();
    epoch_.enter();
    if (Engine* e = live_.load(std::memory_order_acquire)) {
        e->process(in, numInputs, out, numOutputs, numFrames, midiIn);
        const auto msgs = e->syncOutput();
        syncOutSize_ = std::min(msgs.size(), syncOut_.size());
        std::copy_n(msgs.begin(), syncOutSize_, syncOut_.begin());
        const auto out = e->midiOutput();
        midiOutSize_ = std::min(out.size(), midiOut_.size());
        std::copy_n(out.begin(), midiOutSize_, midiOut_.begin());
        std::stable_sort(midiOut_.begin(), midiOut_.begin() + static_cast<std::ptrdiff_t>(midiOutSize_),
                         [](const OutgoingMidi& a, const OutgoingMidi& b) { return a.event.offset < b.event.offset; });
    } else {
        syncOutSize_ = 0;
        midiOutSize_ = 0;
        for (int c = 0; c < numOutputs; ++c) std::fill_n(out[c], numFrames, 0.0f);
    }
    epoch_.leave();
    preview_->process(out, numOutputs, numFrames);
    if (numFrames > 0) {
        const double budget = static_cast<double>(numFrames) / sampleRate_;
        const double l = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count() / budget;
        const double smoothing = std::exp(-budget / 0.1);
        perfLoad_.store(perfLoad_.load(std::memory_order_relaxed) * smoothing + l * (1.0 - smoothing),
                        std::memory_order_relaxed);
        if (l > perfPeak_.load(std::memory_order_relaxed)) perfPeak_.store(l, std::memory_order_relaxed);
        perfBlocks_.fetch_add(1, std::memory_order_relaxed);
        if (l > 1.0) perfLate_.fetch_add(1, std::memory_order_relaxed);
        perfBlockSize_.store(numFrames, std::memory_order_relaxed);
    }
}

void Session::setDeviceDropouts(int64_t total) { deviceDropouts_.store(total, std::memory_order_relaxed); }

PerformanceInfo Session::performance() const {
    PerformanceInfo p;
    p.sampleRate = sampleRate_;
    p.blockSize = perfBlockSize_.load(std::memory_order_relaxed);
    p.load = perfLoad_.load(std::memory_order_relaxed);
    p.peakLoad = perfPeak_.load(std::memory_order_relaxed);
    p.blocks = perfBlocks_.load(std::memory_order_relaxed);
    p.lateBlocks = perfLate_.load(std::memory_order_relaxed);
    const int64_t d = deviceDropouts_.load(std::memory_order_relaxed);
    p.dropouts = d < 0 ? -1 : std::max<int64_t>(0, d - dropoutsAtReset_);
    for (const auto& m : tracks_) {
        const int idx = engineTrack(m.id);
        if (idx < 0) continue;
        const Track& t = engine_->track(idx);
        p.tracks.push_back({m.id, t.load.load(std::memory_order_relaxed), t.peakLoad.load(std::memory_order_relaxed)});
    }
    return p;
}

void Session::resetPerformance() {
    perfPeak_.store(0.0, std::memory_order_relaxed);
    perfBlocks_.store(0, std::memory_order_relaxed);
    perfLate_.store(0, std::memory_order_relaxed);
    dropoutsAtReset_ = std::max<int64_t>(0, deviceDropouts_.load(std::memory_order_relaxed));
    for (const auto& m : tracks_)
        if (const int idx = engineTrack(m.id); idx >= 0) engine_->track(idx).peakLoad.store(0.0f, std::memory_order_relaxed);
}

void Session::setLatency(int roundTripSamples, int outputSamples) {
    engine_->recordLatency.store(std::max(0, roundTripSamples));
    engine_->midiRecordLatency.store(std::max(0, outputSamples));
}

void Session::adoptEngine(std::unique_ptr<Engine> next) {
    next->prepare(sampleRate_, maxBlock_, 2);
    if (engine_) {
        next->recordLatency.store(engine_->recordLatency.load());
        next->midiRecordLatency.store(engine_->midiRecordLatency.load());
    }
    Engine* old = engine_.release();
    engine_ = std::move(next);
    live_.store(engine_.get(), std::memory_order_release);
    retired_.retire(old);
    ++generation_;
    takes_.clear();
    takesActive_ = false;
    handledPasses_ = 0;
    applySync();
}

// ------------------------------------------------------------------ sync

void Session::applySync() {
    engine_->setMidiClockOut(sync_.midiClockOut.empty() ? -1 : engineClock(sync_.midiClockOut));
    engine_->setMidiClockIn(sync_.midiClockIn.empty() ? -1 : engineClock(sync_.midiClockIn));
    engine_->setTimecodeOut(sync_.timecodeFps, sync_.timecodeOffset);
    engine_->setTimecodeIn(sync_.timecodeIn);
    engine_->setLtcIn(sync_.ltcInput);
    engine_->setExternalClock(externalSource_,
                              externalSource_ && !sync_.externalClock.empty() ? engineClock(sync_.externalClock) : -1);
}

bool Session::setMidiClockOut(const std::string& clock) {
    if (!clock.empty() && engineClock(clock) < 0) return false;
    sync_.midiClockOut = clock;
    applySync();
    notify(SessionEvent::Kind::Clocks);
    return true;
}

void Session::setTimecodeIn(bool on) {
    sync_.timecodeIn = on;
    applySync();
    notify(SessionEvent::Kind::Clocks);
}

bool Session::setLtcInput(int input) {
    if (input < 0 || input > 64) return false;
    sync_.ltcInput = input;
    applySync();
    notify(SessionEvent::Kind::Clocks);
    return true;
}

bool Session::setTimecodeOut(int fps, double offsetSeconds) {
    if (fps != 0 && fps != 24 && fps != 25 && fps != 30) return false;
    if (!(offsetSeconds >= 0.0) || offsetSeconds >= 86400.0) return false;
    sync_.timecodeFps = fps;
    sync_.timecodeOffset = offsetSeconds;
    applySync();
    notify(SessionEvent::Kind::Clocks);
    return true;
}

bool Session::setMidiClockIn(const std::string& clock) {
    if (!clock.empty() && engineClock(clock) < 0) return false;
    sync_.midiClockIn = clock;
    applySync();
    notify(SessionEvent::Kind::Clocks);
    return true;
}

void Session::registerExternalClock(ExternalClock* source) {
    if (externalSource_ && externalSource_ != source) externalSource_->setActive(false, 0);
    externalSource_ = source;
    if (!source) sync_.externalClock.clear();
    applySync();
}

bool Session::setExternalClock(const std::string& clock) {
    if (!externalSource_) return clock.empty();
    const ClockModel* c = clock.empty() ? nullptr : findClockModel(clock);
    if (!clock.empty() && !c) return false;
    sync_.externalClock = clock;
    if (c) externalSource_->setQuantum(c->meter.quartersPerBar());
    externalSource_->setActive(c != nullptr, c ? c->bpm : 0.0);
    applySync();
    notify(SessionEvent::Kind::Clocks);
    return true;
}

Session::SyncInfo Session::syncInfo() const {
    SyncInfo s = sync_;
    s.midiClockInBpm = engine_->midiClockInBpm();
    if (const int packed = engine_->timecodeInHeard(); packed >= 0 && (sync_.timecodeIn || sync_.ltcInput > 0)) {
        const int rate = (packed >> 24) & 0x03;
        char text[16];
        std::snprintf(text, sizeof text, "%02d:%02d:%02d%c%02d", (packed >> 18) & 0x1F, (packed >> 12) & 0x3F, (packed >> 6) & 0x3F,
                      rate == 2 ? ';' : ':', packed & 0x3F);
        s.timecodeInHeard = text;
        s.timecodeInFps = rate == 0 ? 24.0 : rate == 1 ? 25.0 : rate == 2 ? 29.97 : 30.0;
    }
    return s;
}

// ------------------------------------------------------------------ housekeeping

int Session::addListener(std::function<void(const SessionEvent&)> listener) {
    const int id = nextListener_++;
    listeners_[id] = std::move(listener);
    return id;
}

void Session::removeListener(int id) { listeners_.erase(id); }

void Session::registerSlotLoader(const std::string& kind, SlotLoader loader, bool runOnMessageThread) {
    loaders_[kind] = {std::move(loader), runOnMessageThread};
}

void Session::notify(SessionEvent::Kind kind, const std::string& trackId, int slot, const std::string& message) {
    SessionEvent e{kind, trackId, slot, message};
    auto copy = listeners_;
    for (auto& [id, fn] : copy)
        if (fn) fn(e);
}

void Session::markDirty() {
    if (!dirty_) {
        dirty_ = true;
        notify(SessionEvent::Kind::Project);
    }
}

void Session::idle() {
    exportIdle();
    freezeIdle();
    automationIdle();
    if (!ports_.empty()) pumpSignals(wallMs());
    engine_->collectGarbage();
    retired_.collect();
    preview_->collect();
    syncCuePlan();

    // Finished background loads.
    std::vector<std::unique_ptr<LoadJob>> finished;
    {
        std::lock_guard<std::mutex> lock(jobMutex_);
        finished.swap(done_);
    }
    for (auto& job : finished) {
        if (job->preload) {
            if (job->generation != preload_.id) continue;  // an older preload
            preload_.pending = std::max(0, preload_.pending - 1);
            const std::string key = job->trackId + "#" + std::to_string(job->slot);
            if (job->result.processor)
                preload_.processors[key] = {job->spec, std::move(job->result.processor)};
            else
                preload_.errors.push_back(job->trackId + " slot " + std::to_string(job->slot) + ": " + job->result.error);
            continue;
        }
        if (job->generation != generation_) continue;
        if (job->midiFx >= 0) {
            finishMidiFxJob(*job);
            continue;
        }
        TrackModel* m = findModel(job->trackId);
        if (!m) continue;
        // Slots before it may have been removed since: find it by its id.
        const auto found = std::find(m->slotIds.begin(), m->slotIds.end(), job->slotId);
        if (found == m->slotIds.end()) continue;
        job->slot = static_cast<int>(found - m->slotIds.begin());
        auto& loading = m->loading[static_cast<size_t>(job->slot)];
        loading = std::max(0, loading - 1);
        if (!sameSource(m->slots[static_cast<size_t>(job->slot)], job->spec)) continue;  // replaced since
        if (job->result.processor) {
            int slot = job->slot;
            if (slot != kInstrumentSlot && job->result.processor->isInstrument()) {
                // An instrument (a polyphonic Faust synth, say) chosen for an
                // effect slot replaces the track's sound instead of layering.
                m->slots[static_cast<size_t>(kInstrumentSlot)] = m->slots[static_cast<size_t>(slot)];
                m->slots[static_cast<size_t>(slot)] = {};
                installSlot(*m, slot, nullptr);
                slot = kInstrumentSlot;
            }
            installSlot(*m, slot, std::move(job->result.processor));
        } else {
            m->slotErrors[static_cast<size_t>(job->slot)] = job->result.error;
            notify(SessionEvent::Kind::Error, m->id, job->slot, job->result.error);
        }
    }

    // Recording.
    const bool recording = engine_->isRecording();
    if (recording && !takesActive_) startTakes();
    drainTakes();
    drainHeard();
    pushClick();
    if (engine_->recordPasses() > handledPasses_) {
        if (!takesActive_) startTakes();
        drainTakes();
        finishTakes();
        handledPasses_ = engine_->recordPasses();
    }

    const int64_t now = nowMs();
    if (now - lastWatch_ > 400) {
        lastWatch_ = now;
        watchFiles();
    }
}

void Session::watchFiles() {
    watchMidiFxFiles();
    for (auto& m : tracks_) {
        for (int s = 0; s < m.numSlots(); ++s) {
            const SlotSpec& spec = m.slots[static_cast<size_t>(s)];
            if (!isLiveModule(spec.kind) || spec.path.empty() || !spec.watch) continue;
            const int64_t t = fileTime(spec.path);
            auto& known = m.fileTimes[static_cast<size_t>(s)];
            if (t != 0 && known != 0 && t != known) {
                const std::string id = m.id;
                const SlotSpec copy = spec;
                applying_ = true;  // a reload is not an edit
                setSlot(id, s, copy);  // reload; records the new time
                applying_ = false;
                return;                // models may have moved; pick up the rest next time
            }
            if (known == 0) known = t;
        }
    }
}

// ------------------------------------------------------------------ lookups

Session::TrackModel* Session::findModel(const std::string& id) {
    for (auto& m : tracks_)
        if (m.id == id) return &m;
    return nullptr;
}

const Session::TrackModel* Session::findModel(const std::string& id) const {
    for (const auto& m : tracks_)
        if (m.id == id) return &m;
    return nullptr;
}

Session::ClockModel* Session::findClockModel(const std::string& id) {
    for (auto& c : clocks_)
        if (c.id == id) return &c;
    return nullptr;
}

const Session::ClockModel* Session::findClockModel(const std::string& id) const {
    for (const auto& c : clocks_)
        if (c.id == id) return &c;
    return nullptr;
}

int Session::engineTrack(const std::string& id) const { return engine_->findTrack(id); }
int Session::engineClock(const std::string& id) const { return engine_->findClock(id); }

std::string Session::newId(const std::string& prefix, int& counter,
                           const std::function<bool(const std::string&)>& taken) {
    while (true) {
        std::string id = prefix + std::to_string(++counter);
        if (!taken(id)) return id;
    }
}

double Session::secondsAt(const std::string& clock, double quarter) const {
    const ClockModel* c = findClockModel(clock);
    if (!c) return 0.0;
    if (!c->linkedTo.empty() && c->ratio > 0) return secondsAt(c->linkedTo, quarter / c->ratio);
    if (c->map && !c->map->constantTempo()) return c->map->secondsAt(quarter);
    return quarter * 60.0 / c->bpm;
}

double Session::quarterAt(const std::string& clock, double seconds) const {
    const ClockModel* c = findClockModel(clock);
    if (!c) return 0.0;
    if (!c->linkedTo.empty()) return quarterAt(c->linkedTo, seconds) * c->ratio;
    if (c->map && !c->map->constantTempo()) return c->map->quarterAt(seconds);
    return seconds * c->bpm / 60.0;
}

void Session::ClockModel::rebuildMap() {
    std::vector<TempoPoint> t{{0.0, bpm, baseRamp}};
    for (const auto& p : tempoChanges)
        if (p.quarter > 0) t.push_back(p);
    std::vector<MeterPoint> m{{0, meter}};
    for (const auto& p : meterChanges)
        if (p.bar > 0) m.push_back(p);
    std::vector<ChordSpan> spans;
    for (const auto& c : chords)
        if (findChord(c.type)) spans.push_back({c.quarter, c.root, chordTones(c)});
    // Keys go in the map only when the key changes along the clock.
    std::vector<KeySpan> keys;
    if (!keyChanges.empty()) {
        auto maskOf = [](const std::string& scale) {
            const ScaleDef* def = findScale(scale);
            return def ? def->mask : uint16_t{0};
        };
        keys.push_back({0.0, keyRoot, maskOf(keyScale)});
        for (const auto& k : keyChanges) keys.push_back({k.quarter, k.root, maskOf(k.scale)});
    }
    map = std::make_shared<const TimeMap>(std::move(t), std::move(m), std::move(spans), std::move(keys));
}

void Session::pushMap(ClockModel& c) {
    c.rebuildMap();
    const int idx = engineClock(c.id);
    if (idx >= 0) engine_->setClockMap(idx, std::make_unique<TimeMap>(*c.map));
}

void Session::pushKey(const ClockModel& c) {
    const int idx = engineClock(c.id);
    const ScaleDef* def = findScale(c.keyScale);
    if (idx >= 0) engine_->setKey(idx, c.keyRoot, def ? def->mask : 0);
}

void Session::clockKeyFromJson(const json& c, ClockModel& cm) {
    cm.keyRoot = 0;
    cm.keyScale.clear();
    cm.tuning = {};
    if (c.contains("tuning") && c["tuning"].is_object()) {
        Tuning t;
        if (c["tuning"].contains("cents") && c["tuning"]["cents"].is_array())
            for (const auto& v : c["tuning"]["cents"])
                if (v.is_number()) t.cents.push_back(v.get<double>());
        // A tuning that does not hold together is dropped, so the file still opens.
        if (Tuning::problem(t.cents).empty()) {
            t.name = c["tuning"].value("name", std::string());
            t.root = std::clamp(c["tuning"].value("root", 60), 0, 127);
            if (c["tuning"].contains("a4") && c["tuning"]["a4"].is_number()) {
                const double a4 = c["tuning"]["a4"].get<double>();
                if (std::isfinite(a4) && a4 >= Tuning::kMinA4 && a4 <= Tuning::kMaxA4) t.a4 = a4;
            }
            {
                const int first = c["tuning"].value("firstKey", 0), last = c["tuning"].value("lastKey", 127);
                if (first >= 0 && last <= 127 && first <= last) {
                    t.firstKey = first;
                    t.lastKey = last;
                }
            }
            if (c["tuning"].contains("keys") && c["tuning"]["keys"].is_array()) {
                std::vector<int> keys;
                for (const auto& v : c["tuning"]["keys"])
                    if (v.is_number_integer()) keys.push_back(v.get<int>());
                const int octave = c["tuning"].value("keysOctave", 0);
                if (Tuning::keysProblem(keys, octave).empty()) {
                    t.keys = std::move(keys);
                    t.keysOctave = t.keys.empty() ? 0 : octave;
                }
            }
            if (t.active()) cm.tuning = std::move(t);
        }
    }
    if (!c.contains("key") || !c["key"].is_object()) return;
    const std::string scale = c["key"].value("scale", std::string());
    // A scale this version does not know is dropped, so a newer file opens.
    if (!findScale(scale)) return;
    cm.keyScale = scale;
    cm.keyRoot = ((c["key"].value("root", 0) % 12) + 12) % 12;
}

void Session::keyChangesFromJson(const json& c, ClockModel& cm) {
    cm.keyChanges.clear();
    if (!c.contains("keyChanges") || !c["keyChanges"].is_array()) return;
    for (const auto& k : c["keyChanges"]) {
        if (!k.is_object()) continue;
        KeyChange change;
        change.quarter = k.value("at", 0.0);
        change.scale = k.value("scale", std::string());
        change.root = change.scale.empty() ? 0 : ((k.value("root", 0) % 12) + 12) % 12;
        if (change.quarter > 0.0 && (change.scale.empty() || findScale(change.scale))) cm.keyChanges.push_back(change);
    }
    std::stable_sort(cm.keyChanges.begin(), cm.keyChanges.end(),
                     [](const KeyChange& a, const KeyChange& b) { return a.quarter < b.quarter; });
}

bool Session::writeChords(const std::string& clock, const std::string& text, double at, double& end, std::string& error) {
    const ClockModel* c = findClockModel(clock);
    if (!c) {
        error = "no clock '" + clock + "'";
        return false;
    }
    if (!std::isfinite(at) || at < 0.0) {
        error = "chords start at a quarter of 0 or more";
        return false;
    }
    double bar = 4.0;
    std::vector<ChordPoint> had;
    // Numerals ("I vi IV V") are read in the key where the text starts.
    int keyRoot = -1;
    uint16_t keyMask = 0;
    for (const auto& info : state().clocks)
        if (info.id == c->id) {
            bar = (info.map ? info.map->meterAt(at) : Meter{info.numerator, info.denominator}).quartersPerBar();
            had = info.chords;
            int root = info.keyRoot;
            std::string scale = info.keyScale;
            for (const auto& k : info.keyChanges)
                if (k.quarter <= at + 1e-9) root = k.root, scale = k.scale;
            if (const ScaleDef* key = scale.empty() ? nullptr : findScale(scale)) keyRoot = root, keyMask = key->mask;
        }
    std::vector<ChordPoint> typed;
    if (!parseChordText(text, at, bar, typed, end, error, keyRoot, keyMask)) return false;
    // What was inside the typed stretch goes; if the stretch cut a chord
    // short, that chord picks up again where the text ends.
    std::vector<ChordPoint> all;
    const ChordPoint* running = nullptr;
    for (const auto& p : had) {
        if (p.quarter < at - 1e-9 || p.quarter >= end - 1e-9) all.push_back(p);
        if (p.quarter < end - 1e-9) running = &p;
    }
    // (Only with chords further on: typed at the end of the song, the last typed chord holds.)
    bool nextAtEnd = false, later = false;
    for (const auto& p : had) {
        nextAtEnd = nextAtEnd || std::fabs(p.quarter - end) < 1e-9;
        later = later || p.quarter > end + 1e-9;
    }
    if (running && later && !nextAtEnd) all.push_back({end, running->root, running->type});
    all.insert(all.end(), typed.begin(), typed.end());
    return setChords(clock, std::move(all), error);
}

bool Session::setChords(const std::string& clock, std::vector<ChordPoint> chords, std::string& error) {
    ClockModel* c = findClockModel(clock);
    if (!c) {
        error = "no clock '" + clock + "'";
        return false;
    }
    if (static_cast<int>(chords.size()) > kMaxChords) {
        error = "a clock holds at most " + std::to_string(kMaxChords) + " chords";
        return false;
    }
    for (const auto& p : chords) {
        if (!std::isfinite(p.quarter) || p.quarter < 0.0) {
            error = "a chord starts at a quarter of 0 or more";
            return false;
        }
        if (p.root < 0 || p.root > 11) {
            error = "a chord's root is a note from 0 (C) to 11 (B)";
            return false;
        }
        if (!findChord(p.type)) {
            error = "'" + p.type + "' is not a chord type";
            return false;
        }
        if (p.bass < -1 || p.bass > 11) {
            error = "a chord's bass note is a note from 0 (C) to 11 (B), or -1 for none";
            return false;
        }
    }
    std::stable_sort(chords.begin(), chords.end(), [](const ChordPoint& a, const ChordPoint& b) { return a.quarter < b.quarter; });
    // Two at one place: the later one in the list stays. A chord that repeats the one before it says nothing new.
    std::vector<ChordPoint> tidy;
    for (auto& p : chords) {
        if (findChord(p.type)->mask == 0) p.root = 0;
        if (findChord(p.type)->mask == 0 || p.bass == p.root) p.bass = -1;
        if (!tidy.empty() && p.quarter - tidy.back().quarter < 1e-9) tidy.back() = p;
        else tidy.push_back(p);
    }
    chords.clear();
    for (const auto& p : tidy) {
        const bool rest = findChord(p.type)->mask == 0;
        if (chords.empty() ? rest : (chords.back().root == p.root && chords.back().type == p.type && chords.back().bass == p.bass)) continue;
        chords.push_back(p);
    }
    if (chords == c->chords) return true;
    EditScope editScope(*this, "Chords");
    c->chords = std::move(chords);
    pushMap(*c);
    notify(SessionEvent::Kind::Clocks);
    markDirty();
    return true;
}

bool Session::setKeyChanges(const std::string& clock, std::vector<KeyChange> changes, std::string& error) {
    ClockModel* c = findClockModel(clock);
    if (!c) {
        error = "no clock '" + clock + "'";
        return false;
    }
    if (static_cast<int>(changes.size()) > kMaxKeyChanges) {
        error = "a clock holds at most " + std::to_string(kMaxKeyChanges) + " key changes";
        return false;
    }
    for (auto& k : changes) {
        if (!std::isfinite(k.quarter) || k.quarter <= 0.0) {
            error = "a key change is at a quarter after 0 (the key at the start is the clock's key)";
            return false;
        }
        if (!k.scale.empty() && !findScale(k.scale)) {
            error = "'" + k.scale + "' is not a scale";
            return false;
        }
        if (k.root < 0 || k.root > 11) {
            error = "the root is a note from 0 (C) to 11 (B)";
            return false;
        }
        if (k.scale.empty()) k.root = 0;
    }
    std::stable_sort(changes.begin(), changes.end(), [](const KeyChange& a, const KeyChange& b) { return a.quarter < b.quarter; });
    // Two at one place keep the later one; one that repeats the key before it is dropped.
    std::vector<KeyChange> tidy;
    for (auto& k : changes) {
        if (!tidy.empty() && std::abs(tidy.back().quarter - k.quarter) < 1e-9) tidy.pop_back();
        tidy.push_back(std::move(k));
    }
    changes.clear();
    for (auto& k : tidy) {
        const int beforeRoot = changes.empty() ? c->keyRoot : changes.back().root;
        const std::string& beforeScale = changes.empty() ? c->keyScale : changes.back().scale;
        if (k.scale == beforeScale && (k.scale.empty() || k.root == beforeRoot)) continue;
        changes.push_back(std::move(k));
    }
    if (changes == c->keyChanges) return true;
    EditScope editScope(*this, "Key changes");
    std::vector<std::pair<TrackModel*, std::vector<std::string>>> patterns;
    for (auto& t : tracks_)
        if (t.clock == c->id) patterns.emplace_back(&t, intactPatterns(t));
    c->keyChanges = std::move(changes);
    pushMap(*c);
    // Pattern clips written in steps of the key are read again in the key where each starts.
    for (auto& [t, intact] : patterns) renderPatterns(*t, intact);
    notify(SessionEvent::Kind::Clocks);
    markDirty();
    return true;
}

bool Session::setClockKey(const std::string& clock, int root, const std::string& scale, std::string& error) {
    EditScope editScope(*this, "Key");
    ClockModel* c = findClockModel(clock);
    if (!c) {
        error = "no clock '" + clock + "'";
        return false;
    }
    if (!scale.empty() && !findScale(scale)) {
        error = "'" + scale + "' is not a scale";
        return false;
    }
    if (root < 0 || root > 11) {
        error = "the root is a note from 0 (C) to 11 (B)";
        return false;
    }
    std::vector<std::pair<TrackModel*, std::vector<std::string>>> patterns;
    for (auto& t : tracks_)
        if (t.clock == c->id) patterns.emplace_back(&t, intactPatterns(t));
    c->keyScale = scale;
    c->keyRoot = scale.empty() ? 0 : root;
    pushKey(*c);
    if (!c->keyChanges.empty()) pushMap(*c);  // the first key is in the map too
    // Patterns written in steps of the key (s1 s3 s5) are read again in the new one.
    for (auto& [t, intact] : patterns) renderPatterns(*t, intact);
    notify(SessionEvent::Kind::Clocks);
    markDirty();
    return true;
}

bool Session::setClockTuning(const std::string& clock, Tuning tuning, std::string& error) {
    ClockModel* c = findClockModel(clock);
    if (!c) {
        error = "no clock '" + clock + "'";
        return false;
    }
    error = Tuning::problem(tuning.cents);
    if (!error.empty()) return false;
    error = Tuning::keysProblem(tuning.keys, tuning.keysOctave);
    if (!error.empty()) return false;
    if (tuning.keys.empty()) tuning.keysOctave = 0;
    if (tuning.firstKey < 0 || tuning.lastKey > 127 || tuning.firstKey > tuning.lastKey) {
        error = "the first and last key of a tuning are from 0 to 127, the first not above the last";
        return false;
    }
    if (!std::isfinite(tuning.a4) || tuning.a4 < Tuning::kMinA4 || tuning.a4 > Tuning::kMaxA4) {
        error = "concert pitch (a4) is from 380 to 480 Hz";
        return false;
    }
    if (tuning.root < 0 || tuning.root > 127) {
        error = "the root of a tuning is a key from 0 to 127";
        return false;
    }
    if (!tuning.active()) tuning = {};
    if (tuning.name.size() > 100) tuning.name.resize(100);
    if (tuning == c->tuning) return true;
    EditScope editScope(*this, tuning.active() ? "Tuning" : "Twelve equal steps");
    c->tuning = std::move(tuning);
    if (const int idx = engineClock(c->id); idx >= 0) engine_->setConcertPitch(idx, c->tuning.a4);
    // Every track on the clock plays its clips in the new tuning.
    for (auto& t : tracks_)
        if (t.clock == c->id) pushClips(t);
    notify(SessionEvent::Kind::Clocks);
    markDirty();
    return true;
}

double Session::slowIntoEnd(const std::string& clock, int bars, double percent, std::string& error) {
    const ClockModel* c = findClockModel(clock);
    if (!c) {
        error = "no clock '" + clock + "'";
        return -1.0;
    }
    if (bars < 1 || bars > 8 || !(percent >= 30.0) || !(percent <= 95.0)) {
        error = "the slowing takes 1 to 8 bars and ends at 30 to 95 percent of the tempo";
        return -1.0;
    }
    if (!c->linkedTo.empty()) {
        error = "the clock is linked and takes its tempo from " + c->linkedTo + ": unlink it first";
        return -1.0;
    }
    double end = 0.0;
    for (const auto& t : tracks_)
        if (t.clock == c->id)
            for (const auto& clip : t.clips) end = std::max(end, clipEndQuarter(t, clip));
    if (!(end > 0.0) || !c->map) {
        error = "nothing plays on this clock yet";
        return -1.0;
    }
    const int lastBar = c->map->barAt(end - 1e-6);
    const double from = c->map->barQuarter(std::max(0, lastBar - bars + 1));
    std::vector<TempoPoint> points = c->map->tempos();
    for (size_t i = 0; i < points.size(); ++i) {
        const bool rampsIn = points[i].ramp && i + 1 < points.size() && points[i + 1].quarter > from + 1e-9;
        if (points[i].quarter > from + 1e-9 || (points[i].ramp && i + 1 == points.size()) || rampsIn) {
            error = "the tempo already changes in the last bars: take those changes out first";
            return -1.0;
        }
    }
    const double bpm = c->map->bpmAt(from);
    const double slow = std::max(20.0, std::round(bpm * percent * 10.0) / 1000.0);
    if (!points.empty() && std::abs(points.back().quarter - from) < 1e-9) points.back().ramp = true;
    else points.push_back({from, bpm, true});
    points.push_back({end, slow, false});
    EditScope editScope(*this, "Slow down into the end");
    if (!setTempoMap(c->id, std::move(points))) {
        error = "the tempo could not be changed";
        return -1.0;
    }
    return from;
}

std::shared_ptr<const TimeMap> Session::clockMap(const std::string& clock) const {
    const ClockModel* c = findClockModel(clock);
    return c ? c->map : nullptr;
}

bool Session::setTempoMap(const std::string& clock, std::vector<TempoPoint> points) {
    EditScope editScope(*this, "Tempo changes");
    ClockModel* c = findClockModel(clock);
    if (!c || points.empty()) return false;
    const TimeMap normal(std::move(points), {});  // sorted and cleaned
    const auto& t = normal.tempos();
    if (!c->linkedTo.empty()) unlink(clock);
    c->bpm = t.front().bpm;
    c->baseRamp = t.front().ramp;
    c->tempoChanges.assign(t.begin() + 1, t.end());
    pushMap(*c);
    notify(SessionEvent::Kind::Clocks);
    markDirty();
    return true;
}

bool Session::setMeterMap(const std::string& clock, std::vector<MeterPoint> points) {
    EditScope editScope(*this, "Meter changes");
    ClockModel* c = findClockModel(clock);
    if (!c || points.empty()) return false;
    const TimeMap normal({}, std::move(points));
    const auto& m = normal.meters();
    c->meter = m.front().meter;
    c->meterChanges.assign(m.begin() + 1, m.end());
    pushMap(*c);
    notify(SessionEvent::Kind::Clocks);
    markDirty();
    return true;
}

void Session::clockMapsFromJson(const json& c, ClockModel& cm) {
    cm.tempoChanges.clear();
    cm.meterChanges.clear();
    cm.baseRamp = false;
    cm.chords.clear();
    if (c.contains("chords") && c["chords"].is_array())
        for (const auto& p : c["chords"]) {
            if (!p.is_object()) continue;
            ChordPoint cp{p.value("at", 0.0), ((p.value("root", 0) % 12) + 12) % 12, p.value("type", std::string("maj"))};
            // A chord type this version does not know is left out, so a newer file opens.
            if (const int bass = p.value("bass", -1); bass >= 0 && bass <= 11 && bass != cp.root) cp.bass = bass;
            if (findChord(cp.type) && cp.quarter >= 0.0) cm.chords.push_back(cp);
        }
    std::stable_sort(cm.chords.begin(), cm.chords.end(), [](const ChordPoint& a, const ChordPoint& b) { return a.quarter < b.quarter; });
    for (const auto& p : c.value("tempo", json::array())) {
        const TempoPoint tp{p.value("at", 0.0), p.value("bpm", cm.bpm), p.value("ramp", false)};
        if (tp.bpm <= 0) throw std::runtime_error("clock '" + cm.id + "' has a bad tempo change");
        if (tp.quarter <= 0) {
            cm.bpm = tp.bpm;
            cm.baseRamp = tp.ramp;
        } else {
            cm.tempoChanges.push_back(tp);
        }
    }
    for (const auto& p : c.value("meters", json::array())) {
        // Bars are counted from 1 in files, as people count them.
        const int bar = p.value("bar", 1) - 1;
        const Meter m{p.at("meter").at(0).get<int>(), p.at("meter").at(1).get<int>()};
        if (m.numerator <= 0 || m.denominator <= 0) throw std::runtime_error("clock '" + cm.id + "' has a bad meter change");
        if (bar <= 0) cm.meter = m;
        else cm.meterChanges.push_back({bar, m});
    }
    cm.rebuildMap();
}

// ------------------------------------------------------------------ state

SessionState Session::state() const {
    SessionState s;
    s.sampleRate = sampleRate_;
    s.projectPath = projectPath_;
    s.dirty = dirty_;
    auto& t = s.transport;
    t.playing = engine_->isPlaying();
    t.recording = engine_->isRecording();
    t.positionSamples = engine_->position();
    t.positionSeconds = samplesToSeconds(t.positionSamples);
    t.loopEnabled = engine_->loopEnabled();
    t.loopStartSeconds = samplesToSeconds(engine_->loopStart());
    t.loopEndSeconds = samplesToSeconds(engine_->loopEnd());
    t.punchEnabled = engine_->punchEnabled();
    t.punchInSeconds = samplesToSeconds(engine_->punchIn());
    t.punchOutSeconds = samplesToSeconds(engine_->punchOut());
    t.countInBars = engine_->countInBars();
    t.clickOutput = clickOutput_;
    t.clickLevelDb = clickLevelDb_;
    t.clickClock = clickClock_;
    t.metronome = engine_->metronome();
    t.recordWaiting = engine_->recordWaiting();
    t.countInLeftSeconds = samplesToSeconds(engine_->countInLeft());

    for (const auto& c : clocks_) {
        ClockInfo ci;
        ci.id = c.id;
        const int idx = engineClock(c.id);
        const auto v = engine_->clockView(idx);
        // A free clock at one tempo reports the tempo it was given, so a
        // setTempo is visible at once (the audio thread may not have run
        // yet). Linked, ramping and synced clocks report what plays.
        const bool steady = c.linkedTo.empty() && c.tempoChanges.empty() && !c.baseRamp &&
                            c.id != sync_.midiClockIn && c.id != sync_.externalClock;
        ci.bpm = steady ? c.bpm : v.bpm;
        ci.baseBpm = c.bpm;
        ci.baseMeter = c.meter;
        ci.keyRoot = c.keyRoot;
        ci.keyScale = c.keyScale;
        ci.keyChanges = c.keyChanges;
        ci.tuning = c.tuning;
        ci.chords = c.chords;
        // Like the tempo: a clock with one meter reports the meter it was
        // given, so a setMeter is visible at once. With meter changes it
        // reports the bar that plays.
        ci.numerator = c.meterChanges.empty() ? c.meter.numerator : v.numerator;
        ci.denominator = c.meterChanges.empty() ? c.meter.denominator : v.denominator;
        if (c.map) {
            ci.map = c.map;
            ci.tempos = c.map->tempos();
            ci.meters = c.map->meters();
        }
        ci.quarter = v.quarter;
        ci.ratio = v.ratio;
        if (v.parent >= 0 && v.parent < engine_->numClocks()) ci.linkedTo = engine_->clockId(v.parent);
        s.clocks.push_back(ci);
    }
    for (const auto& m : tracks_) {
        const int idx = engineTrack(m.id);
        if (idx < 0) continue;
        Track& tr = engine_->track(idx);
        TrackInfo ti;
        ti.id = m.id;
        ti.name = m.name;
        ti.kind = m.kind;
        ti.holdsSignal = m.holdsSignal;
        if (const TrackKindDef* k = kinds_.find(m.kind)) {
            ti.kindName = k->name;
            ti.editor = k->editor;
            ti.lane = k->lane;
            ti.colour = k->colour;
            ti.holds = k->holds;
        } else {
            ti.kindName = m.kind;
        }
        const bool audio = std::any_of(m.clips.begin(), m.clips.end(),
                                       [](const Clip& c) { return c.type == Clip::Type::Audio; });
        if (ti.holds.empty()) {
            // A kind that is not installed (or says nothing): go by what it holds.
            if (m.holdsSignal) ti.holds = {"signal"};
            else if (audio) ti.holds = {"audio"};
            else ti.holds = {"midi"};
        }
        if (ti.editor.empty() || ti.lane.empty()) {
            if (ti.editor.empty()) ti.editor = m.holdsSignal ? "signal-lanes" : audio ? "audio" : "piano-roll";
            if (ti.lane.empty()) ti.lane = m.holdsSignal ? "signal" : audio ? "waveform" : "notes";
        }
        ti.clock = m.clock;
        ti.gain = tr.gain.load();
        ti.pan = tr.pan.load();
        ti.muted = tr.muted.load();
        ti.solo = tr.solo.load();
        ti.armed = tr.armed.load();
        ti.monitor = static_cast<MonitorMode>(tr.monitor.load());
        ti.inputLeft = tr.inputLeft.load();
        ti.inputRight = tr.inputRight.load();
        ti.midiInput = tr.midiInput.load();
        ti.player = static_cast<ClipPlayer>(tr.player.load());
        ti.groove = m.groove;
        ti.mpeBendRange = m.mpeBendRange;
        ti.colourIndex = m.colourIndex;
        ti.midiOutput = m.midiOut;
        ti.midiOutputChannel = m.midiOutChannel;
        ti.peak = tr.peak.load();
        ti.inputPeak = tr.inputPeak.load();
        ti.clips = m.clips;
        ti.signal = m.signal;
        if (const FreezeJob* job = freezer_->find(m.id)) ti.freezing = job->progress;
        if (m.frozen) {
            ti.frozen = true;
            ti.frozenClip = m.frozen;
            ti.frozenStale = freezeSource(m) != m.frozenSource;
        }
        const int chain = 1 + tr.inserts().size();
        for (int i = 0; i < m.numSlots() && i < chain; ++i) {
            SlotInfo si;
            si.index = i;
            si.spec = m.slots[static_cast<size_t>(i)];
            si.loadedName = m.loadedNames[static_cast<size_t>(i)];
            si.error = m.slotErrors[static_cast<size_t>(i)];
            si.loading = m.loading[static_cast<size_t>(i)] > 0;
            Slot& slot = i == 0 ? tr.instrument() : tr.insert(i - 1);
            si.bypassedForCpu = slot.bypassedForCpu();
            ti.slots.push_back(si);
        }
        const TrackKindDef* kindDef = kinds_.find(m.kind);
        ti.midiEffectChain = kindDef ? kindDef->midiEffectChain : ti.holdsType("midi");
        ti.midiEffects = midiEffects(m.id);
        if (!ti.midiEffects.empty()) ti.midiEffectChain = true;
        s.tracks.push_back(std::move(ti));
    }
    return s;
}

// ------------------------------------------------------------------ transport

void Session::play() {
    engine_->play();
    notify(SessionEvent::Kind::Transport);
}

void Session::stop() {
    engine_->stop();
    notify(SessionEvent::Kind::Transport);
}

void Session::record(bool on) {
    engine_->record(on);
    notify(SessionEvent::Kind::Transport);
}

namespace {
// Punch, count-in and metronome from a project (absent in older ones: all off).
void applyRecordSettings(Engine& engine, const nlohmann::json& j, double sampleRate) {
    using nlohmann::json;
    const json tr = j.contains("transport") && j["transport"].is_object() ? j["transport"] : json::object();
    const json pj = tr.contains("punch") && tr["punch"].is_object() ? tr["punch"] : json::object();
    engine.setPunch(pj.value("enabled", false),
                    static_cast<int64_t>(std::llround(std::max(0.0, pj.value("inSeconds", 0.0)) * sampleRate)),
                    static_cast<int64_t>(std::llround(std::max(0.0, pj.value("outSeconds", 0.0)) * sampleRate)));
    engine.setCountInBars(tr.value("countInBars", 0));
    engine.setMetronome(tr.value("metronome", false));
}
}  // namespace

bool Session::setPunch(bool enabled, double inSeconds, double outSeconds) {
    if (!(inSeconds >= 0.0) || !std::isfinite(outSeconds) || (enabled && outSeconds <= inSeconds)) return false;
    EditScope editScope(*this, "Punch");
    engine_->setPunch(enabled, static_cast<int64_t>(std::llround(inSeconds * sampleRate_)),
                      static_cast<int64_t>(std::llround(std::max(0.0, outSeconds) * sampleRate_)));
    notify(SessionEvent::Kind::Transport);
    markDirty();
    return true;
}

bool Session::setCountIn(int bars) {
    if (bars < 0 || bars > 8) return false;
    if (bars == engine_->countInBars()) return true;
    engine_->setCountInBars(bars);
    notify(SessionEvent::Kind::Transport);
    markDirty();
    return true;
}

void Session::setMetronome(bool on) {
    if (on == engine_->metronome()) return;
    engine_->setMetronome(on);
    notify(SessionEvent::Kind::Transport);
    markDirty();
}

bool Session::setClick(int output, double levelDb, const std::string& clockId) {
    if (output < 1 || output > 64 || output % 2 == 0 || !std::isfinite(levelDb) || levelDb < -60.0 || levelDb > 12.0) return false;
    if (!clockId.empty() && !findClockModel(clockId)) return false;
    // The first clock is the default, kept as "" so it stays the first whatever it is called.
    const std::string clock = !clocks_.empty() && clocks_.front().id == clockId ? std::string() : clockId;
    if (output == clickOutput_ && levelDb == clickLevelDb_ && clock == clickClock_) return true;
    clickOutput_ = output;
    clickLevelDb_ = levelDb;
    clickClock_ = clock;
    pushClick();
    notify(SessionEvent::Kind::Transport);
    markDirty();
    return true;
}

// The engine knows the metronome's clock by index, which moves as clocks come and go.
void Session::pushClick() {
    int index = 0;
    for (size_t i = 0; i < clocks_.size(); ++i)
        if (clocks_[i].id == clickClock_) index = static_cast<int>(i);
    const auto level = static_cast<float>(std::pow(10.0, clickLevelDb_ / 20.0));
    if (engine_->clickChannel() != clickOutput_ - 1 || engine_->clickLevel() != level || engine_->clickClock() != index)
        engine_->setClick(clickOutput_ - 1, level, index);
}

void Session::clickFromJson(const nlohmann::json& j) {
    using nlohmann::json;
    const json tr = j.contains("transport") && j["transport"].is_object() ? j["transport"] : json::object();
    const json c = tr.contains("click") && tr["click"].is_object() ? tr["click"] : json::object();
    const int output = c.value("output", 1);
    const double db = c.value("levelDb", 0.0);
    clickOutput_ = output >= 1 && output <= 64 && output % 2 == 1 ? output : 1;
    clickLevelDb_ = std::isfinite(db) ? std::clamp(db, -60.0, 12.0) : 0.0;
    clickClock_ = c.value("clock", std::string());
    pushClick();
}

void Session::locateSeconds(double seconds) {
    engine_->locate(static_cast<int64_t>(std::llround(std::max(0.0, seconds) * sampleRate_)));
    notify(SessionEvent::Kind::Transport);
}

void Session::setLoop(bool enabled, double startSeconds, double endSeconds) {
    EditScope editScope(*this, "Loop");
    engine_->setLoop(enabled, static_cast<int64_t>(std::llround(std::max(0.0, startSeconds) * sampleRate_)),
                     static_cast<int64_t>(std::llround(std::max(0.0, endSeconds) * sampleRate_)));
    notify(SessionEvent::Kind::Transport);
    markDirty();
}

// ------------------------------------------------------------------ clocks

std::string Session::addClock(double bpm, int numerator, int denominator, const std::string& wanted) {
    if (static_cast<int>(clocks_.size()) >= Engine::kMaxClocks) return {};
    EditScope editScope(*this, "Add clock");
    std::string id = wanted;
    if (id.empty() || findClockModel(id)) {
        // Clocks are lettered A, B, C ... then C1, C2 ...
        for (char ch = 'A'; ch <= 'Z' && (id.empty() || findClockModel(id)); ++ch) id = std::string(1, ch);
        if (findClockModel(id)) id = newId("C", clockCounter_, [this](const std::string& s) { return findClockModel(s) != nullptr; });
    }
    ClockModel c;
    c.id = id;
    c.bpm = bpm > 0 ? bpm : 120.0;
    c.meter = {std::max(1, numerator), std::max(1, denominator)};
    c.rebuildMap();
    clocks_.push_back(c);
    engine_->addClock(id, Clock(sampleRate_, c.bpm, c.meter));
    applySync();
    pushMap(clocks_.back());
    notify(SessionEvent::Kind::Clocks);
    markDirty();
    return id;
}

bool Session::setTempo(const std::string& clock, double bpm) {
    EditScope editScope(*this, "Tempo");
    ClockModel* c = findClockModel(clock);
    if (!c || bpm <= 0) return false;
    if (externalSource_ && clock == sync_.externalClock) externalSource_->tempoRequested(bpm);
    if (!c->linkedTo.empty()) {
        c->linkedTo.clear();  // setting a tempo frees a linked clock
        engine_->unlink(engineClock(clock));
    }
    c->bpm = bpm;
    pushMap(*c);
    notify(SessionEvent::Kind::Clocks);
    markDirty();
    return true;
}

bool Session::setMeter(const std::string& clock, int numerator, int denominator) {
    EditScope editScope(*this, "Meter");
    ClockModel* c = findClockModel(clock);
    if (!c || numerator <= 0 || denominator <= 0) return false;
    c->meter = {numerator, denominator};
    pushMap(*c);
    notify(SessionEvent::Kind::Clocks);
    markDirty();
    return true;
}

bool Session::link(const std::string& clock, const std::string& parent, double ratio) {
    EditScope editScope(*this, "Link clocks");
    ClockModel* c = findClockModel(clock);
    if (!c || !findClockModel(parent) || clock == parent || ratio <= 0) return false;
    // Refuse cycles here too so the model matches what the engine does.
    for (const ClockModel* p = findClockModel(parent); p; p = p->linkedTo.empty() ? nullptr : findClockModel(p->linkedTo))
        if (p->id == clock) return false;
    c->linkedTo = parent;
    c->ratio = ratio;
    engine_->link(engineClock(clock), engineClock(parent), ratio);
    notify(SessionEvent::Kind::Clocks);
    markDirty();
    return true;
}

bool Session::unlink(const std::string& clock) {
    EditScope editScope(*this, "Unlink clock");
    ClockModel* c = findClockModel(clock);
    if (!c || c->linkedTo.empty()) return false;
    // Keep the tempo it is following right now.
    const double now = engine_->clockBpm(engineClock(clock));
    c->bpm = now > 0 ? now : 120.0;
    if (const ClockModel* p = findClockModel(c->linkedTo); p && !engine_->isPlaying()) c->bpm = p->bpm * c->ratio;
    c->linkedTo.clear();
    c->baseRamp = false;
    c->tempoChanges.clear();
    engine_->unlink(engineClock(clock));
    pushMap(*c);
    notify(SessionEvent::Kind::Clocks);
    markDirty();
    return true;
}

// ------------------------------------------------------------------ tracks

void Session::applyTrackDefaults(Track& t, const TrackKindDef& kind) {
    // An audio input is offered when there is one (or before the device is
    // known, so a project made offline still listens once it opens).
    t.inputLeft.store(kind.audioInput && (numInputs_ > 0 || !devicePrepared_) ? 0 : -1);
    t.inputRight.store(-1);
    t.midiInput.store(kind.midiInput);
    t.monitor.store(static_cast<int>(monitorFromString(kind.monitor)));
    t.gain.store(kind.gain);
    ClipPlayer player = ClipPlayer::Stretch;
    clipPlayerFromString(kind.player, player);
    t.player.store(static_cast<int>(player));
}

std::string Session::uniqueTrackName(const std::string& base) const {
    auto taken = [&](const std::string& s) {
        return std::any_of(tracks_.begin(), tracks_.end(), [&](const TrackModel& t) { return t.name == s; });
    };
    int n = 1;
    while (taken(base + " " + std::to_string(n))) ++n;
    return base + " " + std::to_string(n);
}

std::string Session::addTrack(const std::string& kind, const std::string& name, const std::string& clock) {
    const TrackKindDef* def = kinds_.find(kind);
    if (!def || !kinds_.enabled(kind)) return {};
    // Copied: adding the track's slots can run code that changes the registry.
    const TrackKindDef k = *def;
    return addKindTrack(k, name, clock, nullptr);
}

std::string Session::addKindTrack(const TrackKindDef& kind, const std::string& name, const std::string& clock,
                                  const SignalTrack* signal) {
    EditScope editScope(*this, "Add track");
    std::string clockId = clock;
    if (clockId.empty() && !clocks_.empty()) clockId = clocks_.front().id;
    const int ci = engineClock(clockId);
    if (ci < 0) return {};
    TrackModel m;
    m.id = newId("t", trackCounter_, [this](const std::string& s) { return findModel(s) != nullptr; });
    m.kind = kind.id;
    m.holdsSignal = kind.holdsSignal();
    m.clock = clockId;
    if (m.holdsSignal) m.signal = signal ? *signal : kind.signal;
    m.name = name.empty() ? uniqueTrackName(kind.name) : name;
    auto t = std::make_unique<Track>(m.id, ci);
    applyTrackDefaults(*t, kind);
    const std::string id = m.id;
    tracks_.push_back(std::move(m));
    engine_->addTrack(std::move(t));
    SessionMixer::push(*this, id);  // into the main group
    for (const auto& ss : kind.slots) {
        SlotSpec spec;
        spec.kind = ss.kind;
        spec.name = ss.name;
        spec.path = ss.path;
        spec.code = ss.code;
        spec.pluginId = ss.pluginId;
        // A package's files sit in its folder.
        if (!spec.path.empty() && !kind.folder.empty() && fs::path(spec.path).is_relative())
            spec.path = (fs::path(kind.folder) / spec.path).lexically_normal().string();
        setSlot(id, ss.slot, spec);
    }
    // The instrument is a plugin the track holds, not part of its kind: a
    // note track whose kind names none starts with the default instrument.
    const bool holdsNotes = std::find(kind.holds.begin(), kind.holds.end(), "midi") != kind.holds.end();
    const bool namesInstrument =
        std::any_of(kind.slots.begin(), kind.slots.end(), [](const auto& ss) { return ss.slot == 0; });
    if (holdsNotes && !namesInstrument && !defaultInstrument_.empty()) setSlot(id, 0, defaultInstrument_);
    for (const auto& ss : kind.midiEffects) {
        SlotSpec spec;
        spec.kind = ss.kind;
        spec.name = ss.name;
        spec.path = ss.path;
        spec.code = ss.code;
        spec.pluginId = ss.pluginId;
        if (!spec.path.empty() && !kind.folder.empty() && fs::path(spec.path).is_relative())
            spec.path = (fs::path(kind.folder) / spec.path).lexically_normal().string();
        std::string error;
        addMidiEffect(id, -1, spec, error);
    }
    notify(SessionEvent::Kind::Tracks, id);
    markDirty();
    return id;
}

// ------------------------------------------------------------------ track kinds

bool Session::registerKind(TrackKindDef def, std::string& error) {
    if (!kinds_.add(std::move(def), error)) return false;
    notify(SessionEvent::Kind::Tracks);
    return true;
}

bool Session::unregisterKind(const std::string& id, const std::string& owner) {
    if (!kinds_.remove(id, owner)) return false;
    notify(SessionEvent::Kind::Tracks);
    return true;
}

int Session::loadKindFolder(const std::string& dir, std::vector<std::string>& errors) {
    const int n = kinds_.loadFolder(dir, errors);
    notify(SessionEvent::Kind::Tracks);
    return n;
}

bool Session::setKindEnabled(const std::string& id, bool on) {
    if (!kinds_.setEnabled(id, on)) return false;
    notify(SessionEvent::Kind::Tracks);
    return true;
}

void Session::setDisabledKinds(const std::vector<std::string>& ids) {
    kinds_.setDisabled(ids);
    notify(SessionEvent::Kind::Tracks);
}

std::string Session::addClickTrack(const std::string& clock) {
    EditScope editScope(*this, "Add click track");
    std::string clockId = clock;
    if (clockId.empty() && !clocks_.empty()) clockId = clocks_.front().id;
    const ClockModel* cm = findClockModel(clockId);
    if (!cm) return {};
    TrackModel m;
    m.id = newId("t", trackCounter_, [this](const std::string& s) { return findModel(s) != nullptr; });
    m.kind = "midi";
    m.clock = clockId;
    m.name = "Click " + clockId;
    m.pattern = Pattern::metronome(cm->meter);
    m.hasPattern = true;
    auto t = std::make_unique<Track>(m.id, engineClock(clockId), m.pattern);
    t->gain.store(0.5f);
    t->monitor.store(static_cast<int>(MonitorMode::Off));
    const std::string id = m.id;
    tracks_.push_back(std::move(m));
    engine_->addTrack(std::move(t));
    SessionMixer::push(*this, id);  // into the main group
    setSlot(id, kInstrumentSlot, builtinSpec("click"));
    notify(SessionEvent::Kind::Tracks, id);
    markDirty();
    return id;
}

bool Session::removeTrack(const std::string& id) {
    EditScope editScope(*this, "Remove track");
    const int idx = engineTrack(id);
    if (idx < 0) return false;
    // Nothing may keep listening to a track that is going away.
    auto dropKeys = [&](const std::string& strip, StripModel& m) {
        bool any = false;
        for (auto& k : m.key)
            if (k == id) {
                k.clear();
                any = true;
            }
        if (any) SessionMixer::push(*this, strip);
    };
    for (auto& [tid, m] : mixer_->tracks)
        if (tid != id) dropKeys(tid, m);
    for (auto& b : mixer_->buses) dropKeys(b.id, b.strip);
    engine_->removeTrack(idx);
    tracks_.erase(std::remove_if(tracks_.begin(), tracks_.end(), [&](const TrackModel& m) { return m.id == id; }),
                  tracks_.end());
    takes_.erase(std::remove_if(takes_.begin(), takes_.end(), [&](const Take& t) { return t.trackId == id; }),
                 takes_.end());
    // Modulators that listened to it or followed one of its lanes are switched
    // off, with nothing to hear.
    auto dropSources = [&](const std::string& strip, StripModel& m) {
        bool any = false;
        for (auto& mod : m.modulators)
            if (mod.source == id || mod.source.rfind(id + ":", 0) == 0) {
                mod.source.clear();
                mod.settings["on"] = 0.0f;
                any = true;
            }
        if (any) SessionMixer::push(*this, strip);
    };
    for (auto& [tid, m] : mixer_->tracks)
        if (tid != id) dropSources(tid, m);
    for (auto& b : mixer_->buses) dropSources(b.id, b.strip);
    notify(SessionEvent::Kind::Tracks, id);
    markDirty();
    return true;
}

bool Session::moveTrack(const std::string& id, int newIndex) {
    EditScope editScope(*this, "Move track");
    const int idx = engineTrack(id);
    if (idx < 0 || newIndex < 0 || newIndex >= static_cast<int>(tracks_.size())) return false;
    engine_->moveTrack(idx, newIndex);
    auto it = std::find_if(tracks_.begin(), tracks_.end(), [&](const TrackModel& m) { return m.id == id; });
    TrackModel m = std::move(*it);
    tracks_.erase(it);
    tracks_.insert(tracks_.begin() + newIndex, std::move(m));
    notify(SessionEvent::Kind::Tracks, id);
    markDirty();
    return true;
}

std::string Session::duplicateTrack(const std::string& id, bool withClips) {
    const TrackModel* from = findModel(id);
    if (!from) return {};
    EditScope editScope(*this, "Duplicate track");
    // The copy is written into the project as it stands and the project
    // applied, the way undo puts a removed track back: sounds, their
    // settings, MIDI effects, the mix strip and its automation all come
    // along without each needing its own copying code.
    json j = json::parse(toJson());
    json& tracks = j["tracks"];
    size_t at = 0;
    while (at < tracks.size() && tracks[at].value("id", "") != id) ++at;
    if (at >= tracks.size()) return {};
    json copy = tracks[at];
    const std::string fresh = newId("t", trackCounter_, [this](const std::string& s) { return findModel(s) != nullptr; });
    copy["id"] = fresh;
    // "Bass" becomes "Bass 2", and "Bass 2" becomes "Bass 3".
    std::string base = from->name;
    if (const auto space = base.find_last_of(' '); space != std::string::npos && space + 1 < base.size() &&
                                                    std::all_of(base.begin() + static_cast<long>(space) + 1, base.end(),
                                                                [](unsigned char c) { return std::isdigit(c) != 0; }))
        base.erase(space);
    auto taken = [&](const std::string& name) {
        return std::any_of(tracks_.begin(), tracks_.end(), [&](const TrackModel& t) { return t.name == name; });
    };
    int n = 2;
    while (taken(base + " " + std::to_string(n))) ++n;
    copy["name"] = base + " " + std::to_string(n);
    // A frozen track's copy starts unfrozen, playing its own clips.
    copy.erase("frozen");
    if (!withClips) {
        copy["clips"] = json::array();
    } else if (copy.contains("clips") && copy["clips"].is_array()) {
        std::vector<std::string> given;
        for (auto& c : copy["clips"]) {
            std::string cid;
            do cid = newClipId();
            while (std::find(given.begin(), given.end(), cid) != given.end());
            given.push_back(cid);
            c["id"] = cid;
        }
    }
    tracks.insert(tracks.begin() + static_cast<long>(at) + 1, copy);
    // Armed is not part of a project, so the copy is not armed.
    if (j.contains("mixer") && j["mixer"].contains("tracks") && j["mixer"]["tracks"].contains(id)) {
        const json strip = j["mixer"]["tracks"][id];
        j["mixer"]["tracks"][fresh] = strip;
    }
    applyProjectJson(j.dump());
    return findModel(fresh) ? fresh : std::string();
}

std::string Session::doubleTrack(const std::string& id, int semitones, std::string& error) {
    const TrackModel* from = findModel(id);
    if (!from) {
        error = "no track '" + id + "'";
        return {};
    }
    if (semitones == 0 || semitones < -48 || semitones > 48) {
        error = "a double sits 1 to 48 semitones above or below";
        return {};
    }
    if (!transposesWithSong(id)) {
        error = "only a track that plays notes can be doubled at another pitch";
        return {};
    }
    const std::string name = from->name + (semitones > 0 ? " +" : " ") + std::to_string(semitones);
    EditScope editScope(*this, "Double track");
    const std::string fresh = duplicateTrack(id, true);
    if (fresh.empty()) {
        error = "the track could not be duplicated";
        return {};
    }
    renameTrack(fresh, name);
    std::vector<std::pair<std::string, bool>> clips;  // id, linked
    if (const TrackModel* m = findModel(fresh))
        for (const auto& c : m->clips)
            if (c.type == Clip::Type::Midi) clips.emplace_back(c.id, !c.link.empty());
    for (const auto& [clip, linked] : clips) {
        if (linked) unlinkClips({ClipRef{fresh, clip}});
        transposeClip(fresh, clip, semitones);
    }
    return fresh;
}

int Session::swapTrackClips(const std::string& a, const std::string& b, std::string& error) {
    TrackModel* one = findModel(a);
    TrackModel* two = findModel(b);
    if (!one || !two) {
        error = "no track '" + (one ? b : a) + "'";
        return -1;
    }
    if (a == b) {
        error = "a track cannot trade parts with itself";
        return -1;
    }
    std::string kindA, kindB;
    bool midiA = false, midiB = false;
    for (const auto& t : state().tracks) {
        if (t.id == a) midiA = t.holdsType("midi");
        if (t.id == b) midiB = t.holdsType("midi");
    }
    if (!midiA || !midiB || one->clock != two->clock) {
        error = "both tracks must hold MIDI clips and follow the same clock";
        return -1;
    }
    if (transposesWithSong(a) != transposesWithSong(b)) {
        error = "a drum track and a track that plays notes cannot trade parts";
        return -1;
    }
    for (const TrackModel* m : {one, two})
        for (const auto& c : m->clips)
            if (c.type != Clip::Type::Midi) {
                error = "only tracks with MIDI clips alone can trade parts";
                return -1;
            }
    const int moved = static_cast<int>(one->clips.size() + two->clips.size());
    if (moved == 0) {
        error = "neither track has a clip to trade";
        return -1;
    }
    EditScope editScope(*this, "Trade parts");
    std::swap(one->clips, two->clips);
    clipsChanged(*one);
    clipsChanged(*two);
    return moved;
}

int Session::transposeTrack(const std::string& id, int semitones, std::string& error) {
    const TrackModel* track = findModel(id);
    if (!track) {
        error = "no track '" + id + "'";
        return -1;
    }
    if (semitones == 0 || semitones < -48 || semitones > 48) {
        error = "semitones is 1 to 48 up or down";
        return -1;
    }
    if (!transposesWithSong(id)) {
        error = "only a track that plays notes can be transposed, not a drum or audio track";
        return -1;
    }
    // What to move: each unlinked clip, one clip per link, and (after unlinking) each clip linked to another track's.
    std::vector<std::pair<std::string, bool>> clips;  // id, unlink first
    std::vector<std::string> links;
    for (const auto& c : track->clips) {
        if (c.type != Clip::Type::Midi || c.notes.empty()) continue;
        bool elsewhere = false;
        if (!c.link.empty()) {
            for (const auto& other : tracks_)
                if (other.id != id)
                    for (const auto& oc : other.clips) elsewhere = elsewhere || oc.link == c.link;
            if (!elsewhere) {
                if (std::find(links.begin(), links.end(), c.link) != links.end()) continue;
                links.push_back(c.link);
            }
        }
        clips.emplace_back(c.id, elsewhere);
    }
    if (clips.empty()) {
        error = "the track has no notes to move";
        return -1;
    }
    EditScope editScope(*this, "Transpose track");
    int moved = 0;
    for (const auto& [clip, unlink] : clips) {
        if (unlink) unlinkClips({ClipRef{id, clip}});
        if (transposeClip(id, clip, semitones) >= 0) ++moved;
    }
    return moved;
}

std::vector<std::string> Session::removeEmptyTracks(std::string& error) {
    std::vector<std::string> empty;
    for (const auto& t : tracks_) {
        const bool takes = std::any_of(takes_.begin(), takes_.end(), [&](const Take& take) { return take.trackId == t.id; });
        if (t.clips.empty() && !takes) empty.push_back(t.id);
    }
    if (empty.empty()) {
        error = "every track has a clip";
        return {};
    }
    if (empty.size() == tracks_.size()) {
        error = "every track is empty: nothing would be left";
        return {};
    }
    EditScope editScope(*this, "Remove empty tracks");
    for (const auto& id : empty) removeTrack(id);
    return empty;
}

bool Session::renameTrack(const std::string& id, const std::string& name) {
    EditScope editScope(*this, "Rename track");
    TrackModel* m = findModel(id);
    if (!m || name.empty()) return false;
    m->name = name;
    notify(SessionEvent::Kind::Track, id);
    markDirty();
    return true;
}

bool Session::setTrackClock(const std::string& id, const std::string& clock) {
    EditScope editScope(*this, "Change track clock");
    TrackModel* m = findModel(id);
    const int ci = engineClock(clock);
    if (!m || ci < 0) return false;
    const std::vector<std::string> intact = intactPatterns(*m);
    m->clock = clock;
    renderPatterns(*m, intact);
    engine_->track(engineTrack(id)).setClockIndex(ci);
    pushClips(*m);  // its notes play in the new clock's tuning
    SessionMixer::pushModulationOf(*this, id);  // lanes followed from here play on the new clock
    notify(SessionEvent::Kind::Track, id);
    markDirty();
    return true;
}

#define SIGNALBOX_TRACK_SETTER(fn, label, type, expr) \
    bool Session::fn(const std::string& id, type v) {  \
        const int idx = engineTrack(id);               \
        if (idx < 0) return false;                     \
        EditScope editScope(*this, label);              \
        Track& t = engine_->track(idx);                \
        expr;                                          \
        notify(SessionEvent::Kind::Track, id);         \
        markDirty();                                   \
        return true;                                   \
    }

SIGNALBOX_TRACK_SETTER(setGain, "Volume", float, const float was = t.gain.load(); t.gain.store(std::clamp(v, 0.0f, 4.0f));
                       handMoved(id, "gain", t.gain.load(), was))
SIGNALBOX_TRACK_SETTER(setPan, "Pan", float, const float was = t.pan.load(); t.pan.store(std::clamp(v, -1.0f, 1.0f));
                       handMoved(id, "pan", t.pan.load(), was))
SIGNALBOX_TRACK_SETTER(setMuted, "Mute", bool, const bool was = t.muted.load(); t.muted.store(v);
                       handMoved(id, "mute", v ? 1.0f : 0.0f, was ? 1.0f : 0.0f))
SIGNALBOX_TRACK_SETTER(setSolo, "Solo", bool, t.solo.store(v))
SIGNALBOX_TRACK_SETTER(setMonitor, "Monitoring", MonitorMode, t.monitor.store(static_cast<int>(v)))
SIGNALBOX_TRACK_SETTER(setPlayer, "Clip player", ClipPlayer, t.player.store(static_cast<int>(v)))
#undef SIGNALBOX_TRACK_SETTER

bool Session::setSwing(const std::string& id, double swing, double grid) {
    TrackModel* m = findModel(id);
    if (!m || !(swing >= 0.0 && swing <= Groove::kMaxSwing) || (grid != 0.5 && grid != 0.25)) return false;
    EditScope editScope(*this, "Swing");
    m->groove = {swing, grid};
    pushClips(*m);
    notify(SessionEvent::Kind::Track, id);
    markDirty();
    return true;
}

bool Session::setTrackColour(const std::string& id, int colour) {
    TrackModel* m = findModel(id);
    if (!m || colour < -1 || colour > 5) return false;
    if (m->colourIndex == colour) return true;
    EditScope editScope(*this, "Track colour");
    m->colourIndex = colour;
    notify(SessionEvent::Kind::Track, id);
    markDirty();
    return true;
}

bool Session::setMpeBendRange(const std::string& id, int semitones) {
    TrackModel* m = findModel(id);
    if (!m || semitones < 1 || semitones > 96) return false;
    if (m->mpeBendRange == semitones) return true;
    EditScope editScope(*this, "Bend range");
    m->mpeBendRange = semitones;
    pushClips(*m);
    notify(SessionEvent::Kind::Track, id);
    markDirty();
    return true;
}

bool Session::setArmed(const std::string& id, bool armed) {
    const int idx = engineTrack(id);
    if (idx < 0) return false;
    // A frozen track hears no input, so it would record silence: refuse.
    if (armed)
        if (const TrackModel* m = findModel(id); m && m->frozen) return false;
    engine_->setTrackArmed(idx, armed);
    notify(SessionEvent::Kind::Track, id);
    return true;
}

bool Session::setInput(const std::string& id, int left, int right, bool midi) {
    EditScope editScope(*this, "Change input");
    const int idx = engineTrack(id);
    if (idx < 0) return false;
    Track& t = engine_->track(idx);
    t.inputLeft.store(left < 0 ? -1 : left);
    t.inputRight.store(left < 0 || right < 0 ? -1 : right);
    t.midiInput.store(midi);
    notify(SessionEvent::Kind::Track, id);
    markDirty();
    return true;
}

// ------------------------------------------------------------------ slots

bool Session::setSlot(const std::string& trackId, int slot, const SlotSpec& spec) {
    EditScope editScope(*this, "Change slot");
    TrackModel* m = findModel(trackId);
    if (!m || slot < 0 || slot >= kMaxSlots) return false;
    if (slot >= m->numSlots() || m->slotIds[static_cast<size_t>(slot)] == 0)
        fitTrackSlots(*m, std::max(slot + 1, m->numSlots()));
    const auto s = static_cast<size_t>(slot);
    // A drum rack given a new kit stays loaded, so sounds ringing go on.
    if (spec.kind == "drums" && m->slots[s].kind == "drums" && m->processors[s] &&
        applyDrumSlot(m->processors[s], spec, padEffectLoader(sampleRate_, maxBlock_))) {
        m->slots[s] = spec;
        m->slotErrors[s].clear();
        m->loadedNames[s] = m->processors[s]->name();
        markDirty();
        onSlotInstalled(trackId, slot, m->processors[s]);
        notify(SessionEvent::Kind::Slot, trackId, slot);
        return true;
    }
    // A rack changing shape stays loaded: only its new devices load.
    if (spec.kind == "rack" && m->slots[s].kind == "rack" && m->processors[s]) {
        std::string why;
        if (reconcileRack(m->processors[s], spec, why)) {
            m->slots[s] = spec;
            m->slotErrors[s].clear();
            markDirty();
            onSlotInstalled(trackId, slot, m->processors[s]);
            notify(SessionEvent::Kind::Slot, trackId, slot);
            return true;
        }
    }
    m->slots[s] = spec;
    m->slotErrors[s].clear();
    if (isLiveModule(spec.kind) && !spec.path.empty()) m->fileTimes[s] = fileTime(spec.path);
    markDirty();
    if (spec.empty()) {
        installSlot(*m, slot, nullptr);
        return true;
    }
    if (adoptPreload_) {
        auto pre = preload_.processors.find(trackId + "#" + std::to_string(slot));
        if (pre != preload_.processors.end() && pre->second.second && sameSource(pre->second.first, spec)) {
            auto p = std::move(pre->second.second);
            preload_.processors.erase(pre);
            int target = slot;
            if (slot != kInstrumentSlot && p->isInstrument()) {  // as for a background load
                m->slots[static_cast<size_t>(kInstrumentSlot)] = m->slots[s];
                m->slots[s] = {};
                installSlot(*m, slot, nullptr);
                target = kInstrumentSlot;
            }
            installSlot(*m, target, std::move(p));
            return true;
        }
    }
    auto it = loaders_.find(spec.kind);
    if (it == loaders_.end()) {
        m->slotErrors[s] = "nothing can load slot kind '" + spec.kind + "'";
        notify(SessionEvent::Kind::Error, trackId, slot, m->slotErrors[s]);
        return false;
    }
    if (it->second.onMessageThread) {
        SlotLoadResult r;
        try {
            r = it->second.loader(spec, sampleRate_, maxBlock_);
        } catch (const std::exception& e) {
            r.error = e.what();
        }
        if (!r.processor) {
            m->slotErrors[s] = r.error.empty() ? "could not load" : r.error;
            notify(SessionEvent::Kind::Error, trackId, slot, m->slotErrors[s]);
            return false;
        }
        installSlot(*m, slot, std::move(r.processor));
        return true;
    }
    auto job = std::make_unique<LoadJob>();
    job->generation = generation_;
    job->trackId = trackId;
    job->slot = slot;
    job->slotId = m->slotIds[s];
    job->spec = spec;
    job->loader = it->second.loader;
    job->sampleRate = sampleRate_;
    job->maxBlock = maxBlock_;
    ++m->loading[s];
    {
        std::lock_guard<std::mutex> lock(jobMutex_);
        jobs_.push_back(std::move(job));
    }
    jobCv_.notify_one();
    notify(SessionEvent::Kind::Slot, trackId, slot);
    return true;
}

void Session::installSlot(TrackModel& m, int slot, std::unique_ptr<Processor> p) {
    const int idx = engineTrack(m.id);
    if (idx < 0) return;
    const auto s = static_cast<size_t>(slot);
    if (p && p->isMidiEffect()) {
        // A MIDI effect chosen for an audio slot goes to the end of the MIDI
        // effect chain instead, as an instrument chosen for an insert goes to
        // the instrument slot.
        TrackModel::MidiFx fx;
        fx.uid = ++midiFxCounter_;
        fx.spec = m.slots[s];
        m.slots[s] = {};
        const std::string trackId = m.id;
        m.midiFx.push_back(fx);
        engine_->track(idx).midiEffects().insert(static_cast<int>(m.midiFx.size()) - 1, nullptr);
        installMidiFx(m, fx.uid, std::move(p), {});
        TrackModel* again = findModel(trackId);
        if (again) installSlot(*again, slot, nullptr);
        return;
    }
    Track& t = engine_->track(idx);
    Slot& target = slot == kInstrumentSlot ? t.instrument() : t.insert(slot - 1);
    // Live-coded modules get a CPU budget; a module that blows it is bypassed
    // instead of taking the whole engine down.
    target.setCpuBudget(isLiveModule(m.slots[s].kind) ? 0.5 : 0.0);
    if (p && !m.slots[s].state.empty()) p->loadState(m.slots[s].state);
    Processor* raw = p.get();
    const std::string name = p ? p->name() : "";
    // Fade only when replacing something that is already sounding.
    const double fadeMs = m.processors[s] ? 30.0 : 0.0;
    onSlotInstalled(m.id, slot, raw);
    if (!target.requestSwap(std::move(p), fadeMs)) {
        m.slotErrors[s] = "too many changes waiting; try again";
        m.processors[s] = nullptr;
        notify(SessionEvent::Kind::Error, m.id, slot, m.slotErrors[s]);
        return;
    }
    m.processors[s] = raw;
    m.loadedNames[s] = name;
    m.slotErrors[s].clear();
    notify(SessionEvent::Kind::Slot, m.id, slot);
}

Processor* Session::slotProcessor(const std::string& trackId, int slot) const {
    const TrackModel* m = findModel(trackId);
    if (!m || slot < 0 || slot >= m->numSlots()) return nullptr;
    return m->processors[static_cast<size_t>(slot)];
}

void Session::fitTrackSlots(TrackModel& m, int n) {
    n = std::clamp(n, 1, kMaxSlots);
    m.fitSlots(static_cast<size_t>(n));
    for (auto& id : m.slotIds)
        if (id == 0) id = ++slotIdCounter_;
    if (const int idx = engineTrack(m.id); idx >= 0) engine_->track(idx).inserts().resize(n - 1);
    mixer_->tracks[m.id].fit(static_cast<size_t>(n));
}

// ------------------------------------------------------------------ clips

int Session::midiPort(const std::string& device) {
    if (device.empty()) return -1;
    for (size_t i = 0; i < midiPorts_.size(); ++i)
        if (midiPorts_[i] == device) return static_cast<int>(i);
    midiPorts_.push_back(device);
    return static_cast<int>(midiPorts_.size()) - 1;
}

void Session::pushMidiOut(const TrackModel& m, Track& t) {
    t.midiOutChannel.store(m.midiOutChannel);
    t.midiOut.store(midiPort(m.midiOut));
}

std::string Session::midiOutputName(int port) const {
    return port >= 0 && port < static_cast<int>(midiPorts_.size()) ? midiPorts_[static_cast<size_t>(port)] : std::string();
}

std::vector<std::string> Session::midiOutputsInUse() const {
    std::vector<std::string> out;
    for (const auto& m : tracks_)
        if (!m.midiOut.empty() && std::find(out.begin(), out.end(), m.midiOut) == out.end()) out.push_back(m.midiOut);
    return out;
}

bool Session::setMidiOutput(const std::string& id, const std::string& device, int channel) {
    TrackModel* m = findModel(id);
    const int idx = engineTrack(id);
    if (!m || idx < 0 || channel < 0 || channel > 16) return false;
    if (m->midiOut == device && m->midiOutChannel == channel) return true;
    EditScope editScope(*this, "MIDI output");
    m->midiOut = device;
    m->midiOutChannel = channel;
    pushMidiOut(*m, engine_->track(idx));
    notify(SessionEvent::Kind::Track, id);
    markDirty();
    return true;
}

void Session::pushClips(TrackModel& m) {
    const int idx = engineTrack(m.id);
    if (idx < 0) return;
    checkPatterns(m);
    syncLinks(m);
    // A frozen track plays its render; its own clips wait in the model.
    engine_->track(idx).frozen.store(m.frozen.has_value());
    engine_->track(idx).mpeBendRange.store(m.mpeBendRange);
    // A crossfade lasts only while the next clip on the lane starts where
    // its clip ends: once an edit parts them, it is gone.
    for (auto& c : m.clips) {
        if (c.crossfade <= 0.0) continue;
        const double end = clipEndQuarter(m, c);
        bool met = false;
        for (const auto& o : m.clips)
            met = met || (o.id != c.id && o.lane == c.lane && o.type == Clip::Type::Audio && !o.muted && std::fabs(o.start - end) < 1e-6);
        if (!met || c.stretch || c.muted) c.crossfade = 0.0;
    }
    const ClockModel* clock = findClockModel(m.clock);
    engine_->setTrackClips(idx, m.frozen ? std::vector<Clip>{*m.frozen} : m.clips, m.frozen ? Groove{} : m.groove,
                           clock && !m.frozen ? &clock->tuning : nullptr);
}

std::string Session::addMidiClip(const std::string& trackId, double start, double length,
                                 const std::vector<ClipNote>& notes) {
    EditScope editScope(*this, "Add clip");
    TrackModel* m = findModel(trackId);
    if (!m || length <= 0) return {};
    Clip c;
    c.type = Clip::Type::Midi;
    c.id = newClipId();
    c.name = m->name;
    c.start = std::max(0.0, start);
    c.length = length;
    c.notes = notes;
    m->clips.push_back(c);
    keepLaneClear(*m, c.id);
    pushClips(*m);
    notify(SessionEvent::Kind::Clips, trackId);
    markDirty();
    return c.id;
}

std::string Session::addAudioClip(const std::string& trackId, const std::string& file, double start,
                                  std::string& error) {
    EditScope editScope(*this, "Add audio clip");
    TrackModel* m = findModel(trackId);
    if (!m) {
        error = "no track '" + trackId + "'";
        return {};
    }
    auto audio = std::make_shared<AudioData>();
    if (!readWav(file, *audio, error)) return {};
    Clip c;
    c.type = Clip::Type::Audio;
    c.id = newClipId();
    c.name = fs::path(file).stem().string();
    c.start = std::max(0.0, start);
    c.file = fs::absolute(file).string();
    audioCache_[c.file] = audio;
    c.sourceFrames = static_cast<int64_t>(audio->numFrames());
    c.audio = std::move(audio);
    followTempoIfVarispeed(*m, c);
    m->clips.push_back(c);
    keepLaneClear(*m, c.id);
    pushClips(*m);
    notify(SessionEvent::Kind::Clips, trackId);
    markDirty();
    return c.id;
}

namespace {
Clip* findClip(std::vector<Clip>& clips, const std::string& id) {
    for (auto& c : clips)
        if (c.id == id) return &c;
    return nullptr;
}
}  // namespace

bool Session::setClipNotes(const std::string& trackId, const std::string& clipId, const std::vector<ClipNote>& notes) {
    EditScope editScope(*this, "Edit notes");
    TrackModel* m = findModel(trackId);
    Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c || c->type != Clip::Type::Midi) return false;
    c->notes = notes;
    for (auto& n : c->notes) tidyExpression(n.expression);
    pushClips(*m);
    notify(SessionEvent::Kind::Clips, trackId);
    markDirty();
    return true;
}

int Session::quantizeClip(const std::string& trackId, const std::string& clipId, QuantizeOptions options,
                          const std::vector<int>& which) {
    TrackModel* m = findModel(trackId);
    Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c || c->type != Clip::Type::Midi || !(options.grid > 0.0) || !std::isfinite(options.grid)) return -1;
    // A note at content quarter n sounds at clip.start + n - clip.offset.
    options.origin = c->offset - c->start;
    auto notes = c->notes;
    const int changed = quantizeNotes(notes, options, which);
    if (changed == 0) return 0;  // nothing moved: no undo step
    EditScope editScope(*this, "Quantize");
    c->notes = std::move(notes);
    pushClips(*m);
    notify(SessionEvent::Kind::Clips, trackId);
    markDirty();
    return changed;
}

int Session::editClipNotes(const std::string& trackId, const std::string& clipId, const char* undoName,
                           const std::function<int(std::vector<ClipNote>&)>& edit) {
    TrackModel* m = findModel(trackId);
    Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c || c->type != Clip::Type::Midi) return -1;
    auto notes = c->notes;
    const int changed = edit(notes);
    if (changed <= 0) return changed;  // nothing changed: no undo step
    EditScope editScope(*this, undoName);
    c->notes = std::move(notes);
    pushClips(*m);
    notify(SessionEvent::Kind::Clips, trackId);
    markDirty();
    return changed;
}

int Session::legatoClip(const std::string& trackId, const std::string& clipId, const std::vector<int>& which) {
    return editClipNotes(trackId, clipId, "Legato", [&](std::vector<ClipNote>& notes) { return legatoNotes(notes, which); });
}

int Session::humanizeClip(const std::string& trackId, const std::string& clipId, double timing, float velocity, uint32_t seed,
                          const std::vector<int>& which) {
    if (!std::isfinite(timing) || !std::isfinite(velocity) || timing < 0.0 || velocity < 0.0f) return -1;
    return editClipNotes(trackId, clipId, "Humanize",
                         [&](std::vector<ClipNote>& notes) { return humanizeNotes(notes, which, timing, velocity, seed); });
}

int Session::transposeClip(const std::string& trackId, const std::string& clipId, int steps, bool inKey, const std::vector<int>& which) {
    TrackModel* m = findModel(trackId);
    const Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c || c->type != Clip::Type::Midi) return -1;
    int root = 0;
    uint16_t mask = 0;
    if (inKey) {
        const ClockModel* clock = findClockModel(m->clock);
        if (!clock) return -1;
        int keyRoot = clock->keyRoot;
        const std::string* scale = &clock->keyScale;
        for (const auto& k : clock->keyChanges)
            if (k.quarter <= c->start + 1e-9) {
                keyRoot = k.root;
                scale = &k.scale;
            }
        const ScaleDef* def = scale->empty() ? nullptr : findScale(*scale);
        if (!def) return -1;
        root = keyRoot;
        mask = def->mask;
    }
    return editClipNotes(trackId, clipId, "Transpose",
                         [&](std::vector<ClipNote>& notes) { return transposeNotes(notes, which, steps, root, mask); });
}

int Session::echoClip(const std::string& trackId, const std::string& clipId, double step, int repeats, double decay,
                      const std::vector<int>& which) {
    TrackModel* m = findModel(trackId);
    const Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c || c->type != Clip::Type::Midi) return -1;
    const double end = c->loopLength > 0 ? c->loopLength : c->offset + c->length;
    return editClipNotes(trackId, clipId, "Echo", [&](std::vector<ClipNote>& notes) { return echoNotes(notes, which, step, repeats, decay, end); });
}

int Session::harmonizeClip(const std::string& trackId, const std::string& clipId, int steps, bool inKey, const std::vector<int>& which) {
    TrackModel* m = findModel(trackId);
    const Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c || c->type != Clip::Type::Midi) return -1;
    int root = 0;
    uint16_t mask = 0;
    if (inKey) {
        const ClockModel* clock = findClockModel(m->clock);
        if (!clock) return -1;
        int keyRoot = clock->keyRoot;
        const std::string* scale = &clock->keyScale;
        for (const auto& k : clock->keyChanges)
            if (k.quarter <= c->start + 1e-9) {
                keyRoot = k.root;
                scale = &k.scale;
            }
        const ScaleDef* def = scale->empty() ? nullptr : findScale(*scale);
        if (!def) return -1;
        root = keyRoot;
        mask = def->mask;
    }
    return editClipNotes(trackId, clipId, "Add harmony",
                         [&](std::vector<ClipNote>& notes) { return harmonizeNotes(notes, which, steps, root, mask); });
}

int Session::mirrorClip(const std::string& trackId, const std::string& clipId, NoteMirror axis, const std::vector<int>& which) {
    return editClipNotes(trackId, clipId, axis == NoteMirror::Pitch ? "Invert" : "Reverse",
                         [&](std::vector<ClipNote>& notes) { return mirrorNotes(notes, which, axis); });
}

int Session::divideClipNotes(const std::string& trackId, const std::string& clipId, int parts, const std::vector<int>& which) {
    if (parts < 2 || parts > 64) return -1;
    return editClipNotes(trackId, clipId, "Divide notes",
                         [&](std::vector<ClipNote>& notes) { return divideNotes(notes, which, parts); });
}

int Session::setClipNoteLengths(const std::string& trackId, const std::string& clipId, double scale, double fixed,
                                const std::vector<int>& which) {
    if (!std::isfinite(scale) || !std::isfinite(fixed) || fixed < 0.0 || (!(fixed > 0.0) && !(scale > 0.0))) return -1;
    return editClipNotes(trackId, clipId, "Note lengths",
                         [&](std::vector<ClipNote>& notes) { return changeNoteLengths(notes, which, scale, fixed); });
}

int Session::joinClipNotes(const std::string& trackId, const std::string& clipId, const std::vector<int>& which) {
    return editClipNotes(trackId, clipId, "Join notes", [&](std::vector<ClipNote>& notes) { return joinNotes(notes, which); });
}

int Session::keepClipNoteLine(const std::string& trackId, const std::string& clipId, NoteLine line, const std::vector<int>& which) {
    return editClipNotes(trackId, clipId, line == NoteLine::Top ? "Keep the top line" : "Keep the bottom line",
                         [&](std::vector<ClipNote>& notes) { return keepNoteLine(notes, which, line); });
}

int Session::rotateClipNotes(const std::string& trackId, const std::string& clipId, double by, const std::vector<int>& which) {
    TrackModel* m = findModel(trackId);
    const Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c || c->type != Clip::Type::Midi) return -1;
    const double span = c->loopLength > 0 ? c->loopLength : c->offset + c->length;
    return editClipNotes(trackId, clipId, "Rotate", [&](std::vector<ClipNote>& notes) { return rotateNotes(notes, which, by, span); });
}

int Session::foldClipNotes(const std::string& trackId, const std::string& clipId, int low, int high, const std::vector<int>& which) {
    if (low < 0 || high > 127 || high - low < 11) return -1;
    return editClipNotes(trackId, clipId, "Fit into a range", [&](std::vector<ClipNote>& notes) { return foldNotes(notes, which, low, high); });
}

int Session::thinClipNotes(const std::string& trackId, const std::string& clipId, NoteThin keep, const std::vector<int>& which) {
    const TrackModel* m = findModel(trackId);
    const bool bars = keep == NoteThin::OddBars || keep == NoteThin::EvenBars;
    double offset = 0.0, bar = 4.0;
    if (m)
        for (const auto& c : m->clips)
            if (c.id == clipId) {
                // Beats are the clock's; bars are counted from where the clip starts.
                offset = bars ? -c.offset : c.start - c.offset;
                const ClockModel* clock = findClockModel(m->clock);
                if (clock && clock->map) bar = clock->map->meterAt(c.start).quartersPerBar();
            }
    return editClipNotes(trackId, clipId, "Thin out", [&](std::vector<ClipNote>& notes) { return thinNotes(notes, which, keep, offset, bar); });
}

int Session::fitClipToChords(const std::string& trackId, const std::string& clipId, const std::vector<int>& which) {
    const TrackModel* m = findModel(trackId);
    const ClockModel* clock = m ? findClockModel(m->clock) : nullptr;
    if (!clock || clock->chords.empty()) return -1;
    double offset = 0.0;
    for (const auto& c : m->clips)
        if (c.id == clipId) offset = c.start - c.offset;
    const std::vector<ChordPoint> chords = clock->chords;
    return editClipNotes(trackId, clipId, "Fit to the chords",
                         [&](std::vector<ClipNote>& notes) { return fitNotesToChords(notes, which, chords, offset); });
}

bool Session::fitPartsToChords(const std::string& clockId, double from, double to, int& clips, int& notes, std::string& error) {
    clips = notes = 0;
    const ClockModel* clock = findClockModel(clockId);
    if (!clock) {
        error = "no clock '" + clockId + "'";
        return false;
    }
    if (clock->chords.empty()) {
        error = "the clock has no chords: write some on the chord lane or with clocks.writeChords";
        return false;
    }
    const bool all = !(to > from);
    const std::vector<ChordPoint> chords = clock->chords;
    // The clips whose notes would move, one per link.
    std::vector<std::pair<std::string, std::string>> todo;  // track, clip
    std::vector<std::string> links;
    for (const auto& t : tracks_) {
        if (t.clock != clockId || !transposesWithSong(t.id)) continue;
        for (const auto& c : t.clips) {
            if (c.type != Clip::Type::Midi || c.notes.empty()) continue;
            if (!all && (c.start >= to - 1e-9 || c.start + c.length <= from + 1e-9)) continue;
            if (!c.link.empty() && std::find(links.begin(), links.end(), c.link) != links.end()) continue;
            std::vector<ClipNote> trial = c.notes;
            if (fitNotesToChords(trial, {}, chords, c.start - c.offset) <= 0) continue;
            if (!c.link.empty()) links.push_back(c.link);
            todo.emplace_back(t.id, c.id);
        }
    }
    if (todo.empty()) return true;
    EditScope editScope(*this, "Fit the parts to the chords");
    for (const auto& [track, clip] : todo) {
        const int moved = fitClipToChords(track, clip);
        if (moved > 0) ++clips, notes += moved;
    }
    return true;
}

int Session::turnClipChords(const std::string& trackId, const std::string& clipId, ChordTurn turn, const std::vector<int>& which) {
    return editClipNotes(trackId, clipId, "Chord inversion", [&](std::vector<ClipNote>& notes) { return turnChords(notes, which, turn); });
}

int Session::arpeggiateClip(const std::string& trackId, const std::string& clipId, double step, ArpOrder order, const std::vector<int>& which) {
    return editClipNotes(trackId, clipId, "Arpeggiate", [&](std::vector<ClipNote>& notes) { return arpeggiateNotes(notes, which, step, order); });
}

int Session::changeClipVelocities(const std::string& trackId, const std::string& clipId, const VelocityChange& change,
                                  const std::vector<int>& which) {
    VelocityChange fitted = change;
    if (change.accent > 0.0) {
        // Beats and bars are the clock's, so the notes' zero is placed on it; a negative step means a bar.
        if (const TrackModel* m = findModel(trackId)) {
            for (const auto& c : m->clips)
                if (c.id == clipId) fitted.accentOffset = c.start - c.offset;
            if (change.accentEvery < 0.0)
                for (const auto& info : state().clocks)
                    if (info.id == m->clock) fitted.accentEvery = Meter{info.numerator, info.denominator}.quartersPerBar();
        }
        if (fitted.accentEvery < 0.0) fitted.accentEvery = 4.0;
    }
    return editClipNotes(trackId, clipId, "Velocity",
                         [&](std::vector<ClipNote>& notes) { return changeNoteVelocities(notes, which, fitted); });
}

int Session::scaleClipNotes(const std::string& trackId, const std::string& clipId, double factor, const std::vector<int>& which) {
    TrackModel* m = findModel(trackId);
    Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c || c->type != Clip::Type::Midi || !std::isfinite(factor) || factor < 1.0 / 16.0 || factor > 16.0) return -1;
    auto notes = c->notes;
    const int changed = scaleNoteTimes(notes, which, factor);
    if (changed <= 0) return changed;  // nothing changed: no undo step
    EditScope editScope(*this, "Change speed");
    c->notes = std::move(notes);
    if (which.empty()) {
        for (auto& k : c->controls) k.quarter *= factor;
        c->length = std::max(c->length * factor, 1.0 / 64.0);
        c->loopLength *= factor;
        c->offset *= factor;
    } else {
        // Chosen notes that now pass the end: the clip grows to the next whole quarter that holds them.
        double end = 0.0;
        for (const auto& n : c->notes) end = std::max(end, n.start + n.length);
        if (c->loopLength <= 0.0 && end > c->length + 1e-9) c->length = std::ceil(end - 1e-9);
    }
    keepLaneClear(*m, clipId);
    clipsChanged(*m);
    return changed;
}

int Session::doubleClip(const std::string& trackId, const std::string& clipId) {
    TrackModel* m = findModel(trackId);
    Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c || c->type != Clip::Type::Midi || !c->pattern.empty()) return -1;
    const bool loops = c->loopLength > 0.0;
    const double from = loops ? 0.0 : c->offset;
    const double span = loops ? c->loopLength : c->length;
    if (!(span > 0.0) || span * 2.0 > 4096.0) return -1;
    EditScope editScope(*this, "Double clip");
    int added = 0;
    const size_t notes = c->notes.size(), controls = c->controls.size();
    for (size_t i = 0; i < notes; ++i) {
        ClipNote n = c->notes[i];
        if (n.start < from - 1e-9 || n.start >= from + span - 1e-9) continue;
        n.length = std::min(n.length, from + span - n.start);  // what the clip let sound
        n.start += span;
        c->notes.push_back(n);
        ++added;
    }
    for (size_t i = 0; i < controls; ++i) {
        ClipControl k = c->controls[i];
        if (k.quarter < from - 1e-9 || k.quarter >= from + span - 1e-9) continue;
        k.quarter += span;
        c->controls.push_back(k);
    }
    std::stable_sort(c->notes.begin(), c->notes.end(), [](const ClipNote& a, const ClipNote& b) { return a.start < b.start; });
    std::stable_sort(c->controls.begin(), c->controls.end(), [](const ClipControl& a, const ClipControl& b) { return a.quarter < b.quarter; });
    if (loops) {
        // The loop is twice as long; a clip that showed exactly one pass of it shows the longer one.
        if (std::fabs(c->length - span) < 1e-9) c->length = span * 2.0;
        c->loopLength = span * 2.0;
    } else {
        c->length = span * 2.0;
    }
    keepLaneClear(*m, clipId);
    clipsChanged(*m);
    return added;
}

int Session::strumClip(const std::string& trackId, const std::string& clipId, double step, bool down, const std::vector<int>& which) {
    TrackModel* m = findModel(trackId);
    Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c || c->type != Clip::Type::Midi || !(step > 0.0) || !std::isfinite(step)) return -1;
    auto notes = c->notes;
    const int changed = strumNotes(notes, which, step, down);
    if (changed == 0) return 0;  // no chords: no undo step
    EditScope editScope(*this, "Strum");
    c->notes = std::move(notes);
    pushClips(*m);
    notify(SessionEvent::Kind::Clips, trackId);
    markDirty();
    return changed;
}

int Session::glideClip(const std::string& trackId, const std::string& clipId, double glide, const std::vector<int>& which) {
    TrackModel* m = findModel(trackId);
    Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c || c->type != Clip::Type::Midi || !std::isfinite(glide)) return -1;
    auto notes = c->notes;
    const int changed = glideNotes(notes, which, glide);
    if (changed == 0) return 0;  // nothing to join: no undo step
    EditScope editScope(*this, "Glide");
    c->notes = std::move(notes);
    pushClips(*m);
    notify(SessionEvent::Kind::Clips, trackId);
    markDirty();
    return changed;
}

bool Session::setClipControls(const std::string& trackId, const std::string& clipId,
                              std::vector<ClipControl> controls) {
    TrackModel* m = findModel(trackId);
    Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c || c->type != Clip::Type::Midi) return false;
    for (const auto& k : controls)
        if (!(k.cc >= 0 && k.cc <= ClipControl::kPressure) || !std::isfinite(k.quarter) || !std::isfinite(k.value))
            return false;
    EditScope editScope(*this, "Edit controllers");  // after the checks: a refusal leaves no undo step
    for (auto& k : controls) k.value = std::clamp(k.value, 0.0f, 1.0f);
    std::stable_sort(controls.begin(), controls.end(),
                     [](const ClipControl& a, const ClipControl& b) { return a.quarter < b.quarter; });
    c->controls = std::move(controls);
    pushClips(*m);
    notify(SessionEvent::Kind::Clips, trackId);
    markDirty();
    return true;
}

bool Session::moveClip(const std::string& trackId, const std::string& clipId, double start) {
    return moveClip(trackId, clipId, start, true);
}

bool Session::moveClip(const std::string& trackId, const std::string& clipId, double start, bool withAutomation) {
    EditScope editScope(*this, "Move clip");
    TrackModel* m = findModel(trackId);
    Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c || !std::isfinite(start) || start > 1e7) return false;
    const double from = c->start, to = clipEnd(trackId, clipId);
    c->start = std::max(0.0, start);
    keepLaneClear(*m, clipId);
    c = findClip(m->clips, clipId);
    if (withAutomation && automationFollowsClips() && c->start != from)
        shiftAutomation(trackId, from, to, c->start - from, false);
    pushClips(*m);
    notify(SessionEvent::Kind::Clips, trackId);
    markDirty();
    return true;
}

bool Session::setClipLength(const std::string& trackId, const std::string& clipId, double length) {
    EditScope editScope(*this, "Clip length");
    TrackModel* m = findModel(trackId);
    Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c || !(length > 0) || length > 1e6) return false;
    if (!c->inQuarters()) {
        if (!c->audio) return false;
        const int64_t frames = audioFramesBetween(*m, *c, c->start, c->start + length);
        const auto avail = static_cast<int64_t>(c->audio->numFrames()) - c->sourceOffset;
        c->sourceFrames = std::clamp<int64_t>(frames, 1, avail);
    } else {
        c->length = length;
    }
    keepLaneClear(*m, clipId);
    pushClips(*m);
    notify(SessionEvent::Kind::Clips, trackId);
    markDirty();
    return true;
}

bool Session::removeClip(const std::string& trackId, const std::string& clipId) {
    EditScope editScope(*this, "Delete clip");
    TrackModel* m = findModel(trackId);
    if (!m) return false;
    const auto before = m->clips.size();
    m->clips.erase(std::remove_if(m->clips.begin(), m->clips.end(), [&](const Clip& c) { return c.id == clipId; }),
                   m->clips.end());
    if (m->clips.size() == before) return false;
    pushClips(*m);
    notify(SessionEvent::Kind::Clips, trackId);
    markDirty();
    return true;
}

std::string Session::newClipId() {
    return newId("c", clipCounter_, [this](const std::string& s) {
        for (const auto& t : tracks_)
            for (const auto& cl : t.clips)
                if (cl.id == s) return true;
        return false;
    });
}

void Session::clipsChanged(TrackModel& m) {
    pushClips(m);
    notify(SessionEvent::Kind::Clips, m.id);
    markDirty();
}

double Session::clipEndQuarter(const TrackModel& m, const Clip& c) const {
    if (c.inQuarters() || !c.audio) return c.start + c.length;
    const double secs = static_cast<double>(c.sourceFrames) / c.audio->sampleRate;
    return quarterAt(m.clock, secondsAt(m.clock, c.start) + secs);
}

int64_t Session::audioFramesBetween(const TrackModel& m, const Clip& c, double from, double to) const {
    const double secs = secondsAt(m.clock, to) - secondsAt(m.clock, from);
    return static_cast<int64_t>(std::llround(secs * (c.audio ? c.audio->sampleRate : 48000.0)));
}

double Session::clipEnd(const std::string& trackId, const std::string& clipId) const {
    const TrackModel* m = findModel(trackId);
    if (!m) return 0.0;
    for (const auto& c : m->clips)
        if (c.id == clipId) return clipEndQuarter(*m, c);
    return 0.0;
}

bool Session::trimClip(const std::string& trackId, const std::string& clipId, double start, double end) {
    EditScope editScope(*this, "Trim clip");
    TrackModel* m = findModel(trackId);
    Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c) return false;
    start = std::max(0.0, start);
    // A start dragged earlier stops at the clip before it on the lane.
    if (start < c->start) start = std::max(start, std::min(c->start, laneFloor(*m, *c, c->start)));
    if (end - start < 1.0 / 64.0) return false;
    if (c->inQuarters()) {
        c->offset += start - c->start;
        c->start = start;
        c->length = end - start;
        if (c->stretch) {
            const double len = secondsAt(m->clock, end) - secondsAt(m->clock, start);
            c->fadeIn = std::min(c->fadeIn, len);
            c->fadeOut = std::min(c->fadeOut, len - c->fadeIn);
        }
    } else {
        if (!c->audio) return false;
        const auto total = static_cast<int64_t>(c->audio->numFrames());
        // Content stays put in time: frame f of the source plays at the same
        // moment before and after the trim.
        const int64_t shift = audioFramesBetween(*m, *c, c->start, start);
        const int64_t newOffset = std::clamp<int64_t>(c->sourceOffset + shift, 0, total - 1);
        const double newStart = c->start + (newOffset == c->sourceOffset + shift
                                                ? start - c->start
                                                : quarterAt(m->clock, secondsAt(m->clock, c->start) +
                                                                          static_cast<double>(newOffset - c->sourceOffset) /
                                                                              c->audio->sampleRate) -
                                                      c->start);
        const int64_t endFrame = c->sourceOffset + audioFramesBetween(*m, *c, c->start, end);
        const int64_t newFrames = std::min(endFrame, total) - newOffset;
        if (newFrames <= 0) return false;
        c->sourceOffset = newOffset;
        c->sourceFrames = newFrames;
        c->start = newStart;
        const double len = static_cast<double>(newFrames) / c->audio->sampleRate;
        c->fadeIn = std::min(c->fadeIn, len);
        c->fadeOut = std::min(c->fadeOut, len - c->fadeIn);
    }
    keepLaneClear(*m, clipId);
    clipsChanged(*m);
    return true;
}

std::string Session::splitClip(const std::string& trackId, const std::string& clipId, double at) {
    EditScope editScope(*this, "Split clip");
    TrackModel* m = findModel(trackId);
    Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c) return {};
    const double end = clipEndQuarter(*m, *c);
    if (at <= c->start + 1e-6 || at >= end - 1e-6) return {};
    Clip right = *c;
    right.id = newClipId();
    right.start = at;
    if (c->inQuarters()) {
        right.offset = c->offset + (at - c->start);
        right.length = end - at;
        c->length = at - c->start;
        if (c->stretch) {
            right.fadeIn = 0.0;
            c->fadeOut = 0.0;
        }
    } else {
        const int64_t leftFrames = audioFramesBetween(*m, *c, c->start, at);
        if (leftFrames <= 0 || leftFrames >= c->sourceFrames) return {};
        right.sourceOffset = c->sourceOffset + leftFrames;
        right.sourceFrames = c->sourceFrames - leftFrames;
        c->sourceFrames = leftFrames;
        right.fadeIn = 0.0;
        c->fadeOut = 0.0;
        c->crossfade = 0.0;  // the crossfade stays with the end, on the right-hand piece
    }
    const auto pos = static_cast<size_t>(c - m->clips.data()) + 1;
    m->clips.insert(m->clips.begin() + static_cast<std::ptrdiff_t>(pos), right);
    clipsChanged(*m);
    return right.id;
}

std::string Session::duplicateClip(const std::string& trackId, const std::string& clipId, double start) {
    EditScope editScope(*this, "Duplicate clip");
    TrackModel* m = findModel(trackId);
    Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c) return {};
    Clip copy = *c;
    copy.id = newClipId();
    copy.start = std::max(0.0, start);
    if (automationFollowsClips() && copy.start != c->start)
        shiftAutomation(trackId, c->start, clipEnd(trackId, clipId), copy.start - c->start, true);
    m->clips.push_back(copy);
    keepLaneClear(*m, copy.id);
    clipsChanged(*m);
    return copy.id;
}

std::vector<std::string> Session::repeatClip(const std::string& trackId, const std::string& clipId, int times) {
    const TrackModel* m = findModel(trackId);
    if (!m || times < 1 || times > 64) return {};
    if (std::none_of(m->clips.begin(), m->clips.end(), [&](const Clip& c) { return c.id == clipId; })) return {};
    EditScope editScope(*this, "Repeat clip");
    std::vector<std::string> ids;
    std::string last = clipId;
    for (int i = 0; i < times; ++i) {
        // Each copy starts where the one before it ends (an audio clip's end follows the tempo there).
        const std::string id = duplicateClip(trackId, clipId, clipEnd(trackId, last));
        if (id.empty()) break;
        ids.push_back(id);
        last = id;
    }
    return ids;
}

bool Session::setClipLoop(const std::string& trackId, const std::string& clipId, double loopLength) {
    EditScope editScope(*this, "Clip loop");
    TrackModel* m = findModel(trackId);
    Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c || !c->inQuarters() || !(loopLength >= 0) || loopLength > 1e6) return false;
    c->loopLength = loopLength;
    clipsChanged(*m);
    return true;
}

bool Session::crossfadeClip(const std::string& trackId, const std::string& clipId, double seconds, std::string& error) {
    TrackModel* m = findModel(trackId);
    Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c || c->type != Clip::Type::Audio || !c->audio) {
        error = "Only audio clips crossfade";
        return false;
    }
    if (!std::isfinite(seconds) || seconds < 0.0) {
        error = "seconds must be 0 or more";
        return false;
    }
    if (c->stretch) {
        error = "A clip that follows the tempo cannot crossfade yet; fade it out and the next one in";
        return false;
    }
    const double end = clipEndQuarter(*m, *c);
    Clip* next = nullptr;
    for (auto& o : m->clips)
        if (o.id != c->id && o.lane == c->lane && o.type == Clip::Type::Audio && o.audio && !o.muted &&
            std::fabs(o.start - end) < 1e-6)
            next = &o;
    if (!next) {
        error = "No audio clip starts where this one ends";
        return false;
    }
    // As long as asked, as far as there is source left after the clip's end
    // and as long as the next clip lasts.
    const double rest =
        static_cast<double>(static_cast<int64_t>(c->audio->numFrames()) - c->sourceOffset - c->sourceFrames) / c->audio->sampleRate;
    const double nextLength = secondsAt(m->clock, clipEndQuarter(*m, *next)) - secondsAt(m->clock, next->start);
    const double length = std::clamp(seconds, 0.0, std::max(0.0, std::min(rest, nextLength)));
    if (seconds > 0.0 && length < 1e-4) {
        error = "The clip has no audio left after its end to fade with";
        return false;
    }
    EditScope editScope(*this, length > 0.0 ? "Crossfade" : "Remove crossfade");
    const bool had = c->crossfade > 0.0;
    c->crossfade = length;
    if (length > 0.0) {
        c->fadeOut = 0.0;
        next->fadeIn = length;
        next->fadeOut = std::min(next->fadeOut, std::max(0.0, nextLength - length));
    } else if (had) {
        next->fadeIn = 0.0;
    }
    clipsChanged(*m);
    return true;
}

bool Session::setClipFades(const std::string& trackId, const std::string& clipId, double fadeIn, double fadeOut) {
    EditScope editScope(*this, "Clip fades");
    TrackModel* m = findModel(trackId);
    Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c || c->type != Clip::Type::Audio || !c->audio) return false;
    const double len = c->stretch ? secondsAt(m->clock, c->start + c->length) - secondsAt(m->clock, c->start)
                                  : static_cast<double>(c->sourceFrames) / c->audio->sampleRate;
    c->fadeIn = std::clamp(fadeIn, 0.0, len);
    c->fadeOut = std::clamp(fadeOut, 0.0, len - c->fadeIn);
    clipsChanged(*m);
    return true;
}

double Session::tempoAt(const std::string& clock, double quarter) const {
    const double dt = secondsAt(clock, quarter + 1.0) - secondsAt(clock, quarter);
    return dt > 0 ? 60.0 / dt : 120.0;
}

// On a varispeed track a new audio clip follows the tempo from the start,
// at the tempo it was made at, so it sounds as recorded until the clock
// moves, and then its speed and pitch move with it like tape.
void Session::followTempoIfVarispeed(const TrackModel& m, Clip& c) {
    const int idx = engineTrack(m.id);
    if (idx < 0 || c.type != Clip::Type::Audio || !c.audio || c.stretch) return;
    if (engine_->track(idx).player.load() != static_cast<int>(ClipPlayer::Varispeed)) return;
    const double bpm = tempoAt(m.clock, c.start);
    if (bpm <= 0) return;
    c.length = static_cast<double>(c.sourceFrames) / c.audio->sampleRate * bpm / 60.0;
    c.offset = 0.0;
    c.loopLength = 0.0;
    c.stretch = true;
    c.sourceBpm = bpm;
}

bool Session::setClipStretch(const std::string& trackId, const std::string& clipId, bool on, double sourceBpm) {
    EditScope editScope(*this, on ? "Follow tempo" : "Own speed");
    TrackModel* m = findModel(trackId);
    Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c || c->type != Clip::Type::Audio || !c->audio) return false;
    const double sr = c->audio->sampleRate;
    if (on) {
        if (sourceBpm <= 0) sourceBpm = tempoAt(m->clock, c->start);  // sounds the same at today's tempo
        if (!c->stretch) {
            // Keep the same stretch of audio: its length in quarters at the source tempo.
            c->length = static_cast<double>(c->sourceFrames) / sr * sourceBpm / 60.0;
            c->offset = 0.0;
            c->loopLength = 0.0;
        } else {
            // A new source tempo for the same content: same audio, new quarters.
            const double scale = sourceBpm / c->sourceBpm;
            c->length *= scale;
            c->offset *= scale;
            c->loopLength *= scale;
            for (auto& w : c->warp) w.quarter *= scale;
        }
        c->stretch = true;
        c->sourceBpm = sourceBpm;
    } else {
        if (!c->stretch) return true;
        const double fpq = 60.0 / c->sourceBpm * sr;
        const auto total = static_cast<int64_t>(c->audio->numFrames());
        const double startContent = c->loopLength > 0 ? std::fmod(c->offset, c->loopLength) : c->offset;
        c->sourceOffset = std::clamp<int64_t>(c->sourceOffset + static_cast<int64_t>(std::llround(startContent * fpq)), 0, total - 1);
        const double contentLength = c->loopLength > 0 ? std::min(c->length, c->loopLength - startContent) : c->length;
        c->sourceFrames = std::clamp<int64_t>(static_cast<int64_t>(std::llround(contentLength * fpq)), 1, total - c->sourceOffset);
        c->stretch = false;
        c->warp.clear();  // its own speed again: nothing to stretch
        c->offset = 0.0;
        c->loopLength = 0.0;
    }
    keepLaneClear(*m, clipId);
    clipsChanged(*m);
    return true;
}

bool Session::setClipGain(const std::string& trackId, const std::string& clipId, float gain) {
    EditScope editScope(*this, "Clip gain");
    TrackModel* m = findModel(trackId);
    Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c || !(gain >= 0.0f)) return false;
    c->gain = std::min(gain, 8.0f);
    clipsChanged(*m);
    return true;
}

bool Session::renameClip(const std::string& trackId, const std::string& clipId, const std::string& name) {
    EditScope editScope(*this, "Rename clip");
    TrackModel* m = findModel(trackId);
    Clip* c = m ? findClip(m->clips, clipId) : nullptr;
    if (!c) return false;
    c->name = name;
    clipsChanged(*m);
    return true;
}

// ------------------------------------------------------------------ recording

void Session::startTakes() {
    takes_.clear();
    for (const auto& m : tracks_) {
        const int idx = engineTrack(m.id);
        if (idx < 0) continue;
        Track& t = engine_->track(idx);
        if (!t.armed.load()) continue;
        Take take;
        take.trackId = m.id;
        take.startSample = engine_->recordStartSample();
        take.latency = engine_->recordLatency.load();
        take.midiLatency = engine_->midiRecordLatency.load();
        take.audio = t.inputLeft.load() >= 0;
        if (engine_->loopEnabled()) {
            take.loopStart = engine_->loopStart();
            take.loopEnd = engine_->loopEnd();
        }
        takes_.push_back(std::move(take));
    }
    takesActive_ = true;
}

void Session::drainTakes() {
    for (auto& m : tracks_) {
        const int idx = engineTrack(m.id);
        if (idx < 0) continue;
        Track& t = engine_->track(idx);
        Take* take = nullptr;
        for (auto& tk : takes_)
            if (tk.trackId == m.id) take = &tk;
        if (AudioRing* ring = t.audioRecordRing().load()) {
            if (take && take->audio) {
                ring->drain(take->data);
                // Keep the peaks up to date so the take can be drawn as it grows.
                const size_t frames = take->data.empty() ? 0 : take->data[0].size();
                for (size_t f = take->peakedFrames; f < frames; ++f) {
                    const size_t b = f / kLivePeakFrames;
                    if (b >= take->peaks.size()) take->peaks.push_back(0.0f);
                    float v = take->peaks[b];
                    for (const auto& ch : take->data) v = std::max(v, std::abs(ch[f]));
                    take->peaks[b] = v;
                }
                take->peakedFrames = frames;
            } else {
                std::vector<std::vector<float>> discard;
                ring->drain(discard);
            }
        }
        while (auto ev = t.midiRecordQueue().pop())
            if (take) take->midi.push_back(*ev);
    }
}

std::vector<LiveTake> Session::liveTakes() const {
    std::vector<LiveTake> out;
    if (!takesActive_) return out;
    const double sr = sampleRate_;
    const int wraps = engine_->recordWraps();
    const int64_t now = engine_->position();
    for (const auto& take : takes_) {
        LiveTake lt;
        lt.trackId = take.trackId;
        lt.audio = take.audio;
        lt.endSeconds = static_cast<double>(now) / sr;
        lt.looping = take.loopEnd > take.loopStart;
        lt.loopStartSeconds = static_cast<double>(take.loopStart) / sr;
        lt.loopEndSeconds = static_cast<double>(take.loopEnd) / sr;
        lt.peakSeconds = static_cast<double>(kLivePeakFrames) / sr;
        // Which recorded frame the current pass starts at, and where that frame
        // sits on the timeline (the same arithmetic as finishTakes).
        int64_t firstFrame = 0, at = take.startSample - take.latency;
        const bool looped = wraps > 0 && lt.looping && take.loopEnd > take.startSample;
        if (looped) {
            lt.pass = wraps + 1;
            const int64_t first = take.loopEnd - take.startSample;
            const int64_t len = take.loopEnd - take.loopStart;
            firstFrame = take.latency + first + static_cast<int64_t>(wraps - 1) * len;
            at = take.loopStart;
        }
        // Start on a peak boundary: at most kLivePeakFrames early.
        const int64_t bucket = firstFrame / static_cast<int64_t>(kLivePeakFrames);
        at -= firstFrame - bucket * static_cast<int64_t>(kLivePeakFrames);
        lt.startSeconds = static_cast<double>(at) / sr;
        if (bucket < static_cast<int64_t>(take.peaks.size()))
            lt.peaks.assign(take.peaks.begin() + bucket, take.peaks.end());
        if (!take.audio) lt.startSeconds = static_cast<double>(looped ? take.loopStart : take.startSample) / sr;

        std::array<int, 128> held{};
        held.fill(-1);
        for (const auto& ev : take.midi) {
            const double sec = static_cast<double>(ev.sample - take.midiLatency) / sr;
            const int type = ev.status & 0xF0;
            const int pitch = ev.data1 & 0x7F;
            const bool on = type == 0x90 && ev.data2 > 0;
            if (!on && type != 0x80 && type != 0x90) continue;
            if (int& h = held[static_cast<size_t>(pitch)]; h >= 0) {
                auto& n = lt.notes[static_cast<size_t>(h)];
                // Released after the loop jumped back: the note ran to the loop end.
                n.end = sec >= n.start ? sec : lt.loopEndSeconds;
                h = -1;
            }
            if (on) {
                held[static_cast<size_t>(pitch)] = static_cast<int>(lt.notes.size());
                lt.notes.push_back({sec, -1.0, pitch, static_cast<float>(ev.data2) / 127.0f});
            }
        }
        out.push_back(std::move(lt));
    }
    return out;
}

// Pairs up the note-ons and note-offs of MIDI as it was played (stamped in
// timeline samples) and places them on `clock`, in quarters from `qs`.
// Controllers, pitch bend and pressure come along; an MPE take keeps each
// note's own expression. `looped`: the passes of a loop recording layer over
// [qs, qe) and a note held across the loop end is cut there.
void Session::notesFromPlayedMidi(const std::vector<RecordedMidi>& midi, int midiLatency, const std::string& clock, double qs,
                                  double qe, bool looped, std::vector<ClipNote>& notes, std::vector<ClipControl>& controls,
                                  float bendRange) const {
    auto span = [&](double on, double off) { return off > on ? off - on : (looped ? qe - qs - on : 1e-3); };
    std::array<double, 128> onAt{};
    std::array<float, 128> onVel{};
    onAt.fill(-1.0);
    // Controllers, pitch bend and pressure played during the take go
    // into the clip too (the piano roll's controller lane shows them).
    // A repeat of the value before it on the same controller is dropped.
    std::array<float, ClipControl::kPressure + 1> lastValue;
    lastValue.fill(-1.0f);
    auto control = [&](double q, int cc, float value) {
        if (std::fabs(lastValue[static_cast<size_t>(cc)] - value) < 1e-6f) return;
        lastValue[static_cast<size_t>(cc)] = value;
        controls.push_back({looped ? std::fmod(q, std::max(1e-3, qe - qs)) : q, cc, value});
    };
    // An MPE controller plays every note on a channel of its own (2 to
    // 16) and bends, presses and slides it there: that goes into the
    // note as its own expression. It is taken for one when the take's
    // notes arrive on two or more of those channels.
    int memberChannels = 0;
    {
        std::array<bool, 16> used{};
        for (const auto& ev : midi)
            if ((ev.status & 0xF0) == 0x90 && ev.data2 > 0 && (ev.status & 0x0F) != 0) used[ev.status & 0x0F] = true;
        for (bool u : used) memberChannels += u ? 1 : 0;
    }
    const bool mpeTake = memberChannels >= 2;
    std::array<std::vector<NoteExpression>, 128> onExpr;
    std::array<int, 128> onCh{};
    std::array<int, 16> chNote;
    chNote.fill(-1);
    std::array<std::array<float, 16>, 3> chValue;
    chValue[NoteExpression::Bend].fill(0.0f);
    chValue[NoteExpression::Pressure].fill(0.0f);
    chValue[NoteExpression::Timbre].fill(0.5f);
    auto finish = [&](int pitch) {
        auto& expr = onExpr[static_cast<size_t>(pitch)];
        if (!notes.empty() && !expr.empty()) {
            tidyExpression(expr);
            notes.back().expression = std::move(expr);
        }
        expr.clear();
        const int ch = onCh[static_cast<size_t>(pitch)];
        if (chNote[static_cast<size_t>(ch)] == pitch) chNote[static_cast<size_t>(ch)] = -1;
    };
    for (const auto& ev : midi) {
        const double q =
            std::max(0.0, quarterAt(clock, samplesToSeconds(ev.sample - midiLatency)) - qs);
        const int type = ev.status & 0xF0;
        const int pitch = ev.data1 & 0x7F;
        const auto ch = static_cast<size_t>(ev.status & 0x0F);
        if (mpeTake && ch != 0 && (type == 0xE0 || type == 0xD0 || (type == 0xB0 && pitch == 74))) {
            const int kind = type == 0xE0 ? NoteExpression::Bend : type == 0xD0 ? NoteExpression::Pressure : NoteExpression::Timbre;
            float v = 0.0f;
            if (type == 0xE0)
                v = static_cast<float>(((ev.data1 & 0x7F) | ((ev.data2 & 0x7F) << 7)) - 8192) / 8192.0f * bendRange;
            else
                v = static_cast<float>((type == 0xD0 ? ev.data1 : ev.data2) & 0x7F) / 127.0f;
            chValue[static_cast<size_t>(kind)][ch] = v;
            const int held = chNote[ch];
            if (held >= 0 && onAt[static_cast<size_t>(held)] >= 0)
                onExpr[static_cast<size_t>(held)].push_back({std::max(0.0, q - onAt[static_cast<size_t>(held)]), kind, v});
            continue;
        }
        if (type == 0xB0 && pitch < 120) {  // 120 to 127 are channel mode messages
            control(q, pitch, static_cast<float>(ev.data2 & 0x7F) / 127.0f);
            continue;
        }
        if (type == 0xE0) {
            control(q, ClipControl::kPitchBend,
                    static_cast<float>((ev.data1 & 0x7F) | ((ev.data2 & 0x7F) << 7)) / 16383.0f);
            continue;
        }
        if (type == 0xD0) {
            control(q, ClipControl::kPressure, static_cast<float>(ev.data1 & 0x7F) / 127.0f);
            continue;
        }
        if (type == 0x90 && ev.data2 > 0) {
            if (onAt[static_cast<size_t>(pitch)] >= 0) {
                notes.push_back({onAt[static_cast<size_t>(pitch)], span(onAt[static_cast<size_t>(pitch)], q), pitch,
                                 onVel[static_cast<size_t>(pitch)]});
                finish(pitch);
            }
            onAt[static_cast<size_t>(pitch)] = q;
            onVel[static_cast<size_t>(pitch)] = static_cast<float>(ev.data2) / 127.0f;
            onCh[static_cast<size_t>(pitch)] = static_cast<int>(ch);
            if (mpeTake && ch != 0) {
                // It starts with what its channel was last told.
                chNote[ch] = pitch;
                auto& expr = onExpr[static_cast<size_t>(pitch)];
                if (chValue[NoteExpression::Bend][ch] != 0.0f) expr.push_back({0.0, NoteExpression::Bend, chValue[NoteExpression::Bend][ch]});
                expr.push_back({0.0, NoteExpression::Pressure, chValue[NoteExpression::Pressure][ch]});
                if (std::fabs(chValue[NoteExpression::Timbre][ch] - 0.5f) > 0.01f)
                    expr.push_back({0.0, NoteExpression::Timbre, chValue[NoteExpression::Timbre][ch]});
            }
        } else if (type == 0x80 || type == 0x90) {
            if (onAt[static_cast<size_t>(pitch)] >= 0) {
                notes.push_back({onAt[static_cast<size_t>(pitch)],
                                 std::max(1e-3, span(onAt[static_cast<size_t>(pitch)], q)), pitch,
                                 onVel[static_cast<size_t>(pitch)]});
                finish(pitch);
                onAt[static_cast<size_t>(pitch)] = -1.0;
            }
        }
    }
    for (int p = 0; p < 128; ++p)
        if (onAt[static_cast<size_t>(p)] >= 0) {
            notes.push_back({onAt[static_cast<size_t>(p)], std::max(1e-3, qe - qs - onAt[static_cast<size_t>(p)]),
                             p, onVel[static_cast<size_t>(p)]});
            finish(p);
        }
    std::sort(notes.begin(), notes.end(), [](const ClipNote& a, const ClipNote& b) { return a.start < b.start; });
    std::stable_sort(controls.begin(), controls.end(),
                     [](const ClipControl& x, const ClipControl& y) { return x.quarter < y.quarter; });
}

void Session::finishTakes() {
    const int64_t endSample = engine_->recordEndSample();
    EditScope editScope(*this, takes_.empty() ? "" : "Record");
    std::string dir = projectPath_.empty() ? scratchDir_ : (fs::path(projectPath_) / "audio").string();
    for (auto& take : takes_) {
        TrackModel* m = findModel(take.trackId);
        if (!m) continue;
        bool added = false;

        // Loop recording: the transport jumped back `wraps` times, so the
        // recording holds wraps + 1 passes, each a take of its own.
        const int wraps = engine_->recordWraps();
        const bool looped = wraps > 0 && take.loopEnd > take.loopStart && take.loopEnd > take.startSample;

        // Audio: the first recorded frame was heard `latency` samples before
        // it arrived, so the clip starts that much earlier.
        if (take.audio && !take.data.empty() && !take.data[0].empty()) {
            int64_t start = take.startSample - take.latency;
            int64_t offset = 0;
            if (start < 0) {
                offset = -start;
                start = 0;
            }
            auto audio = std::make_shared<AudioData>();
            audio->sampleRate = sampleRate_;
            audio->channels = std::move(take.data);
            const auto frames = static_cast<int64_t>(audio->numFrames());
            if (frames > offset) {
                std::error_code ec;
                fs::create_directories(dir, ec);
                ++takeCounter_;
                std::string file;
                do {
                    file = (fs::path(dir) / (safeFileName(m->name) + " take " + std::to_string(takeCounter_) + ".wav")).string();
                } while (fs::exists(file) && ++takeCounter_);
                if (!writeWav(file, *audio, 32))
                    notify(SessionEvent::Kind::Error, m->id, -1, "could not write " + file);
                audioCache_[file] = audio;
                // One clip per pass, all reading the same file.
                struct Pass {
                    int64_t at, offset, frames;
                };
                std::vector<Pass> passes;
                if (!looped) {
                    passes.push_back({start, offset, frames - offset});
                } else {
                    // Device frame d was played at timeline sample (pass start + d) and
                    // arrived `latency` frames later in the recording.
                    const int64_t lat = take.latency;
                    const int64_t first = take.loopEnd - take.startSample;
                    const int64_t len = take.loopEnd - take.loopStart;
                    passes.push_back({take.startSample, lat, first});
                    for (int k = 0; k < wraps; ++k) passes.push_back({take.loopStart, lat + first + k * len, len});
                    for (auto& p : passes) p.frames = std::min(p.frames, frames - p.offset);
                    passes.erase(std::remove_if(passes.begin(), passes.end(),
                                                [&](const Pass& p) { return p.frames < static_cast<int64_t>(sampleRate_ * 0.01); }),
                                 passes.end());
                }
                int n = 0;
                for (const auto& p : passes) {
                    Clip c;
                    c.type = Clip::Type::Audio;
                    c.id = newClipId();
                    c.name = m->name + " take " + std::to_string(takeCounter_);
                    if (passes.size() > 1) c.name += "." + std::to_string(++n);
                    c.start = quarterAt(m->clock, samplesToSeconds(p.at));
                    c.file = file;
                    c.sourceOffset = p.offset;
                    c.sourceFrames = p.frames;
                    c.audio = audio;
                    followTempoIfVarispeed(*m, c);
                    const std::string takeId = c.id;
                    m->clips.push_back(std::move(c));
                    placeTake(*m, takeId);
                    added = true;
                }
            }
        }

        // MIDI: notes are paired up and placed on the track's clock.
        if (!take.midi.empty()) {
            // Loop recording layers every pass into one clip over the loop (an
            // overdub); a note held across the loop end is cut there.
            double qs = quarterAt(m->clock, samplesToSeconds(take.startSample));
            double qe = std::max(qs + 1e-3, quarterAt(m->clock, samplesToSeconds(endSample)));
            if (looped) {
                qs = std::min(qs, quarterAt(m->clock, samplesToSeconds(take.loopStart)));
                qe = quarterAt(m->clock, samplesToSeconds(take.loopEnd));
            }
            std::vector<ClipNote> notes;
            std::vector<ClipControl> controls;
            notesFromPlayedMidi(take.midi, take.midiLatency, m->clock, qs, qe, looped, notes, controls,
                                static_cast<float>(m->mpeBendRange));
            if (!notes.empty() || !controls.empty()) {
                Clip c;
                c.type = Clip::Type::Midi;
                c.id = newClipId();
                c.name = m->name;
                c.start = qs;
                c.length = qe - qs;
                c.notes = std::move(notes);
                c.controls = std::move(controls);
                const std::string takeId = c.id;
                m->clips.push_back(std::move(c));
                placeTake(*m, takeId);
                added = true;
            }
        }
        if (added) {
            pushClips(*m);
            notify(SessionEvent::Kind::Recorded, m->id);
            notify(SessionEvent::Kind::Clips, m->id);
            dirty_ = true;
        }
    }
    takes_.clear();
    takesActive_ = false;
    notify(SessionEvent::Kind::Project);
}

// ------------------------------------------------------------------ undo

void Session::recordEdit(const std::string& label) {
    if (applying_ || editDepth_ > 0 || groupDepth_ > 0 || label.empty()) return;
    // A drag or a slider sends many small edits; one undo step covers them.
    const int64_t now = nowMs();
    const bool continuous = label == lastEditLabel_ && now - lastEditMs_ < 1000 &&
                            (label == "Move clip" || label == "Volume" || label == "Pan" || label == "Tempo" ||
                             label == "Loop" || label == "Edit notes" || label == "Trim clip" || label == "Fade" ||
                             label == "Send" || label == "Parameter" || label == "Automation");
    lastEditLabel_ = label;
    lastEditMs_ = now;
    if (continuous) return;
    undo_.push_back({label, toJson()});
    if (undo_.size() > 200) undo_.erase(undo_.begin());
    redo_.clear();
}

void Session::beginEdit(const std::string& label) {
    if (groupDepth_ == 0) {
        lanePushes_.clear();
        lastEditLabel_.clear();  // a group never merges with the edit before it
        recordEdit(label);
    }
    ++groupDepth_;
}

void Session::endEdit() {
    if (groupDepth_ > 0) --groupDepth_;
    if (groupDepth_ == 0) lanePushes_.clear();
    lastEditLabel_.clear();
}

bool Session::undo() { return undoSteps(1) == 1; }

bool Session::redo() { return redoSteps(1) == 1; }

Session::History Session::history() const {
    History h;
    for (const auto& s : undo_) h.undo.push_back(s.label);
    for (auto it = redo_.rbegin(); it != redo_.rend(); ++it) h.redo.push_back(it->label);
    return h;
}

// Each undo step holds the project as it was before its edit, so the state
// after undoing a step is the json of that step, and going back several
// steps needs only the last one applied.
int Session::undoSteps(int steps) {
    if (groupDepth_ > 0) return 0;
    steps = std::min(steps, static_cast<int>(undo_.size()));
    if (steps <= 0) return 0;
    std::string now = toJson(), target;
    for (int i = 0; i < steps; ++i) {
        UndoStep step = std::move(undo_.back());
        undo_.pop_back();
        redo_.push_back({step.label, std::move(now)});
        now = step.json;
        if (i == steps - 1) target = std::move(step.json);
    }
    applyProjectJson(target);
    return steps;
}

int Session::redoSteps(int steps) {
    if (groupDepth_ > 0) return 0;
    steps = std::min(steps, static_cast<int>(redo_.size()));
    if (steps <= 0) return 0;
    std::string now = toJson(), target;
    for (int i = 0; i < steps; ++i) {
        UndoStep step = std::move(redo_.back());
        redo_.pop_back();
        undo_.push_back({step.label, std::move(now)});
        now = step.json;
        if (i == steps - 1) target = std::move(step.json);
    }
    applyProjectJson(target);
    return steps;
}

// Brings the open project to the state in `text` by calling the ordinary
// edit methods for whatever differs, so plugins and Faust modules that did not
// change keep running and the transport is not disturbed.
void Session::applyProjectJson(const std::string& text) {
    const json j = json::parse(text);
    applying_ = true;
    lastEditLabel_.clear();

    // Clocks. (Clocks are never removed; one added since stays.)
    for (const auto& c : j.at("clocks")) {
        const std::string id = c.at("id").get<std::string>();
        const double bpm = c.value("bpm", 120.0);
        const Meter meter{c["meter"].at(0).get<int>(), c["meter"].at(1).get<int>()};
        if (!findClockModel(id)) addClock(bpm, meter.numerator, meter.denominator, id);
        ClockModel* cm = findClockModel(id);
        if (cm->meter.numerator != meter.numerator || cm->meter.denominator != meter.denominator)
            setMeter(id, meter.numerator, meter.denominator);
        if (c.contains("link")) {
            const std::string to = c["link"].at("to").get<std::string>();
            const double ratio = c["link"].value("ratio", 1.0);
            if (cm->linkedTo != to || cm->ratio != ratio) link(id, to, ratio);
        } else {
            if (!cm->linkedTo.empty()) unlink(id);
            if (cm->bpm != bpm) setTempo(id, bpm);
        }
        ClockModel wanted;
        wanted.id = id;
        wanted.bpm = bpm;
        wanted.meter = meter;
        clockMapsFromJson(c, wanted);
        clockKeyFromJson(c, wanted);
        if (wanted.keyRoot != cm->keyRoot || wanted.keyScale != cm->keyScale) {
            std::string ignored;
            setClockKey(id, wanted.keyRoot, wanted.keyScale, ignored);
        }
        if (wanted.tuning != cm->tuning) {
            std::string ignored;
            setClockTuning(id, wanted.tuning, ignored);
        }
        keyChangesFromJson(c, wanted);
        if (wanted.keyChanges != cm->keyChanges) {
            std::string ignored;
            setKeyChanges(id, wanted.keyChanges, ignored);
        }
        if (wanted.chords != cm->chords) {
            std::string ignored;
            setChords(id, wanted.chords, ignored);
        }
        if (wanted.map->meters() != cm->map->meters()) setMeterMap(id, wanted.map->meters());
        if (c.contains("link")) {
            cm->tempoChanges = wanted.tempoChanges;  // kept for when it is unlinked
            cm->baseRamp = wanted.baseRamp;
            cm->rebuildMap();
        } else if (wanted.map->tempos() != cm->map->tempos()) {
            setTempoMap(id, wanted.map->tempos());
        }
    }

    // Tracks: remove, add, update, reorder.
    std::vector<std::string> wanted;
    for (const auto& t : j.value("tracks", json::array())) wanted.push_back(t.at("id").get<std::string>());
    std::vector<std::string> existing;
    for (const auto& m : tracks_) existing.push_back(m.id);
    for (const auto& id : existing)
        if (std::find(wanted.begin(), wanted.end(), id) == wanted.end()) removeTrack(id);

    int index = 0;
    for (const auto& t : j.value("tracks", json::array())) {
        const std::string id = t.at("id").get<std::string>();
        TrackSettings st;
        TrackModel parsed;
        try {
            parsed = parseTrackJson(t, clocks_, projectPath_, st);
        } catch (const std::exception& e) {
            notify(SessionEvent::Kind::Error, id, -1, std::string("undo: ") + e.what());
            ++index;
            continue;
        }
        TrackModel* m = findModel(id);
        if (!m) {
            // Re-create a removed track with its id, clips and settings.
            TrackModel fresh = parsed;
            fresh.slots.assign(fresh.slots.size(), {});
            fresh.midiFx.clear();
            auto track = std::make_unique<Track>(fresh.id, engineClock(fresh.clock), fresh.hasPattern ? fresh.pattern : Pattern{});
            applySettings(*track, st);
            pushMidiOut(fresh, *track);
            tracks_.push_back(std::move(fresh));
            engine_->addTrack(std::move(track));
            SessionMixer::push(*this, id);
            m = &tracks_.back();
            pushClips(*m);
            notify(SessionEvent::Kind::Tracks, id);
        } else {
            if (m->name != parsed.name) renameTrack(id, parsed.name);
            if (m->clock != parsed.clock) setTrackClock(id, parsed.clock);
            const int idx = engineTrack(id);
            applySettings(engine_->track(idx), st);
            m->clips = parsed.clips;
            m->groove = parsed.groove;
            m->mpeBendRange = parsed.mpeBendRange;
            m->colourIndex = parsed.colourIndex;
            m->signal = parsed.signal;
            m->frozen = parsed.frozen;
            m->frozenSource = parsed.frozenSource;
            m->midiOut = parsed.midiOut;
            m->midiOutChannel = parsed.midiOutChannel;
            pushMidiOut(*m, engine_->track(idx));
            pushClips(*m);
            notify(SessionEvent::Kind::Track, id);
            notify(SessionEvent::Kind::Clips, id);
        }
        // A slot that went in or came out goes in or out again, leaving the
        // others running; slots past the ones wanted go; then each slot that
        // differs is loaded again.
        if (const auto [dir, k] = slotListChange(m->slots, parsed.slots, 1); dir != 0) {
            Track& tr = engine_->track(engineTrack(id));
            StripModel& strip = mixer_->tracks[id];
            const auto at = static_cast<long>(k);
            if (dir > 0) {
                if (m->numSlots() < k) fitTrackSlots(*m, k);
                tr.inserts().insert(k - 1);
                m->slots.insert(m->slots.begin() + at, SlotSpec{});
                m->slotErrors.insert(m->slotErrors.begin() + at, std::string());
                m->loadedNames.insert(m->loadedNames.begin() + at, std::string());
                m->processors.insert(m->processors.begin() + at, nullptr);
                m->loading.insert(m->loading.begin() + at, 0);
                m->fileTimes.insert(m->fileTimes.begin() + at, 0);
                m->slotIds.insert(m->slotIds.begin() + at, ++slotIdCounter_);
                strip.fit(static_cast<size_t>(m->numSlots()) - 1);
                strip.paramInfos.insert(strip.paramInfos.begin() + at, std::vector<ParameterInfo>{});
                strip.bypass.insert(strip.bypass.begin() + at, 0);
                strip.wet.insert(strip.wet.begin() + at, 1.0f);
                strip.key.insert(strip.key.begin() + at, std::string());
            } else {
                tr.inserts().erase(k - 1);
                m->slots.erase(m->slots.begin() + at);
                m->slotErrors.erase(m->slotErrors.begin() + at);
                m->loadedNames.erase(m->loadedNames.begin() + at);
                m->processors.erase(m->processors.begin() + at);
                m->loading.erase(m->loading.begin() + at);
                m->fileTimes.erase(m->fileTimes.begin() + at);
                m->slotIds.erase(m->slotIds.begin() + at);
                strip.eraseSlot(static_cast<size_t>(k));
            }
        }
        if (m->numSlots() != parsed.numSlots()) fitTrackSlots(*m, parsed.numSlots());
        for (int i = 0; i < parsed.numSlots(); ++i) {
            const SlotSpec& want = parsed.slots[static_cast<size_t>(i)];
            const SlotSpec have = i < m->numSlots() ? m->slots[static_cast<size_t>(i)] : SlotSpec{};
            if (!sameSource(want, have) || want.watch != have.watch || i >= m->numSlots()) setSlot(id, i, want);
            m = findModel(id);
        }
        applyMidiFx(*m, parsed.midiFx);
        const int at = engineTrack(id);
        if (at != index) moveTrack(id, index);
        ++index;
    }

    if (j.contains("transport") && j["transport"].contains("loop")) {
        const auto& l = j["transport"]["loop"];
        engine_->setLoop(l.value("enabled", false),
                         static_cast<int64_t>(std::llround(l.value("startSeconds", 0.0) * sampleRate_)),
                         static_cast<int64_t>(std::llround(l.value("endSeconds", 0.0) * sampleRate_)));
    }
    applyRecordSettings(*engine_, j, sampleRate_);
    clickFromJson(j);
    if (applyExtraJson_) applyExtraJson_(j);
    markersFromJson(j);
    cuesFromJson(j);
    rememberLinks();
    applying_ = false;
    dirty_ = true;
    notify(SessionEvent::Kind::Tracks);
    notify(SessionEvent::Kind::Clocks);
    notify(SessionEvent::Kind::Transport);
    notify(SessionEvent::Kind::Project);
}

// ------------------------------------------------------------------ project

void Session::newProject() {
    std::string error;
    const std::string blank = R"({
      "format": "signalbox-project", "version": 1,
      "clocks": [{"id": "A", "bpm": 120, "meter": [4, 4]}],
      "tracks": [
        {"id": "t1", "name": "Audio 1", "kind": "audio", "clock": "A"},
        {"id": "t2", "name": "MIDI 1", "kind": "midi", "clock": "A", "instrument": "synth"}
      ]})";
    loadJson(blank, {}, error);
    projectPath_.clear();
    dirty_ = false;
    notify(SessionEvent::Kind::Project);
}

nlohmann::json Session::clipJson(const Clip& c) const {
    json cj = {{"id", c.id}, {"name", c.name}, {"start", c.start}};
    if (c.type == Clip::Type::Midi) {
        cj["type"] = "midi";
        cj["length"] = c.length;
        json notes = json::array();
        for (const auto& n : c.notes) {
            json nj = {{"at", n.start}, {"pitch", n.pitch}, {"length", n.length}, {"velocity", n.velocity}};
            if (n.chance < 1.0f) nj["chance"] = n.chance;
            if (!n.expression.empty()) {
                // The note's own expression: [quarters into the note, value] pairs by kind.
                static const char* const kinds[] = {"bend", "pressure", "timbre"};
                json expr = json::object();
                for (const auto& p : n.expression) expr[kinds[std::clamp(p.kind, 0, 2)]].push_back({p.at, p.value});
                nj["expression"] = expr;
            }
            notes.push_back(nj);
        }
        cj["notes"] = notes;
        if (!c.controls.empty()) {
            json controls = json::array();
            for (const auto& k : c.controls)
                controls.push_back({{"at", k.quarter}, {"cc", k.cc}, {"value", k.value}});
            cj["controls"] = controls;
        }
        if (c.offset != 0.0) cj["offset"] = c.offset;
        if (c.loopLength > 0.0) cj["loop"] = c.loopLength;
        if (!c.link.empty()) cj["link"] = c.link;
        if (!c.pattern.empty()) cj["pattern"] = {{"text", c.pattern}, {"cycle", c.patternCycle}};
    } else {
        cj["type"] = "audio";
        if (!c.link.empty()) cj["link"] = c.link;
        std::string file = c.file;
        if (!projectPath_.empty()) {
            std::error_code ec;
            const auto rel = fs::relative(c.file, projectPath_, ec);
            if (!ec && !rel.empty() && rel.native()[0] != '.') file = rel.generic_string();
        }
        cj["file"] = file;
        cj["offset"] = c.sourceOffset;
        cj["frames"] = c.sourceFrames;
        cj["gain"] = c.gain;
        if (c.stretch) {
            cj["stretch"] = {{"bpm", c.sourceBpm}};
            cj["length"] = c.length;
            if (c.offset != 0.0) cj["contentOffset"] = c.offset;
            if (c.loopLength > 0.0) cj["loop"] = c.loopLength;
        }
        if (c.fadeIn > 0.0) cj["fadeIn"] = c.fadeIn;
        if (c.fadeOut > 0.0) cj["fadeOut"] = c.fadeOut;
        if (c.crossfade > 0.0) cj["crossfade"] = c.crossfade;
        if (!c.warp.empty()) {
            json warp = json::array();
            for (const auto& w : c.warp) warp.push_back({{"quarter", w.quarter}, {"time", w.time}});
            cj["warp"] = warp;
        }
        if (!c.envelope.empty()) {
            json env = json::array();
            for (const auto& p : c.envelope) env.push_back({{"at", p.time}, {"gain", p.gain}});
            cj["envelope"] = env;
        }
    }
    if (c.muted) cj["muted"] = true;
    if (c.lane != 0) cj["lane"] = c.lane;
    if (c.colour >= 0) cj["colour"] = c.colour;
    return cj;
}

std::string Session::toJson() const {
    json j;
    j["format"] = "signalbox-project";
    j["version"] = 1;
    j["sampleRate"] = sampleRate_;
    j["transport"] = {{"loop",
                       {{"enabled", engine_->loopEnabled()},
                        {"startSeconds", samplesToSeconds(engine_->loopStart())},
                        {"endSeconds", samplesToSeconds(engine_->loopEnd())}}}};
    if (quantize_ != 0) j["transport"]["quantize"] = launchQuantize();
    if (engine_->punchOut() > engine_->punchIn())
        j["transport"]["punch"] = {{"enabled", engine_->punchEnabled()},
                                   {"inSeconds", samplesToSeconds(engine_->punchIn())},
                                   {"outSeconds", samplesToSeconds(engine_->punchOut())}};
    if (engine_->countInBars() > 0) j["transport"]["countInBars"] = engine_->countInBars();
    if (engine_->metronome()) j["transport"]["metronome"] = true;
    if (clickOutput_ != 1 || clickLevelDb_ != 0.0 || !clickClock_.empty()) {
        j["transport"]["click"] = {{"output", clickOutput_}, {"levelDb", clickLevelDb_}};
        if (!clickClock_.empty()) j["transport"]["click"]["clock"] = clickClock_;
    }
    json clocks = json::array();
    for (const auto& c : clocks_) {
        json cj = {{"id", c.id}, {"bpm", c.bpm}, {"meter", {c.meter.numerator, c.meter.denominator}}};
        if (!c.linkedTo.empty()) cj["link"] = {{"to", c.linkedTo}, {"ratio", c.ratio}};
        if (!c.keyScale.empty()) cj["key"] = {{"root", c.keyRoot}, {"scale", c.keyScale}};
        if (c.tuning.active()) {
            cj["tuning"] = {{"name", c.tuning.name}, {"root", c.tuning.root}, {"cents", c.tuning.cents}};
            if (c.tuning.a4 != 440.0) cj["tuning"]["a4"] = c.tuning.a4;
            if (c.tuning.firstKey > 0) cj["tuning"]["firstKey"] = c.tuning.firstKey;
            if (c.tuning.lastKey < 127) cj["tuning"]["lastKey"] = c.tuning.lastKey;
            if (!c.tuning.keys.empty()) {
                cj["tuning"]["keys"] = c.tuning.keys;
                if (c.tuning.keysOctave > 0) cj["tuning"]["keysOctave"] = c.tuning.keysOctave;
            }
        }
        if (!c.keyChanges.empty()) {
            json changes = json::array();
            for (const auto& k : c.keyChanges) {
                json one = {{"at", k.quarter}};
                if (!k.scale.empty()) one["root"] = k.root, one["scale"] = k.scale;
                changes.push_back(one);
            }
            cj["keyChanges"] = changes;
        }
        if (!c.chords.empty()) {
            json chords = json::array();
            for (const auto& p : c.chords) {
                chords.push_back({{"at", p.quarter}, {"root", p.root}, {"type", p.type}});
                if (p.bass >= 0) chords.back()["bass"] = p.bass;
            }
            cj["chords"] = chords;
        }
        if (!c.tempoChanges.empty() || c.baseRamp) {
            json t = json::array();
            t.push_back({{"at", 0.0}, {"bpm", c.bpm}, {"ramp", c.baseRamp}});
            for (const auto& p : c.tempoChanges) t.push_back({{"at", p.quarter}, {"bpm", p.bpm}, {"ramp", p.ramp}});
            cj["tempo"] = t;
        }
        if (!c.meterChanges.empty()) {
            json m = json::array();
            m.push_back({{"bar", 1}, {"meter", {c.meter.numerator, c.meter.denominator}}});
            for (const auto& p : c.meterChanges)
                m.push_back({{"bar", p.bar + 1}, {"meter", {p.meter.numerator, p.meter.denominator}}});
            cj["meters"] = m;
        }
        clocks.push_back(cj);
    }
    j["clocks"] = clocks;
    json tracks = json::array();
    for (const auto& m : tracks_) {
        const int idx = engineTrack(m.id);
        if (idx < 0) continue;
        Track& t = engine_->track(idx);
        json tj = {{"id", m.id},
                   {"name", m.name},
                   {"kind", m.kind},
                   {"clock", m.clock},
                   {"gain", t.gain.load()},
                   {"pan", t.pan.load()},
                   {"muted", t.muted.load()},
                   {"solo", t.solo.load()},
                   {"monitor", monitorModeName(static_cast<MonitorMode>(t.monitor.load()))},
                   {"input", {{"audio", {t.inputLeft.load(), t.inputRight.load()}}, {"midi", t.midiInput.load()}}}};
        // Written only when it isn't the default, so older files stay as they were.
        if (t.player.load() != static_cast<int>(ClipPlayer::Stretch))
            tj["player"] = clipPlayerName(static_cast<ClipPlayer>(t.player.load()));
        if (m.groove.active()) tj["groove"] = {{"swing", m.groove.swing}, {"grid", m.groove.grid}};
        if (m.mpeBendRange != 48) tj["mpeBendRange"] = m.mpeBendRange;
        if (m.colourIndex >= 0) tj["colour"] = m.colourIndex;
        if (!m.midiOut.empty()) tj["midiOut"] = {{"device", m.midiOut}, {"channel", m.midiOutChannel}};
        if (m.hasPattern) tj["pattern"] = patternToJson(m.pattern);
        if (m.holdsSignal) tj["signal"] = signalTrackToJson(m.signal);
        // Written only when it isn't the default, so older files stay as they were.
        if (m.numSlots() != kNumSlots) tj["slotCount"] = m.numSlots();
        json slots = json::array();
        for (int i = 0; i < m.numSlots(); ++i) {
            const SlotSpec& s = m.slots[static_cast<size_t>(i)];
            if (s.empty()) continue;
            json sj = {{"slot", i}, {"kind", s.kind}};
            if (!s.name.empty()) sj["name"] = s.name;
            if (!s.path.empty()) sj["path"] = s.path;
            if (!s.code.empty()) sj["code"] = s.code;
            if (!s.pluginId.empty()) sj["plugin"] = s.pluginId;
            if (s.sandbox) sj["sandbox"] = true;
            if (isLiveModule(s.kind)) sj["watch"] = s.watch;
            if (!s.state.empty()) sj["state"] = s.state;
            slots.push_back(sj);
        }
        tj["slots"] = slots;
        if (!m.midiFx.empty()) tj["midiEffects"] = midiFxToJson(m);
        json clips = json::array();
        for (const auto& c : m.clips) clips.push_back(clipJson(c));
        tj["clips"] = clips;
        if (m.frozen) {
            json fj = clipJson(*m.frozen);
            fj["source"] = m.frozenSource;
            tj["frozen"] = fj;
        }
        tracks.push_back(tj);
    }
    j["tracks"] = tracks;
    j["mixer"] = json::parse(mixerJson());
    if (!markers_.empty()) j["markers"] = markersToJson();
    if (!cues_.empty()) j["cues"] = cuesToJson();
    if (const json ui = json::parse(uiJson_, nullptr, false); ui.is_object() && !ui.empty()) j["ui"] = ui;
    return j.dump(2);
}

bool Session::save(const std::string& folder, std::string& error) {
    std::error_code ec;
    const fs::path root = fs::absolute(folder);
    fs::create_directories(root / "audio", ec);
    if (ec) {
        error = "cannot create " + (root / "audio").string() + ": " + ec.message();
        return false;
    }
    // Copy every clip's audio into the project, so the folder is complete.
    for (auto& m : tracks_) {
        std::vector<Clip*> audioClips;
        for (auto& c : m.clips) audioClips.push_back(&c);
        if (m.frozen) audioClips.push_back(&*m.frozen);
        for (Clip* cp : audioClips) {
            Clip& c = *cp;
            // A missing file keeps its path, so relinking can still find it.
            if (c.type != Clip::Type::Audio || c.missing) continue;
            const fs::path src = c.file;
            const fs::path dst = root / "audio" / src.filename();
            if (fs::exists(dst, ec) && fs::equivalent(src, dst, ec)) continue;
            if (fs::exists(src, ec)) {
                fs::path target = dst;
                for (int n = 2; fs::exists(target, ec); ++n)
                    target = root / "audio" / (src.stem().string() + " " + std::to_string(n) + src.extension().string());
                fs::copy_file(src, target, ec);
                if (ec) {
                    error = "cannot copy " + src.string() + ": " + ec.message();
                    return false;
                }
                c.file = target.string();
            } else if (c.audio) {
                const fs::path target = root / "audio" / (safeFileName(c.name) + ".wav");
                if (!writeWav(target.string(), *c.audio, 32)) {
                    error = "cannot write " + target.string();
                    return false;
                }
                c.file = target.string();
            }
        }
    }
    projectPath_ = root.string();
    captureSlotStates();
    const std::string text = toJson();
    const fs::path tmp = root / "project.json.tmp";
    {
        std::ofstream f(tmp);
        if (!f) {
            error = "cannot write " + tmp.string();
            return false;
        }
        f << text << "\n";
        if (!f) {
            error = "write failed for " + tmp.string();
            return false;
        }
    }
    fs::rename(tmp, root / "project.json", ec);
    if (ec) {
        error = "cannot replace project.json: " + ec.message();
        return false;
    }
    dirty_ = false;
    notify(SessionEvent::Kind::Project);
    return true;
}

bool Session::resolveProject(const std::string& path, std::string& file, std::string& projectDir) {
    std::error_code ec;
    fs::path p = fs::absolute(path, ec);
    fs::path f = p;
    projectDir.clear();
    if (fs::is_directory(p, ec)) {
        f = p / "project.json";
        projectDir = p.string();
    } else if (p.filename() == "project.json") {
        projectDir = p.parent_path().string();
    }
    file = f.lexically_normal().string();
    return true;
}

bool Session::open(const std::string& path, std::string& error) {
    std::string file, projectDir;
    resolveProject(path, file, projectDir);
    std::string text;
    const bool usePreload = !preload_.path.empty() && preload_.path == file && preload_.fileTime == fileTime(file);
    if (usePreload) {
        text = preload_.text;
    } else {
        std::ifstream f(file);
        if (!f) {
            error = "cannot open " + file;
            return false;
        }
        std::stringstream ss;
        ss << f.rdbuf();
        text = ss.str();
    }
    adoptPreload_ = usePreload;
    const bool ok = loadJson(text, fs::path(file).parent_path().string(), error);
    adoptPreload_ = false;
    preload_ = Preloaded{};
    pruneAudioCache();
    if (!ok) return false;
    projectPath_ = projectDir;
    dirty_ = false;
    notify(SessionEvent::Kind::Project);
    return true;
}

Session::TrackModel Session::parseTrackJson(const json& t, const std::vector<ClockModel>& clocks,
                                           const std::string& baseDir, TrackSettings& st) {
    TrackModel m;
    m.id = t.at("id").get<std::string>();
    m.name = t.value("name", m.id);
    // The kind is kept as written, installed or not: the track's own
    // contents (clips, lanes, slots, inputs) are all in the file.
    m.kind = t.value("kind", std::string("midi"));
    if (m.kind.empty()) m.kind = "midi";
    if (m.kind == "drums") m.kind = "trigger";  // the drum track kind became the trigger track
    // Two example "kinds" were a bundled kind with a sound loaded: tape is an
    // audio effect now and the drums an instrument. Their tracks are plain
    // audio and MIDI tracks that keep everything they hold.
    if (m.kind == "org.signalbox.examples.tape") m.kind = "audio";
    if (m.kind == "org.signalbox.examples.drums") m.kind = "midi";
    const TrackKindDef* kind = kinds_.find(m.kind);
    m.holdsSignal = t.contains("signal") || m.kind == "signal" || (kind && kind->holdsSignal());
    if (t.contains("signal")) m.signal = signalTrackFromJson(t["signal"]);
    m.clock = t.value("clock", clocks.front().id);
    if (std::none_of(clocks.begin(), clocks.end(), [&](const ClockModel& c) { return c.id == m.clock; }))
        throw std::runtime_error("track '" + m.id + "' uses unknown clock '" + m.clock + "'");
    const ClockModel& cm = *std::find_if(clocks.begin(), clocks.end(), [&](const ClockModel& c) { return c.id == m.clock; });
    if (t.contains("pattern")) {
        m.pattern = patternFromJson(t["pattern"], cm.meter);
        m.hasPattern = true;
    }
    st.gain = t.value("gain", 0.8f);
    st.pan = t.value("pan", 0.0f);
    st.muted = t.value("muted", false);
    st.solo = t.value("solo", false);
    st.monitor = monitorFromString(t.value("monitor", std::string("auto")));
    // A track keeps its own player; older files take the kind's.
    if (!clipPlayerFromString(t.value("player", std::string()), st.player) && kind)
        clipPlayerFromString(kind->player, st.player);
    if (t.contains("input")) {
        const auto& in = t["input"];
        if (in.contains("audio") && in["audio"].is_array() && in["audio"].size() == 2) {
            st.left = in["audio"][0].get<int>();
            st.right = in["audio"][1].get<int>();
        }
        st.midi = in.value("midi", false);
    } else {
        // Older files and scenes: what the kind listens to.
        st.left = kind && kind->audioInput ? 0 : -1;
        st.midi = kind && kind->midiInput && !m.hasPattern;
    }
    if (t.contains("instrument")) m.slots[0] = builtinSpec(t["instrument"].get<std::string>());
    {
        int count = std::clamp(t.value("slotCount", kNumSlots), 1, kMaxSlots);
        for (const auto& s : t.value("slots", json::array())) count = std::max(count, s.value("slot", 0) + 1);
        if (count > kMaxSlots) throw std::runtime_error("track '" + m.id + "' has more than " + std::to_string(kMaxSlots) + " slots");
        m.fitSlots(static_cast<size_t>(count));
    }
    for (const auto& s : t.value("slots", json::array())) {
        const int i = s.at("slot").get<int>();
        if (i < 0 || i >= m.numSlots()) throw std::runtime_error("track '" + m.id + "' has a bad slot number");
        SlotSpec spec;
        spec.kind = s.at("kind").get<std::string>();
        spec.name = s.value("name", "");
        spec.path = s.value("path", "");
        spec.code = s.value("code", "");
        spec.pluginId = s.value("plugin", "");
        spec.watch = s.value("watch", true);
        spec.sandbox = s.value("sandbox", false);
        spec.state = s.value("state", "");
        m.slots[static_cast<size_t>(i)] = spec;
    }
    // Drum tracks made before the Drum Machine (a MIDI track playing the
    // starter modules/instruments/drums.dsp) become trigger
    // tracks with the Drum Machine: the same General MIDI notes still play
    // the same drums.
    if (m.kind == "midi" && m.numSlots() > 0 &&
        m.slots[0].kind == "faust" && std::filesystem::path(m.slots[0].path).filename() == "drums.dsp" &&
        std::filesystem::path(m.slots[0].path).parent_path().filename() == "instruments") {
        m.kind = "trigger";
        SlotSpec drums;
        drums.kind = "drums";
        drums.name = "Drum Machine";
        drums.code = "boom";
        m.slots[0] = drums;
    }
    m.clips = clipsFromJson(t, m.name, baseDir);
    m.midiFx = midiFxFromJson(t);
    if (t.contains("groove") && t["groove"].is_object()) {
        m.groove.swing = std::clamp(t["groove"].value("swing", 0.0), 0.0, Groove::kMaxSwing);
        m.groove.grid = t["groove"].value("grid", 0.5) == 0.25 ? 0.25 : 0.5;
    }
    if (t.contains("colour") && t["colour"].is_number_integer()) m.colourIndex = std::clamp(t["colour"].get<int>(), -1, 5);
    if (t.contains("mpeBendRange") && t["mpeBendRange"].is_number_integer())
        m.mpeBendRange = std::clamp(t["mpeBendRange"].get<int>(), 1, 96);
    if (t.contains("midiOut") && t["midiOut"].is_object()) {
        m.midiOut = t["midiOut"].value("device", std::string());
        m.midiOutChannel = std::clamp(t["midiOut"].value("channel", 0), 0, 16);
    }
    if (t.contains("frozen") && t["frozen"].is_object()) {
        auto frozen = clipsFromJson(json{{"clips", json::array({t["frozen"]})}}, m.name, baseDir);
        if (!frozen.empty() && frozen[0].type == Clip::Type::Audio) {
            m.frozen = std::move(frozen[0]);
            m.frozenSource = t["frozen"].value("source", std::string());
        }
    }
    return m;
}

void Session::applySettings(Track& t, const TrackSettings& st) {
    t.gain.store(st.gain);
    t.pan.store(st.pan);
    t.muted.store(st.muted);
    t.solo.store(st.solo);
    t.monitor.store(static_cast<int>(st.monitor));
    t.player.store(static_cast<int>(st.player));
    t.inputLeft.store(st.left);
    t.inputRight.store(st.right);
    t.midiInput.store(st.midi);
}

namespace {

// What is wrong with a clip read from a file, or empty. Numbers must be
// finite and within what the engine can play without running away (a tiny
// loop on a huge clip would otherwise make billions of notes).
std::string clipProblem(Clip& c) {
    auto finite = [](double v) { return std::isfinite(v); };
    if (!finite(c.start) || c.start < 0 || c.start > 1e7) return "start must be 0 to 10,000,000 quarters";
    if (c.inQuarters()) {
        if (!finite(c.length) || c.length <= 0 || c.length > 1e6) return "length must be above 0 and at most 1,000,000 quarters";
        if (!finite(c.offset)) return "offset must be a number";
        if (!finite(c.loopLength) || c.loopLength < 0 || c.loopLength > 1e6) return "loop must be 0 to 1,000,000 quarters";
    }
    for (const auto& n : c.notes)
        if (!finite(n.start) || !finite(n.length) || !std::isfinite(n.velocity)) return "a note has a time, length or velocity that is not a number";
    for (const auto& k : c.controls)
        if (!finite(k.quarter) || !std::isfinite(k.value)) return "a controller point is not a number";
    if (c.type == Clip::Type::Audio) {
        if (c.sourceOffset < 0 || c.sourceFrames < 0) return "offset and frames must not be negative";
        if (!std::isfinite(c.gain) || !finite(c.fadeIn) || !finite(c.fadeOut) || !finite(c.crossfade) || c.fadeIn < 0 ||
            c.fadeOut < 0 || c.crossfade < 0)
            return "gain and fades must be numbers, fades not negative";
        if (c.stretch && (!finite(c.sourceBpm) || c.sourceBpm <= 0 || c.sourceBpm > 10000)) return "stretch bpm must be above 0";
        for (size_t i = 0; i < c.warp.size(); ++i) {
            if (!finite(c.warp[i].quarter) || !finite(c.warp[i].time)) return "a warp marker is not a number";
            if (i > 0 && (c.warp[i].quarter <= c.warp[i - 1].quarter || c.warp[i].time <= c.warp[i - 1].time))
                return "warp markers must rise in both quarter and time";
        }
        for (const auto& p : c.envelope)
            if (!finite(p.time) || !std::isfinite(p.gain)) return "an envelope point is not a number";
    }
    return {};
}

}  // namespace

std::vector<Clip> Session::clipsFromJson(const json& t, const std::string& trackName, const std::string& baseDir) {
    std::vector<Clip> clips;
    for (const auto& c : t.value("clips", json::array())) {
        Clip clip;
        clip.id = c.value("id", "");
        clip.name = c.value("name", trackName);
        clip.start = c.value("start", 0.0);
        clip.muted = c.value("muted", false);
        clip.lane = std::clamp(c.value("lane", 0), 0, kMaxLanes - 1);
        if (c.contains("colour") && c["colour"].is_number_integer()) clip.colour = std::clamp(c["colour"].get<int>(), -1, 5);
        if (c.value("type", std::string("midi")) == "audio") {
            clip.type = Clip::Type::Audio;
            fs::path f = c.at("file").get<std::string>();
            if (f.is_relative() && !baseDir.empty()) f = fs::path(baseDir) / f;
            clip.file = f.string();
            clip.sourceOffset = c.value("offset", int64_t{0});
            clip.sourceFrames = c.value("frames", int64_t{0});
            clip.gain = c.value("gain", 1.0f);
            clip.fadeIn = c.value("fadeIn", 0.0);
            clip.fadeOut = c.value("fadeOut", 0.0);
            clip.crossfade = c.value("crossfade", 0.0);
            if (c.contains("warp") && c["warp"].is_array())
                for (const auto& w : c["warp"])
                    if (w.is_object()) clip.warp.push_back({w.value("quarter", 0.0), w.value("time", 0.0)});
            for (const auto& p : c.value("envelope", json::array()))
                clip.envelope.push_back({p.at("at").get<double>(), p.value("gain", 1.0f)});
            std::stable_sort(clip.envelope.begin(), clip.envelope.end(),
                             [](const GainPoint& a, const GainPoint& b) { return a.time < b.time; });
            if (c.contains("stretch")) {
                clip.stretch = true;
                clip.sourceBpm = c["stretch"].value("bpm", 120.0);
                clip.length = c.value("length", 4.0);
                clip.offset = c.value("contentOffset", 0.0);
                clip.loopLength = c.value("loop", 0.0);
            }
            clip.link = c.value("link", std::string());
            std::error_code missingEc;
            clip.missing = !fs::exists(clip.file, missingEc);
            clip.audio = loadAudio(clip.file, clip.sourceOffset + clip.sourceFrames);
        } else {
            clip.type = Clip::Type::Midi;
            clip.length = c.value("length", 4.0);
            clip.offset = c.value("offset", 0.0);
            clip.loopLength = c.value("loop", 0.0);
            clip.link = c.value("link", std::string());
            if (c.contains("pattern") && c["pattern"].is_object()) {
                clip.pattern = c["pattern"].value("text", std::string());
                clip.patternCycle = c["pattern"].value("cycle", 4.0);
            }
            for (const auto& n : c.value("notes", json::array())) {
                clip.notes.push_back({n.at("at").get<double>(), n.value("length", 0.5), n.at("pitch").get<int>(),
                                      n.value("velocity", 0.8f), std::clamp(n.value("chance", 1.0f), 0.0f, 1.0f)});
                if (n.contains("expression") && n["expression"].is_object()) {
                    static const char* const kinds[] = {"bend", "pressure", "timbre"};
                    auto& expr = clip.notes.back().expression;
                    for (int k = 0; k < 3; ++k)
                        for (const auto& p : n["expression"].value(kinds[k], json::array()))
                            if (p.is_array() && p.size() == 2) expr.push_back({p[0].get<double>(), k, p[1].get<float>()});
                    tidyExpression(expr);
                }
            }
            for (const auto& k : c.value("controls", json::array()))
                clip.controls.push_back({k.at("at").get<double>(), k.value("cc", 1), k.value("value", 0.0f)});
            std::stable_sort(clip.controls.begin(), clip.controls.end(),
                             [](const ClipControl& a, const ClipControl& b) { return a.quarter < b.quarter; });
        }
        if (const std::string bad = clipProblem(clip); !bad.empty())
            throw std::runtime_error("clip '" + (clip.id.empty() ? clip.name : clip.id) + "' on " + trackName + ": " + bad);
        clips.push_back(std::move(clip));
    }
    return clips;
}

std::shared_ptr<const AudioData> Session::loadAudio(const std::string& file, int64_t missingFrames) {
    if (auto it = audioCache_.find(file); it != audioCache_.end()) return it->second;
    if (std::error_code ec; missingFrames >= 0 && !fs::exists(file, ec)) {
        // Silence as long as the clips need (a second when unknown), not
        // cached, so the file is looked for again next time.
        auto silence = std::make_shared<AudioData>();
        silence->sampleRate = sampleRate_ > 0 ? sampleRate_ : 48000.0;
        const auto frames = missingFrames > 0 ? missingFrames : static_cast<int64_t>(silence->sampleRate);
        silence->channels.assign(1, std::vector<float>(static_cast<size_t>(std::min<int64_t>(frames, int64_t{1} << 31)), 0.0f));
        return silence;
    }
    auto audio = std::make_shared<AudioData>();
    std::string err;
    if (!readWav(file, *audio, err)) throw std::runtime_error("clip audio: " + err);
    audioCache_[file] = audio;
    return audio;
}

bool Session::loadJson(const std::string& text, const std::string& baseDir, std::string& error) {
    json j;
    try {
        j = json::parse(text);
    } catch (const json::exception& e) {  // syntax errors, and numbers too big for a double
        error = std::string("invalid JSON: ") + e.what();
        return false;
    }

    std::vector<ClockModel> clocks;
    std::vector<TrackModel> tracks;
    std::vector<TrackSettings> settings;
    double loopStart = 0, loopEnd = 0;
    bool loopOn = false;
    try {
        if (j.contains("format") && j["format"] != "signalbox-project") throw std::runtime_error("not a Signalbox project");
        if (j.value("version", 1) > 1) throw std::runtime_error("made by a newer Signalbox (format version " +
                                                                std::to_string(j.value("version", 1)) + ")");
        for (const auto& c : j.at("clocks")) {
            ClockModel cm;
            cm.id = c.at("id").get<std::string>();
            cm.bpm = c.value("bpm", 120.0);
            if (c.contains("meter")) cm.meter = {c["meter"].at(0).get<int>(), c["meter"].at(1).get<int>()};
            if (cm.bpm <= 0 || cm.meter.numerator <= 0 || cm.meter.denominator <= 0)
                throw std::runtime_error("clock '" + cm.id + "' has a bad tempo or meter");
            if (c.contains("link")) {
                cm.linkedTo = c["link"].at("to").get<std::string>();
                cm.ratio = c["link"].value("ratio", 1.0);
            }
            clockMapsFromJson(c, cm);
            clockKeyFromJson(c, cm);
            keyChangesFromJson(c, cm);
            clocks.push_back(cm);
        }
        if (clocks.empty()) throw std::runtime_error("a project needs at least one clock");
        auto hasClock = [&](const std::string& id) {
            return std::any_of(clocks.begin(), clocks.end(), [&](const ClockModel& c) { return c.id == id; });
        };
        for (const auto& c : clocks)
            if (!c.linkedTo.empty() && !hasClock(c.linkedTo))
                throw std::runtime_error("clock '" + c.id + "' links to unknown clock '" + c.linkedTo + "'");

        for (const auto& t : j.value("tracks", json::array())) {
            TrackSettings st;
            TrackModel m = parseTrackJson(t, clocks, baseDir, st);
            if (std::any_of(tracks.begin(), tracks.end(), [&](const TrackModel& o) { return o.id == m.id; }))
                throw std::runtime_error("two tracks are called '" + m.id + "'");
            tracks.push_back(std::move(m));
            settings.push_back(st);
        }
        if (j.contains("transport") && j["transport"].contains("loop")) {
            const auto& l = j["transport"]["loop"];
            loopOn = l.value("enabled", false);
            loopStart = l.value("startSeconds", 0.0);
            loopEnd = l.value("endSeconds", 0.0);
        }
        quantize_ = 0;
        if (j.contains("transport") && j["transport"].is_object())
            quantize_ = std::max(0, quantizeMode(j["transport"].value("quantize", std::string("none"))));
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }

    // Build the engine for the new project, then swap it in whole.
    auto next = std::make_unique<Engine>();
    for (const auto& c : clocks) {
        Clock clock(sampleRate_, c.bpm, c.meter);
        if (const ScaleDef* def = findScale(c.keyScale)) clock.setKey(c.keyRoot, def->mask);
        clock.setA4(c.tuning.a4);
        next->addClock(c.id, clock);
        next->setClockMap(next->findClock(c.id), std::make_unique<TimeMap>(*c.map));
    }
    for (size_t i = 0; i < clocks.size(); ++i)
        if (!clocks[i].linkedTo.empty())
            next->clock(static_cast<int>(i)).linkTo(next->clock(next->findClock(clocks[i].linkedTo)), clocks[i].ratio, 0);
    int clipNumber = 0;
    for (size_t i = 0; i < tracks.size(); ++i) {
        auto& m = tracks[i];
        for (auto& c : m.clips)
            if (c.id.empty()) c.id = "c" + std::to_string(1000 + ++clipNumber);
        auto t = std::make_unique<Track>(m.id, next->findClock(m.clock), m.hasPattern ? m.pattern : Pattern{});
        applySettings(*t, settings[i]);
        pushMidiOut(m, *t);
        next->addTrack(std::move(t));
        if (m.frozen) {
            next->track(static_cast<int>(i)).frozen.store(true);
            next->setTrackClips(static_cast<int>(i), {*m.frozen});
        } else {
            const Tuning* tuning = nullptr;
            for (const auto& c : clocks)
                if (c.id == m.clock) tuning = &c.tuning;
            next->setTrackClips(static_cast<int>(i), m.clips, m.groove, tuning);
        }
    }
    if (loopEnd > loopStart)
        next->setLoop(loopOn, static_cast<int64_t>(std::llround(loopStart * sampleRate_)),
                      static_cast<int64_t>(std::llround(loopEnd * sampleRate_)));
    applyRecordSettings(*next, j, sampleRate_);

    clocks_ = std::move(clocks);
    tracks_ = std::move(tracks);
    rememberLinks();
    adoptEngine(std::move(next));
    clickFromJson(j);
    applyMixerJson(j.contains("mixer") ? j["mixer"].dump() : std::string("{}"));
    uiJson_ = j.contains("ui") && j["ui"].is_object() ? j["ui"].dump() : std::string("{}");
    markersFromJson(j);
    cuesFromJson(j);
    trackCounter_ = static_cast<int>(tracks_.size());
    clipCounter_ = 0;
    for (const auto& m : tracks_) clipCounter_ += static_cast<int>(m.clips.size());

    // Fill the slots. Built-ins load right away; Faust and plugins follow.
    applying_ = true;
    for (auto& m : tracks_) {
        fitTrackSlots(m, m.numSlots());
        const auto specs = m.slots;
        for (int i = 0; i < static_cast<int>(specs.size()); ++i)
            if (!specs[static_cast<size_t>(i)].empty()) setSlot(m.id, i, specs[static_cast<size_t>(i)]);
        const auto midiFx = std::move(m.midiFx);
        m.midiFx.clear();
        applyMidiFx(m, midiFx);
    }
    applying_ = false;
    undo_.clear();
    redo_.clear();
    lastEditLabel_.clear();
    if (applyExtraJson_) applyExtraJson_(j);
    dirty_ = false;
    notify(SessionEvent::Kind::Tracks);
    notify(SessionEvent::Kind::Clocks);
    notify(SessionEvent::Kind::Transport);
    return true;
}

// ------------------------------------------------------------------ performance mode

bool Session::preload(const std::string& path, std::string& error) {
    std::string file, projectDir;
    resolveProject(path, file, projectDir);
    std::ifstream f(file);
    if (!f) {
        error = "cannot open " + file;
        return false;
    }
    std::stringstream ss;
    ss << f.rdbuf();
    json j;
    try {
        j = json::parse(ss.str());
    } catch (const json::exception& e) {  // syntax errors, and numbers too big for a double
        error = std::string("invalid JSON: ") + e.what();
        return false;
    }

    preload_ = Preloaded{};
    pruneAudioCache();  // what the previous preload read and nobody used
    Preloaded next;
    next.path = file;
    next.baseDir = fs::path(file).parent_path().string();
    next.projectDir = projectDir;
    next.text = ss.str();
    next.fileTime = fileTime(file);
    next.id = ++preloadIds_;
    preload_ = std::move(next);

    try {
        std::vector<ClockModel> clocks;
        for (const auto& c : j.at("clocks")) {
            ClockModel cm;
            cm.id = c.at("id").get<std::string>();
            if (c.contains("meter")) cm.meter = {c["meter"].at(0).get<int>(), c["meter"].at(1).get<int>()};
            if (cm.meter.numerator <= 0 || cm.meter.denominator <= 0) cm.meter = {4, 4};
            clocks.push_back(cm);
        }
        if (clocks.empty()) throw std::runtime_error("a project needs at least one clock");
        for (const auto& t : j.value("tracks", json::array())) {
            TrackSettings st;
            // Parsing reads each audio clip into the cache.
            TrackModel m = parseTrackJson(t, clocks, preload_.baseDir, st);
            for (const auto& c : m.clips)
                if (c.type == Clip::Type::Audio) ++preload_.audioFiles;
            for (int i = 0; i < m.numSlots(); ++i) {
                const SlotSpec& spec = m.slots[static_cast<size_t>(i)];
                if (spec.empty()) continue;
                auto it = loaders_.find(spec.kind);
                if (it == loaders_.end()) continue;  // built-ins and unknown kinds load at open
                ++preload_.slots;
                if (it->second.onMessageThread) {
                    SlotLoadResult r;
                    try {
                        r = it->second.loader(spec, sampleRate_, maxBlock_);
                    } catch (const std::exception& e) {
                        r.error = e.what();
                    }
                    if (r.processor)
                        preload_.processors[m.id + "#" + std::to_string(i)] = {spec, std::move(r.processor)};
                    else
                        preload_.errors.push_back(m.id + " slot " + std::to_string(i) + ": " + r.error);
                    continue;
                }
                auto job = std::make_unique<LoadJob>();
                job->preload = true;
                job->generation = preload_.id;
                job->trackId = m.id;
                job->slot = i;
                job->spec = spec;
                job->loader = it->second.loader;
                job->sampleRate = sampleRate_;
                job->maxBlock = maxBlock_;
                ++preload_.pending;
                {
                    std::lock_guard<std::mutex> lock(jobMutex_);
                    jobs_.push_back(std::move(job));
                }
                jobCv_.notify_one();
            }
        }
    } catch (const std::exception& e) {
        preload_ = Preloaded{};
        error = e.what();
        return false;
    }
    return true;
}

Session::PreloadInfo Session::preloadInfo() const {
    PreloadInfo info;
    if (preload_.path.empty()) return info;
    info.path = preload_.projectDir.empty() ? preload_.path : preload_.projectDir;
    info.slots = preload_.slots;
    info.slotsReady = preload_.slots - preload_.pending;
    info.ready = preload_.pending == 0;
    info.audioFiles = preload_.audioFiles;
    info.errors = preload_.errors;
    return info;
}

void Session::pruneAudioCache() {
    // Keep what the project uses; a preload re-reads what it needs.
    std::set<std::string> used;
    for (const auto& m : tracks_)
        for (const auto& c : m.clips)
            if (c.type == Clip::Type::Audio) used.insert(c.file);
    for (auto it = audioCache_.begin(); it != audioCache_.end();) {
        if (used.count(it->first) || !preload_.path.empty()) ++it;
        else it = audioCache_.erase(it);
    }
}

void Session::setShowSafe(bool on) {
    if (showSafe_ == on) return;
    showSafe_ = on;
    notify(SessionEvent::Kind::Show);
}

}  // namespace signalbox
