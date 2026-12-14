// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "MixerView.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <set>

#include "LoudnessView.h"
#include "StripRows.h"
#include "Theme.h"
#include "Widgets.h"

namespace signalbox::app {

namespace {

const Theme& T() { return Theme::current(); }

constexpr int kHeaderHeight = 32;
constexpr int kMinStripHeight = 300;  // the volume is a number now, so the meter can be shorter
constexpr int kKnobCell = 46;
constexpr int kRow = 18;
constexpr int kMinMeter = 60;  // the meter never gets shorter than this for more slot rows
// Rows mode (a side rail): one strip per row, groups as folders.
constexpr int kRowHeight = 54;
constexpr int kRowIndent = 12;
constexpr int kRowKnob = 28;
constexpr int kRowToggle = 22;

int stripWidth() { return std::max(84, static_cast<int>(T().stripWidth)); }

// Everything a strip needs from the Session for one refresh, read once.
struct Snapshot {
    SessionState state;
    std::vector<BusInfo> buses;
    std::vector<GroupInfo> groups;
    std::map<std::string, StripMeter> meters;
    std::map<std::string, LoudnessInfo> loudness;  // sum groups
    std::pair<std::string, std::string> learning;
};

// "out:3-4" -> "Out 3-4", a group id -> its name, "none" -> "None".
juce::String outputLabel(const std::string& o, const std::vector<GroupInfo>& groups) {
    if (o.rfind("out:", 0) == 0) return "Out " + juce::String(o.substr(4));
    if (o == "none" || o.empty()) return "None";
    for (const auto& g : groups)
        if (g.id == o) return juce::String(g.name);
    return juce::String(o);
}

// Whether `id` sits inside group `g`, at any depth.
bool insideGroup(const std::string& id, const std::string& g, const std::vector<GroupInfo>& groups) {
    std::string at = id;
    for (size_t hops = 0; hops <= groups.size(); ++hops) {
        const GroupInfo* parent = nullptr;
        for (const auto& x : groups)
            if (std::find(x.members.begin(), x.members.end(), at) != x.members.end()) parent = &x;
        if (!parent) return false;
        if (parent->id == g) return true;
        at = parent->id;
    }
    return false;
}

constexpr int kOutputPairs = 8;  // offered in the output menus

// A readout pinned to a strip (a compressor's gain reduction): a bar that
// shows a value and takes no dragging. A range that tops out at zero fills
// from the right; one that runs the same either side of zero, from the middle.
class ControlMeter final : public juce::Component, public juce::SettableTooltipClient {
public:
    ControlSpec spec;
    std::function<void()> onMenu;
    void setValue(float v) {
        if (std::abs(v - value_) < 1e-4f) return;
        value_ = v;
        repaint();
    }
    void paint(juce::Graphics& g) override {
        const auto& t = T();
        const float at = std::clamp((value_ - spec.min) / std::max(1e-9f, spec.max - spec.min), 0.0f, 1.0f);
        auto bar = getLocalBounds().toFloat().withSizeKeepingCentre(static_cast<float>(getWidth()) - 6.0f, 6.0f);
        g.setColour(t.window);
        g.fillRoundedRectangle(bar, 3.0f);
        g.setColour(t.accent.withAlpha(0.9f));
        if (spec.max == 0.0f && spec.min < 0.0f) {
            g.fillRoundedRectangle(bar.withTrimmedLeft(bar.getWidth() * at), 3.0f);
        } else if (spec.min < 0.0f && spec.min == -spec.max) {
            const float mid = bar.getCentreX(), to = bar.getX() + bar.getWidth() * at;
            g.fillRoundedRectangle(bar.withX(std::min(mid, to) - 1.0f).withWidth(std::abs(to - mid) + 2.0f), 2.0f);
        } else {
            g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * at), 3.0f);
        }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        if (e.mods.isPopupMenu() && onMenu) onMenu();
    }

private:
    float value_ = 0.0f;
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

class MixerView::Strip final : public juce::Component, public juce::DragAndDropTarget {
public:
    enum class Kind { Track, Group, Vca };

    Strip(MixerView& view, Kind kind, std::string id) : view_(view), kind_(kind), id_(std::move(id)) {
        setSlotCount(kind_ == Kind::Track ? Session::kNumSlots : kind_ == Kind::Vca ? 0 : 4);
        if (kind_ != Kind::Vca) {
            // After the last slot: add another effect (the chain grows), or,
            // when the strip is too short to list them all, open the devices.
            addSlot_.setButtonText("+ effect");
            addSlot_.setTooltip("Add an effect after the last one");
            addSlot_.onClick = [this] {
                if (hiddenSlots_ > 0) {
                    if (view_.host_.showDevices) view_.host_.showDevices(id_);
                    return;
                }
                addEffect();
            };
            addAndMakeVisible(addSlot_);
        }
        if (kind_ == Kind::Track) {
            sends_.setTooltip("Choose the groups this track sends a copy to");
            sends_.onClick = [this] { showSendMenu(); };
            addAndMakeVisible(sends_);
        } else {
            collapse_.setTooltip("Hide or show what is inside this group");
            collapse_.onClick = [this] { view_.toggleCollapsed(id_); };
            addAndMakeVisible(collapse_);
        }
        output_.setTooltip("Where this strip goes: into a group, to a pair of outputs, or nowhere");
        output_.onChange = [this] {
            if (updating_) return;
            const int i = output_.getSelectedId() - 1;
            if (i < 0 || i >= static_cast<int>(outputIds_.size())) return;
            std::string error;
            if (!session().setOutput(id_, outputIds_[static_cast<size_t>(i)], error) && view_.host_.log)
                view_.host_.log("Mixer: " + juce::String(error));
        };
        addAndMakeVisible(output_);
        if (kind_ != Kind::Vca) {
            auto_.setClickingTogglesState(true);
            auto_.setTooltip("Play this strip's automation (draw lanes under the track in the arrange view)");
            setRole(auto_, "automation");
            auto_.onClick = [this] { session().setAutomationEnabled(id_, auto_.getToggleState()); };
            addAndMakeVisible(auto_);
            meter_.setShowScale(false);
            meter_.onClipClicked = [this] { session().resetMeters(); };
            meter_.setTooltip("Peak and RMS. The light on top shows clipping; click it to clear.");
            addAndMakeVisible(meter_);
        }
        if (kind_ == Kind::Group) {
            loudness_.onClick = [this] {
                if (view_.host_.showLoudness) view_.host_.showLoudness(id_);
            };
            addAndMakeVisible(loudness_);
        }
    }

    const std::string& id() const { return id_; }
    Kind kind() const { return kind_; }

    // Library items (plugins, sounds, files) dropped on the strip: onto the
    // slot under the mouse, or wherever they fit.
    bool isInterestedInDragSource(const SourceDetails& d) override {
        if (view_.locked_ || kind_ == Kind::Vca || !view_.host_.dropItem) return false;
        const auto item = LibraryItem::fromDrag(d);
        return item && (kind_ == Kind::Track || (item->loadsIntoSlot() && !item->instrument));
    }
    void itemDragEnter(const SourceDetails& d) override { itemDragMove(d); }
    void itemDragMove(const SourceDetails& d) override {
        const int s = slotAt(d.localPosition.toInt());
        const auto pad = padAt(d.localPosition.toInt());
        if (s != dropSlot_ || !dragOver_ || pad != dropPad_) {
            dropSlot_ = s;
            dropPad_ = pad;
            dragOver_ = true;
            repaint();
        }
    }
    void itemDragExit(const SourceDetails&) override {
        dragOver_ = false;
        dropPad_ = {};
        repaint();
    }
    void itemDropped(const SourceDetails& d) override {
        dragOver_ = false;
        dropPad_ = {};
        repaint();
        if (const auto item = LibraryItem::fromDrag(d)) view_.host_.dropItem(id_, slotAt(d.localPosition.toInt()), *item);
    }
    void paintOverChildren(juce::Graphics& g) override {
        if (!dragOver_) return;
        g.setColour(Theme::current().accent);
        if (!dropPad_.isEmpty())
            g.drawRect(dropPad_, 2);
        else if (dropSlot_ >= 0 && dropSlot_ < static_cast<int>(slots_.size()) && slots_[static_cast<size_t>(dropSlot_)]->isVisible())
            g.drawRect(slots_[static_cast<size_t>(dropSlot_)]->getBounds(), 2);
        else
            g.drawRect(getLocalBounds(), 2);
    }

    // One button per slot in the chain, which can grow without limit.
    void setSlotCount(int n) {
        if (n == static_cast<int>(slots_.size())) return;
        while (static_cast<int>(slots_.size()) > n) slots_.pop_back();
        for (int s = static_cast<int>(slots_.size()); s < n; ++s) {
            auto b = std::make_unique<juce::TextButton>();
            b->onClick = [this, s] {
                auto& target = *slots_[static_cast<size_t>(s)];
                if (kind_ == Kind::Track) view_.host_.trackSlotMenu(id_, s, target);
                else view_.host_.busSlotMenu(id_, s, target);
            };
            b->setEnabled(!view_.locked_);
            addAndMakeVisible(*b);
            slots_.push_back(std::move(b));
        }
        setRowMode(row_, depth_);
    }

    // Rows mode: the strip lies down as one row (name, toggles, a sideways
    // fader with its meter, the first few knobs). Slots, sends, output and
    // automation move into the strip's menu. `depth` indents it under its group.
    void setRowMode(bool row, int depth) {
        row_ = row;
        depth_ = depth;
        for (size_t i = 0; i < slots_.size(); ++i) slots_[i]->setVisible(!row_ && slotShown(i));
        addSlot_.setVisible(!row_ && kind_ != Kind::Vca);
        sends_.setVisible(!row_);
        collapse_.setVisible(!row_);
        output_.setVisible(!row_);
        auto_.setVisible(!row_);
        applyOrientation();
        resized();
        repaint();
    }

    void update(const Snapshot& snap) {
        updating_ = true;
        // Show-safe: levels, pans, mutes and knobs stay live; routing and
        // the chain do not.
        const bool open = !view_.locked_;
        for (auto& b : slots_) b->setEnabled(open);
        addSlot_.setEnabled(open);
        sends_.setEnabled(open);
        output_.setEnabled(open);
        const TrackInfo* track = nullptr;
        const BusInfo* bus = nullptr;
        const GroupInfo* group = nullptr;
        if (kind_ == Kind::Track)
            for (const auto& t : snap.state.tracks)
                if (t.id == id_) track = &t;
        if (kind_ == Kind::Group)
            for (const auto& b : snap.buses)
                if (b.id == id_) bus = &b;
        if (kind_ != Kind::Track)
            for (const auto& g : snap.groups)
                if (g.id == id_) group = &g;

        // Name, clock and groups (painted).
        juce::String name = track ? juce::String(track->name.empty() ? track->id : track->name)
                            : group ? juce::String(group->name)
                                    : juce::String(id_);
        std::string clock = track ? track->clock : group ? group->clock : std::string();
        int clockIndex = -1;
        for (size_t i = 0; i < snap.state.clocks.size(); ++i)
            if (snap.state.clocks[i].id == clock) clockIndex = static_cast<int>(i);
        std::vector<std::pair<juce::String, int>> chips;
        for (const auto& g : snap.groups)
            if (std::find(g.members.begin(), g.members.end(), id_) != g.members.end()) chips.push_back({g.name, g.colour});
        const int colour = group ? group->colour : track ? track->colourIndex : -1;
        const int members = group ? static_cast<int>(group->members.size()) : 0;
        const bool link = group && group->link;
        if (name != name_ || clock != clock_ || clockIndex != clockIndex_ || chips != chips_ || colour != colour_ ||
            members != memberCount_ || link != link_) {
            name_ = name;
            clock_ = clock;
            clockIndex_ = clockIndex;
            chips_ = chips;
            colour_ = colour;
            memberCount_ = members;
            link_ = link;
            repaint();
        }
        if (kind_ != Kind::Track) {
            const bool hidden = view_.collapsed_.count(id_) > 0;
            collapse_.setButtonText(hidden ? "show " + juce::String(memberCount_) : juce::String("hide"));
            collapse_.setEnabled(memberCount_ > 0);
        }

        // Slots: as many buttons as the chain is long.
        if (track) setSlotCount(static_cast<int>(track->slots.size()));
        if (bus) setSlotCount(static_cast<int>(bus->slots.size()));
        if (track) {
            // Only tracks that hold MIDI play an instrument: audio tracks get
            // inserts alone (unless something was put there before).
            const bool noInstrument = !track->holdsType("midi") && !track->slots.empty() && track->slots[0].spec.empty();
            if (noInstrument != noInstrument_ && !slots_.empty()) {
                noInstrument_ = noInstrument;
                slots_[0]->setVisible(!row_ && !noInstrument_);
                resized();
            }
            // Empty inserts don't take a row: the chain shows what is loaded,
            // and "+ effect" adds after the last one.
            std::vector<bool> filled;
            for (const auto& sl : track->slots) filled.push_back(!sl.spec.empty() || !sl.error.empty());
            setFilled(filled, 1);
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
            std::vector<bool> filled;
            for (const auto& sl : bus->slots) filled.push_back(!sl.kind.empty() || !sl.error.empty());
            setFilled(filled, 0);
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
        const bool haveInfo = session().stripInfo(id_, info);
        if (haveInfo) {
            // Outputs: groups (not this one or any inside it), output pairs, none.
            std::vector<std::string> ids;
            juce::StringArray labels;
            for (const auto& g : snap.groups) {
                if (g.id == id_ || (kind_ != Kind::Track && insideGroup(g.id, id_, snap.groups))) continue;
                ids.push_back(g.id);
                labels.add("> " + juce::String(g.name));
            }
            for (int p = 0; p < kOutputPairs; ++p) {
                ids.push_back("out:" + std::to_string(p * 2 + 1) + "-" + std::to_string(p * 2 + 2));
                labels.add("Out " + juce::String(p * 2 + 1) + "-" + juce::String(p * 2 + 2));
            }
            ids.push_back("none");
            labels.add("None");
            if (ids != outputIds_ || labels != outputLabels_ || output_.getNumItems() == 0) {
                outputIds_ = ids;
                outputLabels_ = labels;
                output_.clear(juce::dontSendNotification);
                for (int i = 0; i < labels.size(); ++i) output_.addItem(labels[i], i + 1);
            }
            for (size_t i = 0; i < outputIds_.size(); ++i)
                if (outputIds_[i] == info.output) output_.setSelectedId(static_cast<int>(i) + 1, juce::dontSendNotification);
        }
        if (kind_ == Kind::Track && haveInfo) {
            std::vector<std::string> ids, names;
            for (const auto& b : snap.buses) {
                ids.push_back(b.id);
                names.push_back(b.name.empty() ? b.id : b.name);
            }
            busIds_ = ids;
            busNames_ = names;
            int used = 0;
            for (const auto& s : info.sends)
                if (!s.bus.empty()) ++used;
            sends_.setButtonText(used ? "Sends " + juce::String(used) : juce::String("Sends"));
            sendInfo_ = info.sends;
        }
        if (haveInfo && kind_ != Kind::Vca) {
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
            if (c.number) {
                c.number->setControlValue(ci.value);
                if (c.number->automated != ci.automated || c.number->highlighted != learning) {
                    c.number->automated = ci.automated;
                    c.number->highlighted = learning;
                    c.number->repaint();
                }
            }
            if (c.slider) {
                if (!c.slider->isMouseButtonDown()) c.slider->setValue(ci.value, juce::dontSendNotification);
                setAutomated(*c.slider, ci.automated);
                if (c.slider->highlighted != learning) {
                    c.slider->highlighted = learning;
                    c.slider->repaint();
                }
            }
            if (c.meter) {
                c.meter->setValue(ci.value);
                c.meter->setTooltip(juce::String(ci.spec.label) + ": " + formatControl(ci.spec, ci.value));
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
        if (kind_ == Kind::Group) {
            auto it = snap.loudness.find(id_);
            if (it != snap.loudness.end()) loudness_.setReading(it->second);
        }
        updating_ = false;
    }

    void paint(juce::Graphics& g) override {
        const auto& t = T();
        const auto bg = kind_ == Kind::Track ? t.panel : topLevel_ ? t.header : t.panelAlt;
        auto r = getLocalBounds().reduced(2).toFloat();
        g.setColour(bg);
        g.fillRoundedRectangle(r, t.radius);
        g.setColour(t.border);
        g.drawRoundedRectangle(r, t.radius, t.borderWidth);

        // Header: a colour bar (the track's own colour or its group's when one is set, else the clock's),
        // the name, then a clock badge and group chips.
        auto h = header_.toFloat();
        const auto barColour = colour_ >= 0 ? t.clockColour(colour_) : clockIndex_ >= 0 ? t.clockColour(clockIndex_) : t.border;
        if (row_) {
            paintRow(g, barColour);
            return;
        }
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
        if (kind_ != Kind::Track) {
            g.setColour(t.textDim);
            juce::String what = kind_ == Kind::Vca ? "VCA" : "Group";
            if (link_) what << " (link)";
            g.drawText(what + ", " + juce::String(memberCount_) + " inside", badges, juce::Justification::centred, true);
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
        // Empty slot rows, there to line this strip up with a longer chain.
        if (kind_ != Kind::Vca) {
            g.setColour(t.border.withAlpha(0.6f));
            const float dash[] = {3.0f, 3.0f};
            for (const auto& p : padRows_) {
                const auto b = p.toFloat().reduced(1.0f, 0.5f);
                juce::Path outline;
                outline.addRoundedRectangle(b, t.radius);
                juce::Path dashed;
                juce::PathStrokeType(1.0f).createDashedStroke(dashed, outline, dash, 2);
                g.fillPath(dashed);
            }
        }
        if (latency_ > 0 && !latencyArea_.isEmpty()) {
            g.setColour(t.textDim);
            g.drawText(juce::String(latency_) + " smp", latencyArea_, juce::Justification::centred);
        }
    }

    void paintRow(juce::Graphics& g, juce::Colour barColour) {
        const auto& t = T();
        g.setColour(barColour);
        g.fillRoundedRectangle(bar_.toFloat(), 2.0f);
        if (!twist_.isEmpty()) {
            // A folder's arrow: down when open, right when folded.
            const bool folded = view_.collapsed_.count(id_) > 0;
            auto a = twist_.toFloat().withSizeKeepingCentre(8.0f, 8.0f);
            juce::Path p;
            if (folded) p.addTriangle(a.getX(), a.getY(), a.getRight(), a.getCentreY(), a.getX(), a.getBottom());
            else p.addTriangle(a.getX(), a.getY(), a.getRight(), a.getY(), a.getCentreX(), a.getBottom());
            g.setColour(memberCount_ > 0 ? t.text : t.textDim);
            g.fillPath(p);
        }
        auto h = header_;
        g.setFont(t.font(t.fontSize - 1.0f, true));
        const auto nameW = std::min(h.getWidth(), juce::roundToInt(juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), name_)) + 6);
        g.setColour(t.text);
        g.drawFittedText(name_, h.removeFromLeft(nameW), juce::Justification::centredLeft, 1);
        g.setFont(t.font(std::max(8.0f, t.smallFontSize - 2.0f)));
        g.setColour(t.textDim);
        juce::String what;
        if (kind_ == Kind::Vca) what = "VCA";
        else if (kind_ == Kind::Group) what = link_ ? "Group (link)" : "Group";
        else what = juce::String(clock_);
        if (kind_ != Kind::Track) what << ", " << memberCount_ << " inside";
        g.drawFittedText(what, h.reduced(4, 0), juce::Justification::centredLeft, 1, 0.9f);
        for (const auto& c : controls_) {
            if (c.labelArea.isEmpty() || !c.spec.main) continue;
            g.setColour(c.learned.empty() ? t.textDim : t.accent);
            g.drawFittedText(c.valueText, c.labelArea, juce::Justification::centredRight, 1, 0.8f);
        }
    }

    void resizedRow() {
        auto r = getLocalBounds().reduced(4, 3);
        r.removeFromLeft(depth_ * kRowIndent);
        bar_ = r.removeFromLeft(4);
        r.removeFromLeft(5);
        latencyArea_ = {};
        std::vector<Control*> knobs, toggles;
        Control* main = nullptr;
        for (auto& c : controls_) {
            c.labelArea = {};
            if (c.button) toggles.push_back(&c);
            else if (c.spec.main && !main) main = &c;
            else knobs.push_back(&c);
        }
        // Line one: the folder arrow, the name, then the toggles on the right.
        auto line = r.removeFromTop(kRow);
        twist_ = kind_ != Kind::Track ? line.removeFromLeft(14) : juce::Rectangle<int>();
        const int roomForToggles = std::max(0, (line.getWidth() - 70) / kRowToggle);
        const int shownToggles = std::min(roomForToggles, static_cast<int>(toggles.size()));
        auto toggleArea = line.removeFromRight(shownToggles * kRowToggle);
        for (int i = 0; i < static_cast<int>(toggles.size()); ++i) {
            toggles[static_cast<size_t>(i)]->button->setVisible(i < shownToggles);
            if (i < shownToggles) toggles[static_cast<size_t>(i)]->button->setBounds(toggleArea.removeFromLeft(kRowToggle).reduced(1, 1));
        }
        header_ = line;
        r.removeFromTop(3);
        // Line two: the fader with its meter under it, its value, then knobs.
        const int roomForKnobs = std::max(0, (r.getWidth() - 150) / kRowKnob);
        const int shownKnobs = std::min(roomForKnobs, static_cast<int>(knobs.size()));
        auto knobArea = r.removeFromRight(shownKnobs * kRowKnob);
        for (int i = 0; i < static_cast<int>(knobs.size()); ++i) {
            auto& k = *knobs[static_cast<size_t>(i)];
            auto* comp = k.component();
            comp->setVisible(i < shownKnobs);
            if (i < shownKnobs) comp->setBounds(knobArea.removeFromLeft(kRowKnob).withSizeKeepingCentre(kRowKnob, std::min(26, knobArea.getHeight())));
        }
        if (shownKnobs > 0) r.removeFromRight(4);
        // The volume as a dB number, then a group's loudness where it fits,
        // the meter filling the rest of the line.
        if (main) {
            main->number->setBounds(r.removeFromRight(std::min(72, r.getWidth() / 2)).withSizeKeepingCentre(std::min(72, r.getWidth() / 2), std::min(22, r.getHeight())));
            r.removeFromRight(4);
        }
        if (kind_ == Kind::Group) {
            const bool fits = r.getWidth() > 100;
            loudness_.setVisible(fits);
            if (fits) {
                loudness_.setBounds(r.removeFromRight(44).withSizeKeepingCentre(44, std::min(16, r.getHeight())));
                r.removeFromRight(4);
            }
        }
        if (kind_ != Kind::Vca) {
            meter_.setShowScale(false);
            meter_.setBounds(r.withSizeKeepingCentre(r.getWidth(), std::min(10, r.getHeight())));
        }
    }

    void resized() override {
        padRows_.clear();
        if (row_) {
            resizedRow();
            return;
        }
        twist_ = {};
        for (auto& c : controls_) {
            if (auto* comp = c.component()) comp->setVisible(true);
        }
        auto r = getLocalBounds().reduced(5);
        header_ = r.removeFromTop(37);
        r.removeFromTop(3);
        // Every strip in the view reserves the same rows (StripRows), so the
        // meter is the same size everywhere and pan, volume, mute/solo and
        // output line up. Rows a strip doesn't use stay empty.
        const StripRows& shared = view_.sharedRows_;
        padRows_.clear();
        // The instrument row: a MIDI track's instrument, blank on the others.
        if (shared.instrument > 0) {
            auto row = r.removeFromTop(kRow);
            if (!slots_.empty() && kind_ == Kind::Track && !row_) {
                slots_[0]->setVisible(slotShown(0));
                if (slotShown(0)) slots_[0]->setBounds(row.reduced(0, 1));
            }
        } else if (!slots_.empty() && kind_ == Kind::Track) {
            slots_[0]->setVisible(false);
        }
        // Then the inserts: as many rows as the longest chain (while they
        // leave the meter room; the rest live in the devices view), "+ effect"
        // after this strip's last one, and empty rows below it.
        const int below = 3 + (kRow + 4) + shared.knobRows * kKnobCell  // sends row, knobs
                          + (kRow + 2) + (shared.loudness > 0 ? (r.getWidth() >= 100 ? 17 : 29) : 0) + shared.latency * 12
                          + shared.toggleRows * (kRow + 4) + 3 + (shared.volume > 0 ? kRow + 9 : 0) + kMinMeter;
        const int room = (r.getHeight() - below) / kRow - 1;  // the "+ effect" row
        const int effectRows = sharedEffectRows(shared, room);
        auto slotArea = r.removeFromTop((effectRows + 1) * kRow);
        int shown = 0;
        hiddenSlots_ = 0;
        const size_t first = kind_ == Kind::Track ? 1 : 0;
        for (size_t i = first; i < slots_.size(); ++i) {
            auto& sb = *slots_[i];
            if (!slotShown(i)) {
                sb.setVisible(false);
                continue;
            }
            const bool fits = shown < effectRows;
            sb.setVisible(fits);
            if (fits) {
                sb.setBounds(slotArea.removeFromTop(kRow).reduced(0, 1));
                ++shown;
            } else {
                ++hiddenSlots_;
            }
        }
        if (addSlot_.isVisible()) {
            addSlot_.setButtonText(hiddenSlots_ > 0 ? juce::String(hiddenSlots_) + " more..." : juce::String("+ effect"));
            addSlot_.setTooltip(hiddenSlots_ > 0 ? "Show the whole chain in the devices view"
                                                 : "Add an effect after the last one");
            addSlot_.setBounds(slotArea.removeFromTop(kRow).reduced(0, 1));
            // Rows another strip uses: empty slots here, to click or drop on.
            while (slotArea.getHeight() >= kRow) padRows_.push_back(slotArea.removeFromTop(kRow).reduced(0, 1));
        }
        r.removeFromTop(3);
        {
            auto row = r.removeFromTop(kRow + 2);
            const int w = row.getWidth() / 2;
            if (kind_ == Kind::Track) sends_.setBounds(row.removeFromLeft(w).reduced(1, 1));
            else collapse_.setBounds((kind_ == Kind::Vca ? row : row.removeFromLeft(w)).reduced(1, 1));
            if (kind_ != Kind::Vca) auto_.setBounds(row.reduced(1, 1));
        }
        r.removeFromTop(2);

        // Knobs, two to a row, in as many rows as the strip with the most.
        std::vector<Control*> knobs, toggles;
        Control* main = nullptr;
        for (auto& c : controls_) {
            c.labelArea = {};
            if (c.button) toggles.push_back(&c);
            else if (c.spec.main && !main) main = &c;
            else knobs.push_back(&c);
        }
        const int cellW = r.getWidth() / 2;
        auto knobArea = r.removeFromTop(shared.knobRows * kKnobCell);
        for (size_t i = 0; i < knobs.size(); i += 2) {
            auto row = knobArea.removeFromTop(kKnobCell);
            for (size_t k = i; k < std::min(i + 2, knobs.size()); ++k) {
                auto cell = row.removeFromLeft(cellW);
                knobs[k]->labelArea = cell.removeFromBottom(12);
                if (knobs[k]->number)
                    knobs[k]->number->setBounds(cell.withSizeKeepingCentre(cell.getWidth() - 2, std::min(20, cell.getHeight())));
                else if (knobs[k]->meter)
                    knobs[k]->meter->setBounds(cell.withSizeKeepingCentre(cell.getWidth() - 2, std::min(16, cell.getHeight())));
                else
                    knobs[k]->slider->setBounds(cell.withSizeKeepingCentre(std::min(cell.getWidth(), 34), cell.getHeight()));
            }
        }
        // From the bottom: the output, the loudness badge, latency, then the
        // toggles three to a row (the first row lowest, so M/S line up).
        output_.setBounds(r.removeFromBottom(kRow + 2).reduced(0, 1));
        if (shared.loudness > 0) {
            auto badge = r.removeFromBottom(r.getWidth() >= 100 ? 16 : 28).reduced(0, 1);
            r.removeFromBottom(1);
            loudness_.setVisible(kind_ == Kind::Group);
            if (kind_ == Kind::Group) loudness_.setBounds(badge);
        }
        latencyArea_ = {};
        if (shared.latency > 0) {
            auto area = r.removeFromBottom(12);
            if (latency_ > 0) latencyArea_ = area;
        }
        auto toggleArea = r.removeFromBottom(shared.toggleRows * (kRow + 4));
        for (size_t i = 0; i < toggles.size(); i += 3) {
            auto row = toggleArea.removeFromBottom(kRow + 4);
            const size_t n = std::min<size_t>(3, toggles.size() - i);
            const int w = row.getWidth() / static_cast<int>(n);
            for (size_t k = 0; k < n; ++k) toggles[i + k]->button->setBounds(row.removeFromLeft(w).reduced(1, 1));
        }
        r.removeFromBottom(3);

        // The volume as a dB number at the bottom, the meter (with its
        // scale) standing in what is left above it.
        if (shared.volume > 0) {
            auto num = r.removeFromBottom(kRow + 6);
            if (main) main->number->setBounds(num.reduced(1, 1));
            r.removeFromBottom(3);
        }
        if (kind_ != Kind::Vca) {
            meter_.setShowScale(r.getWidth() >= 24 + LevelMeter::kScaleWidth);
            meter_.setBounds(r.withSizeKeepingCentre(std::min(r.getWidth(), 40), r.getHeight()));
        }
    }

    // What this strip needs; the view takes the most of each over all strips.
    StripRows wants() const {
        StripRows w;
        if (kind_ == Kind::Track && !noInstrument_ && !slots_.empty()) w.instrument = 1;
        for (size_t i = kind_ == Kind::Track ? 1 : 0; i < slots_.size(); ++i)
            if (slotShown(i)) ++w.effects;
        int knobs = 0, toggles = 0;
        bool main = false;
        for (const auto& c : controls_) {
            if (c.button) ++toggles;
            else if (c.spec.main && !main) main = true;
            else ++knobs;
        }
        w.knobRows = (knobs + 1) / 2;
        w.toggleRows = (toggles + 2) / 3;
        w.volume = main ? 1 : 0;
        w.loudness = kind_ == Kind::Group ? 1 : 0;
        w.latency = latency_ > 0 ? 1 : 0;
        return w;
    }
    StripRows laidOut_;  // what wants() said when the view last aligned

    void mouseDown(const juce::MouseEvent& e) override {
        if (!padAt(e.getPosition()).isEmpty()) {
            if (!view_.locked_) addEffect();
            return;
        }
        if (!twist_.isEmpty() && twist_.expanded(4).contains(e.getPosition())) {
            if (memberCount_ > 0) view_.toggleCollapsed(id_);
            return;
        }
        if (header_.contains(e.getPosition())) showStripMenu();
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override {
        if (kind_ == Kind::Track && header_.contains(e.getPosition())) view_.host_.openEditors(id_);
    }

private:
    struct Control {
        ControlSpec spec;
        std::unique_ptr<ControlSlider> slider;  // knobs
        std::unique_ptr<ControlNumber> number;  // the volume and other faders: a number to drag or type
        std::unique_ptr<ControlButton> button;
        std::unique_ptr<ControlMeter> meter;    // a readout: shown, never moved
        std::string learned, source;
        juce::Component* component() const {
            return number ? static_cast<juce::Component*>(number.get())
                   : slider ? static_cast<juce::Component*>(slider.get())
                   : meter ? static_cast<juce::Component*>(meter.get())
                           : static_cast<juce::Component*>(button.get());
        }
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
            if (ci.spec.kind == "meter") {
                c.meter = std::make_unique<ControlMeter>();
                c.meter->spec = ci.spec;
                c.meter->onMenu = [this, cid] { showControlMenu(cid); };
                addAndMakeVisible(*c.meter);
            } else if (ci.spec.kind == "toggle") {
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
            } else if (ci.spec.main || ci.spec.kind == "fader") {
                c.number = std::make_unique<ControlNumber>();
                c.number->configure(ci.spec);
                c.number->onControlChange = [this, cid](double v) {
                    if (!updating_) set(cid, static_cast<float>(v));
                };
                c.number->onMenu = [this, cid] { showControlMenu(cid); };
                const std::string target = ci.spec.target;
                c.number->onDragStart = [this, target] { session().touchControl(id_, target, true); };
                c.number->onDragEnd = [this, target] { session().touchControl(id_, target, false); };
                addAndMakeVisible(*c.number);
            } else {
                c.slider = std::make_unique<ControlSlider>();
                c.slider->configure(ci.spec, false);
                auto* s = c.slider.get();
                c.slider->onValueChange = [this, cid, s] {
                    if (!updating_) set(cid, static_cast<float>(s->getValue()));
                };
                c.slider->onMenu = [this, cid] { showControlMenu(cid); };
                // Holding a fader is a touch: Touch mode records until it is let go.
                const std::string target = ci.spec.target;
                c.slider->onDragStart = [this, target] { session().touchControl(id_, target, true); };
                c.slider->onDragEnd = [this, target] { session().touchControl(id_, target, false); };
                addAndMakeVisible(*c.slider);
            }
            controls_.push_back(std::move(c));
        }
        // A strip without a main control shows its first fader as one.
        bool hasMain = false;
        for (const auto& c : controls_) hasMain = hasMain || (c.spec.main && c.number);
        if (!hasMain)
            for (auto& c : controls_)
                if (c.number && c.spec.kind == "fader") {
                    c.spec.main = true;
                    break;
                }
        applyOrientation();
        resized();
    }

    // The volume and other faders are numbers (ControlNumber); the sliders
    // left are knobs, in a column or a row alike.
    void applyOrientation() {
        for (auto& c : controls_)
            if (c.slider) c.slider->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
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
        if (c->meter) {
            // Nothing to learn or reset on a meter.
            m.addItem(5, "Remove from this strip", open);
            m.showMenuAsync(juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<Strip>(this), control](int r) {
                if (safe && r == 5) safe->session().unpinControl(safe->id_, control);
            });
            return;
        }
        if (learning) m.addItem(3, "Cancel MIDI learn");
        else m.addItem(1, c->learned.empty() ? juce::String("MIDI learn") : "MIDI learn again (now " + juce::String(c->learned) + ")", open);
        if (!c->learned.empty()) m.addItem(2, "Forget MIDI (" + juce::String(c->learned) + ")", open);
        m.addSeparator();
        if (c->slider) m.addItem(6, "Type a value...");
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
            } else if (r == 6) {
                if (const Control* now = safe->find(control); now && now->slider)
                    askSliderValue(*now->slider, juce::String(now->spec.label),
                                   [safe, control](double v) {
                                       if (safe) safe->set(control, static_cast<float>(v));
                                   });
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
        if (busIds_.empty()) m.addItem(-1, "Add a group first (+ Group above)", false);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(row_ ? static_cast<juce::Component*>(this) : &sends_),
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
        if (view_.locked_) return;  // show-safe: groups, pins and routing stay as they are
        auto& s = session();
        juce::PopupMenu m;
        m.addSectionHeader(name_);
        const auto groups = s.groups();
        GroupInfo self;
        const bool isGroup = s.group(id_, self);
        // Ids: 10+ move into a group, 200 new group around it, 201 new VCA,
        // 210 sum, 211 vca, 212 link, 400 ungroup, 600 editors, 601 devices,
        // 1000+ parameters to pin.
        juce::PopupMenu into;
        for (size_t i = 0; i < groups.size(); ++i) {
            const auto& g = groups[i];
            if (g.id == id_ || (isGroup && insideGroup(g.id, id_, groups))) continue;
            into.addItem(10 + static_cast<int>(i), juce::String(g.name), true,
                         std::find(g.members.begin(), g.members.end(), id_) != g.members.end());
        }
        m.addSubMenu("Move into group", into);
        m.addItem(200, "New group around this strip");
        m.addItem(201, "New VCA around this strip");
        if (isGroup) {
            m.addSeparator();
            m.addItem(210, "Sum: its own effects and fader", true, self.kind == "sum");
            m.addItem(211, "VCA: scales what is inside", true, self.kind == "vca");
            m.addItem(212, "Link: what is inside moves together", true, self.link);
            m.addItem(400, "Ungroup (remove this group)");
        }
        // Pin any parameter of a slot as a knob on this strip.
        std::vector<std::pair<int, std::string>> params;  // slot, parameter id
        std::vector<std::pair<int, std::string>> meters;  // slot, readout id
        if (kind_ != Kind::Vca) {
            m.addSeparator();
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
            // And what a device shows (gain reduction, a looper's place) as a meter.
            juce::PopupMenu show;
            for (int slot = 0; slot < numSlots; ++slot) {
                const auto list = s.readouts(id_, slot);
                if (list.empty()) continue;
                juce::PopupMenu sub;
                for (const auto& r : list) {
                    if (!r.info.names.empty()) continue;  // words (a tuner's note) do not fit a bar
                    sub.addItem(5000 + static_cast<int>(meters.size()), juce::String(r.info.name));
                    meters.push_back({slot, r.info.id});
                }
                if (sub.getNumItems() > 0) show.addSubMenu(slots_[static_cast<size_t>(slot)]->getButtonText(), sub);
            }
            if (!meters.empty()) m.addSubMenu("Add a meter for a readout", show);
            m.addItem(601, "Show devices");
        }
        if (kind_ == Kind::Track) m.addItem(600, "Open plugin editors");
        // Rows mode hides the output, sends and automation: they live here.
        // Ids: 700+ output, 800 sends, 801 automation.
        if (row_) {
            m.addSeparator();
            juce::PopupMenu out;
            for (size_t i = 0; i < outputIds_.size(); ++i)
                out.addItem(700 + static_cast<int>(i), outputLabels_[static_cast<int>(i)], true,
                            output_.getSelectedId() == static_cast<int>(i) + 1);
            m.addSubMenu("Output: " + output_.getText(), out);
            if (kind_ == Kind::Track) m.addItem(800, sends_.getButtonText() + "...");
            if (kind_ != Kind::Vca) m.addItem(801, "Play automation", true, auto_.getToggleState());
        }
        m.showMenuAsync(juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<Strip>(this), groups, params, meters,
                                                     self](int r) {
            if (!safe || r <= 0) return;
            auto& ses = safe->session();
            std::string error;
            if (r >= 700 && r < 800 && r - 700 < static_cast<int>(safe->outputIds_.size())) {
                ses.setOutput(safe->id_, safe->outputIds_[static_cast<size_t>(r - 700)], error);
            } else if (r == 800) {
                safe->showSendMenu();
            } else if (r == 801) {
                ses.setAutomationEnabled(safe->id_, !safe->auto_.getToggleState());
            } else if (r >= 5000) {
                const auto& [slot, rid] = meters[static_cast<size_t>(r - 5000)];
                ControlSpec spec;
                spec.target = "readout:" + std::to_string(slot) + ":" + rid;
                ses.pinControl(safe->id_, spec, error);
            } else if (r >= 1000) {
                const auto& [slot, pid] = params[static_cast<size_t>(r - 1000)];
                ControlSpec spec;
                spec.target = "param:" + std::to_string(slot) + ":" + pid;
                ses.pinControl(safe->id_, spec, error);
            } else if (r == 601) {
                if (safe->view_.host_.showDevices) safe->view_.host_.showDevices(safe->id_);
            } else if (r == 600) {
                safe->view_.host_.openEditors(safe->id_);
            } else if (r == 400) {
                ses.removeGroup(safe->id_);
            } else if (r >= 210 && r <= 212) {
                GroupInfo g = self;
                if (r == 210) g.kind = "sum";
                if (r == 211) g.kind = "vca";
                if (r == 212) g.link = !g.link;
                ses.updateGroup(g, error);
            } else if (r == 200 || r == 201) {
                ses.addGroup({}, r == 200 ? "sum" : "vca", {safe->id_}, error);
            } else if (r >= 10 && r - 10 < static_cast<int>(groups.size())) {
                ses.setOutput(safe->id_, groups[static_cast<size_t>(r - 10)].id, error);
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
    bool link_ = false;
    bool row_ = false;
    int depth_ = 0;
    juce::Rectangle<int> bar_, twist_;

public:
    bool topLevel_ = false;  // a group going straight to outputs: pinned on the right

private:
    std::vector<std::pair<juce::String, int>> chips_;
    juce::Rectangle<int> header_, latencyArea_;
    std::vector<std::unique_ptr<juce::TextButton>> slots_;
    bool noInstrument_ = false;  // an audio track: no instrument slot shown
    juce::TextButton addSlot_;
    int hiddenSlots_ = 0;  // slots the strip had no room for
    std::vector<bool> filled_;  // which slots hold something
    int nextSlot_ = 1;          // where "+ effect" adds: after the last loaded slot
    // A slot gets a row when it holds something, or it is a MIDI track's instrument.
    bool slotShown(size_t i) const {
        if (kind_ == Kind::Track && i == 0) return !noInstrument_;
        return i < filled_.size() && filled_[i];
    }
    void setFilled(const std::vector<bool>& filled, int first) {
        int next = first;
        for (size_t i = static_cast<size_t>(first); i < filled.size(); ++i)
            if (filled[i]) next = static_cast<int>(i) + 1;
        if (filled == filled_ && next == nextSlot_) return;
        filled_ = filled;
        nextSlot_ = next;
        resized();
    }
    bool dragOver_ = false;
    int dropSlot_ = -1;
    juce::Rectangle<int> dropPad_;
    std::vector<juce::Rectangle<int>> padRows_;  // empty slot rows (another strip's chain is longer)
    juce::Rectangle<int> padAt(juce::Point<int> p) const {
        if (kind_ == Kind::Vca) return {};
        for (const auto& r : padRows_)
            if (r.contains(p)) return r;
        return {};
    }
    // "+ effect" and the empty rows: add after the last loaded slot.
    void addEffect() {
        if (kind_ == Kind::Track) view_.host_.trackSlotMenu(id_, nextSlot_, addSlot_);
        else if (kind_ == Kind::Group) view_.host_.busSlotMenu(id_, nextSlot_, addSlot_);
    }

    int slotAt(juce::Point<int> p) const {
        if (!padAt(p).isEmpty()) return nextSlot_;
        for (size_t i = 0; i < slots_.size(); ++i)
            if (slots_[i]->isVisible() && slots_[i]->getBounds().contains(p)) return static_cast<int>(i);
        return -1;
    }
    juce::TextButton sends_{"Sends"}, auto_{"auto"}, collapse_{"hide"};
    juce::ComboBox output_;
    LevelMeter meter_;
    LoudnessBadge loudness_;  // sum groups
    std::vector<Control> controls_;
    juce::String signature_;
    std::vector<std::string> busIds_, busNames_, outputIds_;
    juce::StringArray outputLabels_;
    std::vector<SendInfo> sendInfo_;
};

// ------------------------------------------------------------------ MixerView

MixerView::MixerView(Session& session, Host host) : session_(session), host_(std::move(host)) {
    addBusButton_.setTooltip("Add an empty group: tracks and groups can go into it, and tracks can send to it");
    addBusButton_.onClick = [this] { session_.addBus(); };
    groupButton_.setTooltip("Groups: the mix outputs, groups to bounce when exporting, removing groups. Put a strip in "
                            "a group from the menu on its name, or with its output.");
    groupButton_.onClick = [this] { showGroupMenu(); };
    exportButton_.onClick = [this] {
        if (rows_ && !session_.exportStatus().running) showExportMenu();
        else startExport();
    };
    formatBox_.addItemList({"WAV 24-bit", "WAV 16-bit", "WAV 32-bit float", "FLAC 24-bit", "FLAC 16-bit"}, 1);
    formatBox_.setSelectedId(1, juce::dontSendNotification);
    stemsButton_.setTooltip("Also write one file per track and group, lined up with the mix");
    loopOnlyButton_.setTooltip("Export only the stretch between the loop's ends, whether or not looping is on");
    normalizeButton_.setTooltip("Turn every exported file up or down by one amount so the mix peaks at -1 dBFS");
    loudnessButton_.setTooltip("Loudness of the mix outputs (EBU R128): momentary, short-term and integrated LUFS, and "
                               "the highest true peak. Click for the full meter.");
    loudnessButton_.onClick = [this] {
        if (host_.showLoudness) host_.showLoudness("mix");
    };
    for (auto* c : std::initializer_list<juce::Component*>{&addBusButton_, &groupButton_, &exportButton_, &formatBox_,
                                                           &stemsButton_, &loopOnlyButton_, &normalizeButton_, &statusLabel_, &loudnessButton_})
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
    g.drawHorizontalLine(headerHeight() - 1, 0.0f, static_cast<float>(getWidth()));
}

int MixerView::headerHeight() const { return rows_ ? kHeaderHeight * 2 - 4 : kHeaderHeight; }

void MixerView::resized() {
    // Narrow and tall (a side rail): strips become rows, groups become
    // folders, and the header takes two lines.
    const bool rows = getWidth() < 420 && getHeight() > getWidth();
    if (rows != rows_) {
        rows_ = rows;
        formatBox_.setVisible(!rows_);
        stemsButton_.setVisible(!rows_);
        loopOnlyButton_.setVisible(!rows_);
        normalizeButton_.setVisible(!rows_);
        exportButton_.setTooltip(rows_ ? "Export the mix: choose the format, stems, then a folder" : juce::String());
        keys_.clear();  // rebuild in the other order
        refresh();
    }
    auto r = getLocalBounds();
    if (rows_) {
        auto header = r.removeFromTop(headerHeight()).reduced(6, 3);
        auto line = header.removeFromTop(header.getHeight() / 2).reduced(0, 1);
        const int w = (line.getWidth() - 8) / 3;
        addBusButton_.setBounds(line.removeFromLeft(w));
        line.removeFromLeft(4);
        groupButton_.setBounds(line.removeFromLeft(w));
        line.removeFromLeft(4);
        exportButton_.setBounds(line);
        loudnessButton_.setBounds(header.reduced(0, 1));
        statusLabel_.setBounds(r.removeFromBottom(statusLabel_.getText().isEmpty() ? 0 : 20));
        layoutStrips();
        return;
    }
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
    header.removeFromLeft(4);
    loopOnlyButton_.setBounds(header.removeFromLeft(96));
    header.removeFromLeft(4);
    normalizeButton_.setBounds(header.removeFromLeft(96));
    loudnessButton_.setBounds(header.removeFromRight(std::min(330, std::max(200, header.getWidth() / 2))));
    header.removeFromRight(6);
    statusLabel_.setBounds(header);
    layoutStrips();
}

void MixerView::layoutStrips() {
    auto r = getLocalBounds().withTrimmedTop(headerHeight());
    if (rows_) {
        r.removeFromBottom(statusLabel_.getBounds().getHeight());
        // Groups going straight to outputs sit at the bottom, like a master.
        auto pinnedArea = r.removeFromBottom(static_cast<int>(pinned_.size()) * kRowHeight);
        for (auto& p : pinned_) p->setBounds(pinnedArea.removeFromTop(kRowHeight));
        viewport_.setBounds(r);
        const int w = r.getWidth() - viewport_.getScrollBarThickness();
        strips_.setSize(w, std::max(r.getHeight(), static_cast<int>(scrolling_.size()) * kRowHeight));
        for (size_t i = 0; i < scrolling_.size(); ++i)
            scrolling_[i]->setBounds(0, static_cast<int>(i) * kRowHeight, w, kRowHeight);
        return;
    }
    const int w = stripWidth();
    const int h = std::max(kMinStripHeight, r.getHeight());
    const bool scroll = h > r.getHeight();
    // Pinned strips (groups going straight to outputs) on the right; if the
    // view is short they shrink to fit rather than scroll, so they are always whole.
    // Not scrolling, they are exactly as tall as the others so everything lines up.
    auto pinnedArea = r.removeFromRight(static_cast<int>(pinned_.size()) * w);
    viewport_.setBounds(r);
    const int sh = scroll ? h - viewport_.getScrollBarThickness() : r.getHeight() - viewport_.getScrollBarThickness();
    strips_.setSize(std::max(r.getWidth(), static_cast<int>(scrolling_.size()) * w), std::max(sh, kMinStripHeight - 16));
    const int pinnedH = std::max(200, std::min(r.getHeight(), strips_.getHeight()));
    for (size_t i = 0; i < pinned_.size(); ++i) pinned_[i]->setBounds(pinnedArea.removeFromLeft(w).withHeight(pinnedH));
    for (size_t i = 0; i < scrolling_.size(); ++i)
        scrolling_[i]->setBounds(static_cast<int>(i) * w, 0, w, strips_.getHeight());
    alignStrips(true);
}

// Every strip takes the same rows (the most any strip needs of each), so
// meters are one size and the controls under them line up across the view.
void MixerView::alignStrips(bool force) {
    std::vector<StripRows> all;
    for (auto& s : scrolling_) all.push_back(s->wants());
    for (auto& s : pinned_) all.push_back(s->wants());
    const StripRows shared = alignRows(all);
    const bool changed = shared != sharedRows_;
    sharedRows_ = shared;
    auto relayout = [&](Strip& s) {
        const StripRows w = s.wants();
        if (force || changed || w != s.laidOut_) {
            s.laidOut_ = w;
            s.resized();
            s.repaint();
        }
    };
    for (auto& s : scrolling_) relayout(*s);
    for (auto& s : pinned_) relayout(*s);
}

void MixerView::timerCallback() { refresh(); }

void MixerView::showGroupMenu() {
    juce::PopupMenu m;
    const auto groups = session_.groups();
    const std::string target = session_.mixTarget();
    // Ids: 1+ mix outputs, 100+ remove, 300+ bounce.
    juce::PopupMenu mix;
    for (int p = 0; p < kOutputPairs; ++p) {
        const std::string o = "out:" + std::to_string(p * 2 + 1) + "-" + std::to_string(p * 2 + 2);
        mix.addItem(1 + p, "Out " + juce::String(p * 2 + 1) + "-" + juce::String(p * 2 + 2), !locked_, o == target);
    }
    m.addSubMenu("Mix outputs (loudness, export): " + outputLabel(target, groups), mix);
    if (!groups.empty()) {
        juce::PopupMenu bounce, remove;
        for (size_t i = 0; i < groups.size(); ++i) {
            const auto& g = groups[i];
            const bool picked = std::find(bounce_.begin(), bounce_.end(), g.id) != bounce_.end();
            bounce.addItem(300 + static_cast<int>(i), juce::String(g.name), g.kind == "sum", picked);
            remove.addItem(100 + static_cast<int>(i), juce::String(g.name) + " (" +
                                                          juce::String(static_cast<int>(g.members.size())) + " inside)",
                           !locked_);
        }
        m.addSubMenu("Bounce when exporting", bounce);
        m.addSubMenu("Ungroup", remove);
    }
    m.addSeparator();
    m.addItem(-1, "Move strips into groups from the menu on their name, or with their output", false);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(groupButton_),
                    [safe = juce::Component::SafePointer<MixerView>(this), groups](int r) {
                        if (!safe || r <= 0) return;
                        std::string error;
                        if (r >= 300 && r - 300 < static_cast<int>(groups.size())) {
                            const auto& id = groups[static_cast<size_t>(r - 300)].id;
                            auto& b = safe->bounce_;
                            auto it = std::find(b.begin(), b.end(), id);
                            if (it == b.end()) b.push_back(id);
                            else b.erase(it);
                        } else if (r >= 100 && r - 100 < static_cast<int>(groups.size())) {
                            safe->session_.removeGroup(groups[static_cast<size_t>(r - 100)].id);
                        } else if (r >= 1 && r <= kOutputPairs) {
                            safe->session_.setMixTarget("out:" + std::to_string(r * 2 - 1) + "-" + std::to_string(r * 2), error);
                        }
                        if (!error.empty() && safe->host_.log) safe->host_.log("Mixer: " + juce::String(error));
                    });
}

void MixerView::toggleCollapsed(const std::string& group) {
    if (!collapsed_.erase(group)) collapsed_.insert(group);
    keys_.clear();  // rebuild
    refresh();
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
    for (const auto& g : snap.groups) {
        LoudnessInfo l;
        if (g.kind != "vca" && session_.loudness(g.id, l)) snap.loudness[g.id] = l;
    }
    snap.learning = session_.learning();

    // The group tree, flattened: what is inside a group comes just before
    // the group's own strip. Tracks outside any group first. Groups going
    // straight to outputs (like Main) are pinned on the right; the rest
    // scrolls. A collapsed group hides what is inside it.
    std::vector<std::string> keys;  // "t:" track, "g:" sum group, "v:" vca group; "P" prefix: pinned
    std::map<std::string, const GroupInfo*> byId;
    for (const auto& g : snap.groups) byId[g.id] = &g;
    std::vector<std::string> pinnedKeys;
    std::map<std::string, int> depth;  // rows mode: how far in a row sits
    std::function<void(const GroupInfo&, bool, int)> emit = [&](const GroupInfo& g, bool pinned, int d) {
        const std::string key = (g.kind == "vca" ? "v:" : "g:") + g.id;
        // Columns: what is inside comes before the group. Rows: the group is
        // a folder, with what is inside under it (a pinned group's insides
        // stay at the top level, the group itself at the bottom).
        if (rows_) {
            if (pinned) pinnedKeys.push_back(key);
            else keys.push_back(key);
            depth[key] = d;
        }
        const int inner = pinned ? d : d + 1;
        if (!collapsed_.count(g.id))
            for (const auto& c : g.members) {
                auto it = byId.find(c);
                if (it != byId.end()) emit(*it->second, false, inner);
                else {
                    keys.push_back("t:" + c);
                    depth["t:" + c] = inner;
                }
            }
        if (!rows_) {
            if (pinned) pinnedKeys.push_back(key);
            else keys.push_back(key);
        }
    };
    for (const auto& t : snap.state.tracks) {
        bool inGroup = false;
        for (const auto& g : snap.groups)
            inGroup = inGroup || std::find(g.members.begin(), g.members.end(), t.id) != g.members.end();
        if (!inGroup) keys.push_back("t:" + t.id);
    }
    for (const auto& g : snap.groups)
        if (!byId.count(g.output)) emit(g, true, 0);
    const size_t numScrolling = keys.size();
    keys.insert(keys.end(), pinnedKeys.begin(), pinnedKeys.end());
    if (keys != keys_) {
        keys_ = keys;
        scrolling_.clear();
        pinned_.clear();
        for (size_t i = 0; i < keys_.size(); ++i) {
            const std::string& key = keys_[i];
            const std::string id = key.substr(2);
            const auto kind = key[0] == 't' ? Strip::Kind::Track : key[0] == 'v' ? Strip::Kind::Vca : Strip::Kind::Group;
            auto s = std::make_unique<Strip>(*this, kind, id);
            s->setRowMode(rows_, depth.count(key) ? depth[key] : 0);
            if (i < numScrolling) {
                strips_.addAndMakeVisible(*s);
                scrolling_.push_back(std::move(s));
            } else {
                s->topLevel_ = true;
                addAndMakeVisible(*s);
                pinned_.push_back(std::move(s));
            }
        }
        layoutStrips();
    }
    for (auto& s : scrolling_) s->update(snap);
    for (auto& s : pinned_) s->update(snap);
    alignStrips(false);

    const LoudnessInfo l = session_.loudness();
    auto lufs = [](float v) { return v <= -70.0f ? juce::String("--") : juce::String(v, 1); };
    loudnessButton_.setButtonText("LUFS  M " + lufs(l.momentary) + "   S " + lufs(l.shortTerm) + "   I " +
                                  lufs(l.integrated) + "   TP " + (l.maxTruePeak <= -100.0f ? juce::String("--") : juce::String(l.maxTruePeak, 1)));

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
                                     juce::File(ex.files.empty() ? "" : ex.files.front()).getParentDirectory().getFullPathName() +
                                     (std::abs(ex.gainDb) < 0.05 ? juce::String()
                                                                 : ", turned " + juce::String(ex.gainDb > 0 ? "up " : "down ") +
                                                                       juce::String(std::abs(ex.gainDb), 1) + " dB"),
                                 juce::dontSendNotification);
    } else {
        const int latency = session_.mixLatency();
        statusLabel_.setText(latency > 0 ? "Delay compensation: " + juce::String(latency) + " samples" : juce::String(),
                             juce::dontSendNotification);
    }
    exportButton_.setButtonText(ex.running ? "Cancel" : "Export...");
    if (rows_ && (statusLabel_.getText().isEmpty() != (statusLabel_.getHeight() == 0))) resized();
    exportWasRunning_ = ex.running || (exportWasRunning_ && !ex.running && ex.finished);
}

void MixerView::showExportMenu() {
    juce::PopupMenu m;
    m.addSectionHeader("Export the mix");
    for (int i = 1; i <= formatBox_.getNumItems(); ++i)
        m.addItem(i, formatBox_.getItemText(i - 1), true, formatBox_.getSelectedId() == i);
    m.addSeparator();
    m.addItem(50, "Stems too (one file per track and group)", true, stemsButton_.getToggleState());
    {
        // Only the stretch between the loop's ends (whether or not looping is on).
        const auto t = session_.state().transport;
        const bool range = t.loopEndSeconds > t.loopStartSeconds + 0.01;
        auto clock = [](double s) {
            const int whole = static_cast<int>(s);
            return juce::String(whole / 60) + ":" + juce::String(whole % 60).paddedLeft('0', 2);
        };
        m.addItem(51, range ? "Only the loop (" + clock(t.loopStartSeconds) + " to " + clock(t.loopEndSeconds) + ")" : juce::String("Only the loop"),
                  range, range && loopOnlyButton_.getToggleState());
    }
    m.addItem(52, "Normalize (the mix peaks at -1 dBFS)", true, normalizeButton_.getToggleState());
    m.addSeparator();
    m.addItem(60, "Choose a folder and export...", !locked_);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(exportButton_),
                    [safe = juce::Component::SafePointer<MixerView>(this)](int r) {
                        if (!safe || r <= 0) return;
                        if (r == 50) safe->stemsButton_.setToggleState(!safe->stemsButton_.getToggleState(), juce::dontSendNotification);
                        else if (r == 51) safe->loopOnlyButton_.setToggleState(!safe->loopOnlyButton_.getToggleState(), juce::dontSendNotification);
                        else if (r == 52) safe->normalizeButton_.setToggleState(!safe->normalizeButton_.getToggleState(), juce::dontSendNotification);
                        else if (r == 60) safe->startExport();
                        else safe->formatBox_.setSelectedId(r, juce::dontSendNotification);
                        if (r != 60) safe->showExportMenu();  // keep it open while choosing
                    });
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
                              const auto transport = safe->session_.state().transport;
                              if (safe->loopOnlyButton_.getToggleState() && transport.loopEndSeconds > transport.loopStartSeconds + 0.01) {
                                  o.startSeconds = transport.loopStartSeconds;
                                  o.endSeconds = transport.loopEndSeconds;
                              }
                              o.normalize = safe->normalizeButton_.getToggleState();
                              GroupInfo g;
                              for (const auto& id : safe->bounce_)
                                  if (safe->session_.group(id, g)) o.groups.push_back(g.id);
                              std::string error;
                              if (!safe->session_.startExport(o, error))
                                  safe->statusLabel_.setText("Export failed: " + juce::String(error),
                                                             juce::dontSendNotification);
                              safe->exportWasRunning_ = true;
                          });
}

}  // namespace signalbox::app
