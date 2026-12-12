// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "LibraryStore.h"

#include <algorithm>

namespace signalbox::app {

LibraryStore& LibraryStore::get() {
    static LibraryStore store(
        juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".signalbox/library.json"));
    return store;
}

LibraryStore::LibraryStore(juce::File file) : file_(std::move(file)) { reload(); }

void LibraryStore::reload() {
    entries_.clear();
    const auto j = juce::JSON::parse(file_);
    if (auto* items = j.getProperty("items", {}).getDynamicObject()) {
        for (const auto& p : items->getProperties()) {
            Entry e;
            e.item = p.value.getProperty("item", {});
            e.favorite = static_cast<bool>(p.value.getProperty("favorite", false));
            e.favoritedAt = static_cast<juce::int64>(p.value.getProperty("favoritedAt", 0));
            e.usedAt = static_cast<juce::int64>(p.value.getProperty("usedAt", 0));
            if (auto* tags = p.value.getProperty("tags", {}).getArray())
                for (const auto& t : *tags) e.tags.add(t.toString());
            if (LibraryItem::fromJson(e.item)) entries_[p.name.toString()] = std::move(e);
        }
    }
}

void LibraryStore::save() {
    auto* items = new juce::DynamicObject();
    for (const auto& [key, e] : entries_) {
        if (!e.favorite && e.tags.isEmpty() && e.usedAt == 0) continue;
        auto* o = new juce::DynamicObject();
        o->setProperty("item", e.item);
        if (e.favorite) {
            o->setProperty("favorite", true);
            o->setProperty("favoritedAt", e.favoritedAt);
        }
        if (e.usedAt != 0) o->setProperty("usedAt", e.usedAt);
        if (!e.tags.isEmpty()) {
            juce::Array<juce::var> tags;
            for (const auto& t : e.tags) tags.add(t);
            o->setProperty("tags", tags);
        }
        items->setProperty(key, juce::var(o));
    }
    auto* root = new juce::DynamicObject();
    root->setProperty("version", 1);
    root->setProperty("items", juce::var(items));
    file_.getParentDirectory().createDirectory();
    file_.replaceWithText(juce::JSON::toString(juce::var(root)));
}

void LibraryStore::changed() {
    save();
    sendChangeMessage();
}

LibraryStore::Entry& LibraryStore::entry(const LibraryItem& item) {
    auto& e = entries_[item.key()];
    e.item = item.toJson();  // keep the latest name and details
    return e;
}

const LibraryStore::Entry* LibraryStore::find(const juce::String& key) const {
    const auto it = entries_.find(key);
    return it == entries_.end() ? nullptr : &it->second;
}

bool LibraryStore::isFavorite(const juce::String& key) const {
    const auto* e = find(key);
    return e && e->favorite;
}

void LibraryStore::setFavorite(const LibraryItem& item, bool favorite) {
    auto& e = entry(item);
    if (e.favorite == favorite) return;
    e.favorite = favorite;
    e.favoritedAt = favorite ? juce::Time::currentTimeMillis() : 0;
    changed();
}

std::vector<LibraryItem> LibraryStore::favorites() const {
    std::vector<std::pair<juce::int64, LibraryItem>> list;
    for (const auto& [key, e] : entries_)
        if (e.favorite)
            if (auto i = LibraryItem::fromJson(e.item)) list.emplace_back(e.favoritedAt, *i);
    std::stable_sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<LibraryItem> out;
    for (auto& [t, i] : list) out.push_back(std::move(i));
    return out;
}

juce::StringArray LibraryStore::tagsOf(const juce::String& key) const {
    const auto* e = find(key);
    return e ? e->tags : juce::StringArray();
}

void LibraryStore::setTags(const LibraryItem& item, const juce::StringArray& tags) {
    auto& e = entry(item);
    juce::StringArray clean;
    for (auto t : tags)
        if (t = t.trim(); t.isNotEmpty() && !clean.contains(t, true)) clean.add(t);
    e.tags = clean;
    changed();
}

void LibraryStore::addTag(const LibraryItem& item, const juce::String& tag) {
    auto tags = tagsOf(item.key());
    tags.add(tag);
    setTags(item, tags);
}

void LibraryStore::removeTag(const juce::String& key, const juce::String& tag) {
    const auto it = entries_.find(key);
    if (it == entries_.end()) return;
    it->second.tags.removeString(tag, true);
    changed();
}

juce::StringArray LibraryStore::allTags() const {
    juce::StringArray all;
    for (const auto& [key, e] : entries_)
        for (const auto& t : e.tags)
            if (!all.contains(t, true)) all.add(t);
    all.sortNatural();
    return all;
}

std::vector<LibraryItem> LibraryStore::withTag(const juce::String& tag) const {
    std::vector<LibraryItem> out;
    for (const auto& [key, e] : entries_)
        if (e.tags.contains(tag, true))
            if (auto i = LibraryItem::fromJson(e.item)) out.push_back(*i);
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.name.compareNatural(b.name) < 0; });
    return out;
}

void LibraryStore::noteUsed(const LibraryItem& item) {
    entry(item).usedAt = juce::Time::currentTimeMillis();
    changed();
}

std::vector<LibraryItem> LibraryStore::recent(int max) const {
    std::vector<std::pair<juce::int64, LibraryItem>> list;
    for (const auto& [key, e] : entries_)
        if (e.usedAt != 0)
            if (auto i = LibraryItem::fromJson(e.item)) list.emplace_back(e.usedAt, *i);
    std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::vector<LibraryItem> out;
    for (auto& [t, i] : list) {
        if (static_cast<int>(out.size()) >= max) break;
        out.push_back(std::move(i));
    }
    return out;
}

std::vector<LibraryItem> LibraryStore::recentModules(bool instruments, int max) const {
    std::vector<LibraryItem> out;
    for (auto& i : recent(1000)) {
        if (static_cast<int>(out.size()) >= max) break;
        if (i.kind == LibraryItem::Kind::Module && i.preset.isEmpty() && !i.midiEffect && i.instrument == instruments)
            out.push_back(std::move(i));
    }
    return out;
}

bool LibraryStore::matches(const LibraryItem& item, const juce::String& search) const {
    const auto words = juce::StringArray::fromTokens(search.trim(), true);
    if (words.isEmpty()) return true;
    const auto tags = tagsOf(item.key()).joinIntoString(" ");
    // Also by what it is: "reverb" finds a Plate, "guitar" an Amp.
    const auto hay = item.name + " " + item.detail + " " + tags + " " + item.about;
    for (const auto& w : words)
        if (!hay.containsIgnoreCase(w)) return false;
    return true;
}

}  // namespace signalbox::app
