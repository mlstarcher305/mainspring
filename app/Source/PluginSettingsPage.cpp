// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginSettingsPage.h"

#include "ExtensionManager.h"
#include "PluginCatalog.h"
#include "Theme.h"

namespace signalbox::app {

namespace {
const Theme& T() { return Theme::current(); }

juce::String formatLabel(const juce::String& name) { return name == "AudioUnit" ? juce::String("Audio Unit") : name; }

void styleTable(juce::TableListBox& table) {
    table.setRowHeight(24);
    table.setColour(juce::ListBox::backgroundColourId, T().panel);
    table.setColour(juce::ListBox::outlineColourId, T().border);
    table.setOutlineThickness(1);
    table.getHeader().setColour(juce::TableHeaderComponent::backgroundColourId, T().header);
    table.getHeader().setColour(juce::TableHeaderComponent::textColourId, T().text);
    table.getHeader().setColour(juce::TableHeaderComponent::outlineColourId, T().border);
}

void heading(juce::Graphics& g, const juce::String& text, juce::Rectangle<int> r) {
    g.setColour(T().text);
    g.setFont(T().font(T().titleFontSize, true));
    g.drawText(text, r, juce::Justification::centredLeft);
}
}  // namespace

// ------------------------------------------------------------------ installed

class PluginSettingsPage::Installed final : public juce::Component, private juce::TableListBoxModel {
public:
    explicit Installed(SettingsHost& host) : host_(host) {
        search_.setTextToShowWhenEmpty("Filter by name, vendor, category or format", T().textDim);
        search_.onTextChange = [this] { refresh(true); };
        addAndMakeVisible(search_);
        auto& h = table_.getHeader();
        h.addColumn("On", colOn, 40, 40, 40, juce::TableHeaderComponent::notSortable);
        h.addColumn("Name", colName, 220, 80);
        h.addColumn("Vendor", colVendor, 150, 60);
        h.addColumn("Type", colType, 90, 60);
        h.addColumn("Category", colCategory, 110, 60);
        h.addColumn("Format", colFormat, 80, 50);
        h.addColumn("Version", colVersion, 70, 40);
        h.addColumn("Used", colUsed, 50, 40);
        h.setSortColumnId(colName, true);
        table_.setModel(this);
        styleTable(table_);
        addAndMakeVisible(table_);
        hint_.setText("Switch a plugin off to leave it out of the browser and the slot menus. Projects that use it still load it.",
                      juce::dontSendNotification);
        hint_.setColour(juce::Label::textColourId, T().textDim);
        hint_.setFont(T().font(T().smallFontSize));
        table_.setTooltip(hint_.getText());  // explanations go in tooltips, not on screen
        refresh(true);
    }
    ~Installed() override { table_.setModel(nullptr); }

    void refresh(bool force) {
        const auto all = host_.scanner->list().getTypes();
        if (!force && all.size() == lastCount_) {
            table_.repaint();
            return;
        }
        lastCount_ = all.size();
        const auto filter = search_.getText().trim();
        types_.clear();
        for (const auto& d : all) {
            const juce::String hay = d.name + " " + d.manufacturerName + " " + PluginCatalog::categoryOf(d) + " " + d.pluginFormatName;
            if (filter.isEmpty() || hay.containsIgnoreCase(filter)) types_.push_back(d);
        }
        sortOrderChanged(table_.getHeader().getSortColumnId(), table_.getHeader().isSortedForwards());
    }

    void resized() override {
        auto r = getLocalBounds();
        search_.setBounds(r.removeFromTop(26).removeFromLeft(360));
        r.removeFromTop(6);
        table_.setBounds(r);
    }

private:
    enum { colOn = 1, colName, colVendor, colType, colCategory, colFormat, colVersion, colUsed };

    juce::String text(const juce::PluginDescription& d, int col) const {
        switch (col) {
            case colName: return d.name;
            case colVendor: return d.manufacturerName;
            case colType: return d.isInstrument ? "Instrument" : "Effect";
            case colCategory: return PluginCatalog::categoryOf(d);
            case colFormat: return formatLabel(d.pluginFormatName);
            case colVersion: return d.version;
            case colUsed: return juce::String(host_.catalog->useCount(PluginCatalog::idOf(d)));
            default: return {};
        }
    }

    int getNumRows() override { return static_cast<int>(types_.size()); }
    void paintRowBackground(juce::Graphics& g, int row, int, int, bool selected) override {
        g.fillAll(selected ? T().accent.withAlpha(0.25f) : (row % 2 ? T().panel : T().panelAlt));
    }
    void paintCell(juce::Graphics& g, int row, int col, int w, int h, bool) override {
        if (row < 0 || row >= static_cast<int>(types_.size())) return;
        const auto& d = types_[static_cast<size_t>(row)];
        const bool on = !host_.catalog->isDisabled(PluginCatalog::idOf(d));
        const bool formatOn = host_.catalog->isFormatOn(d.pluginFormatName);
        if (col == colOn) {
            auto box = juce::Rectangle<float>(static_cast<float>(w - 14) * 0.5f, static_cast<float>(h - 14) * 0.5f, 14.0f, 14.0f);
            g.setColour(on ? T().accent : T().field);
            g.fillRoundedRectangle(box, 3.0f);
            g.setColour(T().border);
            g.drawRoundedRectangle(box, 3.0f, 1.0f);
            if (on) {
                juce::Path tick;
                tick.startNewSubPath(box.getX() + 3, box.getCentreY());
                tick.lineTo(box.getX() + 6, box.getBottom() - 3);
                tick.lineTo(box.getRight() - 3, box.getY() + 3);
                g.setColour(T().textOnAccent);
                g.strokePath(tick, juce::PathStrokeType(1.8f));
            }
            return;
        }
        g.setColour(on && formatOn ? (col == colName ? T().text : T().textDim) : T().textDim.withAlpha(0.5f));
        g.setFont(T().font(col == colName ? T().fontSize : T().smallFontSize + 1.0f));
        g.drawText(text(d, col), 6, 0, w - 10, h, juce::Justification::centredLeft, true);
    }
    void cellClicked(int row, int col, const juce::MouseEvent& e) override {
        if (row < 0 || row >= static_cast<int>(types_.size())) return;
        const auto d = types_[static_cast<size_t>(row)];
        const auto id = PluginCatalog::idOf(d);
        if (e.mods.isPopupMenu()) {
            juce::PopupMenu m;
            const auto file = PluginCatalog::fileOf(d);
            m.addItem(1, "Show the plugin file", file.exists());
            m.addItem(2, "Scan this plugin again", host_.retryPlugins != nullptr);
            m.addItem(3, host_.catalog->isDisabled(id) ? "Turn on" : "Turn off");
            m.showMenuAsync(juce::PopupMenu::Options(), [this, d, id, file](int r) {
                if (r == 1) file.revealToUser();
                else if (r == 2 && host_.retryPlugins) host_.retryPlugins({d.fileOrIdentifier});
                else if (r == 3) host_.catalog->setDisabled(id, !host_.catalog->isDisabled(id));
            });
            return;
        }
        if (col == colOn) {
            host_.catalog->setDisabled(id, !host_.catalog->isDisabled(id));
            table_.repaintRow(row);
        }
    }
    void sortOrderChanged(int col, bool forwards) override {
        std::stable_sort(types_.begin(), types_.end(), [&](const auto& a, const auto& b) {
            int c = 0;
            if (col == colUsed)
                c = host_.catalog->useCount(PluginCatalog::idOf(a)) - host_.catalog->useCount(PluginCatalog::idOf(b));
            else
                c = text(a, col).compareNatural(text(b, col), false);
            if (c == 0) c = a.name.compareNatural(b.name, false);
            return forwards ? c < 0 : c > 0;
        });
        table_.updateContent();
        table_.repaint();
    }

    SettingsHost& host_;
    juce::TextEditor search_;
    juce::TableListBox table_;
    juce::Label hint_;
    std::vector<juce::PluginDescription> types_;
    int lastCount_ = -1;
};

// ------------------------------------------------------------------ problems

class PluginSettingsPage::Problems final : public juce::Component, private juce::TableListBoxModel {
public:
    explicit Problems(SettingsHost& host) : host_(host) {
        auto& h = table_.getHeader();
        h.addColumn("Plugin", colName, 230, 80);
        h.addColumn("Format", colFormat, 90, 50);
        h.addColumn("What happened", colReason, 270, 80);
        h.addColumn("When", colWhen, 130, 60);
        h.addColumn("Tries", colTries, 50, 40);
        table_.setModel(this);
        table_.setMultipleSelectionEnabled(true);
        styleTable(table_);
        addAndMakeVisible(table_);
        retry_.setTooltip("Scan the selected plugins again. One that still fails goes back on this list.");
        retry_.onClick = [this] {
            juce::StringArray ids;
            for (int i = 0; i < files_.size(); ++i)
                if (table_.isRowSelected(i)) ids.add(files_[i]);
            if (!ids.isEmpty() && host_.retryPlugins) host_.retryPlugins(ids);
        };
        retryAll_.onClick = [this] {
            if (!files_.isEmpty() && host_.retryPlugins) host_.retryPlugins(files_);
        };
        reveal_.onClick = [this] {
            const int row = table_.getSelectedRow();
            if (row >= 0 && juce::File::isAbsolutePath(files_[row])) juce::File(files_[row]).revealToUser();
        };
        for (auto* b : {&retry_, &retryAll_, &reveal_}) addAndMakeVisible(b);
        hint_.setText("A plugin that crashes or hangs while Signalbox checks it is blocked, so later scans skip it and it can "
                      "never take Signalbox down. After updating a plugin, try it again here.",
                      juce::dontSendNotification);
        hint_.setColour(juce::Label::textColourId, T().textDim);
        hint_.setFont(T().font(T().smallFontSize));
        hint_.setJustificationType(juce::Justification::topLeft);
        table_.setTooltip(hint_.getText());  // explanations go in tooltips, not on screen
        refresh();
    }
    ~Problems() override { table_.setModel(nullptr); }

    void refresh() {
        const auto files = host_.scanner->list().getBlacklistedFiles();
        if (files == files_) {
            table_.repaint();
            return;
        }
        files_ = files;
        files_.sort(true);
        table_.updateContent();
        table_.repaint();
        retryAll_.setEnabled(!files_.isEmpty());
    }

    void resized() override {
        auto r = getLocalBounds();
        auto buttons = r.removeFromBottom(30);
        retry_.setBounds(buttons.removeFromLeft(150).reduced(0, 2));
        buttons.removeFromLeft(8);
        retryAll_.setBounds(buttons.removeFromLeft(130).reduced(0, 2));
        buttons.removeFromLeft(8);
        reveal_.setBounds(buttons.removeFromLeft(130).reduced(0, 2));
        r.removeFromBottom(6);
        table_.setBounds(r);
    }

    void paint(juce::Graphics& g) override {
        if (!files_.isEmpty()) return;
        g.setColour(T().textDim);
        g.setFont(T().font(T().fontSize));
        g.drawText("No problems: every plugin found so far loaded fine.", table_.getBounds().withTrimmedTop(30),
                   juce::Justification::centredTop);
    }

private:
    enum { colName = 1, colFormat, colReason, colWhen, colTries };

    int getNumRows() override { return files_.size(); }
    void paintRowBackground(juce::Graphics& g, int row, int, int, bool selected) override {
        g.fillAll(selected ? T().accent.withAlpha(0.25f) : (row % 2 ? T().panel : T().panelAlt));
    }
    void paintCell(juce::Graphics& g, int row, int col, int w, int h, bool) override {
        if (row < 0 || row >= files_.size()) return;
        const auto& id = files_[row];
        const auto f = host_.catalog->failureFor(id);
        juce::String s;
        if (col == colName)
            s = juce::File::isAbsolutePath(id) ? juce::File(id).getFileNameWithoutExtension() : id.fromLastOccurrenceOf(":", false, false);
        else if (col == colFormat)
            s = id.startsWith("AudioUnit:") ? juce::String("Audio Unit")
                : id.endsWithIgnoreCase(".vst3") ? juce::String("VST3")
                : juce::File(id).getFileExtension().trimCharactersAtStart(".").toUpperCase();
        else if (col == colReason) s = f.reason;
        else if (col == colWhen) s = f.attempts > 0 ? f.when.formatted("%d %b %Y %H:%M") : juce::String("-");
        else if (col == colTries) s = f.attempts > 0 ? juce::String(f.attempts) : juce::String("-");
        g.setColour(col == colReason ? T().warning : (col == colName ? T().text : T().textDim));
        g.setFont(T().font(col == colName ? T().fontSize : T().smallFontSize + 1.0f));
        g.drawText(s, 6, 0, w - 10, h, juce::Justification::centredLeft, true);
    }
    juce::String getCellTooltip(int row, int) override { return row >= 0 && row < files_.size() ? files_[row] : juce::String(); }

    SettingsHost& host_;
    juce::TableListBox table_;
    juce::TextButton retry_{"Try selected again"}, retryAll_{"Try all again"}, reveal_{"Show the file"};
    juce::Label hint_;
    juce::StringArray files_;
};

// ------------------------------------------------------------------ formats and folders

class PluginSettingsPage::Where final : public juce::Component, private juce::ListBoxModel {
public:
    explicit Where(SettingsHost& host) : host_(host) {
        auto& catalog = *host_.catalog;
        for (auto* format : host_.scanner->formats().getFormats()) {
            auto* t = formatToggles_.add(new juce::ToggleButton(format->getName() == "AudioUnit" ? juce::String("Audio Units")
                                                                                                    : format->getName()));
            const juce::String name = format->getName();
            t->setToggleState(catalog.isFormatOn(name), juce::dontSendNotification);
            t->onClick = [this, t, name] { host_.catalog->setFormatOn(name, t->getToggleState()); };
            addAndMakeVisible(t);
            auto* note = formatNotes_.add(new juce::Label());
            if (name == "AudioUnit")
                note->setText("macOS keeps the list of installed Audio Units itself, so there are no folders to choose: Signalbox "
                              "asks the system for all of them.",
                              juce::dontSendNotification);
            else {
                const auto folders = PluginScanner::defaultFolders(*format);
                note->setText("Standard folders: " + (folders.isEmpty() ? juce::String("none on this system")
                                                                         : folders.joinIntoString(",  ")),
                              juce::dontSendNotification);
            }
            note->setColour(juce::Label::textColourId, T().textDim);
            note->setFont(T().font(T().smallFontSize));
            note->setJustificationType(juce::Justification::topLeft);
            note->setMinimumHorizontalScale(0.8f);
            addAndMakeVisible(note);
        }

        standard_.setToggleState(catalog.useStandardFolders(), juce::dontSendNotification);
        standard_.setTooltip("Look where plugin installers put plugins, and (on a Mac) every installed Audio Unit");
        standard_.onClick = [this] { host_.catalog->setUseStandardFolders(standard_.getToggleState()); };
        addAndMakeVisible(standard_);

        folders_.setModel(this);
        folders_.setRowHeight(24);
        folders_.setColour(juce::ListBox::backgroundColourId, T().panel);
        folders_.setColour(juce::ListBox::outlineColourId, T().border);
        folders_.setOutlineThickness(1);
        addAndMakeVisible(folders_);
        add_.onClick = [this] {
            chooser_ = std::make_unique<juce::FileChooser>("Choose a folder with plugins in it", juce::File());
            chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                  [this](const juce::FileChooser& fc) {
                                      const auto f = fc.getResult();
                                      if (!f.isDirectory()) return;
                                      host_.catalog->addFolder(f.getFullPathName());
                                      folders_.updateContent();
                                      remove_.setEnabled(true);
                                  });
        };
        remove_.onClick = [this] {
            const int row = folders_.getSelectedRow();
            if (row < 0) return;
            host_.catalog->removeFolder(host_.catalog->folders()[row]);
            folders_.updateContent();
            folders_.repaint();
        };
        for (auto* b : {&add_, &remove_}) addAndMakeVisible(b);
        foldersNote_.setText("Extra folders are searched too, with their subfolders: plugins on an external drive, a portable "
                             "folder, or builds of your own. Changes apply on the next scan.",
                             juce::dontSendNotification);
        foldersNote_.setColour(juce::Label::textColourId, T().textDim);
        foldersNote_.setFont(T().font(T().smallFontSize));
        foldersNote_.setJustificationType(juce::Justification::topLeft);
        addAndMakeVisible(foldersNote_);
    }
    ~Where() override { folders_.setModel(nullptr); }

    void paint(juce::Graphics& g) override {
        heading(g, "Formats to scan and list", formatsHeading_);
        heading(g, "Where to look", whereHeading_);
    }

    void resized() override {
        auto r = getLocalBounds();
        formatsHeading_ = r.removeFromTop(26);
        for (int i = 0; i < formatToggles_.size(); ++i) {
            auto row = r.removeFromTop(48);
            formatToggles_[i]->setBounds(row.removeFromLeft(150).removeFromTop(24));
            formatNotes_[i]->setBounds(row.withTrimmedTop(3));
        }
        r.removeFromTop(10);
        whereHeading_ = r.removeFromTop(26);
        standard_.setBounds(r.removeFromTop(26).removeFromLeft(320));
        r.removeFromTop(4);
        foldersNote_.setBounds(r.removeFromTop(32));
        auto buttons = r.removeFromBottom(30);
        add_.setBounds(buttons.removeFromLeft(130).reduced(0, 2));
        buttons.removeFromLeft(8);
        remove_.setBounds(buttons.removeFromLeft(100).reduced(0, 2));
        r.removeFromBottom(6);
        folders_.setBounds(r);
    }

private:
    int getNumRows() override { return host_.catalog->folders().size(); }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override {
        const auto& folders = host_.catalog->folders();
        if (row < 0 || row >= folders.size()) return;
        g.fillAll(selected ? T().accent.withAlpha(0.25f) : (row % 2 ? T().panel : T().panelAlt));
        const juce::File f(folders[row]);
        g.setColour(f.isDirectory() ? T().text : T().warning);
        g.setFont(T().font(T().fontSize));
        g.drawText(folders[row] + (f.isDirectory() ? juce::String() : "   (not found)"), 8, 0, w - 16, h,
                   juce::Justification::centredLeft, true);
    }
    void paintOverChildren(juce::Graphics& g) override {
        if (host_.catalog->folders().isEmpty()) {
            g.setColour(T().textDim);
            g.setFont(T().font(T().fontSize));
            g.drawText("No extra folders. Add one below.", folders_.getBounds(), juce::Justification::centred);
        }
    }

    SettingsHost& host_;
    juce::OwnedArray<juce::ToggleButton> formatToggles_;
    juce::OwnedArray<juce::Label> formatNotes_;
    juce::ToggleButton standard_{"Search the standard plugin folders"};
    juce::ListBox folders_;
    juce::TextButton add_{"Add a folder..."}, remove_{"Remove"};
    juce::Label foldersNote_;
    juce::Rectangle<int> formatsHeading_, whereHeading_;
    std::unique_ptr<juce::FileChooser> chooser_;
};

// ------------------------------------------------------------------ the page

PluginSettingsPage::PluginSettingsPage(SettingsHost& host) : host_(host) {
    installed_ = std::make_unique<Installed>(host_);
    problems_ = std::make_unique<Problems>(host_);
    where_ = std::make_unique<Where>(host_);
    addChildComponent(*installed_);
    addChildComponent(*problems_);
    addChildComponent(*where_);
    if (host_.makeExtensionManager) signalbox_ = host_.makeExtensionManager();
    if (auto* m = dynamic_cast<ExtensionManager*>(signalbox_.get())) {
        m->setSoundsOnly();
        addChildComponent(*signalbox_);
    } else {
        signalbox_.reset();
    }
    signalboxTab_.setTooltip("Instruments and effects that come with Signalbox, and Faust or WebAssembly ones you add");
    signalboxTab_.setVisible(signalbox_ != nullptr);
    for (auto* b : {&signalboxTab_, &installedTab_, &problemsTab_, &whereTab_}) {
        b->setRadioGroupId(9101);
        b->setClickingTogglesState(false);
        setRole(*b, "accent");
        addAndMakeVisible(b);
    }
    whereTab_.setButtonText("Formats and folders");
    signalboxTab_.onClick = [this] { showSection("signalbox"); };
    installedTab_.onClick = [this] { showSection("installed"); };
    problemsTab_.onClick = [this] { showSection("problems"); };
    whereTab_.onClick = [this] { showSection("where"); };

    scan_.setTooltip("Check new or changed plugins only. Fast after the first time.");
    scan_.onClick = [this] {
        if (host_.scanPlugins) host_.scanPlugins();
    };
    rescanAll_.setTooltip("Forget what earlier scans found (blocked plugins included) and check every plugin again");
    rescanAll_.onClick = [this] {
        if (host_.rescanAllPlugins) host_.rescanAllPlugins();
    };
    addAndMakeVisible(scan_);
    addAndMakeVisible(rescanAll_);
    status_.setColour(juce::Label::textColourId, T().textDim);
    status_.setFont(T().font(T().smallFontSize));
    status_.setMinimumHorizontalScale(0.7f);
    addAndMakeVisible(status_);
    host_.catalog->addChangeListener(this);
    // Problems first when there are any, so they are not missed.
    showSection(host_.scanner->list().getBlacklistedFiles().isEmpty() ? "installed" : "problems");
    refreshHeader();
    startTimerHz(4);
}

PluginSettingsPage::~PluginSettingsPage() { host_.catalog->removeChangeListener(this); }

void PluginSettingsPage::showSection(const juce::String& id) {
    section_ = id == "problems" || id == "where" || (id == "signalbox" && signalbox_) ? id : juce::String("installed");
    if (signalbox_) signalbox_->setVisible(section_ == "signalbox");
    // Scanning is about AU, VST3 and CLAP only.
    for (auto* c : std::initializer_list<juce::Component*>{&scan_, &rescanAll_, &status_}) c->setVisible(section_ != "signalbox");
    signalboxTab_.setToggleState(section_ == "signalbox", juce::dontSendNotification);
    installed_->setVisible(section_ == "installed");
    problems_->setVisible(section_ == "problems");
    where_->setVisible(section_ == "where");
    installedTab_.setToggleState(section_ == "installed", juce::dontSendNotification);
    problemsTab_.setToggleState(section_ == "problems", juce::dontSendNotification);
    whereTab_.setToggleState(section_ == "where", juce::dontSendNotification);
}

void PluginSettingsPage::refreshHeader() {
    const int total = host_.scanner->list().getNumTypes();
    const int blocked = host_.scanner->list().getBlacklistedFiles().size();
    installedTab_.setButtonText("AU, VST3 and CLAP (" + juce::String(total) + ")");
    problemsTab_.setButtonText(blocked > 0 ? "Problems (" + juce::String(blocked) + ")" : juce::String("Problems"));
    const bool scanning = host_.isScanning && host_.isScanning();
    scan_.setEnabled(!scanning);
    rescanAll_.setEnabled(!scanning);
    scan_.setButtonText(scanning ? "Scanning..." : "Scan for new plugins");
    auto status = host_.scanStatus ? host_.scanStatus() : juce::String();
    if (status.isEmpty()) status = juce::String(total) + " plugins found so far.";
    status_.setText(status, juce::dontSendNotification);
}

void PluginSettingsPage::timerCallback() {
    juce::String sig;
    sig << host_.scanner->list().getNumTypes() << "/" << host_.scanner->list().getBlacklistedFiles().size() << "/"
        << (host_.isScanning && host_.isScanning() ? 1 : 0) << "/" << (host_.scanStatus ? host_.scanStatus() : juce::String());
    if (sig == signature_) return;
    signature_ = sig;
    refreshHeader();
    installed_->refresh(false);
    problems_->refresh();
}

void PluginSettingsPage::changeListenerCallback(juce::ChangeBroadcaster*) {
    installed_->refresh(true);
    problems_->refresh();
}

void PluginSettingsPage::paint(juce::Graphics& g) {
    g.setColour(T().text);
    g.setFont(T().font(T().titleFontSize + 3.0f, true));
    g.drawText("Plugins", 0, 0, getWidth(), 26, juce::Justification::centredLeft);
    g.setColour(T().textDim);
    g.setFont(T().font(T().fontSize));
    g.drawFittedText("Instruments and effects in any format: Signalbox's own, Audio Units, VST3 and CLAP. Third-party plugins are "
                     "checked in a helper process, so one that crashes cannot take Signalbox down.",
                     0, 28, getWidth(), 34, juce::Justification::topLeft, 2);
}

void PluginSettingsPage::resized() {
    auto r = getLocalBounds().withTrimmedTop(66);
    auto top = r.removeFromTop(30);
    if (signalbox_) {
        signalboxTab_.setBounds(top.removeFromLeft(100).reduced(0, 2));
        top.removeFromLeft(4);
    }
    installedTab_.setBounds(top.removeFromLeft(170).reduced(0, 2));
    top.removeFromLeft(4);
    problemsTab_.setBounds(top.removeFromLeft(110).reduced(0, 2));
    top.removeFromLeft(4);
    whereTab_.setBounds(top.removeFromLeft(150).reduced(0, 2));
    rescanAll_.setBounds(top.removeFromRight(140).reduced(0, 2));
    top.removeFromRight(6);
    scan_.setBounds(top.removeFromRight(160).reduced(0, 2));
    if (signalbox_) signalbox_->setBounds(r.withTrimmedTop(4));
    status_.setBounds(r.removeFromTop(22));
    r.removeFromTop(4);
    for (auto* c : std::initializer_list<juce::Component*>{installed_.get(), problems_.get(), where_.get()}) c->setBounds(r);
}

}  // namespace signalbox::app
