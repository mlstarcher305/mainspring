// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "MixerView.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "Theme.h"
#include "Widgets.h"

namespace signalbox::app {

namespace {

const Theme& T() { return Theme::current(); }

constexpr int kHeaderHeight = 32;
constexpr int kMinStripHeight = 360;
constexpr int kKnobCell = 46;
constexpr int kRow = 18;

int stripWidth() { return std::max(84, static_cast<int>(T().stripWidth)); }

// Everything a strip needs from the Session for one refresh, read once.
struct Snapshot {
    SessionState state;
    std::vector<BusInfo> buses;
    std::vector<GroupInfo> groups;
    std::map<std::string, StripMeter> meters;
    std::pair<std::string, std::string> learning;
};

juce::String controlSignature(const std::vector<ControlInfo>& list) {
    juce::String s;
    for (const auto& c : list)
        s << c.spec.id << '|' << c.spec.kind << '|' << c.spec.unit << '|' << c.spec.min << '|' << c.spec.max << '|'
          << c.spec.mid << '|' << c.spec.label << '|' << (c.spec.main ? 1 : 0) << ';';
    return s;
}

}  // namespace

// ------------------------------------------------------------------ Strip

class MixerView::Strip final : public juce::Component {
public:
    enum class Kind { Track, Bus, Master, Vca };

    Strip(MixerView& view, Kind kind, std::string id) : view_(view), kind_(kind), id_(std::move(id)) {
        const int numSlots = kind_ == Kind::Track ? Session::kNumSlots : kind_ == Kind::Vca ? 0 : 4;
        for (int s = 0; s < numSlots; ++s) {
            auto b = std::make_unique<juce::TextButton>();
            b->onClick = [this, s] {
                auto& target = *slots_[static_cast<size_t>(s)];
                if (kind_ == Kind::Track) view_.host_.trackSlotMenu(id_, s, target);
                else view_.host_.busSlotMenu(id_, s, target);
            };
            addAndMakeVisible(*b);
            slots_.push_back(std::move(b));
        }
        if (kind_ == Kind::Track) {
            sends_.setTooltip("Choose the buses this track sends a copy to");
            sends_.onClick = [this] { showSendMenu(); };
            addAndMakeVisible(sends_);
            output_.setTooltip("Where this track's audio goes");
            output_.onChange = [this] {
                if (updating_) return;
                const int i = output_.getSelectedId() - 2;
                session().setOutput(id_, i >= 0 && i < static_cast<int>(busIds_.size()) ? busIds_[static_cast<size_t>(i)]
                                                                                       : std::string("master"));
            };
            addAndMakeVisible(output_);
        }
        if (kind_ != Kind::Vca) {
            auto_.setClickingTogglesState(true);
            auto_.setTooltip("Play this strip's automation (lanes are set from the API: mixer.setAutomation)");
            setRole(auto_, "automation");
            auto_.onClick = [this] { session().setAutomationEnabled(id_, auto_.getToggleState()); };
            addAndMakeVisible(auto_);
            meter_.setShowScale(kind_ == Kind::Master);
            meter_.onClipClicked = [this] { session().resetMeters(); };
            meter_.setTooltip("Peak and RMS. The light on top shows clipping; click it to clear.");
            addAndMakeVisible(meter_);
        }
    }

    const std::string& id() const { return id_; }
    Kind kind() const { return kind_; }

    void update(const Snapshot& snap) {
        updating_ = true;
        // Show-safe: levels, pans, mutes and knobs stay live; routing and
        // the chain do not.
        const bool open = !view_.locked_;
        for (auto& b : slots_) b->setEnabled(open);
        sends_.setEnabled(open);
        output_.setEnabled(open);
        const TrackInfo* track = nullptr;
        const BusInfo* bus = nullptr;
        const GroupInfo* group = nullptr;
        if (kind_ == Kind::Track)
            for (const auto& t : snap.state.tracks)
                if (t.id == id_) track = &t;
        if (kind_ == Kind::Bus || kind_ == Kind::Master)
            for (const auto& b : snap.buses)
                if (b.id == id_) bus = &b;
        if (kind_ == Kind::Vca)
            for (const auto& g : snap.groups)
                if (g.id == id_) group = &g;

        // Name, clock and groups (painted).
        juce::String name = track ? juce::String(track->name.empty() ? track->id : track->name)
                            : bus ? juce::String(bus->id == "master" ? "Master" : bus->name.empty() ? bus->id : bus->name)
                            : group ? juce::String(group->name)
                                    : juce::String(id_);
        std::string clock = track ? track->clock : bus ? bus->clock : std::string();
        int clockIndex = -1;
        for (size_t i = 0; i < snap.state.clocks.size(); ++i)
            if (snap.state.clocks[i].id == clock) clockIndex = static_cast<int>(i);
        std::vector<std::pair<juce::String, int>> chips;
        for (const auto& g : snap.groups)
            if (std::find(g.members.begin(), g.members.end(), id_) != g.members.end()) chips.push_back({g.name, g.colour});
        const int colour = group ? group->colour : -1;
        if (name != name_ || clock != clock_ || clockIndex != clockIndex_ || chips != chips_ || colour != colour_) {
            name_ = name;
            clock_ = clock;
            clockIndex_ = clockIndex;
            chips_ = chips;
            colour_ = colour;
            memberCount_ = group ? static_cast<int>(group->members.size()) : 0;
            repaint();
        }

        // Slots.
        if (track) {
            for (size_t s = 0; s < slots_.size() && s < track->slots.size(); ++s) {
                const auto& sl = track->slots[s];
                juce::String label = sl.spec.empty() ? juce::String(s == 0 ? "+ instrument" : "-")
                                                     : juce::String(sl.loadedName.empty() ? sl.spec.name : sl.loadedName);
                if (sl.loading) label = "loading...";
                if (!sl.error.empty()) label = "! " + label;
                if (sl.bypassedForCpu) label = "(cpu) " + label;
                slots_[s]->setButtonText(label);
                slots_[s]->setTooltip(!sl.error.empty() ? juce::String(sl.error)
                                      : s == 0         ? juce::String("Instrument slot")
                                                       : "Insert slot " + juce::String(s));
            }
        }
        if (bus) {
            for (size_t s = 0; s < slots_.size() && s < bus->slots.size(); ++s) {
                const auto& sl = bus->slots[s];
                juce::String label = sl.kind.empty() ? juce::String("-")
                                                     : juce::String(sl.loadedName.empty() ? sl.name : sl.loadedName);
                if (!sl.error.empty()) label = "! " + label;
                slots_[s]->setButtonText(label);
                slots_[s]->setTooltip(sl.error.empty() ? "Insert slot " + juce::String(s + 1) : juce::String(sl.error));
            }
        }

        // Routing and automation.
        StripInfo info;
        const bool haveInfo = kind_ != Kind::Vca && session().stripInfo(id_, info);
        if (kind_ == Kind::Track && haveInfo) {
            std::vector<std::string> ids, names;
            for (const auto& b : snap.buses)
                if (b.id != "master") {
                    ids.push_back(b.id);
                    names.push_back(b.name.empty() ? b.id : b.name);
                }
            if (ids != busIds_ || names != busNames_ || output_.getNumItems() == 0) {
                busIds_ = ids;
                busNames_ = names;
                output_.clear(juce::dontSendNotification);
                output_.addItem("Master", 1);
                for (size_t i = 0; i < names.size(); ++i) output_.addItem("> " + juce::String(names[i]), static_cast<int>(i) + 2);
            }
            int item = 1;
            for (size_t i = 0; i < busIds_.size(); ++i)
                if (busIds_[i] == info.output) item = static_cast<int>(i) + 2;
            output_.setSelectedId(item, juce::dontSendNotification);
            int used = 0;
            for (const auto& s : info.sends)
                if (!s.bus.empty()) ++used;
            sends_.setButtonText(used ? "Sends " + juce::String(used) : juce::String("Sends"));
            sendInfo_ = info.sends;
        }
        if (haveInfo) {
            auto_.setToggleState(info.automationOn, juce::dontSendNotification);
            auto_.setButtonText(info.automation.empty() ? "auto" : "auto *");
            latency_ = info.latency;
        }

        // Controls: rebuild the widgets when the list changes, else just move them.
        const auto list = session().controls(id_);
        const auto sig = controlSignature(list);
        if (sig != signature_) {
            signature_ = sig;
            buildControls(list);
        }
        for (size_t i = 0; i < list.size() && i < controls_.size(); ++i) {
            auto& c = controls_[i];
            const auto& ci = list[i];
            c.learned = ci.learned;
            c.source = ci.source;
            const bool learning = snap.learning.first == id_ && snap.learning.second == ci.spec.id;
            if (c.slider) {
                if (!c.slider->isMouseButtonDown()) c.slider->setValue(ci.value, juce::dontSendNotification);
                setAutomated(*c.slider, ci.automated);
                if (c.slider->highlighted != learning) {
                    c.slider->highlighted = learning;
                    c.slider->repaint();
                }
            }
            if (c.button) {
                c.button->setToggleState(ci.value >= (ci.spec.min + ci.spec.max) * 0.5f, juce::dontSendNotification);
                if (c.button->highlighted != learning) {
                    c.button->highlighted = learning;
                    c.button->repaint();
                }
            }
            if (c.valueText != formatControl(ci.spec, ci.value)) {
                c.valueText = formatControl(ci.spec, ci.value);
                repaint();
            }
        }

        // Meter.
        if (kind_ != Kind::Vca) {
            auto it = snap.meters.find(id_);
            if (it != snap.meters.end()) meter_.setLevels(it->second.peak, it->second.rms, it->second.clipped);
        }
        updating_ = false;
    }

    void paint(juce::Graphics& g) override {
        const auto& t = T();
        const auto bg = kind_ == Kind::Master ? t.header : kind_ == Kind::Track ? t.panel : t.panelAlt;
        auto r = getLocalBounds().reduced(2).toFloat();
        g.setColour(bg);
        g.fillRoundedRectangle(r, t.radius);
        g.setColour(t.border);
        g.drawRoundedRectangle(r, t.radius, t.borderWidth);

        // Header: a colour bar (the clock's colour, or the group's for a VCA),
        // the name, then a clock badge and group chips.
        auto h = header_.toFloat();
        const auto barColour = colour_ >= 0 ? t.clockColour(colour_) : clockIndex_ >= 0 ? t.clockColour(clockIndex_) : t.border;
        g.setColour(barColour);
        g.fillRect(h.removeFromTop(4.0f).reduced(2.0f, 0.0f));
        g.setColour(t.text);
        g.setFont(t.font(t.fontSize - 1.0f, true));
        g.drawFittedText(name_, h.removeFromTop(17.0f).toNearestInt().reduced(4, 0), juce::Justification::centred, 1);
        auto badges = h.removeFromTop(14.0f).reduced(4.0f, 1.0f);
        g.setFont(t.font(std::max(8.0f, t.smallFontSize - 2.0f)));
        auto badge = [&](const juce::String& text, juce::Colour c) {
            const float w = std::min(badges.getWidth(), juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), text) + 8.0f);
            if (w < 12.0f) return;
            auto b = badges.removeFromLeft(w);
            badges.removeFromLeft(2.0f);
            g.setColour(c.withAlpha(0.85f));
            g.fillRoundedRectangle(b, 3.0f);
            g.setColour(c.getPerceivedBrightness() > 0.55f ? juce::Colours::black : juce::Colours::white);
            g.drawText(text, b, juce::Justification::centred, true);
        };
        if (kind_ == Kind::Vca) {
            g.setColour(t.textDim);
            g.drawText("VCA, " + juce::String(memberCount_) + " strip" + (memberCount_ == 1 ? "" : "s"), badges,
                       juce::Justification::centred, true);
        } else {
            if (!clock_.empty()) badge(juce::String(clock_), clockIndex_ >= 0 ? t.clockColour(clockIndex_) : t.textDim);
            for (const auto& [chip, c] : chips_) badge(chip, t.clockColour(c));
        }

        // Knob and fader labels and values.
        g.setFont(t.font(std::max(8.0f, t.smallFontSize - 2.0f)));
        for (const auto& c : controls_) {
            if (c.labelArea.isEmpty()) continue;
            g.setColour(c.learned.empty() ? t.textDim : t.accent);
            const juce::String text = c.spec.main ? c.valueText : juce::String(c.spec.label);
            g.drawFittedText(text, c.labelArea, juce::Justification::centred, 1, 0.8f);
        }
        if (latency_ > 0 && !latencyArea_.isEmpty()) {
            g.setColour(t.textDim);
            g.drawText(juce::String(latency_) + " smp", latencyArea_, juce::Justification::centred);
        }
    }

    void resized() override {
        auto r = getLocalBounds().reduced(5);
        header_ = r.removeFromTop(37);
        r.removeFromTop(3);
        for (auto& s : slots_) s->setBounds(r.removeFromTop(kRow).reduced(0, 1));
        if (!slots_.empty()) r.removeFromTop(3);
        if (kind_ == Kind::Track) {
            auto row = r.removeFromTop(kRow + 2);
            const int w = row.getWidth() / 2;
            sends_.setBounds(row.removeFromLeft(w).reduced(1, 1));
            auto_.setBounds(row.reduced(1, 1));
        } else if (kind_ != Kind::Vca) {
            auto_.setBounds(r.removeFromTop(kRow + 2).reduced(1, 1));
        }
        r.removeFromTop(2);

        // Knobs, two to a row.
        std::vector<Control*> knobs, toggles;
        Control* main = nullptr;
        for (auto& c : controls_) {
            c.labelArea = {};
            if (c.button) toggles.push_back(&c);
            else if (c.spec.main && !main) main = &c;
            else knobs.push_back(&c);
        }
        const int cellW = r.getWidth() / 2;
        for (size_t i = 0; i < knobs.size(); i += 2) {
            auto row = r.removeFromTop(kKnobCell);
            for (size_t k = i; k < std::min(i + 2, knobs.size()); ++k) {
                auto cell = row.removeFromLeft(cellW);
                knobs[k]->labelArea = cell.removeFromBottom(12);
                knobs[k]->slider->setBounds(cell.withSizeKeepingCentre(std::min(cell.getWidth(), 34), cell.getHeight()));
            }
        }
        // Toggles, three to a row, then the output at the bottom.
        if (kind_ == Kind::Track) output_.setBounds(r.removeFromBottom(kRow + 2).reduced(0, 1));
        latencyArea_ = latency_ > 0 ? r.removeFromBottom(12) : juce::Rectangle<int>();
        for (size_t i = 0; i < toggles.size(); i += 3) {
            auto row = r.removeFromBottom(kRow + 4);
            const size_t n = std::min<size_t>(3, toggles.size() - i);
            const int w = row.getWidth() / static_cast<int>(n);
            for (size_t k = 0; k < n; ++k) toggles[i + k]->button->setBounds(row.removeFromLeft(w).reduced(1, 1));
        }
        r.removeFromBottom(3);

        // The main fader and the meter share what is left.
        if (kind_ != Kind::Vca) {
            const int mw = kind_ == Kind::Master ? 12 + LevelMeter::kScaleWidth : 12;
            meter_.setBounds(r.removeFromRight(mw).withTrimmedBottom(12));
            r.removeFromRight(2);
        }
        if (main) {
            main->labelArea = r.removeFromBottom(12);
            main->slider->setBounds(r);
        }
    }

    void mouseDown(const juce::MouseEvent& e) override {
        if (header_.contains(e.getPosition())) showStripMenu();
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override {
        if (kind_ == Kind::Track && header_.contains(e.getPosition())) view_.host_.openEditors(id_);
    }

private:
    struct Control {
        ControlSpec spec;
        std::unique_ptr<ControlSlider> slider;
        std::unique_ptr<ControlButton> button;
        std::string learned, source;
        juce::String valueText;
        juce::Rectangle<int> labelArea;
    };

    Session& session() { return view_.session_; }

    void buildControls(const std::vector<ControlInfo>& list) {
        controls_.clear();
        controls_.reserve(list.size());
        for (const auto& ci : list) {
            Control c;
            c.spec = ci.spec;
            const std::string cid = ci.spec.id;
            if (ci.spec.kind == "toggle") {
                c.button = std::make_unique<ControlButton>();
                const auto& tgt = ci.spec.target;
                const juce::String label = tgt == "mute" ? "M" : tgt == "solo" ? "S" : juce::String(ci.spec.label);
                c.button->setButtonText(label);
                c.button->setClickingTogglesState(true);
                if (tgt == "mute") setRole(*c.button, "mute");
                else if (tgt == "solo") setRole(*c.button, "solo");
                else setRole(*c.button, "accent");
                c.button->setTooltip(juce::String(ci.spec.label) + ". Right-click: MIDI learn and more.");
                auto* b = c.button.get();
                const float on = ci.spec.max, off = ci.spec.min;
                c.button->onClick = [this, cid, b, on, off] {
                    if (!updating_) set(cid, b->getToggleState() ? on : off);
                };
                c.button->onMenu = [this, cid] { showControlMenu(cid); };
                addAndMakeVisible(*c.button);
            } else {
                c.slider = std::make_unique<ControlSlider>();
                c.slider->configure(ci.spec, ci.spec.main || ci.spec.kind == "fader");
                auto* s = c.slider.get();
                c.slider->onValueChange = [this, cid, s] {
                    if (!updating_) set(cid, static_cast<float>(s->getValue()));
                };
                c.slider->onMenu = [this, cid] { showControlMenu(cid); };
                addAndMakeVisible(*c.slider);
            }
            controls_.push_back(std::move(c));
        }
        // A strip without a main control shows its first fader as one.
        bool hasMain = false;
        for (const auto& c : controls_) hasMain = hasMain || (c.spec.main && c.slider);
        if (!hasMain)
            for (auto& c : controls_)
                if (c.slider && c.spec.kind == "fader") {
                    c.spec.main = true;
                    break;
                }
        resized();
    }

    void set(const std::string& control, float value) {
        std::string error;
        if (!session().setControl(id_, control, value, error) && view_.host_.log)
            view_.host_.log("Mixer: " + juce::String(error));
    }

    const Control* find(const std::string& control) const {
        for (const auto& c : controls_)
            if (c.spec.id == control) return &c;
        return nullptr;
    }

    void showControlMenu(const std::string& control) {
        const Control* c = find(control);
        if (!c) return;
        juce::PopupMenu m;
        m.addSectionHeader(juce::String(c->spec.label) + " (" + juce::String(c->spec.target) + ")");
        const bool learning = session().learning() == std::make_pair(id_, control);
        const bool open = !view_.locked_;
        if (learning) m.addItem(3, "Cancel MIDI learn");
        else m.addItem(1, c->learned.empty() ? juce::String("MIDI learn") : "MIDI learn again (now " + juce::String(c->learned) + ")", open);
        if (!c->learned.empty()) m.addItem(2, "Forget MIDI (" + juce::String(c->learned) + ")", open);
        m.addSeparator();
        m.addItem(4, "Reset to " + formatControl(c->spec, c->spec.defaultValue));
        if (c->source == "pinned") m.addItem(5, "Remove from this strip", open);
        m.showMenuAsync(juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<Strip>(this), control,
                                                     def = c->spec.defaultValue](int r) {
            if (!safe) return;
            auto& s = safe->session();
            if (r == 1) {
                s.learnControl(safe->id_, control);
                if (safe->view_.host_.log) safe->view_.host_.log("MIDI learn: move a knob or fader on your controller.");
            } else if (r == 2) {
                s.unlearnControl(safe->id_, control);
            } else if (r == 3) {
                s.learnControl("", "");
            } else if (r == 4) {
                safe->set(control, def);
            } else if (r == 5) {
                s.unpinControl(safe->id_, control);
            }
        });
    }

    void showSendMenu() {
        juce::PopupMenu m;
        // Item ids: send * 1000 + 1 = off, + 2 = pre/post, + 10 + bus index.
        for (int s = 0; s < static_cast<int>(sendInfo_.size()); ++s) {
            const auto& si = sendInfo_[static_cast<size_t>(s)];
            juce::PopupMenu sub;
            sub.addItem(s * 1000 + 1, "Off", true, si.bus.empty());
            for (size_t b = 0; b < busIds_.size(); ++b)
                sub.addItem(s * 1000 + 10 + static_cast<int>(b), busNames_[b], true, busIds_[b] == si.bus);
            sub.addSeparator();
            sub.addItem(s * 1000 + 2, "Pre-fader", !si.bus.empty(), si.preFader);
            juce::String label = "Send " + juce::String(s + 1) + ": ";
            juce::String target = "off";
            for (size_t b = 0; b < busIds_.size(); ++b)
                if (busIds_[b] == si.bus) target = busNames_[b];
            m.addSubMenu(label + target, sub);
        }
        if (busIds_.empty()) m.addItem(-1, "Add a bus first (+ Bus above)", false);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(sends_),
                        [safe = juce::Component::SafePointer<Strip>(this)](int r) {
                            if (!safe || r <= 0) return;
                            const int s = r / 1000, code = r % 1000;
                            if (s >= static_cast<int>(safe->sendInfo_.size())) return;
                            auto si = safe->sendInfo_[static_cast<size_t>(s)];
                            if (code == 1) si.bus.clear();
                            else if (code == 2) si.preFader = !si.preFader;
                            else if (code >= 10 && code - 10 < static_cast<int>(safe->busIds_.size())) {
                                si.bus = safe->busIds_[static_cast<size_t>(code - 10)];
                                if (si.level <= 0.0f) si.level = 1.0f;  // a newly chosen bus starts at unity
                            }
                            safe->session().setSend(safe->id_, s, si.bus, si.level, si.preFader);
                        });
    }

    void showStripMenu() {
        if (view_.locked_) return;  // show-safe: groups, pins and buses stay as they are
        auto& s = session();
        juce::PopupMenu m;
        m.addSectionHeader(name_);
        const auto groups = s.groups();
        // Ids: 10+ group toggles, 200 new VCA, 201 new link, 300+ members, 400 remove group,
        // 500 remove bus, 600 editors, 1000+ parameters to pin.
        if (kind_ == Kind::Vca) {
            juce::PopupMenu members;
            const auto state = s.state();
            const GroupInfo* g = nullptr;
            for (const auto& x : groups)
                if (x.id == id_) g = &x;
            std::vector<std::string> ids;
            for (const auto& t : state.tracks) ids.push_back(t.id);
            for (const auto& b : s.buses())
                if (b.id != "master") ids.push_back(b.id);
            for (size_t i = 0; i < ids.size(); ++i)
                members.addItem(300 + static_cast<int>(i), ids[i], true,
                                g && std::find(g->members.begin(), g->members.end(), ids[i]) != g->members.end());
            m.addSubMenu("Members", members);
            m.addItem(400, "Remove this VCA");
            memberIds_ = ids;
        } else if (kind_ != Kind::Master) {
            juce::PopupMenu gm;
            for (size_t i = 0; i < groups.size(); ++i) {
                const auto& g = groups[i];
                gm.addItem(10 + static_cast<int>(i), juce::String(g.name) + (g.kind == "vca" ? " (VCA)" : " (link)"), true,
                           std::find(g.members.begin(), g.members.end(), id_) != g.members.end());
            }
            if (!groups.empty()) gm.addSeparator();
            gm.addItem(200, "New VCA with this strip");
            gm.addItem(201, "New link group with this strip");
            m.addSubMenu("Groups", gm);
        }
        // Pin any parameter of a slot as a knob on this strip.
        std::vector<std::pair<int, std::string>> params;  // slot, parameter id
        if (kind_ != Kind::Vca) {
            juce::PopupMenu pin;
            const int numSlots = static_cast<int>(slots_.size());
            for (int slot = 0; slot < numSlots; ++slot) {
                const auto list = s.parameters(id_, slot);
                if (list.empty()) continue;
                juce::PopupMenu sub;
                for (const auto& p : list) {
                    if (params.size() >= 2000) break;
                    sub.addItem(1000 + static_cast<int>(params.size()), juce::String(p.info.name));
                    params.push_back({slot, p.info.id});
                }
                pin.addSubMenu(slots_[static_cast<size_t>(slot)]->getButtonText(), sub);
            }
            if (params.empty()) pin.addItem(-1, "Load a plugin or Faust module first", false);
            m.addSubMenu("Add a knob for a parameter", pin);
        }
        if (kind_ != Kind::Vca) m.addItem(601, "Show devices");
        if (kind_ == Kind::Track) m.addItem(600, "Open plugin editors");
        if (kind_ == Kind::Bus) m.addItem(500, "Remove this bus");
        m.showMenuAsync(juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<Strip>(this), groups,
                                                     params](int r) {
            if (!safe || r <= 0) return;
            auto& ses = safe->session();
            std::string error;
            if (r >= 1000) {
                const auto& [slot, pid] = params[static_cast<size_t>(r - 1000)];
                ControlSpec spec;
                spec.target = "param:" + std::to_string(slot) + ":" + pid;
                if (!ses.pinControl(safe->id_, spec, error) && safe->view_.host_.log)
                    safe->view_.host_.log("Mixer: " + juce::String(error));
            } else if (r == 601) {
                if (safe->view_.host_.showDevices) safe->view_.host_.showDevices(safe->id_);
            } else if (r == 600) {
                safe->view_.host_.openEditors(safe->id_);
            } else if (r == 500) {
                ses.removeBus(safe->id_);
            } else if (r == 400) {
                ses.removeGroup(safe->id_);
            } else if (r >= 300) {
                for (auto g : groups)
                    if (g.id == safe->id_) {
                        const auto& who = safe->memberIds_[static_cast<size_t>(r - 300)];
                        auto it = std::find(g.members.begin(), g.members.end(), who);
                        if (it == g.members.end()) g.members.push_back(who);
                        else g.members.erase(it);
                        ses.updateGroup(g, error);
                    }
            } else if (r == 200 || r == 201) {
                ses.addGroup({}, r == 200 ? "vca" : "link", {safe->id_}, error);
            } else if (r >= 10 && r - 10 < static_cast<int>(groups.size())) {
                auto g = groups[static_cast<size_t>(r - 10)];
                auto it = std::find(g.members.begin(), g.members.end(), safe->id_);
                if (it == g.members.end()) g.members.push_back(safe->id_);
                else g.members.erase(it);
                ses.updateGroup(g, error);
            }
            if (!error.empty() && safe->view_.host_.log) safe->view_.host_.log("Mixer: " + juce::String(error));
        });
    }

    MixerView& view_;
    Kind kind_;
    std::string id_;
    bool updating_ = false;
    juce::String name_;
    std::string clock_;
    int clockIndex_ = -1, colour_ = -1, memberCount_ = 0, latency_ = 0;
    std::vector<std::pair<juce::String, int>> chips_;
    juce::Rectangle<int> header_, latencyArea_;
    std::vector<std::unique_ptr<juce::TextButton>> slots_;
    juce::TextButton sends_{"Sends"}, auto_{"auto"};
    juce::ComboBox output_;
    LevelMeter meter_;
    std::vector<Control> controls_;
    juce::String signature_;
    std::vector<std::string> busIds_, busNames_, memberIds_;
    std::vector<SendInfo> sendInfo_;
};

// ------------------------------------------------------------------ MixerView

MixerView::MixerView(Session& session, Host host) : session_(session), host_(std::move(host)) {
    addBusButton_.setTooltip("Add a bus: tracks can send to it or output to it");
    addBusButton_.onClick = [this] { session_.addBus(); };
    groupButton_.setTooltip("VCA groups scale their members' levels from one fader; link groups move their faders together");
    groupButton_.onClick = [this] { showGroupMenu(); };
    exportButton_.onClick = [this] { startExport(); };
    formatBox_.addItemList({"WAV 24-bit", "WAV 16-bit", "WAV 32-bit float", "FLAC 24-bit", "FLAC 16-bit"}, 1);
    formatBox_.setSelectedId(1, juce::dontSendNotification);
    stemsButton_.setTooltip("Also write one file per track and bus, lined up with the mix");
    loudnessButton_.setTooltip("Loudness of the master output (EBU R128): momentary, short-term and integrated LUFS, and "
                               "the highest peak. Click to start measuring again and clear the clip lights.");
    loudnessButton_.onClick = [this] { session_.resetMeters(); };
    for (auto* c : std::initializer_list<juce::Component*>{&addBusButton_, &groupButton_, &exportButton_, &formatBox_,
                                                           &stemsButton_, &statusLabel_, &loudnessButton_})
        addAndMakeVisible(c);
    viewport_.setViewedComponent(&strips_, false);
    viewport_.setScrollBarsShown(true, true);
    addAndMakeVisible(viewport_);
    refresh();
    startTimerHz(20);
}

MixerView::~MixerView() { stopTimer(); }

void MixerView::paint(juce::Graphics& g) {
    g.fillAll(T().window);
    g.setColour(T().border);
    g.drawHorizontalLine(kHeaderHeight - 1, 0.0f, static_cast<float>(getWidth()));
}

void MixerView::resized() {
    auto r = getLocalBounds();
    auto header = r.removeFromTop(kHeaderHeight).reduced(6, 4);
    addBusButton_.setBounds(header.removeFromLeft(60));
    header.removeFromLeft(4);
    groupButton_.setBounds(header.removeFromLeft(70));
    header.removeFromLeft(12);
    exportButton_.setBounds(header.removeFromLeft(72));
    header.removeFromLeft(4);
    formatBox_.setBounds(header.removeFromLeft(128));
    header.removeFromLeft(4);
    stemsButton_.setBounds(header.removeFromLeft(66));
    loudnessButton_.setBounds(header.removeFromRight(std::min(330, std::max(200, header.getWidth() / 2))));
    header.removeFromRight(6);
    statusLabel_.setBounds(header);
    layoutStrips();
}

void MixerView::layoutStrips() {
    auto r = getLocalBounds().withTrimmedTop(kHeaderHeight);
    const int w = stripWidth();
    const int h = std::max(kMinStripHeight, r.getHeight());
    const bool scroll = h > r.getHeight();
    // Pinned strips on the right; if the view is short they shrink to fit
    // rather than scroll, so master is always whole.
    auto pinnedArea = r.removeFromRight(static_cast<int>(pinned_.size()) * w);
    for (size_t i = 0; i < pinned_.size(); ++i)
        pinned_[i]->setBounds(pinnedArea.removeFromLeft(w).withHeight(std::max(r.getHeight(), 200)));
    viewport_.setBounds(r);
    const int sh = scroll ? h - viewport_.getScrollBarThickness() : r.getHeight() - viewport_.getScrollBarThickness();
    strips_.setSize(std::max(r.getWidth(), static_cast<int>(scrolling_.size()) * w), std::max(sh, kMinStripHeight - 16));
    for (size_t i = 0; i < scrolling_.size(); ++i)
        scrolling_[i]->setBounds(static_cast<int>(i) * w, 0, w, strips_.getHeight());
}

void MixerView::timerCallback() { refresh(); }

void MixerView::showGroupMenu() {
    juce::PopupMenu m;
    m.addItem(1, "New VCA");
    m.addItem(2, "New link group");
    const auto groups = session_.groups();
    if (!groups.empty()) {
        juce::PopupMenu remove;
        for (size_t i = 0; i < groups.size(); ++i)
            remove.addItem(100 + static_cast<int>(i), juce::String(groups[i].name) + " (" +
                                                          juce::String(static_cast<int>(groups[i].members.size())) + ")");
        m.addSubMenu("Remove", remove);
    }
    m.addSeparator();
    m.addItem(-1, "Add strips to a group from their name's menu", false);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(groupButton_),
                    [safe = juce::Component::SafePointer<MixerView>(this), groups](int r) {
                        if (!safe || r <= 0) return;
                        std::string error;
                        if (r == 1 || r == 2) safe->session_.addGroup({}, r == 1 ? "vca" : "link", {}, error);
                        else if (r >= 100 && r - 100 < static_cast<int>(groups.size()))
                            safe->session_.removeGroup(groups[static_cast<size_t>(r - 100)].id);
                        if (!error.empty() && safe->host_.log) safe->host_.log("Mixer: " + juce::String(error));
                    });
}

void MixerView::setLocked(bool locked) {
    if (locked_ == locked) return;
    locked_ = locked;
    addBusButton_.setEnabled(!locked);
    groupButton_.setEnabled(!locked);
    exportButton_.setEnabled(!locked);
    refresh();
}

void MixerView::refresh() {
    Snapshot snap;
    snap.state = session_.state();
    snap.buses = session_.buses();
    snap.groups = session_.groups();
    for (auto& m : session_.meters()) snap.meters[m.id] = m;
    snap.learning = session_.learning();

    // Tracks, then buses (scrolling); VCAs, then master (pinned).
    std::vector<std::string> keys;
    for (const auto& t : snap.state.tracks) keys.push_back("t:" + t.id);
    for (const auto& b : snap.buses)
        if (b.id != "master") keys.push_back("b:" + b.id);
    for (const auto& g : snap.groups)
        if (g.kind == "vca") keys.push_back("v:" + g.id);
    keys.push_back("m:master");
    if (keys != keys_) {
        keys_ = keys;
        scrolling_.clear();
        pinned_.clear();
        for (const auto& key : keys_) {
            const std::string id = key.substr(2);
            const auto kind = key[0] == 't'   ? Strip::Kind::Track
                              : key[0] == 'b' ? Strip::Kind::Bus
                              : key[0] == 'v' ? Strip::Kind::Vca
                                              : Strip::Kind::Master;
            auto s = std::make_unique<Strip>(*this, kind, id);
            if (kind == Strip::Kind::Track || kind == Strip::Kind::Bus) {
                strips_.addAndMakeVisible(*s);
                scrolling_.push_back(std::move(s));
            } else {
                addAndMakeVisible(*s);
                pinned_.push_back(std::move(s));
            }
        }
        layoutStrips();
    }
    for (auto& s : scrolling_) s->update(snap);
    for (auto& s : pinned_) s->update(snap);

    const LoudnessInfo l = session_.loudness();
    auto lufs = [](float v) { return v <= -70.0f ? juce::String("--") : juce::String(v, 1); };
    loudnessButton_.setButtonText("LUFS  M " + lufs(l.momentary) + "   S " + lufs(l.shortTerm) + "   I " +
                                  lufs(l.integrated) + "   Peak " + (l.maxPeak <= -100.0f ? juce::String("--") : juce::String(l.maxPeak, 1)));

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
    exportButton_.setButtonText(ex.running ? "Cancel" : "Export...");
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

}  // namespace signalbox::app
