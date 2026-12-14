// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "SamplesSection.h"

#include <utility>

#include <cmath>

#include "LibraryStore.h"
#include "Theme.h"
#include "signalbox/Session.h"
#include "signalbox/api/ApiHost.h"

namespace signalbox::app {

namespace {
const Theme& T() { return Theme::current(); }
constexpr int kRowHeight = 38;
constexpr int kWaveWidth = 58;
constexpr int kStarWidth = 24;
constexpr size_t kPage = 300;

juce::String str(const std::string& s) { return juce::String::fromUTF8(s.c_str()); }

juce::String bpmText(double bpm) {
    if (bpm <= 0) return {};
    return std::abs(bpm - std::round(bpm)) < 0.01 ? juce::String(static_cast<int>(std::lround(bpm))) : juce::String(bpm, 1);
}

juce::String secondsText(double s) {
    if (s < 10.0) return juce::String(s, 2) + " s";
    if (s < 60.0) return juce::String(s, 1) + " s";
    return juce::String(static_cast<int>(s) / 60) + ":" + juce::String(static_cast<int>(s) % 60).paddedLeft('0', 2);
}

juce::String keyText(const std::string& key) {
    if (key.empty()) return {};
    juce::String k = str(key);
    return k.endsWithChar('m') ? k.dropLastCharacters(1) + " minor" : k + " major";
}

void drawOverview(juce::Graphics& g, juce::Rectangle<float> r, const std::vector<uint8_t>& overview, juce::Colour c,
                  float progress = -1.0f) {
    if (overview.empty()) return;
    const float mid = r.getCentreY();
    const float w = r.getWidth() / static_cast<float>(overview.size());
    for (size_t i = 0; i < overview.size(); ++i) {
        const float h = std::max(1.0f, overview[i] / 255.0f * r.getHeight() * 0.5f);
        const float x = r.getX() + static_cast<float>(i) * w;
        const bool played = progress >= 0.0f && x < r.getX() + progress * r.getWidth();
        g.setColour(played ? c : c.withAlpha(progress >= 0.0f ? 0.45f : 0.85f));
        g.fillRect(x, mid - h, std::max(1.0f, w - (w > 2.5f ? 1.0f : 0.0f)), h * 2.0f);
    }
}

void drawStar(juce::Graphics& g, juce::Rectangle<float> r, bool on) {
    juce::Path star;
    star.addStar(r.getCentre(), 5, r.getWidth() * 0.22f, r.getWidth() * 0.48f);
    if (on) {
        g.setColour(T().solo);
        g.fillPath(star);
    } else {
        g.setColour(T().textDim.withAlpha(0.4f));
        g.strokePath(star, juce::PathStrokeType(1.0f));
    }
}

const char* kCategories[] = {"kick", "snare", "clap", "hihat", "cymbal", "tom", "percussion", "drums", "bass",
                             "vocal", "fx", "pad", "guitar", "keys", "strings", "brass", "synth"};
const char* kKeys[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

void styleToggle(juce::TextButton& b) {
    b.setClickingTogglesState(false);
    b.setColour(juce::TextButton::buttonOnColourId, T().accent);
    b.setColour(juce::TextButton::textColourOnId, T().textOnAccent);
}
}  // namespace

// ---------------------------------------------------------------- preview strip

class SamplesSection::PreviewStrip final : public juce::Component {
public:
    std::function<void(double)> onSeek;  // fraction 0..1
    void show(const SampleInfo* s, float progress) {
        const bool same = s && sample_ && s->path == sample_->path;
        if (!s) sample_.reset();
        else if (!same) sample_ = *s;
        if (!same || std::abs(progress - progress_) > 0.002f) {
            progress_ = progress;
            repaint();
        }
    }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(T().panelAlt);
        g.fillRoundedRectangle(r, 3.0f);
        if (!sample_) {
            g.setColour(T().textDim);
            g.setFont(T().font(T().smallFontSize));
            g.drawText("Select a sample to hear it", r, juce::Justification::centred);
            return;
        }
        drawOverview(g, r.reduced(3.0f, 4.0f), sample_->analysis.overview, T().waveform, progress_);
        if (progress_ >= 0.0f) {
            g.setColour(T().playhead);
            const float x = r.getX() + 3.0f + progress_ * (r.getWidth() - 6.0f);
            g.drawVerticalLine(static_cast<int>(x), r.getY(), r.getBottom());
        }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        if (sample_ && onSeek && getWidth() > 6)
            onSeek(juce::jlimit(0.0, 1.0, (e.position.x - 3.0) / (getWidth() - 6.0)));
    }

private:
    std::optional<SampleInfo> sample_;
    float progress_ = -1.0f;
};

// ---------------------------------------------------------------- section

SamplesSection::SamplesSection(Host host) : host_(std::move(host)) {
    query_.limit = kPage;
    for (auto* b : {&allButton_, &loopsButton_, &shotsButton_}) {
        styleToggle(*b);
        b->setRadioGroupId(4711);
        addAndMakeVisible(*b);
    }
    allButton_.setToggleState(true, juce::dontSendNotification);
    allButton_.setTooltip("Loops and one-shots");
    loopsButton_.setTooltip("Only loops: sounds with a tempo that repeat");
    shotsButton_.setTooltip("Only one-shots: single hits, notes and effects");
    allButton_.onClick = [this] { query_.type.clear(), runQuery(false); };
    loopsButton_.onClick = [this] { query_.type = "loop", runQuery(false); };
    shotsButton_.onClick = [this] { query_.type = "one-shot", runQuery(false); };
    for (auto* b : {&allButton_, &loopsButton_, &shotsButton_})
        b->onStateChange = nullptr, b->setClickingTogglesState(true);

    favButton_.setButtonText(juce::String::fromUTF8("\xE2\x98\x85"));
    favButton_.setTooltip("Only favorites");
    styleToggle(favButton_);
    favButton_.setClickingTogglesState(true);
    favButton_.onClick = [this] {
        query_.favorites = favButton_.getToggleState();
        runQuery(false);
    };
    addAndMakeVisible(favButton_);
    filterButton_.setTooltip("Filter by category, key, tempo, length, tag, collection or folder, and sort");
    filterButton_.onClick = [this] { showFilterMenu(); };
    addAndMakeVisible(filterButton_);

    filterText_.setFont(T().font(T().smallFontSize));
    filterText_.setColour(juce::Label::textColourId, T().accent);
    filterText_.setMinimumHorizontalScale(0.7f);
    addAndMakeVisible(filterText_);
    clearButton_.setTooltip("Clear the filters");
    clearButton_.onClick = [this] {
        const auto text = query_.text;
        query_ = {};
        query_.text = text;
        query_.limit = kPage;
        allButton_.setToggleState(true, juce::dontSendNotification);
        favButton_.setToggleState(false, juce::dontSendNotification);
        runQuery(false);
    };
    addChildComponent(clearButton_);

    list_.setModel(this);
    list_.setRowHeight(kRowHeight);
    list_.setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list_.setColour(juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    list_.setWantsKeyboardFocus(true);
    addAndMakeVisible(list_);

    strip_ = std::make_unique<PreviewStrip>();
    strip_->onSeek = [this](double f) {
        if (const auto* s = selected()) {
            const int row = list_.getSelectedRow();
            preview(row, f * s->analysis.seconds);
        }
    };
    addAndMakeVisible(*strip_);
    playButton_.setTooltip("Play or stop the selected sample (right arrow / left arrow)");
    playButton_.setButtonText(juce::String::fromUTF8("\xE2\x96\xB6"));
    playButton_.onClick = [this] { togglePreview(); };
    addAndMakeVisible(playButton_);
    syncButton_.setTooltip("Play loops at the project tempo (stretched, same pitch), in time with the beat");
    styleToggle(syncButton_);
    syncButton_.setClickingTogglesState(true);
    syncButton_.setToggleState(syncPreview_, juce::dontSendNotification);
    syncButton_.onClick = [this] {
        syncPreview_ = syncButton_.getToggleState();
        if (playingPath_.isNotEmpty()) preview(list_.getSelectedRow());
    };
    addAndMakeVisible(syncButton_);
    autoButton_.setTooltip("Play each sample as it is selected");
    styleToggle(autoButton_);
    autoButton_.setClickingTogglesState(true);
    autoButton_.setToggleState(previewOnSelect_, juce::dontSendNotification);
    autoButton_.onClick = [this] { previewOnSelect_ = autoButton_.getToggleState(); };
    addAndMakeVisible(autoButton_);
    gain_.setSliderStyle(juce::Slider::LinearHorizontal);
    gain_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    gain_.setRange(0.0, 1.5, 0.01);
    gain_.setValue(previewGain_, juce::dontSendNotification);
    gain_.setTooltip("Preview level");
    gain_.onValueChange = [this] { previewGain_ = static_cast<float>(gain_.getValue()); };
    addAndMakeVisible(gain_);

    status_.setFont(T().font(T().smallFontSize));
    status_.setColour(juce::Label::textColourId, T().textDim);
    status_.setMinimumHorizontalScale(0.7f);
    addAndMakeVisible(status_);
    foldersButton_.setTooltip("Your sample folders: add, remove, scan again");
    foldersButton_.onClick = [this] { showFoldersMenu(); };
    addAndMakeVisible(foldersButton_);

    addFolderButton_.onClick = [this] { addFolder(); };
    addChildComponent(addFolderButton_);
    emptyHint_.setText("Add the folders where you keep samples. Signalbox indexes them in the background: tempo, key, "
                       "loop or one-shot, and a category for each sound, so you can find them by any of those.",
                       juce::dontSendNotification);
    emptyHint_.setFont(T().font(T().smallFontSize));
    emptyHint_.setColour(juce::Label::textColourId, T().textDim);
    emptyHint_.setJustificationType(juce::Justification::centredTop);
    addChildComponent(emptyHint_);

    runQuery(false);
    startTimerHz(20);
}

SamplesSection::~SamplesSection() {
    stopTimer();
    list_.setModel(nullptr);
}

SampleLibrary* SamplesSection::library() const {
    auto* a = host_.api ? host_.api() : nullptr;
    return a ? &a->samples() : nullptr;
}

const SampleInfo* SamplesSection::selected() const {
    const int r = list_.getSelectedRow();
    return r >= 0 && r < static_cast<int>(results_.size()) ? &results_[static_cast<size_t>(r)] : nullptr;
}

void SamplesSection::setSearch(const juce::String& text) {
    if (text == search_ && !results_.empty()) return;
    search_ = text;
    query_.text = text.toStdString();
    runQuery(false);
}

void SamplesSection::refresh() { runQuery(true); }

void SamplesSection::runQuery(bool keepSelection) {
    auto* lib = library();
    const juce::String keep = keepSelection && selected() ? str(selected()->path) : juce::String();
    if (!keepSelection) query_.limit = kPage;
    if (lib) {
        auto r = lib->search(query_);
        results_ = std::move(r.samples);
        total_ = r.total;
        seenGeneration_ = lib->generation();
        if (!useWhenHere_.empty()) {
            const auto s = lib->get(useWhenHere_);
            if (!s || !s->remote) {
                const auto path = std::exchange(useWhenHere_, {});
                if (s) {
                    lib->markUsed(path);
                    activate(LibraryItem::fromFile(juce::File(str(path))));
                }
            } else if (!s->fetching) {
                useWhenHere_.clear();  // the download failed
            }
        }
    } else {
        results_.clear();
        total_ = 0;
    }
    lastRefreshMs_ = juce::Time::getMillisecondCounter();
    list_.updateContent();
    int sel = -1;
    for (size_t i = 0; keep.isNotEmpty() && i < results_.size(); ++i)
        if (str(results_[i].path) == keep) sel = static_cast<int>(i);
    if (sel >= 0) list_.selectRow(sel, true, true);
    else if (!keepSelection) list_.deselectAllRows();
    list_.repaint();
    updateFilterText();
    updateStatus();
    const bool noRoots = lib && lib->roots().empty();
    addFolderButton_.setVisible(noRoots);
    emptyHint_.setVisible(noRoots);
    list_.setVisible(!noRoots);
}

void SamplesSection::updateFilterText() {
    juce::StringArray parts;
    if (!query_.category.empty()) parts.add(str(query_.category));
    if (!query_.key.empty()) parts.add(keyText(query_.key) + (query_.keyRelative ? " + relative" : ""));
    if (query_.bpmMin > 0 || query_.bpmMax > 0)
        parts.add(bpmText(query_.bpmMin) + juce::String::fromUTF8("\xE2\x80\x93") + (query_.bpmMax > 0 ? bpmText(query_.bpmMax) : "") + " BPM");
    if (query_.maxSeconds > 0) parts.add("under " + secondsText(query_.maxSeconds));
    if (!query_.tag.empty()) parts.add("#" + str(query_.tag));
    if (!query_.collection.empty()) parts.add("in " + str(query_.collection));
    if (!query_.root.empty()) parts.add("in " + juce::File(str(query_.root)).getFileName());
    if (query_.where == "here") parts.add("on this computer");
    if (query_.where == "away") parts.add("not downloaded");
    if (query_.sort != "name") parts.add("by " + str(query_.sort));
    const bool any = !parts.isEmpty() || query_.favorites || !query_.type.empty();
    filterText_.setText(parts.joinIntoString(juce::String::fromUTF8(" \xC2\xB7 ")), juce::dontSendNotification);
    clearButton_.setVisible(any);
    filterButton_.setButtonText(parts.isEmpty() ? "Filters" : "Filters (" + juce::String(parts.size()) + ")");
}

void SamplesSection::updateStatus() {
    auto* lib = library();
    if (!lib) {
        status_.setText("The sample library starts with the API server.", juce::dontSendNotification);
        return;
    }
    const auto st = lib->status();
    juce::String text;
    if (total_ == static_cast<size_t>(st.samples)) text = juce::String(st.samples) + " samples";
    else text = juce::String(static_cast<juce::int64>(total_)) + " of " + juce::String(st.samples) + " samples";
    if (st.scanning)
        text << juce::String::fromUTF8(" \xC2\xB7 scanning ") << juce::File(str(st.folder)).getFileName() << " ("
             << juce::String(st.seen) << " files, " << juce::String(st.analysed) << " new)";
    status_.setText(text, juce::dontSendNotification);
}

void SamplesSection::timerCallback() {
    // The playhead of what is auditioned.
    float progress = -1.0f;
    if (host_.session) {
        const auto st = host_.session->preview().state();
        const juce::String now = st.playing ? str(st.name) : juce::String();
        if (now != playingPath_) {
            playingPath_ = now;
            list_.repaint();
            playButton_.setButtonText(juce::String::fromUTF8(st.playing ? "\xE2\x96\xA0" : "\xE2\x96\xB6"));
        }
        if (st.playing && st.length > 0) {
            progress = static_cast<float>(std::fmod(st.seconds, st.length) / st.length);
            for (int i = 0; i < static_cast<int>(results_.size()); ++i)
                if (str(results_[static_cast<size_t>(i)].path) == playingPath_) list_.repaintRow(i);
        }
    }
    const SampleInfo* shown = selected();
    if (playingPath_.isNotEmpty())
        for (const auto& s : results_)
            if (str(s.path) == playingPath_) shown = &s;
    strip_->show(shown, shown && str(shown->path) == playingPath_ ? progress : -1.0f);

    // New results while a scan runs (at most once a second) or after edits.
    if (auto* lib = library(); lib && lib->generation() != seenGeneration_) {
        const bool scanning = lib->status().scanning;
        if (!scanning || juce::Time::getMillisecondCounter() - lastRefreshMs_ > 1000) runQuery(true);
        else updateStatus();
    }
}

// ---------------------------------------------------------------- list

int SamplesSection::getNumRows() {
    return static_cast<int>(results_.size()) + (results_.size() < total_ ? 1 : 0);
}

bool SamplesSection::isFavorite(const SampleInfo& s) const {
    return s.favorite || LibraryStore::get().isFavorite(LibraryItem::fromFile(juce::File(str(s.path))).key());
}

void SamplesSection::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selectedRow) {
    if (row == static_cast<int>(results_.size())) {
        // The "more" row: reaching it loads the next page.
        g.setColour(T().textDim);
        g.setFont(T().font(T().smallFontSize));
        g.drawText("Showing " + juce::String(static_cast<juce::int64>(results_.size())) + " of " +
                       juce::String(static_cast<juce::int64>(total_)) + ". Scroll for more.",
                   0, 0, width, height, juce::Justification::centred);
        juce::MessageManager::callAsync([safe = juce::Component::SafePointer<SamplesSection>(this)] {
            if (!safe || safe->results_.size() >= safe->total_) return;
            safe->query_.limit = safe->results_.size() + kPage;
            safe->runQuery(true);
        });
        return;
    }
    if (row < 0 || row >= static_cast<int>(results_.size())) return;
    const auto& s = results_[static_cast<size_t>(row)];
    const bool playing = str(s.path) == playingPath_;
    auto r = juce::Rectangle<int>(0, 0, width, height);
    if (selectedRow) {
        g.setColour(T().accent.withAlpha(0.18f));
        g.fillRect(r);
        g.setColour(T().accent);
        g.fillRect(r.withWidth(2));
    } else if (row % 2 == 1) {
        g.setColour(T().panelAlt.withAlpha(0.35f));
        g.fillRect(r);
    }
    auto wave = r.removeFromLeft(kWaveWidth).reduced(4, 5).toFloat();
    g.setColour(T().window.withAlpha(0.6f));
    g.fillRoundedRectangle(wave, 2.0f);
    const auto colour = s.type() == "loop" ? T().clipAudio : T().clipMidi;
    drawOverview(g, wave.reduced(1.0f, 2.0f), s.analysis.overview, playing ? T().accent : colour);

    auto star = r.removeFromRight(kStarWidth).toFloat().withSizeKeepingCentre(14.0f, 14.0f);
    drawStar(g, star, isFavorite(s));

    r.removeFromLeft(2);
    auto top = r.removeFromTop(height / 2 + 1);
    g.setColour(s.remote ? T().textDim : T().text);
    g.setFont(T().font(T().fontSize));
    g.drawText(str(s.name), top.withTrimmedTop(3), juce::Justification::bottomLeft, true);

    juce::StringArray bits;
    if (s.remote) bits.add(s.fetching ? "Downloading" : !s.error.empty() ? "Download failed" : "Not downloaded");
    bits.add(s.type() == "loop" ? "Loop" : "One-shot");
    if (s.bpm() > 0) bits.add(bpmText(s.bpm()) + " BPM");
    if (!s.key().empty()) bits.add(str(s.key()));
    bits.add(secondsText(s.analysis.seconds));
    if (!s.category().empty()) bits.add(str(s.category()));
    if (!s.error.empty() && !s.remote) bits.add("can't read");
    g.setColour(T().textDim);
    g.setFont(T().font(T().smallFontSize));
    g.drawText(bits.joinIntoString(juce::String::fromUTF8(" \xC2\xB7 ")), r.withTrimmedBottom(3),
               juce::Justification::topLeft, true);
}

void SamplesSection::listBoxItemClicked(int row, const juce::MouseEvent& e) {
    if (row < 0 || row >= static_cast<int>(results_.size())) return;
    if (e.mods.isPopupMenu()) {
        showRowMenu(row);
        return;
    }
    if (e.x >= list_.getVisibleRowWidth() - kStarWidth) {
        const auto& s = results_[static_cast<size_t>(row)];
        setFavorite(s, !isFavorite(s));
        return;
    }
    // Clicking the selected row again plays it again.
    if (previewOnSelect_ && row == list_.getSelectedRow() && e.getNumberOfClicks() == 1) preview(row);
}

void SamplesSection::listBoxItemDoubleClicked(int row, const juce::MouseEvent&) { returnKeyPressed(row); }

void SamplesSection::returnKeyPressed(int row) {
    if (row < 0 || row >= static_cast<int>(results_.size())) return;
    const auto& s = results_[static_cast<size_t>(row)];
    if (s.remote) {
        // Not on this computer yet: ask for it, and use it when it is here.
        if (auto* a = host_.api ? host_.api() : nullptr; a && a->fetchSample(s.path)) useWhenHere_ = s.path;
        return;
    }
    if (auto* lib = library()) lib->markUsed(s.path);
    activate(LibraryItem::fromFile(juce::File(str(s.path))));
}

void SamplesSection::selectedRowsChanged(int row) {
    if (previewOnSelect_ && row >= 0 && row < static_cast<int>(results_.size())) preview(row);
}

juce::var SamplesSection::getDragSourceDescription(const juce::SparseSet<int>& rows) {
    if (rows.isEmpty()) return {};
    const int row = rows[0];
    if (row < 0 || row >= static_cast<int>(results_.size())) return {};
    const auto& s = results_[static_cast<size_t>(row)];
    if (s.remote) {
        // Nothing to drag until the file is here; trying brings it down.
        if (auto* a = host_.api ? host_.api() : nullptr) a->fetchSample(s.path);
        return {};
    }
    if (auto* lib = library()) lib->markUsed(s.path);
    return LibraryItem::fromFile(juce::File(str(s.path))).toDrag();
}

juce::String SamplesSection::getTooltipForRow(int row) {
    if (row < 0 || row >= static_cast<int>(results_.size())) return {};
    const auto& s = results_[static_cast<size_t>(row)];
    juce::String t = str(s.path);
    if (s.bpm() > 0)
        t << "\n" << bpmText(s.bpm()) << " BPM ("
          << (s.bpmSet ? "set by you" : s.analysis.bpmFrom == "name" ? "from the name" : "detected") << ")";
    if (!s.key().empty())
        t << "\n" << keyText(s.key()) << " ("
          << (s.keySet ? "set by you" : s.analysis.keyFrom == "name" ? "from the name" : "detected") << ")";
    t << "\n" << s.analysis.sampleRate / 1000.0 << " kHz, " << (s.analysis.channels == 1 ? "mono" : "stereo");
    if (!s.tags.empty()) {
        juce::StringArray tags;
        for (const auto& x : s.tags) tags.add(str(x));
        t << "\nTags: " << tags.joinIntoString(", ");
    }
    if (!s.error.empty()) t << "\n" << str(s.error);
    if (s.remote)
        t << "\nNot on this computer yet. Select it to download and hear it; double-click downloads it onto the "
             "selected track.";
    else
        t << "\nDrag onto a track or a sampler. Double-click: the selected track. Right-click for more.";
    return t;
}

bool SamplesSection::keyPressed(const juce::KeyPress& key) {
    if (key == juce::KeyPress::rightKey) {
        preview(list_.getSelectedRow());
        return true;
    }
    if (key == juce::KeyPress::leftKey || key == juce::KeyPress::escapeKey) {
        stopPreview();
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- preview

void SamplesSection::preview(int row, double start) {
    auto* a = host_.api ? host_.api() : nullptr;
    if (!a || row < 0 || row >= static_cast<int>(results_.size())) return;
    const auto& s = results_[static_cast<size_t>(row)];
    if (!s.error.empty() && !s.remote) return;
    try {
        a->preview(s.path, syncPreview_, s.type() == "loop", previewGain_, start);
    } catch (const std::exception&) {
    }
}

void SamplesSection::stopPreview() {
    if (host_.session) host_.session->preview().stop();
}

void SamplesSection::togglePreview() {
    if (playingPath_.isNotEmpty()) stopPreview();
    else preview(list_.getSelectedRow());
}

// ---------------------------------------------------------------- edits

void SamplesSection::change(const SampleInfo& s, const SampleLibrary::Change& c) {
    auto* lib = library();
    if (!lib) return;
    std::string error;
    lib->update(s.path, c, error);
    runQuery(true);
}

void SamplesSection::setFavorite(const SampleInfo& s, bool on) {
    SampleLibrary::Change c;
    c.favorite = on;
    LibraryStore::get().setFavorite(LibraryItem::fromFile(juce::File(str(s.path))), on);
    change(s, c);
}

void SamplesSection::editTags(const SampleInfo& s) {
    juce::StringArray tags;
    for (const auto& t : s.tags) tags.add(str(t));
    prompt_ = std::make_unique<juce::AlertWindow>("Tags", "Tags for " + str(s.name) + ", separated by commas",
                                                  juce::MessageBoxIconType::NoIcon, this);
    prompt_->addTextEditor("tags", tags.joinIntoString(", "), "Tags");
    prompt_->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    prompt_->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    prompt_->enterModalState(true, juce::ModalCallbackFunction::create(
                                       [safe = juce::Component::SafePointer<SamplesSection>(this), s](int r) {
                                           if (!safe || !safe->prompt_) return;
                                           const auto text = safe->prompt_->getTextEditorContents("tags");
                                           safe->prompt_.reset();
                                           if (r != 1) return;
                                           juce::StringArray list;
                                           list.addTokens(text, ",", "");
                                           list.trim();
                                           list.removeEmptyStrings();
                                           std::vector<std::string> tags;
                                           for (const auto& t : list) tags.push_back(t.toStdString());
                                           LibraryStore::get().setTags(LibraryItem::fromFile(juce::File(str(s.path))), list);
                                           SampleLibrary::Change c;
                                           c.tags = tags;
                                           safe->change(s, c);
                                       }));
}

void SamplesSection::addToNewCollection(const SampleInfo& s) {
    prompt_ = std::make_unique<juce::AlertWindow>("New collection", "A collection is your own list of samples, such as "
                                                                    "the sounds for one song.",
                                                  juce::MessageBoxIconType::NoIcon, this);
    prompt_->addTextEditor("name", "", "Name");
    prompt_->addButton("Add", 1, juce::KeyPress(juce::KeyPress::returnKey));
    prompt_->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    prompt_->enterModalState(true, juce::ModalCallbackFunction::create(
                                       [safe = juce::Component::SafePointer<SamplesSection>(this), s](int r) {
                                           if (!safe || !safe->prompt_) return;
                                           const auto name = safe->prompt_->getTextEditorContents("name").trim();
                                           safe->prompt_.reset();
                                           if (r != 1 || name.isEmpty()) return;
                                           auto cols = s.collections;
                                           cols.push_back(name.toStdString());
                                           SampleLibrary::Change c;
                                           c.collections = cols;
                                           safe->change(s, c);
                                       }));
}

void SamplesSection::setTempo(const SampleInfo& s) {
    prompt_ = std::make_unique<juce::AlertWindow>("Tempo", "The tempo of " + str(s.name) + " in BPM (0: none)",
                                                  juce::MessageBoxIconType::NoIcon, this);
    prompt_->addTextEditor("bpm", s.bpm() > 0 ? bpmText(s.bpm()) : juce::String(), "BPM");
    prompt_->addButton("Set", 1, juce::KeyPress(juce::KeyPress::returnKey));
    prompt_->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    prompt_->enterModalState(true, juce::ModalCallbackFunction::create(
                                       [safe = juce::Component::SafePointer<SamplesSection>(this), s](int r) {
                                           if (!safe || !safe->prompt_) return;
                                           const auto text = safe->prompt_->getTextEditorContents("bpm").trim();
                                           safe->prompt_.reset();
                                           if (r != 1 || text.isEmpty()) return;
                                           SampleLibrary::Change c;
                                           c.bpm = std::optional<double>(juce::jlimit(0.0, 999.0, text.getDoubleValue()));
                                           safe->change(s, c);
                                       }));
}

// ---------------------------------------------------------------- menus

void SamplesSection::showRowMenu(int row) {
    if (row < 0 || row >= static_cast<int>(results_.size())) return;
    list_.selectRow(row);
    const SampleInfo s = results_[static_cast<size_t>(row)];
    auto* lib = library();
    const auto facets = lib ? lib->facets() : SampleLibrary::Facets{};
    juce::PopupMenu m;
    m.addItem("Play", [this, row] { preview(row); });
    m.addItem("Put on the selected track", [this, row] { returnKeyPressed(row); });
    if (host_.loadIntoSampler)
        m.addItem("Play it from a sampler (new track)", [this, s] {
            if (auto* l = library()) l->markUsed(s.path);
            host_.loadIntoSampler(juce::File(str(s.path)));
        });
    m.addSeparator();
    const bool fav = isFavorite(s);
    m.addItem(fav ? "Remove from favorites" : "Add to favorites", [this, s, fav] { setFavorite(s, !fav); });
    m.addItem("Tags...", [this, s] { editTags(s); });
    juce::PopupMenu cols;
    for (const auto& f : facets.collections) {
        const bool in = std::find(s.collections.begin(), s.collections.end(), f.name) != s.collections.end();
        cols.addItem(str(f.name), true, in, [this, s, name = f.name, in] {
            auto list = s.collections;
            if (in) list.erase(std::remove(list.begin(), list.end(), name), list.end());
            else list.push_back(name);
            SampleLibrary::Change c;
            c.collections = list;
            change(s, c);
        });
    }
    if (!facets.collections.empty()) cols.addSeparator();
    cols.addItem("New collection...", [this, s] { addToNewCollection(s); });
    m.addSubMenu("Collections", cols);
    m.addSeparator();

    juce::PopupMenu type;
    auto setType = [this, s](std::optional<std::string> t) {
        SampleLibrary::Change c;
        c.type = t;
        change(s, c);
    };
    type.addItem("Loop", true, s.type() == "loop", [setType] { setType(std::string("loop")); });
    type.addItem("One-shot", true, s.type() == "one-shot", [setType] { setType(std::string("one-shot")); });
    type.addItem("As detected (" + str(s.analysis.type) + ")", s.typeSet.has_value(), false,
                 [setType] { setType(std::nullopt); });
    m.addSubMenu("Type", type);
    juce::PopupMenu tempo;
    tempo.addItem("Set the tempo...", [this, s] { setTempo(s); });
    for (double f : {0.5, 2.0})
        if (s.bpm() > 0)
            tempo.addItem((f < 1 ? "Half: " : "Double: ") + bpmText(s.bpm() * f) + " BPM", [this, s, f] {
                SampleLibrary::Change c;
                c.bpm = std::optional<double>(s.bpm() * f);
                change(s, c);
            });
    tempo.addItem("As detected" + (s.analysis.bpm > 0 ? " (" + bpmText(s.analysis.bpm) + ")" : juce::String(" (none)")),
                  s.bpmSet.has_value(), false, [this, s] {
                      SampleLibrary::Change c;
                      c.bpm = std::optional<double>();
                      change(s, c);
                  });
    m.addSubMenu("Tempo", tempo);
    juce::PopupMenu key;
    auto setKey = [this, s](std::optional<std::string> k) {
        SampleLibrary::Change c;
        c.key = k;
        change(s, c);
    };
    juce::PopupMenu major, minor;
    for (const char* k : kKeys) {
        major.addItem(juce::String(k) + " major", true, s.key() == k, [setKey, k] { setKey(std::string(k)); });
        minor.addItem(juce::String(k) + " minor", true, s.key() == std::string(k) + "m",
                      [setKey, k] { setKey(std::string(k) + "m"); });
    }
    key.addSubMenu("Major", major);
    key.addSubMenu("Minor", minor);
    key.addItem("No key", true, s.keySet && s.keySet->empty(), [setKey] { setKey(std::string()); });
    key.addItem("As detected" + (s.analysis.key.empty() ? juce::String(" (none)") : " (" + str(s.analysis.key) + ")"),
                s.keySet.has_value(), false, [setKey] { setKey(std::nullopt); });
    m.addSubMenu("Key", key);
    juce::PopupMenu cat;
    for (const char* c : kCategories)
        cat.addItem(c, true, s.category() == c, [this, s, c] {
            SampleLibrary::Change ch;
            ch.category = std::optional<std::string>(c);
            change(s, ch);
        });
    cat.addItem("As detected", s.categorySet.has_value(), false, [this, s] {
        SampleLibrary::Change ch;
        ch.category = std::optional<std::string>();
        change(s, ch);
    });
    m.addSubMenu("Category", cat);
    m.addSeparator();
    m.addItem(
#if JUCE_MAC
        "Show in Finder",
#else
        "Show the file",
#endif
        [s] { juce::File(str(s.path)).revealToUser(); });
    m.showMenuAsync(juce::PopupMenu::Options().withMousePosition());
}

void SamplesSection::showFilterMenu() {
    auto* lib = library();
    if (!lib) return;
    const auto f = lib->facets();
    juce::PopupMenu m;
    auto set = [this](std::function<void(SampleQuery&)> fn) {
        return [this, fn] {
            fn(query_);
            runQuery(false);
        };
    };

    juce::PopupMenu cat;
    cat.addItem("Any", true, query_.category.empty(), set([](SampleQuery& q) { q.category.clear(); }));
    for (const auto& c : f.categories)
        cat.addItem(str(c.name) + "  (" + juce::String(c.count) + ")", true, query_.category == c.name,
                    set([name = c.name](SampleQuery& q) { q.category = name; }));
    m.addSubMenu("Category", cat);

    juce::PopupMenu key;
    key.addItem("Any", true, query_.key.empty(), set([](SampleQuery& q) { q.key.clear(); }));
    for (const auto& k : f.keys)
        key.addItem(keyText(k.name) + "  (" + juce::String(k.count) + ")", true, query_.key == k.name,
                    set([name = k.name](SampleQuery& q) { q.key = name; }));
    key.addSeparator();
    key.addItem("Include the relative key (C with A minor)", true, query_.keyRelative,
                set([](SampleQuery& q) { q.keyRelative = !q.keyRelative; }));
    m.addSubMenu("Key", key);

    juce::PopupMenu tempo;
    tempo.addItem("Any", true, query_.bpmMin == 0 && query_.bpmMax == 0,
                  set([](SampleQuery& q) { q.bpmMin = q.bpmMax = 0; }));
    if (host_.session) {
        const auto st = host_.session->state();
        if (!st.clocks.empty()) {
            const double bpm = st.clocks.front().bpm;
            tempo.addItem("Near the project tempo (" + bpmText(bpm) + " BPM)", true, false,
                          set([bpm](SampleQuery& q) {
                              q.bpmMin = bpm * 0.95;
                              q.bpmMax = bpm * 1.05;
                          }));
        }
    }
    for (auto [lo, hi] : std::vector<std::pair<int, int>>{{60, 90}, {90, 110}, {110, 130}, {130, 150}, {150, 200}})
        tempo.addItem(juce::String(lo) + juce::String::fromUTF8("\xE2\x80\x93") + juce::String(hi) + " BPM", true,
                      query_.bpmMin == lo && query_.bpmMax == hi, set([lo = lo, hi = hi](SampleQuery& q) {
                          q.bpmMin = lo;
                          q.bpmMax = hi;
                      }));
    m.addSubMenu("Tempo", tempo);

    juce::PopupMenu len;
    for (double s : {0.0, 1.0, 4.0, 30.0})
        len.addItem(s == 0 ? juce::String("Any length") : "Under " + secondsText(s), true, query_.maxSeconds == s,
                    set([s](SampleQuery& q) { q.maxSeconds = s; }));
    m.addSubMenu("Length", len);

    if (!f.tags.empty()) {
        juce::PopupMenu tags;
        tags.addItem("Any", true, query_.tag.empty(), set([](SampleQuery& q) { q.tag.clear(); }));
        for (const auto& t : f.tags)
            tags.addItem(str(t.name) + "  (" + juce::String(t.count) + ")", true, query_.tag == t.name,
                         set([name = t.name](SampleQuery& q) { q.tag = name; }));
        m.addSubMenu("Tag", tags);
    }
    if (!f.collections.empty()) {
        juce::PopupMenu cols;
        cols.addItem("Any", true, query_.collection.empty(), set([](SampleQuery& q) { q.collection.clear(); }));
        for (const auto& c : f.collections)
            cols.addItem(str(c.name) + "  (" + juce::String(c.count) + ")", true, query_.collection == c.name,
                         set([name = c.name](SampleQuery& q) { q.collection = name; }));
        m.addSubMenu("Collection", cols);
    }
    const auto roots = lib->roots();
    if (roots.size() > 1) {
        juce::PopupMenu folders;
        folders.addItem("All folders", true, query_.root.empty(), set([](SampleQuery& q) { q.root.clear(); }));
        for (const auto& r : roots)
            folders.addItem(juce::File(str(r)).getFileName(), true, query_.root == r,
                            set([r](SampleQuery& q) { q.root = r; }));
        m.addSubMenu("Folder", folders);
    }
    if (f.away > 0 || !query_.where.empty()) {
        juce::PopupMenu where;
        where.addItem("Everything", true, query_.where.empty(), set([](SampleQuery& q) { q.where.clear(); }));
        where.addItem("On this computer", true, query_.where == "here", set([](SampleQuery& q) { q.where = "here"; }));
        where.addItem("Not downloaded  (" + juce::String(f.away) + ")", true, query_.where == "away",
                      set([](SampleQuery& q) { q.where = "away"; }));
        m.addSubMenu("Where", where);
    }
    m.addSeparator();
    juce::PopupMenu sort;
    for (auto [id, label] : std::vector<std::pair<std::string, const char*>>{{"name", "Name"},
                                                                              {"bpm", "Tempo"},
                                                                              {"key", "Key"},
                                                                              {"length", "Length"},
                                                                              {"recent", "Recently used"},
                                                                              {"added", "Newest files"}})
        sort.addItem(label, true, query_.sort == id, set([id = id](SampleQuery& q) { q.sort = id; }));
    m.addSubMenu("Sort by", sort);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&filterButton_));
}

void SamplesSection::showFoldersMenu() {
    auto* lib = library();
    if (!lib) return;
    juce::PopupMenu m;
    const auto roots = lib->roots();
    for (const auto& r : roots) {
        juce::PopupMenu one;
        one.addItem("Scan again", [lib, r] { lib->scan(r); });
        one.addItem("Show the folder", [r] { juce::File(str(r)).revealToUser(); });
        one.addItem("Remove from the library", [this, lib, r] {
            lib->removeRoot(r);
            runQuery(false);
        });
        m.addSubMenu(juce::File(str(r)).getFileName(), one);
    }
    if (!roots.empty()) m.addSeparator();
    m.addItem("Add a folder...", [this] { addFolder(); });
    // Folders sample apps keep their downloads in, when they are here and not added yet.
    for (const auto& source : knownSampleSources(juce::File::getSpecialLocation(juce::File::userHomeDirectory).getFullPathName().toStdString())) {
        if (!source.exists) continue;
        const auto path = juce::File(str(source.path)).getFullPathName().toStdString();
        bool added = false;
        for (const auto& r : roots)
            if (path == r || juce::File(str(path)).isAChildOf(juce::File(str(r)))) added = true;
        if (added) continue;
        m.addItem("Add your sounds from " + str(source.name), [this, lib, path] {
            std::string error;
            if (!lib->addRoot(path, error))
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "Sample folders", str(error));
            runQuery(false);
        });
    }
    m.addItem("Scan all again", !roots.empty(), false, [lib] { lib->scan(); });
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&foldersButton_));
}

void SamplesSection::addFolder() {
    chooser_ = std::make_unique<juce::FileChooser>("Add a sample folder to the library",
                                                   juce::File::getSpecialLocation(juce::File::userMusicDirectory));
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [safe = juce::Component::SafePointer<SamplesSection>(this)](const juce::FileChooser& fc) {
                              if (!safe) return;
                              const auto f = fc.getResult();
                              auto* lib = safe->library();
                              if (!lib || !f.isDirectory()) return;
                              std::string error;
                              if (!lib->addRoot(f.getFullPathName().toStdString(), error))
                                  juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon,
                                                                         "Sample folders", str(error));
                              safe->runQuery(false);
                          });
}

// ---------------------------------------------------------------- layout

void SamplesSection::paint(juce::Graphics& g) {
    g.setColour(T().border);
    g.drawHorizontalLine(list_.getY() - 1, 0.0f, static_cast<float>(getWidth()));
    g.drawHorizontalLine(strip_->getY() - 5, 0.0f, static_cast<float>(getWidth()));
}

void SamplesSection::resized() {
    auto r = getLocalBounds().reduced(4, 2);
    auto row1 = r.removeFromTop(24);
    const int w = row1.getWidth();
    favButton_.setBounds(row1.removeFromRight(28).reduced(1));
    filterButton_.setBounds(row1.removeFromRight(w < 300 ? 64 : 84).reduced(1));
    const int seg = row1.getWidth() / 3;
    allButton_.setBounds(row1.removeFromLeft(seg - 6).reduced(1));
    loopsButton_.setBounds(row1.removeFromLeft(seg).reduced(1));
    shotsButton_.setBounds(row1.reduced(1));
    allButton_.setConnectedEdges(juce::Button::ConnectedOnRight);
    loopsButton_.setConnectedEdges(juce::Button::ConnectedOnRight | juce::Button::ConnectedOnLeft);
    shotsButton_.setConnectedEdges(juce::Button::ConnectedOnLeft);

    auto row2 = r.removeFromTop(clearButton_.isVisible() || filterText_.getText().isNotEmpty() ? 20 : 4);
    if (row2.getHeight() > 6) {
        clearButton_.setBounds(row2.removeFromRight(46).reduced(1));
        filterText_.setBounds(row2);
    } else {
        filterText_.setBounds({});
        clearButton_.setBounds({});
    }

    auto footer = r.removeFromBottom(22);
    foldersButton_.setBounds(footer.removeFromRight(62).reduced(1));
    status_.setBounds(footer);

    auto player = r.removeFromBottom(54).reduced(0, 3);
    auto controls = player.removeFromBottom(22);
    playButton_.setBounds(controls.removeFromLeft(30).reduced(1));
    syncButton_.setBounds(controls.removeFromLeft(46).reduced(1));
    autoButton_.setBounds(controls.removeFromLeft(46).reduced(1));
    gain_.setBounds(controls.reduced(4, 2));
    strip_->setBounds(player.withTrimmedBottom(2));
    r.removeFromBottom(4);

    list_.setBounds(r.withTrimmedTop(3));
    auto empty = r.withSizeKeepingCentre(juce::jmin(r.getWidth() - 16, 300), 150);
    addFolderButton_.setBounds(empty.removeFromTop(30));
    emptyHint_.setBounds(empty.withTrimmedTop(8));
}

}  // namespace signalbox::app
