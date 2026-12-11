// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "DeviceView.h"

#include <algorithm>
#include <cmath>

#include "Theme.h"
#include "Widgets.h"

namespace signalbox::app {

namespace {

const Theme& T() { return Theme::current(); }

constexpr int kTopBar = 30;
constexpr int kCardHeader = 24;
constexpr int kKnobW = 58, kKnobH = 64;
constexpr int kMaxParams = 64;

struct SlotView {
    juce::String name;  // what is loaded, or empty
    juce::String error;
    bool bypass = false;
    float mix = 1.0f;
    std::vector<ParameterValueInfo> params;
};

}  // namespace

// ------------------------------------------------------------------ Card

class DeviceView::Card final : public juce::Component, public juce::DragAndDropTarget {
public:
    Card(DeviceView& view, std::string strip, int slot, bool isTrack, const SlotView& sv)
        : view_(view), strip_(std::move(strip)), slot_(slot), isTrack_(isTrack), instrument_(isTrack && slot == 0),
          empty_(sv.name.isEmpty()) {
        name_ = sv.name;
        error_ = sv.error;
        menu_.setButtonText(empty_ ? "+" : "...");
        menu_.setTooltip(empty_ ? "Load something into this slot" : "Change, clear or open this slot");
        menu_.onClick = [this] {
            if (isTrack_) view_.host_.trackSlotMenu(strip_, slot_, menu_);
            else view_.host_.busSlotMenu(strip_, slot_, menu_);
        };
        menu_.setEnabled(!view_.locked_);  // show-safe: the chain stays as it is
        addAndMakeVisible(menu_);
        if (empty_) return;

        bypass_.setClickingTogglesState(true);
        bypass_.setButtonText("on");
        bypass_.setTooltip(instrument_ ? "Turn the instrument off (silent) and on" : "Bypass: off passes the audio through untouched");
        setRole(bypass_, "accent");
        bypass_.onClick = [this] {
            std::string error;
            if (!view_.session_.setSlotBypass(strip_, slot_, !bypass_.getToggleState(), error)) logError(error);
        };
        addAndMakeVisible(bypass_);

        if (!instrument_) {
            ControlSpec mix;
            mix.id = mix.target = "mix:" + std::to_string(slot_);
            mix.label = "Mix";
            mix.min = 0.0f;
            mix.max = 1.0f;
            mix.defaultValue = 1.0f;
            addKnob(mix, [this](float v) {
                std::string error;
                if (!view_.session_.setSlotMix(strip_, slot_, v, error)) logError(error);
            });
            knobs_.back().slider->textFromValueFunction = [](double v) { return juce::String(juce::roundToInt(v * 100.0)) + "% wet"; };
        }
        for (size_t i = 0; i < sv.params.size() && i < static_cast<size_t>(kMaxParams); ++i) {
            const auto& p = sv.params[i];
            ControlSpec c;
            c.id = c.target = "param:" + std::to_string(slot_) + ":" + p.info.id;
            c.label = p.info.name;
            c.min = p.info.min;
            c.max = p.info.max > p.info.min ? p.info.max : p.info.min + 1.0f;
            c.defaultValue = p.info.defaultValue;
            const std::string pid = p.info.id;
            addKnob(c, [this, pid](float v) {
                std::string error;
                if (!view_.session_.setParameter(strip_, slot_, pid, v, error)) logError(error);
            });
        }
    }

    int slot() const { return slot_; }

    // The width this card needs when its knobs stand `rows` high.
    int preferredWidth(int rows) const {
        if (empty_) return 110;
        const int n = static_cast<int>(knobs_.size());
        const int cols = std::max(1, (n + rows - 1) / std::max(1, rows));
        return std::max(150, cols * kKnobW + 12);
    }

    // The height this card needs when it is `width` wide (stacked in a rail).
    int preferredHeight(int width) const {
        if (!error_.isEmpty() && knobs_.empty()) return kCardHeader + 58;
        if (empty_ || knobs_.empty()) return kCardHeader + 34;
        const int cols = std::max(1, (width - 10) / kKnobW);
        const int rows = (static_cast<int>(knobs_.size()) + cols - 1) / cols;
        return kCardHeader + 14 + rows * kKnobH;
    }

    void update(const SlotView& sv) {
        if (empty_) return;
        bypass_.setToggleState(!sv.bypass, juce::dontSendNotification);
        bypass_.setButtonText(sv.bypass ? "off" : "on");
        if (bypassed_ != sv.bypass) {
            bypassed_ = sv.bypass;
            for (auto& k : knobs_) k.slider->setAlpha(bypassed_ ? 0.45f : 1.0f);
            repaint();
        }
        const auto learning = view_.session_.learning();
        size_t k = 0;
        if (!instrument_ && k < knobs_.size()) setValue(knobs_[k++], sv.mix, learning);
        for (size_t i = 0; i < sv.params.size() && k < knobs_.size(); ++i, ++k) setValue(knobs_[k], sv.params[i].value, learning);
        if (error_ != sv.error) {
            error_ = sv.error;
            repaint();
        }
    }

    void paint(juce::Graphics& g) override {
        const auto& t = T();
        auto r = getLocalBounds().reduced(3).toFloat();
        g.setColour(dragOver_ ? t.selection : t.panel);
        g.fillRoundedRectangle(r, t.radius);
        g.setColour(dragOver_ ? t.accent : t.border);
        g.drawRoundedRectangle(r, t.radius, dragOver_ ? 2.0f : t.borderWidth);
        auto h = header_.toFloat();
        g.setColour(instrument_ ? t.header : t.panelAlt);
        g.fillRoundedRectangle(h, t.radius);
        g.setColour(empty_ ? t.textDim : bypassed_ ? t.textDim : t.text);
        g.setFont(t.font(t.fontSize - 1.0f, !empty_));
        const juce::String slotName = instrument_ ? "Instrument" : "Slot " + juce::String(isTrack_ ? slot_ : slot_ + 1);
        const auto textArea = h.toNearestInt().withTrimmedLeft(8).withTrimmedRight(empty_ ? 30 : 74);
        g.drawFittedText(empty_ ? slotName : name_, textArea, juce::Justification::centredLeft, 1);
        if (!error_.isEmpty()) {
            g.setColour(t.error);
            g.setFont(t.font(t.smallFontSize));
            g.drawFittedText(error_, getLocalBounds().reduced(10).withTrimmedTop(kCardHeader + 4), juce::Justification::topLeft, 4);
        } else if (empty_) {
            g.setColour(t.textDim);
            g.setFont(t.font(t.smallFontSize));
            g.drawFittedText(instrument_ ? "No instrument" : "Empty", getLocalBounds().withTrimmedTop(kCardHeader),
                             juce::Justification::centred, 2);
        }
        // Knob labels.
        g.setFont(t.font(std::max(8.0f, t.smallFontSize - 2.0f)));
        for (const auto& k : knobs_) {
            g.setColour(bypassed_ ? t.textDim.withAlpha(0.6f) : t.textDim);
            g.drawFittedText(juce::String(k.spec.label), k.labelArea, juce::Justification::centred, 1, 0.75f);
        }
    }

    void resized() override {
        auto r = getLocalBounds().reduced(5);
        header_ = r.removeFromTop(kCardHeader);
        auto hb = header_.reduced(3, 2);
        menu_.setBounds(hb.removeFromRight(26));
        if (!empty_) bypass_.setBounds(hb.removeFromRight(40).reduced(1, 0));
        r.removeFromTop(4);
        // Side by side (in the bottom dock) the knobs fill columns top to
        // bottom; stacked in a rail they fill rows left to right.
        const int rows = std::max(1, r.getHeight() / kKnobH);
        const int cols = std::max(1, r.getWidth() / kKnobW);
        for (size_t i = 0; i < knobs_.size(); ++i) {
            const int n = static_cast<int>(i);
            const int col = view_.stacked_ ? n % cols : n / rows, row = view_.stacked_ ? n / cols : n % rows;
            auto cell = juce::Rectangle<int>(r.getX() + col * kKnobW, r.getY() + row * kKnobH, kKnobW, kKnobH);
            knobs_[i].labelArea = cell.removeFromBottom(14);
            knobs_[i].slider->setBounds(cell.reduced(6, 2));
        }
    }

    // Dragging a card by its header moves it in the chain.
    void mouseDrag(const juce::MouseEvent& e) override {
        if (empty_ || instrument_ || view_.locked_ || !header_.contains(e.getMouseDownPosition())) return;
        if (e.getDistanceFromDragStart() < 6) return;
        view_.startDragging("slot:" + juce::String(slot_), this);
    }
    bool isInterestedInDragSource(const SourceDetails& d) override {
        if (view_.locked_) return false;
        if (const auto item = LibraryItem::fromDrag(d))
            return item->loadsIntoSlot() && item->instrument == instrument_ && view_.host_.dropItem != nullptr;
        return d.description.toString().startsWith("slot:") && !instrument_ && d.sourceComponent.get() != this;
    }
    void itemDragEnter(const SourceDetails&) override {
        dragOver_ = true;
        repaint();
    }
    void itemDragExit(const SourceDetails&) override {
        dragOver_ = false;
        repaint();
    }
    void itemDropped(const SourceDetails& d) override {
        dragOver_ = false;
        repaint();
        if (const auto item = LibraryItem::fromDrag(d)) {
            view_.host_.dropItem(strip_, slot_, *item);
            return;
        }
        const int from = d.description.toString().fromFirstOccurrenceOf("slot:", false, false).getIntValue();
        std::string error;
        if (!view_.session_.moveSlot(strip_, from, slot_, error)) logError(error);
    }

private:
    struct Knob {
        ControlSpec spec;
        std::unique_ptr<ControlSlider> slider;
        juce::Rectangle<int> labelArea;
    };

    void addKnob(const ControlSpec& spec, std::function<void(float)> set) {
        Knob k;
        k.spec = spec;
        k.slider = std::make_unique<ControlSlider>();
        k.slider->configure(spec, false);
        auto* s = k.slider.get();
        s->onValueChange = [this, s, set] {
            if (!updating_) set(static_cast<float>(s->getValue()));
        };
        const std::string target = spec.target;
        s->onMenu = [this, target] { showKnobMenu(target); };
        addAndMakeVisible(*k.slider);
        knobs_.push_back(std::move(k));
    }

    void setValue(Knob& k, float v, const std::pair<std::string, std::string>& learning) {
        updating_ = true;
        if (!k.slider->isMouseButtonDown()) k.slider->setValue(v, juce::dontSendNotification);
        updating_ = false;
        const bool on = learning.first == strip_ && learning.second == k.spec.id;
        if (k.slider->highlighted != on) {
            k.slider->highlighted = on;
            k.slider->repaint();
        }
    }

    // Right-click on a knob: put it on the mix strip, MIDI-learn it, reset it.
    void showKnobMenu(const std::string& target) {
        auto& s = view_.session_;
        bool pinned = false;
        std::string learned;
        for (const auto& c : s.controls(strip_))
            if (c.spec.target == target) {
                pinned = true;
                learned = c.learned;
            }
        const Knob* knob = nullptr;
        for (const auto& k : knobs_)
            if (k.spec.target == target) knob = &k;
        if (!knob) return;
        juce::PopupMenu m;
        m.addSectionHeader(juce::String(knob->spec.label));
        const bool open = !view_.locked_;
        m.addItem(1, learned.empty() ? juce::String("MIDI learn") : "MIDI learn again (now " + juce::String(learned) + ")", open);
        if (!learned.empty()) m.addItem(2, "Forget MIDI (" + juce::String(learned) + ")", open);
        m.addItem(3, pinned ? "Take off the mix strip" : "Put on the mix strip", open);
        m.addSeparator();
        m.addItem(4, "Reset to " + formatControl(knob->spec, knob->spec.defaultValue));
        m.showMenuAsync(juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<Card>(this), target, pinned,
                                                     def = knob->spec.defaultValue](int r) {
            if (!safe || r <= 0) return;
            auto& ses = safe->view_.session_;
            std::string error;
            auto pin = [&] {
                if (pinned) return true;
                ControlSpec c;
                c.target = target;
                return ses.pinControl(safe->strip_, c, error);
            };
            if (r == 1) {
                // Learning needs a control on the strip; pin the knob first.
                if (pin()) {
                    ses.learnControl(safe->strip_, target);
                    safe->log("MIDI learn: move a knob or fader on your controller.");
                }
            } else if (r == 2) {
                ses.unlearnControl(safe->strip_, target);
            } else if (r == 3) {
                if (pinned) ses.unpinControl(safe->strip_, target);
                else pin();
            } else if (r == 4) {
                if (!pinned) {  // not on the strip: set it directly
                    for (auto& k : safe->knobs_)
                        if (k.spec.target == target) k.slider->setValue(def, juce::sendNotificationSync);
                } else {
                    ses.setControl(safe->strip_, target, def, error);
                }
            }
            if (!error.empty()) safe->log(juce::String(error));
        });
    }

    void logError(const std::string& error) {
        if (view_.host_.log) view_.host_.log("Devices: " + juce::String(error));
    }
    void log(const juce::String& line) {
        if (view_.host_.log) view_.host_.log(line);
    }

    DeviceView& view_;
    std::string strip_;
    int slot_;
    bool isTrack_, instrument_, empty_;
    bool bypassed_ = false, dragOver_ = false, updating_ = false;
    juce::String name_, error_;
    juce::TextButton bypass_, menu_;
    std::vector<Knob> knobs_;
    juce::Rectangle<int> header_;
};

// ------------------------------------------------------------------ DeviceView

DeviceView::DeviceView(Session& session, Host host) : session_(session), host_(std::move(host)) {
    stripBox_.setTooltip("Whose devices to show");
    stripBox_.onChange = [this] {
        const int i = stripBox_.getSelectedId() - 1;
        if (i >= 0 && i < static_cast<int>(stripIds_.size())) showStrip(stripIds_[static_cast<size_t>(i)]);
    };
    hint_.setText("Signal flows left to right. Drag a card by its name to move it; right-click a knob to put it on "
                  "the mix strip or MIDI-learn it.",
                  juce::dontSendNotification);
    hint_.setColour(juce::Label::textColourId, T().textDim);
    addAndMakeVisible(stripBox_);
    addAndMakeVisible(hint_);
    viewport_.setViewedComponent(&cards_, false);
    viewport_.setScrollBarsShown(false, true);
    addAndMakeVisible(viewport_);
    refresh();
    startTimerHz(15);
}

DeviceView::~DeviceView() { stopTimer(); }

void DeviceView::showStrip(const std::string& strip) {
    chosen_ = true;
    if (strip == strip_) return;
    strip_ = strip;
    signature_.clear();
    refresh();
}

void DeviceView::paint(juce::Graphics& g) {
    g.fillAll(T().window);
    g.setColour(T().border);
    g.drawHorizontalLine(kTopBar - 1, 0.0f, static_cast<float>(getWidth()));
}

void DeviceView::resized() {
    auto r = getLocalBounds();
    // Narrow and tall (a side rail): the cards stack top to bottom, in the
    // order the audio flows, and scroll up and down.
    const bool stacked = getWidth() < 420 && getHeight() > getWidth();
    if (stacked != stacked_) {
        stacked_ = stacked;
        viewport_.setScrollBarsShown(stacked_, !stacked_);
        hint_.setText(stacked_ ? juce::String("Audio flows top to bottom. Drag a card by its name to reorder.")
                               : juce::String("Signal flows left to right. Drag a card by its name to move it; "
                                              "right-click a knob to put it on the mix strip or MIDI-learn it."),
                      juce::dontSendNotification);
    }
    auto top = r.removeFromTop(kTopBar).reduced(6, 4);
    if (stacked_) {
        stripBox_.setBounds(top);
        hint_.setBounds(r.removeFromBottom(24).reduced(6, 2));
        hint_.setMinimumHorizontalScale(0.6f);
        viewport_.setBounds(r);
        const int w = r.getWidth() - viewport_.getScrollBarThickness();
        int y = 4;
        for (auto& c : cardList_) {
            const int h = c->preferredHeight(w - 8);
            c->setBounds(2, y, w - 4, h);
            y += h + 2;
        }
        cards_.setSize(w, std::max(r.getHeight(), y));
        return;
    }
    stripBox_.setBounds(top.removeFromLeft(200));
    top.removeFromLeft(10);
    hint_.setBounds(top);
    viewport_.setBounds(r);
    const int h = std::max(140, r.getHeight() - viewport_.getScrollBarThickness());
    const int rows = std::max(1, (h - kCardHeader - 20) / kKnobH);
    int x = 4;
    for (auto& c : cardList_) {
        const int w = c->preferredWidth(rows);
        c->setBounds(x, 0, w, h);
        x += w + 4;
    }
    cards_.setSize(std::max(r.getWidth(), x), h);
}

void DeviceView::timerCallback() { refresh(); }

void DeviceView::rebuildStripList() {
    const auto state = session_.state();
    std::vector<std::string> ids;
    juce::StringArray names;
    for (const auto& t : state.tracks) {
        ids.push_back(t.id);
        names.add(juce::String(t.name.empty() ? t.id : t.name));
    }
    for (const auto& b : session_.buses()) {
        ids.push_back(b.id);
        names.add("Group: " + juce::String(b.name.empty() ? b.id : b.name));
    }
    if (ids != stripIds_) {
        stripIds_ = ids;
        stripBox_.clear(juce::dontSendNotification);
        for (int i = 0; i < names.size(); ++i) stripBox_.addItem(names[i], i + 1);
    }
    if (strip_.empty() || std::find(ids.begin(), ids.end(), strip_) == ids.end() || (!chosen_ && !state.tracks.empty() && strip_ != state.tracks.front().id)) {
        strip_ = ids.empty() ? std::string() : ids.front();
        chosen_ = false;
    }
    for (size_t i = 0; i < ids.size(); ++i)
        if (ids[i] == strip_) stripBox_.setSelectedId(static_cast<int>(i) + 1, juce::dontSendNotification);
}

void DeviceView::refresh() {
    rebuildStripList();
    if (strip_.empty()) {
        cardList_.clear();
        return;
    }
    // What each slot holds, from the track or bus, the strip and its parameters.
    const auto state = session_.state();
    bool isTrack = false;
    std::vector<SlotView> slots;
    size_t first = 0;  // audio tracks have no instrument card
    for (const auto& t : state.tracks)
        if (t.id == strip_) {
            isTrack = true;
            if (!t.holdsType("midi") && !t.slots.empty() && t.slots[0].spec.empty()) first = 1;
            for (const auto& sl : t.slots) {
                SlotView v;
                if (!sl.spec.empty()) v.name = sl.loadedName.empty() ? juce::String(sl.spec.name) : juce::String(sl.loadedName);
                if (sl.loading) v.name = "Loading " + juce::String(sl.spec.name) + "...";
                v.error = sl.error;
                if (sl.bypassedForCpu) v.error = "Bypassed: too slow for real time";
                slots.push_back(v);
            }
        }
    if (!isTrack)
        for (const auto& b : session_.buses())
            if (b.id == strip_)
                for (const auto& sl : b.slots) {
                    SlotView v;
                    if (!sl.kind.empty()) v.name = sl.loadedName.empty() ? juce::String(sl.name) : juce::String(sl.loadedName);
                    v.error = sl.error;
                    slots.push_back(v);
                }
    StripInfo info;
    session_.stripInfo(strip_, info);
    juce::String sig = juce::String(strip_) + (isTrack ? "|t" : "|b") + (locked_ ? "|locked" : "") + "|" + juce::String(static_cast<int>(first));
    for (size_t i = 0; i < slots.size(); ++i) {
        auto& v = slots[i];
        if (i < info.slotBypass.size()) v.bypass = info.slotBypass[i];
        if (i < info.slotMix.size()) v.mix = info.slotMix[i];
        if (v.name.isNotEmpty()) v.params = session_.parameters(strip_, static_cast<int>(i));
        sig << "|" << v.name;
        for (const auto& p : v.params) sig << "," << p.info.id;
    }
    if (sig != signature_) {
        signature_ = sig;
        cardList_.clear();
        for (size_t i = first; i < slots.size(); ++i) {
            auto c = std::make_unique<Card>(*this, strip_, static_cast<int>(i), isTrack, slots[i]);
            cards_.addAndMakeVisible(*c);
            cardList_.push_back(std::move(c));
        }
        resized();
    }
    for (size_t i = 0; i < cardList_.size() && i + first < slots.size(); ++i) cardList_[i]->update(slots[i + first]);
}

}  // namespace signalbox::app
