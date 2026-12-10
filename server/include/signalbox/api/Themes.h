// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "signalbox/api/Schema.h"

namespace signalbox::api {

class Api;

// Themes: named sets of colour, font and size tokens (ThemeTokens.h) that
// the app draws everything with.
//
// A theme is a JSON file:
//   { "id": "neon", "name": "Neon", "base": "dark",
//     "colors": { "accent": "#ff2bd6" }, "fonts": {}, "metrics": { "radius": 0 } }
// Tokens a theme leaves out come from its base theme (default: the built-in
// dark theme), so a theme can change one colour or all of them.
//
// Themes come from three places: built in (themes/*.json, compiled in),
// the user's themes folder (~/.signalbox/themes, edited by hand or saved
// with theme.save), and extensions (the "themes" list in their manifest).
// Files are checked every second, and when the theme in use changes on
// disk the app redraws with it, so a theme can be edited live.
class ThemeStore {
public:
    struct Options {
        // User themes are kept here, and the chosen theme in its parent's
        // settings file. Empty: ~/.signalbox/themes. "-": nowhere (tests).
        std::string userDir;
    };

    explicit ThemeStore(Options options = {});

    // Registers the theme.* methods on an Api.
    void bind(Api& api);

    // The themes there are: [{id, name, source, dark, error?}], built-ins first.
    json list() const;
    // A theme with every token filled in. Throws ApiError(NotFound).
    json resolved(const std::string& id) const;
    // The theme in use, resolved.
    json active() const { return resolved(activeId_); }
    const std::string& activeId() const { return activeId_; }
    // Switches theme and remembers the choice. Throws ApiError(NotFound).
    void setActive(const std::string& id);
    // Writes a theme to the user folder (replacing one with the same id) and
    // returns its id. Throws ApiError(InvalidValue) when it doesn't check out.
    std::string save(const json& theme);
    // Removes a user theme. Throws NotFound, or InvalidValue for built-ins.
    void remove(const std::string& id);
    // The user themes folder ("" when there is none), and a theme's file
    // ("" for built-ins and unknown ids).
    const std::string& userDir() const { return options_.userDir; }
    std::string fileOf(const std::string& id) const {
        const Entry* e = find(id);
        return e && e->source != "built-in" ? e->file : std::string();
    }

    // Every token: [{group, name, default, description}].
    static json tokens();
    // Checks a theme and returns its problems (empty: fine). Unknown tokens
    // and bad values are problems; missing tokens are not.
    static std::vector<std::string> check(const json& theme);
    // "#RGB", "#RRGGBB" or "#RRGGBBAA" to 0xAARRGGBB.
    static bool parseColour(const std::string& text, uint32_t& argb);

    // Theme files that extensions ship: (extension id, absolute path).
    // Their theme ids become "<extension id>/<theme id>".
    void setExtensionThemes(std::vector<std::pair<std::string, std::string>> files);

    // Owner thread, often: rescans files about once a second and calls
    // listeners when the active theme's tokens changed (or it was switched).
    void poll();
    // Called with the active theme, resolved, whenever it changes.
    int addListener(std::function<void(const json&)> fn);
    void removeListener(int id);
    // Changes since the last call, for the theme.changed event.
    bool takeChanged() {
        const bool c = changedForApi_;
        changedForApi_ = false;
        return c;
    }

private:
    struct Entry {
        std::string id, name, source, file;
        json doc;           // as written
        std::string error;  // why it can't be used, if it can't
        int64_t stamp = 0;
    };
    void rescan();
    void loadSettings();
    void saveSettings() const;
    const Entry* find(const std::string& id) const;
    json resolve(const Entry& e, int depth) const;
    void fireIfChanged(bool force);

    Options options_;
    std::string settingsFile_;
    std::vector<Entry> entries_;
    std::vector<std::pair<std::string, std::string>> extensionFiles_;
    std::string activeId_ = "dark";
    std::string lastActiveJson_;
    int64_t lastScanMs_ = 0;
    std::map<int, std::function<void(const json&)>> listeners_;
    int nextListener_ = 1;
    bool changedForApi_ = false;
};

}  // namespace signalbox::api
