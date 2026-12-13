// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "DeviceView.h"

#include <algorithm>
#include <cmath>

#include <nlohmann/json.hpp>

#include "Icons.h"
#include "LibraryStore.h"
#include "ModulationPanel.h"
#include "RackPanel.h"
#include "signalbox/Engine.h"
#include "signalbox/Rack.h"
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
    juce::String about; // what it is, in a sentence: the tip on the card's title
    std::string path;   // a sound module's file
    juce::String preset; // the preset its parameters sit on, or empty
    juce::String error;
    bool bypass = false;
    float mix = 1.0f;
    bool takesKey = false;  // listens to a sidechain key
    std::string key;        // the track it listens to, "" for none
    std::vector<ParameterValueInfo> params;
    std::vector<ReadoutValueInfo> readouts;  // meters and positions the device shows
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

class DeviceView::Card final : public DeviceView::Tile, public juce::DragAndDropTarget, public juce::TooltipClient {
public:
    // Over the title: what the device is. Anywhere else on the card: what the panel says about cards.
    juce::String getTooltip() override {
        if (!presetArea_.isEmpty() && presetArea_.contains(getMouseXYRelative())) return "The preset this sound is on. Click for the others.";
        if (!previousArea_.isEmpty() && previousArea_.contains(getMouseXYRelative())) return "Previous preset";
        if (!nextArea_.isEmpty() && nextArea_.contains(getMouseXYRelative())) return "Next preset";
        if (about_.isNotEmpty() && !folded() && header_.contains(getMouseXYRelative())) return about_;
        return view_.cards_.getTooltip();
    }

    Card(DeviceView& view, std::string strip, int slot, bool isTrack, const SlotView& sv)
        : view_(view), strip_(std::move(strip)), slot_(slot), isTrack_(isTrack), instrument_(isTrack && slot == 0),
          empty_(sv.name.isEmpty()), plugin_(sv.kind == "plugin"), rack_(sv.kind == "rack" && !sv.name.isEmpty()) {
        // Devices with their own window: plugins, and the Drum Machine's pads and steps.
        windowed_ = (plugin_ || sv.kind == "drums") && isTrack_;
        name_ = sv.name;
        about_ = sv.about;
        preset_ = sv.preset;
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

        editor_.setTooltip(plugin_ ? "Open the plugin's own window (or double-click the card)"
                                   : "Open the pads and step sequencer (or double-click the card)");
        editor_.onClick = [this] { openEditor(); };
        addChildComponent(editor_);
        editor_.setVisible(windowed_ && view_.host_.openSlotEditor != nullptr);

        // Sidechain: which track this device listens to.
        takesKey_ = sv.takesKey && !instrument_;
        setRole(key_, "accent");
        key_.onClick = [this] { keyMenu(); };
        addChildComponent(key_);
        key_.setVisible(takesKey_);
        key_.setEnabled(!view_.locked_);
        showKey(sv.key);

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
            knobs_.back().slider->valueFromTextFunction = [](const juce::String& t) {
                return t.retainCharacters("0123456789.").getDoubleValue() / 100.0;
            };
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
            c.rangeFrom(p.info);
            const std::string pid = p.info.id;
            addKnob(c, pid, [this, pid](float v) {
                std::string error;
                if (!view_.session_.setParameter(strip_, slot_, pid, v, error)) logError(error);
            });
            knobs_.back().index = static_cast<int>(i);
            {
                // The device's own words for a value when it has them (a plugin's
                // "-6.0 dB"), else the number with its unit.
                auto* slider = knobs_.back().slider.get();
                const auto plain = slider->textFromValueFunction;
                slider->textFromValueFunction = [this, info = p.info, plain](double v) {
                    const std::string own = view_.session_.parameterText(strip_, slot_, info.id, static_cast<float>(v));
                    if (!own.empty()) return juce::String(own);
                    return info.unit.empty() ? plain(v) : formatParameter(info, v);
                };
            }
            if (!p.info.choices.empty() && !rack_) {
                auto& k = knobs_.back();
                k.box = std::make_unique<juce::ComboBox>();
                for (size_t n = 0; n < p.info.choices.size(); ++n) k.box->addItem(juce::String(p.info.choices[n]), static_cast<int>(n) + 1);
                auto* box = k.box.get();
                box->onChange = [this, box, pid] {
                    if (updating_) return;
                    std::string error;
                    if (!view_.session_.setParameter(strip_, slot_, pid, static_cast<float>(box->getSelectedId() - 1), error)) logError(error);
                };
                box->setTooltip(juce::String(p.info.name) + ". Right-click for MIDI learn.");
                box->addMouseListener(this, true);
                addChildComponent(*k.box);
            }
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
            const std::string key = strip_ + ":" + std::to_string(slot_);
            h.selectedChain = &view_.selectedChains_[key];
            h.selectedMod = &view_.selectedMods_[key];
            if (!view_.showMods_.count(key)) view_.showMods_[key] = state_.rackMods;
            h.showMods = &view_.showMods_[key];
            h.onShowMods = [this](bool on) {
                state_.rackMods = on;
                view_.setCardState(slot_, name_, state_);
            };
            h.modulatorNow = [this](int i) {
                auto* r = dynamic_cast<Rack*>(view_.session_.stripSlotProcessor(strip_, slot_));
                return r ? r->modulatorNow(i) : 0.0f;
            };
            h.macroNow = [this](int i) {
                auto* r = dynamic_cast<Rack*>(view_.session_.stripSlotProcessor(strip_, slot_));
                return r ? r->macroNow(i) : 0.0f;
            };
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
        for (const auto& r : sv.readouts) meters_.push_back({r.info, r.value, {}, {}});
        applyView();
    }

    int slot() const { return slot_; }
    bool folded() const { return !empty_ && state_.view == "folded"; }

    // The width this card needs when it is `height` tall (side by side).
    int preferredWidth(int height) const override {
        if (empty_) return 110;
        if (folded()) return kFoldedW;
        const int rows = std::max(1, (height - 10 - kCardHeader - 4 - (filterShown() ? 26 : 0)) / kKnobH);
        const int n = cellCount();
        const int cols = std::max(1, (n + rows - 1) / std::max(1, rows));
        if (rackOpen()) return std::max(1, cols) * kKnobW + 14 + 8 + rackPanel_->preferredWidth(height - kCardHeader - 14);
        return std::max(n == 0 ? 190 : 210, cols * kKnobW + 14);
    }

    // The height this card needs when it is `width` wide (stacked in a rail).
    int preferredHeight(int width) const override {
        if (folded()) return kCardHeader + 10;
        if (!error_.isEmpty() && knobs_.empty()) return kCardHeader + 58;
        if (empty_ || knobs_.empty()) return kCardHeader + 34;
        const int cols = std::max(1, (width - 10) / kKnobW);
        const int rows = (cellCount() + cols - 1) / cols;
        return kCardHeader + 14 + (filterShown() ? 26 : 0) + rows * kKnobH + (rackOpen() ? kStackedRackH + 6 : 0);
    }

    void update(const SlotView& sv) {
        if (empty_) return;
        if (preset_ != sv.preset) {
            preset_ = sv.preset;
            repaint();
        }
        power_.setToggleState(!sv.bypass, juce::dontSendNotification);
        if (takesKey_ && sv.key != keySource_) showKey(sv.key);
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
        for (size_t i = 0; i < meters_.size() && i < sv.readouts.size(); ++i) {
            auto& m = meters_[i];
            const float v = sv.readouts[i].value;
            const float span = std::max(1e-6f, std::abs(m.info.max - m.info.min));
            if (std::abs(v - m.value) > span * 2e-3f) {
                m.value = v;
                repaint(m.area.getUnion(m.labelArea));
            }
        }
        if (rack_ && !rackSpec_.modulators.empty()) {
            // Where each modulated macro is now, drawn under its knob.
            auto* r = dynamic_cast<Rack*>(view_.session_.stripSlotProcessor(strip_, slot_));
            bool changed = false;
            for (auto& k : knobs_) {
                const int m = macroIndex(k.paramId);
                if (m < 0 || !modulated(m)) continue;
                const float now = r ? r->macroNow(m) : -1.0f;
                if (std::abs(now - k.modNow) > 2e-3f) {
                    k.modNow = now;
                    changed = true;
                }
            }
            if (changed) repaint();
        }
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
        const bool replacing = dragOver_ && dropZone_ == 0;
        const bool selected = view_.isSelected(key());
        g.setColour(replacing ? t.selection : t.panel);
        g.fillRoundedRectangle(r, t.radius);
        g.setColour(replacing || selected ? t.accent : t.border);
        g.drawRoundedRectangle(r, t.radius, replacing || selected ? 2.0f : t.borderWidth);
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
        // The preset the sound is on, quieter, after the name where there is room for it.
        presetArea_ = previousArea_ = nextArea_ = {};
        if (!empty_ && preset_.isNotEmpty()) {
            const int used = juce::GlyphArrangement::getStringWidthInt(g.getCurrentFont(), name_) + 8;
            if (titleArea_.getWidth() - used > 30) {
                g.setColour(t.textDim);
                g.setFont(t.font(t.fontSize - 2.0f));
                const auto area = titleArea_.withTrimmedLeft(used);
                g.drawText(preset_, area, juce::Justification::centredLeft, true);
                // Where a click opens the presets: the name as far as it is written.
                presetArea_ = area.withWidth(juce::jmin(area.getWidth(), juce::GlyphArrangement::getStringWidthInt(g.getCurrentFont(), preset_) + 4));
                // After it, where there is room, two arrows that step to the preset before and after.
                if (view_.host_.stepPreset && area.getWidth() - presetArea_.getWidth() >= 34) {
                    previousArea_ = juce::Rectangle<int>(presetArea_.getRight() + 4, area.getY(), 14, area.getHeight());
                    nextArea_ = previousArea_.translated(15, 0);
                    g.setFont(t.font(t.fontSize));
                    g.drawText(juce::String::fromUTF8("\xe2\x80\xb9"), previousArea_, juce::Justification::centred, false);
                    g.drawText(juce::String::fromUTF8("\xe2\x80\xba"), nextArea_, juce::Justification::centred, false);
                }
            }
        }
        if (!error_.isEmpty()) {
            g.setColour(t.error);
            g.setFont(t.font(t.smallFontSize));
            g.drawFittedText(error_, getLocalBounds().reduced(10).withTrimmedTop(kCardHeader + 4), juce::Justification::topLeft, 4);
        } else if (empty_) {
            g.setColour(t.textDim);
            g.setFont(t.font(t.smallFontSize));
            g.drawFittedText(instrument_ ? "No instrument" : "Empty", getLocalBounds().withTrimmedTop(kCardHeader),
                             juce::Justification::centred, 2);
        } else if (!rack_ && meters_.empty() && (knobs_.empty() || (visibleKnobCount() == 0 && !filterShown()))) {
            g.setColour(t.textDim);
            g.setFont(t.font(t.smallFontSize));
            g.drawFittedText("No parameters",
                             getLocalBounds().reduced(10).withTrimmedTop(kCardHeader), juce::Justification::centred, 3);
        }
        // Knob labels: one line each, cut with "..." (the tooltip has the whole name).
        g.setFont(t.font(std::max(9.0f, t.smallFontSize - 1.0f)));
        for (const auto& k : knobs_) {
            if (!k.slider->isVisible() && !(k.box && k.box->isVisible())) continue;
            g.setColour(bypassed_ ? t.textDim.withAlpha(0.6f) : t.textDim);
            g.drawText(juce::String(k.spec.label), k.labelArea.reduced(3, 0), juce::Justification::centredTop, true);
            if (k.modNow >= 0.0f) {
                // A modulated macro: a thin bar under the knob shows where it is now.
                auto bar = k.slider->getBounds().toFloat().removeFromBottom(3.0f).reduced(8.0f, 0.0f).translated(0.0f, 2.0f);
                g.setColour(t.window);
                g.fillRoundedRectangle(bar, 1.5f);
                g.setColour(t.accent.withAlpha(0.9f));
                g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * std::clamp(k.modNow, 0.0f, 1.0f)), 1.5f);
            }
        }
        // Readouts: a bar with what it reads now above it, the name below.
        for (const auto& m : meters_) {
            if (m.area.isEmpty()) continue;
            const float span = m.info.max - m.info.min;
            const float at = span != 0.0f ? std::clamp((m.value - m.info.min) / span, 0.0f, 1.0f) : 0.0f;
            if (!m.info.names.empty()) {
                // One of a list of things (a tuner's note): the text, large, and no bar.
                g.setColour(bypassed_ ? t.textDim : t.text);
                const auto text = readoutText(m);
                g.setFont(text.length() <= 3 ? t.font(t.fontSize + 5.0f, true) : t.font(t.smallFontSize));
                g.drawFittedText(text, m.area.reduced(2, 0), juce::Justification::centred, 2);
            } else {
                // A meter that tops out at zero (gain reduction) grows from the right; one
                // that runs the same way either side of zero (cents) grows from the middle.
                const bool fromRight = m.info.max == 0.0f && m.info.min < 0.0f;
                const bool fromMiddle = m.info.min < 0.0f && m.info.min == -m.info.max;
                auto cell = m.area.toFloat();
                auto bar = cell.withSizeKeepingCentre(cell.getWidth() - 12.0f, 6.0f).translated(0.0f, 8.0f);
                g.setColour(t.window);
                g.fillRoundedRectangle(bar, 3.0f);
                g.setColour((bypassed_ ? t.textDim : t.accent).withAlpha(0.9f));
                if (fromRight) {
                    g.fillRoundedRectangle(bar.withTrimmedLeft(bar.getWidth() * at), 3.0f);
                } else if (fromMiddle) {
                    const float mid = bar.getCentreX(), to = bar.getX() + bar.getWidth() * at;
                    g.fillRoundedRectangle(bar.withX(std::min(mid, to) - 1.0f).withWidth(std::abs(to - mid) + 2.0f), 2.0f);
                } else {
                    g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * at), 3.0f);
                }
                g.setColour(bypassed_ ? t.textDim : t.text);
                g.setFont(t.font(t.smallFontSize));
                g.drawText(readoutText(m), m.area.withTrimmedBottom(m.area.getHeight() / 2 + 2), juce::Justification::centredBottom, false);
            }
            g.setColour(bypassed_ ? t.textDim.withAlpha(0.6f) : t.textDim);
            g.setFont(t.font(std::max(9.0f, t.smallFontSize - 1.0f)));
            g.drawText(juce::String(m.info.name), m.labelArea.reduced(3, 0), juce::Justification::centredTop, true);
        }
    }

    void resized() override {
        auto r = getLocalBounds().reduced(5);
        if (folded()) {
            auto col = r.reduced(1, 3);
            fold_.setBounds(col.removeFromTop(22));
            col.removeFromTop(2);
            power_.setBounds(col.removeFromTop(22));
            for (auto& k : knobs_) {
                k.slider->setVisible(false);
                if (k.box) k.box->setVisible(false);
            }
            menu_.setVisible(false);
            expand_.setVisible(false);
            editor_.setVisible(false);
            key_.setVisible(false);
            filter_.setVisible(false);
            if (rackPanel_) rackPanel_->setVisible(false);
            for (auto& m : meters_) m.area = m.labelArea = {};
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
            if (editor_.isVisible() || (windowed_ && view_.host_.openSlotEditor)) {
                editor_.setVisible(true);
                hb.removeFromRight(2);
                editor_.setBounds(hb.removeFromRight(22));
            }
            key_.setVisible(takesKey_);
            if (takesKey_) {
                hb.removeFromRight(2);
                key_.setBounds(hb.removeFromRight(22));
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
                    const int cols = std::max(1, (cellCount() + rows - 1) / rows);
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
            k.slider->setVisible(show && !k.box);
            if (k.box) k.box->setVisible(show);
            if (!show) continue;
            const int col = view_.stacked_ ? n % cols : n / rows, row = view_.stacked_ ? n / cols : n % rows;
            ++n;
            auto cell = juce::Rectangle<int>(r.getX() + col * kKnobW, r.getY() + row * kKnobH, kKnobW, kKnobH);
            k.labelArea = cell.removeFromBottom(kLabelH);
            k.slider->setBounds(cell.reduced(8, 2));
            if (k.box) k.box->setBounds(cell.removeFromBottom(30).withSizeKeepingCentre(kKnobW - 6, 24));
        }
        for (auto& m : meters_) {
            const int col = view_.stacked_ ? n % cols : n / rows, row = view_.stacked_ ? n / cols : n % rows;
            ++n;
            auto cell = juce::Rectangle<int>(r.getX() + col * kKnobW, r.getY() + row * kKnobH, kKnobW, kKnobH);
            m.labelArea = cell.removeFromBottom(kLabelH);
            m.area = cell;
        }
        repaint();
    }

    // Double-click: a plugin or the Drum Machine opens its own window; anything else, or a
    // folded card, switches view.
    void mouseDoubleClick(const juce::MouseEvent&) override {
        if (empty_) return;
        if (folded()) setView("compact");
        else if (windowed_ && view_.host_.openSlotEditor) openEditor();
        else if (rack_ || hiddenInCompact() > 0 || state_.view == "full") setView(state_.view == "full" ? "compact" : "full");
    }

    std::string key() const override { return empty_ ? std::string() : "s" + std::to_string(slot_); }

    // A click selects it (Shift adds a range, Cmd adds or takes away one);
    // dragging it (anywhere but a control) moves it, Alt-drag copies it.
    void mouseDown(const juce::MouseEvent& e) override {
        if (e.eventComponent != this) {
            // A drop-down of this card: right-click gives it the knob menu (MIDI learn, key knob).
            if (e.mods.isPopupMenu())
                for (const auto& k : knobs_)
                    if (k.box && (e.eventComponent == k.box.get() || k.box->isParentOf(e.eventComponent))) {
                        k.box->hidePopup();
                        showKnobMenu(k.spec.target);
                        break;
                    }
            return;
        }
        dragged_ = false;
        view_.grabKeyboardFocus();
        if (!key().empty()) view_.press(key(), e.mods);
    }
    void mouseUp(const juce::MouseEvent& e) override {
        if (e.eventComponent != this) return;
        if (!dragged_ && !key().empty()) view_.release(key(), e.mods);
        // A plain click on the preset's name opens the presets there, and one on an arrow beside it steps.
        if (dragged_ || view_.locked_ || e.mods.isPopupMenu() || e.mods.isShiftDown() || e.mods.isCommandDown() || e.mods.isAltDown()) return;
        if (view_.host_.presetMenu && presetArea_.contains(e.getPosition()))
            view_.host_.presetMenu(strip_, slot_, *this, presetArea_);
        else if (view_.host_.stepPreset && (previousArea_.contains(e.getPosition()) || nextArea_.contains(e.getPosition())))
            view_.host_.stepPreset(strip_, slot_, nextArea_.contains(e.getPosition()) ? 1 : -1);
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (e.eventComponent != this) return;
        if (empty_ || instrument_ || view_.locked_ || dragged_) return;
        if (e.getDistanceFromDragStart() < 6) return;
        dragged_ = true;
        view_.startDragging("slot:" + juce::String(slot_), this);
    }
    bool isInterestedInDragSource(const SourceDetails& d) override {
        if (view_.locked_) return false;
        if (const auto item = LibraryItem::fromDrag(d))
            return item->loadsIntoSlot() && !item->midiEffect && item->instrument == instrument_ && view_.host_.dropItem != nullptr;
        return d.description.toString().startsWith("slot:") && !instrument_ && d.sourceComponent.get() != this;
    }
    void itemDragEnter(const SourceDetails& d) override {
        dragOver_ = true;
        itemDragMove(d);
    }
    // Near a card's edges a drop goes in between (before or after this
    // device); over its middle it replaces this device (or swaps places).
    void itemDragMove(const SourceDetails& d) override {
        int zone = 0;
        if (!instrument_ && !empty_) {
            const int along = view_.stacked_ ? d.localPosition.y : d.localPosition.x;
            const int size = view_.stacked_ ? getHeight() : getWidth();
            const int edge = std::min(40, size / 4);
            if (along < edge) zone = -1;
            else if (along > size - edge) zone = 1;
        }
        if (zone != dropZone_) {
            dropZone_ = zone;
            repaint();
        }
    }
    void itemDragExit(const SourceDetails&) override {
        dragOver_ = false;
        dropZone_ = 0;
        repaint();
    }
    void itemDropped(const SourceDetails& d) override {
        const int zone = dropZone_;
        dragOver_ = false;
        dropZone_ = 0;
        repaint();
        const int at = zone < 0 ? slot_ : slot_ + 1;  // where an in-between drop goes
        if (const auto item = LibraryItem::fromDrag(d)) {
            if (zone == 0) view_.host_.dropItem(strip_, slot_, *item);
            else view_.insertItem(at, *item);
            return;
        }
        const int from = d.description.toString().fromFirstOccurrenceOf("slot:", false, false).getIntValue();
        const bool copy = juce::ModifierKeys::currentModifiers.isAltDown();
        // Over the middle: it takes this card's place (this one moves aside).
        const int to = zone != 0 ? at : (from < slot_ ? slot_ + 1 : slot_);
        view_.placeSlots(from, to, copy);
    }
    void paintOverChildren(juce::Graphics& g) override {
        if (!dragOver_ || dropZone_ == 0) return;
        // The insert line, on the edge the drop goes to.
        auto r = getLocalBounds();
        juce::Rectangle<int> line;
        if (view_.stacked_) line = dropZone_ < 0 ? r.removeFromTop(4) : r.removeFromBottom(4);
        else line = dropZone_ < 0 ? r.removeFromLeft(4) : r.removeFromRight(4);
        g.setColour(T().accent);
        g.fillRect(line);
    }

private:
    struct Knob {
        ControlSpec spec;
        std::string paramId;  // empty for the wet/dry knob
        int index = -1;       // in the slot's parameter list
        float modNow = -1.0f; // a modulated macro: where it is now (-1: not modulated)
        std::unique_ptr<ControlSlider> slider;
        // A parameter that picks one of a few named things (a looper's mode) is a drop-down;
        // its slider stays hidden behind it.
        std::unique_ptr<juce::ComboBox> box;
        juce::Rectangle<int> labelArea;
    };

    // Something the device shows (a compressor's gain reduction): drawn in a
    // knob's place after the knobs, never clickable.
    struct Meter {
        ReadoutInfo info;
        float value = 0.0f;
        juce::Rectangle<int> area, labelArea;
    };

    static juce::String readoutText(const Meter& m) {
        if (!m.info.names.empty()) {
            const auto at = static_cast<long>(std::lround(m.value - m.info.min));
            return at >= 0 && at < static_cast<long>(m.info.names.size()) ? juce::String(m.info.names[static_cast<size_t>(at)]) : juce::String();
        }
        if (m.info.min < 0.0f && m.info.min == -m.info.max && m.info.unit.empty()) {
            // Either side of zero: show the sign, and whole numbers.
            const int v = static_cast<int>(std::lround(m.value));
            return (v > 0 ? "+" : "") + juce::String(v);
        }
        if (m.info.unit.empty()) {
            // A plain 0..1 value is a place or an amount: the bar says it all.
            if (m.info.min == 0.0f && m.info.max == 1.0f) return {};
            return juce::String(m.value, 2);
        }
        // No "-0.0": a meter at rest reads plain zero.
        return juce::String(std::abs(m.value) < 0.05f ? 0.0f : m.value, 1) + " " + juce::String(m.info.unit);
    }

    int cellCount() const { return visibleKnobCount() + (folded() ? 0 : static_cast<int>(meters_.size())); }

    bool filterShown() const {
        return !rack_ && state_.view == "full" && static_cast<int>(knobs_.size()) > kFilterAbove;
    }

    bool rackOpen() const { return rackPanel_ != nullptr && state_.view == "full"; }

    bool modulated(int macro) const {
        for (const auto& m : rackSpec_.modulators)
            for (const auto& t : m.targets)
                if (t.macro == macro) return true;
        return false;
    }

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

    // "Type a value...": the knob's value as text, with its unit, to type over.
    void askValue(const std::string& target, bool pinned) {
        for (auto& k : knobs_) {
            if (k.spec.target != target) continue;
            askSliderValue(*k.slider, juce::String(k.spec.label),
                           [safe = juce::Component::SafePointer<Card>(this), target, pinned](double v) {
                               if (!safe) return;
                               std::string error;
                               if (pinned) {
                                   safe->view_.session_.setControl(safe->strip_, target, static_cast<float>(v), error);
                               } else {
                                   for (auto& knob : safe->knobs_)
                                       if (knob.spec.target == target) knob.slider->setValue(v, juce::sendNotificationSync);
                               }
                               if (!error.empty()) safe->log(juce::String(error));
                           },
                           // A plugin's own words do not read back as a number: start from the number.
                           !k.paramId.empty() && !view_.session_.parameterText(strip_, slot_, k.paramId, static_cast<float>(k.slider->getValue())).empty()
                               ? juce::String(k.slider->getValue(), 3)
                               : juce::String());
            return;
        }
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
        if (k.box && !k.box->isPopupActive()) k.box->setSelectedId(juce::roundToInt(v) + 1, juce::dontSendNotification);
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
        m.addItem(6, "Type a value...", knob->box == nullptr);
        m.addItem(4, "Reset to " + knob->slider->getTextFromValue(knob->spec.defaultValue));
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
            } else if (r == 6) {
                safe->askValue(target, pinned);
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
    int dropZone_ = 0;  // while dragging over: -1 insert before, 1 insert after, 0 replace
    bool dragged_ = false;
    juce::String name_, about_, preset_, error_;
    CardState state_;
    IconButton power_{"power", "On or off"};
    IconButton fold_{"fold", "Fold"};
    IconButton expand_{"expand", "Show all controls"};
    bool windowed_ = false;
    IconButton editor_{"window", "Open the plugin window"};
    IconButton menu_{"dots", "More"};
    IconButton key_{"sidechain", "Sidechain"};
    bool takesKey_ = false;
    std::string keySource_;

    // The track this device listens to, lit and named in the tooltip when set.
    void showKey(const std::string& source) {
        keySource_ = source;
        key_.setToggleState(!source.empty(), juce::dontSendNotification);
        juce::String name;
        if (const int input = Session::keyInput(source); input > 0) name = "audio input " + juce::String(input);
        for (const auto& t : view_.session_.state().tracks)
            if (t.id == source) name = t.name.empty() ? t.id : t.name;
        for (const auto& b : view_.session_.buses())
            if (b.id == source) name = b.name.empty() ? b.id : b.name;
        key_.setTooltip(source.empty() ? juce::String("Sidechain: make this device listen to another track, a group or an audio input")
                                       : "Sidechain: listening to " + name + ". Click to change.");
    }
    void keyMenu() {
        juce::PopupMenu m;
        juce::Component::SafePointer<Card> safe(this);
        auto pick = [safe](const std::string& source) {
            if (!safe) return;
            std::string error;
            if (!safe->view_.session_.setSlotSidechain(safe->strip_, safe->slot_, source, error)) safe->logError(error);
        };
        m.addItem("Its own track", true, keySource_.empty(), [pick] { pick({}); });
        m.addSeparator();
        for (const auto& t : view_.session_.state().tracks) {
            if (t.id == strip_ || t.holdsSignal) continue;
            const std::string id = t.id;
            m.addItem(juce::String(t.name.empty() ? t.id : t.name), true, keySource_ == id, [pick, id] { pick(id); });
        }
        // Groups: everything inside one, after the group's own effects (all the drums, say).
        juce::PopupMenu groups;
        bool groupChosen = false;
        for (const auto& b : view_.session_.buses()) {
            if (b.id == strip_) continue;
            const std::string id = b.id;
            groupChosen = groupChosen || keySource_ == id;
            groups.addItem(juce::String(b.name.empty() ? b.id : b.name), true, keySource_ == id, [pick, id] { pick(id); });
        }
        if (groups.getNumItems() > 0) {
            m.addSeparator();
            m.addSubMenu("A group", groups, true, nullptr, groupChosen);
        }
        // The audio device's inputs: a talk microphone can duck the music without a track of its own.
        const int inputs = std::min(view_.session_.numInputs(), Engine::kMaxKeyInputs);
        const int chosen = Session::keyInput(keySource_);
        if (inputs > 0 || chosen > 0) {
            juce::PopupMenu ins;
            for (int i = 1; i <= inputs; ++i) {
                const std::string id = "in:" + std::to_string(i);
                ins.addItem("In " + juce::String(i), true, chosen == i, [pick, id] { pick(id); });
            }
            if (chosen > inputs) ins.addItem("In " + juce::String(chosen) + " (not on this device)", true, true, [] {});
            m.addSeparator();
            m.addSubMenu("An audio input", ins, true, nullptr, chosen > 0);
        }
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(key_));
    }
    juce::TextEditor filter_;
    std::vector<Knob> knobs_;
    std::vector<Meter> meters_;
    juce::Rectangle<int> header_, titleArea_, presetArea_, previousArea_, nextArea_;
    RackSpec rackSpec_;
    std::unique_ptr<RackPanel> rackPanel_;
    int lastWidth_ = 0;
};


// ------------------------------------------------------------------ MIDI effects

namespace {
struct FxView {
    juce::String name;
    std::string kind;
    juce::String error;
    bool bypass = false;
    std::vector<ParameterValueInfo> params;
};
}  // namespace

// One MIDI effect in front of the instrument: power, name, its key controls
// (choices as drop-downs, the rest as knobs); expand for every control.
class DeviceView::FxCard final : public DeviceView::Tile, public juce::DragAndDropTarget {
public:
    FxCard(DeviceView& view, std::string track, int index, const FxView& fx)
        : view_(view), track_(std::move(track)), index_(index), plugin_(fx.kind == "plugin"), name_(fx.name) {
        error_ = fx.error;
        open_ = view_.fxOpen_[openKey()];
        power_.setClickingTogglesState(true);
        power_.setTooltip("On or off. Off lets the notes through untouched.");
        setRole(power_, "accent");
        power_.onClick = [this] {
            std::string error;
            if (!view_.session_.setMidiEffectBypass(track_, index_, !power_.getToggleState(), error)) log(error);
        };
        addAndMakeVisible(power_);
        expand_.onClick = [this] {
            open_ = !open_;
            view_.fxOpen_[openKey()] = open_;
            expand_.setIcon(open_ ? "collapse" : "expand");
            view_.resized();
        };
        addChildComponent(expand_);
        editor_.setTooltip("Open the plugin's own window (or double-click the card)");
        editor_.onClick = [this] { openEditor(); };
        addChildComponent(editor_);
        editor_.setVisible(plugin_ && view_.host_.openMidiFxEditor != nullptr);
        menu_.setTooltip("Replace, move or remove this MIDI effect");
        menu_.onClick = [this] { showMenu(); };
        menu_.setEnabled(!view_.locked_);
        addAndMakeVisible(menu_);

        const auto keys = guessKeys(fx.params, kMaxKeys);
        for (size_t i = 0; i < fx.params.size() && i < static_cast<size_t>(kMaxParams); ++i) {
            const auto& p = fx.params[i];
            Control c;
            c.paramId = p.info.id;
            c.label = p.info.name;
            c.index = static_cast<int>(i);
            c.key = std::find(keys.begin(), keys.end(), p.info.id) != keys.end() || !p.info.choices.empty();
            const std::string pid = p.info.id;
            auto set = [this, pid](float v) {
                if (updating_) return;
                std::string error;
                if (!view_.session_.setMidiEffectParameter(track_, index_, pid, v, error)) log(error);
            };
            if (!p.info.choices.empty()) {
                c.box = std::make_unique<juce::ComboBox>();
                for (size_t k = 0; k < p.info.choices.size(); ++k) c.box->addItem(juce::String(p.info.choices[k]), static_cast<int>(k) + 1);
                auto* box = c.box.get();
                box->onChange = [box, set] { set(static_cast<float>(box->getSelectedId() - 1)); };
                box->setTooltip(juce::String(p.info.name));
                addChildComponent(*c.box);
            } else {
                ControlSpec spec;
                spec.id = spec.target = "midifx:" + std::to_string(index_) + ":" + p.info.id;
                spec.label = p.info.name;
                spec.rangeFrom(p.info);
                c.slider = std::make_unique<ControlSlider>();
                c.slider->configure(spec, false);
                if (!p.info.unit.empty())
                    c.slider->textFromValueFunction = [info = p.info](double v) { return formatParameter(info, v); };
                auto* s = c.slider.get();
                s->onValueChange = [s, set] { set(static_cast<float>(s->getValue())); };
                const float def = p.info.defaultValue;
                s->onMenu = [this, s, def, target = spec.target, name = juce::String(p.info.name)] {
                    // Learning needs a control on the strip, so the knob is put there first.
                    bool pinned = false;
                    std::string learned;
                    for (const auto& c : view_.session_.controls(track_))
                        if (c.spec.target == target) {
                            pinned = true;
                            learned = c.learned;
                        }
                    const bool open = !view_.locked_;
                    auto safe = juce::Component::SafePointer<FxCard>(this);
                    auto pin = [safe, target, pinned] {
                        if (pinned) return true;
                        ControlSpec c;
                        c.target = target;
                        std::string error;
                        const bool ok = safe->view_.session_.pinControl(safe->track_, c, error);
                        if (!ok) safe->log(error);
                        return ok;
                    };
                    juce::PopupMenu m;
                    m.addSectionHeader(name);
                    m.addItem(learned.empty() ? juce::String("MIDI learn") : "MIDI learn again (now " + juce::String(learned) + ")", open, false,
                              [safe, pin, target] {
                                  if (!safe || !pin()) return;
                                  safe->view_.session_.learnControl(safe->track_, target);
                                  if (safe->view_.host_.log) safe->view_.host_.log("MIDI learn: move a knob or fader on your controller.");
                              });
                    if (!learned.empty())
                        m.addItem("Forget MIDI (" + juce::String(learned) + ")", open, false, [safe, target] {
                            if (safe) safe->view_.session_.unlearnControl(safe->track_, target);
                        });
                    m.addItem(pinned ? "Take off the mix strip" : "Put on the mix strip", open, false, [safe, pin, pinned, target] {
                        if (!safe) return;
                        if (pinned) safe->view_.session_.unpinControl(safe->track_, target);
                        else pin();
                    });
                    m.addSeparator();
                    m.addItem("Reset", [s, def] { s->setValue(def, juce::sendNotificationSync); });
                    m.showMenuAsync(juce::PopupMenu::Options());
                };
                s->setTooltip(juce::String(p.info.name) + ". Right-click for MIDI learn.");
                addChildComponent(*c.slider);
            }
            controls_.push_back(std::move(c));
        }
        expand_.setIcon(open_ ? "collapse" : "expand");
        expand_.setTooltip("Show every control, or only the key ones");
        expand_.setVisible(hidden() > 0 || open_);
    }

    int preferredWidth(int height) const override {
        const int rows = std::max(1, (height - 10 - kCardHeader - 4) / kKnobH);
        const int n = shown();
        const int cols = std::max(1, (n + rows - 1) / rows);
        return std::max(170, cols * kKnobW + 14);
    }
    int preferredHeight(int width) const override {
        const int cols = std::max(1, (width - 10) / kKnobW);
        return kCardHeader + 14 + std::max(1, (shown() + cols - 1) / cols) * kKnobH;
    }

    void update(const FxView& fx) {
        power_.setToggleState(!fx.bypass, juce::dontSendNotification);
        if (bypassed_ != fx.bypass) {
            bypassed_ = fx.bypass;
            setAlpha(bypassed_ ? 0.6f : 1.0f);
        }
        updating_ = true;
        const auto learning = view_.session_.learning();
        for (auto& c : controls_) {
            if (c.index < 0 || static_cast<size_t>(c.index) >= fx.params.size()) continue;
            const float v = fx.params[static_cast<size_t>(c.index)].value;
            if (c.slider && !c.slider->isMouseButtonDown()) c.slider->setValue(v, juce::dontSendNotification);
            if (c.box) c.box->setSelectedId(juce::roundToInt(v) + 1, juce::dontSendNotification);
            if (c.slider) {
                const bool waiting = learning.first == track_ && learning.second == "midifx:" + std::to_string(index_) + ":" + c.paramId;
                if (c.slider->highlighted != waiting) {
                    c.slider->highlighted = waiting;
                    c.slider->repaint();
                }
            }
        }
        updating_ = false;
        if (error_ != fx.error) {
            error_ = fx.error;
            repaint();
        }
    }

    void paint(juce::Graphics& g) override {
        const auto& t = T();
        auto r = getLocalBounds().reduced(3).toFloat();
        g.setColour(t.panel);
        g.fillRoundedRectangle(r, t.radius);
        g.setColour(t.border);
        g.drawRoundedRectangle(r, t.radius, t.borderWidth);
        g.setColour(t.panelAlt.interpolatedWith(t.accent, 0.12f));  // MIDI effects read a little differently
        g.fillRoundedRectangle(header_.toFloat(), t.radius);
        g.setColour(bypassed_ ? t.textDim : t.text);
        g.setFont(t.font(t.fontSize - 1.0f, true));
        g.drawText(name_, titleArea_, juce::Justification::centredLeft, true);
        if (error_.isNotEmpty()) {
            g.setColour(t.error);
            g.setFont(t.font(t.smallFontSize));
            g.drawFittedText(error_, getLocalBounds().reduced(10).withTrimmedTop(kCardHeader + 4), juce::Justification::topLeft, 4);
        } else if (controls_.empty()) {
            g.setColour(t.textDim);
            g.setFont(t.font(t.smallFontSize));
            g.drawFittedText("No parameters",
                             getLocalBounds().reduced(10).withTrimmedTop(kCardHeader), juce::Justification::centred, 3);
        }
        g.setFont(t.font(std::max(9.0f, t.smallFontSize - 1.0f)));
        g.setColour(t.textDim);
        for (const auto& c : controls_)
            if (showing(c)) g.drawText(c.label, c.labelArea.reduced(3, 0), juce::Justification::centredTop, true);
    }

    void resized() override {
        auto r = getLocalBounds().reduced(5);
        header_ = r.removeFromTop(kCardHeader);
        auto hb = header_.reduced(3, 3);
        menu_.setBounds(hb.removeFromRight(22));
        power_.setBounds(hb.removeFromLeft(22));
        hb.removeFromLeft(4);
        hb.removeFromRight(2);
        if (expand_.isVisible()) expand_.setBounds(hb.removeFromRight(22));
        if (editor_.isVisible()) {
            hb.removeFromRight(2);
            editor_.setBounds(hb.removeFromRight(22));
        }
        titleArea_ = hb;
        r.removeFromTop(4);
        if (error_.isNotEmpty()) r.removeFromTop(36);
        const int rows = std::max(1, r.getHeight() / kKnobH), cols = std::max(1, r.getWidth() / kKnobW);
        int n = 0;
        for (auto& c : controls_) {
            const bool show = showing(c);
            if (c.slider) c.slider->setVisible(show);
            if (c.box) c.box->setVisible(show);
            if (!show) continue;
            const int col = view_.stacked_ ? n % cols : n / rows, row = view_.stacked_ ? n / cols : n % rows;
            ++n;
            auto cell = juce::Rectangle<int>(r.getX() + col * kKnobW, r.getY() + row * kKnobH, kKnobW, kKnobH);
            c.labelArea = cell.removeFromBottom(kLabelH);
            if (c.slider) c.slider->setBounds(cell.reduced(8, 2));
            if (c.box) c.box->setBounds(cell.removeFromBottom(30).withSizeKeepingCentre(kKnobW - 6, 24));
        }
        repaint();
    }

    void mouseDoubleClick(const juce::MouseEvent&) override {
        if (plugin_) openEditor();
        else if (expand_.isVisible()) expand_.onClick();
    }

    std::string key() const override { return "f" + std::to_string(index_); }
    void mouseDown(const juce::MouseEvent& e) override {
        dragged_ = false;
        view_.grabKeyboardFocus();
        view_.press(key(), e.mods);
    }
    void mouseUp(const juce::MouseEvent& e) override {
        if (!dragged_) view_.release(key(), e.mods);
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (view_.locked_ || dragged_ || e.getDistanceFromDragStart() < 6) return;
        dragged_ = true;
        view_.startDragging("fx:" + juce::String(index_), this);
    }
    // MIDI effects dropped here (moved ones, or new ones from the library)
    // go before it (left half) or after it.
    bool isInterestedInDragSource(const SourceDetails& d) override {
        if (view_.locked_) return false;
        if (const auto item = LibraryItem::fromDrag(d)) return item->midiEffect;
        return d.description.toString().startsWith("fx:");
    }
    void itemDragEnter(const SourceDetails& d) override { itemDragMove(d); }
    void itemDragMove(const SourceDetails& d) override {
        const int along = view_.stacked_ ? d.localPosition.y : d.localPosition.x;
        const int zone = along < (view_.stacked_ ? getHeight() : getWidth()) / 2 ? -1 : 1;
        if (zone != dropZone_) {
            dropZone_ = zone;
            repaint();
        }
    }
    void itemDragExit(const SourceDetails&) override {
        dropZone_ = 0;
        repaint();
    }
    void itemDropped(const SourceDetails& d) override {
        const int zone = dropZone_;
        dropZone_ = 0;
        repaint();
        const int at = zone < 0 ? index_ : index_ + 1;
        if (const auto item = LibraryItem::fromDrag(d)) {
            std::string error;
            if (!view_.session_.addMidiEffect(track_, at, item->spec, error)) log(error);
            else LibraryStore::get().noteUsed(*item);
            return;
        }
        const int from = d.description.toString().fromFirstOccurrenceOf("fx:", false, false).getIntValue();
        view_.placeFx(from, at, juce::ModifierKeys::currentModifiers.isAltDown());
    }
    void paintOverChildren(juce::Graphics& g) override {
        if (view_.isSelected(key())) {
            g.setColour(T().accent);
            g.drawRoundedRectangle(getLocalBounds().reduced(3).toFloat(), T().radius, 2.0f);
        }
        if (dropZone_ == 0) return;
        auto r = getLocalBounds();
        g.setColour(T().accent);
        if (view_.stacked_) g.fillRect(dropZone_ < 0 ? r.removeFromTop(4) : r.removeFromBottom(4));
        else g.fillRect(dropZone_ < 0 ? r.removeFromLeft(4) : r.removeFromRight(4));
    }

private:
    bool dragged_ = false;
    int dropZone_ = 0;
    struct Control {
        std::string paramId;
        juce::String label;
        int index = -1;
        bool key = false;
        std::unique_ptr<ControlSlider> slider;
        std::unique_ptr<juce::ComboBox> box;
        juce::Rectangle<int> labelArea;
    };

    std::string openKey() const { return track_ + ":" + std::to_string(index_) + ":" + name_.toStdString(); }
    bool showing(const Control& c) const { return open_ || c.key; }
    int shown() const {
        int n = 0;
        for (const auto& c : controls_) n += showing(c) ? 1 : 0;
        return n;
    }
    int hidden() const {
        int n = 0;
        for (const auto& c : controls_) n += c.key ? 0 : 1;
        return n;
    }

    void openEditor() {
        if (view_.host_.openMidiFxEditor) view_.host_.openMidiFxEditor(track_, index_);
    }

    void showMenu() {
        const int count = static_cast<int>(view_.session_.midiEffects(track_).size());
        juce::PopupMenu m;
        m.addItem("Replace...", [safe = juce::Component::SafePointer<FxCard>(this)] {
            if (safe && safe->view_.host_.midiFxMenu) safe->view_.host_.midiFxMenu(safe->track_, safe->index_, safe->menu_);
        });
        if (plugin_) m.addItem("Open its window", [this] { openEditor(); });
        if (view_.host_.midiFxPresetItems) view_.host_.midiFxPresetItems(track_, index_, m);
        m.addItem("Move earlier", index_ > 0, false, [this] { move(index_ - 1); });
        m.addItem("Move later", index_ + 1 < count, false, [this] { move(index_ + 1); });
        m.addSeparator();
        m.addItem("Remove", [view = &view_, track = track_, index = index_] {
            std::string error;
            if (!view->session_.removeMidiEffect(track, index, error) && view->host_.log) view->host_.log("MIDI effects: " + juce::String(error));
        });
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(menu_));
    }

    void move(int to) {
        std::string error;
        if (!view_.session_.moveMidiEffect(track_, index_, to, error)) log(error);
    }

    void log(const std::string& error) {
        if (view_.host_.log) view_.host_.log("MIDI effects: " + juce::String(error));
    }

    DeviceView& view_;
    std::string track_;
    int index_;
    bool plugin_;
    bool open_ = false, bypassed_ = false, updating_ = false;
    juce::String name_, error_;
    IconButton power_{"power", "On or off"};
    IconButton expand_{"expand", "Show every control"};
    IconButton editor_{"window", "Open the plugin window"};
    IconButton menu_{"dots", "More"};
    std::vector<Control> controls_;
    juce::Rectangle<int> header_, titleArea_;
};

// ------------------------------------------------------------------ DeviceView

void DeviceView::insertItem(int at, const LibraryItem& item) {
    if (!host_.dropItem) return;
    // The end of the chain, or a gap left empty: it simply loads there.
    auto emptyAt = [this](int slot) {
        for (const auto& t : session_.state().tracks)
            if (t.id == strip_) return slot >= static_cast<int>(t.slots.size()) || t.slots[static_cast<size_t>(slot)].spec.empty();
        for (const auto& b : session_.buses())
            if (b.id == strip_) return slot >= static_cast<int>(b.slots.size()) || b.slots[static_cast<size_t>(slot)].kind.empty();
        return false;
    };
    const int end = nextSlot_;
    if (at >= end || emptyAt(at)) {
        host_.dropItem(strip_, std::min(at, end), item);
        return;
    }
    // In between two devices: load it at the end, then move it into place
    // (the devices after it shift along one).
    host_.dropItem(strip_, end, item);
    if (emptyAt(end)) return;  // it went somewhere else (or did not load)
    std::string error;
    if (!session_.moveSlot(strip_, end, at, error) && host_.log) host_.log("Devices: " + juce::String(error));
}

void DeviceView::moveBefore(int from, int at) { placeSlots(from, at, false); }

// ------------------------------------------------------------------ selection and editing

namespace {
// What Cmd-C holds: slot devices and MIDI effects, with their settings.
struct Clipboard {
    std::vector<DeviceCopy> slots, fx;
};
Clipboard& clipboard() {
    static Clipboard c;
    return c;
}

std::vector<int> indexesOf(const std::set<std::string>& keys, char kind) {
    std::vector<int> out;
    for (const auto& k : keys)
        if (!k.empty() && k[0] == kind) out.push_back(std::atoi(k.c_str() + 1));
    std::sort(out.begin(), out.end());
    return out;
}
}  // namespace

int DeviceView::slotCount() const {
    for (const auto& t : session_.state().tracks)
        if (t.id == strip_) return static_cast<int>(t.slots.size());
    for (const auto& b : session_.buses())
        if (b.id == strip_) return static_cast<int>(b.slots.size());
    return 0;
}

std::vector<int> DeviceView::selectedSlots() const { return indexesOf(selected_, 's'); }
std::vector<int> DeviceView::selectedFx() const { return indexesOf(selected_, 'f'); }

void DeviceView::setSelection(std::set<std::string> keys) {
    selected_ = std::move(keys);
    for (auto* t : tiles()) t->repaint();
}

void DeviceView::press(const std::string& key, const juce::ModifierKeys& mods) {
    if (mods.isCommandDown()) {
        auto keys = selected_;
        if (!keys.erase(key)) keys.insert(key);
        anchor_ = key;
        setSelection(std::move(keys));
    } else if (mods.isShiftDown() && !anchor_.empty()) {
        // Everything between the anchor and here, in the order they show.
        std::set<std::string> keys;
        bool in = false;
        for (auto* t : tiles()) {
            const auto k = t->key();
            if (k.empty()) continue;
            const bool end = k == key || k == anchor_;
            if (end || in) keys.insert(k);
            if (end && key != anchor_) in = !in;
        }
        setSelection(std::move(keys));
    } else if (!isSelected(key)) {
        anchor_ = key;
        setSelection({key});
    }
}

void DeviceView::release(const std::string& key, const juce::ModifierKeys& mods) {
    // A plain click on one of several selected: just that one.
    if (!mods.isCommandDown() && !mods.isShiftDown() && selected_.size() > 1) {
        anchor_ = key;
        setSelection({key});
    }
}

void DeviceView::mouseDown(const juce::MouseEvent& e) {
    if (e.eventComponent == &cards_ || e.eventComponent == this) {
        grabKeyboardFocus();
        setSelection({});
        if (e.mods.isPopupMenu()) chainMenu();
    }
}

bool DeviceView::stripIsTrack(bool* midi) const {
    for (const auto& t : session_.state().tracks)
        if (t.id == strip_) {
            if (midi) *midi = t.holdsType("midi");
            return true;
        }
    if (midi) *midi = false;
    return false;
}

// Right-click between or after the devices: what can be added here. There are
// no add buttons on screen; this, the Library and the slot menus add devices.
void DeviceView::chainMenu() {
    if (strip_.empty() || locked_) return;
    bool midi = false;
    const bool isTrack = stripIsTrack(&midi);
    juce::PopupMenu m;
    auto safe = juce::Component::SafePointer<DeviceView>(this);
    if (isTrack && midi) {
        m.addItem("Add MIDI Effect...", host_.midiFxMenu != nullptr, false, [safe] {
            if (safe) safe->host_.midiFxMenu(safe->strip_, -1, safe->cards_);
        });
        m.addItem("Change Instrument...", host_.trackSlotMenu != nullptr, false, [safe] {
            if (safe) safe->host_.trackSlotMenu(safe->strip_, Session::kInstrumentSlot, safe->cards_);
        });
    }
    m.addItem("Add Audio Effect...", [safe, isTrack] {
        if (!safe) return;
        if (isTrack) safe->host_.trackSlotMenu(safe->strip_, safe->nextSlot_, safe->cards_);
        else safe->host_.busSlotMenu(safe->strip_, safe->nextSlot_, safe->cards_);
    });
    juce::PopupMenu mods;
    ModulationPanel::addTypeItems(mods, session_, strip_, host_.log);
    m.addSubMenu("Add Modulator", mods);
    if (selectedSlots().size() + selectedFx().size() > 0 || !clipboard().slots.empty() || !clipboard().fx.empty()) m.addSeparator();
    if (!clipboard().slots.empty() || !clipboard().fx.empty()) m.addItem("Paste", [safe] {
            if (safe) safe->paste();
        });
    m.showMenuAsync(juce::PopupMenu::Options().withMousePosition());
}

// A library item dropped on the chain but not on a device that takes it:
// it goes where it belongs. MIDI effects join the end of the MIDI-effect
// chain, an instrument replaces the instrument, an audio effect goes after
// the last device. Where it can't go, the log says why.
void DeviceView::placeItem(const LibraryItem& item) {
    if (!host_.dropItem || strip_.empty()) return;
    bool midi = false;
    const bool isTrack = stripIsTrack(&midi);
    auto warn = [this](const juce::String& line) {
        if (host_.log) host_.log(line);
    };
    if (item.midiEffect) {
        if (!isTrack || !midi) return warn(item.name + " is a MIDI effect: it goes on a MIDI track, in front of the instrument.");
        host_.dropItem(strip_, -1, item);
        return;
    }
    if (item.instrument) {
        if (!isTrack || !midi) return warn(item.name + " is an instrument: it goes on a MIDI track.");
        host_.dropItem(strip_, Session::kInstrumentSlot, item);
        return;
    }
    if (!item.loadsIntoSlot()) {
        host_.dropItem(strip_, -1, item);  // a sound file: the importer knows what to do with it
        return;
    }
    insertItem(nextSlot_, item);
}

bool DeviceView::isInterestedInDragSource(const SourceDetails& d) {
    if (locked_ || strip_.empty()) return false;
    if (LibraryItem::fromDrag(d)) return host_.dropItem != nullptr;
    const auto s = d.description.toString();
    return s.startsWith("slot:") || s.startsWith("fx:");
}

void DeviceView::itemDragEnter(const SourceDetails&) {
    dragOver_ = true;
    repaint();
}

void DeviceView::itemDragExit(const SourceDetails&) {
    dragOver_ = false;
    repaint();
}

void DeviceView::itemDropped(const SourceDetails& d) {
    dragOver_ = false;
    repaint();
    if (const auto item = LibraryItem::fromDrag(d)) {
        placeItem(*item);
        return;
    }
    const auto s = d.description.toString();
    const bool copy = juce::ModifierKeys::currentModifiers.isAltDown();
    if (s.startsWith("slot:")) placeSlots(s.fromFirstOccurrenceOf("slot:", false, false).getIntValue(), nextSlot_, copy);
    else if (s.startsWith("fx:")) placeFx(s.fromFirstOccurrenceOf("fx:", false, false).getIntValue(), 1 << 20, copy);
}

void DeviceView::placeSlots(int dragged, int at, bool copy) {
    if (locked_) return;
    // The dragged card, or all selected slot cards when it is one of them.
    std::vector<int> moving = isSelected("s" + std::to_string(dragged)) ? selectedSlots() : std::vector<int>{dragged};
    const bool isTrack = std::any_of(session_.state().tracks.begin(), session_.state().tracks.end(),
                                     [&](const TrackInfo& t) { return t.id == strip_; });
    const int first = isTrack ? 1 : 0;
    moving.erase(std::remove_if(moving.begin(), moving.end(), [&](int i) { return i < first; }), moving.end());
    if (moving.empty()) return;
    at = std::max(at, first);
    std::string error;
    auto fail = [&] {
        if (!error.empty() && host_.log) host_.log("Devices: " + juce::String(error));
    };
    if (host_.closeEditors) host_.closeEditors(strip_);
    if (copy) {
        // Paste copies on the end, then move them into place: one undo step.
        session_.beginEdit("Copy devices");
        std::vector<DeviceCopy> copies;
        for (int i : moving) {
            DeviceCopy c;
            if (session_.copyDevice(strip_, i, c)) copies.push_back(std::move(c));
        }
        int end = std::max(nextSlot_, first);  // past the last device, all empty
        std::vector<int> added;
        for (const auto& c : copies) {
            if (!session_.pasteDevice(strip_, end, c, error)) break;
            added.push_back(end++);
        }
        moving = added;
    } else {
        session_.beginEdit("Move devices");
    }
    const int count = slotCount();
    std::vector<int> rest;
    for (int i = 0; i < count; ++i)
        if (std::find(moving.begin(), moving.end(), i) == moving.end()) rest.push_back(i);
    // They go in where `at` was, before the first of the rest at or after it.
    const auto pos = static_cast<size_t>(std::count_if(rest.begin(), rest.end(), [&](int i) { return i < at; }));
    std::vector<int> order(rest.begin(), rest.begin() + static_cast<long>(pos));
    order.insert(order.end(), moving.begin(), moving.end());
    order.insert(order.end(), rest.begin() + static_cast<long>(pos), rest.end());
    if (!moving.empty() && !session_.reorderSlots(strip_, order, error)) fail();
    session_.endEdit();
    std::set<std::string> keys;
    for (size_t k = 0; k < moving.size(); ++k) keys.insert("s" + std::to_string(pos + k));
    anchor_ = keys.empty() ? std::string() : *keys.begin();
    setSelection(std::move(keys));
}

void DeviceView::placeFx(int dragged, int at, bool copy) {
    if (locked_) return;
    std::vector<int> moving = isSelected("f" + std::to_string(dragged)) ? selectedFx() : std::vector<int>{dragged};
    const int count = static_cast<int>(session_.midiEffects(strip_).size());
    at = std::clamp(at, 0, count);
    std::string error;
    std::vector<int> placed;
    if (copy) {
        session_.beginEdit("Copy MIDI effects");
        std::vector<DeviceCopy> copies;
        for (int i : moving) {
            DeviceCopy c;
            if (session_.copyMidiEffect(strip_, i, c)) copies.push_back(std::move(c));
        }
        for (size_t k = 0; k < copies.size(); ++k)
            if (session_.pasteMidiEffect(strip_, at + static_cast<int>(k), copies[k], error))
                placed.push_back(at + static_cast<int>(k));
    } else {
        session_.beginEdit("Move MIDI effects");
        // Take them out from the back, then put them in, in order.
        std::vector<int> rest;
        for (int i = 0; i < count; ++i)
            if (std::find(moving.begin(), moving.end(), i) == moving.end()) rest.push_back(i);
        const int pos = static_cast<int>(std::count_if(rest.begin(), rest.end(), [&](int i) { return i < at; }));
        // Moving one at a time: each to its final index, left to right.
        std::vector<int> current(static_cast<size_t>(count));
        for (int i = 0; i < count; ++i) current[static_cast<size_t>(i)] = i;
        for (size_t k = 0; k < moving.size(); ++k) {
            const int target = pos + static_cast<int>(k);
            const auto from = static_cast<int>(std::find(current.begin(), current.end(), moving[k]) - current.begin());
            if (from != target && !session_.moveMidiEffect(strip_, from, target, error)) break;
            const int v = current[static_cast<size_t>(from)];
            current.erase(current.begin() + from);
            current.insert(current.begin() + target, v);
            placed.push_back(target);
        }
    }
    session_.endEdit();
    if (!error.empty() && host_.log) host_.log("MIDI effects: " + juce::String(error));
    std::set<std::string> keys;
    for (int i : placed) keys.insert("f" + std::to_string(i));
    setSelection(std::move(keys));
}

void DeviceView::deleteSelected() {
    if (locked_ || selected_.empty()) return;
    const auto slots = selectedSlots();
    const auto fx = selectedFx();
    std::string error;
    if (host_.closeEditors) host_.closeEditors(strip_);
    session_.beginEdit(selected_.size() > 1 ? "Delete devices" : "Delete device");
    for (auto it = slots.rbegin(); it != slots.rend(); ++it) {
        const bool isTrack = std::any_of(session_.state().tracks.begin(), session_.state().tracks.end(),
                                         [&](const TrackInfo& t) { return t.id == strip_; });
        if (isTrack && *it == Session::kInstrumentSlot) session_.setSlot(strip_, *it, {});  // the instrument empties
        else if (!session_.removeSlot(strip_, *it, error)) break;
    }
    for (auto it = fx.rbegin(); it != fx.rend(); ++it)
        if (!session_.removeMidiEffect(strip_, *it, error)) break;
    session_.endEdit();
    if (!error.empty() && host_.log) host_.log("Devices: " + juce::String(error));
    setSelection({});
}

void DeviceView::copySelected() {
    auto& c = clipboard();
    c = {};
    for (int i : selectedSlots()) {
        DeviceCopy d;
        if (session_.copyDevice(strip_, i, d)) c.slots.push_back(std::move(d));
    }
    for (int i : selectedFx()) {
        DeviceCopy d;
        if (session_.copyMidiEffect(strip_, i, d)) c.fx.push_back(std::move(d));
    }
    const auto n = c.slots.size() + c.fx.size();
    if (n > 0 && host_.log) host_.log("Copied " + juce::String(static_cast<int>(n)) + (n == 1 ? " device" : " devices"));
}

void DeviceView::paste() {
    if (locked_) return;
    const auto& c = clipboard();
    if (c.slots.empty() && c.fx.empty()) return;
    const auto st = session_.state();
    const TrackInfo* track = nullptr;
    for (const auto& t : st.tracks)
        if (t.id == strip_) track = &t;
    const bool midi = track && (track->holdsType("midi") || !track->midiEffects.empty());
    const int first = track ? 1 : 0;
    // Effects go after the last selected device, or on the end.
    const auto sel = selectedSlots();
    int at = sel.empty() ? std::max(nextSlot_, first) : std::max(sel.back() + 1, first);
    const auto fxSel = selectedFx();
    int fxAt = fxSel.empty() ? -1 : fxSel.back() + 1;
    std::string error;
    if (host_.closeEditors) host_.closeEditors(strip_);
    session_.beginEdit("Paste devices");
    std::vector<int> added;
    int end = std::max(nextSlot_, first);
    std::set<std::string> keys;
    for (const auto& d : c.slots) {
        if (d.instrument) {
            // An instrument replaces this track's instrument (MIDI tracks only).
            if (track && midi && session_.pasteDevice(strip_, Session::kInstrumentSlot, d, error)) keys.insert("s0");
            continue;
        }
        if (!session_.pasteDevice(strip_, end, d, error)) break;
        added.push_back(end++);
    }
    if (!added.empty()) {
        const int count = slotCount();
        std::vector<int> rest;
        for (int i = 0; i < count; ++i)
            if (std::find(added.begin(), added.end(), i) == added.end()) rest.push_back(i);
        const auto pos = static_cast<size_t>(std::count_if(rest.begin(), rest.end(), [&](int i) { return i < at; }));
        std::vector<int> order(rest.begin(), rest.begin() + static_cast<long>(pos));
        order.insert(order.end(), added.begin(), added.end());
        order.insert(order.end(), rest.begin() + static_cast<long>(pos), rest.end());
        if (!session_.reorderSlots(strip_, order, error) && host_.log) host_.log("Devices: " + juce::String(error));
        for (size_t k = 0; k < added.size(); ++k) keys.insert("s" + std::to_string(pos + k));
    }
    if (track && midi)
        for (const auto& d : c.fx) {
            const int index = fxAt < 0 ? static_cast<int>(session_.midiEffects(strip_).size()) : fxAt;
            if (!session_.pasteMidiEffect(strip_, index, d, error)) break;
            keys.insert("f" + std::to_string(index));
            if (fxAt >= 0) ++fxAt;
        }
    session_.endEdit();
    if (!error.empty() && host_.log) host_.log("Paste: " + juce::String(error));
    setSelection(std::move(keys));
}

void DeviceView::duplicateSelected() {
    if (locked_ || selected_.empty()) return;
    const auto saved = clipboard();
    copySelected();
    paste();
    clipboard() = saved;
}

bool DeviceView::keyPressed(const juce::KeyPress& key) {
    const auto mods = key.getModifiers();
    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) {
        if (selected_.empty()) return false;
        deleteSelected();
        return true;
    }
    if (key == juce::KeyPress::escapeKey && !selected_.empty()) {
        setSelection({});
        return true;
    }
    if (!mods.isCommandDown()) return false;
    // The key code, not the text: with Ctrl held some systems send a control character.
    const auto c = juce::CharacterFunctions::toLowerCase(static_cast<juce::juce_wchar>(key.getKeyCode()));
    if (c == 'c' && !selected_.empty()) {
        copySelected();
        return true;
    }
    if (c == 'v' && (!clipboard().slots.empty() || !clipboard().fx.empty())) {
        paste();
        return true;
    }
    if (c == 'd' && !selected_.empty()) {
        duplicateSelected();
        return true;
    }
    if (c == 'a') {
        std::set<std::string> keys;
        for (auto* t : tiles())
            if (!t->key().empty()) keys.insert(t->key());
        setSelection(std::move(keys));
        return true;
    }
    return false;
}

namespace {
// Shown as tooltips only (no instructions stay on screen).
const char* const kTipActions = "Click a device to select it (Shift or Cmd for more; Delete removes, Cmd-C/V/D copy, paste and "
                                "duplicate); drag it to move it (Alt-drag copies); double-click to open it; right-click a knob "
                                "for key knobs and MIDI learn.";
const juce::String kWideHint = juce::String("Signal flows left to right. ") + kTipActions;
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
    out.rackMods = c.value("tab", std::string()) == "modulators";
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
    if (state.rackMods) c["tab"] = "modulators";
    strip[std::to_string(slot)] = c;
    session_.setUiJson(ui.dump());
}

DeviceView::DeviceView(Session& session, Host host) : session_(session), host_(std::move(host)) {
    stripBox_.setTooltip("Whose devices to show");
    stripBox_.onChange = [this] {
        const int i = stripBox_.getSelectedId() - 1;
        if (i >= 0 && i < static_cast<int>(stripIds_.size())) showStrip(stripIds_[static_cast<size_t>(i)]);
    };
    cards_.setTooltip(kWideHint);
    setWantsKeyboardFocus(true);
    cards_.addMouseListener(this, false);  // a click between cards clears the selection
    addAndMakeVisible(stripBox_);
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
    selected_.clear();
    anchor_.clear();
    refresh();
}

void DeviceView::paint(juce::Graphics& g) {
    g.fillAll(T().window);
    g.setColour(T().border);
    g.drawHorizontalLine(kTopBar - 1, 0.0f, static_cast<float>(getWidth()));
    if (cardList_.empty() && fxList_.empty() && !modPanel_ && !strip_.empty()) {
        g.setColour(T().textDim);
        g.setFont(T().font(T().fontSize, false));
        g.drawText("No devices", viewport_.getBounds(), juce::Justification::centred);
    }
}

void DeviceView::paintOverChildren(juce::Graphics& g) {
    if (!dragOver_) return;
    g.setColour(T().accent);
    g.drawRoundedRectangle(viewport_.getBounds().reduced(2).toFloat(), T().radius, 2.0f);
}

void DeviceView::resized() {
    auto r = getLocalBounds();
    // Narrow and tall (a side rail): the cards stack top to bottom, in the
    // order the audio flows, and scroll up and down.
    const bool stacked = getWidth() < 420 && getHeight() > getWidth();
    if (stacked != stacked_) {
        stacked_ = stacked;
        viewport_.setScrollBarsShown(stacked_, !stacked_);
        cards_.setTooltip(stacked_ ? juce::String("Audio flows top to bottom. ") + kTipActions : juce::String(kWideHint));
    }
    auto top = r.removeFromTop(kTopBar).reduced(6, 4);
    if (stacked_) {
        stripBox_.setBounds(top);
        viewport_.setBounds(r);
        const int w = r.getWidth() - viewport_.getScrollBarThickness();
        int y = 4;
        for (auto* c : tiles()) {
            const int h = c->preferredHeight(w - 8);
            c->setBounds(2, y, w - 4, h);
            y += h + 2;
        }
        cards_.setSize(w, std::max(r.getHeight(), y));
        return;
    }
    stripBox_.setBounds(top.removeFromLeft(200));
    viewport_.setBounds(r);
    const int h = std::max(120, r.getHeight() - viewport_.getScrollBarThickness());
    int x = 4;
    for (auto* c : tiles()) {
        const int w = c->preferredWidth(h);
        c->setBounds(x, 0, w, h);
        x += w + 4;
    }
    cards_.setSize(std::max(r.getWidth(), x), h);
}

void DeviceView::timerCallback() { refresh(); }

std::vector<DeviceView::Tile*> DeviceView::tiles() const {
    std::vector<Tile*> out;
    for (const auto& f : fxList_) out.push_back(f.get());  // MIDI meets these first
    for (const auto& c : cardList_) out.push_back(c.get());
    if (modPanel_) out.push_back(modPanel_.get());  // after the audio chain
    return out;
}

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
        fxList_.clear();
        modPanel_.reset();
        return;
    }
    // What each slot holds, from the track or bus, the strip and its parameters.
    const auto state = session_.state();
    bool isTrack = false;
    std::vector<SlotView> slots;
    size_t first = 0;  // audio tracks have no instrument card
    bool midi = false;  // shows the MIDI-effect chain
    std::vector<FxView> fx;
    for (const auto& t : state.tracks)
        if (t.id == strip_) {
            isTrack = true;
            midi = t.holdsType("midi") || !t.midiEffects.empty();
            for (const auto& e : t.midiEffects) {
                FxView f;
                f.name = e.spec.empty() ? juce::String() : juce::String(e.loadedName.empty() ? e.spec.name : e.loadedName);
                if (e.loading) f.name = "Loading " + juce::String(e.spec.name) + "...";
                f.kind = e.spec.kind;
                f.error = e.error;
                f.bypass = e.bypass;
                for (const auto& p : e.params) {
                    ParameterValueInfo v;
                    v.info = p.info;
                    v.value = p.value;
                    f.params.push_back(v);
                }
                fx.push_back(std::move(f));
            }
            if (!t.holdsType("midi") && !t.slots.empty() && t.slots[0].spec.empty()) first = 1;
            for (const auto& sl : t.slots) {
                SlotView v;
                if (!sl.spec.empty()) v.name = sl.loadedName.empty() ? juce::String(sl.spec.name) : juce::String(sl.loadedName);
                if (sl.loading) v.name = "Loading " + juce::String(sl.spec.name) + "...";
                v.kind = sl.spec.kind;
                if (host_.about && !sl.spec.empty()) v.about = host_.about(sl.spec.kind, sl.spec.name, sl.spec.path);
                v.path = sl.spec.path;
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
                    if (host_.about && !sl.kind.empty()) v.about = host_.about(sl.kind, sl.name, sl.path);
                    v.path = sl.path;
                    v.error = sl.error;
                    slots.push_back(v);
                }
    // Only what is loaded shows (and the instrument of a MIDI track, loaded
    // or not). Nothing marks the empty places: devices dropped from the
    // Library go where they belong, and right-click adds one.
    std::vector<size_t> shown;
    int lastLoaded = isTrack ? 0 : -1;
    for (size_t i = first; i < slots.size(); ++i) {
        const bool instrumentSlot = isTrack && i == 0;
        const bool holds = slots[i].name.isNotEmpty() || slots[i].error.isNotEmpty();
        if (holds && !instrumentSlot) lastLoaded = static_cast<int>(i);
        if (holds || instrumentSlot) shown.push_back(i);
    }
    const int next = lastLoaded + 1;
    StripInfo info;
    session_.stripInfo(strip_, info);
    juce::String sig = juce::String(strip_) + (isTrack ? "|t" : "|b") + (locked_ ? "|locked" : "") + "|" + juce::String(static_cast<int>(first));
    // The saved card views too, so opening a project (or undo) that only
    // changes those rebuilds the cards.
    if (const auto ui = nlohmann::json::parse(session_.uiJson(), nullptr, false);
        ui.is_object() && ui.contains("devices") && ui["devices"].is_object() && ui["devices"].contains(strip_))
        sig << "|" << juce::String(ui["devices"][strip_].dump());
    if (midi) sig << "|midi";
    sig << "|next:" << next;
    if (!info.modulators.empty()) sig << "|mods";
    for (const auto& f : fx) {
        sig << "|fx:" << f.name << ":" << juce::String(f.kind) << ":" << f.error;
        for (const auto& p : f.params) sig << "," << p.info.id;
    }
    for (size_t i = 0; i < slots.size(); ++i) {
        auto& v = slots[i];
        if (i < info.slotBypass.size()) v.bypass = info.slotBypass[i];
        if (i < info.slotMix.size()) v.mix = info.slotMix[i];
        if (i < info.slotTakesSidechain.size()) v.takesKey = info.slotTakesSidechain[i];
        if (i < info.slotSidechain.size()) v.key = info.slotSidechain[i];
        if (v.name.isNotEmpty()) {
            v.params = session_.parameters(strip_, static_cast<int>(i));
            v.readouts = session_.readouts(strip_, static_cast<int>(i));
            if (host_.preset && !v.path.empty()) v.preset = host_.preset(v.kind, v.path, v.params);
        }
        sig << "|" << v.name << ":" << juce::String(v.kind);
        if (v.takesKey) sig << ":key";
        if (v.kind == "rack") {
            RackSpec rs;
            if (session_.rack(strip_, static_cast<int>(i), rs)) sig << ":" << juce::String(rs.toJson());
            for (const auto& [id, e] : session_.rackErrors(strip_, static_cast<int>(i))) sig << ":" << juce::String(id + e);
        }
        for (const auto& p : v.params) sig << "," << p.info.id;
        for (const auto& r : v.readouts) sig << ",~" << r.info.id;
    }
    if (sig != signature_) {
        signature_ = sig;
        cardList_.clear();
        fxList_.clear();
        if (midi) {
            for (size_t i = 0; i < fx.size(); ++i) {
                auto c = std::make_unique<FxCard>(*this, strip_, static_cast<int>(i), fx[i]);
                cards_.addAndMakeVisible(*c);
                fxList_.push_back(std::move(c));
            }
        }
        nextSlot_ = next;
        modPanel_.reset();
        if (!info.modulators.empty()) {
            modPanel_ = std::make_unique<ModulationPanel>(session_, strip_, locked_, host_.log);
            cards_.addAndMakeVisible(*modPanel_);
        }
        for (const size_t i : shown) {
            auto c = std::make_unique<Card>(*this, strip_, static_cast<int>(i), isTrack, slots[i]);
            cards_.addAndMakeVisible(*c);
            cardList_.push_back(std::move(c));
        }
        repaint();  // the empty state
        // Keep only selected devices that are still there.
        std::set<std::string> still;
        for (auto* t : tiles())
            if (selected_.count(t->key())) still.insert(t->key());
        selected_ = std::move(still);
        resized();
    }
    for (size_t k = 0; k < cardList_.size() && k < shown.size(); ++k) cardList_[k]->update(slots[shown[k]]);
    for (size_t i = 0; i < fx.size() && i < fxList_.size(); ++i)
        if (auto* c = dynamic_cast<FxCard*>(fxList_[i].get())) c->update(fx[i]);
    if (modPanel_) {
        // Its width follows the chosen modulator.
        const int was = modPanel_->getWidth();
        modPanel_->update();
        if (!stacked_ && modPanel_->preferredWidth(modPanel_->getHeight()) != was) resized();
    }
}

}  // namespace signalbox::app
