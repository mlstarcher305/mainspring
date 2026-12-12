// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "ModulationPanel.h"

#include <algorithm>
#include <cmath>

#include "Theme.h"
#include "signalbox/Modulator.h"

namespace signalbox::app {

namespace {

const Theme& T() { return Theme::current(); }

constexpr int kListW = 132;
constexpr int kRowH = 24;
constexpr int kHeadH = 26;
constexpr int kKnobW = 76;
constexpr int kKnobH = 58;
constexpr int kLabelH = 13;

juce::String modTitle(const ModulatorInfo& m) {
    if (!m.name.empty()) return juce::String(m.name);
    ModType t = ModType::Lfo;
    modTypeFrom(m.type, t);
    return juce::String(modTypeTitle(t)) + " " + juce::String(m.id.size() > 1 ? m.id.substr(1) : m.id);
}

bool bipolar(const ModulatorInfo& m) { return m.type == "lfo" || m.type == "random"; }

}  // namespace

// The bars of a step modulator: drag across them to set each step.
class ModulationPanel::Steps final : public juce::Component, public juce::SettableTooltipClient {
public:
    std::function<void(int step, float value)> onSet;
    void setValues(std::vector<float> v) {
        if (v == values_) return;
        values_ = std::move(v);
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
            g.setColour(t.accent.withAlpha(0.7f));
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
};

ModulationPanel::ModulationPanel(Session& session, std::string strip, bool locked, Log log)
    : session_(session), strip_(std::move(strip)), locked_(locked), log_(std::move(log)) {
    add_.onClick = [this] {
        juce::PopupMenu m;
        addTypeItems(m, session_, strip_, log_);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(add_));
    };
    add_.setEnabled(!locked_);
    addAndMakeVisible(add_);
    power_.setClickingTogglesState(true);
    setRole(power_, "accent");
    power_.onClick = [this] { set("on", power_.getToggleState() ? 1.0f : 0.0f); };
    addAndMakeVisible(power_);
    remove_.onClick = [this] {
        std::string error;
        if (!session_.removeModulator(strip_, selected_, error) && log_) log_("Modulation: " + juce::String(error));
    };
    remove_.setEnabled(!locked_);
    addAndMakeVisible(remove_);
    addRoute_.onClick = [this] { targetMenu(); };
    addRoute_.setEnabled(!locked_);
    addAndMakeVisible(addRoute_);
    source_.onChange = [this] { sourceChanged(); };
    source_.setEnabled(!locked_);
    addChildComponent(source_);
    update();
}

ModulationPanel::~ModulationPanel() = default;

void ModulationPanel::addTypeItems(juce::PopupMenu& m, Session& session, const std::string& strip, Log log) {
    const bool full = session.modulators(strip).size() >= static_cast<size_t>(kMaxStripMods);
    for (const auto& name : modTypeNames()) {
        ModType t = ModType::Lfo;
        modTypeFrom(name, t);
        m.addItem(modTypeTitle(t), !full, false, [&session, strip, name, log] {
            std::string error;
            if (session.addModulator(strip, name, error).empty() && log) log("Modulation: " + juce::String(error));
        });
    }
}

const ModulatorInfo* ModulationPanel::chosen() const {
    for (const auto& m : mods_)
        if (m.id == selected_) return &m;
    return nullptr;
}

juce::String ModulationPanel::deviceName(int slot) const {
    const auto state = session_.state();
    for (const auto& t : state.tracks)
        if (t.id == strip_ && slot >= 0 && static_cast<size_t>(slot) < t.slots.size()) {
            const auto& sl = t.slots[static_cast<size_t>(slot)];
            return juce::String(sl.loadedName.empty() ? sl.spec.name : sl.loadedName);
        }
    for (const auto& b : session_.buses())
        if (b.id == strip_)
            for (const auto& sl : b.slots)
                if (sl.index == slot) return juce::String(sl.loadedName.empty() ? sl.name : sl.loadedName);
    return "Slot " + juce::String(slot);
}

juce::String ModulationPanel::targetName(const std::string& target) const {
    if (target == "gain") return "Volume";
    if (target == "pan") return "Pan";
    if (target.rfind("send:", 0) == 0) return "Send " + juce::String(target[5] - '0' + 1);
    if (target.rfind("intensity:", 0) == 0) {
        for (const auto& g : session_.groups())
            if (g.id == target.substr(10)) return juce::String(g.name) + " intensity";
        return "Intensity";
    }
    const auto colon = target.find(':', 6);
    if (target.rfind("param:", 0) != 0 || colon == std::string::npos) return juce::String(target);
    const int slot = std::atoi(target.substr(6, colon - 6).c_str());
    const std::string id = target.substr(colon + 1);
    for (const auto& p : session_.parameters(strip_, slot))
        if (p.info.id == id) return juce::String(p.info.name);
    return juce::String(id);
}

void ModulationPanel::set(const std::string& setting, float value) {
    if (updating_) return;
    std::string error;
    if (!session_.setModulatorSetting(strip_, selected_, setting, value, error) && log_) log_("Modulation: " + juce::String(error));
}

void ModulationPanel::route(const std::string& target, float amount) {
    if (updating_) return;
    std::string error;
    if (!session_.routeModulator(strip_, selected_, target, amount, error) && log_) log_("Modulation: " + juce::String(error));
}

void ModulationPanel::targetMenu() {
    juce::PopupMenu m;
    auto safe = juce::Component::SafePointer<ModulationPanel>(this);
    auto item = [safe](juce::PopupMenu& menu, const juce::String& name, const std::string& target) {
        menu.addItem(name, [safe, target] {
            if (safe) safe->route(target, 0.5f);
        });
    };
    item(m, "Volume", "gain");
    item(m, "Pan", "pan");
    StripInfo info;
    session_.stripInfo(strip_, info);
    if (!info.sends.empty()) {
        juce::PopupMenu sends;
        for (int i = 0; i < static_cast<int>(info.sends.size()); ++i) item(sends, "Send " + juce::String(i + 1), "send:" + std::to_string(i));
        m.addSubMenu("Sends", sends);
    }
    // Groups of lights and other signals: their intensity.
    juce::PopupMenu lights;
    for (const auto& g : session_.groups())
        if (g.holdsSignal) item(lights, juce::String(g.name), "intensity:" + g.id);
    if (lights.getNumItems() > 0) m.addSubMenu("Intensity of", lights);
    bool any = false;
    for (int slot = 0; slot < static_cast<int>(info.slotBypass.size()); ++slot) {
        const auto params = session_.parameters(strip_, slot);
        if (params.empty()) continue;
        if (!any) m.addSeparator();
        any = true;
        juce::PopupMenu sub;
        int n = 0;
        for (const auto& p : params) {
            if (++n > 300) break;
            item(sub, juce::String(p.info.name), "param:" + std::to_string(slot) + ":" + p.info.id);
        }
        m.addSubMenu(deviceName(slot), sub);
    }
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(addRoute_));
}

void ModulationPanel::sourceChanged() {
    if (updating_) return;
    const int i = source_.getSelectedId() - 1;
    if (i < 0 || static_cast<size_t>(i) >= sourceIds_.size()) return;
    auto mods = session_.modulators(strip_);
    for (auto& m : mods)
        if (m.id == selected_) m.source = sourceIds_[static_cast<size_t>(i)];
    std::string error;
    if (!session_.setModulators(strip_, std::move(mods), error) && log_) log_("Modulation: " + juce::String(error));
}

void ModulationPanel::update() {
    mods_ = session_.modulators(strip_);
    if (!chosen()) selected_ = mods_.empty() ? std::string() : mods_.back().id;
    juce::String sig = juce::String(selected_) + (locked_ ? "|locked" : "");
    for (const auto& m : mods_) {
        sig << "|" << m.id << ":" << m.type << ":" << m.name << ":" << m.steps << ":" << m.source;
        for (const auto& r : m.routes) sig << "," << r.target;
    }
    if (const auto* c = chosen(); c && (c->type == "follower" || c->type == "signal")) {
        // The choices of what to listen to.
        const auto state = session_.state();
        for (const auto& t : state.tracks) {
            sig << "|" << t.id << t.name;
            if (c->type == "signal")
                for (const auto& l : t.signal.lanes) sig << "," << l.id;
        }
    }
    if (sig != signature_) {
        signature_ = sig;
        rebuild();
    }
    const auto* c = chosen();
    if (!c) return;
    updating_ = true;
    ModType type = ModType::Lfo;
    modTypeFrom(c->type, type);
    const auto infos = modSettings(type, c->steps);
    auto valueOf = [&](const std::string& id) {
        if (const auto it = c->settings.find(id); it != c->settings.end()) return it->second;
        for (const auto& p : infos)
            if (p.id == id) return p.defaultValue;
        return 0.0f;
    };
    power_.setToggleState(valueOf("on") >= 0.5f, juce::dontSendNotification);
    for (auto& s : settings_) {
        const float v = valueOf(s.id);
        if (s.slider && !s.slider->isMouseButtonDown()) s.slider->setValue(v, juce::dontSendNotification);
        if (s.box) s.box->setSelectedId(juce::roundToInt(v) + 1, juce::dontSendNotification);
    }
    if (steps_ && !steps_->isMouseButtonDown()) {
        std::vector<float> v;
        for (int i = 0; i < c->steps; ++i) v.push_back(valueOf("s" + std::to_string(i + 1)));
        steps_->setValues(std::move(v));
    }
    for (auto& r : routes_)
        for (const auto& mr : c->routes)
            if (mr.target == r.target && !r.slider->isMouseButtonDown()) r.slider->setValue(mr.amount, juce::dontSendNotification);
    updating_ = false;
    repaint(listArea_);  // the meters
}

void ModulationPanel::rebuild() {
    settings_.clear();
    routes_.clear();
    steps_.reset();
    sourceIds_.clear();
    source_.clear(juce::dontSendNotification);
    source_.setVisible(false);
    const auto* c = chosen();
    power_.setVisible(c != nullptr);
    remove_.setVisible(c != nullptr);
    addRoute_.setVisible(c != nullptr);
    if (!c) {
        resized();
        return;
    }
    ModType type = ModType::Lfo;
    modTypeFrom(c->type, type);
    for (const auto& p : modSettings(type, c->steps)) {
        if (p.id == "on") continue;
        if (p.id.size() > 1 && p.id[0] == 's' && std::isdigit(static_cast<unsigned char>(p.id[1]))) continue;
        Setting s;
        s.id = p.id;
        s.label = juce::String(p.name).upToFirstOccurrenceOf(" (", false, false);
        if (!p.choices.empty()) {
            s.box = std::make_unique<juce::ComboBox>();
            for (size_t k = 0; k < p.choices.size(); ++k) s.box->addItem(juce::String(p.choices[k]), static_cast<int>(k) + 1);
            auto* box = s.box.get();
            box->onChange = [this, box, id = p.id] { set(id, static_cast<float>(box->getSelectedId() - 1)); };
            addAndMakeVisible(*s.box);
        } else {
            ControlSpec spec;
            spec.id = spec.target = p.id;
            spec.label = p.name;
            spec.min = p.min;
            spec.max = p.max > p.min ? p.max : p.min + 1.0f;
            spec.defaultValue = p.defaultValue;
            if (p.id == "rate") spec.mid = 2.0f;
            if (p.id == "attack" || p.id == "decay" || p.id == "release") spec.mid = spec.max / 10.0f;
            s.slider = std::make_unique<ControlSlider>();
            s.slider->configure(spec, false);
            s.slider->setTooltip(juce::String(p.name) + ". Double-click: default.");
            auto* sl = s.slider.get();
            sl->onValueChange = [this, sl, id = p.id] { set(id, static_cast<float>(sl->getValue())); };
            addAndMakeVisible(*s.slider);
        }
        settings_.push_back(std::move(s));
    }
    if (type == ModType::Steps) {
        steps_ = std::make_unique<Steps>();
        steps_->setTooltip("Drag across the bars to set each step");
        steps_->onSet = [this](int i, float v) { set("s" + std::to_string(i + 1), v); };
        addAndMakeVisible(*steps_);
    }
    if (type == ModType::Follower || type == ModType::Signal) {
        updating_ = true;
        const auto state = session_.state();
        int chosenId = 1;
        if (type == ModType::Follower) {
            source_.addItem("This strip", 1);
            sourceIds_.push_back("");
            for (const auto& t : state.tracks) {
                if (t.id == strip_ || t.holdsSignal) continue;
                sourceIds_.push_back(t.id);
                source_.addItem(juce::String(t.name), static_cast<int>(sourceIds_.size()));
            }
            for (const auto& b : session_.buses()) {
                if (b.id == strip_) continue;
                sourceIds_.push_back(b.id);
                source_.addItem(juce::String(b.name), static_cast<int>(sourceIds_.size()));
            }
            source_.setTooltip("What the follower listens to");
        } else {
            source_.addItem("The Value knob", 1);
            sourceIds_.push_back("");
            for (const auto& t : state.tracks) {
                if (!t.holdsSignal) continue;
                for (const auto& l : t.signal.lanes) {
                    if (l.kind != SignalLaneKind::Curve) continue;
                    sourceIds_.push_back(t.id + ":" + l.id);
                    source_.addItem(juce::String(t.name) + ": " + juce::String(l.name.empty() ? l.id : l.name), static_cast<int>(sourceIds_.size()));
                }
            }
            source_.setTooltip("A lane of a signal track for it to follow");
        }
        for (size_t i = 0; i < sourceIds_.size(); ++i)
            if (sourceIds_[i] == c->source) chosenId = static_cast<int>(i) + 1;
        source_.setSelectedId(chosenId, juce::dontSendNotification);
        source_.setVisible(true);
        updating_ = false;
    }
    for (const auto& mr : c->routes) {
        Route r;
        r.target = mr.target;
        r.label = targetName(mr.target);
        r.slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
        r.slider->setRange(-1.0, 1.0, 0.01);
        r.slider->setValue(mr.amount, juce::dontSendNotification);
        r.slider->setDoubleClickReturnValue(true, 0.5);
        r.slider->setPopupDisplayEnabled(true, true, nullptr);
        r.slider->setTooltip("How far it moves " + r.label + ". Right-click to stop.");
        r.slider->setEnabled(!locked_);
        auto* sl = r.slider.get();
        const std::string target = mr.target;
        // Dragging sets the amount without an undo step per pixel: the route is rewritten on release.
        sl->onDragEnd = [this, sl, target] {
            const float v = static_cast<float>(sl->getValue());
            if (const auto* now = chosen())
                for (const auto& was : now->routes)
                    if (was.target == target && std::abs(was.amount - v) < 0.005f) return;  // a click, not a drag
            route(target, std::abs(v) < 0.005f ? 0.01f : v);
        };
        sl->addMouseListener(this, false);
        addAndMakeVisible(*r.slider);
        routes_.push_back(std::move(r));
    }
    resized();
    repaint();
}

int ModulationPanel::editorWidth(int height) const {
    const int body = std::max(kKnobH, height - kHeadH - kKnobH - 16 - (steps_ ? 58 : 0) - (source_.isVisible() ? 30 : 0));
    const int rows = std::max(1, body / kKnobH);
    const int n = static_cast<int>(settings_.size());
    const int cols = std::max(1, (n + rows - 1) / rows);
    const int routesW = static_cast<int>(routes_.size()) * kKnobW + 80;
    return std::max({cols * kKnobW + 12, routesW, steps_ ? 220 : 0, 200});
}

int ModulationPanel::preferredWidth(int height) const { return kListW + editorWidth(height) + 12; }

int ModulationPanel::preferredHeight(int) const { return 300; }

void ModulationPanel::resized() {
    auto r = getLocalBounds().reduced(4);
    auto list = r.removeFromLeft(kListW);
    auto head = list.removeFromTop(kHeadH);
    add_.setBounds(head.removeFromRight(kHeadH).reduced(2));
    titleArea_ = head;
    listArea_ = list;
    r.removeFromLeft(8);
    auto top = r.removeFromTop(kHeadH);
    power_.setBounds(top.removeFromLeft(kHeadH).reduced(2));
    remove_.setBounds(top.removeFromRight(kHeadH).reduced(2));
    // What it moves, along the bottom.
    auto moves = r.removeFromBottom(kKnobH);
    movesLine_ = moves.getY() - 3;
    movesLabel_ = moves.removeFromLeft(44).withHeight(20);
    for (auto& rt : routes_) {
        auto cell = moves.removeFromLeft(kKnobW);
        rt.labelArea = cell.removeFromBottom(kLabelH);
        rt.slider->setBounds(cell.reduced(10, 2));
    }
    addRoute_.setBounds(moves.removeFromLeft(30).withSizeKeepingCentre(24, 24));
    r.removeFromBottom(6);
    if (source_.isVisible()) {
        auto row = r.removeFromBottom(26);
        sourceLabel_ = row.removeFromLeft(44);
        source_.setBounds(row.removeFromLeft(std::min(row.getWidth(), 180)).reduced(0, 1));
        r.removeFromBottom(4);
    }
    if (steps_) {
        steps_->setBounds(r.removeFromBottom(52));
        r.removeFromBottom(4);
    }
    const int rows = std::max(1, r.getHeight() / kKnobH);
    int n = 0;
    for (auto& s : settings_) {
        const int col = n / rows, row = n % rows;
        ++n;
        auto cell = juce::Rectangle<int>(r.getX() + col * kKnobW, r.getY() + row * kKnobH, kKnobW, kKnobH);
        s.labelArea = cell.removeFromBottom(kLabelH);
        if (s.slider) s.slider->setBounds(cell.reduced(10, 2));
        if (s.box) s.box->setBounds(cell.removeFromBottom(28).withSizeKeepingCentre(kKnobW - 4, 24));
    }
}

void ModulationPanel::paint(juce::Graphics& g) {
    const auto& t = T();
    g.setColour(t.panel);
    g.fillRoundedRectangle(getLocalBounds().toFloat(), t.radius);
    g.setColour(t.border);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), t.radius, 1.0f);
    g.setColour(t.text);
    g.setFont(t.font(t.fontSize, true));
    g.drawText("Modulators", titleArea_.reduced(4, 0), juce::Justification::centredLeft, true);
    // The list, each with what it puts out now.
    auto row = listArea_.withHeight(kRowH);
    for (const auto& m : mods_) {
        const bool sel = m.id == selected_;
        const bool on = m.settings.count("on") == 0 || m.settings.at("on") >= 0.5f;
        auto r = row.reduced(1);
        g.setColour(sel ? t.selection.withAlpha(0.18f) : t.panelAlt);
        g.fillRoundedRectangle(r.toFloat(), t.radius);
        if (sel) {
            g.setColour(t.selection);
            g.drawRoundedRectangle(r.toFloat(), t.radius, 1.0f);
        }
        auto meter = r.removeFromRight(34).reduced(3, 8).toFloat();
        g.setColour(t.window);
        g.fillRoundedRectangle(meter, 2.0f);
        g.setColour(on ? t.accent : t.textDim);
        if (bipolar(m)) {
            const float mid = meter.getCentreX(), x = mid + std::clamp(m.now, -1.0f, 1.0f) * meter.getWidth() * 0.5f;
            g.fillRect(juce::Rectangle<float>::leftTopRightBottom(std::min(mid, x), meter.getY(), std::max(mid, x), meter.getBottom()));
        } else {
            g.fillRoundedRectangle(meter.withWidth(meter.getWidth() * std::clamp(m.now, 0.0f, 1.0f)), 2.0f);
        }
        g.setColour(on ? t.text : t.textDim);
        g.setFont(t.font(t.fontSize - 1.0f, sel));
        g.drawText(modTitle(m), r.reduced(5, 0), juce::Justification::centredLeft, true);
        row.translate(0, kRowH);
    }
    const auto* c = chosen();
    if (!c) return;
    g.setColour(t.text);
    g.setFont(t.font(t.fontSize, true));
    g.drawText(modTitle(*c), power_.getBounds().withX(power_.getRight() + 6).withRight(remove_.getX() - 4), juce::Justification::centredLeft, true);
    g.setColour(t.textDim);
    g.setFont(t.font(std::max(9.0f, t.smallFontSize - 1.0f)));
    for (const auto& s : settings_)
        if (!s.labelArea.isEmpty()) g.drawText(s.label, s.labelArea.reduced(2, 0), juce::Justification::centredTop, true);
    for (const auto& r : routes_) g.drawText(r.label, r.labelArea.reduced(2, 0), juce::Justification::centredTop, true);
    g.setColour(t.border);
    g.drawHorizontalLine(movesLine_, static_cast<float>(kListW + 12), static_cast<float>(getWidth() - 4));
    g.setColour(t.textDim);
    g.setFont(t.font(t.smallFontSize));
    g.drawText("Moves", movesLabel_, juce::Justification::centredLeft, true);
    if (source_.isVisible()) g.drawText(c->type == "follower" ? "Hears" : "Follows", sourceLabel_, juce::Justification::centredLeft, true);
}

void ModulationPanel::mouseDown(const juce::MouseEvent& e) {
    // Right-click an amount: stop moving that target.
    for (auto& r : routes_)
        if (e.eventComponent == r.slider.get()) {
            if (e.mods.isPopupMenu() && !locked_) {
                const std::string target = r.target;
                juce::PopupMenu m;
                m.addItem("Stop moving " + r.label, [safe = juce::Component::SafePointer<ModulationPanel>(this), target] {
                    if (safe) safe->route(target, 0.0f);
                });
                m.showMenuAsync(juce::PopupMenu::Options().withMousePosition());
            }
            return;
        }
    if (e.eventComponent != this) return;
    const auto p = e.getPosition();
    if (listArea_.contains(p)) {
        const int i = (p.y - listArea_.getY()) / kRowH;
        if (i >= 0 && static_cast<size_t>(i) < mods_.size()) {
            selected_ = mods_[static_cast<size_t>(i)].id;
            update();
        }
    }
}

}  // namespace signalbox::app
