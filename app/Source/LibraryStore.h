// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_events/juce_events.h>
#include <map>
#include <vector>

#include "LibraryItem.h"

namespace signalbox::app {

// What the user has marked in the library, for every kind of item: favorites,
// tags and recently used items. Kept in ~/.signalbox/library.json, keyed by
// LibraryItem::key(). Each marked item's JSON is kept with it, so the
// Favorites and tag lists can show and drag an item without asking the
// section it came from.
//
// Message thread only. Listen with addChangeListener: it broadcasts after
// every change (also changes made by another section).
class LibraryStore final : public juce::ChangeBroadcaster {
public:
    // The one store the app uses.
    static LibraryStore& get();

    explicit LibraryStore(juce::File file);

    bool isFavorite(const juce::String& key) const;
    void setFavorite(const LibraryItem& item, bool favorite);
    std::vector<LibraryItem> favorites() const;  // in the order they were marked

    juce::StringArray tagsOf(const juce::String& key) const;
    void setTags(const LibraryItem& item, const juce::StringArray& tags);
    void addTag(const LibraryItem& item, const juce::String& tag);
    void removeTag(const juce::String& key, const juce::String& tag);
    juce::StringArray allTags() const;  // sorted, case-insensitive
    std::vector<LibraryItem> withTag(const juce::String& tag) const;

    // Called when an item is put on a track or in a slot.
    void noteUsed(const LibraryItem& item);
    std::vector<LibraryItem> recent(int max = 30) const;  // most recent first
    // The sound modules among them (not their presets, not MIDI effects):
    // instruments or effects, most recent first.
    std::vector<LibraryItem> recentModules(bool instruments, int max) const;

    // True when the item's name, detail or any tag contains every word of `search`.
    bool matches(const LibraryItem& item, const juce::String& search) const;

    void reload();

private:
    struct Entry {
        juce::var item;  // LibraryItem::toJson
        bool favorite = false;
        juce::int64 favoritedAt = 0;
        juce::int64 usedAt = 0;
        juce::StringArray tags;
    };
    Entry& entry(const LibraryItem& item);
    const Entry* find(const juce::String& key) const;
    void save();
    void changed();

    juce::File file_;
    std::map<juce::String, Entry> entries_;
};

}  // namespace signalbox::app
