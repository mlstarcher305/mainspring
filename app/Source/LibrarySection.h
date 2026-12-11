// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

#include "LibraryItem.h"

namespace signalbox::app {

// One page of the library browser (LibraryView): favorites, instruments,
// effects, plugins, samples, folders, tags. The browser owns the search box
// and the category list; the section shows what matches.
//
// A section starts drags with startDrag(item) (any LibraryItem; every drop
// target in the app accepts them) and calls activate(item) on double-click
// or Return, which puts the item on the selected track at the playhead.
class LibrarySection : public juce::Component {
public:
    // The search text changed (also called once, right after the section is shown).
    virtual void setSearch(const juce::String& text) = 0;
    // The section is shown again, or something it lists may have changed
    // (a plugin scan, a module turned on, a project opened). Re-read cheaply.
    virtual void refresh() {}
    // Give keyboard focus to the list, for arrow keys after typing a search.
    virtual void focusList() {}

    std::function<void(const LibraryItem&)> onActivate;  // set by LibraryView

    void activate(const LibraryItem& item) {
        if (onActivate) onActivate(item);
    }
    void startDrag(const LibraryItem& item, juce::Component* source = nullptr) {
        if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor(this))
            c->startDragging(item.toDrag(), source != nullptr ? source : this);
    }
};

// How a section is registered with the browser (LibraryView::addSection).
struct LibrarySectionSpec {
    juce::String id;     // "favorites", "plugins", "samples", ...
    juce::String title;  // shown in the category list
    std::function<std::unique_ptr<LibrarySection>()> make;
    int order = 100;     // smaller comes first; built-ins use 10, 20, ...
};

}  // namespace signalbox::app
