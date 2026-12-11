// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Toolbar icons, drawn as vector paths so they stay sharp at any size and
// take their colour from the theme, and the button that shows them.
#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>

namespace signalbox::app {

// A named icon in a 24 x 24 box: play, stop, record, loop, undo, redo, add,
// mixer, devices, log, settings, sync, phone, show, menu, close, power,
// window, expand, collapse, fold, unfold, dots, library, editor.
// Unknown names give an empty path.
juce::Path icon(const juce::String& name);

// A square button that draws an icon instead of text. It keeps the theme's
// button shape and role colours (setRole), so a toggled Loop lights up like
// any other toggle. Toolbar buttons never take keyboard focus, so Space
// keeps meaning play and stop.
class IconButton final : public juce::Button {
public:
    IconButton(const juce::String& iconName, const juce::String& tooltip);
    void setIcon(const juce::String& iconName);
    // Optional text drawn after the icon (the button then gets wider).
    void setLabel(const juce::String& text);
    juce::String label() const { return label_; }
    // A small dot in the corner, for "something new in here".
    void setBadge(bool on);
    // The width this button wants at the given height.
    int idealWidth(int height) const;

    void paintButton(juce::Graphics& g, bool highlighted, bool down) override;

private:
    juce::String name_, label_;
    juce::Path path_;
    bool badge_ = false;
};

}  // namespace signalbox::app
