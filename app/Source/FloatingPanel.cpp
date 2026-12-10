// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "FloatingPanel.h"

#include "Theme.h"

namespace signalbox::app {

// The resize corner, which tells the panel when a resize ends.
class FloatingPanel::Corner final : public juce::ResizableCornerComponent {
public:
    Corner(FloatingPanel& panel, juce::ComponentBoundsConstrainer* c) : ResizableCornerComponent(&panel, c), panel_(panel) {}
    void mouseUp(const juce::MouseEvent& e) override {
        ResizableCornerComponent::mouseUp(e);
        if (panel_.onBoundsChanged) panel_.onBoundsChanged();
    }

private:
    FloatingPanel& panel_;
};

FloatingPanel::FloatingPanel(const juce::String& title, juce::Component& content) : title_(title), content_(content) {
    addAndMakeVisible(content_);
    close_.onClick = [this] {
        if (onClose) onClose();
    };
    addAndMakeVisible(close_);
    menu_.onClick = [this] {
        if (onMenu) onMenu();
    };
    addChildComponent(menu_);
    constrainer_.setMinimumSize(240, 120);
    // At least the title bar stays reachable inside the window.
    constrainer_.setMinimumOnscreenAmounts(kTitleHeight, 80, 40, 80);
    corner_ = std::make_unique<Corner>(*this, &constrainer_);
    addAndMakeVisible(*corner_);
    shadow_.setOwner(this);
}

FloatingPanel::~FloatingPanel() { removeChildComponent(&content_); }

void FloatingPanel::paint(juce::Graphics& g) {
    const auto& t = Theme::current();
    auto r = getLocalBounds().toFloat();
    g.setColour(t.panel);
    g.fillRoundedRectangle(r, t.radius);
    auto bar = r.removeFromTop(static_cast<float>(kTitleHeight));
    g.setColour(t.header);
    g.fillRoundedRectangle(bar, t.radius);
    g.fillRect(bar.withTop(bar.getCentreY()));
    g.setColour(t.text);
    g.setFont(t.font(t.fontSize, true));
    g.drawText(title_, bar.reduced(8, 0), juce::Justification::centredLeft);
    g.setColour(t.border);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), t.radius, 1.0f);
}

void FloatingPanel::resized() {
    auto r = getLocalBounds();
    auto bar = r.removeFromTop(kTitleHeight);
    close_.setBounds(bar.removeFromRight(kTitleHeight).reduced(3));
    menu_.setVisible(onMenu != nullptr);
    if (onMenu) menu_.setBounds(bar.removeFromRight(kTitleHeight).reduced(3));
    content_.setBounds(r.reduced(4));
    corner_->setBounds(getWidth() - 14, getHeight() - 14, 14, 14);
    corner_->toFront(false);
}

void FloatingPanel::setTitle(const juce::String& title) {
    if (title == title_) return;
    title_ = title;
    repaint();
}

void FloatingPanel::setMovable(bool movable) {
    movable_ = movable;
    corner_->setVisible(movable);
}

void FloatingPanel::mouseDown(const juce::MouseEvent& e) {
    toFront(false);
    if (e.y >= kTitleHeight) return;
    if (e.mods.isPopupMenu()) {
        if (onMenu) onMenu();
        return;
    }
    if (movable_) dragger_.startDraggingComponent(this, e);
}

void FloatingPanel::mouseDrag(const juce::MouseEvent& e) {
    if (movable_ && e.mouseDownPosition.y < kTitleHeight && !e.mods.isPopupMenu()) dragger_.dragComponent(this, e, &constrainer_);
}

void FloatingPanel::mouseUp(const juce::MouseEvent& e) {
    if (e.mouseWasDraggedSinceMouseDown() && e.mouseDownPosition.y < kTitleHeight && onBoundsChanged) onBoundsChanged();
}

void FloatingPanel::parentSizeChanged() { keepInside(); }

void FloatingPanel::keepInside() {
    auto* parent = getParentComponent();
    if (!parent) return;
    const auto area = parent->getLocalBounds();
    auto b = getBounds();
    b.setSize(std::min(b.getWidth(), area.getWidth()), std::min(b.getHeight(), area.getHeight()));
    setBounds(b.constrainedWithin(area));
}

}  // namespace signalbox::app
