// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/api/Schema.h"

#include <cmath>
#include <stdexcept>

#include "SignalboxApiSchema.h"  // generated at build time from api/signalbox.openrpc.json

namespace signalbox::api {

const std::string& embeddedSchemaText() {
    static const std::string text(kSignalboxApiSchema);
    return text;
}

namespace {

std::string typeOf(const json& v) {
    switch (v.type()) {
        case json::value_t::null: return "null";
        case json::value_t::boolean: return "boolean";
        case json::value_t::number_integer:
        case json::value_t::number_unsigned: return "integer";
        case json::value_t::number_float: return "number";
        case json::value_t::string: return "string";
        case json::value_t::array: return "array";
        case json::value_t::object: return "object";
        default: return "unknown";
    }
}

bool isType(const json& v, const std::string& t) {
    if (t == "number") return v.is_number();
    if (t == "integer") {
        if (v.is_number_integer()) return true;
        if (v.is_number_float()) {
            const double d = v.get<double>();
            return std::isfinite(d) && std::floor(d) == d && std::fabs(d) < 9.0e15;
        }
        return false;
    }
    if (t == "null") return v.is_null();
    if (t == "boolean") return v.is_boolean();
    if (t == "string") return v.is_string();
    if (t == "array") return v.is_array();
    if (t == "object") return v.is_object();
    return false;
}

std::string pointerEscape(const std::string& key) {
    std::string out;
    for (char c : key) {
        if (c == '~') out += "~0";
        else if (c == '/') out += "~1";
        else out += c;
    }
    return out;
}

std::string shortJson(const json& v) {
    std::string s = v.dump();
    if (s.size() > 60) s = s.substr(0, 57) + "...";
    return s;
}

// JSON numbers: 2 and 2.0 must compare equal for enum and const.
bool jsonEqual(const json& a, const json& b) {
    if (a.is_number() && b.is_number()) return a.get<double>() == b.get<double>();
    return a == b;
}

}  // namespace

const json& SchemaValidator::resolve(const json& s) const {
    const json* cur = &s;
    for (int hops = 0; cur->is_object() && cur->contains("$ref"); ++hops) {
        if (hops > 32) throw std::runtime_error("$ref loop in schema");
        const std::string ref = (*cur)["$ref"].get<std::string>();
        if (ref.rfind("#/", 0) != 0 || !root_) throw std::runtime_error("only local $ref is supported: " + ref);
        cur = &root_->at(json::json_pointer(ref.substr(1)));
    }
    return *cur;
}

std::optional<ValidationError> SchemaValidator::validate(const json& value, const json& schema) const {
    return check(value, schema, "", 0);
}

std::optional<ValidationError> SchemaValidator::check(const json& v, const json& sIn, const std::string& path,
                                                      int depth) const {
    if (depth > 64) return ValidationError{path, "value is nested too deeply"};
    if (sIn.is_boolean()) {
        if (sIn.get<bool>()) return std::nullopt;
        return ValidationError{path, "no value is allowed here"};
    }
    const json& s = resolve(sIn);
    if (!s.is_object()) return std::nullopt;
    const std::string where = path.empty() ? "the value" : path;

    if (auto it = s.find("type"); it != s.end()) {
        bool ok = false;
        std::string expected;
        if (it->is_string()) {
            ok = isType(v, it->get<std::string>());
            expected = it->get<std::string>();
        } else {
            for (const auto& t : *it) {
                ok = ok || isType(v, t.get<std::string>());
                expected += (expected.empty() ? "" : " or ") + t.get<std::string>();
            }
        }
        if (!ok) return ValidationError{path, where + " must be " + expected + ", not " + typeOf(v)};
    }
    if (auto it = s.find("const"); it != s.end() && !jsonEqual(v, *it))
        return ValidationError{path, where + " must be " + it->dump()};
    if (auto it = s.find("enum"); it != s.end()) {
        bool found = false;
        for (const auto& e : *it) found = found || jsonEqual(v, e);
        if (!found) return ValidationError{path, where + " must be one of " + it->dump() + ", not " + shortJson(v)};
    }
    if (v.is_number()) {
        const double d = v.get<double>();
        if (auto it = s.find("minimum"); it != s.end() && d < it->get<double>())
            return ValidationError{path, where + " must be at least " + it->dump()};
        if (auto it = s.find("maximum"); it != s.end() && d > it->get<double>())
            return ValidationError{path, where + " must be at most " + it->dump()};
        if (auto it = s.find("exclusiveMinimum"); it != s.end() && d <= it->get<double>())
            return ValidationError{path, where + " must be more than " + it->dump()};
        if (auto it = s.find("exclusiveMaximum"); it != s.end() && d >= it->get<double>())
            return ValidationError{path, where + " must be less than " + it->dump()};
    }
    if (v.is_string()) {
        // Length in code points, as JSON Schema defines it.
        size_t n = 0;
        for (unsigned char c : v.get_ref<const std::string&>()) n += (c & 0xC0) != 0x80;
        if (auto it = s.find("minLength"); it != s.end() && n < it->get<size_t>())
            return ValidationError{path, where + " must be at least " + it->dump() + " characters"};
        if (auto it = s.find("maxLength"); it != s.end() && n > it->get<size_t>())
            return ValidationError{path, where + " must be at most " + it->dump() + " characters"};
    }
    if (v.is_array()) {
        if (auto it = s.find("minItems"); it != s.end() && v.size() < it->get<size_t>())
            return ValidationError{path, where + " must have at least " + it->dump() + " items"};
        if (auto it = s.find("maxItems"); it != s.end() && v.size() > it->get<size_t>())
            return ValidationError{path, where + " must have at most " + it->dump() + " items"};
        if (auto it = s.find("items"); it != s.end()) {
            for (size_t i = 0; i < v.size(); ++i)
                if (auto e = check(v[i], *it, path + "/" + std::to_string(i), depth + 1)) return e;
        }
    }
    if (v.is_object()) {
        if (auto it = s.find("required"); it != s.end()) {
            for (const auto& r : *it) {
                const auto key = r.get<std::string>();
                if (!v.contains(key)) return ValidationError{path + "/" + pointerEscape(key), "'" + key + "' is required"};
            }
        }
        const json* props = nullptr;
        if (auto it = s.find("properties"); it != s.end()) props = &*it;
        for (const auto& [key, val] : v.items()) {
            const std::string p = path + "/" + pointerEscape(key);
            if (props && props->contains(key)) {
                if (auto e = check(val, (*props)[key], p, depth + 1)) return e;
            } else if (auto ap = s.find("additionalProperties"); ap != s.end()) {
                if (ap->is_boolean() && !ap->get<bool>())
                    return ValidationError{p, "'" + key + "' is not a known property"};
                if (auto e = check(val, *ap, p, depth + 1)) return e;
            }
        }
    }
    if (auto it = s.find("oneOf"); it != s.end()) {
        int matches = 0;
        std::optional<ValidationError> first;
        for (const auto& sub : *it) {
            auto e = check(v, sub, path, depth + 1);
            if (!e) ++matches;
            else if (!first) first = e;
        }
        if (matches != 1)
            return matches == 0 ? first : ValidationError{path, where + " matches more than one allowed form"};
    }
    if (auto it = s.find("anyOf"); it != s.end()) {
        std::optional<ValidationError> first;
        bool any = false;
        for (const auto& sub : *it) {
            auto e = check(v, sub, path, depth + 1);
            if (!e) { any = true; break; }
            if (!first) first = e;
        }
        if (!any) return first;
    }
    return std::nullopt;
}

// ------------------------------------------------------------------ Schema

Schema::Schema(json document) : doc_(std::move(document)) {
    for (const auto& m : doc_.at("methods")) {
        MethodInfo info;
        info.name = m.at("name").get<std::string>();
        json props = json::object();
        json required = json::array();
        for (const auto& p : m.at("params")) {
            const auto name = p.at("name").get<std::string>();
            props[name] = p.at("schema");
            info.paramOrder.push_back(name);
            if (p.value("required", false)) required.push_back(name);
        }
        info.paramsSchema = {{"type", "object"}, {"properties", props}, {"required", required},
                             {"additionalProperties", false}};
        info.resultSchema = m.at("result").at("schema");
        if (auto it = m.find("x-osc"); it != m.end() && it->is_object()) {
            info.osc = true;
            for (const auto& a : it->value("args", json::array())) info.oscArgs.push_back(a.get<std::string>());
        }
        info.permission = m.value("x-permission", std::string());
        info.localOnly = m.value("x-local-only", false);
        info.showLock = m.value("x-show-lock", false);
        methods_[info.name] = std::move(info);
    }
    for (const auto& e : doc_.value("x-events", json::array())) {
        EventInfo info{e.at("name").get<std::string>(), e.at("schema")};
        events_[info.name] = std::move(info);
    }
}

const Schema& Schema::embedded() {
    static const Schema s(json::parse(embeddedSchemaText()));
    return s;
}

const MethodInfo* Schema::method(const std::string& name) const {
    auto it = methods_.find(name);
    return it == methods_.end() ? nullptr : &it->second;
}

const EventInfo* Schema::event(const std::string& name) const {
    auto it = events_.find(name);
    return it == events_.end() ? nullptr : &it->second;
}

std::string Schema::oscAddressFor(const std::string& method) {
    std::string a = "/signalbox/" + method;
    for (size_t i = 12; i < a.size(); ++i)
        if (a[i] == '.') a[i] = '/';
    return a;
}

const MethodInfo* Schema::methodForOscAddress(const std::string& address) const {
    const std::string prefix = "/signalbox/";
    if (address.rfind(prefix, 0) != 0) return nullptr;
    std::string name = address.substr(prefix.size());
    for (auto& c : name)
        if (c == '/') c = '.';
    const MethodInfo* m = method(name);
    return (m && m->osc) ? m : nullptr;
}

}  // namespace signalbox::api
