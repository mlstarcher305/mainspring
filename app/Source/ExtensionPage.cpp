// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "ExtensionPage.h"

#include "Theme.h"

namespace signalbox::app {

namespace {
const Theme& T() { return Theme::current(); }
}  // namespace

class ExtensionPage::Browser final : public juce::WebBrowserComponent {
public:
    explicit Browser(juce::String home)
        : juce::WebBrowserComponent(juce::WebBrowserComponent::Options{}.withKeepPageLoadedWhenBrowserIsHidden()),
          home_(std::move(home)) {}

    bool pageAboutToLoad(const juce::String& url) override {
        if (url.startsWith(home_) || url.startsWith("about:")) return true;
        juce::URL(url).launchInDefaultBrowser();
        return false;
    }

    void newWindowAttemptingToLoad(const juce::String& url) override { juce::URL(url).launchInDefaultBrowser(); }

private:
    juce::String home_;
};

ExtensionPage::ExtensionPage(juce::String url, juce::String home) : url_(std::move(url)), home_(std::move(home)) {}

ExtensionPage::~ExtensionPage() = default;

void ExtensionPage::reload() {
    if (browser_) browser_->goToURL(url_);
}

void ExtensionPage::makeBrowserIfShown() {
    if (browser_ || !isShowing() || getWidth() <= 0 || getHeight() <= 0) return;
    browser_ = std::make_unique<Browser>(home_);
    addAndMakeVisible(*browser_);
    browser_->setBounds(getLocalBounds());
    browser_->goToURL(url_);
}

void ExtensionPage::resized() {
    if (browser_) browser_->setBounds(getLocalBounds());
    makeBrowserIfShown();
}

void ExtensionPage::visibilityChanged() { makeBrowserIfShown(); }

void ExtensionPage::parentHierarchyChanged() { makeBrowserIfShown(); }

void ExtensionPage::paint(juce::Graphics& g) {
    g.fillAll(T().panel);
    if (browser_) return;
    g.setColour(T().textDim);
    g.setFont(T().font(T().smallFontSize));
    g.drawText("Loading...", getLocalBounds(), juce::Justification::centred);
}

}  // namespace signalbox::app
