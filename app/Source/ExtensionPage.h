// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include <memory>

namespace signalbox::app {

// A page of an extension's panel shown inside the window, as a view in a
// rail, the bottom dock or a floating panel (manifest "views", see
// docs/LAYOUTS.md). The page talks to Signalbox through the API like any
// other client; it is served from this computer, so it needs no token.
//
// The web view is made the first time the page is shown and then kept, so
// switching tabs doesn't reload it. Links that leave the extension's own
// pages open in the system browser.
class ExtensionPage final : public juce::Component {
public:
    // url: the full address of the page; home: the prefix its own pages share.
    ExtensionPage(juce::String url, juce::String home);
    ~ExtensionPage() override;

    void reload();

    void resized() override;
    void paint(juce::Graphics& g) override;
    void visibilityChanged() override;
    void parentHierarchyChanged() override;

private:
    class Browser;
    void makeBrowserIfShown();

    juce::String url_, home_;
    std::unique_ptr<Browser> browser_;
};

}  // namespace signalbox::app
