// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Racks in slots: loading them, changing them in place, and grouping a
// slot's contents into one.
#include <nlohmann/json.hpp>

#include "SessionInternal.h"
#include "signalbox/Rack.h"
#include "signalbox/Session.h"

namespace signalbox {

namespace {

std::string defaultTitle(const std::string& type) { return type == "instrument" ? "Instrument Rack" : "Audio Effect Rack"; }

}  // namespace

SlotLoadResult Session::loadRack(const SlotSpec& spec, double sampleRate, int maxBlock) {
    SlotLoadResult r;
    RackSpec rs;
    if (spec.code.empty()) {
        rs = RackSpec::empty(spec.name == "instrument" ? "instrument" : "audio");
    } else if (!RackSpec::parse(spec.code, rs, r.error)) {
        return r;
    }
    auto rack = std::make_unique<Rack>();
    const bool plainType = spec.name.empty() || spec.name == "audio" || spec.name == "instrument";
    rack->setTitle(plainType ? defaultTitle(rs.type) : spec.name);
    // Devices load here, one after another, with the same loaders as slots.
    auto load = [this, sampleRate, maxBlock](const SlotSpec& child) {
        SlotLoadResult cr;
        auto it = loaders_.find(child.kind);
        if (it == loaders_.end()) {
            cr.error = "nothing can load device kind '" + child.kind + "'";
            return cr;
        }
        return it->second.loader(child, sampleRate, maxBlock);
    };
    if (!rack->apply(rs, load, r.error)) return r;
    r.processor = std::move(rack);
    return r;
}

bool Session::reconcileRack(Processor* p, const SlotSpec& spec, std::string& error) {
    auto* rack = dynamic_cast<Rack*>(p);
    if (!rack) return false;
    RackSpec rs;
    if (spec.code.empty() || !RackSpec::parse(spec.code, rs, error)) return false;
    if (rs.type != rack->spec().type) return false;  // a new rack, loaded whole
    auto load = [this](const SlotSpec& child) {
        SlotLoadResult cr;
        auto it = loaders_.find(child.kind);
        if (it == loaders_.end()) {
            cr.error = "nothing can load device kind '" + child.kind + "'";
            return cr;
        }
        return it->second.loader(child, sampleRate_, maxBlock_);
    };
    return rack->apply(rs, load, error);
}

Processor* Session::stripSlotProcessor(const std::string& strip, int slot) const {
    if (slot < 0) return nullptr;
    if (const TrackModel* m = findModel(strip))
        return static_cast<size_t>(slot) < m->processors.size() ? m->processors[static_cast<size_t>(slot)] : nullptr;
    if (const BusModel* b = mixer_->group(strip))
        return static_cast<size_t>(slot) < b->processors.size() ? b->processors[static_cast<size_t>(slot)] : nullptr;
    return nullptr;
}

bool Session::rack(const std::string& strip, int slot, RackSpec& out) const {
    auto* rack = dynamic_cast<Rack*>(stripSlotProcessor(strip, slot));
    if (!rack) return false;
    out = rack->spec();
    return true;
}

std::map<std::string, std::string> Session::rackErrors(const std::string& strip, int slot) const {
    auto* rack = dynamic_cast<Rack*>(stripSlotProcessor(strip, slot));
    return rack ? rack->deviceErrors() : std::map<std::string, std::string>{};
}

bool Session::setRack(const std::string& strip, int slot, const RackSpec& spec, std::string& error) {
    EditScope editScope(*this, "Rack");
    RackSpec checked;
    if (!RackSpec::parse(spec.toJson(), checked, error)) return false;
    SlotSpec current;
    bool isTrack = false;
    if (const TrackModel* m = findModel(strip)) {
        isTrack = true;
        if (slot >= 0 && static_cast<size_t>(slot) < m->slots.size()) current = m->slots[static_cast<size_t>(slot)];
    } else if (const BusModel* b = mixer_->group(strip)) {
        if (slot >= 0 && static_cast<size_t>(slot) < b->slots.size()) current = b->slots[static_cast<size_t>(slot)];
    } else {
        error = "no track or group " + strip;
        return false;
    }
    SlotSpec next;
    next.kind = "rack";
    next.name = current.kind == "rack" && !current.name.empty() ? current.name : defaultTitle(spec.type);
    next.code = spec.toJson();
    if (isTrack) {
        if (!setSlot(strip, slot, next)) {
            const TrackModel* m = findModel(strip);
            error = m && static_cast<size_t>(slot) < m->slotErrors.size() && !m->slotErrors[static_cast<size_t>(slot)].empty()
                        ? m->slotErrors[static_cast<size_t>(slot)]
                        : "could not change the rack";
            return false;
        }
        return true;
    }
    return setBusSlot(strip, slot, next, error);
}

bool Session::groupIntoRack(const std::string& strip, int slot, std::string& error) {
    EditScope editScope(*this, "Group into rack");
    SessionMixer::Ref r = SessionMixer::find(*this, strip);
    if (!r.model || slot < 0 || slot >= static_cast<int>(r.slots.size())) {
        error = "no slot " + std::to_string(slot) + " on " + strip;
        return false;
    }
    SlotSpec current;
    Processor* p = stripSlotProcessor(strip, slot);
    if (r.isTrack) current = findModel(strip)->slots[static_cast<size_t>(slot)];
    else current = r.bus->slots[static_cast<size_t>(slot)];
    if (current.empty()) {
        error = "that slot is empty";
        return false;
    }
    if (current.kind == "rack") {
        error = "that is a rack already";
        return false;
    }
    // Its settings go with it.
    if (p) {
        std::string state = p->saveState();
        if (!state.empty()) current.state = std::move(state);
    }
    const bool instrument = r.isTrack && slot == kInstrumentSlot;
    RackSpec rs = RackSpec::empty(instrument ? "instrument" : "audio");
    const std::string dev = rs.newId("d");
    rs.chains[0].devices.push_back({dev, current});

    // Parameter values, automation and controls follow it into the rack.
    StripModel& m = *r.model;
    const std::string prefix = std::to_string(slot) + ":";
    std::map<std::string, float> params;
    for (const auto& [key, value] : m.params)
        params[key.rfind(prefix, 0) == 0 ? prefix + dev + "." + key.substr(prefix.size()) : key] = value;
    m.params = params;
    const std::string target = "param:" + prefix;
    auto remap = [&](const std::string& t) {
        return t.rfind(target, 0) == 0 ? target + dev + "." + t.substr(target.size()) : t;
    };
    for (auto& lane : m.lanes) lane.target = remap(lane.target);
    for (auto& mod : m.modulators)
        for (auto& route : mod.routes) route.target = remap(route.target);
    for (auto* list : {&mixer_->pinned, &mixer_->declared}) {
        auto it = list->find(strip);
        if (it == list->end()) continue;
        for (auto& c : it->second) {
            if (c.id == c.target) c.id = remap(c.id);
            c.target = remap(c.target);
        }
    }
    SlotSpec next;
    next.kind = "rack";
    next.name = defaultTitle(rs.type);
    next.code = rs.toJson();
    if (r.isTrack) {
        if (!setSlot(strip, slot, next)) {
            error = "could not load the rack";
            return false;
        }
    } else if (!setBusSlot(strip, slot, next, error)) {
        return false;
    }
    SessionMixer::push(*this, strip);
    markDirty();
    notify(SessionEvent::Kind::Mixer, strip);
    return true;
}

}  // namespace signalbox
