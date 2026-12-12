// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "signalbox/api/Schema.h"

namespace signalbox::api {

// JSON-RPC error codes. Signalbox's own codes match components/errors in the schema.
namespace errc {
constexpr int ParseError = -32700;
constexpr int InvalidRequest = -32600;
constexpr int MethodNotFound = -32601;
constexpr int InvalidParams = -32602;
constexpr int Internal = -32603;
constexpr int NotFound = 1001;
constexpr int InvalidLink = 1002;
constexpr int Unavailable = 1003;
constexpr int InvalidValue = 1004;
constexpr int Limit = 1005;
constexpr int Failed = 1006;
constexpr int LocalOnly = 1007;
constexpr int InvalidExtension = 1008;
constexpr int Forbidden = 1009;
constexpr int ShowLocked = 1010;
}  // namespace errc

// Thrown by handlers to answer with a JSON-RPC error.
class ApiError : public std::runtime_error {
public:
    ApiError(int code, const std::string& message, json data = nullptr)
        : std::runtime_error(message), code(code), data(std::move(data)) {}
    int code;
    json data;
};

// Who is calling. Connection 0 is "inside the app" (tests, the app itself).
struct CallContext {
    uint64_t connection = 0;
    bool viaOsc = false;
    bool local = true;  // the caller is on this computer (file access allowed)
    std::string peer;   // address of the caller, for logs
    // Set when the caller is an extension that connected with its own token:
    // its id and the permissions its manifest asked for. Calls to methods
    // whose x-permission is not in the set are refused with Forbidden.
    std::string extension;
    std::optional<std::set<std::string>> permissions;
};

// The method table: every method in the schema gets one handler. Calls are
// validated against the schema before a handler sees them, and in debug and
// test builds results are validated too, so a handler can never drift from
// what the docs promise.
class Api {
public:
    using Handler = std::function<json(const json& params, CallContext& ctx)>;

    explicit Api(const Schema& schema = Schema::embedded());

    const Schema& schema() const { return schema_; }

    // Registers the handler for a method. Throws if the schema has no such method.
    void on(const std::string& method, Handler handler);

    // Methods in the schema without a handler. A server must have none.
    std::vector<std::string> unimplemented() const;

    // Validate results against the schema and turn a mismatch into an
    // internal error. On in tests; cheap enough to leave on.
    void setValidateResults(bool on) { validateResults_ = on; }
    // Methods marked x-show-lock are refused while this returns true.
    void setShowLocked(std::function<bool()> locked) { showLocked_ = std::move(locked); }
    // Told each time an extension calls a method that needs a permission:
    // which one, for which method, and whether the call was let through.
    using PermissionUse = std::function<void(const std::string& extension, const std::string& permission,
                                             const std::string& method, bool allowed)>;
    void setPermissionUse(PermissionUse seen) { permissionUse_ = std::move(seen); }

    // Handles one JSON-RPC message (a request, a notification or a batch).
    // Returns the response to send, or null when nothing should be sent.
    json handleMessage(const json& message, CallContext& ctx);

    // Calls a method directly. Throws ApiError.
    json call(const std::string& method, const json& params, CallContext& ctx);

    // Validates an event payload; returns an empty string when it is valid.
    std::string checkEvent(const std::string& event, const json& data) const;

    static json errorResponse(const json& id, int code, const std::string& message, const json& data = nullptr);

private:
    json handleOne(const json& request, CallContext& ctx);

    const Schema& schema_;
    std::map<std::string, Handler> handlers_;
    bool validateResults_ = true;
    std::function<bool()> showLocked_;
    PermissionUse permissionUse_;
};

}  // namespace signalbox::api
