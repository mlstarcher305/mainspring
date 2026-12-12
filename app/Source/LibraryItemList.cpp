// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "LibraryItemList.h"

#include "LibraryStore.h"
#include "Theme.h"

namespace signalbox::app {

namespace {
const Theme& T() { return Theme::current(); }
constexpr int kStarWidth = 22;

juce::String badgeFor(const LibraryItem& i) {
    switch (i.kind) {
        case LibraryItem::Kind::File: return i.file.getFileExtension().substring(1).toUpperCase().substring(0, 4);
        case LibraryItem::Kind::Plugin: return i.detail.fromLastOccurrenceOf(", ", false, false).substring(0, 4);
        case LibraryItem::Kind::Module: return i.spec.kind == "wasm" ? "WASM" : "DSP";
        case LibraryItem::Kind::Builtin: return "SB";
    }
    return {};
}

juce::Colour badgeColour(const LibraryItem& i) {
    if (i.kind == LibraryItem::Kind::File) return T().clipAudio;
    return i.instrument ? T().clipMidi : T().automation;
}

void drawStar(juce::Graphics& g, juce::Rectangle<float> r, bool on) {
    juce::Path star;
    star.addStar(r.getCentre(), 5, r.getWidth() * 0.22f, r.getWidth() * 0.48f);
    if (on) {
        g.setColour(T().solo);
        g.fillPath(star);
    } else {
        g.setColour(T().textDim.withAlpha(0.45f));
        g.strokePath(star, juce::PathStrokeType(1.0f));
    }
}
}  // namespace

LibraryItemList::LibraryItemList() {
    list_.setModel(this);
    list_.setRowHeight(kRowHeight);
    list_.setMultipleSelectionEnabled(false);
    list_.setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list_.setColour(juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible(list_);
    LibraryStore::get().addChangeListener(this);
}

LibraryItemList::~LibraryItemList() {
    LibraryStore::get().removeChangeListener(this);
    list_.setModel(nullptr);
}

void LibraryItemList::setGroups(std::vector<Group> groups) {
    // Keep the selection on the same item when the list is rebuilt.
    juce::String selectedKey;
    if (const auto* s = selectedItem()) selectedKey = s->key();
    rows_.clear();
    const bool headings = groups.size() > 1;
    for (auto& grp : groups) {
        if (grp.items.empty()) continue;
        if (headings && grp.title.isNotEmpty()) {
            Row h;
            h.header = true;
            h.title = grp.title + "  " + juce::String(grp.items.size());
            rows_.push_back(std::move(h));
        }
        for (auto& item : grp.items) {
            Row r;
            r.item = std::move(item);
            rows_.push_back(std::move(r));
        }
    }
    list_.updateContent();
    int keep = -1;
    for (size_t i = 0; i < rows_.size(); ++i)
        if (!rows_[i].header && selectedKey.isNotEmpty() && rows_[i].item.key() == selectedKey) keep = static_cast<int>(i);
    if (keep >= 0) list_.selectRow(keep, true, true);
    else list_.deselectAllRows();
    list_.repaint();
    repaint();
}

void LibraryItemList::setEmptyText(const juce::String& text) {
    emptyText_ = text;
    repaint();
}

const LibraryItem* LibraryItemList::selectedItem() const {
    const int r = list_.getSelectedRow();
    if (r < 0 || r >= static_cast<int>(rows_.size()) || rows_[static_cast<size_t>(r)].header) return nullptr;
    return &rows_[static_cast<size_t>(r)].item;
}

void LibraryItemList::resized() { list_.setBounds(getLocalBounds()); }

void LibraryItemList::paint(juce::Graphics& g) {
    g.fillAll(T().window);
    if (rows_.empty()) {
        g.setColour(T().textDim);
        g.setFont(T().font(T().smallFontSize));
        g.drawFittedText(emptyText_, getLocalBounds().reduced(12, 10), juce::Justification::centredTop, 6);
    }
}

void LibraryItemList::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) {
    if (row < 0 || row >= static_cast<int>(rows_.size())) return;
    const auto& r = rows_[static_cast<size_t>(row)];
    if (r.header) {
        g.setColour(T().panelAlt);
        g.fillRect(0, 0, width, height);
        g.setColour(T().textDim);
        g.setFont(T().font(T().smallFontSize, true));
        g.drawText(r.title.toUpperCase(), 8, 0, width - 16, height, juce::Justification::centredLeft);
        return;
    }
    if (selected) {
        g.setColour(T().accent.withAlpha(0.3f));
        g.fillRect(0, 0, width, height);
    }
    auto area = juce::Rectangle<int>(0, 0, width, height).reduced(6, 0);
    // Badge: what kind of thing it is.
    const auto badge = badgeFor(r.item);
    auto b = area.removeFromLeft(34).reduced(0, 4).toFloat();
    g.setColour(badgeColour(r.item).withAlpha(0.85f));
    g.fillRoundedRectangle(b, 3.0f);
    g.setColour(T().textOnAccent);
    g.setFont(T().font(9.0f, true));
    g.drawText(badge, b, juce::Justification::centred);
    area.removeFromLeft(6);
    // Star.
    auto star = area.removeFromRight(kStarWidth);
    drawStar(g, star.toFloat().withSizeKeepingCentre(13.0f, 13.0f), LibraryStore::get().isFavorite(r.item.key()));
    // Name, then the detail where there is room.
    g.setFont(T().font());
    const int nameWidth = juce::GlyphArrangement::getStringWidthInt(g.getCurrentFont(), r.item.name) + 10;
    g.setColour(T().text);
    if (r.item.detail.isNotEmpty() && area.getWidth() - nameWidth > 50) {
        g.drawText(r.item.name, area.removeFromLeft(nameWidth), juce::Justification::centredLeft, true);
        g.setColour(T().textDim);
        g.setFont(T().font(T().smallFontSize));
        g.drawText(r.item.detail, area, juce::Justification::centredRight, true);
    } else {
        g.drawText(r.item.name, area, juce::Justification::centredLeft, true);
    }
}

void LibraryItemList::listBoxItemClicked(int row, const juce::MouseEvent& e) {
    if (row < 0 || row >= static_cast<int>(rows_.size()) || rows_[static_cast<size_t>(row)].header) return;
    const auto item = rows_[static_cast<size_t>(row)].item;
    if (e.mods.isPopupMenu()) {
        showMenu(item);
        return;
    }
    // The star toggles the favorite.
    if (e.x >= list_.getVisibleRowWidth() - 6 - kStarWidth)
        LibraryStore::get().setFavorite(item, !LibraryStore::get().isFavorite(item.key()));
}

void LibraryItemList::listBoxItemDoubleClicked(int row, const juce::MouseEvent&) {
    if (row < 0 || row >= static_cast<int>(rows_.size()) || rows_[static_cast<size_t>(row)].header) return;
    if (onActivate) onActivate(rows_[static_cast<size_t>(row)].item);
}

void LibraryItemList::returnKeyPressed(int row) {
    if (row < 0 || row >= static_cast<int>(rows_.size()) || rows_[static_cast<size_t>(row)].header) return;
    if (onActivate) onActivate(rows_[static_cast<size_t>(row)].item);
}

void LibraryItemList::selectedRowsChanged(int) {
    if (onSelect) onSelect(selectedItem());
}

juce::var LibraryItemList::getDragSourceDescription(const juce::SparseSet<int>& rows) {
    if (rows.isEmpty()) return {};
    const int r = rows[0];
    if (r < 0 || r >= static_cast<int>(rows_.size()) || rows_[static_cast<size_t>(r)].header) return {};
    return rows_[static_cast<size_t>(r)].item.toDrag();
}

juce::String LibraryItemList::getTooltipForRow(int row) {
    if (row < 0 || row >= static_cast<int>(rows_.size()) || rows_[static_cast<size_t>(row)].header) return {};
    const auto& i = rows_[static_cast<size_t>(row)].item;
    juce::String tip = i.name;
    if (i.detail.isNotEmpty()) tip << " (" << i.detail << ")";
    if (i.about.isNotEmpty()) tip << "\n" << i.about;
    if (const auto tags = LibraryStore::get().tagsOf(i.key()); !tags.isEmpty()) tip << "\nTags: " << tags.joinIntoString(", ");
    tip << "\nDrag onto a track or slot. Double-click: the selected track.";
    return tip;
}

void LibraryItemList::showMenu(const LibraryItem& item) {
    auto& store = LibraryStore::get();
    juce::PopupMenu m;
    const bool fav = store.isFavorite(item.key());
    m.addItem(fav ? "Remove from favorites" : "Add to favorites", [item, fav] { LibraryStore::get().setFavorite(item, !fav); });
    juce::PopupMenu tags;
    const auto mine = store.tagsOf(item.key());
    for (const auto& t : store.allTags()) {
        const bool has = mine.contains(t, true);
        tags.addItem(t, true, has, [item, t, has] {
            if (has) LibraryStore::get().removeTag(item.key(), t);
            else LibraryStore::get().addTag(item, t);
        });
    }
    if (!store.allTags().isEmpty()) tags.addSeparator();
    tags.addItem("New tag...", [safe = juce::Component::SafePointer<LibraryItemList>(this), item] {
        if (safe) safe->editTags(item);
    });
    m.addSubMenu("Tags", tags);
    m.addItem("Put on the selected track", [safe = juce::Component::SafePointer<LibraryItemList>(this), item] {
        if (safe && safe->onActivate) safe->onActivate(item);
    });
    if (item.file.exists())
        m.addItem(
#if JUCE_MAC
            "Show in Finder",
#else
            "Show in folder",
#endif
            [f = item.file] { f.revealToUser(); });
    if (extendMenu) extendMenu(item, m);
    m.showMenuAsync(juce::PopupMenu::Options().withMousePosition());
}

void LibraryItemList::editTags(const LibraryItem& item) {
    tagWindow_ = std::make_unique<juce::AlertWindow>("New tag", "A tag for " + item.name + " (several: separate with commas)",
                                                     juce::MessageBoxIconType::NoIcon, this);
    tagWindow_->addTextEditor("tag", "", "Tag");
    tagWindow_->addButton("Add", 1, juce::KeyPress(juce::KeyPress::returnKey));
    tagWindow_->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    tagWindow_->enterModalState(true, juce::ModalCallbackFunction::create([safe = juce::Component::SafePointer<LibraryItemList>(this),
                                                                            item](int r) {
        if (!safe || !safe->tagWindow_) return;
        const auto text = safe->tagWindow_->getTextEditorContents("tag");
        safe->tagWindow_.reset();
        if (r != 1) return;
        auto tags = LibraryStore::get().tagsOf(item.key());
        tags.addTokens(text, ",", "");
        LibraryStore::get().setTags(item, tags);
    }));
}

}  // namespace signalbox::app
