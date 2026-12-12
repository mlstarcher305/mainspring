// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Drum racks in slots: loading them (slot kind "drums"), changing their kit
// in place, reading pads with their sound values, and hitting pads.
#include <filesystem>

#include "SessionInternal.h"
#include "signalbox/DrumRack.h"
#include "signalbox/Session.h"

namespace signalbox {

namespace {

// The kit a slot spec describes: kit JSON in `code`, or a built-in kit's id
// there ("boom"), or a folder of WAV files in `path`; empty pads otherwise.
bool kitOf(const SlotSpec& spec, DrumKit& kit, std::string& error) {
    if (!spec.code.empty() && spec.code.front() == '{') return DrumKit::parse(spec.code, kit, error);
    if (!spec.code.empty()) {
        if (DrumKit::preset(spec.code, kit)) return true;
        error = "no built-in drum kit called " + spec.code;
        return false;
    }
    std::error_code ec;
    if (!spec.path.empty() && std::filesystem::is_directory(spec.path, ec)) return DrumKit::fromFolder(spec.path, kit, error);
    kit = DrumKit::empty(1);
    return true;
}

std::string keyOf(int slot, const std::string& id) { return std::to_string(slot) + ":" + id; }

}  // namespace

DrumRack::LoadEffect Session::padEffectLoader(double sampleRate, int maxBlock) {
    return [this, sampleRate, maxBlock](const PadEffect& e, std::string& error) -> std::unique_ptr<Processor> {
        auto it = loaders_.find(e.kind);
        if (it == loaders_.end()) {
            error = "nothing can load effect kind '" + e.kind + "'";
            return nullptr;
        }
        SlotSpec spec;
        spec.kind = e.kind;
        spec.name = e.name;
        spec.path = e.path;
        spec.code = e.code;
        spec.pluginId = e.pluginId;
        spec.sandbox = e.sandbox;
        SlotLoadResult r = it->second.loader(spec, sampleRate, maxBlock);
        error = r.error;
        return std::move(r.processor);
    };
}

SlotLoadResult loadDrumSlot(const SlotSpec& spec, const DrumRack::LoadEffect& load) {
    SlotLoadResult r;
    DrumKit kit;
    if (!kitOf(spec, kit, r.error)) return r;
    auto rack = std::make_unique<DrumRack>();
    rack->setTitle(!spec.name.empty() ? spec.name : kit.name);
    rack->apply(kit, load);
    r.processor = std::move(rack);
    return r;
}

bool applyDrumSlot(Processor* p, const SlotSpec& spec, const DrumRack::LoadEffect& load) {
    auto* rack = dynamic_cast<DrumRack*>(p);
    if (!rack) return false;
    DrumKit kit;
    std::string error;
    if (!kitOf(spec, kit, error)) return false;
    rack->setTitle(!spec.name.empty() ? spec.name : kit.name);
    rack->apply(kit, load);
    return true;
}

int Session::drumSlot(const std::string& trackId) const {
    const TrackModel* m = findModel(trackId);
    if (!m) return -1;
    for (size_t i = 0; i < m->slots.size(); ++i)
        if (m->slots[i].kind == "drums") return static_cast<int>(i);
    return -1;
}

bool Session::drumKit(const std::string& trackId, int slot, DrumKit& out) const {
    const TrackModel* m = findModel(trackId);
    if (!m || slot < 0 || slot >= m->numSlots()) return false;
    auto* rack = dynamic_cast<DrumRack*>(m->processors[static_cast<size_t>(slot)]);
    if (!rack) return false;
    out = rack->kit();
    // Sound values: the parameters' values now.
    for (const auto& pv : parameters(trackId, slot)) {
        const std::string& id = pv.info.id;
        if (id == "volume") {
            out.volume = pv.value;
            continue;
        }
        const auto dot = id.find('.');
        if (id.size() < 2 || id[0] != 'p' || dot == std::string::npos) continue;
        const int pad = std::atoi(id.substr(1, dot - 1).c_str()) - 1;
        if (pad < 0 || pad >= static_cast<int>(out.pads.size())) continue;
        DrumKit::setPadValue(out.pads[static_cast<size_t>(pad)], id.substr(dot + 1), pv.value);
    }
    return true;
}

bool Session::setDrumKit(const std::string& trackId, int slot, const DrumKit& in, bool resetSound, std::string& error) {
    EditScope editScope(*this, "Drum kit");
    TrackModel* m = findModel(trackId);
    if (!m) {
        error = "no track " + trackId;
        return false;
    }
    if (slot < 0 || slot >= kMaxSlots) {
        error = "no slot " + std::to_string(slot);
        return false;
    }
    DrumKit kit = in;
    kit.fit();
    if (resetSound) {
        auto& params = mixer_->tracks[trackId].params;
        const std::string prefix = std::to_string(slot) + ":";
        for (auto it = params.begin(); it != params.end();) {
            const std::string id = it->first.rfind(prefix, 0) == 0 ? it->first.substr(prefix.size()) : std::string();
            if (id == "volume" || (id.size() > 1 && id[0] == 'p' && id.find('.') != std::string::npos))
                it = params.erase(it);
            else
                ++it;
        }
    } else {
        // Values set by hand stay theirs: change those through the parameters,
        // so what the kit says and what plays agree.
        auto& params = mixer_->tracks[trackId].params;
        for (size_t i = 0; i < kit.pads.size(); ++i)
            for (const auto& n : DrumKit::padParams()) {
                auto it = params.find(keyOf(slot, "p" + std::to_string(i + 1) + "." + n));
                if (it != params.end()) it->second = DrumKit::padValue(kit.pads[i], n);
            }
        auto it = params.find(keyOf(slot, "volume"));
        if (it != params.end()) it->second = kit.volume;
    }
    SlotSpec spec;
    spec.kind = "drums";
    const SlotSpec* current = slot < m->numSlots() ? &m->slots[static_cast<size_t>(slot)] : nullptr;
    spec.name = current && current->kind == "drums" && !current->name.empty() ? current->name : kit.name;
    spec.code = kit.toJson();
    if (!setSlot(trackId, slot, spec)) {
        m = findModel(trackId);
        error = m && slot < m->numSlots() && !m->slotErrors[static_cast<size_t>(slot)].empty()
                    ? m->slotErrors[static_cast<size_t>(slot)]
                    : "could not load the drum rack";
        return false;
    }
    return true;
}

bool Session::setDrumPad(const std::string& trackId, int slot, int index, const DrumPad& pad, std::string& error) {
    EditScope editScope(*this, "Drum pad");
    DrumKit kit;
    if (!drumKit(trackId, slot, kit)) {
        error = "no drum rack in slot " + std::to_string(slot) + " of " + trackId;
        return false;
    }
    if (index < 0 || index >= static_cast<int>(kit.pads.size())) {
        error = "no pad " + std::to_string(index);
        return false;
    }
    kit.pads[static_cast<size_t>(index)] = pad;
    // Values set by hand follow the new ones (see setDrumKit), the rest come
    // from the kit itself.
    return setDrumKit(trackId, slot, kit, false, error);
}

std::vector<Session::PadInfo> Session::pads(const std::string& trackId, int slot) const {
    std::vector<PadInfo> out;
    DrumKit kit;
    if (!drumKit(trackId, slot, kit)) return out;
    auto* rack = dynamic_cast<DrumRack*>(findModel(trackId)->processors[static_cast<size_t>(slot)]);
    const auto& errors = rack->padErrors();
    for (size_t i = 0; i < kit.pads.size(); ++i) {
        PadInfo p;
        p.index = static_cast<int>(i);
        p.pad = kit.pads[i];
        auto e = errors.find(static_cast<int>(i));
        if (e != errors.end()) p.error = e->second;
        // An effect that did not load, when the pad itself is fine.
        const std::string fxId = "p" + std::to_string(i + 1) + ".fx";
        for (const auto& [id, why] : rack->effectErrors())
            if (p.error.empty() && id.rfind(fxId, 0) == 0) p.error = "effect " + id.substr(fxId.size()) + ": " + why;
        const auto a = rack->activity(static_cast<int>(i));
        p.hits = a.hits;
        p.playing = a.playing;
        p.peak = a.peak;
        out.push_back(std::move(p));
    }
    return out;
}

bool Session::hitPad(const std::string& trackId, int slot, int pad, float velocity) {
    const TrackModel* m = findModel(trackId);
    if (!m || slot < 0 || slot >= m->numSlots()) return false;
    auto* rack = dynamic_cast<DrumRack*>(m->processors[static_cast<size_t>(slot)]);
    if (!rack || pad < 0 || pad >= static_cast<int>(rack->kit().pads.size())) return false;
    if (velocity > 0.0f) rack->hit(pad, velocity);
    else rack->release(pad);
    return true;
}

}  // namespace signalbox
