// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <map>
#include <string>
#include <vector>

#include "signalbox/api/Schema.h"

namespace signalbox::api {

// Layouts: where the window's views go and how big things are, saved as
// named presets. A layout is a JSON file:
//
//   { "id": "mixing", "name": "Mixing", "description": "Mixer on the right",
//     "regions": {
//       "left":   { "open": false, "size": 300, "views": [],                  "active": "" },
//       "right":  { "open": true,  "size": 520, "views": ["mix"],             "active": "mix" },
//       "bottom": { "open": false, "size": 360, "views": ["devices", "editor"], "active": "devices" } },
//     "floating": [ { "view": "log", "open": false, "x": 600, "y": 400, "w": 620, "h": 280 } ],
//     "tracks": { "header": "left", "width": 380, "height": 72,
//                 "elements": [ { "id": "name", "row": 1, "align": "left" }, ... ] } }
//
// The middle of the window (the arrangement) and the header (toolbar and
// clocks) are always there. A view sits in the region whose list names it,
// or floats; a view a layout doesn't mention goes to the region it asks for
// and starts closed. Layouts don't change the project, so they can be
// switched at any time, show-safe included.
//
// Layouts come from three places, like themes: built in (layouts/*.json,
// compiled in), the user's folder (~/.signalbox/layouts) and extensions.
// The layout in use is kept, with every change the user makes to it, in
// ~/.signalbox/layout.json, so it comes back after a restart.
class Api;

class LayoutStore {
public:
    struct Options {
        // User layouts are kept here, the layout in use in its parent's
        // layout.json. Empty: ~/.signalbox/layouts. "-": nowhere (tests).
        std::string userDir;
    };

    explicit LayoutStore(Options options = {});

    // Registers the layout.* methods on an Api.
    void bind(Api& api);
    // Goes up by one whenever the layout in use changes (switched, saved, set
    // through the API or by the window). The window compares it to the value
    // after its own changes to see changes made elsewhere.
    int generation() const { return generation_; }
    // Changes since the last call, for the layout.changed event.
    bool takeChanged() {
        const bool c = changedForApi_;
        changedForApi_ = false;
        return c;
    }

    // The regions views can go in, in the order menus list them.
    static const std::vector<std::string>& regions();

    // The layouts there are: [{id, name, description, source, error?}], built-ins first.
    json list() const;
    // A layout with every region filled in. Throws ApiError(NotFound).
    json get(const std::string& id) const;

    // The layout in use, with the user's changes, and the preset it started from.
    const json& current() const { return current_; }
    const std::string& baseId() const { return baseId_; }
    // The user layouts folder ("" when there is none), and a layout's file
    // ("" for built-ins and unknown ids).
    const std::string& userDir() const { return options_.userDir; }
    std::string fileOf(const std::string& id) const {
        const Entry* e = find(id);
        return e && e->source != "built-in" ? e->file : std::string();
    }
    // True when the layout in use differs from its preset.
    bool modified() const;
    // Replaces the layout in use (the window calls this after the user moves
    // or resizes something). Throws ApiError(InvalidValue) when it doesn't check out.
    void setCurrent(const json& layout);
    // Switches to a preset. Throws ApiError(NotFound).
    void apply(const std::string& id);
    // Saves the layout in use as a user preset (replacing one with the same
    // id) and makes it the base. Returns the id.
    std::string saveCurrentAs(const std::string& name);
    // Writes a layout to the user folder. Throws InvalidValue.
    std::string save(const json& layout);
    // Removes a user layout. Throws NotFound, or InvalidValue for built-ins.
    void remove(const std::string& id);

    // Layout files that extensions ship: (extension id, absolute path).
    // Their ids become "<extension id>/<layout id>".
    void setExtensionLayouts(std::vector<std::pair<std::string, std::string>> files);

    // Checks a layout and returns its problems (empty: fine).
    static std::vector<std::string> check(const json& layout);
    // Fills in every region and drops a view listed twice (the first place wins).
    static json normalized(const json& layout);
    // How track headers look when a layout doesn't say: the header on the
    // left, 380 px wide, rows 72 px tall, and every control in two rows.
    static json defaultTracks();
    // The controls a track header can show, by id, with their default widths.
    static const std::vector<std::pair<std::string, int>>& trackElements();
    // An id made from a name: "My Mix!" -> "my-mix".
    static std::string idFromName(const std::string& name);

private:
    struct Entry {
        std::string id, name, description, source, file;
        json doc;
        std::string error;
    };
    void rescan();
    void loadCurrent();
    void saveCurrent() const;
    const Entry* find(const std::string& id) const;

    Options options_;
    std::string currentFile_;
    std::vector<Entry> entries_;
    std::vector<std::pair<std::string, std::string>> extensionFiles_;
    json current_;
    std::string baseId_ = "default";
    int generation_ = 0;
    bool changedForApi_ = false;
    void bump() {
        ++generation_;
        changedForApi_ = true;
    }
};

}  // namespace signalbox::api
