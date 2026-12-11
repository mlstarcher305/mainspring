// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "DeviceView.h"

#include <algorithm>
#include <cmath>

#include <nlohmann/json.hpp>

#include "Icons.h"
#include "RackPanel.h"
#include "Theme.h"
#include "Widgets.h"

namespace signalbox::app {

namespace {

const Theme& T() { return Theme::current(); }

constexpr int kTopBar = 30;
constexpr int kCardHeader = 28;
constexpr int kKnobW = 68, kKnobH = 66, kLabelH = 15;
constexpr int kFoldedW = 36;
constexpr int kMaxParams = 512;
constexpr int kMaxKeys = 8;        // key knobs on a compact card
constexpr int kFilterAbove = 16;   // full view gets a filter box past this many
constexpr int kStackedRackH = 240; // an open rack's chains and devices, stacked in a rail

struct SlotView {
    juce::String name;  // what is loaded, or empty
    std::string kind;   // the slot's kind: "plugin", "faust", "builtin", ...
    juce::String error;
    bool bypass = false;
    float mix = 1.0f;
    std::vector<ParameterValueInfo> params;
};

// Parameters that are rarely worth a knob on a compact card: meters, editor
// pages and buttons that plugins expose as parameters.
bool looksInternal(const juce::String& name) {
    const auto n = name.toLowerCase().trim();
    for (const char* exact : {"back", "forward", "clip", "clip left", "clip right", "next", "prev", "previous"})
        if (n == exact) return true;
    for (const char* part : {"vu", "meter", "popup", "rightclick", "right click", "bypass", "a/b", "copy", "program",
                             "preset", "undo", "redo", "learn", "zoom", "latency", "reserved", "unused", "midi cc",
                             "oversampl", "gui", "page"})
        if (n.contains(part)) return true;
    return false;
}

// Generic names ("Slot 1 Control 3", "Param 12") say nothing on a knob.
bool looksGeneric(const juce::String& name) {
    const auto n = name.toLowerCase().trim();
    const auto last = n.fromLastOccurrenceOf(" ", false, false);
    if (last.containsOnly("0123456789") && last.isNotEmpty() &&
        (n.contains("control") || n.contains("param") || n.contains("macro") || n.contains("slot")))
        return true;
    return n.isEmpty();
}

bool looksUseful(const juce::String& name) {
    const auto n = name.toLowerCase();
    for (const char* word : {"mix", "gain", "drive", "cutoff", "freq", "reso", "attack", "decay", "sustain", "release",
                             "thresh", "ratio", "time", "feedback", "tone", "level", "output", "input", "volume",
                             "amount", "depth", "rate", "size", "width", "dry", "wet", "pitch", "detune", "glide"})
        if (n.contains(word)) return true;
    return false;
}

// A first guess at a device's key knobs, until someone picks their own:
// well-known names first, then any other real-looking ones, in the order
// the device lists them.
std::vector<std::string> guessKeys(const std::vector<ParameterValueInfo>& params, size_t max = kMaxKeys) {
    std::vector<std::string> out;
    // Generic names only fill in when there are hardly any real ones.
    for (int pass = 0; pass < 3 && out.size() < max; ++pass) {
        if (pass == 2 && out.size() >= std::min<size_t>(4, max)) break;
        for (const auto& p : params) {
            if (out.size() >= max) break;
            const juce::String name(p.info.name);
            if (looksInternal(name)) continue;
            const bool take = pass == 0 ? looksUseful(name) && !looksGeneric(name)
                            : pass == 1 ? !looksGeneric(name)
                                        : true;
            if (take && std::find(out.begin(), out.end(), p.info.id) == out.end()) out.push_back(p.info.id);
        }
    }
    return out;
}

}  // namespace

std::vector<std::string> guessKeyKnobs(const std::vector<ParameterValueInfo>& params, size_t max) { return guessKeys(params, max); }

// ------------------------------------------------------------------ Card

class DeviceView::Card final : public juce::Component, public juce::DragAndDropTarget {
public:
    Card(DeviceView& view, std::string strip, int slot, bool isTrack, const SlotView& sv)
        : view_(view), strip_(std::move(strip)), slot_(slot), isTrack_(isTrack), instrument_(isTrack && slot == 0),
          empty_(sv.name.isEmpty()), plugin_(sv.kind == "plugin"), rack_(sv.kind == "rack" && !sv.name.isEmpty()) {
        name_ = sv.name;
        error_ = sv.error;
        state_ = view_.cardState(slot_, name_);
        menu_.setTooltip(empty_ ? "Load something into this slot" : "Change, clear or open this slot");
        menu_.onClick = [this] {
            if (isTrack_) view_.host_.trackSlotMenu(strip_, slot_, menu_);
            else view_.host_.busSlotMenu(strip_, slot_, menu_);
        };
        menu_.setEnabled(!view_.locked_);  // show-safe: the chain stays as it is
        addAndMakeVisible(menu_);
        if (empty_) return;

        power_.setClickingTogglesState(true);
        power_.setTooltip(instrument_ ? "Instrument on or off (off is silent)"
                                      : "On or off. Off passes the audio through untouched.");
        setRole(power_, "accent");
        power_.onClick = [this] {
            std::string error;
            if (!view_.session_.setSlotBypass(strip_, slot_, !power_.getToggleState(), error)) logError(error);
        };
        addAndMakeVisible(power_);

        fold_.setTooltip("Fold this device to a title strip, or open it again");
        fold_.onClick = [this] { setView(state_.view == "folded" ? "compact" : "folded"); };
        addAndMakeVisible(fold_);

        expand_.onClick = [this] { setView(state_.view == "full" ? "compact" : "full"); };
        addChildComponent(expand_);

        editor_.setTooltip("Open the plugin's own window (or double-click the card)");
        editor_.onClick = [this] { openEditor(); };
        addChildComponent(editor_);
        editor_.setVisible(plugin_ && isTrack_ && view_.host_.openSlotEditor != nullptr);

        filter_.setTextToShowWhenEmpty("Filter parameters", T().textDim);
        filter_.onTextChange = [this] { resized(); };
        addChildComponent(filter_);

        if (!instrument_) {
            ControlSpec mix;
            mix.id = mix.target = "mix:" + std::to_string(slot_);
            mix.label = "Dry/Wet";
            mix.min = 0.0f;
            mix.max = 1.0f;
            mix.defaultValue = 1.0f;
            addKnob(mix, {}, [this](float v) {
                std::string error;
                if (!view_.session_.setSlotMix(strip_, slot_, v, error)) logError(error);
            });
            knobs_.back().slider->textFromValueFunction = [](double v) { return juce::String(juce::roundToInt(v * 100.0)) + "% wet"; };
        }
        if (rack_) view_.session_.rack(strip_, slot_, rackSpec_);
        for (size_t i = 0; i < sv.params.size() && i < static_cast<size_t>(kMaxParams); ++i) {
            const auto& p = sv.params[i];
            if (rack_ && !rackKnob(p.info.id)) continue;  // chain and device knobs live in the rack panel
            ControlSpec c;
            c.id = c.target = "param:" + std::to_string(slot_) + ":" + p.info.id;
            c.label = p.info.name;
            if (const int m = macroIndex(p.info.id); m >= 0 && static_cast<size_t>(m) < rackSpec_.macros.size() &&
                                                      !rackSpec_.macros[static_cast<size_t>(m)].name.empty())
                c.label = rackSpec_.macros[static_cast<size_t>(m)].name;
            c.min = p.info.min;
            c.max = p.info.max > p.info.min ? p.info.max : p.info.min + 1.0f;
            c.defaultValue = p.info.defaultValue;
            const std::string pid = p.info.id;
            addKnob(c, pid, [this, pid](float v) {
                std::string error;
                if (!view_.session_.setParameter(strip_, slot_, pid, v, error)) logError(error);
            });
            knobs_.back().index = static_cast<int>(i);
        }
        if (rack_) {
            // A rack's key knobs are its macros, like the front of a hardware unit.
            if (!state_.keysChosen) {
                state_.keys.clear();
                for (const auto& k : knobs_)
                    if (macroIndex(k.paramId) >= 0) state_.keys.push_back(k.paramId);
            }
            RackPanel::Host h;
            h.session = &view_.session_;
            h.strip = strip_;
            h.slot = slot_;
            h.locked = view_.locked_;
            h.chooseDevice = view_.host_.chooseDevice;
            h.openDeviceEditor = [this](const std::string& id) {
                if (view_.host_.openRackDeviceEditor) view_.host_.openRackDeviceEditor(strip_, slot_, id);
            };
            h.log = view_.host_.log;
            h.selectedChain = &view_.selectedChains_[strip_ + ":" + std::to_string(slot_)];
            rackPanel_ = std::make_unique<RackPanel>(h, rackSpec_, view_.session_.rackErrors(strip_, slot_), sv.params);
            addChildComponent(*rackPanel_);
        } else if (!state_.keysChosen) {
            state_.keys = guessKeys(sv.params);
        }
        // A device with its own mix knob doesn't need the slot's on a compact card.
        for (const auto& p : sv.params) {
            const auto n = juce::String(p.info.name).toLowerCase().trim();
            if (n == "mix" || n.contains("dry/wet") || n.contains("wet/dry") || n == "dry wet") ownMix_ = true;
        }
        applyView();
    }

    int slot() const { return slot_; }
    bool folded() const { return !empty_ && state_.view == "folded"; }

    // The width this card needs when it is `height` tall (side by side).
    int preferredWidth(int height) const {
        if (empty_) return 110;
        if (folded()) return kFoldedW;
        const int rows = std::max(1, (height - 10 - kCardHeader - 4 - (filterShown() ? 26 : 0)) / kKnobH);
        const int n = visibleKnobCount();
        const int cols = std::max(1, (n + rows - 1) / std::max(1, rows));
        if (rackOpen()) return std::max(1, cols) * kKnobW + 14 + 8 + rackPanel_->preferredWidth(height - kCardHeader - 14);
        return std::max(n == 0 ? 190 : 210, cols * kKnobW + 14);
    }

    // The height this card needs when it is `width` wide (stacked in a rail).
    int preferredHeight(int width) const {
        if (folded()) return kCardHeader + 10;
        if (!error_.isEmpty() && knobs_.empty()) return kCardHeader + 58;
        if (empty_ || knobs_.empty()) return kCardHeader + 34;
        const int cols = std::max(1, (width - 10) / kKnobW);
        const int rows = (visibleKnobCount() + cols - 1) / cols;
        return kCardHeader + 14 + (filterShown() ? 26 : 0) + rows * kKnobH + (rackOpen() ? kStackedRackH + 6 : 0);
    }

    void update(const SlotView& sv) {
        if (empty_) return;
        power_.setToggleState(!sv.bypass, juce::dontSendNotification);
        if (bypassed_ != sv.bypass) {
            bypassed_ = sv.bypass;
            for (auto& k : knobs_) k.slider->setAlpha(bypassed_ ? 0.45f : 1.0f);
            repaint();
        }
        const auto learning = view_.session_.learning();
        size_t k = 0;
        if (!instrument_ && k < knobs_.size()) setValue(knobs_[k++], sv.mix, learning);
        for (; k < knobs_.size(); ++k)
            if (knobs_[k].index >= 0 && static_cast<size_t>(knobs_[k].index) < sv.params.size())
                setValue(knobs_[k], sv.params[static_cast<size_t>(knobs_[k].index)].value, learning);
        if (rackPanel_ && rackPanel_->isVisible()) {
            rackPanel_->update(sv.params, learning);
            // Picking another chain changes how wide the card needs to be.
            const int w = preferredWidth(getHeight());
            if (!view_.stacked_ && w != lastWidth_) {
                lastWidth_ = w;
                view_.resized();
            }
        }
        if (error_ != sv.error) {
            error_ = sv.error;
            resized();
        }
    }

    void paint(juce::Graphics& g) override {
        const auto& t = T();
        auto r = getLocalBounds().reduced(3).toFloat();
        g.setColour(dragOver_ ? t.selection : t.panel);
        g.fillRoundedRectangle(r, t.radius);
        g.setColour(dragOver_ ? t.accent : t.border);
        g.drawRoundedRectangle(r, t.radius, dragOver_ ? 2.0f : t.borderWidth);
        const juce::String slotName = instrument_ ? "Instrument" : "Slot " + juce::String(isTrack_ ? slot_ : slot_ + 1);
        if (folded()) {
            // A title strip: the name runs up the strip, under the buttons.
            auto strip = getLocalBounds().reduced(5);
            g.setColour(instrument_ ? t.header : t.panelAlt);
            g.fillRoundedRectangle(strip.toFloat(), t.radius);
            auto textArea = strip.withTrimmedTop(54).withTrimmedBottom(6);
            g.setColour(bypassed_ ? t.textDim : t.text);
            g.setFont(t.font(t.fontSize - 1.0f, true));
            juce::Graphics::ScopedSaveState save(g);
            g.addTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi,
                                                           static_cast<float>(textArea.getCentreX()),
                                                           static_cast<float>(textArea.getCentreY())));
            const auto turned = juce::Rectangle<int>(textArea.getHeight(), textArea.getWidth()).withCentre(textArea.getCentre());
            g.drawText(name_, turned, juce::Justification::centredRight, true);
            return;
        }
        auto h = header_.toFloat();
        g.setColour(instrument_ ? t.header : t.panelAlt);
        g.fillRoundedRectangle(h, t.radius);
        g.setColour(empty_ ? t.textDim : bypassed_ ? t.textDim : t.text);
        g.setFont(t.font(t.fontSize - 1.0f, !empty_));
        g.drawText(empty_ ? slotName : name_, titleArea_, juce::Justification::centredLeft, true);
        if (!error_.isEmpty()) {
            g.setColour(t.error);
            g.setFont(t.font(t.smallFontSize));
            g.drawFittedText(error_, getLocalBounds().reduced(10).withTrimmedTop(kCardHeader + 4), juce::Justification::topLeft, 4);
        } else if (empty_) {
            g.setColour(t.textDim);
            g.setFont(t.font(t.smallFontSize));
            g.drawFittedText(instrument_ ? "No instrument" : "Empty", getLocalBounds().withTrimmedTop(kCardHeader),
                             juce::Justification::centred, 2);
        } else if (!rack_ && (knobs_.empty() || (visibleKnobCount() == 0 && !filterShown()))) {
            g.setColour(t.textDim);
            g.setFont(t.font(t.smallFontSize));
            g.drawFittedText(plugin_ ? "No parameters. Double-click to open its window." : "No parameters",
                             getLocalBounds().reduced(10).withTrimmedTop(kCardHeader), juce::Justification::centred, 3);
        }
        // Knob labels: one line each, cut with "..." (the tooltip has the whole name).
        g.setFont(t.font(std::max(9.0f, t.smallFontSize - 1.0f)));
        for (const auto& k : knobs_) {
            if (!k.slider->isVisible()) continue;
            g.setColour(bypassed_ ? t.textDim.withAlpha(0.6f) : t.textDim);
            g.drawText(juce::String(k.spec.label), k.labelArea.reduced(3, 0), juce::Justification::centredTop, true);
        }
    }

    void resized() override {
        auto r = getLocalBounds().reduced(5);
        if (folded()) {
            auto col = r.reduced(1, 3);
            fold_.setBounds(col.removeFromTop(22));
            col.removeFromTop(2);
            power_.setBounds(col.removeFromTop(22));
            for (auto& k : knobs_) k.slider->setVisible(false);
            menu_.setVisible(false);
            expand_.setVisible(false);
            editor_.setVisible(false);
            filter_.setVisible(false);
            if (rackPanel_) rackPanel_->setVisible(false);
            return;
        }
        header_ = r.removeFromTop(kCardHeader);
        auto hb = header_.reduced(3, 3);
        menu_.setVisible(true);
        menu_.setBounds(hb.removeFromRight(22));
        if (!empty_) {
            fold_.setBounds(hb.removeFromLeft(20));
            hb.removeFromLeft(2);
            power_.setBounds(hb.removeFromLeft(22));
            hb.removeFromLeft(4);
            hb.removeFromRight(2);
            const bool canExpand = rack_ || state_.view == "full" || hiddenInCompact() > 0;
            expand_.setVisible(canExpand);
            if (canExpand) expand_.setBounds(hb.removeFromRight(22));
            if (editor_.isVisible() || (plugin_ && isTrack_ && view_.host_.openSlotEditor)) {
                editor_.setVisible(true);
                hb.removeFromRight(2);
                editor_.setBounds(hb.removeFromRight(22));
            }
        }
        titleArea_ = hb.withTrimmedLeft(empty_ ? 5 : 0);
        r.removeFromTop(4);
        if (error_.isNotEmpty()) r.removeFromTop(36);  // room for the error text
        filter_.setVisible(filterShown());
        if (filterShown()) {
            filter_.setBounds(r.removeFromTop(22).reduced(2, 0));
            r.removeFromTop(4);
        }
        // An open rack: its chains and devices beside the macros (below them in a rail).
        if (rackPanel_) {
            rackPanel_->setVisible(rackOpen());
            if (rackOpen()) {
                if (view_.stacked_) {
                    rackPanel_->setBounds(r.removeFromBottom(kStackedRackH));
                    r.removeFromBottom(6);
                } else {
                    const int rows = std::max(1, r.getHeight() / kKnobH);
                    const int cols = std::max(1, (visibleKnobCount() + rows - 1) / rows);
                    auto right = r.withTrimmedLeft(cols * kKnobW + 8);
                    r = r.withWidth(cols * kKnobW + 4);
                    rackPanel_->setBounds(right);
                }
            }
        }
        // Side by side (in the bottom dock) the knobs fill columns top to
        // bottom; stacked in a rail they fill rows left to right.
        const int rows = std::max(1, r.getHeight() / kKnobH);
        const int cols = std::max(1, r.getWidth() / kKnobW);
        int n = 0;
        for (size_t i = 0; i < knobs_.size(); ++i) {
            auto& k = knobs_[i];
            const bool show = knobShown(k);
            k.slider->setVisible(show);
            if (!show) continue;
            const int col = view_.stacked_ ? n % cols : n / rows, row = view_.stacked_ ? n / cols : n % rows;
            ++n;
            auto cell = juce::Rectangle<int>(r.getX() + col * kKnobW, r.getY() + row * kKnobH, kKnobW, kKnobH);
            k.labelArea = cell.removeFromBottom(kLabelH);
            k.slider->setBounds(cell.reduced(8, 2));
        }
        repaint();
    }

    // Double-click: a plugin opens its own window; anything else, or a
    // folded card, switches view.
    void mouseDoubleClick(const juce::MouseEvent&) override {
        if (empty_) return;
        if (folded()) setView("compact");
        else if (plugin_ && isTrack_ && view_.host_.openSlotEditor) openEditor();
        else if (rack_ || hiddenInCompact() > 0 || state_.view == "full") setView(state_.view == "full" ? "compact" : "full");
    }

    // Dragging a card by its header moves it in the chain.
    void mouseDrag(const juce::MouseEvent& e) override {
        if (empty_ || instrument_ || view_.locked_) return;
        if (!folded() && !header_.contains(e.getMouseDownPosition())) return;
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
        std::string paramId;  // empty for the wet/dry knob
        int index = -1;       // in the slot's parameter list
        std::unique_ptr<ControlSlider> slider;
        juce::Rectangle<int> labelArea;
    };

    bool filterShown() const {
        return !rack_ && state_.view == "full" && static_cast<int>(knobs_.size()) > kFilterAbove;
    }

    bool rackOpen() const { return rackPanel_ != nullptr && state_.view == "full"; }

    // "macro3" -> 2; anything else -> -1.
    static int macroIndex(const std::string& id) {
        if (id.rfind("macro", 0) != 0 || id.size() <= 5) return -1;
        for (size_t i = 5; i < id.size(); ++i)
            if (id[i] < '0' || id[i] > '9') return -1;
        return std::stoi(id.substr(5)) - 1;
    }

    // Knobs on a rack's own card: its macros, and the chain selector when a chain uses it.
    bool rackKnob(const std::string& id) const {
        if (macroIndex(id) >= 0) return true;
        if (id != "select") return false;
        for (const auto& c : rackSpec_.chains)
            if (c.selectLo != 0 || c.selectHi != 127) return true;
        return false;
    }

    bool isKey(const Knob& k) const {
        if (k.paramId.empty()) return !ownMix_;  // the slot's dry/wet, unless the device has its own
        return std::find(state_.keys.begin(), state_.keys.end(), k.paramId) != state_.keys.end();
    }

    bool knobShown(const Knob& k) const {
        if (folded()) return false;
        if (state_.view != "full") return isKey(k);
        if (rack_) return true;
        const auto f = filter_.getText().trim();
        return f.isEmpty() || juce::String(k.spec.label).containsIgnoreCase(f);
    }

    int visibleKnobCount() const {
        int n = 0;
        for (const auto& k : knobs_) n += knobShown(k) ? 1 : 0;
        return n;
    }

    int hiddenInCompact() const {
        int n = 0;
        for (const auto& k : knobs_) n += isKey(k) ? 0 : 1;
        return n;
    }

    void applyView() {
        const bool full = state_.view == "full";
        expand_.setIcon(full ? "collapse" : "expand");
        expand_.setTooltip(full ? "Show only the key knobs" : "Show all " + juce::String(knobs_.size()) + " controls");
        fold_.setIcon(folded() ? "unfold" : "fold");
    }

    void setView(const std::string& v) {
        if (v == state_.view) return;
        state_.view = v;
        if (v != "full") filter_.clear();
        view_.setCardState(slot_, name_, state_);
        applyView();
        view_.resized();
        resized();
    }

    void openEditor() {
        if (view_.host_.openSlotEditor) view_.host_.openSlotEditor(strip_, slot_);
    }

    void addKnob(const ControlSpec& spec, std::string paramId, std::function<void(float)> set) {
        Knob k;
        k.spec = spec;
        k.paramId = std::move(paramId);
        k.slider = std::make_unique<ControlSlider>();
        k.slider->configure(spec, false);
        auto* s = k.slider.get();
        s->onValueChange = [this, s, set] {
            if (!updating_) set(static_cast<float>(s->getValue()));
        };
        const std::string target = spec.target;
        s->onMenu = [this, target] { showKnobMenu(target); };
        addChildComponent(*k.slider);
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

    // Right-click on a knob: key knob, mix strip, MIDI learn, reset.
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
        if (!knob->paramId.empty())
            m.addItem(5, isKey(*knob) ? "Hide when collapsed" : "Show when collapsed", true);
        m.addItem(1, learned.empty() ? juce::String("MIDI learn") : "MIDI learn again (now " + juce::String(learned) + ")", open);
        if (!learned.empty()) m.addItem(2, "Forget MIDI (" + juce::String(learned) + ")", open);
        m.addItem(3, pinned ? "Take off the mix strip" : "Put on the mix strip", open);
        m.addSeparator();
        m.addItem(4, "Reset to " + formatControl(knob->spec, knob->spec.defaultValue));
        auto handle = [safe = juce::Component::SafePointer<Card>(this), target, pinned, paramId = knob->paramId,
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
            } else if (r == 5) {
                safe->toggleKey(paramId);
            }
            if (!error.empty()) safe->log(juce::String(error));
        };
        // A macro's menu adds rename and its mappings (the rack panel owns those).
        if (const int mi = macroIndex(knob->paramId); rack_ && mi >= 0 && rackPanel_) {
            constexpr int kBase = 100;
            rackPanel_->macroMenu(
                mi,
                [m](juce::PopupMenu& into) {
                    for (juce::PopupMenu::MenuItemIterator it(m); it.next();) {
                        auto item = it.getItem();
                        if (item.isSectionHeader) continue;
                        if (item.itemID > 0) item.itemID += kBase;
                        into.addItem(item);
                    }
                },
                [handle](int r) { handle(r - kBase); });
            return;
        }
        m.showMenuAsync(juce::PopupMenu::Options(), handle);
    }

    void toggleKey(const std::string& paramId) {
        auto& keys = state_.keys;
        if (auto it = std::find(keys.begin(), keys.end(), paramId); it != keys.end()) keys.erase(it);
        else keys.push_back(paramId);
        state_.keysChosen = true;
        view_.setCardState(slot_, name_, state_);
        applyView();
        view_.resized();
        resized();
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
    bool isTrack_, instrument_, empty_, plugin_, rack_;
    bool bypassed_ = false, dragOver_ = false, updating_ = false, ownMix_ = false;
    juce::String name_, error_;
    CardState state_;
    IconButton power_{"power", "On or off"};
    IconButton fold_{"fold", "Fold"};
    IconButton expand_{"expand", "Show all controls"};
    IconButton editor_{"window", "Open the plugin window"};
    IconButton menu_{"dots", "More"};
    juce::TextEditor filter_;
    std::vector<Knob> knobs_;
    juce::Rectangle<int> header_, titleArea_;
    RackSpec rackSpec_;
    std::unique_ptr<RackPanel> rackPanel_;
    int lastWidth_ = 0;
};

// ------------------------------------------------------------------ DeviceView

namespace {
const char* const kWideHint = "Signal flows left to right. Double-click a device to open it; drag it by its name to "
                              "move it; right-click a knob to make it a key knob, MIDI-learn it or put it on the mix strip.";
}  // namespace

DeviceView::CardState DeviceView::cardState(int slot, const juce::String& name) const {
    CardState out;
    const auto ui = nlohmann::json::parse(session_.uiJson(), nullptr, false);
    if (!ui.is_object() || !ui.contains("devices") || !ui["devices"].is_object()) return out;
    const auto& strips = ui["devices"];
    if (!strips.contains(strip_) || !strips[strip_].is_object()) return out;
    const auto key = std::to_string(slot);
    if (!strips[strip_].contains(key)) return out;
    const auto& c = strips[strip_][key];
    if (!c.is_object() || c.value("name", std::string()) != name.toStdString()) return out;  // something else loaded since
    const auto v = c.value("view", std::string("compact"));
    if (v == "full" || v == "folded" || v == "compact") out.view = v;
    if (c.contains("keys") && c["keys"].is_array()) {
        out.keysChosen = true;
        for (const auto& k : c["keys"])
            if (k.is_string()) out.keys.push_back(k.get<std::string>());
    }
    return out;
}

void DeviceView::setCardState(int slot, const juce::String& name, const CardState& state) {
    auto ui = nlohmann::json::parse(session_.uiJson(), nullptr, false);
    if (!ui.is_object()) ui = nlohmann::json::object();
    if (!ui.contains("devices") || !ui["devices"].is_object()) ui["devices"] = nlohmann::json::object();
    auto& strip = ui["devices"][strip_];
    if (!strip.is_object()) strip = nlohmann::json::object();
    nlohmann::json c = {{"name", name.toStdString()}, {"view", state.view}};
    if (state.keysChosen) c["keys"] = state.keys;
    strip[std::to_string(slot)] = c;
    session_.setUiJson(ui.dump());
}

DeviceView::DeviceView(Session& session, Host host) : session_(session), host_(std::move(host)) {
    stripBox_.setTooltip("Whose devices to show");
    stripBox_.onChange = [this] {
        const int i = stripBox_.getSelectedId() - 1;
        if (i >= 0 && i < static_cast<int>(stripIds_.size())) showStrip(stripIds_[static_cast<size_t>(i)]);
    };
    hint_.setText(kWideHint, juce::dontSendNotification);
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
                               : juce::String(kWideHint),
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
    const int h = std::max(120, r.getHeight() - viewport_.getScrollBarThickness());
    int x = 4;
    for (auto& c : cardList_) {
        const int w = c->preferredWidth(h);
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
                v.kind = sl.spec.kind;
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
                    v.kind = sl.kind;
                    v.error = sl.error;
                    slots.push_back(v);
                }
    StripInfo info;
    session_.stripInfo(strip_, info);
    juce::String sig = juce::String(strip_) + (isTrack ? "|t" : "|b") + (locked_ ? "|locked" : "") + "|" + juce::String(static_cast<int>(first));
    // The saved card views too, so opening a project (or undo) that only
    // changes those rebuilds the cards.
    if (const auto ui = nlohmann::json::parse(session_.uiJson(), nullptr, false);
        ui.is_object() && ui.contains("devices") && ui["devices"].is_object() && ui["devices"].contains(strip_))
        sig << "|" << juce::String(ui["devices"][strip_].dump());
    for (size_t i = 0; i < slots.size(); ++i) {
        auto& v = slots[i];
        if (i < info.slotBypass.size()) v.bypass = info.slotBypass[i];
        if (i < info.slotMix.size()) v.mix = info.slotMix[i];
        if (v.name.isNotEmpty()) v.params = session_.parameters(strip_, static_cast<int>(i));
        sig << "|" << v.name << ":" << juce::String(v.kind);
        if (v.kind == "rack") {
            RackSpec rs;
            if (session_.rack(strip_, static_cast<int>(i), rs)) sig << ":" << juce::String(rs.toJson());
            for (const auto& [id, e] : session_.rackErrors(strip_, static_cast<int>(i))) sig << ":" << juce::String(id + e);
        }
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
