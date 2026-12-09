// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "MixerView.h"

#include <algorithm>
#include <cmath>

namespace mainspring::app {

namespace {

constexpr int kStripWidth = 104;
constexpr int kHeaderHeight = 34;

juce::String gainText(double g) {
    if (g <= 0.00001) return "-inf dB";
    return juce::String(20.0 * std::log10(g), 1) + " dB";
}

bool hasLane(const StripInfo& s, const std::string& target) {
    for (const auto& l : s.automation)
        if (l.target == target && !l.points.empty()) return true;
    return false;
}

}  // namespace

// ------------------------------------------------------------------ Strip

class MixerView::Strip final : public juce::Component {
public:
    enum class Kind { Track, Bus, Master };

    Strip(MixerView& view, Kind kind, std::string id) : view_(view), kind_(kind), id_(std::move(id)) {
        name_.setJustificationType(juce::Justification::centred);
        name_.setFont(juce::FontOptions(13.0f, juce::Font::bold));
        addAndMakeVisible(name_);

        if (kind_ == Kind::Track) {
            output_.setTooltip("Where this track's audio goes");
            output_.onChange = [this] {
                if (updating_) return;
                const int i = output_.getSelectedId() - 2;
                session().setOutput(id_, i >= 0 && i < static_cast<int>(busIds_.size()) ? busIds_[static_cast<size_t>(i)]
                                                                                       : std::string("master"));
            };
            addAndMakeVisible(output_);
            for (int s = 0; s < 4; ++s) {
                auto& box = sendBus_[static_cast<size_t>(s)];
                auto& level = sendLevel_[static_cast<size_t>(s)];
                box.setTooltip("Send " + juce::String(s + 1) + ": a copy of this track to a bus");
                box.onChange = [this, s] { sendChanged(s); };
                level.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
                level.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
                level.setRange(0.0, 4.0);
                level.setSkewFactorFromMidPoint(1.0);
                level.setDoubleClickReturnValue(true, 1.0);
                level.textFromValueFunction = gainText;
                level.setPopupDisplayEnabled(true, true, nullptr);
                level.onValueChange = [this, s] { sendChanged(s); };
                addAndMakeVisible(box);
                addAndMakeVisible(level);
            }
        } else {
            for (int s = 0; s < 4; ++s) {
                auto& b = slots_[static_cast<size_t>(s)];
                b.onClick = [this, s] { view_.busSlotMenu_(id_, s, slots_[static_cast<size_t>(s)]); };
                addAndMakeVisible(b);
            }
        }

        pan_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        pan_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        pan_.setRange(-1.0, 1.0);
        pan_.setDoubleClickReturnValue(true, 0.0);
        pan_.setPopupDisplayEnabled(true, true, nullptr);
        pan_.textFromValueFunction = [](double v) {
            if (std::abs(v) < 0.005) return juce::String("C");
            return juce::String(std::round(std::abs(v) * 100.0)) + (v < 0 ? " L" : " R");
        };
        pan_.updateText();
        pan_.onValueChange = [this] {
            if (updating_) return;
            const auto v = static_cast<float>(pan_.getValue());
            if (kind_ == Kind::Track) session().setPan(id_, v);
            else session().setBusPan(id_, v);
        };
        addAndMakeVisible(pan_);

        gain_.setSliderStyle(juce::Slider::LinearVertical);
        gain_.setTextBoxStyle(juce::Slider::TextBoxBelow, false, kStripWidth - 12, 18);
        gain_.setRange(0.0, 4.0);
        gain_.setSkewFactorFromMidPoint(1.0);
        gain_.setDoubleClickReturnValue(true, 1.0);
        gain_.textFromValueFunction = gainText;
        gain_.valueFromTextFunction = [](const juce::String& t) {
            const double db = t.retainCharacters("-0123456789.").getDoubleValue();
            return std::pow(10.0, db / 20.0);
        };
        gain_.setValue(1.0, juce::dontSendNotification);
        gain_.updateText();
        gain_.onValueChange = [this] {
            if (updating_) return;
            const auto v = static_cast<float>(gain_.getValue());
            if (kind_ == Kind::Track) session().setGain(id_, v);
            else session().setBusGain(id_, v);
        };
        addAndMakeVisible(gain_);

        mute_.setClickingTogglesState(true);
        mute_.setColour(juce::TextButton::buttonOnColourId, juce::Colours::orange.darker(0.3f));
        mute_.onClick = [this] {
            if (kind_ == Kind::Track) session().setMuted(id_, mute_.getToggleState());
            else session().setBusMuted(id_, mute_.getToggleState());
        };
        addAndMakeVisible(mute_);
        if (kind_ == Kind::Track) {
            solo_.setClickingTogglesState(true);
            solo_.setColour(juce::TextButton::buttonOnColourId, juce::Colours::yellow.darker(0.4f));
            solo_.onClick = [this] { session().setSolo(id_, solo_.getToggleState()); };
            addAndMakeVisible(solo_);
        }
        auto_.setClickingTogglesState(true);
        auto_.setTooltip("Play this strip's automation (set it from the API: mixer.setAutomation)");
        auto_.setColour(juce::TextButton::buttonOnColourId, juce::Colours::seagreen);
        auto_.onClick = [this] { session().setAutomationEnabled(id_, auto_.getToggleState()); };
        addAndMakeVisible(auto_);
        if (kind_ == Kind::Bus) {
            remove_.setTooltip("Remove this bus");
            remove_.onClick = [this] { session().removeBus(id_); };
            addAndMakeVisible(remove_);
        }
    }

    const std::string& id() const { return id_; }

    void update(const TrackInfo* track, const BusInfo* bus, const StripInfo& info, const std::vector<BusInfo>& buses) {
        updating_ = true;
        if (track) name_.setText(track->name.empty() ? track->id : track->name, juce::dontSendNotification);
        if (bus) name_.setText(bus->name.empty() ? bus->id : bus->name, juce::dontSendNotification);

        // Bus choices for the output and the sends.
        std::vector<std::string> ids, names;
        for (const auto& b : buses)
            if (b.id != "master") {
                ids.push_back(b.id);
                names.push_back(b.name.empty() ? b.id : b.name);
            }
        if (kind_ == Kind::Track && (!combosBuilt_ || ids != busIds_ || names != busNames_)) {
            combosBuilt_ = true;
            busIds_ = ids;
            busNames_ = names;
            output_.clear(juce::dontSendNotification);
            output_.addItem("Master", 1);
            for (size_t i = 0; i < names.size(); ++i) output_.addItem(names[i], static_cast<int>(i) + 2);
            for (auto& box : sendBus_) {
                box.clear(juce::dontSendNotification);
                box.addItem("Off", 1);
                for (size_t i = 0; i < names.size(); ++i) box.addItem(names[i], static_cast<int>(i) + 2);
            }
        }
        auto busItem = [&](const std::string& id) {
            for (size_t i = 0; i < busIds_.size(); ++i)
                if (busIds_[i] == id) return static_cast<int>(i) + 2;
            return 1;
        };
        if (kind_ == Kind::Track) {
            output_.setSelectedId(busItem(info.output), juce::dontSendNotification);
            for (size_t s = 0; s < 4 && s < info.sends.size(); ++s) {
                sendBus_[s].setSelectedId(busItem(info.sends[s].bus), juce::dontSendNotification);
                if (!sendLevel_[s].isMouseButtonDown())
                    sendLevel_[s].setValue(info.sends[s].level, juce::dontSendNotification);
                sendLevel_[s].setEnabled(!info.sends[s].bus.empty());
            }
        }
        if (bus) {
            for (size_t s = 0; s < 4 && s < bus->slots.size(); ++s) {
                const auto& sl = bus->slots[s];
                juce::String label = sl.kind.empty() ? juce::String("-")
                                                     : juce::String(sl.loadedName.empty() ? sl.name : sl.loadedName);
                if (!sl.error.empty()) label = "! " + label;
                slots_[s].setButtonText(label);
                slots_[s].setTooltip(sl.error.empty() ? "Effect slot " + juce::String(s + 1) : juce::String(sl.error));
            }
        }

        const bool autoOn = info.automationOn;
        gainAutomated_ = autoOn && hasLane(info, "gain");
        panAutomated_ = autoOn && hasLane(info, "pan");
        const float gain = gainAutomated_ ? info.gainNow : (track ? track->gain : bus ? bus->gain : 1.0f);
        const float pan = panAutomated_ ? info.panNow : (track ? track->pan : bus ? bus->pan : 0.0f);
        if (!gain_.isMouseButtonDown()) gain_.setValue(gain, juce::dontSendNotification);
        if (!pan_.isMouseButtonDown()) pan_.setValue(pan, juce::dontSendNotification);
        gain_.setColour(juce::Slider::thumbColourId, gainAutomated_ ? juce::Colours::seagreen : juce::Colours::lightgrey);
        pan_.setColour(juce::Slider::rotarySliderFillColourId,
                       panAutomated_ ? juce::Colours::seagreen : juce::Colours::steelblue);
        mute_.setToggleState(track ? track->muted : bus && bus->muted, juce::dontSendNotification);
        if (track) solo_.setToggleState(track->solo, juce::dontSendNotification);
        auto_.setToggleState(autoOn, juce::dontSendNotification);
        auto_.setButtonText(info.automation.empty() ? "auto" : "auto *");
        latency_ = info.latency;
        const float peak = track ? track->peak : bus ? bus->peak : 0.0f;
        if (std::abs(peak - peak_) > 0.001f) {
            peak_ = peak;
            repaint(meterArea_);
        }
        updating_ = false;
    }

    void paint(juce::Graphics& g) override {
        const auto colour = kind_ == Kind::Master ? juce::Colour(0xff2b2f3a)
                            : kind_ == Kind::Bus  ? juce::Colour(0xff28332f)
                                                  : juce::Colour(0xff262a30);
        g.setColour(colour);
        g.fillRoundedRectangle(getLocalBounds().reduced(2).toFloat(), 4.0f);
        // Meter: peak in dB from -60 to +6.
        auto m = meterArea_.toFloat();
        g.setColour(juce::Colours::black);
        g.fillRect(m);
        const float db = peak_ > 0.000001f ? 20.0f * std::log10(peak_) : -100.0f;
        const float frac = juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 66.0f);
        g.setColour(db > 0.0f ? juce::Colours::red : db > -6.0f ? juce::Colours::yellow : juce::Colours::limegreen);
        g.fillRect(m.withTop(m.getBottom() - m.getHeight() * frac));
        if (latency_ > 0) {
            g.setColour(juce::Colours::grey);
            g.setFont(10.0f);
            g.drawText(juce::String(latency_) + " smp", getLocalBounds().removeFromBottom(14), juce::Justification::centred);
        }
    }

    void resized() override {
        auto r = getLocalBounds().reduced(6);
        auto top = r.removeFromTop(20);
        if (remove_.isVisible()) remove_.setBounds(top.removeFromRight(20));
        name_.setBounds(top);
        r.removeFromTop(4);
        if (kind_ == Kind::Track) {
            output_.setBounds(r.removeFromTop(22));
            r.removeFromTop(4);
            for (size_t s = 0; s < 4; ++s) {
                auto row = r.removeFromTop(28);
                sendLevel_[s].setBounds(row.removeFromRight(30));
                sendBus_[s].setBounds(row.reduced(0, 3));
            }
        } else {
            for (auto& b : slots_) b.setBounds(r.removeFromTop(28).reduced(0, 2));
            r.removeFromTop(26);
        }
        r.removeFromTop(4);
        pan_.setBounds(r.removeFromTop(40).withSizeKeepingCentre(40, 40));
        auto buttons = r.removeFromBottom(22);
        auto_.setBounds(r.removeFromBottom(24).reduced(0, 2));
        r.removeFromBottom(2);
        const int w = buttons.getWidth() / (solo_.isVisible() ? 2 : 1);
        mute_.setBounds(buttons.removeFromLeft(w).reduced(1, 0));
        if (solo_.isVisible()) solo_.setBounds(buttons.reduced(1, 0));
        r.removeFromBottom(14);  // latency note
        meterArea_ = r.removeFromRight(8);
        gain_.setBounds(r);
    }

private:
    Session& session() { return view_.session_; }

    void sendChanged(int s) {
        if (updating_) return;
        const int i = sendBus_[static_cast<size_t>(s)].getSelectedId() - 2;
        const std::string bus = i >= 0 && i < static_cast<int>(busIds_.size()) ? busIds_[static_cast<size_t>(i)] : "";
        float level = static_cast<float>(sendLevel_[static_cast<size_t>(s)].getValue());
        if (!bus.empty() && level <= 0.0f) level = 1.0f;  // a newly chosen bus starts at unity
        StripInfo info;
        bool pre = false;
        if (session().stripInfo(id_, info) && s < static_cast<int>(info.sends.size())) pre = info.sends[static_cast<size_t>(s)].preFader;
        session().setSend(id_, s, bus, level, pre);
    }

    MixerView& view_;
    Kind kind_;
    std::string id_;
    bool updating_ = false;
    bool combosBuilt_ = false;
    bool gainAutomated_ = false, panAutomated_ = false;
    juce::Label name_;
    juce::ComboBox output_;
    std::array<juce::ComboBox, 4> sendBus_;
    std::array<juce::Slider, 4> sendLevel_;
    std::array<juce::TextButton, 4> slots_;
    juce::Slider pan_, gain_;
    juce::TextButton mute_{"M"}, solo_{"S"}, auto_{"auto"}, remove_{"x"};
    std::vector<std::string> busIds_, busNames_;
    juce::Rectangle<int> meterArea_;
    float peak_ = 0.0f;
    int latency_ = 0;
};

// ------------------------------------------------------------------ MixerView

MixerView::MixerView(Session& session,
                     std::function<void(const std::string&, int, juce::Component&)> busSlotMenu)
    : session_(session), busSlotMenu_(std::move(busSlotMenu)) {
    addBusButton_.onClick = [this] { session_.addBus(); };
    exportButton_.onClick = [this] { startExport(); };
    formatBox_.addItemList({"WAV 24-bit", "WAV 16-bit", "WAV 32-bit float", "FLAC 24-bit", "FLAC 16-bit"}, 1);
    formatBox_.setSelectedId(1, juce::dontSendNotification);
    stemsButton_.setTooltip("Also write one file per track and bus, lined up with the mix");
    statusLabel_.setColour(juce::Label::textColourId, juce::Colours::grey);
    for (auto* c : std::initializer_list<juce::Component*>{&addBusButton_, &exportButton_, &formatBox_, &stemsButton_,
                                                           &statusLabel_})
        addAndMakeVisible(c);
    viewport_.setViewedComponent(&strips_, false);
    viewport_.setScrollBarsShown(false, true);
    addAndMakeVisible(viewport_);
    refresh();
    startTimerHz(15);
}

MixerView::~MixerView() { stopTimer(); }

void MixerView::paint(juce::Graphics& g) { g.fillAll(juce::Colour(0xff1b1d22)); }

void MixerView::resized() {
    auto r = getLocalBounds();
    auto header = r.removeFromTop(kHeaderHeight).reduced(6, 5);
    addBusButton_.setBounds(header.removeFromLeft(80));
    header.removeFromLeft(12);
    exportButton_.setBounds(header.removeFromLeft(80));
    header.removeFromLeft(6);
    formatBox_.setBounds(header.removeFromLeft(140));
    header.removeFromLeft(6);
    stemsButton_.setBounds(header.removeFromLeft(70));
    statusLabel_.setBounds(header);
    viewport_.setBounds(r);
    const int h = std::max(380, r.getHeight() - viewport_.getScrollBarThickness());
    strips_.setSize(std::max(r.getWidth(), static_cast<int>(stripList_.size()) * kStripWidth), h);
    for (size_t i = 0; i < stripList_.size(); ++i)
        stripList_[i]->setBounds(static_cast<int>(i) * kStripWidth, 0, kStripWidth, h);
}

void MixerView::timerCallback() { refresh(); }

void MixerView::refresh() {
    const SessionState state = session_.state();
    const std::vector<BusInfo> buses = session_.buses();

    // Tracks, then buses, then the master bus.
    std::vector<std::string> ids;
    for (const auto& t : state.tracks) ids.push_back("t:" + t.id);
    for (const auto& b : buses)
        if (b.id != "master") ids.push_back("b:" + b.id);
    ids.push_back("b:master");
    if (ids != ids_) {
        ids_ = ids;
        stripList_.clear();
        for (const auto& key : ids_) {
            const bool track = key[0] == 't';
            const std::string id = key.substr(2);
            const auto kind = track ? Strip::Kind::Track : id == "master" ? Strip::Kind::Master : Strip::Kind::Bus;
            auto s = std::make_unique<Strip>(*this, kind, id);
            strips_.addAndMakeVisible(*s);
            stripList_.push_back(std::move(s));
        }
        resized();
    }
    for (auto& s : stripList_) {
        StripInfo info;
        if (!session_.stripInfo(s->id(), info)) continue;
        const TrackInfo* track = nullptr;
        const BusInfo* bus = nullptr;
        for (const auto& t : state.tracks)
            if (t.id == s->id()) track = &t;
        if (!track)
            for (const auto& b : buses)
                if (b.id == s->id()) bus = &b;
        s->update(track, bus, info, buses);
    }

    const ExportStatus ex = session_.exportStatus();
    if (ex.running) {
        statusLabel_.setText("Exporting... " + juce::String(juce::roundToInt(ex.progress * 100.0)) + "%",
                             juce::dontSendNotification);
    } else if (exportWasRunning_) {
        if (!ex.error.empty())
            statusLabel_.setText("Export failed: " + juce::String(ex.error), juce::dontSendNotification);
        else
            statusLabel_.setText("Exported " + juce::String(static_cast<int>(ex.files.size())) + " file" +
                                     (ex.files.size() == 1 ? "" : "s") + " to " +
                                     juce::File(ex.files.empty() ? "" : ex.files.front()).getParentDirectory().getFullPathName(),
                                 juce::dontSendNotification);
    } else {
        const int latency = session_.mixLatency();
        statusLabel_.setText(latency > 0 ? "Delay compensation: " + juce::String(latency) + " samples" : juce::String(),
                             juce::dontSendNotification);
    }
    exportButton_.setButtonText(ex.running ? "Cancel export" : "Export...");
    exportWasRunning_ = ex.running || (exportWasRunning_ && !ex.running && ex.finished);
}

void MixerView::startExport() {
    if (session_.exportStatus().running) {
        session_.cancelExport();
        return;
    }
    chooser_ = std::make_unique<juce::FileChooser>("Choose a folder for the exported audio",
                                                   juce::File::getSpecialLocation(juce::File::userMusicDirectory));
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [safe = juce::Component::SafePointer<MixerView>(this)](const juce::FileChooser& fc) {
                              if (!safe) return;
                              const auto folder = fc.getResult();
                              if (folder == juce::File()) return;
                              static const char* formats[] = {"wav24", "wav16", "wav32f", "flac24", "flac16"};
                              ExportOptions o;
                              o.folder = folder.getFullPathName().toStdString();
                              const auto project = juce::File(safe->session_.state().projectPath);
                              o.name = project == juce::File() ? "mix" : project.getFileNameWithoutExtension().toStdString();
                              o.format = formats[juce::jlimit(0, 4, safe->formatBox_.getSelectedId() - 1)];
                              o.stems = safe->stemsButton_.getToggleState();
                              std::string error;
                              if (!safe->session_.startExport(o, error))
                                  safe->statusLabel_.setText("Export failed: " + juce::String(error),
                                                             juce::dontSendNotification);
                              safe->exportWasRunning_ = true;
                          });
}

}  // namespace mainspring::app
