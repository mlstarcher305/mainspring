// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "RackPanel.h"

#include <algorithm>
#include <cctype>

#include "DeviceView.h"
#include "Icons.h"
#include "Theme.h"
#include "Widgets.h"

namespace signalbox::app {

namespace {

const Theme& T() { return Theme::current(); }

constexpr int kListW = 220;
constexpr int kRowH = 28;
constexpr int kTileHeader = 26;
constexpr int kKnobW = 68, kKnobH = 66, kLabelH = 15;
constexpr int kTileKeys = 6;

juce::String noteName(int n) {
    static const char* names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return juce::String(names[n % 12]) + juce::String(n / 12 - 2);
}

// What a device parameter is called on its knob: the part after "Device: ".
juce::String shortName(const std::string& full) {
    const juce::String s(full);
    return s.contains(": ") ? s.fromFirstOccurrenceOf(": ", false, false) : s;
}

// Right-click items every knob gets: MIDI learn, mix strip, reset. Returns
// a handler for the chosen item (ids 9001..9004).
void addControlItems(juce::PopupMenu& m, Session& s, const std::string& strip, const std::string& target, bool locked) {
    bool pinned = false;
    std::string learned;
    for (const auto& c : s.controls(strip))
        if (c.spec.target == target) {
            pinned = true;
            learned = c.learned;
        }
    m.addItem(9001, learned.empty() ? juce::String("MIDI learn") : "MIDI learn again (now " + juce::String(learned) + ")", !locked);
    if (!learned.empty()) m.addItem(9002, "Forget MIDI (" + juce::String(learned) + ")", !locked);
    m.addItem(9003, pinned ? "Take off the mix strip" : "Put on the mix strip", !locked);
}

void handleControlItem(int r, Session& s, const std::string& strip, const std::string& target,
                       const std::function<void(const juce::String&)>& log) {
    bool pinned = false;
    for (const auto& c : s.controls(strip))
        if (c.spec.target == target) pinned = true;
    std::string error;
    auto pin = [&] {
        if (pinned) return true;
        ControlSpec c;
        c.target = target;
        return s.pinControl(strip, c, error);
    };
    if (r == 9001) {
        if (pin()) {
            s.learnControl(strip, target);
            if (log) log("MIDI learn: move a knob or fader on your controller.");
        }
    } else if (r == 9002) {
        s.unlearnControl(strip, target);
    } else if (r == 9003) {
        if (pinned) s.unpinControl(strip, target);
        else pin();
    }
    if (!error.empty() && log) log(juce::String(error));
}

// Two values in one slider, for zones and macro ranges.
class RangeEditor final : public juce::Component {
public:
    RangeEditor(const juce::String& title, double lo, double hi, double from, double to, double step,
                std::function<juce::String(double)> format, std::function<void(double, double)> done)
        : title_(title), format_(std::move(format)), done_(std::move(done)) {
        slider_.setSliderStyle(juce::Slider::TwoValueHorizontal);
        slider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        slider_.setRange(lo, hi, step);
        slider_.setMinAndMaxValues(from, to, juce::dontSendNotification);
        slider_.onValueChange = [this] { repaint(); };
        slider_.onDragEnd = [this] { done_(slider_.getMinValue(), slider_.getMaxValue()); };
        addAndMakeVisible(slider_);
        setSize(300, 64);
    }
    void paint(juce::Graphics& g) override {
        g.setColour(T().text);
        g.setFont(T().font(T().fontSize));
        g.drawText(title_ + ": " + format_(slider_.getMinValue()) + " to " + format_(slider_.getMaxValue()),
                   getLocalBounds().removeFromTop(22).reduced(6, 0), juce::Justification::centredLeft, true);
    }
    void resized() override { slider_.setBounds(getLocalBounds().withTrimmedTop(24).reduced(6, 4)); }

private:
    juce::String title_;
    std::function<juce::String(double)> format_;
    std::function<void(double, double)> done_;
    juce::Slider slider_;
};

const ParameterValueInfo* findParam(const std::vector<ParameterValueInfo>& params, const std::string& id) {
    for (const auto& p : params)
        if (p.info.id == id) return &p;
    return nullptr;
}

}  // namespace

// ------------------------------------------------------------------ ChainRow

class RackPanel::ChainRow final : public juce::Component {
public:
    ChainRow(RackPanel& panel, const RackSpec::Chain& c, int index) : panel_(panel), id_(c.id), index_(index) {
        name_ = c.name.empty() ? "Chain " + juce::String(index + 1) : juce::String(c.name);
        if (c.keyLo != 0 || c.keyHi != 127) zones_ << noteName(c.keyLo) << "-" << noteName(c.keyHi) << " ";
        if (c.velLo != 1 || c.velHi != 127) zones_ << "vel " << c.velLo << "-" << c.velHi << " ";
        if (c.selectLo != 0 || c.selectHi != 127) zones_ << "sel " << c.selectLo << "-" << c.selectHi;
        power_.setClickingTogglesState(true);
        setRole(power_, "accent");
        power_.setTooltip("Chain on or off");
        power_.onClick = [this] { set(".on", power_.getToggleState() ? 1.0f : 0.0f); };
        addAndMakeVisible(power_);
        ControlSpec vol;
        vol.id = vol.target = "param:" + std::to_string(panel_.host_.slot) + ":" + id_ + ".vol";
        vol.label = (name_ + " volume").toStdString();
        vol.unit = "dB";
        vol.min = 0.0f;
        vol.max = 2.0f;
        vol.mid = 0.5f;
        vol.defaultValue = 1.0f;
        volume_.configure(vol, false);
        volume_.setSliderStyle(juce::Slider::LinearBar);
        volume_.onValueChange = [this] {
            if (!updating_) set(".vol", static_cast<float>(volume_.getValue()));
        };
        volume_.onMenu = [this, target = vol.target] {
            juce::PopupMenu m;
            addControlItems(m, *panel_.host_.session, panel_.host_.strip, target, panel_.host_.locked);
            m.showMenuAsync(juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<ChainRow>(this), target](int r) {
                if (safe && r > 0) handleControlItem(r, *safe->panel_.host_.session, safe->panel_.host_.strip, target, safe->panel_.host_.log);
            });
        };
        addAndMakeVisible(volume_);
    }

    void update(const std::vector<ParameterValueInfo>& params) {
        updating_ = true;
        if (auto* on = findParam(params, id_ + ".on")) power_.setToggleState(on->value >= 0.5f, juce::dontSendNotification);
        if (auto* vol = findParam(params, id_ + ".vol"))
            if (!volume_.isMouseButtonDown()) volume_.setValue(vol->value, juce::dontSendNotification);
        updating_ = false;
    }

    void paint(juce::Graphics& g) override {
        const auto& t = T();
        const bool sel = panel_.host_.selectedChain && *panel_.host_.selectedChain == id_;
        g.setColour(sel ? t.selection.withAlpha(0.18f) : t.panelAlt);
        g.fillRoundedRectangle(getLocalBounds().reduced(1).toFloat(), t.radius);
        if (sel) {
            g.setColour(t.selection);
            g.drawRoundedRectangle(getLocalBounds().reduced(1).toFloat(), t.radius, 1.0f);
        }
        g.setColour(power_.getToggleState() ? t.text : t.textDim);
        g.setFont(t.font(t.fontSize - 1.0f, sel));
        auto text = nameArea_;
        if (zones_.isNotEmpty()) {
            g.setFont(t.font(t.smallFontSize - 1.0f));
            g.setColour(t.textDim);
            g.drawText(zones_, text.removeFromBottom(10), juce::Justification::centredLeft, true);
            g.setFont(t.font(t.fontSize - 1.0f, sel));
            g.setColour(power_.getToggleState() ? t.text : t.textDim);
        }
        g.drawText(name_, text, juce::Justification::centredLeft, true);
    }

    void resized() override {
        auto r = getLocalBounds().reduced(3);
        power_.setBounds(r.removeFromLeft(22));
        r.removeFromLeft(4);
        volume_.setBounds(r.removeFromRight(70).reduced(0, 3));
        r.removeFromRight(4);
        nameArea_ = r;
    }

    void mouseDown(const juce::MouseEvent& e) override {
        if (e.mods.isPopupMenu()) {
            menu();
            return;
        }
        if (panel_.host_.selectedChain) *panel_.host_.selectedChain = id_;
        panel_.rebuildDevices();
        panel_.repaint();
        for (auto& row : panel_.rows_) row->repaint();
    }
    void mouseDoubleClick(const juce::MouseEvent&) override {
        if (!panel_.host_.locked) panel_.renameChain(id_);
    }

private:
    void set(const char* what, float v) {
        std::string error;
        if (!panel_.host_.session->setParameter(panel_.host_.strip, panel_.host_.slot, id_ + what, v, error) && panel_.host_.log)
            panel_.host_.log("Rack: " + juce::String(error));
    }

    void menu() {
        const bool open = !panel_.host_.locked;
        const bool instrument = panel_.spec_.type == "instrument";
        juce::PopupMenu m;
        m.addSectionHeader(name_);
        m.addItem(1, "Rename...", open);
        if (instrument) {
            m.addItem(2, "Key zone...", open);
            m.addItem(3, "Velocity zone...", open);
        }
        m.addItem(4, "Chain select zone...", open);
        m.addSeparator();
        m.addItem(5, "Duplicate", open && panel_.spec_.chains.size() < static_cast<size_t>(RackSpec::kMaxChains));
        m.addItem(6, "Remove", open);
        m.showMenuAsync(juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<ChainRow>(this)](int r) {
            if (!safe || r <= 0) return;
            auto& panel = safe->panel_;
            const std::string id = safe->id_;
            if (r == 1) panel.renameChain(id);
            else if (r == 2) panel.editZone(id, "keys", *safe);
            else if (r == 3) panel.editZone(id, "velocities", *safe);
            else if (r == 4) panel.editZone(id, "select", *safe);
            else if (r == 5) {
                panel.edit(
                    [id](RackSpec& s) {
                        const auto* c = s.chain(id);
                        if (!c) return;
                        RackSpec::Chain copy = *c;
                        copy.id = s.newId("c");
                        copy.name = (c->name.empty() ? std::string("Chain") : c->name) + " copy";
                        for (auto& d : copy.devices) d.id = s.newId("d");
                        s.chains.push_back(copy);
                    },
                    "duplicate the chain");
            } else if (r == 6) {
                panel.edit(
                    [id](RackSpec& s) {
                        s.chains.erase(std::remove_if(s.chains.begin(), s.chains.end(), [&](const auto& c) { return c.id == id; }),
                                       s.chains.end());
                    },
                    "remove the chain");
            }
        });
    }

    RackPanel& panel_;
    std::string id_;
    int index_;
    juce::String name_, zones_;
    bool updating_ = false;
    IconButton power_{"power", "On or off"};
    ControlSlider volume_;
    juce::Rectangle<int> nameArea_;
};


// ------------------------------------------------------------------ modulators

namespace {

const char* modTitle(const std::string& type) {
    if (type == "lfo") return "LFO";
    if (type == "random") return "Random";
    if (type == "steps") return "Steps";
    if (type == "envelope") return "Envelope";
    if (type == "follower") return "Follower";
    if (type == "signal") return "Signal";
    return "Modulator";
}

const char* modHelp(const std::string& type) {
    if (type == "lfo") return "A wave, free in Hz or locked to this track's clock.";
    if (type == "random") return "A new random value each step; Smooth glides between them.";
    if (type == "steps") return "A step sequencer on this track's clock.";
    if (type == "envelope") return "Opens when a note starts, closes when the notes end.";
    if (type == "follower") return "Follows how loud the audio is.";
    if (type == "signal") return "A 0..1 input: automate it, draw it in a signal lane, MIDI-learn it, or send it over OSC.";
    return "";
}

juce::String modName(const RackSpec::Modulator& m) {
    return m.name.empty() ? juce::String(modTitle(m.type)) + " " + juce::String(m.id.substr(1)) : juce::String(m.name);
}

int macroNumberOf(const std::string& id) {
    if (id.rfind("macro", 0) != 0) return -1;
    return juce::String(id.substr(5)).getIntValue() - 1;
}

}  // namespace

// One modulator in the list: power, name and type, and what it puts out now.
class RackPanel::ModRow final : public juce::Component {
public:
    ModRow(RackPanel& panel, const RackSpec::Modulator& m, int index) : panel_(panel), id_(m.id), index_(index), type_(m.type) {
        name_ = modName(m);
        bipolar_ = m.type == "lfo" || m.type == "random";
        juce::StringArray to;
        for (const auto& t : m.targets) to.add(macroName(t.macro));
        targets_ = to.isEmpty() ? juce::String("not assigned yet") : "-> " + to.joinIntoString(", ");
        power_.setClickingTogglesState(true);
        setRole(power_, "accent");
        power_.setTooltip("Modulator on or off");
        power_.onClick = [this] {
            std::string error;
            panel_.host_.session->setParameter(panel_.host_.strip, panel_.host_.slot, id_ + ".on", power_.getToggleState() ? 1.0f : 0.0f, error);
        };
        addAndMakeVisible(power_);
    }

    juce::String macroName(int macro) const {
        if (macro >= 0 && static_cast<size_t>(macro) < panel_.spec_.macros.size() && !panel_.spec_.macros[static_cast<size_t>(macro)].name.empty())
            return juce::String(panel_.spec_.macros[static_cast<size_t>(macro)].name);
        return "Macro " + juce::String(macro + 1);
    }

    void update(const std::vector<ParameterValueInfo>& params) {
        if (auto* on = findParam(params, id_ + ".on")) power_.setToggleState(on->value >= 0.5f, juce::dontSendNotification);
        const float now = panel_.host_.modulatorNow ? panel_.host_.modulatorNow(index_) : 0.0f;
        if (std::abs(now - now_) > 1e-3f) {
            now_ = now;
            repaint();
        }
    }

    void paint(juce::Graphics& g) override {
        const auto& t = T();
        const bool sel = panel_.host_.selectedMod && *panel_.host_.selectedMod == id_;
        g.setColour(sel ? t.selection.withAlpha(0.18f) : t.panelAlt);
        g.fillRoundedRectangle(getLocalBounds().reduced(1).toFloat(), t.radius);
        if (sel) {
            g.setColour(t.selection);
            g.drawRoundedRectangle(getLocalBounds().reduced(1).toFloat(), t.radius, 1.0f);
        }
        auto text = nameArea_;
        g.setFont(t.font(t.smallFontSize - 1.0f));
        g.setColour(t.textDim);
        g.drawText(targets_, text.removeFromBottom(11), juce::Justification::centredLeft, true);
        g.setColour(power_.getToggleState() ? t.text : t.textDim);
        g.setFont(t.font(t.fontSize - 1.0f, sel));
        g.drawText(name_, text, juce::Justification::centredLeft, true);
        // What it puts out now.
        auto m = meter_.toFloat();
        g.setColour(t.window);
        g.fillRoundedRectangle(m, 2.0f);
        g.setColour(power_.getToggleState() ? t.accent : t.textDim);
        if (bipolar_) {
            const float mid = m.getCentreX(), x = mid + now_ * m.getWidth() * 0.5f;
            g.fillRect(juce::Rectangle<float>::leftTopRightBottom(std::min(mid, x), m.getY(), std::max(mid, x), m.getBottom()));
        } else {
            g.fillRoundedRectangle(m.withWidth(m.getWidth() * std::clamp(now_, 0.0f, 1.0f)), 2.0f);
        }
    }

    void resized() override {
        auto r = getLocalBounds().reduced(3);
        power_.setBounds(r.removeFromLeft(22).withSizeKeepingCentre(22, 22));
        r.removeFromLeft(4);
        meter_ = r.removeFromRight(46).withSizeKeepingCentre(46, 8);
        r.removeFromRight(4);
        nameArea_ = r;
    }

    void mouseDown(const juce::MouseEvent& e) override {
        if (e.mods.isPopupMenu()) {
            menu();
            return;
        }
        if (panel_.host_.selectedMod) *panel_.host_.selectedMod = id_;
        panel_.rebuildMods();
    }
    void mouseDoubleClick(const juce::MouseEvent&) override {
        if (!panel_.host_.locked) rename();
    }

private:
    void rename() {
        const auto* m = panel_.spec_.modulator(id_);
        if (!m) return;
        auto& prompt = panel_.prompt_;
        prompt = std::make_unique<juce::AlertWindow>("Rename modulator", "", juce::MessageBoxIconType::NoIcon);
        prompt->addTextEditor("name", juce::String(m->name));
        prompt->addButton("Rename", 1, juce::KeyPress(juce::KeyPress::returnKey));
        prompt->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        prompt->enterModalState(true, juce::ModalCallbackFunction::create([safe = juce::Component::SafePointer<RackPanel>(&panel_), id = id_](int r) {
            if (!safe || r != 1 || !safe->prompt_) return;
            const auto name = safe->prompt_->getTextEditorContents("name").trim().toStdString();
            safe->edit(
                [&](RackSpec& s) {
                    for (auto& m : s.modulators)
                        if (m.id == id) m.name = name;
                },
                "rename the modulator");
        }));
    }

    void menu() {
        const bool open = !panel_.host_.locked;
        juce::PopupMenu m;
        m.addSectionHeader(name_);
        m.addItem("Rename...", open, false, [this] { rename(); });
        m.addItem("Duplicate", open && panel_.spec_.modulators.size() < static_cast<size_t>(RackSpec::kMaxModulators), false,
                  [p = &panel_, id = id_] {
                      p->edit(
                          [&](RackSpec& s) {
                              const auto* m = s.modulator(id);
                              if (!m) return;
                              auto copy = *m;
                              copy.id = s.newId("m");
                              s.modulators.push_back(copy);
                          },
                          "duplicate the modulator");
                  });
        m.addSeparator();
        m.addItem("Remove", open, false, [p = &panel_, id = id_] {
            p->edit(
                [&](RackSpec& s) {
                    s.modulators.erase(std::remove_if(s.modulators.begin(), s.modulators.end(), [&](const auto& x) { return x.id == id; }),
                                       s.modulators.end());
                },
                "remove the modulator");
        });
        m.showMenuAsync(juce::PopupMenu::Options());
    }

    RackPanel& panel_;
    std::string id_;
    int index_;
    std::string type_;
    juce::String name_, targets_;
    bool bipolar_ = false;
    float now_ = 0.0f;
    IconButton power_{"power", "On or off"};
    juce::Rectangle<int> nameArea_, meter_;
};

// A step sequencer's steps as bars: click or drag to set them.
class StepBars final : public juce::Component, public juce::SettableTooltipClient {
public:
    std::function<void(int step, float value)> onSet;
    void setValues(std::vector<float> v) {
        if (v == values_) return;
        values_ = std::move(v);
        repaint();
    }
    void setPlaying(int step) {
        if (step == playing_) return;
        playing_ = step;
        repaint();
    }
    void paint(juce::Graphics& g) override {
        const auto& t = T();
        auto r = getLocalBounds().toFloat();
        g.setColour(t.window);
        g.fillRoundedRectangle(r, t.radius);
        const int n = static_cast<int>(values_.size());
        if (n == 0) return;
        const float w = r.getWidth() / static_cast<float>(n);
        for (int i = 0; i < n; ++i) {
            auto bar = juce::Rectangle<float>(r.getX() + w * static_cast<float>(i), r.getY(), w, r.getHeight()).reduced(1.5f, 2.0f);
            const float h = bar.getHeight() * std::clamp(values_[static_cast<size_t>(i)], 0.0f, 1.0f);
            g.setColour(i == playing_ ? t.accent : t.accent.withAlpha(0.55f));
            g.fillRect(bar.withTrimmedTop(bar.getHeight() - h));
        }
    }
    void mouseDown(const juce::MouseEvent& e) override { set(e); }
    void mouseDrag(const juce::MouseEvent& e) override { set(e); }

private:
    void set(const juce::MouseEvent& e) {
        const int n = static_cast<int>(values_.size());
        if (n == 0 || getWidth() <= 0) return;
        const int i = std::clamp(e.x * n / getWidth(), 0, n - 1);
        const float v = std::clamp(1.0f - static_cast<float>(e.y) / static_cast<float>(std::max(1, getHeight())), 0.0f, 1.0f);
        values_[static_cast<size_t>(i)] = v;
        repaint();
        if (onSet) onSet(i, v);
    }
    std::vector<float> values_;
    int playing_ = -1;
};

// The chosen modulator's settings (knobs and drop-downs, live parameters),
// its steps, and the macros it moves with how much (right-click an amount
// to stop modulating that macro).
class RackPanel::ModEditor final : public juce::Component {
public:
    ModEditor(RackPanel& panel, const RackSpec::Modulator& m) : panel_(panel), id_(m.id), type_(m.type) {
        help_ = modHelp(m.type);
        const std::string prefix = m.id + ".";
        for (const auto& p : panel_.params_) {
            if (p.info.id.rfind(prefix, 0) != 0) continue;
            const std::string key = p.info.id.substr(prefix.size());
            if (key == "on") continue;
            if (key.size() > 1 && key[0] == 's' && std::isdigit(static_cast<unsigned char>(key[1]))) {
                stepIds_.push_back(p.info.id);
                continue;
            }
            addSetting(p, key);
        }
        if (!stepIds_.empty()) {
            steps_ = std::make_unique<StepBars>();
            steps_->setTooltip("Drag across the bars to set each step");
            steps_->onSet = [this](int i, float v) { set(stepIds_[static_cast<size_t>(i)], v); };
            addAndMakeVisible(*steps_);
        }
        for (const auto& t : m.targets) addTarget(t);
        addTarget_.setTooltip("Modulate a macro");
        addTarget_.onClick = [this] { targetMenu(); };
        addTarget_.setEnabled(!panel_.host_.locked);
        addAndMakeVisible(addTarget_);
    }

    int preferredWidth(int height) const {
        const int rows = std::max(1, (height - 46 - (steps_ ? 60 : 0)) / kRowKnobH);
        const int n = static_cast<int>(settings_.size());
        const int cols = std::max(1, (n + rows - 1) / rows);
        const int targetsW = static_cast<int>(targets_.size()) * kKnobW + 60;
        return std::max({cols * kKnobW + 12, targetsW, steps_ ? 16 * static_cast<int>(stepIds_.size()) + 12 : 0, 260});
    }

    void update(const std::vector<ParameterValueInfo>& params, const std::pair<std::string, std::string>& learning) {
        updating_ = true;
        for (auto& s : settings_) {
            auto* p = findParam(params, s.paramId);
            if (!p) continue;
            if (s.slider && !s.slider->isMouseButtonDown()) s.slider->setValue(p->value, juce::dontSendNotification);
            if (s.box) s.box->setSelectedId(juce::roundToInt(p->value) + 1, juce::dontSendNotification);
            if (s.slider) {
                const bool on = learning.first == panel_.host_.strip && learning.second == s.target;
                if (s.slider->highlighted != on) {
                    s.slider->highlighted = on;
                    s.slider->repaint();
                }
            }
        }
        if (steps_) {
            std::vector<float> v;
            for (const auto& id : stepIds_)
                if (auto* p = findParam(params, id)) v.push_back(p->value);
            if (!steps_->isMouseButtonDown()) steps_->setValues(v);
        }
        updating_ = false;
    }

    void paint(juce::Graphics& g) override {
        const auto& t = T();
        g.setColour(t.textDim);
        g.setFont(t.font(t.smallFontSize));
        g.drawText(help_, helpArea_, juce::Justification::centredLeft, true);
        g.setFont(t.font(std::max(9.0f, t.smallFontSize - 1.0f)));
        for (const auto& s : settings_)
            if (!s.labelArea.isEmpty()) g.drawText(s.label, s.labelArea.reduced(2, 0), juce::Justification::centredTop, true);
        g.setColour(t.border);
        g.drawHorizontalLine(targetsLine_, 0.0f, static_cast<float>(getWidth()));
        g.setColour(t.textDim);
        g.drawText("Moves", targetsLabel_, juce::Justification::centredLeft, true);
        for (const auto& tg : targets_) g.drawText(tg.label, tg.labelArea.reduced(2, 0), juce::Justification::centredTop, true);
        if (targets_.empty()) {
            g.setFont(t.font(t.smallFontSize));
            g.drawText("No macros yet", targetsArea_.withTrimmedLeft(40), juce::Justification::centredLeft, true);
        }
    }

    void resized() override {
        auto r = getLocalBounds().reduced(4);
        helpArea_ = r.removeFromTop(16);
        r.removeFromTop(2);
        // Targets along the bottom.
        targetsArea_ = r.removeFromBottom(kRowKnobH);
        targetsLine_ = targetsArea_.getY() - 3;
        auto ta = targetsArea_;
        targetsLabel_ = ta.removeFromLeft(40).withHeight(20);
        for (auto& tg : targets_) {
            auto cell = ta.removeFromLeft(kKnobW);
            tg.labelArea = cell.removeFromBottom(kLabelH);
            tg.slider->setBounds(cell.reduced(10, 2));
        }
        addTarget_.setBounds(ta.removeFromLeft(30).withSizeKeepingCentre(26, 26));
        r.removeFromBottom(6);
        if (steps_) {
            steps_->setBounds(r.removeFromBottom(54));
            r.removeFromBottom(4);
        }
        const int rows = std::max(1, r.getHeight() / kRowKnobH);
        int n = 0;
        for (auto& s : settings_) {
            const int col = n / rows, row = n % rows;
            ++n;
            auto cell = juce::Rectangle<int>(r.getX() + col * kKnobW, r.getY() + row * kRowKnobH, kKnobW, kRowKnobH);
            s.labelArea = cell.removeFromBottom(kLabelH);
            if (s.slider) s.slider->setBounds(cell.reduced(10, 2));
            if (s.box) s.box->setBounds(cell.removeFromBottom(28).withSizeKeepingCentre(kKnobW - 6, 24));
        }
        repaint();
    }

    void setPlayingStep(int step) {
        if (steps_) steps_->setPlaying(step);
    }
    const std::string& id() const { return id_; }

private:
    static constexpr int kRowKnobH = 60;
    static constexpr int kKnobW = 64;
    static constexpr int kLabelH = 14;

    struct Setting {
        std::string paramId, target;
        juce::String label;
        std::unique_ptr<ControlSlider> slider;
        std::unique_ptr<juce::ComboBox> box;
        juce::Rectangle<int> labelArea;
    };
    struct Target {
        int macro = 0;
        juce::String label;
        std::unique_ptr<juce::Slider> slider;
        juce::Rectangle<int> labelArea;
    };

    void set(const std::string& paramId, float v) {
        if (updating_) return;
        std::string error;
        if (!panel_.host_.session->setParameter(panel_.host_.strip, panel_.host_.slot, paramId, v, error) && panel_.host_.log)
            panel_.host_.log("Rack: " + juce::String(error));
    }

    void addSetting(const ParameterValueInfo& p, const std::string& key) {
        Setting s;
        s.paramId = p.info.id;
        s.target = "param:" + std::to_string(panel_.host_.slot) + ":" + p.info.id;
        s.label = shortName(p.info.name);
        // Free-running settings only matter when not synced, and the other way round; both stay visible.
        if (!p.info.choices.empty()) {
            s.box = std::make_unique<juce::ComboBox>();
            for (size_t k = 0; k < p.info.choices.size(); ++k) s.box->addItem(juce::String(p.info.choices[k]), static_cast<int>(k) + 1);
            auto* box = s.box.get();
            const std::string id = p.info.id;
            box->onChange = [this, box, id] { set(id, static_cast<float>(box->getSelectedId() - 1)); };
            addAndMakeVisible(*s.box);
        } else {
            ControlSpec c;
            c.id = c.target = s.target;
            c.label = p.info.name;
            c.rangeFrom(p.info);
            if (key == "rate") c.mid = 2.0f;
            if (key == "attack" || key == "decay" || key == "release") c.mid = c.max / 10.0f;
            s.slider = std::make_unique<ControlSlider>();
            s.slider->configure(c, false);
            auto* sl = s.slider.get();
            const std::string id = p.info.id;
            sl->onValueChange = [this, sl, id] { set(id, static_cast<float>(sl->getValue())); };
            sl->onMenu = [this, target = s.target] {
                juce::PopupMenu m;
                addControlItems(m, *panel_.host_.session, panel_.host_.strip, target, panel_.host_.locked);
                m.showMenuAsync(juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<ModEditor>(this), target](int r) {
                    if (safe && r > 0)
                        handleControlItem(r, *safe->panel_.host_.session, safe->panel_.host_.strip, target, safe->panel_.host_.log);
                });
            };
            addAndMakeVisible(*s.slider);
        }
        settings_.push_back(std::move(s));
    }

    juce::String macroName(int macro) const {
        const auto& ms = panel_.spec_.macros;
        if (macro >= 0 && static_cast<size_t>(macro) < ms.size() && !ms[static_cast<size_t>(macro)].name.empty())
            return juce::String(ms[static_cast<size_t>(macro)].name);
        return "Macro " + juce::String(macro + 1);
    }

    void addTarget(const RackSpec::ModTarget& t) {
        Target tg;
        tg.macro = t.macro;
        tg.label = macroName(t.macro);
        tg.slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
        tg.slider->setRange(-1.0, 1.0, 0.01);
        tg.slider->setValue(t.amount, juce::dontSendNotification);
        tg.slider->setDoubleClickReturnValue(true, 0.5);
        tg.slider->setTooltip("How far it moves " + tg.label + " (right-click to stop)");
        tg.slider->setPopupDisplayEnabled(true, true, nullptr);
        tg.slider->setEnabled(!panel_.host_.locked);
        auto* sl = tg.slider.get();
        const int macro = t.macro;
        // One undo step per drag, sent when it ends.
        sl->onDragEnd = [this, sl, macro] { setAmount(macro, static_cast<float>(sl->getValue())); };
        sl->onValueChange = [this, sl, macro] {
            if (!sl->isMouseButtonDown()) setAmount(macro, static_cast<float>(sl->getValue()));
        };
        sl->addMouseListener(this, false);
        addAndMakeVisible(*tg.slider);
        targets_.push_back(std::move(tg));
    }

    void mouseDown(const juce::MouseEvent& e) override {
        if (!e.mods.isPopupMenu() || panel_.host_.locked) return;
        for (const auto& tg : targets_)
            if (e.eventComponent == tg.slider.get()) {
                juce::PopupMenu m;
                const int macro = tg.macro;
                m.addSectionHeader(tg.label);
                m.addItem("Stop modulating " + tg.label, [p = &panel_, id = id_, macro] {
                    p->edit(
                        [&](RackSpec& s) {
                            for (auto& mod : s.modulators)
                                if (mod.id == id)
                                    mod.targets.erase(std::remove_if(mod.targets.begin(), mod.targets.end(),
                                                                     [&](const auto& t) { return t.macro == macro; }),
                                                      mod.targets.end());
                        },
                        "stop the modulation");
                });
                m.showMenuAsync(juce::PopupMenu::Options());
            }
    }

    void setAmount(int macro, float amount) {
        panel_.edit(
            [&](RackSpec& s) {
                for (auto& mod : s.modulators)
                    if (mod.id == id_)
                        for (auto& t : mod.targets)
                            if (t.macro == macro) t.amount = amount;
            },
            "set the amount");
    }

    void targetMenu() {
        juce::PopupMenu m;
        m.addSectionHeader("Modulate");
        const auto* mod = panel_.spec_.modulator(id_);
        for (size_t i = 0; i < panel_.spec_.macros.size(); ++i) {
            bool already = false;
            if (mod)
                for (const auto& t : mod->targets) already = already || t.macro == static_cast<int>(i);
            const int macro = static_cast<int>(i);
            m.addItem(macroName(macro), !already, already, [p = &panel_, id = id_, macro] {
                p->edit(
                    [&](RackSpec& s) {
                        for (auto& x : s.modulators)
                            if (x.id == id) x.targets.push_back({macro, 0.5f});
                    },
                    "add the modulation");
            });
        }
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(addTarget_));
    }

    RackPanel& panel_;
    std::string id_, type_;
    juce::String help_;
    bool updating_ = false;
    std::vector<Setting> settings_;
    std::vector<std::string> stepIds_;
    std::unique_ptr<StepBars> steps_;
    std::vector<Target> targets_;
    juce::TextButton addTarget_{"+"};
    juce::Rectangle<int> helpArea_, targetsArea_, targetsLabel_;
    int targetsLine_ = 0;
};

// ------------------------------------------------------------------ DeviceTile

class RackPanel::DeviceTile final : public juce::Component, public juce::DragAndDropTarget {
public:
    DeviceTile(RackPanel& panel, const RackSpec::Device& d, bool instrumentChain, bool first)
        : panel_(panel), id_(d.id), plugin_(d.spec.kind == "plugin") {
        (void)instrumentChain;
        (void)first;
        const std::string prefix = d.id + ".";
        for (const auto& p : panel_.params_) {
            if (p.info.id.rfind(prefix, 0) != 0 || p.info.id == d.id + ".on") continue;
            if (title_.isEmpty()) title_ = juce::String(p.info.name).upToFirstOccurrenceOf(": ", false, false);
            addKnob(p);
        }
        if (title_.isEmpty()) title_ = d.spec.name.empty() ? juce::String(d.spec.kind) : juce::String(d.spec.name);
        if (auto it = panel_.errors_.find(d.id); it != panel_.errors_.end()) error_ = it->second;
        // Key knobs: the same guess as a device card (well-known names
        // first, skipping meters and editor buttons).
        std::vector<ParameterValueInfo> named;
        for (const auto& k : knobs_) {
            ParameterValueInfo p;
            p.info.id = k.paramId;
            p.info.name = k.label.toStdString();
            named.push_back(p);
        }
        const auto keys = guessKeyKnobs(named, kTileKeys);
        for (auto& k : knobs_)
            if (std::find(keys.begin(), keys.end(), k.paramId) != keys.end()) {
                k.key = true;
                ++keys_;
            }
        power_.setClickingTogglesState(true);
        setRole(power_, "accent");
        power_.setTooltip("Device on or off");
        power_.onClick = [this] {
            std::string error;
            panel_.host_.session->setParameter(panel_.host_.strip, panel_.host_.slot, id_ + ".on", power_.getToggleState() ? 1.0f : 0.0f,
                                               error);
        };
        addAndMakeVisible(power_);
        more_.onClick = [this] {
            all_ = !all_;
            more_.setIcon(all_ ? "collapse" : "expand");
            panel_.resized();
        };
        more_.setTooltip("Show all of its controls, or only the key ones");
        addChildComponent(more_);
        more_.setVisible(static_cast<int>(knobs_.size()) > keys_);
        menu_.onClick = [this] { menu(); };
        addAndMakeVisible(menu_);
        setWantsKeyboardFocus(true);
    }

    // Click selects it (Delete or Backspace then takes it out); drag it to
    // another place in the chain.
    void mouseDown(const juce::MouseEvent&) override {
        dragged_ = false;
        panel_.selectedDevice_ = id_;
        for (auto& t : panel_.tiles_) t->repaint();
        grabKeyboardFocus();
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (panel_.host_.locked || dragged_ || e.getDistanceFromDragStart() < 6) return;
        dragged_ = true;
        if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor(this))
            c->startDragging("rackdev:" + juce::String(id_), this);
    }
    bool keyPressed(const juce::KeyPress& key) override {
        if ((key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) && !panel_.host_.locked) {
            remove(panel_, id_);
            return true;
        }
        return false;
    }
    void focusLost(FocusChangeType) override { repaint(); }
    bool isInterestedInDragSource(const SourceDetails& d) override {
        return !panel_.host_.locked && d.description.toString().startsWith("rackdev:") && d.sourceComponent.get() != this;
    }
    void itemDragEnter(const SourceDetails& d) override { itemDragMove(d); }
    void itemDragMove(const SourceDetails& d) override {
        const int zone = d.localPosition.x < getWidth() / 2 ? -1 : 1;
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
        const bool after = dropZone_ > 0;
        dropZone_ = 0;
        repaint();
        const std::string moving = d.description.toString().fromFirstOccurrenceOf("rackdev:", false, false).toStdString();
        const std::string target = id_;
        panel_.selectedDevice_ = moving;
        panel_.edit(
            [moving, target, after](RackSpec& s) {
                for (auto& c : s.chains) {
                    auto from = std::find_if(c.devices.begin(), c.devices.end(), [&](const auto& x) { return x.id == moving; });
                    if (from == c.devices.end()) continue;
                    auto dev = *from;
                    c.devices.erase(from);
                    auto to = std::find_if(c.devices.begin(), c.devices.end(), [&](const auto& x) { return x.id == target; });
                    if (to == c.devices.end()) return;  // not in the same chain
                    c.devices.insert(after ? std::next(to) : to, dev);
                    return;
                }
            },
            "move the device");
    }
    void paintOverChildren(juce::Graphics& g) override {
        const auto& t = T();
        if (panel_.selectedDevice_ == id_) {
            g.setColour(t.accent);
            g.drawRoundedRectangle(getLocalBounds().reduced(2).toFloat(), t.radius, 2.0f);
        }
        if (dropZone_ != 0) {
            auto r = getLocalBounds();
            g.setColour(t.accent);
            g.fillRect(dropZone_ < 0 ? r.removeFromLeft(4) : r.removeFromRight(4));
        }
    }

    static void remove(RackPanel& panel, const std::string& id) {
        panel.edit(
            [id](RackSpec& s) {
                for (auto& c : s.chains) {
                    auto it = std::find_if(c.devices.begin(), c.devices.end(), [&](const auto& d) { return d.id == id; });
                    if (it == c.devices.end()) continue;
                    c.devices.erase(it);
                    for (auto& mac : s.macros)
                        mac.maps.erase(std::remove_if(mac.maps.begin(), mac.maps.end(), [&](const auto& p) { return p.device == id; }),
                                       mac.maps.end());
                    return;
                }
            },
            "remove the device");
    }

    int preferredWidth(int height) const {
        const int rows = std::max(1, (height - kTileHeader - 10) / kKnobH);
        const int n = shown();
        return std::max(160, ((n + rows - 1) / rows) * kKnobW + 12);
    }

    void update(const std::vector<ParameterValueInfo>& params, const std::pair<std::string, std::string>& learning) {
        updating_ = true;
        if (auto* on = findParam(params, id_ + ".on")) {
            const bool off = on->value < 0.5f;
            power_.setToggleState(!off, juce::dontSendNotification);
            if (off != off_) {
                off_ = off;
                for (auto& k : knobs_) k.slider->setAlpha(off_ ? 0.45f : 1.0f);
                repaint();
            }
        }
        for (auto& k : knobs_) {
            if (auto* p = findParam(params, k.paramId))
                if (!k.slider->isMouseButtonDown()) k.slider->setValue(p->value, juce::dontSendNotification);
            const bool on = learning.first == panel_.host_.strip && learning.second == k.target;
            if (k.slider->highlighted != on) {
                k.slider->highlighted = on;
                k.slider->repaint();
            }
        }
        updating_ = false;
    }

    void paint(juce::Graphics& g) override {
        const auto& t = T();
        auto r = getLocalBounds().reduced(2).toFloat();
        g.setColour(t.panel);
        g.fillRoundedRectangle(r, t.radius);
        g.setColour(t.border);
        g.drawRoundedRectangle(r, t.radius, t.borderWidth);
        g.setColour(t.panelAlt);
        g.fillRoundedRectangle(header_.toFloat(), t.radius);
        g.setColour(off_ ? t.textDim : t.text);
        g.setFont(t.font(t.fontSize - 1.0f, true));
        g.drawText(title_, titleArea_, juce::Justification::centredLeft, true);
        if (error_.isNotEmpty()) {
            g.setColour(t.error);
            g.setFont(t.font(t.smallFontSize));
            g.drawFittedText(error_, getLocalBounds().reduced(8).withTrimmedTop(kTileHeader + 4), juce::Justification::topLeft, 4);
        }
        g.setFont(t.font(std::max(9.0f, t.smallFontSize - 1.0f)));
        for (const auto& k : knobs_) {
            if (!k.slider->isVisible()) continue;
            g.setColour(k.mapped ? t.accent : t.textDim);
            g.drawText(k.label, k.labelArea.reduced(3, 0), juce::Justification::centredTop, true);
        }
    }

    void resized() override {
        auto r = getLocalBounds().reduced(4);
        header_ = r.removeFromTop(kTileHeader);
        auto hb = header_.reduced(2);
        power_.setBounds(hb.removeFromLeft(22));
        hb.removeFromLeft(4);
        menu_.setBounds(hb.removeFromRight(22));
        if (more_.isVisible()) more_.setBounds(hb.removeFromRight(22));
        titleArea_ = hb;
        r.removeFromTop(4);
        if (error_.isNotEmpty()) r.removeFromTop(30);
        const int rows = std::max(1, r.getHeight() / kKnobH);
        int n = 0;
        for (auto& k : knobs_) {
            const bool show = all_ || k.key;
            k.slider->setVisible(show);
            if (!show) continue;
            const int col = n / rows, row = n % rows;
            ++n;
            auto cell = juce::Rectangle<int>(r.getX() + col * kKnobW, r.getY() + row * kKnobH, kKnobW, kKnobH);
            k.labelArea = cell.removeFromBottom(kLabelH);
            k.slider->setBounds(cell.reduced(8, 2));
        }
    }

    void mouseDoubleClick(const juce::MouseEvent&) override {
        if (plugin_ && panel_.host_.openDeviceEditor) panel_.host_.openDeviceEditor(id_);
    }

    // Marks knobs that a macro moves (their labels light up).
    void setMapped(const RackSpec& spec) {
        for (auto& k : knobs_) {
            k.mapped = false;
            for (const auto& m : spec.macros)
                for (const auto& p : m.maps)
                    if (p.device == id_ && id_ + "." + p.param == k.paramId) k.mapped = true;
        }
    }

private:
    struct Knob {
        std::string paramId;  // "d3.cutoff"
        std::string target;   // "param:SLOT:d3.cutoff"
        juce::String label;
        float min = 0.0f, max = 1.0f;
        bool key = false, mapped = false;
        std::unique_ptr<ControlSlider> slider;
        juce::Rectangle<int> labelArea;
    };

    int shown() const {
        int n = 0;
        for (const auto& k : knobs_) n += all_ || k.key ? 1 : 0;
        return n;
    }

    void addKnob(const ParameterValueInfo& p) {
        Knob k;
        k.paramId = p.info.id;
        k.target = "param:" + std::to_string(panel_.host_.slot) + ":" + p.info.id;
        k.label = shortName(p.info.name);
        k.min = p.info.min;
        k.max = p.info.max > p.info.min ? p.info.max : p.info.min + 1.0f;
        ControlSpec c;
        c.id = c.target = k.target;
        c.label = k.label.toStdString();
        c.rangeFrom(p.info);
        k.slider = std::make_unique<ControlSlider>();
        k.slider->configure(c, false);
        if (!p.info.unit.empty())
            k.slider->textFromValueFunction = [info = p.info](double v) { return formatParameter(info, v); };
        auto* s = k.slider.get();
        const std::string pid = p.info.id;
        s->onValueChange = [this, s, pid] {
            if (updating_) return;
            std::string error;
            panel_.host_.session->setParameter(panel_.host_.strip, panel_.host_.slot, pid, static_cast<float>(s->getValue()), error);
        };
        s->onMenu = [this, pid] { knobMenu(pid); };
        addChildComponent(*k.slider);
        knobs_.push_back(std::move(k));
    }

    // Right-click a device knob: map it to a macro, learn it, pin it.
    void knobMenu(const std::string& pid) {
        const Knob* knob = nullptr;
        for (const auto& k : knobs_)
            if (k.paramId == pid) knob = &k;
        if (!knob) return;
        const bool open = !panel_.host_.locked;
        const std::string param = pid.substr(id_.size() + 1);
        juce::PopupMenu m, macros;
        m.addSectionHeader(knob->label);
        for (size_t i = 0; i < panel_.spec_.macros.size(); ++i) {
            const auto& mac = panel_.spec_.macros[i];
            bool mapped = false;
            for (const auto& p : mac.maps) mapped |= p.device == id_ && p.param == param;
            const juce::String name = mac.name.empty() ? "Macro " + juce::String(static_cast<int>(i) + 1) : juce::String(mac.name);
            macros.addItem(100 + static_cast<int>(i), name, open, mapped);
        }
        m.addSubMenu("Map to macro", macros, open);
        m.addItem(5, knob->key ? "Hide when collapsed" : "Show when collapsed");
        m.addItem(6, "Type a value...");
        addControlItems(m, *panel_.host_.session, panel_.host_.strip, knob->target, panel_.host_.locked);
        m.showMenuAsync(juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<DeviceTile>(this), pid, param,
                                                     target = knob->target, lo = knob->min, hi = knob->max](int r) {
            if (!safe || r <= 0) return;
            if (r >= 9000) {
                handleControlItem(r, *safe->panel_.host_.session, safe->panel_.host_.strip, target, safe->panel_.host_.log);
            } else if (r == 5) {
                for (auto& k : safe->knobs_)
                    if (k.paramId == pid) k.key = !k.key;
                safe->panel_.resized();
            } else if (r == 6) {
                for (auto& k : safe->knobs_)
                    if (k.paramId == pid && k.slider)
                        askSliderValue(*k.slider, k.label, [safe, pid](double v) {
                            if (!safe) return;
                            for (auto& knob : safe->knobs_)
                                if (knob.paramId == pid && knob.slider) knob.slider->setValue(v, juce::sendNotificationSync);
                        });
            } else if (r >= 100) {
                const auto macro = static_cast<size_t>(r - 100);
                const std::string dev = safe->id_;
                safe->panel_.edit(
                    [=](RackSpec& s) {
                        if (macro >= s.macros.size()) return;
                        auto& maps = s.macros[macro].maps;
                        auto it = std::find_if(maps.begin(), maps.end(), [&](const auto& p) { return p.device == dev && p.param == param; });
                        if (it != maps.end()) maps.erase(it);  // a second pick takes it off
                        else maps.push_back({dev, param, lo, hi});
                    },
                    "map the knob");
            }
        });
    }

    void menu() {
        const bool open = !panel_.host_.locked;
        juce::PopupMenu m;
        m.addSectionHeader(title_);
        if (plugin_) m.addItem(1, "Open its window");
        m.addItem(2, "Move left", open);
        m.addItem(3, "Move right", open);
        m.addSeparator();
        m.addItem(4, "Remove", open);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(menu_), [safe = juce::Component::SafePointer<DeviceTile>(this)](int r) {
            if (!safe || r <= 0) return;
            auto& panel = safe->panel_;
            const std::string id = safe->id_;
            if (r == 1) {
                if (panel.host_.openDeviceEditor) panel.host_.openDeviceEditor(id);
                return;
            }
            panel.edit(
                [id, r](RackSpec& s) {
                    for (auto& c : s.chains) {
                        auto it = std::find_if(c.devices.begin(), c.devices.end(), [&](const auto& d) { return d.id == id; });
                        if (it == c.devices.end()) continue;
                        const auto at = it - c.devices.begin();
                        if (r == 4) {
                            c.devices.erase(it);
                            for (auto& mac : s.macros)
                                mac.maps.erase(std::remove_if(mac.maps.begin(), mac.maps.end(), [&](const auto& p) { return p.device == id; }),
                                               mac.maps.end());
                        } else if (r == 2 && at > 0) {
                            std::swap(c.devices[static_cast<size_t>(at)], c.devices[static_cast<size_t>(at - 1)]);
                        } else if (r == 3 && static_cast<size_t>(at + 1) < c.devices.size()) {
                            std::swap(c.devices[static_cast<size_t>(at)], c.devices[static_cast<size_t>(at + 1)]);
                        }
                        return;
                    }
                },
                r == 4 ? "remove the device" : "move the device");
        });
    }

    RackPanel& panel_;
    std::string id_;
    bool plugin_;
    bool dragged_ = false;
    int dropZone_ = 0;
    bool updating_ = false, off_ = false, all_ = false;
    int keys_ = 0;
    juce::String title_, error_;
    std::vector<Knob> knobs_;
    IconButton power_{"power", "On or off"};
    IconButton more_{"expand", "More"};
    IconButton menu_{"dots", "More"};
    juce::Rectangle<int> header_, titleArea_;
};

// ------------------------------------------------------------------ RackPanel

RackPanel::RackPanel(Host host, const RackSpec& spec, std::map<std::string, std::string> errors,
                     const std::vector<ParameterValueInfo>& params)
    : host_(std::move(host)), spec_(spec), errors_(std::move(errors)), params_(params) {
    for (size_t i = 0; i < spec_.chains.size(); ++i) {
        auto row = std::make_unique<ChainRow>(*this, spec_.chains[i], static_cast<int>(i));
        addAndMakeVisible(*row);
        rows_.push_back(std::move(row));
    }
    if (host_.selectedChain && !spec_.chain(*host_.selectedChain))
        *host_.selectedChain = spec_.chains.empty() ? std::string() : spec_.chains.front().id;
    addChain_.setTooltip(spec_.type == "instrument" ? "Add a chain: another instrument to layer or split"
                                                    : "Add a chain: another path the audio takes side by side");
    addChain_.onClick = [this] { addChain(); };
    addChain_.setEnabled(!host_.locked && spec_.chains.size() < static_cast<size_t>(RackSpec::kMaxChains));
    addAndMakeVisible(addChain_);
    chainsTab_.setClickingTogglesState(false);
    chainsTab_.onClick = [this] { showMods(false); };
    modsTab_.onClick = [this] { showMods(true); };
    if (!spec_.modulators.empty()) modsTab_.setButtonText("Modulators (" + juce::String(spec_.modulators.size()) + ")");
    modsTab_.setTooltip("LFOs, random, steps, envelopes, followers and signals that move the macros by themselves");
    addAndMakeVisible(chainsTab_);
    addAndMakeVisible(modsTab_);
    addMod_.setTooltip("Add a modulator (LFO, random, steps, envelope, follower or signal input) that moves macros by itself");
    addMod_.setEnabled(!host_.locked && spec_.modulators.size() < static_cast<size_t>(RackSpec::kMaxModulators));
    addMod_.onClick = [this] {
        juce::PopupMenu m;
        for (const auto& type : RackSpec::modulatorTypes())
            m.addItem(juce::String(modTitle(type)) + "  -  " + modHelp(type), [safe = juce::Component::SafePointer<RackPanel>(this), type] {
                if (safe) safe->addModulator(type);
            });
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(addMod_));
    };
    addChildComponent(addMod_);
    if (host_.selectedMod && !spec_.modulator(*host_.selectedMod))
        *host_.selectedMod = spec_.modulators.empty() ? std::string() : spec_.modulators.front().id;
    addDevice_.setTooltip("Add a device to the end of this chain. Drag devices to reorder them; click one and press Delete to take it out.");
    addDevice_.onClick = [this] {
        const auto* c = selected();
        if (!c || !host_.chooseDevice) return;
        const bool instrument = spec_.type == "instrument" && c->devices.empty();
        const std::string chainId = c->id;
        host_.chooseDevice(instrument, addDevice_, [safe = juce::Component::SafePointer<RackPanel>(this), chainId](const SlotSpec& d) {
            if (!safe || d.empty()) return;
            safe->edit(
                [&](RackSpec& s) {
                    if (auto* c = s.chain(chainId)) c->devices.push_back({s.newId("d"), d});
                },
                "add the device");
        });
    };
    addChildComponent(addDevice_);
    rebuildDevices();
    rebuildMods();
}

void RackPanel::showMods(bool on) {
    if (host_.showMods) *host_.showMods = on;
    if (host_.onShowMods) host_.onShowMods(on);
    rebuildDevices();
    rebuildMods();
}

const RackSpec::Modulator* RackPanel::selectedModulator() const {
    if (!host_.selectedMod) return spec_.modulators.empty() ? nullptr : &spec_.modulators.front();
    return spec_.modulator(*host_.selectedMod);
}

void RackPanel::rebuildMods() {
    modRows_.clear();
    modEditor_.reset();
    const bool shown = modsShown();
    for (auto& r : rows_) r->setVisible(!shown);
    addChain_.setVisible(!shown);
    addMod_.setVisible(shown);
    for (auto& t : tiles_) t->setVisible(!shown);
    if (shown) {
        addDevice_.setVisible(false);
        for (size_t i = 0; i < spec_.modulators.size(); ++i) {
            auto row = std::make_unique<ModRow>(*this, spec_.modulators[i], static_cast<int>(i));
            addAndMakeVisible(*row);
            modRows_.push_back(std::move(row));
        }
        if (const auto* m = selectedModulator()) {
            modEditor_ = std::make_unique<ModEditor>(*this, *m);
            addAndMakeVisible(*modEditor_);
        }
    }
    const auto& t = T();
    chainsTab_.setColour(juce::TextButton::buttonColourId, shown ? t.panelAlt : t.selection.withAlpha(0.35f));
    modsTab_.setColour(juce::TextButton::buttonColourId, shown ? t.selection.withAlpha(0.35f) : t.panelAlt);
    resized();
    repaint();
}

void RackPanel::addModulator(const std::string& type) {
    std::string newId;
    edit(
        [&](RackSpec& s) {
            RackSpec::Modulator m;
            m.id = s.newId("m");
            m.type = type;
            // Start on the first macro, so it does something right away.
            if (!s.macros.empty()) m.targets.push_back({0, 0.5f});
            newId = m.id;
            s.modulators.push_back(m);
        },
        "add a modulator");
    if (host_.selectedMod && !newId.empty()) *host_.selectedMod = newId;
}

RackPanel::~RackPanel() = default;

const RackSpec::Chain* RackPanel::selected() const {
    if (!host_.selectedChain) return spec_.chains.empty() ? nullptr : &spec_.chains.front();
    return spec_.chain(*host_.selectedChain);
}

void RackPanel::rebuildDevices() {
    tiles_.clear();
    const auto* c = selected();
    addDevice_.setVisible(c != nullptr && !modsShown());
    addDevice_.setEnabled(!host_.locked && c && c->devices.size() < static_cast<size_t>(RackSpec::kMaxDevices));
    if (c && !modsShown())
        for (size_t i = 0; i < c->devices.size(); ++i) {
            auto t = std::make_unique<DeviceTile>(*this, c->devices[i], spec_.type == "instrument", i == 0);
            t->setMapped(spec_);
            addAndMakeVisible(*t);
            tiles_.push_back(std::move(t));
        }
    resized();
}

int RackPanel::preferredWidth(int height) const {
    int w = kListW + 10;
    if (modsShown()) return w + (modEditor_ ? modEditor_->preferredWidth(height) : 260) + 10;
    for (const auto& t : tiles_) w += t->preferredWidth(height) + 4;
    return w + 44;
}

void RackPanel::update(const std::vector<ParameterValueInfo>& params, const std::pair<std::string, std::string>& learning) {
    params_ = params;
    for (auto& r : rows_) r->update(params);
    for (auto& t : tiles_) t->update(params, learning);
    for (auto& r : modRows_) r->update(params);
    if (modEditor_) {
        modEditor_->update(params, learning);
    }
}

void RackPanel::paint(juce::Graphics& g) {
    const auto& t = T();
    g.setColour(t.window.withAlpha(0.35f));
    g.fillRoundedRectangle(listArea_.toFloat(), t.radius);
    g.setColour(t.border);
    g.drawVerticalLine(listArea_.getRight() + 4, static_cast<float>(listArea_.getY()), static_cast<float>(listArea_.getBottom()));
    if (modsShown()) {
        if (modRows_.empty()) {
            g.setColour(t.textDim);
            g.setFont(t.font(t.smallFontSize));
            g.drawFittedText("No modulators yet", devicesArea_.reduced(8), juce::Justification::centredLeft, 1);
        }
        return;
    }
    if (tiles_.empty() && selected()) {
        g.setColour(t.textDim);
        g.setFont(t.font(t.smallFontSize));
        g.drawFittedText("Empty chain", devicesArea_.withTrimmedRight(40).reduced(8), juce::Justification::centredLeft, 1);
    }
}

void RackPanel::resized() {
    auto r = getLocalBounds();
    listArea_ = r.removeFromLeft(kListW);
    auto list = listArea_.reduced(3);
    auto tabs = list.removeFromTop(24);
    chainsTab_.setBounds(tabs.removeFromLeft(tabs.getWidth() * 2 / 5));
    modsTab_.setBounds(tabs);
    list.removeFromTop(4);
    addChain_.setBounds(list.removeFromBottom(24));
    addMod_.setBounds(addChain_.getBounds());
    list.removeFromBottom(3);
    if (modsShown()) {
        for (auto& row : modRows_) row->setBounds(list.removeFromTop(kRowH + 4));
    } else {
        for (auto& row : rows_) row->setBounds(list.removeFromTop(kRowH));
    }
    r.removeFromLeft(10);
    devicesArea_ = r;
    if (modsShown()) {
        if (modEditor_) modEditor_->setBounds(r);
        return;
    }
    int x = r.getX();
    for (auto& t : tiles_) {
        const int w = t->preferredWidth(r.getHeight());
        t->setBounds(x, r.getY(), w, r.getHeight());
        x += w + 4;
    }
    addDevice_.setBounds(x + 2, r.getY() + 4, 34, 34);
}

void RackPanel::edit(const std::function<void(RackSpec&)>& change, const char* what) {
    RackSpec next = spec_;
    change(next);
    std::string error;
    if (!host_.session->setRack(host_.strip, host_.slot, next, error) && host_.log)
        host_.log("Rack: could not " + juce::String(what) + ": " + juce::String(error));
}

void RackPanel::addChain() {
    std::string newId;
    edit(
        [&](RackSpec& s) {
            RackSpec::Chain c;
            c.id = s.newId("c");
            c.name = "Chain " + std::to_string(s.chains.size() + 1);
            newId = c.id;
            s.chains.push_back(c);
        },
        "add a chain");
    if (host_.selectedChain && !newId.empty()) *host_.selectedChain = newId;
}

void RackPanel::renameChain(const std::string& chainId) {
    const auto* c = spec_.chain(chainId);
    if (!c) return;
    prompt_ = std::make_unique<juce::AlertWindow>("Rename chain", "", juce::MessageBoxIconType::NoIcon);
    prompt_->addTextEditor("name", juce::String(c->name));
    prompt_->addButton("Rename", 1, juce::KeyPress(juce::KeyPress::returnKey));
    prompt_->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    prompt_->enterModalState(true, juce::ModalCallbackFunction::create([safe = juce::Component::SafePointer<RackPanel>(this), chainId](int r) {
        if (!safe || r != 1 || !safe->prompt_) return;
        const auto name = safe->prompt_->getTextEditorContents("name").trim().toStdString();
        safe->edit(
            [&](RackSpec& s) {
                if (auto* c = s.chain(chainId)) c->name = name;
            },
            "rename the chain");
    }));
}

void RackPanel::editZone(const std::string& chainId, const char* which, juce::Component& target) {
    const auto* c = spec_.chain(chainId);
    if (!c) return;
    const std::string w = which;
    int lo = c->selectLo, hi = c->selectHi, min = 0;
    juce::String title = "Chain select";
    std::function<juce::String(double)> fmt = [](double v) { return juce::String(juce::roundToInt(v)); };
    if (w == "keys") {
        lo = c->keyLo;
        hi = c->keyHi;
        title = "Keys";
        fmt = [](double v) { return noteName(juce::roundToInt(v)); };
    } else if (w == "velocities") {
        lo = c->velLo;
        hi = c->velHi;
        min = 1;
        title = "Velocities";
    }
    auto editor = std::make_unique<RangeEditor>(
        title, min, 127, lo, hi, 1.0, fmt, [safe = juce::Component::SafePointer<RackPanel>(this), chainId, w](double a, double b) {
            if (!safe) return;
            safe->edit(
                [&](RackSpec& s) {
                    auto* c = s.chain(chainId);
                    if (!c) return;
                    const int x = juce::roundToInt(a), y = juce::roundToInt(b);
                    if (w == "keys") {
                        c->keyLo = x;
                        c->keyHi = y;
                    } else if (w == "velocities") {
                        c->velLo = x;
                        c->velHi = y;
                    } else {
                        c->selectLo = x;
                        c->selectHi = y;
                    }
                },
                "change the zone");
        });
    juce::CallOutBox::launchAsynchronously(std::move(editor), target.getScreenBounds(), nullptr);
}

void RackPanel::macroMenu(int macro, std::function<void(juce::PopupMenu&)> addStandardItems, std::function<void(int)> standardResult) {
    if (macro < 0 || static_cast<size_t>(macro) >= spec_.macros.size()) return;
    const auto& mac = spec_.macros[static_cast<size_t>(macro)];
    const bool open = !host_.locked;
    juce::PopupMenu m;
    m.addSectionHeader(mac.name.empty() ? "Macro " + juce::String(macro + 1) : juce::String(mac.name));
    m.addItem(1, "Rename...", open);
    if (mac.maps.empty()) {
        m.addItem(2, "Nothing mapped yet: right-click a device knob and pick Map to macro", false);
    } else {
        for (size_t i = 0; i < mac.maps.size(); ++i) {
            const auto& p = mac.maps[i];
            juce::String label = juce::String(p.device) + " " + juce::String(p.param);
            if (auto* info = findParam(params_, p.device + "." + p.param)) label = juce::String(info->info.name);
            juce::PopupMenu sub;
            sub.addItem(1000 + static_cast<int>(i), "Range...", open);
            sub.addItem(2000 + static_cast<int>(i), "Remove", open);
            m.addSubMenu(label, sub);
        }
    }
    m.addSeparator();
    if (addStandardItems) addStandardItems(m);
    m.showMenuAsync(juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<RackPanel>(this), macro, standardResult](int r) {
        if (!safe || r <= 0) return;
        const auto mi = static_cast<size_t>(macro);
        if (r == 1) {
            safe->prompt_ = std::make_unique<juce::AlertWindow>("Rename macro", "", juce::MessageBoxIconType::NoIcon);
            safe->prompt_->addTextEditor("name", juce::String(safe->spec_.macros[mi].name));
            safe->prompt_->addButton("Rename", 1, juce::KeyPress(juce::KeyPress::returnKey));
            safe->prompt_->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
            safe->prompt_->enterModalState(true, juce::ModalCallbackFunction::create([safe, mi](int rr) {
                if (!safe || rr != 1 || !safe->prompt_) return;
                const auto name = safe->prompt_->getTextEditorContents("name").trim().toStdString();
                safe->edit(
                    [&](RackSpec& s) {
                        if (mi < s.macros.size()) s.macros[mi].name = name;
                    },
                    "rename the macro");
            }));
        } else if (r >= 2000 && r < 3000) {
            const auto i = static_cast<size_t>(r - 2000);
            safe->edit(
                [&](RackSpec& s) {
                    if (mi < s.macros.size() && i < s.macros[mi].maps.size()) s.macros[mi].maps.erase(s.macros[mi].maps.begin() + static_cast<long>(i));
                },
                "remove the mapping");
        } else if (r >= 1000 && r < 2000) {
            const auto i = static_cast<size_t>(r - 1000);
            const auto& p = safe->spec_.macros[mi].maps[i];
            float lo = 0.0f, hi = 1.0f;
            juce::String name = juce::String(p.param);
            if (auto* info = findParam(safe->params_, p.device + "." + p.param)) {
                lo = info->info.min;
                hi = info->info.max > lo ? info->info.max : lo + 1.0f;
                name = juce::String(info->info.name);
            }
            const double step = (hi - lo) / 1000.0;
            auto editor = std::make_unique<RangeEditor>(
                name, lo, hi, std::clamp(std::min(p.min, p.max), lo, hi), std::clamp(std::max(p.min, p.max), lo, hi), step,
                [range = hi - lo](double v) { return juce::String(v, range >= 100 ? 0 : range >= 10 ? 1 : 2); },
                [safe, mi, i](double a, double b) {
                    if (!safe) return;
                    safe->edit(
                        [&](RackSpec& s) {
                            if (mi >= s.macros.size() || i >= s.macros[mi].maps.size()) return;
                            auto& map = s.macros[mi].maps[i];
                            const bool inverted = map.min > map.max;
                            map.min = static_cast<float>(inverted ? b : a);
                            map.max = static_cast<float>(inverted ? a : b);
                        },
                        "set the range");
                });
            juce::CallOutBox::launchAsynchronously(std::move(editor), safe->getScreenBounds().withSizeKeepingCentre(10, 10), nullptr);
        } else if (standardResult) {
            standardResult(r);
        }
    });
}

}  // namespace signalbox::app
