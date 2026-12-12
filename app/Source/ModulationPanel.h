// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "DeviceView.h"
#include "Icons.h"
#include "Widgets.h"
#include "signalbox/Session.h"

namespace signalbox::app {

// The modulators of one strip, as the last card of its device chain: a list
// on the left (each with a meter of what it puts out now), and the chosen
// one's settings and what it moves on the right. Shown only when the strip
// has modulators; the chain's right-click menu adds the first.
class ModulationPanel final : public DeviceView::Tile {
public:
    using Log = std::function<void(const juce::String&)>;
    ModulationPanel(Session& session, std::string strip, bool locked, Log log);
    ~ModulationPanel() override;

    // Called on the view's timer: follows the session.
    void update();
    // "LFO", "Random", ... items that add a modulator to the strip.
    static void addTypeItems(juce::PopupMenu& m, Session& session, const std::string& strip, Log log);

    int preferredWidth(int height) const override;
    int preferredHeight(int width) const override;
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;

private:
    class Steps;
    struct Setting {
        std::string id;
        juce::String label;
        std::unique_ptr<ControlSlider> slider;
        std::unique_ptr<juce::ComboBox> box;
        juce::Rectangle<int> labelArea;
    };
    struct Route {
        std::string target;
        juce::String label;
        std::unique_ptr<juce::Slider> slider;
        juce::Rectangle<int> labelArea;
    };
    const ModulatorInfo* chosen() const;
    void rebuild();
    void set(const std::string& setting, float value);
    void route(const std::string& target, float amount);
    void targetMenu();
    void sourceChanged();
    juce::String targetName(const std::string& target) const;
    juce::String deviceName(int slot) const;
    int editorWidth(int height) const;

    Session& session_;
    std::string strip_;
    bool locked_ = false;
    Log log_;
    std::vector<ModulatorInfo> mods_;
    std::string selected_;
    juce::String signature_;
    bool updating_ = false;

    IconButton add_{"add", "Add a modulator"};
    IconButton power_{"power", "Modulator on or off"};
    IconButton remove_{"close", "Remove this modulator"};
    IconButton addRoute_{"add", "Choose something for it to move"};
    juce::ComboBox source_;
    std::vector<std::string> sourceIds_;
    std::vector<Setting> settings_;
    std::vector<Route> routes_;
    std::unique_ptr<Steps> steps_;
    juce::Rectangle<int> listArea_, titleArea_, movesLabel_, sourceLabel_;
    int movesLine_ = 0;
};

}  // namespace signalbox::app
