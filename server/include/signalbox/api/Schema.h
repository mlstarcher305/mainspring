// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

namespace signalbox::api {

using json = nlohmann::json;

// The API schema (api/signalbox.openrpc.json), compiled into the server so
// that what the server accepts is exactly what the docs and the SDK describe.
const std::string& embeddedSchemaText();

struct ValidationError {
    std::string path;     // JSON pointer into the validated value, "" for the root
    std::string message;  // plain English
};

// A small JSON Schema validator covering the keywords the Signalbox schema
// uses: type, enum, const, required, properties, additionalProperties, items,
// minItems, maxItems, minLength, maxLength, minimum, maximum,
// exclusiveMinimum, exclusiveMaximum, oneOf, anyOf and local $ref. Unknown
// keywords are ignored. The generators refuse a schema that uses others.
class SchemaValidator {
public:
    explicit SchemaValidator(const json* root) : root_(root) {}
    std::optional<ValidationError> validate(const json& value, const json& schema) const;

private:
    std::optional<ValidationError> check(const json& v, const json& s, const std::string& path, int depth) const;
    const json& resolve(const json& s) const;
    const json* root_;
};

struct MethodInfo {
    std::string name;
    json paramsSchema;                     // an object schema built from the params list
    std::vector<std::string> paramOrder;   // declared order, used for positional params
    json resultSchema;
    bool osc = false;                      // reachable over OSC
    std::vector<std::string> oscArgs;      // parameter names in OSC argument order
    std::string permission;                // x-permission: what an extension needs to call it ("" = anyone)
    bool localOnly = false;                // x-local-only
    bool showLock = false;                 // x-show-lock: refused while show-safe mode is on
};

struct EventInfo {
    std::string name;
    json schema;
};

class Schema {
public:
    explicit Schema(json document);
    static const Schema& embedded();

    const json& document() const { return doc_; }
    std::string version() const { return doc_["info"]["version"].get<std::string>(); }
    const MethodInfo* method(const std::string& name) const;
    const std::map<std::string, MethodInfo>& methods() const { return methods_; }
    const EventInfo* event(const std::string& name) const;
    const std::map<std::string, EventInfo>& events() const { return events_; }

    std::optional<ValidationError> validate(const json& value, const json& schema) const {
        return SchemaValidator(&doc_).validate(value, schema);
    }

    // The OSC address of a method: /signalbox/clocks/setTempo for clocks.setTempo.
    static std::string oscAddressFor(const std::string& method);
    // The method for an OSC address, or nullptr.
    const MethodInfo* methodForOscAddress(const std::string& address) const;

private:
    json doc_;
    std::map<std::string, MethodInfo> methods_;
    std::map<std::string, EventInfo> events_;
};

}  // namespace signalbox::api
