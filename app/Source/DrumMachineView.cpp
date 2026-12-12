// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "DrumMachineView.h"

#include <algorithm>
#include <cmath>

#include "LibraryItem.h"
#include "Theme.h"

namespace signalbox::app {

namespace {

const Theme& T() { return Theme::current(); }

juce::Colour colourOf(const std::string& hex) {
    if (hex.size() == 7 && hex[0] == '#') return juce::Colour::fromString("ff" + juce::String(hex.substr(1)));
    return juce::Colour(0xff334155);
}

std::string hexOf(juce::Colour c) { return "#" + c.toDisplayString(false).toLowerCase().toStdString(); }

// Keys that play the pads, top row first (as the pads are laid out).
const char* kPadKeys = "1234qwerasdfzxcv";

int padForKey(juce::juce_wchar c) {
    c = juce::CharacterFunctions::toLowerCase(c);
    for (int i = 0; i < 16; ++i)
        if (kPadKeys[i] == c) return (3 - i / 4) * 4 + i % 4;  // row from the top -> pad from the bottom
    return -1;
}

juce::String noteName(int n) {
    static const char* names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return juce::String(names[n % 12]) + juce::String(n / 12 - 1);
}

juce::File kitsFolder() {
    return juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".signalbox/drum-kits");
}

const char* kKnobs[] = {"tune", "decay", "tone", "snap", "noise", "drive", "pan", "level", "velocity", "start"};
const char* kKnobNames[] = {"Tune", "Decay", "Tone", "Snap", "Noise", "Drive", "Pan", "Level", "Velocity", "Start"};

}  // namespace

// ------------------------------------------------------------------ pads

class DrumMachineView::PadGrid final : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit PadGrid(DrumMachineView& v) : v_(v) {
        setTooltip("Click to play (higher is harder), or keys 1-4, Q-R, A-F, Z-V. Drop samples here. Right-click for more.");
    }

    juce::Rectangle<float> padBounds(int inBank) const {
        const float gap = 6.0f;
        const float size = std::min((getWidth() - gap * 3) / 4.0f, (getHeight() - gap * 3) / 4.0f);
        const float x0 = (getWidth() - (size * 4 + gap * 3)) / 2.0f;
        const float y0 = (getHeight() - (size * 4 + gap * 3)) / 2.0f;
        const int row = 3 - inBank / 4, col = inBank % 4;  // pad 0 bottom-left
        return {x0 + col * (size + gap), y0 + row * (size + gap), size, size};
    }

    int padAt(juce::Point<float> p) const {
        for (int i = 0; i < 16; ++i)
            if (padBounds(i).contains(p)) {
                const int pad = v_.data_.bank * 16 + i;
                return pad < static_cast<int>(v_.data_.pads.size()) ? pad : -1;
            }
        return -1;
    }

    void paint(juce::Graphics& g) override {
        const auto& d = v_.data_;
        const double now = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < 16; ++i) {
            const int pad = d.bank * 16 + i;
            const auto r = padBounds(i);
            if (pad >= static_cast<int>(d.pads.size())) continue;
            const auto& info = d.pads[static_cast<size_t>(pad)];
            const bool empty = info.pad.source == "empty";
            const auto base = colourOf(info.pad.displayColour());
            const float lit = static_cast<float>(std::clamp(1.0 - (now - d.flash[static_cast<size_t>(pad)]) / 180.0, 0.0, 1.0));
            const float playing = info.playing > 0 ? 0.25f : 0.0f;
            juce::Colour fill = empty ? T().panelAlt : base.withAlpha(info.pad.mute ? 0.15f : 0.32f + playing);
            if (lit > 0.0f) fill = fill.interpolatedWith(base.brighter(0.6f), lit);
            g.setColour(fill);
            g.fillRoundedRectangle(r, 6.0f);
            g.setColour(pad == d.dropPad ? T().accent : pad == d.selected ? T().selection : T().border);
            g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, pad == d.selected || pad == d.dropPad ? 2.0f : 1.0f);
            g.setColour(empty ? T().textDim : T().text);
            g.setFont(T().font(std::clamp(r.getHeight() * 0.15f, 9.0f, 13.0f), true));
            const juce::String label = empty ? juce::String("Empty") : juce::String(info.pad.displayName());
            g.drawFittedText(label, r.reduced(6.0f).toNearestInt(), juce::Justification::topLeft, 2);
            g.setColour(T().textDim);
            g.setFont(T().font(std::clamp(r.getHeight() * 0.12f, 8.0f, 11.0f)));
            const char key = kPadKeys[(3 - i / 4) * 4 + i % 4];
            // Note bottom-left, its key bottom-right, a choke group as a
            // numbered tag top-right, a load error as "!".
            g.drawText(noteName(info.pad.note), r.reduced(6.0f), juce::Justification::bottomLeft);
            g.drawText(juce::String::charToString(juce::CharacterFunctions::toUpperCase(static_cast<juce::juce_wchar>(key))),
                       r.reduced(6.0f), juce::Justification::bottomRight);
            if (!info.error.empty()) {
                g.setColour(T().error);
                g.drawText("!", r.reduced(6.0f), juce::Justification::topRight);
            } else if (info.pad.choke > 0 && r.getWidth() > 56.0f) {
                g.drawText("x" + juce::String(info.pad.choke), r.reduced(6.0f).withTrimmedTop(r.getHeight() * 0.42f),
                           juce::Justification::topRight);
            }
        }
    }

    void mouseDown(const juce::MouseEvent& e) override {
        const int pad = padAt(e.position);
        v_.grabKeyboardFocus();
        if (pad < 0) return;
        v_.selectPad(pad);
        if (e.mods.isPopupMenu()) {
            v_.padMenu(pad);
            return;
        }
        const auto r = padBounds(pad % 16);
        // Higher on the pad is harder, like velocity-sensitive pads.
        const float vel = std::clamp(1.0f - (e.position.y - r.getY()) / r.getHeight() * 0.7f, 0.2f, 1.0f);
        down_ = pad;
        v_.hit(pad, vel);
    }
    void mouseUp(const juce::MouseEvent&) override {
        if (down_ >= 0) v_.release(down_);
        down_ = -1;
    }

private:
    DrumMachineView& v_;
    int down_ = -1;
};

// ------------------------------------------------------------------ steps

class DrumMachineView::StepGrid final : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit StepGrid(DrumMachineView& v) : v_(v) {
        setTooltip("Click a step to set it, drag to paint. Shift-click: accent. Alt-click: chance. Scroll for more rows.");
    }
    static constexpr int kLabelWidth = 86;

    // Rows are at least kMinRow high; when the 16 don't fit, the wheel
    // scrolls them and the selected pad's row is kept in view.
    static constexpr int kMinRow = 15;
    int rows() const { return std::clamp(getHeight() / kMinRow, 1, 16); }
    float rowHeight() const { return getHeight() / static_cast<float>(rows()); }
    int first() const { return std::clamp(first_, 0, 16 - rows()); }
    void showRow(int row) {
        if (row < first()) first_ = row;
        else if (row >= first() + rows()) first_ = row - rows() + 1;
        first_ = first();
        repaint();
    }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override {
        first_ = std::clamp(first() + (w.deltaY < 0 ? 1 : -1), 0, 16 - rows());
        repaint();
    }
    void resized() override { first_ = first(); }
    float stepWidth() const { return (getWidth() - kLabelWidth) / static_cast<float>(std::max(1, v_.data_.stepsPerBar)); }

    void paint(juce::Graphics& g) override {
        const auto& d = v_.data_;
        const float rh = rowHeight(), sw = stepWidth();
        g.fillAll(T().panel);
        for (int vis = 0; vis < rows(); ++vis) {
            const int pad = d.bank * 16 + first() + vis;
            const float y = vis * rh;
            if (pad >= static_cast<int>(d.pads.size())) break;
            const auto& info = d.pads[static_cast<size_t>(pad)];
            const auto colour = colourOf(info.pad.displayColour());
            // The row's name, coloured like its pad.
            auto label = juce::Rectangle<float>(0, y, kLabelWidth - 4.0f, rh).reduced(1.0f);
            g.setColour(pad == d.selected ? colour.withAlpha(0.5f) : T().panelAlt);
            g.fillRoundedRectangle(label, 3.0f);
            g.setColour(info.pad.source == "empty" ? T().textDim : T().text);
            g.setFont(T().font(std::min(12.0f, rh * 0.7f)));
            auto text = label.reduced(4.0f, 0.0f);
            if (!info.pad.effects.empty()) {
                // A pad with its own effects says so.
                g.setColour(T().textDim);
                g.drawText("fx", text.removeFromRight(14.0f), juce::Justification::centredRight, false);
                g.setColour(info.pad.source == "empty" ? T().textDim : T().text);
            }
            g.drawText(info.pad.source == "empty" ? noteName(info.pad.note) : juce::String(info.pad.displayName()), text,
                       juce::Justification::centredLeft, true);
            for (int s = 0; s < d.stepsPerBar; ++s) {
                const auto cell = juce::Rectangle<float>(kLabelWidth + s * sw, y, sw, rh).reduced(1.5f);
                const double q = (d.page * d.stepsPerBar + s) * v_.stepQuarters();
                const bool inClip = d.hasClip && q < d.clip.length - 1e-9;
                const bool beat = (s * 4) % d.stepsPerBar == 0;  // the first step of each quarter of the bar
                g.setColour(!inClip ? T().window : beat ? T().control.withAlpha(0.55f) : T().control.withAlpha(0.32f));
                g.fillRoundedRectangle(cell, 2.0f);
                size_t index = 0;
                if (inClip && v_.stepNote(pad, d.page * d.stepsPerBar + s, index)) {
                    const auto& n = d.clip.notes[index];
                    g.setColour(colour.withAlpha(0.35f + 0.65f * std::clamp(n.velocity, 0.0f, 1.0f)));
                    g.fillRoundedRectangle(cell, 2.0f);
                    if (n.velocity >= 0.95f) {  // accent
                        g.setColour(T().text);
                        g.fillEllipse(cell.withSizeKeepingCentre(4.0f, 4.0f));
                    }
                    if (n.chance < 0.999f) {  // chance: an unfilled part of the cell
                        g.setColour(T().window.withAlpha(0.65f));
                        g.fillRect(cell.withTrimmedBottom(cell.getHeight() * n.chance));
                    }
                }
            }
        }
        // More rows above or below.
        g.setColour(T().textDim);
        if (first() > 0) g.fillRect(0.0f, 0.0f, kLabelWidth - 4.0f, 2.0f);
        if (first() + rows() < 16) g.fillRect(0.0f, getHeight() - 2.0f, kLabelWidth - 4.0f, 2.0f);
        // The playhead.
        if (d.playQuarter >= 0.0) {
            const double step = d.playQuarter / v_.stepQuarters() - d.page * d.stepsPerBar;
            if (step >= 0.0 && step < d.stepsPerBar) {
                g.setColour(T().playhead.withAlpha(0.25f));
                g.fillRect(juce::Rectangle<float>(kLabelWidth + static_cast<float>(std::floor(step)) * sw, 0, sw, static_cast<float>(getHeight())));
            }
        }
    }

    bool cellAt(juce::Point<float> p, int& row, int& step) const {
        row = static_cast<int>(p.y / rowHeight());
        if (row < 0 || row >= rows()) return false;
        row += first();
        if (p.x < kLabelWidth) {
            step = -1;
            return true;
        }
        step = static_cast<int>((p.x - kLabelWidth) / stepWidth());
        return step >= 0 && step < v_.data_.stepsPerBar;
    }

    void mouseDown(const juce::MouseEvent& e) override {
        int row = 0, step = 0;
        if (!cellAt(e.position, row, step)) return;
        const int pad = v_.data_.bank * 16 + row;
        if (step < 0) {
            v_.selectPad(pad);
            if (e.mods.isPopupMenu()) v_.padMenu(pad);
            else v_.hit(pad, 0.85f);
            return;
        }
        v_.selectPad(pad);
        v_.toggleStep(row, step, e.mods);
        lastCell_ = {row, step};
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        int row = 0, step = 0;
        if (!cellAt(e.position, row, step) || step < 0 || v_.paintStroke_ < 0) return;
        if (lastCell_ == juce::Point<int>(row, step)) return;
        lastCell_ = {row, step};
        v_.toggleStep(row, step, {});
    }
    void mouseUp(const juce::MouseEvent&) override {
        v_.paintStroke_ = -1;
        if (v_.data_.selected >= 0) v_.release(v_.data_.selected);
    }

private:
    DrumMachineView& v_;
    juce::Point<int> lastCell_{-1, -1};
    int first_ = 0;
};

// The selected row's velocity or chance, one bar per step.
class DrumMachineView::StepLane final : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit StepLane(DrumMachineView& v) : v_(v) { setTooltip("Drag to set the selected row's velocity or chance per step"); }
    void paint(juce::Graphics& g) override {
        const auto& d = v_.data_;
        g.fillAll(T().panelAlt);
        const float sw = (getWidth() - StepGrid::kLabelWidth) / static_cast<float>(std::max(1, d.stepsPerBar));
        g.setColour(T().textDim);
        g.setFont(T().font(T().smallFontSize));
        g.drawText(d.laneChance ? "Chance" : "Velocity", juce::Rectangle<int>(4, 0, StepGrid::kLabelWidth - 8, getHeight()),
                   juce::Justification::centredLeft);
        if (d.selected < 0 || d.selected >= static_cast<int>(d.pads.size())) return;
        const auto colour = colourOf(d.pads[static_cast<size_t>(d.selected)].pad.displayColour());
        for (int s = 0; s < d.stepsPerBar; ++s) {
            size_t index = 0;
            if (!v_.stepNote(d.selected, d.page * d.stepsPerBar + s, index)) continue;
            const auto& n = d.clip.notes[index];
            const float value = d.laneChance ? n.chance : n.velocity;
            const auto r = juce::Rectangle<float>(StepGrid::kLabelWidth + s * sw, 0, sw, static_cast<float>(getHeight())).reduced(3.0f, 2.0f);
            g.setColour(colour.withAlpha(0.85f));
            g.fillRect(r.withTop(r.getBottom() - r.getHeight() * std::clamp(value, 0.0f, 1.0f)));
        }
    }
    void mouseDown(const juce::MouseEvent& e) override { set(e); }
    void mouseDrag(const juce::MouseEvent& e) override { set(e); }

private:
    void set(const juce::MouseEvent& e) {
        const auto& d = v_.data_;
        if (e.position.x < StepGrid::kLabelWidth) return;
        const float sw = (getWidth() - StepGrid::kLabelWidth) / static_cast<float>(std::max(1, d.stepsPerBar));
        const int step = static_cast<int>((e.position.x - StepGrid::kLabelWidth) / sw);
        if (step < 0 || step >= d.stepsPerBar) return;
        const float value = std::clamp(1.0f - e.position.y / std::max(1, getHeight()), 0.0f, 1.0f);
        v_.setStepValue(d.selected - d.bank * 16, step, value);
    }
    DrumMachineView& v_;
};

// ------------------------------------------------------------------ view

DrumMachineView::DrumMachineView(Session& session, Host host) : session_(session), host_(std::move(host)) {
    setWantsKeyboardFocus(true);
    padGrid_ = std::make_unique<PadGrid>(*this);
    stepGrid_ = std::make_unique<StepGrid>(*this);
    lane_ = std::make_unique<StepLane>(*this);
    addAndMakeVisible(*padGrid_);
    addAndMakeVisible(*stepGrid_);
    addAndMakeVisible(*lane_);

    title_.setFont(T().font(T().titleFontSize, true));
    addAndMakeVisible(title_);
    hint_.setJustificationType(juce::Justification::centred);
    hint_.setColour(juce::Label::textColourId, T().textDim);
    addChildComponent(hint_);
    addChildComponent(emptyButton_);
    emptyButton_.onClick = [this] {
        if (host_.addDrumTrack) host_.addDrumTrack();
    };

    for (auto* b : {&kitButton_, &addBank_, &patternButton_, &prevPage_, &nextPage_, &loopButton_, &followButton_,
                    &pianoRollButton_, &velocityMode_, &chanceMode_, &sampleButton_})
        addAndMakeVisible(*b);
    kitButton_.setTooltip("Built-in kits, your saved kits, a folder of samples");
    kitButton_.onClick = [this] { kitMenu(); };
    addBank_.setTooltip("Add a bank of 16 pads");
    addBank_.onClick = [this] {
        DrumKit k;
        if (slot_ < 0 || !session_.drumKit(track_, slot_, k) || k.banks >= DrumKit::kMaxBanks) return;
        ++k.banks;
        std::string error;
        if (session_.setDrumKit(track_, slot_, k, false, error)) data_.bank = k.banks - 1;
        refresh(true);
    };
    patternButton_.setTooltip("The MIDI clip the steps edit");
    patternButton_.onClick = [this] { clipMenu(); };
    prevPage_.onClick = [this] {
        data_.page = std::max(0, data_.page - 1);
        followButton_.setToggleState(false, juce::dontSendNotification);
        refresh(true);
    };
    nextPage_.onClick = [this] {
        ++data_.page;
        followButton_.setToggleState(false, juce::dontSendNotification);
        refresh(true);
    };
    loopButton_.setTooltip("Loop the transport over this pattern and play it");
    loopButton_.setClickingTogglesState(false);
    loopButton_.onClick = [this] { loopPattern(); };
    followButton_.setTooltip("Turn the pages with the playhead");
    followButton_.setClickingTogglesState(true);
    followButton_.setToggleState(true, juce::dontSendNotification);
    pianoRollButton_.setTooltip("Open this pattern in the piano roll: the same notes");
    pianoRollButton_.onClick = [this] {
        if (data_.hasClip && host_.openPianoRoll) host_.openPianoRoll(track_, clipId_);
    };
    velocityMode_.setRadioGroupId(7101);
    chanceMode_.setRadioGroupId(7101);
    velocityMode_.setClickingTogglesState(true);
    chanceMode_.setClickingTogglesState(true);
    velocityMode_.setToggleState(true, juce::dontSendNotification);
    velocityMode_.onClick = [this] {
        data_.laneChance = false;
        lane_->repaint();
    };
    chanceMode_.onClick = [this] {
        data_.laneChance = true;
        lane_->repaint();
    };

    for (auto* l : {&pageLabel_, &swingLabel_, &padTitle_, &chokeLabel_, &noteLabel_}) addAndMakeVisible(*l);
    swingLabel_.setText("Swing", juce::dontSendNotification);
    chokeLabel_.setText("Choke", juce::dontSendNotification);
    noteLabel_.setText("Note", juce::dontSendNotification);
    padTitle_.setFont(T().font(T().fontSize, true));

    for (int s : {8, 12, 16, 24, 32}) stepsBox_.addItem(juce::String(s) + " steps", s);
    stepsBox_.setSelectedId(16, juce::dontSendNotification);
    stepsBox_.setTooltip("Steps in each bar");
    stepsBox_.onChange = [this] {
        data_.stepsPerBar = stepsBox_.getSelectedId();
        refresh(true);
    };
    for (int b : {1, 2, 4, 8, 16}) barsBox_.addItem(juce::String(b) + (b == 1 ? " bar" : " bars"), b);
    barsBox_.setTooltip("How long the pattern is");
    barsBox_.onChange = [this] {
        if (!syncing_) setPatternBars(barsBox_.getSelectedId());
    };
    addAndMakeVisible(stepsBox_);
    addAndMakeVisible(barsBox_);

    swing_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    swing_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    swing_.setRange(0.0, Groove::kMaxSwing, 0.01);
    swing_.setDoubleClickReturnValue(true, 0.0);
    swing_.setTooltip("Swing on sixteenths (the whole track)");
    swing_.onValueChange = [this] {
        if (!syncing_ && !track_.empty()) session_.setSwing(track_, swing_.getValue(), 0.25);
    };
    addAndMakeVisible(swing_);

    sourceBox_.addItem("Empty", 1);
    sourceBox_.addItem("Synth", 2);
    sourceBox_.addItem("Sample", 3);
    sourceBox_.onChange = [this] {
        if (syncing_) return;
        const int id = sourceBox_.getSelectedId();
        const int pad = data_.selected;
        if (id == 3) {
            sampleButton_.triggerClick();
            return;
        }
        changePad(pad, [id](DrumPad& p) {
            if (id == 1) {
                const int note = p.note;
                p = DrumPad{};
                p.note = note;
            } else if (p.source != "synth") {
                const int note = p.note;
                const std::string name = p.name;
                p = DrumKit::voicePad("kick");
                p.note = note;
                p.name = name;
            }
        });
    };
    int id = 1;
    for (const auto& m : drumModels()) modelBox_.addItem(m.name, id++);
    modelBox_.onChange = [this] {
        if (syncing_) return;
        const auto& m = drumModels()[static_cast<size_t>(modelBox_.getSelectedId() - 1)];
        changePad(data_.selected, [&m](DrumPad& p) {
            const DrumPad fresh = DrumKit::voicePad(m.id, p.character);
            const int note = p.note;
            const int choke = p.choke;
            p = fresh;
            p.note = note;
            if (choke) p.choke = choke;
        });
    };
    id = 1;
    for (const auto& c : drumCharacters()) characterBox_.addItem(juce::String(c).substring(0, 1).toUpperCase() + juce::String(c).substring(1), id++);
    characterBox_.setTooltip("The voice's flavour: analog (deep, early-80s), punch (harder, late-80s), tight (small and "
                             "snappy), digital (early sampled drums), vintage (a 1970s rhythm box)");
    characterBox_.onChange = [this] {
        if (syncing_) return;
        const std::string c = drumCharacters()[static_cast<size_t>(characterBox_.getSelectedId() - 1)];
        changePad(data_.selected, [&c](DrumPad& p) { p.character = c; });
    };
    chokeBox_.addItem("None", 1);
    for (int g = 1; g <= 16; ++g) chokeBox_.addItem(juce::String(g), g + 1);
    chokeBox_.setTooltip("Pads in the same choke group cut each other off (open and closed hats)");
    chokeBox_.onChange = [this] {
        if (syncing_) return;
        const int g = chokeBox_.getSelectedId() - 1;
        changePad(data_.selected, [g](DrumPad& p) { p.choke = g; });
    };
    modeBox_.addItem("One shot", 1);
    modeBox_.addItem("Gate", 2);
    modeBox_.setTooltip("One shot rings out; gate stops when the note ends (samples)");
    modeBox_.onChange = [this] {
        if (syncing_) return;
        const bool gate = modeBox_.getSelectedId() == 2;
        changePad(data_.selected, [gate](DrumPad& p) { p.mode = gate ? "gate" : "oneshot"; });
    };
    for (auto* c : {&sourceBox_, &modelBox_, &characterBox_, &chokeBox_, &modeBox_}) addAndMakeVisible(*c);
    note_.setRange(0, 127, 1, 1);
    note_.setTooltip("The MIDI note that plays this pad");
    note_.onChange = [this](double v) {
        if (syncing_) return;
        const int n = static_cast<int>(v);
        changePad(data_.selected, [n](DrumPad& p) { p.note = n; });
    };
    addAndMakeVisible(note_);
    sampleButton_.setTooltip("Load a WAV file on this pad (or drag one from the Library)");
    sampleButton_.onClick = [this] {
        const int pad = data_.selected;
        chooser_ = std::make_unique<juce::FileChooser>("Sample for the pad", juce::File(), "*.wav");
        chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, pad](const juce::FileChooser& fc) {
                                  if (fc.getResult().existsAsFile()) loadSample(pad, fc.getResult());
                                  else syncEditor();
                              });
    };

    for (size_t i = 0; i < std::size(kKnobs); ++i) {
        auto k = std::make_unique<Knob>();
        k->param = kKnobs[i];
        k->slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        k->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 16);
        const std::string p = k->param;
        if (p == "tune") k->slider.setRange(-24.0, 24.0, 0.1);
        else if (p == "pan") k->slider.setRange(-1.0, 1.0, 0.01);
        else if (p == "level") k->slider.setRange(-60.0, 6.0, 0.1), k->slider.setSkewFactorFromMidPoint(-12.0);
        else if (p == "start") k->slider.setRange(0.0, 0.95, 0.01);
        else k->slider.setRange(0.0, 1.0, 0.01);
        auto* raw = k.get();
        k->slider.onValueChange = [this, raw] {
            if (!syncing_) setSound(data_.selected, raw->param, static_cast<float>(raw->slider.getValue()));
        };
        k->slider.onDragEnd = [this] { syncEditor(); };
        k->label.setText(kKnobNames[i], juce::dontSendNotification);
        k->label.setJustificationType(juce::Justification::centred);
        k->label.setFont(T().font(T().smallFontSize));
        addAndMakeVisible(k->slider);
        addAndMakeVisible(k->label);
        knobs_.push_back(std::move(k));
    }
    startTimerHz(30);
    refresh(true);
}

DrumMachineView::~DrumMachineView() = default;

void DrumMachineView::showTrack(const std::string& track) {
    track_ = track;  // its rack may still be loading: refresh picks it up once it is in
    clipId_.clear();
    refresh(true);
}

void DrumMachineView::timerCallback() { refresh(); }

void DrumMachineView::refresh(bool force) {
    const SessionState s = session_.state();
    // Which track: the selected one when it has a drum rack, else the one
    // shown, else the first with one.
    const std::string selected = host_.selectedTrack ? host_.selectedTrack() : std::string();
    std::string track = track_;
    if (!pinned_ && !selected.empty() && session_.drumSlot(selected) >= 0) track = selected;
    if (pinned_) {
        // A window for one track's instrument: it closes once that is gone.
        const bool has = session_.drumSlot(track_) >= 0;
        if (hadRack_ && !has && onGone) {
            hadRack_ = false;
            onGone();
            return;
        }
        hadRack_ = hadRack_ || has;
    } else if (track.empty() || session_.drumSlot(track) < 0) {
        track.clear();
        for (const auto& t : s.tracks)
            if (session_.drumSlot(t.id) >= 0) {
                track = t.id;
                break;
            }
    }
    if (track != track_) {
        track_ = track;
        clipId_.clear();
        data_.page = 0;
        force = true;
    }
    slot_ = track_.empty() ? -1 : session_.drumSlot(track_);
    const bool none = slot_ < 0;
    hint_.setVisible(none);
    emptyButton_.setVisible(none && host_.addDrumTrack != nullptr);
    hint_.setText("No drum machine yet", juce::dontSendNotification);
    for (auto* c : getChildren())
        if (c != &hint_ && c != &emptyButton_) c->setVisible(!none);
    if (none) {
        title_.setText("Drum machine", juce::dontSendNotification);
        return;
    }

    const TrackInfo* t = nullptr;
    for (const auto& tr : s.tracks)
        if (tr.id == track_) t = &tr;
    if (!t) return;

    // Pads, and which were hit since last time (to flash them).
    data_.pads = session_.pads(track_, slot_);
    const double now = juce::Time::getMillisecondCounterHiRes();
    bool lit = false;
    for (size_t i = 0; i < data_.pads.size(); ++i) {
        if (data_.pads[i].hits != lastHits_[i]) {
            if (!force) data_.flash[i] = now;
            lastHits_[i] = data_.pads[i].hits;
        }
        if (now - data_.flash[i] < 200.0 || data_.pads[i].playing > 0) lit = true;
    }
    const int banks = std::max(1, static_cast<int>(data_.pads.size()) / 16);
    data_.bank = std::clamp(data_.bank, 0, banks - 1);
    data_.selected = std::clamp(data_.selected, 0, static_cast<int>(data_.pads.size()) - 1);
    DrumKit kit;
    session_.drumKit(track_, slot_, kit);
    title_.setText(juce::String(t->name) + "  -  " + juce::String(kit.name.empty() ? std::string("Drum Rack") : kit.name),
                   juce::dontSendNotification);
    if (static_cast<int>(bankButtons_.size()) != banks) {
        bankButtons_.clear();
        for (int b = 0; b < banks; ++b) {
            auto btn = std::make_unique<juce::TextButton>(juce::String::charToString(static_cast<juce::juce_wchar>('A' + b)));
            btn->setRadioGroupId(7102);
            btn->setClickingTogglesState(true);
            btn->setTooltip("Bank " + btn->getButtonText() + ": pads " + juce::String(b * 16 + 1) + "-" + juce::String(b * 16 + 16));
            btn->onClick = [this, b] {
                data_.bank = b;
                data_.selected = b * 16 + data_.selected % 16;
                refresh(true);
            };
            addAndMakeVisible(*btn);
            bankButtons_.push_back(std::move(btn));
        }
        addBank_.setVisible(banks < DrumKit::kMaxBanks);
        resized();
    }
    for (int b = 0; b < banks; ++b) bankButtons_[static_cast<size_t>(b)]->setToggleState(b == data_.bank, juce::dontSendNotification);

    // The pattern: the clip open in the piano roll on this track, else the
    // one under the playhead, else the first.
    const std::string open = host_.openClip ? host_.openClip(track_) : std::string();
    if (!open.empty() && open != clipId_) {
        clipId_ = open;
        data_.page = 0;
        force = true;
    }
    const Clip* clip = nullptr;
    for (const auto& c : t->clips)
        if (c.id == clipId_ && c.type == Clip::Type::Midi) clip = &c;
    const double nowQ = session_.quarterAt(t->clock, s.transport.positionSeconds);
    if (!clip) {
        for (const auto& c : t->clips)
            if (c.type == Clip::Type::Midi && nowQ >= c.start && nowQ < c.start + c.length) clip = &c;
        for (const auto& c : t->clips)
            if (!clip && c.type == Clip::Type::Midi) clip = &c;
        clipId_ = clip ? clip->id : std::string();
    }
    data_.hasClip = clip != nullptr;
    if (clip) data_.clip = *clip;
    for (const auto& c : s.clocks)
        if (c.id == t->clock || (t->clock.empty() && &c == &s.clocks.front())) data_.barQuarters = c.numerator * 4.0 / c.denominator;
    const int pages = data_.hasClip ? std::max(1, static_cast<int>(std::ceil(data_.clip.length / data_.barQuarters - 1e-9))) : 1;
    data_.playQuarter = -1.0;
    if (clip && s.transport.playing && nowQ >= clip->start && nowQ < clip->start + clip->length) {
        double inClip = nowQ - clip->start + clip->offset;
        if (clip->loopLength > 0) inClip = std::fmod(inClip, clip->loopLength);
        data_.playQuarter = inClip;
        if (followButton_.getToggleState()) data_.page = static_cast<int>(inClip / data_.barQuarters);
    }
    data_.page = std::clamp(data_.page, 0, pages - 1);
    pageLabel_.setText("Bar " + juce::String(data_.page + 1) + " of " + juce::String(pages), juce::dontSendNotification);
    patternButton_.setButtonText(clip ? "Pattern: " + juce::String(clip->name.empty() ? std::string("clip") : clip->name)
                                      : juce::String("New pattern"));
    loopButton_.setToggleState(clip && s.transport.loopEnabled &&
                                   std::abs(s.transport.loopStartSeconds - session_.secondsAt(t->clock, clip->start)) < 1e-3,
                               juce::dontSendNotification);
    syncing_ = true;
    barsBox_.setSelectedId(clip ? pages : 0, juce::dontSendNotification);
    if (!swing_.isMouseButtonDown()) swing_.setValue(t->groove.swing, juce::dontSendNotification);
    syncing_ = false;
    prevPage_.setEnabled(data_.page > 0);
    nextPage_.setEnabled(data_.page < pages - 1);
    pianoRollButton_.setEnabled(clip != nullptr);

    if (force || lit || s.transport.playing) {
        padGrid_->repaint();
        stepGrid_->repaint();
        lane_->repaint();
    } else {
        // Notes edited elsewhere (the piano roll) show here too.
        static size_t lastNotes = 0;
        if (data_.clip.notes.size() != lastNotes) {
            lastNotes = data_.clip.notes.size();
            stepGrid_->repaint();
            lane_->repaint();
        }
    }
    syncEditor();
}

void DrumMachineView::syncEditor() {
    if (data_.selected < 0 || data_.selected >= static_cast<int>(data_.pads.size())) return;
    const auto& info = data_.pads[static_cast<size_t>(data_.selected)];
    const DrumPad& p = info.pad;
    syncing_ = true;
    padTitle_.setText("Pad " + juce::String(data_.selected + 1) + (p.displayName().empty() ? juce::String() : ": " + juce::String(p.displayName())),
                      juce::dontSendNotification);
    sourceBox_.setSelectedId(p.source == "synth" ? 2 : p.source == "sample" ? 3 : 1, juce::dontSendNotification);
    const bool synth = p.source == "synth", sample = p.source == "sample";
    modelBox_.setVisible(synth);
    characterBox_.setVisible(synth);
    sampleButton_.setVisible(!synth);
    sampleButton_.setButtonText(sample ? juce::String(juce::File(p.path).getFileName()) : juce::String("Sample..."));
    sampleButton_.setTooltip(sample ? juce::String(info.error.empty() ? p.path : info.error) : juce::String("Load a WAV file on this pad"));
    if (synth) {
        int id = 1;
        for (const auto& m : drumModels()) {
            if (p.model == m.id) modelBox_.setSelectedId(id, juce::dontSendNotification);
            ++id;
        }
        id = 1;
        for (const auto& c : drumCharacters()) {
            if (p.character == c) characterBox_.setSelectedId(id, juce::dontSendNotification);
            ++id;
        }
    }
    chokeBox_.setSelectedId(p.choke + 1, juce::dontSendNotification);
    modeBox_.setSelectedId(p.mode == "gate" ? 2 : 1, juce::dontSendNotification);
    if (!note_.isDragging()) note_.setValue(p.note);
    for (auto& k : knobs_) {
        k->slider.setEnabled(p.source != "empty" && (k->param != "start" || sample));
        if (!k->slider.isMouseButtonDown()) k->slider.setValue(DrumKit::padValue(p, k->param), juce::dontSendNotification);
    }
    syncing_ = false;
}

void DrumMachineView::paint(juce::Graphics& g) {
    g.fillAll(T().panel);
    if (slot_ < 0) return;
    g.setColour(T().border);
    g.drawHorizontalLine(36, 0.0f, static_cast<float>(getWidth()));
}

void DrumMachineView::resized() {
    auto r = getLocalBounds();
    hint_.setBounds(r.withSizeKeepingCentre(std::min(r.getWidth() - 20, 520), 40).translated(0, -20));
    emptyButton_.setBounds(r.withSizeKeepingCentre(200, 28).translated(0, 24));
    auto top = r.removeFromTop(36).reduced(6, 5);
    title_.setBounds(top.removeFromLeft(std::min(240, top.getWidth() / 4)));
    kitButton_.setBounds(top.removeFromLeft(56));
    top.removeFromLeft(10);
    for (auto& b : bankButtons_) b->setBounds(top.removeFromLeft(26));
    if (addBank_.isVisible()) addBank_.setBounds(top.removeFromLeft(26));
    top.removeFromLeft(14);
    pianoRollButton_.setBounds(top.removeFromRight(84));
    top.removeFromRight(4);
    followButton_.setBounds(top.removeFromRight(60));
    loopButton_.setBounds(top.removeFromRight(52));
    top.removeFromRight(6);
    swing_.setBounds(top.removeFromRight(28));
    swingLabel_.setBounds(top.removeFromRight(44));
    top.removeFromRight(6);
    nextPage_.setBounds(top.removeFromRight(24));
    pageLabel_.setBounds(top.removeFromRight(86));
    prevPage_.setBounds(top.removeFromRight(24));
    top.removeFromRight(6);
    stepsBox_.setBounds(top.removeFromRight(88));
    barsBox_.setBounds(top.removeFromRight(76));
    patternButton_.setBounds(top.removeFromRight(std::min(170, std::max(90, top.getWidth()))));

    // Pads on the left at full height, then the steps, and the pad editor
    // under the steps.
    r.reduce(6, 6);
    const int padSize = std::min(r.getHeight(), std::max(180, r.getWidth() / 3));
    padGrid_->setBounds(r.removeFromLeft(padSize).withSizeKeepingCentre(padSize, padSize));
    r.removeFromLeft(10);
    // The pad editor along the bottom.
    auto bottom = r.removeFromBottom(88).reduced(0, 2);
    auto info = bottom.removeFromLeft(300);
    padTitle_.setBounds(info.removeFromTop(20));
    auto row1 = info.removeFromTop(24);
    sourceBox_.setBounds(row1.removeFromLeft(80));
    row1.removeFromLeft(4);
    modelBox_.setBounds(row1.removeFromLeft(100));
    sampleButton_.setBounds(modelBox_.getBounds().getUnion(row1.withWidth(row1.getWidth())));
    row1.removeFromLeft(4);
    characterBox_.setBounds(row1);
    info.removeFromTop(4);
    auto row2 = info.removeFromTop(24);
    chokeLabel_.setBounds(row2.removeFromLeft(44));
    chokeBox_.setBounds(row2.removeFromLeft(62));
    row2.removeFromLeft(6);
    noteLabel_.setBounds(row2.removeFromLeft(36));
    note_.setBounds(row2.removeFromLeft(36));
    row2.removeFromLeft(4);
    modeBox_.setBounds(row2);
    bottom.removeFromLeft(10);
    const int kw = std::min(64, bottom.getWidth() / static_cast<int>(knobs_.size()));
    for (auto& k : knobs_) {
        auto c = bottom.removeFromLeft(kw);
        k->label.setBounds(c.removeFromTop(14));
        k->slider.setBounds(c);
    }

    r.removeFromBottom(6);
    auto laneRow = r.removeFromBottom(54);
    auto modes = laneRow.removeFromTop(18);
    velocityMode_.setBounds(modes.removeFromLeft(64));
    chanceMode_.setBounds(modes.removeFromLeft(64));
    lane_->setBounds(laneRow);
    r.removeFromBottom(4);
    stepGrid_->setBounds(r);
}

// ------------------------------------------------------------------ playing pads

void DrumMachineView::hit(int pad, float velocity) {
    if (slot_ >= 0) session_.hitPad(track_, slot_, pad, velocity);
}

void DrumMachineView::release(int pad) {
    if (slot_ >= 0) session_.hitPad(track_, slot_, pad, 0.0f);
}

void DrumMachineView::selectPad(int pad) {
    if (pad < 0 || pad >= static_cast<int>(data_.pads.size())) return;
    data_.selected = pad;
    syncEditor();
    if (pad / 16 == data_.bank) stepGrid_->showRow(pad % 16);
    padGrid_->repaint();
    stepGrid_->repaint();
    lane_->repaint();
}

bool DrumMachineView::keyPressed(const juce::KeyPress& key) {
    if (slot_ < 0) return false;
    const int inBank = padForKey(key.getTextCharacter());
    if (inBank < 0 || key.getModifiers().isCommandDown()) return false;
    const int pad = data_.bank * 16 + inBank;
    if (std::find(heldKeys_.begin(), heldKeys_.end(), key.getKeyCode()) != heldKeys_.end()) return true;  // auto-repeat
    heldKeys_.push_back(key.getKeyCode());
    selectPad(pad);
    hit(pad, 0.85f);
    return true;
}

bool DrumMachineView::keyStateChanged(bool isKeyDown) {
    if (isKeyDown) return false;
    for (auto it = heldKeys_.begin(); it != heldKeys_.end();) {
        if (!juce::KeyPress::isKeyCurrentlyDown(*it)) {
            const int inBank = padForKey(static_cast<juce::juce_wchar>(*it));
            if (inBank >= 0) release(data_.bank * 16 + inBank);
            it = heldKeys_.erase(it);
        } else {
            ++it;
        }
    }
    return false;
}

// ------------------------------------------------------------------ editing pads

void DrumMachineView::changePad(int pad, const std::function<void(DrumPad&)>& change) {
    if (slot_ < 0 || pad < 0 || pad >= static_cast<int>(data_.pads.size()) || locked_) return;
    DrumPad p = data_.pads[static_cast<size_t>(pad)].pad;
    change(p);
    std::string error;
    if (!session_.setDrumPad(track_, slot_, pad, p, error) && host_.log) host_.log("Drum pad: " + juce::String(error));
    refresh(true);
}

void DrumMachineView::setSound(int pad, const std::string& param, float value) {
    if (slot_ < 0 || pad < 0) return;
    std::string error;
    session_.setParameter(track_, slot_, "p" + std::to_string(pad + 1) + "." + param, value, error);
}

void DrumMachineView::loadSample(int pad, const juce::File& file) {
    if (!file.hasFileExtension("wav")) {
        if (host_.log) host_.log("Drum pads load WAV files for now: " + file.getFileName() + " is not one.");
        return;
    }
    changePad(pad, [&file](DrumPad& p) {
        const int note = p.note;
        const int choke = p.choke;
        p = DrumKit::samplePad(file.getFullPathName().toStdString());
        p.note = note;
        p.choke = choke;
    });
    hit(pad, 0.85f);
}

namespace {

// What to call an effect on a pad: its name, else its file's.
juce::String effectName(const PadEffect& e) {
    if (!e.name.empty()) return juce::String(e.name).substring(0, 1).toUpperCase() + juce::String(e.name).substring(1);
    if (!e.path.empty()) return juce::File(e.path).getFileNameWithoutExtension();
    return e.kind == "rack" ? juce::String("Rack") : juce::String("Effect");
}

// The settings of one effect on a pad: a slider for each of its parameters.
class PadEffectPanel final : public juce::Component {
public:
    PadEffectPanel(Session& session, std::string track, int slot, const std::string& prefix, const juce::String& title)
        : session_(session), track_(std::move(track)), slot_(slot) {
        title_.setText(title, juce::dontSendNotification);
        title_.setFont(T().font(13.0f, true));
        title_.setColour(juce::Label::textColourId, T().text);
        addAndMakeVisible(title_);
        for (const auto& pv : session_.parameters(track_, slot_)) {
            if (pv.info.id.rfind(prefix, 0) != 0) continue;
            auto row = std::make_unique<Row>();
            row->id = pv.info.id;
            // Its name without the pad and effect in front ("1 Kick Tuner: Mute").
            const auto colon = pv.info.name.find(": ");
            row->name.setText(colon == std::string::npos ? pv.info.id.substr(prefix.size()) : pv.info.name.substr(colon + 2),
                              juce::dontSendNotification);
            row->name.setFont(T().font(12.0f));
            row->name.setColour(juce::Label::textColourId, T().textDim);
            row->slider.setSliderStyle(juce::Slider::LinearHorizontal);
            row->slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 64, 18);
            const bool steps = !pv.info.choices.empty();
            row->slider.setRange(pv.info.min, std::max(pv.info.max, pv.info.min + 1.0e-6f), steps ? 1.0 : 0.0);
            if (steps) {
                const auto choices = pv.info.choices;
                const float min = pv.info.min;
                row->slider.textFromValueFunction = [choices, min](double v) {
                    const auto i = static_cast<size_t>(std::clamp(std::lround(v - min), 0L, static_cast<long>(choices.size()) - 1));
                    return juce::String(choices[i]);
                };
            } else {
                row->slider.setNumDecimalPlacesToDisplay(3);
            }
            row->slider.setValue(pv.value, juce::dontSendNotification);
            row->slider.setDoubleClickReturnValue(true, pv.info.defaultValue);
            row->slider.onValueChange = [this, r = row.get()] {
                std::string error;
                session_.setParameter(track_, slot_, r->id, static_cast<float>(r->slider.getValue()), error);
            };
            addAndMakeVisible(row->name);
            addAndMakeVisible(row->slider);
            rows_.push_back(std::move(row));
        }
        if (rows_.empty()) {
            none_.setText("Nothing to set", juce::dontSendNotification);
            none_.setFont(T().font(12.0f));
            none_.setColour(juce::Label::textColourId, T().textDim);
            addAndMakeVisible(none_);
        }
        const int shown = std::min(static_cast<int>(rows_.size()), 14);
        setSize(380, 34 + std::max(1, shown) * 24 + 6);
    }
    void paint(juce::Graphics& g) override { g.fillAll(T().panel); }
    void resized() override {
        auto area = getLocalBounds().reduced(8, 4);
        title_.setBounds(area.removeFromTop(24));
        none_.setBounds(area.withHeight(24));
        for (auto& r : rows_) {
            auto line = area.removeFromTop(24);
            r->name.setBounds(line.removeFromLeft(130));
            r->slider.setBounds(line);
        }
    }

private:
    struct Row {
        std::string id;
        juce::Label name;
        juce::Slider slider;
    };
    Session& session_;
    std::string track_;
    int slot_;
    juce::Label title_, none_;
    std::vector<std::unique_ptr<Row>> rows_;
};

}  // namespace

void DrumMachineView::showPadEffect(int pad, int effect) {
    if (slot_ < 0 || pad < 0 || pad >= static_cast<int>(data_.pads.size())) return;
    const DrumPad& p = data_.pads[static_cast<size_t>(pad)].pad;
    if (effect < 0 || effect >= static_cast<int>(p.effects.size())) return;
    const std::string prefix = "p" + std::to_string(pad + 1) + ".fx" + std::to_string(effect + 1) + ".";
    const juce::String title = juce::String(p.displayName().empty() ? "Pad " + std::to_string(pad + 1) : p.displayName()) + ": " +
                               effectName(p.effects[static_cast<size_t>(effect)]);
    auto panel = std::make_unique<PadEffectPanel>(session_, track_, slot_, prefix, title);
    juce::CallOutBox::launchAsynchronously(std::move(panel), getScreenBounds().withSizeKeepingCentre(10, 10), nullptr);
}

void DrumMachineView::padMenu(int pad) {
    if (pad < 0 || pad >= static_cast<int>(data_.pads.size())) return;
    const DrumPad p = data_.pads[static_cast<size_t>(pad)].pad;
    juce::PopupMenu voices;
    int id = 100;
    for (const auto& m : drumModels()) voices.addItem(id++, m.name, true, p.source == "synth" && p.model == m.id);
    juce::PopupMenu characters;
    id = 200;
    for (const auto& c : drumCharacters()) characters.addItem(id++, c, p.source == "synth", p.character == c);
    juce::PopupMenu chokes;
    chokes.addItem(300, "None", true, p.choke == 0);
    for (int g = 1; g <= 16; ++g) chokes.addItem(300 + g, "Group " + juce::String(g), true, p.choke == g);
    juce::PopupMenu colours;
    const juce::Colour palette[] = {juce::Colour(0xffe11d48), juce::Colour(0xfff97316), juce::Colour(0xffeab308),
                                    juce::Colour(0xff22c55e), juce::Colour(0xff06b6d4), juce::Colour(0xff3b82f6),
                                    juce::Colour(0xff8b5cf6), juce::Colour(0xffec4899), juce::Colour(0xff94a3b8)};
    colours.addItem(400, "Automatic", true, p.colour.empty());
    for (int i = 0; i < 9; ++i) colours.addColouredItem(401 + i, juce::String("Colour ") + juce::String(i + 1), palette[i]);
    // The pad's own effects: add one, open one's settings, take one away.
    juce::PopupMenu effects;
    effects.addItem(500, "Add an effect...", static_cast<int>(p.effects.size()) < DrumPad::kMaxEffects && host_.chooseDevice != nullptr);
    if (!p.effects.empty()) effects.addSeparator();
    for (size_t k = 0; k < p.effects.size(); ++k) {
        const juce::String name = effectName(p.effects[k]);
        juce::PopupMenu one;
        one.addItem(510 + static_cast<int>(k), "Settings...");
        one.addItem(530 + static_cast<int>(k), "Move up", k > 0);
        one.addItem(550 + static_cast<int>(k), "Remove");
        effects.addSubMenu(juce::String(static_cast<int>(k) + 1) + "  " + name, one);
    }
    juce::PopupMenu m;
    m.addSectionHeader("Pad " + juce::String(pad + 1));
    m.addItem(1, "Play");
    m.addSubMenu("Synth voice", voices);
    m.addSubMenu("Character", characters, p.source == "synth");
    m.addItem(2, "Load sample...");
    m.addSeparator();
    m.addSubMenu("Choke group", chokes);
    m.addItem(3, "Gate (stop at note off)", true, p.mode == "gate");
    m.addItem(4, "Mute", true, p.mute);
    m.addSubMenu("Colour", colours);
    m.addItem(5, "Rename...");
    m.addSubMenu("Effects on this pad", effects, p.source != "empty");
    m.addSeparator();
    m.addItem(6, "Copy sound to the next pad");
    m.addItem(7, "Clear pad", p.source != "empty");
    juce::Component::SafePointer<DrumMachineView> safe(this);
    m.showMenuAsync(juce::PopupMenu::Options(), [safe, pad, p, palette](int r) {
        if (!safe || r == 0) return;
        auto& v = *safe;
        if (r == 1) v.hit(pad, 0.85f);
        else if (r == 2) v.sampleButton_.triggerClick();
        else if (r == 3) v.changePad(pad, [](DrumPad& x) { x.mode = x.mode == "gate" ? "oneshot" : "gate"; });
        else if (r == 4) v.changePad(pad, [](DrumPad& x) { x.mute = !x.mute; });
        else if (r == 5) {
            auto* w = new juce::AlertWindow("Rename pad", "", juce::MessageBoxIconType::NoIcon);
            w->addTextEditor("name", p.displayName());
            w->addButton("Rename", 1, juce::KeyPress(juce::KeyPress::returnKey));
            w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
            w->enterModalState(true, juce::ModalCallbackFunction::create([safe, pad, w](int ok) {
                                   if (safe && ok) {
                                       const auto name = w->getTextEditorContents("name").toStdString();
                                       safe->changePad(pad, [&name](DrumPad& x) { x.name = name; });
                                   }
                               }),
                               true);
        } else if (r == 6) {
            if (pad + 1 < static_cast<int>(v.data_.pads.size()))
                v.changePad(pad + 1, [&p](DrumPad& x) {
                    const int note = x.note;
                    x = p;
                    x.note = note;
                });
        } else if (r == 7) {
            v.changePad(pad, [](DrumPad& x) {
                const int note = x.note;
                x = DrumPad{};
                x.note = note;
            });
        } else if (r >= 100 && r < 200) {
            const auto& model = drumModels()[static_cast<size_t>(r - 100)];
            v.changePad(pad, [&model](DrumPad& x) {
                const int note = x.note, choke = x.choke;
                const std::string character = x.source == "synth" ? x.character : std::string("analog");
                const auto fx = x.effects;
                x = DrumKit::voicePad(model.id, character);
                x.note = note;
                x.effects = fx;
                if (choke) x.choke = choke;
            });
        } else if (r >= 200 && r < 300) {
            const std::string c = drumCharacters()[static_cast<size_t>(r - 200)];
            v.changePad(pad, [&c](DrumPad& x) { x.character = c; });
        } else if (r >= 300 && r <= 316) {
            v.changePad(pad, [r](DrumPad& x) { x.choke = r - 300; });
        } else if (r == 400) {
            v.changePad(pad, [](DrumPad& x) { x.colour.clear(); });
        } else if (r > 400 && r < 410) {
            const std::string hex = hexOf(palette[r - 401]);
            v.changePad(pad, [&hex](DrumPad& x) { x.colour = hex; });
        } else if (r == 500) {
            v.host_.chooseDevice(false, v, [safe, pad](const SlotSpec& s) {
                if (!safe) return;
                safe->changePad(pad, [&s](DrumPad& x) {
                    if (static_cast<int>(x.effects.size()) < DrumPad::kMaxEffects)
                        x.effects.push_back({s.kind, s.name, s.path, s.code, s.pluginId, s.sandbox});
                });
                // Straight to its settings.
                const auto& pads = safe->data_.pads;
                if (pad < static_cast<int>(pads.size()) && !pads[static_cast<size_t>(pad)].pad.effects.empty())
                    safe->showPadEffect(pad, static_cast<int>(pads[static_cast<size_t>(pad)].pad.effects.size()) - 1);
            });
        } else if (r >= 510 && r < 530) {
            v.showPadEffect(pad, r - 510);
        } else if (r >= 530 && r < 550) {
            const size_t k = static_cast<size_t>(r - 530);
            v.changePad(pad, [k](DrumPad& x) {
                if (k > 0 && k < x.effects.size()) std::swap(x.effects[k], x.effects[k - 1]);
            });
        } else if (r >= 550 && r < 570) {
            const size_t k = static_cast<size_t>(r - 550);
            v.changePad(pad, [k](DrumPad& x) {
                if (k < x.effects.size()) x.effects.erase(x.effects.begin() + static_cast<std::ptrdiff_t>(k));
            });
        }
    });
}

void DrumMachineView::kitMenu() {
    juce::PopupMenu m;
    m.addSectionHeader("Built-in kits");
    int id = 1;
    for (const auto& k : DrumKit::presets()) {
        m.addItem(id, juce::String(k.name) + " - " + juce::String(k.description).upToFirstOccurrenceOf(":", false, false));
        ++id;
    }
    const auto files = kitsFolder().findChildFiles(juce::File::findFiles, false, "*.json");
    if (!files.isEmpty()) {
        m.addSectionHeader("Your kits");
        for (int i = 0; i < files.size(); ++i) m.addItem(500 + i, files[i].getFileNameWithoutExtension());
    }
    m.addSeparator();
    m.addItem(900, "Load a folder of samples...");
    m.addItem(901, "Open kit file...");
    m.addItem(902, "Save kit...");
    juce::Component::SafePointer<DrumMachineView> safe(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&kitButton_), [safe, files](int r) {
        if (!safe || r == 0 || safe->slot_ < 0) return;
        auto& v = *safe;
        DrumKit kit;
        std::string error;
        if (r >= 1 && r <= static_cast<int>(DrumKit::presets().size())) {
            DrumKit::preset(DrumKit::presets()[static_cast<size_t>(r - 1)].id, kit);
        } else if (r >= 500 && r < 900) {
            if (!DrumKit::parse(files[r - 500].loadFileAsString().toStdString(), kit, error)) {
                if (v.host_.log) v.host_.log("Could not open the kit: " + juce::String(error));
                return;
            }
        } else if (r == 900) {
            v.chooser_ = std::make_unique<juce::FileChooser>("A folder of WAV files");
            v.chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                    [safe](const juce::FileChooser& fc) {
                                        if (!safe || !fc.getResult().isDirectory()) return;
                                        DrumKit k;
                                        std::string e;
                                        if (!DrumKit::fromFolder(fc.getResult().getFullPathName().toStdString(), k, e)) {
                                            if (safe->host_.log) safe->host_.log(juce::String(e));
                                            return;
                                        }
                                        safe->session_.setDrumKit(safe->track_, safe->slot_, k, true, e);
                                        safe->refresh(true);
                                    });
            return;
        } else if (r == 901) {
            v.openKit();
            return;
        } else if (r == 902) {
            v.saveKit();
            return;
        } else {
            return;
        }
        if (!v.session_.setDrumKit(v.track_, v.slot_, kit, true, error) && v.host_.log) v.host_.log(juce::String(error));
        v.refresh(true);
    });
}

void DrumMachineView::saveKit() {
    DrumKit kit;
    if (!session_.drumKit(track_, slot_, kit)) return;
    kitsFolder().createDirectory();
    chooser_ = std::make_unique<juce::FileChooser>("Save the kit", kitsFolder().getChildFile(juce::String(kit.name.empty() ? "Kit" : kit.name) + ".json"),
                                                   "*.json");
    juce::Component::SafePointer<DrumMachineView> safe(this);
    chooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe, kit](const juce::FileChooser& fc) mutable {
                              const auto f = fc.getResult();
                              if (!safe || f == juce::File()) return;
                              kit.name = f.getFileNameWithoutExtension().toStdString();
                              f.replaceWithText(juce::JSON::toString(juce::JSON::parse(juce::String(kit.toJson()))));
                              if (safe->host_.log) safe->host_.log("Saved the kit to " + f.getFullPathName());
                          });
}

void DrumMachineView::openKit() {
    chooser_ = std::make_unique<juce::FileChooser>("Open a kit", kitsFolder(), "*.json");
    juce::Component::SafePointer<DrumMachineView> safe(this);
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe](const juce::FileChooser& fc) {
                              if (!safe || !fc.getResult().existsAsFile()) return;
                              DrumKit k;
                              std::string e;
                              if (!DrumKit::parse(fc.getResult().loadFileAsString().toStdString(), k, e) ||
                                  !safe->session_.setDrumKit(safe->track_, safe->slot_, k, true, e)) {
                                  if (safe->host_.log) safe->host_.log("Could not open the kit: " + juce::String(e));
                                  return;
                              }
                              safe->refresh(true);
                          });
}

// ------------------------------------------------------------------ the pattern

bool DrumMachineView::stepNote(int pad, int step, size_t& index) const {
    if (!data_.hasClip || pad < 0 || pad >= static_cast<int>(data_.pads.size())) return false;
    const int note = data_.pads[static_cast<size_t>(pad)].pad.note;
    const double q = step * stepQuarters(), half = stepQuarters() / 2.0;
    for (size_t i = 0; i < data_.clip.notes.size(); ++i) {
        const auto& n = data_.clip.notes[i];
        if (n.pitch == note && n.start >= q - half + 1e-9 && n.start < q + half - 1e-9) {
            index = i;
            return true;
        }
    }
    return false;
}

void DrumMachineView::writeNotes(std::vector<ClipNote> notes) {
    if (!data_.hasClip || locked_) return;
    std::sort(notes.begin(), notes.end(), [](const ClipNote& a, const ClipNote& b) { return a.start < b.start; });
    if (session_.setClipNotes(track_, clipId_, notes)) data_.clip.notes = std::move(notes);
    stepGrid_->repaint();
    lane_->repaint();
}

void DrumMachineView::toggleStep(int row, int stepInPage, const juce::ModifierKeys& mods) {
    if (!data_.hasClip) {
        newPattern(1);
        if (!data_.hasClip) return;
    }
    const int pad = data_.bank * 16 + row;
    if (pad >= static_cast<int>(data_.pads.size())) return;
    const int step = data_.page * data_.stepsPerBar + stepInPage;
    const double q = step * stepQuarters();
    if (q >= data_.clip.length - 1e-9) return;
    auto notes = data_.clip.notes;
    size_t index = 0;
    const bool has = stepNote(pad, step, index);
    if (mods.isShiftDown()) {  // accent on or off (a new step starts accented)
        if (has) notes[index].velocity = notes[index].velocity >= 0.95f ? 0.75f : 1.0f;
        else notes.push_back({q, stepQuarters() * 0.9, data_.pads[static_cast<size_t>(pad)].pad.note, 1.0f, 1.0f});
    } else if (mods.isAltDown()) {  // chance: 100 -> 75 -> 50 -> 25 -> 100 %
        if (!has) return;
        float& c = notes[index].chance;
        c = c > 0.8f ? 0.75f : c > 0.6f ? 0.5f : c > 0.3f ? 0.25f : 1.0f;
    } else {
        if (paintStroke_ < 0) paintStroke_ = has ? 0 : 1;
        if (paintStroke_ == 1 && !has) {
            notes.push_back({q, stepQuarters() * 0.9, data_.pads[static_cast<size_t>(pad)].pad.note, 0.75f, 1.0f});
            hit(pad, 0.75f);
        } else if (paintStroke_ == 0 && has) {
            notes.erase(notes.begin() + static_cast<long>(index));
        } else {
            return;
        }
    }
    writeNotes(std::move(notes));
}

void DrumMachineView::setStepValue(int row, int stepInPage, float value) {
    const int pad = data_.bank * 16 + row;
    size_t index = 0;
    if (!stepNote(pad, data_.page * data_.stepsPerBar + stepInPage, index)) return;
    auto notes = data_.clip.notes;
    if (data_.laneChance) notes[index].chance = std::round(value * 20.0f) / 20.0f;
    else notes[index].velocity = std::max(0.05f, value);
    writeNotes(std::move(notes));
}

void DrumMachineView::newPattern(int bars) {
    if (slot_ < 0) return;
    const SessionState s = session_.state();
    const TrackInfo* t = nullptr;
    for (const auto& tr : s.tracks)
        if (tr.id == track_) t = &tr;
    if (!t) return;
    // At the bar of the playhead, or after the last clip if that is taken.
    double start = std::floor(session_.quarterAt(t->clock, s.transport.positionSeconds) / data_.barQuarters) * data_.barQuarters;
    for (const auto& c : t->clips)
        if (start < c.start + c.length && start + bars * data_.barQuarters > c.start)
            start = std::max(start, std::ceil((c.start + c.length) / data_.barQuarters - 1e-9) * data_.barQuarters);
    const std::string id = session_.addMidiClip(track_, start, bars * data_.barQuarters, {});
    if (id.empty()) return;
    session_.renameClip(track_, id, "Pattern");
    clipId_ = id;
    data_.page = 0;
    refresh(true);
}

void DrumMachineView::setPatternBars(int bars) {
    if (!data_.hasClip || bars <= 0) return;
    session_.setClipLength(track_, clipId_, bars * data_.barQuarters);
    refresh(true);
}

void DrumMachineView::loopPattern() {
    if (!data_.hasClip) return;
    const SessionState s = session_.state();
    std::string clock;
    for (const auto& t : s.tracks)
        if (t.id == track_) clock = t.clock;
    const double a = session_.secondsAt(clock, data_.clip.start);
    const double b = session_.secondsAt(clock, data_.clip.start + data_.clip.length);
    if (loopButton_.getToggleState()) {
        session_.setLoop(false, s.transport.loopStartSeconds, s.transport.loopEndSeconds);
        return;
    }
    session_.setLoop(true, a, b);
    if (!s.transport.playing) {
        session_.locateSeconds(a);
        session_.play();
    }
}

void DrumMachineView::clipMenu() {
    const SessionState s = session_.state();
    std::vector<std::string> ids;
    juce::PopupMenu m;
    for (const auto& t : s.tracks)
        if (t.id == track_)
            for (const auto& c : t.clips)
                if (c.type == Clip::Type::Midi) {
                    ids.push_back(c.id);
                    m.addItem(static_cast<int>(ids.size()),
                              juce::String(c.name.empty() ? std::string("Clip") : c.name) + "  (bar " +
                                  juce::String(static_cast<int>(c.start / data_.barQuarters) + 1) + ")",
                              true, c.id == clipId_);
                }
    m.addSeparator();
    m.addItem(1001, "New 1-bar pattern");
    m.addItem(1002, "New 2-bar pattern");
    m.addItem(1004, "New 4-bar pattern");
    juce::Component::SafePointer<DrumMachineView> safe(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&patternButton_), [safe, ids](int r) {
        if (!safe || r == 0) return;
        if (r > 1000) {
            safe->newPattern(r - 1000);
        } else if (r <= static_cast<int>(ids.size())) {
            safe->clipId_ = ids[static_cast<size_t>(r - 1)];
            safe->data_.page = 0;
            safe->refresh(true);
        }
    });
}

// ------------------------------------------------------------------ drops

int DrumMachineView::padAt(juce::Point<int> inView) const {
    const auto p = padGrid_->getLocalPoint(this, inView).toFloat();
    if (padGrid_->getLocalBounds().toFloat().contains(p)) return padGrid_->padAt(p);
    int row = 0, step = 0;
    const auto s = stepGrid_->getLocalPoint(this, inView).toFloat();
    if (stepGrid_->getLocalBounds().toFloat().contains(s) && stepGrid_->cellAt(s, row, step) && step < 0)
        return data_.bank * 16 + row;
    return -1;
}

bool DrumMachineView::isInterestedInDragSource(const SourceDetails& d) {
    const auto item = LibraryItem::fromDrag(d);
    return slot_ >= 0 && item && item->kind == LibraryItem::Kind::File && item->file.hasFileExtension("wav");
}

void DrumMachineView::itemDragMove(const SourceDetails& d) {
    const int pad = padAt(d.localPosition);
    if (pad != data_.dropPad) {
        data_.dropPad = pad;
        padGrid_->repaint();
    }
}

void DrumMachineView::itemDragExit(const SourceDetails&) {
    data_.dropPad = -1;
    padGrid_->repaint();
}

void DrumMachineView::itemDropped(const SourceDetails& d) {
    const int pad = padAt(d.localPosition);
    data_.dropPad = -1;
    if (const auto item = LibraryItem::fromDrag(d); item && pad >= 0) {
        selectPad(pad);
        loadSample(pad, item->file);
    }
    padGrid_->repaint();
}

bool DrumMachineView::isInterestedInFileDrag(const juce::StringArray& files) {
    if (slot_ < 0) return false;
    for (const auto& f : files)
        if (juce::File(f).hasFileExtension("wav")) return true;
    return false;
}

void DrumMachineView::fileDragMove(const juce::StringArray&, int x, int y) {
    const int pad = padAt({x, y});
    if (pad != data_.dropPad) {
        data_.dropPad = pad;
        padGrid_->repaint();
    }
}

void DrumMachineView::fileDragExit(const juce::StringArray&) {
    data_.dropPad = -1;
    padGrid_->repaint();
}

void DrumMachineView::filesDropped(const juce::StringArray& files, int x, int y) {
    int pad = padAt({x, y});
    data_.dropPad = -1;
    // Several files fill pads from the one dropped on.
    for (const auto& f : files) {
        if (pad < 0 || pad >= static_cast<int>(data_.pads.size())) break;
        if (!juce::File(f).hasFileExtension("wav")) continue;
        loadSample(pad++, juce::File(f));
    }
    padGrid_->repaint();
}

}  // namespace signalbox::app
