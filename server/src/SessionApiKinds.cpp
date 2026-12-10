// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The kinds.* methods: list, register, turn on and off and reload track kinds.
#include <filesystem>
#include <fstream>
#include <sstream>

#include "signalbox/api/Api.h"
#include "signalbox/api/SessionApi.h"

namespace signalbox::api {

namespace fs = std::filesystem;

json SessionApi::kindJson(const TrackKindDef& d) const {
    json j = TrackKinds::toJson(d);
    j["enabled"] = session_.kinds().enabled(d.id);
    j["replaces"] = session_.kinds().replaced(d.id) != nullptr;
    // Who registered it over the API is a connection, not something to show.
    if (d.owner.rfind("conn:", 0) == 0) j["owner"] = "client";
    if (!j.contains("controls")) j["controls"] = json::array();
    if (!j.contains("signal")) j["signal"] = nullptr;
    return j;
}

int loadKindsFolder(Session& session, const std::string& folder, std::vector<std::string>& errors) {
    if (folder.empty()) return 0;
    // Which kinds are turned off is remembered next to the packages.
    std::ifstream in(fs::path(folder) / "settings.json");
    if (in) {
        std::stringstream ss;
        ss << in.rdbuf();
        const json j = json::parse(ss.str(), nullptr, false);
        if (j.is_object() && j.contains("disabled") && j["disabled"].is_array()) {
            std::vector<std::string> ids;
            for (const auto& id : j["disabled"])
                if (id.is_string()) ids.push_back(id.get<std::string>());
            session.setDisabledKinds(ids);
        }
    }
    return session.loadKindFolder(folder, errors);
}

void saveKindSettings(const Session& session, const std::string& folder) {
    if (folder.empty()) return;
    std::error_code ec;
    fs::create_directories(folder, ec);
    std::ofstream out(fs::path(folder) / "settings.json", std::ios::trunc);
    out << json{{"disabled", session.kinds().disabled()}}.dump(2) << "\n";
}

void SessionApi::bindKinds() {
    auto findKind = [this](const json& id) -> const TrackKindDef& {
        const std::string k = id.get<std::string>();
        const TrackKindDef* d = session_.kinds().find(k);
        if (!d) throw ApiError(errc::NotFound, "No track kind " + k);
        return *d;
    };
    auto list = [this] {
        json out = json::array();
        for (const auto& d : session_.kinds().list()) out.push_back(kindJson(d));
        return out;
    };

    api_.on("kinds.list", [list](const json&, CallContext&) { return json{{"kinds", list()}}; });
    api_.on("kinds.get", [this, findKind](const json& p, CallContext&) { return kindJson(findKind(p["kind"])); });

    api_.on("kinds.register", [this](const json& p, CallContext& ctx) {
        TrackKindDef d;
        std::string error;
        if (!TrackKinds::parse(p["kind"], d, error)) throw ApiError(errc::InvalidValue, error);
        // Starting slots load like slots.set: files and plugins follow its rules.
        for (const auto& s : d.slots) {
            json sp = {{"kind", s.kind}, {"name", s.name}, {"path", s.path}, {"code", s.code}, {"pluginId", s.pluginId}};
            slotSpecFrom(sp, ctx);
            if (!s.path.empty() && !fs::path(s.path).is_absolute())
                throw ApiError(errc::InvalidValue, "A registered kind's slot paths must be absolute; use a kind folder for relative ones");
        }
        d.owner = "conn:" + std::to_string(ctx.connection);
        if (!session_.registerKind(d, error)) throw ApiError(errc::InvalidValue, error);
        return kindJson(*session_.kinds().find(d.id));
    });

    api_.on("kinds.unregister", [this](const json& p, CallContext& ctx) {
        const std::string id = p["kind"].get<std::string>();
        const TrackKindDef* d = session_.kinds().find(id);
        const std::string owner = "conn:" + std::to_string(ctx.connection);
        if (!d || d->owner != owner) throw ApiError(errc::NotFound, "You registered no track kind " + id);
        // Only this connection's layer of that id goes; whatever it covered shows again.
        session_.unregisterKind(id, owner);
        return json{{"removed", id}};
    });

    api_.on("kinds.setEnabled", [this, findKind](const json& p, CallContext&) {
        const TrackKindDef& d = findKind(p["kind"]);
        const std::string id = d.id;
        session_.setKindEnabled(id, p["enabled"].get<bool>());
        saveKindSettings(session_, kindsFolder_);
        return kindJson(*session_.kinds().find(id));
    });

    api_.on("kinds.reload", [this, list](const json&, CallContext&) {
        std::vector<std::string> errors;
        loadKindsFolder(session_, kindsFolder_, errors);
        return json{{"folder", kindsFolder_}, {"kinds", list()}, {"errors", errors}};
    });
}

}  // namespace signalbox::api
