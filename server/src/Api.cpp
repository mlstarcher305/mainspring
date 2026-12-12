// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/api/Api.h"

namespace signalbox::api {

Api::Api(const Schema& schema) : schema_(schema) {}

void Api::on(const std::string& method, Handler handler) {
    if (!schema_.method(method)) throw std::logic_error("method not in the API schema: " + method);
    handlers_[method] = std::move(handler);
}

std::vector<std::string> Api::unimplemented() const {
    std::vector<std::string> out;
    for (const auto& [name, info] : schema_.methods())
        if (!handlers_.count(name)) out.push_back(name);
    return out;
}

json Api::errorResponse(const json& id, int code, const std::string& message, const json& data) {
    json err = {{"code", code}, {"message", message}};
    if (!data.is_null()) err["data"] = data;
    return {{"jsonrpc", "2.0"}, {"id", id}, {"error", err}};
}

json Api::call(const std::string& method, const json& paramsIn, CallContext& ctx) {
    const MethodInfo* info = schema_.method(method);
    if (!info) throw ApiError(errc::MethodNotFound, "Method not found: " + method);
    if (info->localOnly && !ctx.local)
        throw ApiError(errc::LocalOnly, method + " is only allowed from programs on this computer");
    if (info->showLock && showLocked_ && showLocked_())
        throw ApiError(errc::ShowLocked, method + " is refused while show-safe mode is on");
    if (ctx.permissions && !info->permission.empty()) {
        const bool allowed = ctx.permissions->count(info->permission) > 0;
        if (permissionUse_ && !ctx.extension.empty()) permissionUse_(ctx.extension, info->permission, method, allowed);
        if (!allowed)
            throw ApiError(errc::Forbidden,
                           "Extension " + ctx.extension + " has no \"" + info->permission + "\" permission for " + method,
                           json{{"permission", info->permission}});
    }

    // Positional params map onto the declared order.
    json params = json::object();
    if (paramsIn.is_array()) {
        if (paramsIn.size() > info->paramOrder.size())
            throw ApiError(errc::InvalidParams, "Too many parameters for " + method);
        for (size_t i = 0; i < paramsIn.size(); ++i) params[info->paramOrder[i]] = paramsIn[i];
    } else if (paramsIn.is_object()) {
        params = paramsIn;
    } else if (!paramsIn.is_null()) {
        throw ApiError(errc::InvalidParams, "params must be an object or an array");
    }
    if (auto e = schema_.validate(params, info->paramsSchema))
        throw ApiError(errc::InvalidParams, "Invalid params: " + e->message, json{{"path", e->path}});

    auto it = handlers_.find(method);
    if (it == handlers_.end()) throw ApiError(errc::Unavailable, "Not available in this build: " + method);
    json result = it->second(params, ctx);
    if (validateResults_) {
        if (auto e = schema_.validate(result, info->resultSchema))
            throw ApiError(errc::Internal, "Internal error: result does not match the schema: " + e->message,
                           json{{"path", e->path}});
    }
    return result;
}

std::string Api::checkEvent(const std::string& event, const json& data) const {
    const EventInfo* info = schema_.event(event);
    if (!info) return "unknown event " + event;
    if (auto e = schema_.validate(data, info->schema)) return e->path + ": " + e->message;
    return {};
}

json Api::handleOne(const json& req, CallContext& ctx) {
    if (!req.is_object() || req.value("jsonrpc", "") != "2.0" || !req.contains("method") ||
        !req["method"].is_string())
        return errorResponse(req.is_object() && req.contains("id") ? req["id"] : json(nullptr), errc::InvalidRequest,
                             "Invalid request: expected {\"jsonrpc\":\"2.0\",\"method\":...,\"id\":...}");
    const bool notification = !req.contains("id");
    const json id = notification ? json(nullptr) : req["id"];
    if (!id.is_null() && !id.is_string() && !id.is_number())
        return errorResponse(nullptr, errc::InvalidRequest, "id must be a string or a number");
    try {
        json result = call(req["method"].get<std::string>(), req.value("params", json(nullptr)), ctx);
        if (notification) return nullptr;
        return {{"jsonrpc", "2.0"}, {"id", id}, {"result", std::move(result)}};
    } catch (const ApiError& e) {
        if (notification) return nullptr;
        return errorResponse(id, e.code, e.what(), e.data);
    } catch (const std::exception& e) {
        if (notification) return nullptr;
        return errorResponse(id, errc::Internal, std::string("Internal error: ") + e.what());
    }
}

json Api::handleMessage(const json& message, CallContext& ctx) {
    if (message.is_array()) {
        if (message.empty()) return errorResponse(nullptr, errc::InvalidRequest, "Empty batch");
        json out = json::array();
        for (const auto& m : message) {
            json r = handleOne(m, ctx);
            if (!r.is_null()) out.push_back(std::move(r));
        }
        return out.empty() ? json(nullptr) : out;
    }
    return handleOne(message, ctx);
}

}  // namespace signalbox::api
