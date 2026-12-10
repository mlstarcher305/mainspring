// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

#include "Icons.h"

namespace signalbox::app {

// A panel that floats over the main window: drag it by its title bar, resize
// it from the corner, close it with the X. It stays inside the window, so it
// works in full screen and on a single stage laptop screen.
//
// Any component can be its content. The log is the first one; later tools
// (a tuner, a lyric sheet, an extension's panel) can use the same frame.
class FloatingPanel final : public juce::Component {
public:
    // The content is not owned: the owner keeps it alive while the panel is.
    FloatingPanel(const juce::String& title, juce::Component& content);
    ~FloatingPanel() override;

    std::function<void()> onClose;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void parentSizeChanged() override;

    // Keeps the panel inside its parent after the parent shrinks.
    void keepInside();

    static constexpr int kTitleHeight = 24;

private:
    juce::String title_;
    juce::Component& content_;
    IconButton close_{"close", "Close"};
    juce::ComponentDragger dragger_;
    juce::ComponentBoundsConstrainer constrainer_;
    std::unique_ptr<juce::ResizableCornerComponent> corner_;
    juce::DropShadower shadow_{juce::DropShadow(juce::Colours::black.withAlpha(0.45f), 14, {0, 4})};
};

}  // namespace signalbox::app
