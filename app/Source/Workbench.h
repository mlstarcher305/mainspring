// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "FloatingPanel.h"
#include "Icons.h"

namespace signalbox::app {

// One thing the window can show beside the arrangement: the mixer, the
// device chain, the clip editor, the log, an extension's panel. Built-in
// views and extensions register views the same way, and any view can be
// put in any region or float.
struct ViewSpec {
    std::string id;              // "mix", "devices", "editor", "log", "<extension id>/<view>"
    juce::String title;          // in tabs, menus and floating title bars
    std::string defaultRegion = "bottom";  // "left", "right", "bottom" or "floating"
    // Makes or returns the view's component. The owner keeps it alive for as
    // long as the view is registered; the workbench only parents and sizes it.
    std::function<juce::Component*()> component;
    std::function<juce::String()> titleNow;  // optional: a title that changes
    std::function<bool()> available;         // optional: false while it has nothing to show
    // The icon on the rails' icon strips (a name from Icons.h); empty draws
    // the title's first letter.
    juce::String icon;
};

// The window's regions, VS Code and JetBrains style: the header (toolbar and
// clocks) on top, the arrangement in the middle, a left rail, a right rail
// and a bottom dock around it, floating panels above it, and one modal at a
// time above everything.
//
// A region holds views as tabs and shows one of them. Where every view is,
// which tab is showing and how big each region is make up the layout (see
// api/Layouts.h), which the window keeps in the LayoutStore so it can be
// saved as a named preset and switched.
//
//   +------------------------------------------------+
//   | header                                              |
//   +--+--------+-------------------------+---------+--+
//   |  | left   | arrangement (the centre)| right   |  |
//   |  | rail   |                         | rail    |  |
//   |  |        +-------------------------+         |  |
//   |  |        | bottom dock             |         |  |
//   +--+--------+-------------------------+---------+--+
//   the icon strips on the far left and right, and the tab strip along the
//   bottom, stay when their region is closed: one entry per view placed
//   there, click to open it, click again to close the region
//         floating panels and the modal float above
class Workbench final : public juce::Component {
public:
    Workbench();
    ~Workbench() override;

    void setHeader(juce::Component* header, std::function<int()> height);
    void setCentre(juce::Component* centre);

    // Views. Registering one that is already there replaces it.
    void registerView(ViewSpec spec);
    void unregisterView(const std::string& id);
    const ViewSpec* view(const std::string& id) const;
    std::vector<std::string> viewIds() const;  // in the order they were registered

    // The layout, in the format of api/Layouts.h. setLayout keeps what it
    // doesn't know (views of extensions that aren't installed), so a layout
    // goes back out as it came in.
    void setLayout(const nlohmann::json& layout);
    nlohmann::json layout() const;
    // A top-level part of the layout this class keeps but doesn't use, such as "tracks".
    nlohmann::json layoutPart(const std::string& key) const;
    void setLayoutPart(const std::string& key, const nlohmann::json& value);
    // Called after the user moves, opens, closes or resizes something.
    std::function<void()> onLayoutChanged;

    // True when the view can be seen now.
    bool isShowing(const std::string& id) const;
    void showView(const std::string& id);
    void hideView(const std::string& id);
    void toggleView(const std::string& id);
    // Moves a view to "left", "right", "bottom" or "floating", and shows it there.
    void moveView(const std::string& id, const std::string& region);
    std::string placeOf(const std::string& id) const;  // a region name, "floating" or ""
    void closeRegion(const std::string& region);
    bool regionShowing(const std::string& region) const;
    // Moves a view to a rail at a position in its tab order (drag on the icon strips).
    void moveViewTo(const std::string& id, const std::string& region, int index);
    // Optional: the shortcut that toggles a view, for icon tooltips ("B").
    std::function<juce::String(const std::string& id)> shortcutFor;
    // Names of the places views can go, for menus.
    static const std::vector<std::pair<std::string, juce::String>>& places();

    // Show-safe: nothing moves or resizes. Views still open and close.
    void setLocked(bool locked);
    bool locked() const { return locked_; }

    // Redraws tab titles (a view's title or availability changed).
    void refresh();

    // The modal: one panel at a time, centred over a dimmed window. It can't
    // be dragged; the X, Escape, Cmd-W or a click outside close it.
    void showModal(const juce::String& title, juce::Component& content, int width, int height,
                   std::function<void()> onClosed = {});
    // `now`: destroy it at once (only when not called from inside the modal).
    void closeModal(bool now = false);
    bool modalShowing() const { return modal_ != nullptr; }

    // A menu of what can be done with a view: show or hide it, move it.
    juce::PopupMenu viewMenu(const std::string& id);

    void resized() override;
    void paint(juce::Graphics& g) override;
    bool keyPressed(const juce::KeyPress& key) override;

    static constexpr int kBarHeight = 24;
    static constexpr int kGap = 4;
    static constexpr int kStripWidth = 38;  // the icon strip beside each rail
    static constexpr int kBottomStripHeight = 28;  // the tab strip under the bottom dock, shown while it is closed

private:
    struct Region {
        std::string name;
        bool open = false;
        int size = 300;
        std::vector<std::string> views;  // in tab order, including views that aren't registered
        std::string active;
    };
    struct Floating {
        bool open = false;
        juce::Rectangle<int> bounds;
        std::unique_ptr<FloatingPanel> panel;
    };
    class Dock;
    class Modal;
    class Strip;

    Region* region(const std::string& name);
    const Region* region(const std::string& name) const;
    // Registered views that can show now, in tab order.
    std::vector<std::string> shownTabs(const Region& r) const;
    // The view a region shows now ("" when none).
    std::string activeShown(const Region& r) const;
    void place(const std::string& id, const std::string& where);
    void unplace(const std::string& id);
    void changed();
    juce::Component* content(const std::string& id);  // makes it on first use
    juce::String titleOf(const std::string& id) const;
    // A view's icon (or its title's first letter) in `box`, for the strips and the dock tabs.
    void drawViewIcon(juce::Graphics& g, const std::string& id, juce::Rectangle<float> box) const;
    bool availableNow(const std::string& id) const;
    int clampSize(const std::string& region, int size) const;

    juce::Component* header_ = nullptr;
    std::function<int()> headerHeight_;
    juce::Component* centre_ = nullptr;
    std::vector<ViewSpec> specs_;
    std::map<std::string, Region> regions_;
    std::map<std::string, Floating> floating_;
    std::map<std::string, std::unique_ptr<Dock>> docks_;
    std::map<std::string, std::unique_ptr<Strip>> strips_;
    std::map<std::string, juce::Component*> made_;  // view components asked for so far
    std::unique_ptr<Modal> modal_;
    nlohmann::json extra_;  // layout keys this class doesn't use ("tracks", names), kept as they came
    bool locked_ = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Workbench)
};

}  // namespace signalbox::app
