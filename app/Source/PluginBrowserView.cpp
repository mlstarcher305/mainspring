// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginBrowserView.h"

#include "LibraryStore.h"
#include "Theme.h"

namespace signalbox::app {

namespace {
const Theme& T() { return Theme::current(); }
constexpr int kRowH = 24, kStarW = 22;

enum Show { showAll = 1, showInstruments, showEffects, showFavorites, showRecent, showOff };
enum Group { byVendor = 1, byCategory, byFormat, byType, byNone };
const juce::String kFavorites = juce::String::fromUTF8("\xe2\x98\x85 Favorites");

juce::String formatBadge(const juce::PluginDescription& d) {
    if (d.pluginFormatName == "AudioUnit") return "AU";
    return d.pluginFormatName;
}

void drawStar(juce::Graphics& g, juce::Rectangle<float> r, bool filled, juce::Colour c) {
    juce::Path p;
    p.addStar(r.getCentre(), 5, r.getWidth() * 0.22f, r.getWidth() * 0.5f, 0.0f);
    g.setColour(c);
    if (filled) g.fillPath(p);
    else g.strokePath(p, juce::PathStrokeType(1.0f));
}
}  // namespace

PluginBrowserView::PluginBrowserView(PluginScanner& scanner, PluginCatalog& catalog, Host host)
    : scanner_(scanner), catalog_(catalog), host_(std::move(host)) {
    show_.addItem("All plugins", showAll);
    show_.addItem("Instruments", showInstruments);
    show_.addItem("Effects", showEffects);
    show_.addItem("Favorites", showFavorites);
    show_.addItem("Recently used", showRecent);
    show_.addSeparator();
    show_.addItem("Turned off", showOff);
    show_.setSelectedId(catalog_.pref("browser.show", "1").getIntValue(), juce::dontSendNotification);
    if (show_.getSelectedId() == 0) show_.setSelectedId(showAll, juce::dontSendNotification);
    show_.setTooltip("Which plugins to list");
    show_.onChange = [this] {
        catalog_.setPref("browser.show", juce::String(show_.getSelectedId()));
        rebuild();
    };
    addAndMakeVisible(show_);

    group_.addItem("By vendor", byVendor);
    group_.addItem("By category", byCategory);
    group_.addItem("By format", byFormat);
    group_.addItem("Instruments / effects", byType);
    group_.addItem("A to Z", byNone);
    group_.setSelectedId(catalog_.pref("browser.group", "1").getIntValue(), juce::dontSendNotification);
    if (group_.getSelectedId() == 0) group_.setSelectedId(byVendor, juce::dontSendNotification);
    group_.setTooltip("How to group the list");
    group_.onChange = [this] {
        catalog_.setPref("browser.group", juce::String(group_.getSelectedId()));
        collapsed_.clear();
        rebuild();
    };
    addAndMakeVisible(group_);

    list_.setModel(this);
    list_.setRowHeight(kRowH);
    list_.setColour(juce::ListBox::backgroundColourId, T().window);
    list_.setOutlineThickness(0);
    addAndMakeVisible(list_);

    footer_.setColour(juce::Label::textColourId, T().textDim);
    footer_.setFont(T().font(T().smallFontSize));
    footer_.setMinimumHorizontalScale(0.7f);
    addAndMakeVisible(footer_);
    manage_.setTooltip("Settings > Plugins: scan folders, blocked plugins, turn plugins on and off");
    manage_.onClick = [this] {
        if (host_.openSettings) host_.openSettings();
    };
    addAndMakeVisible(manage_);
    scan_.setTooltip("Look for new or changed plugins");
    scan_.onClick = [this] {
        if (host_.scan) host_.scan();
    };
    addAndMakeVisible(scan_);

    catalog_.addChangeListener(this);
    LibraryStore::get().addChangeListener(this);
    rebuild();
    startTimerHz(2);
}

PluginBrowserView::~PluginBrowserView() {
    catalog_.removeChangeListener(this);
    LibraryStore::get().removeChangeListener(this);
    list_.setModel(nullptr);
}

void PluginBrowserView::setSearch(const juce::String& text) {
    if (text.trim() == search_) return;
    search_ = text.trim();
    rebuild();
}

bool PluginBrowserView::favorite(const juce::PluginDescription& d) const {
    return LibraryStore::get().isFavorite(LibraryItem::plugin(d).key());
}

bool PluginBrowserView::matches(const juce::PluginDescription& d) const {
    const auto id = PluginCatalog::idOf(d);
    if (!catalog_.isFormatOn(d.pluginFormatName)) return false;  // Settings > Plugins > Formats
    const int show = show_.getSelectedId();
    if ((show == showOff) != catalog_.isDisabled(id)) return false;
    if (show == showInstruments && !d.isInstrument) return false;
    if (show == showEffects && d.isInstrument) return false;
    if (show == showFavorites && !favorite(d)) return false;
    if (show == showRecent && catalog_.useCount(id) == 0) return false;
    if (search_.isEmpty()) return true;
    // Every word must match something: "fab eq" finds FabFilter's EQ.
    juce::StringArray words;
    words.addTokens(search_, " ", "\"");
    words.removeEmptyStrings();
    juce::String hay = d.name + " " + d.manufacturerName + " " + PluginCatalog::categoryOf(d) + " " + d.category + " " +
                       formatBadge(d) + (d.isInstrument ? " instrument" : " effect");
    hay << " " << LibraryStore::get().tagsOf(LibraryItem::plugin(d).key()).joinIntoString(" ");
    for (const auto& w : words)
        if (!hay.containsIgnoreCase(w)) return false;
    return true;
}

juce::String PluginBrowserView::groupOf(const juce::PluginDescription& d) const {
    switch (group_.getSelectedId()) {
        case byCategory: return PluginCatalog::categoryOf(d);
        case byFormat: return d.pluginFormatName == "AudioUnit" ? juce::String("Audio Units") : d.pluginFormatName;
        case byType: return d.isInstrument ? "Instruments" : "Effects";
        case byNone: return {};
        default: return d.manufacturerName.isEmpty() ? juce::String("Unknown vendor") : d.manufacturerName;
    }
}

void PluginBrowserView::rebuild() {
    const auto all = scanner_.list().getTypes();
    types_.clear();
    for (const auto& d : all)
        if (matches(d)) types_.push_back(d);

    rows_.clear();
    const int show = show_.getSelectedId();
    if (show == showRecent) {
        // Most recently used first, no groups.
        const auto recent = catalog_.recent(40);
        std::sort(types_.begin(), types_.end(), [&](const auto& a, const auto& b) {
            auto ia = recent.indexOf(PluginCatalog::idOf(a)), ib = recent.indexOf(PluginCatalog::idOf(b));
            if (ia < 0) ia = 1000;
            if (ib < 0) ib = 1000;
            return ia < ib;
        });
        for (int i = 0; i < static_cast<int>(types_.size()); ++i) rows_.push_back({false, {}, 0, i});
    } else {
        std::sort(types_.begin(), types_.end(), [this](const auto& a, const auto& b) {
            const int g = groupOf(a).compareNatural(groupOf(b), false);
            if (g != 0) return g < 0;
            const int n = a.name.compareNatural(b.name, false);
            if (n != 0) return n < 0;
            return a.pluginFormatName < b.pluginFormatName;
        });
        // Favorites first (they also stay in their own group), when listing everything.
        if (show == showAll || show == showInstruments || show == showEffects) {
            std::vector<int> favs;
            for (int i = 0; i < static_cast<int>(types_.size()); ++i)
                if (favorite(types_[static_cast<size_t>(i)])) favs.push_back(i);
            if (!favs.empty() && group_.getSelectedId() != byNone) {
                rows_.push_back({true, kFavorites, static_cast<int>(favs.size()), -1});
                if (!collapsed_.count(kFavorites))
                    for (int i : favs) rows_.push_back({false, kFavorites, 0, i});
            }
        }
        juce::String current;
        size_t headerAt = 0;
        bool first = true;
        for (int i = 0; i < static_cast<int>(types_.size()); ++i) {
            const auto g = groupOf(types_[static_cast<size_t>(i)]);
            if (g.isNotEmpty() && (first || g != current)) {
                current = g;
                first = false;
                headerAt = rows_.size();
                rows_.push_back({true, g, 0, -1});
            }
            if (g.isNotEmpty()) ++rows_[headerAt].count;
            if (g.isEmpty() || !collapsed_.count(g)) rows_.push_back({false, g, 0, i});
        }
    }
    list_.updateContent();
    list_.repaint();

    const int total = scanner_.list().getNumTypes();
    const int blocked = scanner_.list().getBlacklistedFiles().size();
    juce::String f;
    if (total == 0) f = "No plugins yet. Press Scan.";
    else {
        f << static_cast<int>(types_.size()) << " of " << total << " plugins";
        if (catalog_.numDisabled() > 0) f << ", " << catalog_.numDisabled() << " off";
        if (blocked > 0) f << ", " << blocked << " blocked";
    }
    if (host_.isScanning && host_.isScanning()) f = "Scanning... " + f;
    footer_.setText(f, juce::dontSendNotification);
    scan_.setEnabled(!(host_.isScanning && host_.isScanning()));
}

void PluginBrowserView::timerCallback() {
    // Rebuild when the scan list, the block list or the favorites change.
    juce::String sig;
    sig << scanner_.list().getNumTypes() << "/" << scanner_.list().getBlacklistedFiles().size() << "/"
        << (host_.isScanning && host_.isScanning() ? 1 : 0);
    if (sig != signature_) {
        signature_ = sig;
        rebuild();
    }
}

void PluginBrowserView::changeListenerCallback(juce::ChangeBroadcaster*) { rebuild(); }

void PluginBrowserView::paint(juce::Graphics& g) { g.fillAll(T().window); }

void PluginBrowserView::resized() {
    auto r = getLocalBounds().reduced(6, 4);
    auto filters = r.removeFromTop(24);
    show_.setBounds(filters.removeFromLeft(filters.getWidth() / 2 - 2));
    filters.removeFromLeft(4);
    group_.setBounds(filters);
    r.removeFromTop(4);
    auto bottom = r.removeFromBottom(26);
    manage_.setBounds(bottom.removeFromRight(80).reduced(0, 2));
    bottom.removeFromRight(4);
    scan_.setBounds(bottom.removeFromRight(52).reduced(0, 2));
    footer_.setBounds(bottom);
    r.removeFromBottom(2);
    list_.setBounds(r);
}

void PluginBrowserView::paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) {
    if (row < 0 || row >= static_cast<int>(rows_.size())) return;
    const auto& t = T();
    const auto& rw = rows_[static_cast<size_t>(row)];
    if (rw.header) {
        g.fillAll(t.header);
        const bool open = !collapsed_.count(rw.group);
        juce::Path arrow;
        const float cx = 11.0f, cy = static_cast<float>(h) * 0.5f;
        if (open) arrow.addTriangle(cx - 4, cy - 2, cx + 4, cy - 2, cx, cy + 3);
        else arrow.addTriangle(cx - 2, cy - 4, cx - 2, cy + 4, cx + 3, cy);
        g.setColour(t.textDim);
        g.fillPath(arrow);
        g.setColour(rw.group == kFavorites ? t.selection : t.text);
        g.setFont(t.font(t.fontSize, true));
        g.drawText(rw.group, kStarW, 0, w - kStarW - 40, h, juce::Justification::centredLeft, true);
        g.setColour(t.textDim);
        g.setFont(t.font(t.smallFontSize));
        g.drawText(juce::String(rw.count), w - 40, 0, 32, h, juce::Justification::centredRight);
        return;
    }
    const auto& d = types_[static_cast<size_t>(rw.index)];
    g.fillAll(selected ? t.accent.withAlpha(0.25f) : (row % 2 ? t.panel : t.window));
    drawStar(g, juce::Rectangle<float>(5.0f, (static_cast<float>(h) - 12.0f) * 0.5f, 12.0f, 12.0f), favorite(d),
             favorite(d) ? t.selection : t.textDim.withAlpha(0.5f));

    // Format badge on the right, then the vendor when it is not the group.
    auto r = juce::Rectangle<int>(kStarW, 0, w - kStarW - 4, h);
    const auto badge = formatBadge(d);
    g.setFont(t.font(t.smallFontSize - 1.0f, true));
    auto b = r.removeFromRight(36).reduced(2, 5);
    g.setColour(d.isInstrument ? t.clipMidi.withAlpha(0.8f) : t.clipAudio.withAlpha(0.8f));
    g.fillRoundedRectangle(b.toFloat(), 3.0f);
    g.setColour(t.clipText);
    g.drawText(badge, b, juce::Justification::centred);
    r.removeFromRight(4);

    const bool off = catalog_.isDisabled(PluginCatalog::idOf(d));
    g.setFont(t.font(t.fontSize));
    g.setColour(off ? t.textDim : t.text);
    const bool showVendor = group_.getSelectedId() != byVendor || rw.group == kFavorites || rw.group.isEmpty();
    if (showVendor && d.manufacturerName.isNotEmpty()) {
        const int nameW = juce::jmin(r.getWidth() * 2 / 3,
                                     juce::GlyphArrangement::getStringWidthInt(t.font(t.fontSize), d.name) + 8);
        g.drawText(d.name, r.removeFromLeft(nameW), juce::Justification::centredLeft, true);
        g.setColour(t.textDim);
        g.setFont(t.font(t.smallFontSize));
        g.drawText(d.manufacturerName, r, juce::Justification::centredLeft, true);
    } else {
        g.drawText(d.name, r, juce::Justification::centredLeft, true);
    }
}

void PluginBrowserView::listBoxItemClicked(int row, const juce::MouseEvent& e) {
    if (row < 0 || row >= static_cast<int>(rows_.size())) return;
    const auto& rw = rows_[static_cast<size_t>(row)];
    if (rw.header) {
        if (collapsed_.count(rw.group)) collapsed_.erase(rw.group);
        else collapsed_.insert(rw.group);
        rebuild();
        return;
    }
    if (e.mods.isPopupMenu()) {
        showRowMenu(row);
        return;
    }
    if (e.x < kStarW) {
        const auto& d = types_[static_cast<size_t>(rw.index)];
        LibraryStore::get().setFavorite(LibraryItem::plugin(d), !favorite(d));
    }
}

void PluginBrowserView::listBoxItemDoubleClicked(int row, const juce::MouseEvent&) {
    if (row < 0 || row >= static_cast<int>(rows_.size()) || rows_[static_cast<size_t>(row)].header) return;
    activate(LibraryItem::plugin(types_[static_cast<size_t>(rows_[static_cast<size_t>(row)].index)]));
}

juce::var PluginBrowserView::getDragSourceDescription(const juce::SparseSet<int>& rows) {
    if (rows.isEmpty()) return {};
    const int row = rows[0];
    if (row < 0 || row >= static_cast<int>(rows_.size()) || rows_[static_cast<size_t>(row)].header) return {};
    return LibraryItem::plugin(types_[static_cast<size_t>(rows_[static_cast<size_t>(row)].index)]).toDrag();
}

juce::String PluginBrowserView::getTooltipForRow(int row) {
    if (row < 0 || row >= static_cast<int>(rows_.size()) || rows_[static_cast<size_t>(row)].header) return {};
    const auto& d = types_[static_cast<size_t>(rows_[static_cast<size_t>(row)].index)];
    juce::String s;
    s << d.name << " by " << (d.manufacturerName.isEmpty() ? juce::String("an unknown vendor") : d.manufacturerName) << "\n"
      << (d.isInstrument ? "Instrument" : "Effect") << ", " << PluginCatalog::categoryOf(d) << ", "
      << formatBadge(d) << (d.version.isNotEmpty() ? " " + d.version : juce::String()) << "\n"
      << "Drag onto a track or slot, or double-click for the selected track.";
    return s;
}

void PluginBrowserView::showRowMenu(int row) {
    const auto d = types_[static_cast<size_t>(rows_[static_cast<size_t>(row)].index)];
    const auto id = PluginCatalog::idOf(d);
    const bool fav = favorite(d), off = catalog_.isDisabled(id);
    const auto presets = catalog_.presets(d);
    const auto file = PluginCatalog::fileOf(d);

    juce::PopupMenu m, withPreset;
    m.addItem(1, d.isInstrument ? "Use on the selected track" : "Add to the selected track");
    for (size_t i = 0; i < presets.size(); ++i) withPreset.addItem(1000 + static_cast<int>(i), presets[i].name);
    if (!presets.empty()) m.addSubMenu("Add with a preset", withPreset);
    m.addSeparator();
    m.addItem(2, fav ? "Remove from favorites" : "Add to favorites");
    m.addItem(8, "Tags...");
    m.addItem(3, off ? "Turn on" : "Turn off (hide from lists)");
    m.addSeparator();
    m.addItem(4, "Show the plugin file", file.exists());
    m.addItem(5, "Show its presets folder");
    m.addItem(6, "Scan this plugin again", host_.retry != nullptr);
    m.addItem(7, "Details...");
    m.showMenuAsync(juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<PluginBrowserView>(this), d, id, fav, off,
                                                 presets, file](int r) {
        if (!safe || r == 0) return;
        auto& self = *safe;
        if (r == 1) self.activate(LibraryItem::plugin(d));
        else if (r == 2) LibraryStore::get().setFavorite(LibraryItem::plugin(d), !fav);
        else if (r == 8) self.showTagMenu(d);
        else if (r == 3) self.catalog_.setDisabled(id, !off);
        else if (r == 4) file.revealToUser();
        else if (r == 5) {
            const auto folder = self.catalog_.presetFolder(d);
            folder.createDirectory();
            folder.startAsProcess();
        } else if (r == 6 && self.host_.retry) self.host_.retry({d.fileOrIdentifier});
        else if (r == 7) self.showDetails(d);
        else if (r >= 1000 && static_cast<size_t>(r - 1000) < presets.size() && self.host_.addToSelected)
            self.host_.addToSelected(d, PluginCatalog::loadPreset(presets[static_cast<size_t>(r - 1000)].file));
    });
}

void PluginBrowserView::showTagMenu(const juce::PluginDescription& d) {
    auto& store = LibraryStore::get();
    const auto item = LibraryItem::plugin(d);
    const auto mine = store.tagsOf(item.key());
    auto all = store.allTags();
    juce::PopupMenu m;
    for (int i = 0; i < all.size(); ++i) m.addItem(i + 1, all[i], true, mine.contains(all[i]));
    if (!all.isEmpty()) m.addSeparator();
    m.addItem(1000, "New tag...");
    m.showMenuAsync(juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<PluginBrowserView>(this), item, all, mine](int r) {
        if (!safe || r == 0) return;
        auto& st = LibraryStore::get();
        if (r == 1000) {
            auto* aw = new juce::AlertWindow("New tag", "Tag " + item.name + " as:", juce::MessageBoxIconType::NoIcon);
            aw->addTextEditor("tag", "");
            aw->addButton("Add", 1, juce::KeyPress(juce::KeyPress::returnKey));
            aw->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
            aw->enterModalState(true, juce::ModalCallbackFunction::create([aw, item](int res) {
                                    const auto tag = aw->getTextEditorContents("tag").trim();
                                    if (res == 1 && tag.isNotEmpty()) LibraryStore::get().addTag(item, tag);
                                }),
                                true);
        } else if (r - 1 < all.size()) {
            const auto tag = all[r - 1];
            if (mine.contains(tag)) st.removeTag(item.key(), tag);
            else st.addTag(item, tag);
        }
    });
}

void PluginBrowserView::showDetails(const juce::PluginDescription& d) {
    juce::String s;
    s << "Vendor: " << d.manufacturerName << "\n"
      << "Type: " << (d.isInstrument ? "instrument" : "effect") << "\n"
      << "Category: " << (d.category.isEmpty() ? juce::String("(none)") : d.category) << "\n"
      << "Format: " << d.pluginFormatName << (d.version.isNotEmpty() ? ", version " + d.version : juce::String()) << "\n"
      << "Channels: " << d.numInputChannels << " in, " << d.numOutputChannels << " out\n"
      << "File: " << d.fileOrIdentifier << "\n"
      << "Used " << catalog_.useCount(PluginCatalog::idOf(d)) << " times\n"
      << "Id: " << PluginCatalog::idOf(d);
    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, d.name, s, "OK", this);
}

}  // namespace signalbox::app
