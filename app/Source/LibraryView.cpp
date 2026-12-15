// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "LibraryView.h"

#include "signalbox/Looper.h"
#include "signalbox/MidiEffects.h"

#include <algorithm>

#include "LibraryItemList.h"
#include "LibraryStore.h"
#include "Theme.h"

namespace signalbox::app {

namespace {
const Theme& T() { return Theme::current(); }
constexpr int kSearchHeight = 30;
constexpr int kChipHeight = 22;
constexpr int kColumnWidth = 128;

juce::File stateFile() {
    return juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".signalbox/library-view.json");
}

std::vector<LibraryItem> filtered(std::vector<LibraryItem> items, const juce::String& search) {
    auto& store = LibraryStore::get();
    items.erase(std::remove_if(items.begin(), items.end(), [&](const LibraryItem& i) { return !store.matches(i, search); }),
                items.end());
    return items;
}

void sortByName(std::vector<LibraryItem>& items) {
    std::sort(items.begin(), items.end(), [](const auto& a, const auto& b) { return a.name.compareNatural(b.name) < 0; });
}

// ------------------------------------------------------------------ ItemsSection

// A section that is one LibraryItemList fed by a function: Favorites,
// Recent, Instruments, Effects.
class ItemsSection final : public LibrarySection, private juce::ChangeListener {
public:
    using Loader = std::function<std::vector<LibraryItemList::Group>()>;

    ItemsSection(Loader load, juce::String empty, bool followStore, std::function<void(juce::PopupMenu&)> footerMenu = {})
        : load_(std::move(load)), empty_(std::move(empty)), followStore_(followStore), footerMenu_(std::move(footerMenu)) {
        list_.onActivate = [this](const LibraryItem& i) { activate(i); };
        addAndMakeVisible(list_);
        if (footerMenu_) {
            more_.setButtonText("Manage...");
            more_.setTooltip("Plugins and sounds: scan, turn on and off");
            more_.onClick = [this] {
                juce::PopupMenu m;
                footerMenu_(m);
                m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(more_));
            };
            addAndMakeVisible(more_);
        }
        if (followStore_) LibraryStore::get().addChangeListener(this);
    }
    ~ItemsSection() override {
        if (followStore_) LibraryStore::get().removeChangeListener(this);
    }

    void setSearch(const juce::String& text) override {
        search_ = text;
        rebuild();
    }
    void refresh() override {
        groups_ = load_();
        rebuild();
    }
    void focusList() override { list_.focusList(); }
    void resized() override {
        auto r = getLocalBounds();
        if (footerMenu_) more_.setBounds(r.removeFromBottom(28).reduced(6, 3).removeFromRight(90));
        list_.setBounds(r);
    }

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void rebuild() {
        std::vector<LibraryItemList::Group> shown;
        for (const auto& g : groups_) {
            // Presets are many: they come up when searched for, by their own name or their sound's.
            if (g.whenSearching && search_.isEmpty()) continue;
            shown.push_back({g.title, filtered(g.items, search_)});
        }
        list_.setEmptyText(search_.isEmpty() ? empty_ : "Nothing matches \"" + search_ + "\".");
        list_.setGroups(std::move(shown));
    }

    Loader load_;
    juce::String empty_, search_;
    bool followStore_;
    std::function<void(juce::PopupMenu&)> footerMenu_;
    std::vector<LibraryItemList::Group> groups_;
    LibraryItemList list_;
    juce::TextButton more_;
};

// ------------------------------------------------------------------ TagsSection

// Pick a tag, see what carries it. With a search, every tagged item that matches.
class TagsSection final : public LibrarySection, private juce::ChangeListener {
public:
    TagsSection() {
        tag_.setTextWhenNothingSelected("Choose a tag");
        tag_.setTextWhenNoChoicesAvailable("No tags yet");
        tag_.onChange = [this] { rebuild(); };
        addAndMakeVisible(tag_);
        list_.onActivate = [this](const LibraryItem& i) { activate(i); };
        list_.setEmptyText("No tags yet");
        tag_.setTooltip("Tag anything in the library from its right-click menu (Tags > New tag...). "
                        "Tags are searchable everywhere.");
        list_.extendMenu = [this](const LibraryItem& item, juce::PopupMenu& m) {
            const auto t = tag_.getText();
            if (t.isNotEmpty() && LibraryStore::get().tagsOf(item.key()).contains(t, true))
                m.addItem("Remove tag \"" + t + "\"", [item, t] { LibraryStore::get().removeTag(item.key(), t); });
        };
        addAndMakeVisible(list_);
        LibraryStore::get().addChangeListener(this);
    }
    ~TagsSection() override { LibraryStore::get().removeChangeListener(this); }

    void setSearch(const juce::String& text) override {
        search_ = text;
        rebuild();
    }
    void refresh() override {
        const auto keep = tag_.getText();
        tag_.clear(juce::dontSendNotification);
        const auto tags = LibraryStore::get().allTags();
        for (int i = 0; i < tags.size(); ++i) tag_.addItem(tags[i], i + 1);
        if (const int i = tags.indexOf(keep); i >= 0) tag_.setSelectedId(i + 1, juce::dontSendNotification);
        else if (!tags.isEmpty()) tag_.setSelectedId(1, juce::dontSendNotification);
        rebuild();
    }
    void focusList() override { list_.focusList(); }
    void resized() override {
        auto r = getLocalBounds();
        tag_.setBounds(r.removeFromTop(28).reduced(6, 3));
        list_.setBounds(r);
    }

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void rebuild() {
        auto& store = LibraryStore::get();
        std::vector<LibraryItemList::Group> groups;
        if (search_.isNotEmpty()) {
            for (const auto& t : store.allTags()) groups.push_back({t, filtered(store.withTag(t), search_)});
        } else if (tag_.getText().isNotEmpty()) {
            groups.push_back({tag_.getText(), store.withTag(tag_.getText())});
        }
        list_.setGroups(std::move(groups));
    }

    juce::ComboBox tag_;
    LibraryItemList list_;
    juce::String search_;
};

}  // namespace

// ------------------------------------------------------------------ LibraryView

LibraryView::LibraryView(Host host) : host_(std::move(host)) {
    search_.setTextToShowWhenEmpty("Search the library", T().textDim);
    search_.setTooltip("Matches names, makers, formats and tags. Every word must match. Down arrow: into the list.");
    search_.onTextChange = [this] {
        for (auto& e : entries_)
            if (e.spec.id == current_ && e.section) e.section->setSearch(search_.getText().trim());
    };
    search_.onReturnKey = [this] {
        for (auto& e : entries_)
            if (e.spec.id == current_ && e.section) e.section->focusList();
    };
    search_.onEscapeKey = [this] { search_.clear(); search_.onTextChange(); };
    addAndMakeVisible(search_);

    auto& store = LibraryStore::get();
    auto pluginItems = [this](bool instruments) {
        std::vector<LibraryItem> out;
        if (host_.plugins)
            for (const auto& d : host_.plugins())
                if (d.isInstrument == instruments) {
                    auto item = LibraryItem::plugin(d);
                    if (!item.midiEffect) out.push_back(item);
                }
        sortByName(out);
        return out;
    };
    auto moduleItems = [this](bool instruments) {
        std::vector<LibraryItem> out;
        if (host_.modules)
            for (auto& m : host_.modules())
                if (m.instrument == instruments && !m.midiEffect) out.push_back(m);
        sortByName(out);
        return out;
    };
    auto presetItems = [this, moduleItems](bool instruments) {
        std::vector<LibraryItem> out;
        if (host_.presets)
            for (const auto& m : moduleItems(instruments))
                for (auto& p : host_.presets(m)) out.push_back(std::move(p));
        return out;
    };
    // MIDI effects (arpeggiator, chord, ...): they go in front of a MIDI
    // track's instrument wherever they are dropped on it.
    auto midiEffectItems = [this] {
        std::vector<LibraryItem> out;
        for (const auto& b : builtinMidiEffects())
            out.push_back(LibraryItem::builtinDevice("builtin", juce::String(b.name), juce::String(b.title), {}, false, true));
        if (host_.modules)
            for (auto& m : host_.modules())
                if (m.midiEffect) out.push_back(m);
        if (host_.plugins)
            for (const auto& d : host_.plugins())
                if (auto item = LibraryItem::plugin(d); item.midiEffect) out.push_back(item);
        return out;
    };
    addSection({"favorites", "Favorites",
                [&store] {
                    return std::make_unique<ItemsSection>(
                        [&store] { return std::vector<LibraryItemList::Group>{{"", store.favorites()}}; },
                        "No favorites yet", true);
                },
                10});
    addSection({"recent", "Recent",
                [&store] {
                    return std::make_unique<ItemsSection>(
                        [&store] { return std::vector<LibraryItemList::Group>{{"", store.recent()}}; },
                        "What you put on tracks and in slots from the library shows up here.", true);
                },
                20});
    addSection({"instruments", "Instruments",
                [this, pluginItems, moduleItems, presetItems] {
                    return std::make_unique<ItemsSection>(
                        [pluginItems, moduleItems, presetItems] {
                            // Every instrument is a plugin, whatever its format: one
                            // list by name, the maker and format beside each.
                            std::vector<LibraryItem> all{LibraryItem::builtin("synth", "Synth"),
                                                         LibraryItem::builtinDevice("drums", "Drum Machine", "Drum Machine", "boom", true, false),
                                                         LibraryItem::builtin("click", "Click")};
                            for (auto& i : moduleItems(true)) all.push_back(std::move(i));
                            for (auto& i : pluginItems(true)) all.push_back(std::move(i));
                            sortByName(all);
                            return std::vector<LibraryItemList::Group>{{"", std::move(all)}, {"Presets", presetItems(true), true}};
                        },
                        "No instruments yet.", false,
                        [this](juce::PopupMenu& m) {
                            if (host_.managePlugins) m.addItem("Manage plugins...", host_.managePlugins);
                        });
                },
                30});
    addSection({"effects", "Effects",
                [this, pluginItems, moduleItems, midiEffectItems, presetItems] {
                    return std::make_unique<ItemsSection>(
                        [pluginItems, moduleItems, midiEffectItems, presetItems] {
                            std::vector<LibraryItem> builtIn;
                            for (const auto& b : builtinEffects()) {
                                builtIn.push_back(LibraryItem::builtinDevice("builtin", juce::String(b.name), juce::String(b.title), {}, false, false));
                                builtIn.back().about = juce::String(b.description);
                            }
                            // Every effect is a plugin, whatever its format.
                            for (auto& i : moduleItems(false)) builtIn.push_back(std::move(i));
                            for (auto& i : pluginItems(false)) builtIn.push_back(std::move(i));
                            sortByName(builtIn);
                            return std::vector<LibraryItemList::Group>{{"Audio effects", std::move(builtIn)},
                                                                       {"MIDI effects", midiEffectItems()},
                                                                       {"Presets", presetItems(false), true}};
                        },
                        "No effects yet. Scan plugins or turn some on in Settings > Plugins.", false,
                        [this](juce::PopupMenu& m) {
                            if (host_.managePlugins) m.addItem("Manage plugins...", host_.managePlugins);
                        });
                },
                40});
    addSection({"tags", "Tags", [] { return std::make_unique<TagsSection>(); }, 90});

    const auto saved = juce::JSON::parse(stateFile());
    showSection(saved.getProperty("section", "instruments").toString());
}

LibraryView::~LibraryView() = default;

void LibraryView::addSection(LibrarySectionSpec spec) {
    // Replacing a section with the same id (a fuller version from elsewhere).
    for (auto it = entries_.begin(); it != entries_.end(); ++it)
        if (it->spec.id == spec.id) {
            entries_.erase(it);
            break;
        }
    Entry e;
    e.button = std::make_unique<juce::TextButton>(spec.title);
    e.button->setClickingTogglesState(false);
    setRole(*e.button, "accent");
    e.button->onClick = [this, id = spec.id] { showSection(id); };
    addAndMakeVisible(*e.button);
    e.spec = std::move(spec);
    const auto pos = std::upper_bound(entries_.begin(), entries_.end(), e.spec.order,
                                      [](int order, const Entry& x) { return order < x.spec.order; });
    entries_.insert(pos, std::move(e));
    const auto keep = current_;
    current_.clear();
    if (keep.isNotEmpty()) showSection(keep);
    resized();
}

void LibraryView::showSection(const juce::String& id) {
    Entry* target = nullptr;
    for (auto& e : entries_)
        if (e.spec.id == id) target = &e;
    if (!target && !entries_.empty()) target = &entries_.front();
    if (!target) return;
    for (auto& e : entries_) {
        e.button->setToggleState(&e == target, juce::dontSendNotification);
        if (e.section) e.section->setVisible(&e == target);
    }
    if (!target->section) {
        target->section = target->spec.make();
        target->section->onActivate = [this](const LibraryItem& item) {
            if (host_.activate) host_.activate(item);
        };
        addChildComponent(*target->section);
    }
    const bool changed = current_ != target->spec.id;
    current_ = target->spec.id;
    target->section->setVisible(true);
    target->section->refresh();
    target->section->setSearch(search_.getText().trim());
    resized();
    if (changed) saveState();
}

void LibraryView::refresh() {
    for (auto& e : entries_)
        if (e.section && e.spec.id == current_) e.section->refresh();
}

void LibraryView::visibilityChanged() {
    if (isShowing()) refresh();
}

bool LibraryView::keyPressed(const juce::KeyPress& key) {
    if (key == juce::KeyPress::downKey && search_.hasKeyboardFocus(true)) {
        search_.onReturnKey();
        return true;
    }
    return false;
}

void LibraryView::saveState() const {
    auto* o = new juce::DynamicObject();
    o->setProperty("section", current_);
    stateFile().getParentDirectory().createDirectory();
    stateFile().replaceWithText(juce::JSON::toString(juce::var(o)));
}

void LibraryView::paint(juce::Graphics& g) {
    g.fillAll(T().window);
    g.setColour(T().border);
    if (narrow()) {
        g.drawHorizontalLine(kSearchHeight + categoriesHeight_ - 1, 0.0f, static_cast<float>(getWidth()));
    } else {
        g.drawHorizontalLine(kSearchHeight - 1, 0.0f, static_cast<float>(getWidth()));
        g.drawVerticalLine(kColumnWidth, static_cast<float>(kSearchHeight), static_cast<float>(getHeight()));
    }
}

void LibraryView::resized() {
    auto r = getLocalBounds();
    search_.setBounds(r.removeFromTop(kSearchHeight).reduced(6, 4));
    juce::Rectangle<int> content;
    if (narrow()) {
        // Chips that wrap, as many rows as they need.
        juce::FlexBox flex;
        flex.flexWrap = juce::FlexBox::Wrap::wrap;
        flex.alignContent = juce::FlexBox::AlignContent::flexStart;
        auto font = T().font(T().smallFontSize);
        for (auto& e : entries_) {
            const float w = static_cast<float>(juce::GlyphArrangement::getStringWidthInt(font, e.spec.title) + 22);
            flex.items.add(juce::FlexItem(*e.button).withWidth(w).withHeight(kChipHeight).withMargin({2, 2, 2, 2}));
        }
        auto area = r.reduced(4, 2);
        flex.performLayout(area.toFloat());
        int bottom = area.getY();
        for (auto& e : entries_) bottom = std::max(bottom, e.button->getBottom());
        categoriesHeight_ = bottom + 4 - r.getY();
        r.removeFromTop(categoriesHeight_);
        content = r;
    } else {
        auto column = r.removeFromLeft(kColumnWidth).reduced(4, 4);
        for (auto& e : entries_) e.button->setBounds(column.removeFromTop(kChipHeight + 4).reduced(0, 2));
        categoriesHeight_ = 0;
        content = r;
    }
    for (auto& e : entries_)
        if (e.section) e.section->setBounds(content);
}

}  // namespace signalbox::app
