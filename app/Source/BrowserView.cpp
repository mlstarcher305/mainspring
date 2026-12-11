// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "BrowserView.h"

#include "Importer.h"
#include "LibraryItem.h"
#include "Theme.h"

namespace signalbox::app {

namespace {
const Theme& T() { return Theme::current(); }
constexpr int kTop = 30;

juce::File settingsFile() {
    return juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".signalbox/browser.json");
}
}  // namespace

// Folders, audio files and .dsp files, narrowed by the search text.
class BrowserView::Filter final : public juce::FileFilter {
public:
    Filter() : juce::FileFilter("Audio and Faust") {}
    bool isFileSuitable(const juce::File& f) const override {
        return Importer::canImport(f) && (search.isEmpty() || f.getFileName().containsIgnoreCase(search));
    }
    bool isDirectorySuitable(const juce::File& f) const override { return !f.isHidden(); }
    juce::String search;
};

BrowserView::BrowserView(Host host) : host_(std::move(host)) {
    thread_.startThread(juce::Thread::Priority::low);
    filter_ = std::make_unique<Filter>();
    list_ = std::make_unique<juce::DirectoryContentsList>(filter_.get(), thread_);
    list_->setIgnoresHiddenFiles(true);
    tree_ = std::make_unique<juce::FileTreeComponent>(*list_);
    tree_->setDragAndDropDescription(kDragDescription);
    tree_->addListener(this);
    tree_->setItemHeight(20);
    tree_->setColour(juce::FileTreeComponent::backgroundColourId, T().window);
    tree_->setColour(juce::FileTreeComponent::textColourId, T().text);
    tree_->setColour(juce::FileTreeComponent::highlightColourId, T().accent.withAlpha(0.35f));
    tree_->setColour(juce::FileTreeComponent::highlightedTextColourId, T().text);
    tree_->setColour(juce::TreeView::linesColourId, T().border);
    addAndMakeVisible(*tree_);

    placeBox_.setTooltip("Which folder to browse. Add your sample folders from here.");
    placeBox_.onChange = [this] {
        const int i = placeBox_.getSelectedId() - 1;
        if (i >= 0 && i < places_.size()) showPlace(places_[i]);
        else if (placeBox_.getSelectedId() == 1000) addFolder();
        else if (placeBox_.getSelectedId() == 1001) {
            userPlaces_.removeFirstMatchingValue(current_);
            savePlaces();
            rebuildPlaces();
        }
    };
    addAndMakeVisible(placeBox_);
    hint_.setText("Drag onto a track, or below the tracks for a new one. Double-click: the selected track at the playhead.",
                  juce::dontSendNotification);
    hint_.setColour(juce::Label::textColourId, T().textDim);
    hint_.setFont(T().font(T().smallFontSize));
    hint_.setJustificationType(juce::Justification::topLeft);
    hint_.setMinimumHorizontalScale(0.7f);
    // Instructions live in the tooltip, not as text on screen.
    tree_->setTooltip(hint_.getText());

    // The places the user added, and the one last shown.
    const auto j = juce::JSON::parse(settingsFile());
    if (auto* arr = j.getProperty("places", {}).getArray())
        for (const auto& p : *arr)
            if (juce::File f(p.toString()); f.isDirectory()) userPlaces_.add(f);
    current_ = juce::File(j.getProperty("current", "").toString());
    rebuildPlaces();
}

BrowserView::~BrowserView() {
    tree_->removeListener(this);
    tree_.reset();
    list_.reset();
    thread_.stopThread(2000);
}

juce::File BrowserView::fileBeingDragged(const juce::DragAndDropTarget::SourceDetails& d) {
    if (d.description.toString() != kDragDescription) return {};
    if (auto* tree = dynamic_cast<juce::FileTreeComponent*>(d.sourceComponent.get())) return tree->getSelectedFile();
    return {};
}

void BrowserView::rebuildPlaces() {
    places_.clear();
    juce::StringArray names;
    auto add = [&](const juce::String& name, const juce::File& f) {
        if (!f.isDirectory() || places_.contains(f)) return;
        places_.add(f);
        names.add(name);
    };
    add("Music", juce::File::getSpecialLocation(juce::File::userMusicDirectory));
    add("Desktop", juce::File::getSpecialLocation(juce::File::userDesktopDirectory));
    add("Documents", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory));
    if (host_.projectAudio) add("This project's audio", host_.projectAudio());
    if (host_.modules) add("Signalbox modules (Faust)", host_.modules());
    for (const auto& f : userPlaces_) add(f.getFileName(), f);
    placeBox_.clear(juce::dontSendNotification);
    for (int i = 0; i < names.size(); ++i) placeBox_.addItem(names[i], i + 1);
    placeBox_.addSeparator();
    placeBox_.addItem("Add a folder...", 1000);
    if (userPlaces_.contains(current_)) placeBox_.addItem("Remove this folder from the list", 1001);
    int index = places_.indexOf(current_);
    if (index < 0) index = 0;
    if (!places_.isEmpty()) {
        placeBox_.setSelectedId(index + 1, juce::dontSendNotification);
        showPlace(places_[index]);
    }
}

void BrowserView::showPlace(const juce::File& folder) {
    const bool changed = current_ != folder;
    current_ = folder;
    list_->setDirectory(folder, true, true);
    tree_->refresh();
    if (changed) {
        savePlaces();
        rebuildPlaces();  // offers "remove" for user folders
    }
}

void BrowserView::addFolder() {
    chooser_ = std::make_unique<juce::FileChooser>("Add a folder to the browser", current_);
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [safe = juce::Component::SafePointer<BrowserView>(this)](const juce::FileChooser& fc) {
                              if (!safe) return;
                              const auto f = fc.getResult();
                              if (f.isDirectory() && !safe->userPlaces_.contains(f)) safe->userPlaces_.add(f);
                              if (f.isDirectory()) safe->current_ = f;
                              safe->savePlaces();
                              safe->rebuildPlaces();
                          });
}

void BrowserView::savePlaces() const {
    juce::Array<juce::var> list;
    for (const auto& f : userPlaces_) list.add(f.getFullPathName());
    auto* obj = new juce::DynamicObject();
    obj->setProperty("places", list);
    obj->setProperty("current", current_.getFullPathName());
    const auto file = settingsFile();
    file.getParentDirectory().createDirectory();
    file.replaceWithText(juce::JSON::toString(juce::var(obj)));
}

void BrowserView::fileDoubleClicked(const juce::File& f) {
    if (Importer::canImport(f)) activate(LibraryItem::fromFile(f));
}

void BrowserView::setSearch(const juce::String& text) {
    if (filter_->search == text) return;
    filter_->search = text;
    list_->refresh();
}

void BrowserView::refresh() {
    // The project may have been saved (its audio folder appears) since.
    if (host_.projectAudio)
        if (const auto audio = host_.projectAudio(); audio.isDirectory() && !places_.contains(audio)) rebuildPlaces();
}

void BrowserView::paint(juce::Graphics& g) {
    g.fillAll(T().window);
    g.setColour(T().border);
    g.drawHorizontalLine(kTop - 1, 0.0f, static_cast<float>(getWidth()));
}

void BrowserView::resized() {
    auto r = getLocalBounds();
    placeBox_.setBounds(r.removeFromTop(kTop).reduced(6, 4));
    tree_->setBounds(r);
}

}  // namespace signalbox::app
