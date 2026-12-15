// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "ExtensionManager.h"

#include <algorithm>
#include <ctime>

#include "Theme.h"
#include "signalbox/api/Api.h"
#include "signalbox/api/ExtensionHost.h"

namespace signalbox::app {

using json = nlohmann::json;

namespace {

const Theme& T() { return Theme::current(); }

constexpr int kRowHeight = 66;
constexpr int kExtensionRowHeight = 86;  // one more line: what it said last
constexpr int kSectionHeight = 46;
constexpr int kDetailWidth = 340;

juce::String str(const json& j, const char* key) {
    return juce::String::fromUTF8(j.value(key, std::string()).c_str());
}

// The groups people see, and which item types each holds.
struct Group {
    const char* id;
    const char* name;
    const char* blurb;
};
const Group kGroups[] = {
    {"extensions", "Extensions", "Small programs that add features. Each runs on its own and can only do what it was allowed to."},
    {"tracks", "Track types", "The kinds of track you can add. Some come from extensions and play out to hardware such as lights."},
    {"sounds", "Signalbox plugins", "Instruments and effects in Signalbox's own formats, Faust and WebAssembly. They sit beside AU, VST3 and CLAP plugins in the Library and the slot menus."},
    {"looks", "Themes and layouts", "Themes set the colours and fonts; layouts arrange the window."},
};

juce::String groupOf(const std::string& type) {
    if (type == "extension") return "extensions";
    if (type == "kind" || type == "signal-type") return "tracks";
    if (type == "module") return "sounds";
    return "looks";
}

juce::String typeLabel(const std::string& type) {
    if (type == "extension") return "Extension";
    if (type == "kind") return "Track kind";
    if (type == "signal-type") return "Signal track";
    if (type == "module") return "Signalbox plugin";
    if (type == "theme") return "Theme";
    if (type == "layout") return "Layout";
    return juce::String(type);
}

juce::Colour typeColour(const std::string& type) {
    if (type == "extension") return T().accent;
    if (type == "kind") return T().clipAudio;
    if (type == "signal-type") return T().show;
    if (type == "module") return T().clipMidi;
    if (type == "theme") return T().clock4;
    return T().clock5;
}

// A small picture for each type, drawn in a w x w box.
void drawGlyph(juce::Graphics& g, const std::string& type, juce::Rectangle<float> box) {
    const auto c = typeColour(type);
    g.setColour(c.withAlpha(0.18f));
    g.fillRoundedRectangle(box, 6.0f);
    g.setColour(c);
    const auto r = box.reduced(box.getWidth() * 0.24f);
    const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight();
    juce::Path p;
    if (type == "extension") {
        // A puzzle piece: a square with a knob on top and on the right.
        p.addRoundedRectangle(x, y + h * 0.22f, w * 0.78f, h * 0.78f, 2.0f);
        p.addEllipse(x + w * 0.27f, y, w * 0.26f, h * 0.3f);
        p.addEllipse(x + w * 0.66f, y + h * 0.48f, w * 0.3f, h * 0.26f);
        g.fillPath(p);
    } else if (type == "kind") {
        // Three track lanes.
        for (int i = 0; i < 3; ++i) g.fillRoundedRectangle(x, y + h * (0.06f + 0.34f * i), w * (i == 1 ? 0.7f : 1.0f), h * 0.22f, 1.5f);
    } else if (type == "signal-type") {
        // A light with rays.
        g.fillEllipse(x + w * 0.28f, y + h * 0.28f, w * 0.44f, h * 0.44f);
        for (int i = 0; i < 8; ++i) {
            const float a = juce::MathConstants<float>::twoPi * static_cast<float>(i) / 8.0f;
            const auto cx = x + w * 0.5f, cy = y + h * 0.5f;
            g.drawLine(cx + std::cos(a) * w * 0.34f, cy + std::sin(a) * h * 0.34f, cx + std::cos(a) * w * 0.5f,
                       cy + std::sin(a) * h * 0.5f, 1.6f);
        }
    } else if (type == "module") {
        // A sine wave.
        p.startNewSubPath(x, y + h * 0.5f);
        for (int i = 1; i <= 24; ++i) {
            const float t = static_cast<float>(i) / 24.0f;
            p.lineTo(x + w * t, y + h * (0.5f - 0.42f * std::sin(t * juce::MathConstants<float>::twoPi)));
        }
        g.strokePath(p, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    } else if (type == "theme") {
        // A circle, half filled.
        g.drawEllipse(r.reduced(1.0f), 1.6f);
        p.addPieSegment(r.reduced(1.0f), 0.0f, juce::MathConstants<float>::pi, 0.0f);
        g.fillPath(p);
    } else {
        // A window split into panels.
        g.drawRoundedRectangle(r.reduced(0.5f), 2.0f, 1.6f);
        g.fillRect(x + 0.5f, y + h * 0.62f, w - 1.0f, 1.6f);
        g.fillRect(x + w * 0.34f, y + 0.5f, 1.6f, h * 0.62f);
    }
}

// Words and colour for a status.
std::pair<juce::String, juce::Colour> statusLook(const json& item) {
    const std::string s = item.value("status", "");
    if (!item.value("problem", "").empty() && s != "off") return {s == "crashed" ? "Crashed" : "Problem", T().error};
    if (s == "running") return {"Running", T().meterLow};
    if (s == "on") return {"On", T().meterLow};
    if (s == "in use") return {"In use", T().accent};
    if (s == "starting" || s == "waiting") return {s == "starting" ? "Starting" : "Waiting to restart", T().warning};
    if (s == "crashed" || s == "error") return {s == "crashed" ? "Crashed" : "Problem", T().error};
    // Enabled but stopped: it did its job and exited (one-shot extensions).
    if (s == "stopped" && item.value("enabled", false)) return {"Done", T().textDim};
    if (s == "off" || s == "stopped") return {"Off", T().textDim};
    return {juce::String(s).substring(0, 1).toUpperCase() + juce::String(s).substring(1), T().textDim};
}

juce::String sourceText(const json& item) {
    const std::string source = item.value("source", ""), type = item.value("type", "");
    if (source == "built-in") return "Built in";
    if (source == "extension") return "From " + str(item, "fromName");
    if (source == "client") return "Added by a connected app";
    if (type == "extension") return "Installed";
    return "In your folder";
}

// A pill with a few words in it; returns its width.
float drawPill(juce::Graphics& g, juce::String text, float x, float y, juce::Colour colour, bool filled = false) {
    const auto font = T().font(T().smallFontSize);
    g.setFont(font);
    const float w = juce::GlyphArrangement::getStringWidth(font, text) + 14.0f, h = 17.0f;
    juce::Rectangle<float> r(x, y, w, h);
    g.setColour(filled ? colour.withAlpha(0.2f) : T().panelAlt);
    g.fillRoundedRectangle(r, h / 2.0f);
    g.setColour(filled ? colour : T().textDim);
    g.drawText(text, r, juce::Justification::centred);
    return w;
}

// A small on/off switch.
class Switch final : public juce::Button {
public:
    Switch() : juce::Button("switch") { setClickingTogglesState(true); }
    void paintButton(juce::Graphics& g, bool over, bool) override {
        const auto r = getLocalBounds().toFloat().withSizeKeepingCentre(34.0f, 18.0f);
        const bool on = getToggleState();
        auto c = on ? T().accent : T().control;
        if (!isEnabled()) c = c.withAlpha(0.4f);
        else if (over) c = c.brighter(0.15f);
        g.setColour(c);
        g.fillRoundedRectangle(r, 9.0f);
        g.setColour(isEnabled() ? T().thumb : T().thumb.withAlpha(0.5f));
        const float d = 14.0f;
        g.fillEllipse(on ? r.getRight() - d - 2.0f : r.getX() + 2.0f, r.getY() + 2.0f, d, d);
    }
};

class SectionHeader final : public juce::Component {
public:
    SectionHeader(juce::String text, juce::String blurb, int count)
        : text_(std::move(text)), blurb_(std::move(blurb)), count_(count) {}
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().reduced(10, 0);
        r.removeFromTop(8);
        g.setColour(T().text);
        g.setFont(T().font(T().fontSize, true));
        auto top = r.removeFromTop(18);
        juce::String t = text_;
        if (count_ >= 0) t << "  " << count_;
        g.drawText(t, top, juce::Justification::centredLeft);
        g.setColour(T().textDim);
        g.setFont(T().font(T().smallFontSize));
        g.drawText(blurb_, r.removeFromTop(16), juce::Justification::centredLeft, true);
    }

private:
    juce::String text_, blurb_;
    int count_;
};

}  // namespace

juce::String ExtensionManager::describePermission(const std::string& p) {
    if (p == "transport") return "start, stop and move the transport";
    if (p == "clocks") return "read and change clocks (tempo, meter, links)";
    if (p == "tracks") return "add, change and remove tracks";
    if (p == "clips") return "add, edit and remove clips";
    if (p == "slots") return "load instruments and effects, including code";
    if (p == "project") return "open, save and start projects";
    if (p == "extensions") return "install, switch and remove other extensions";
    if (p == "mixer") return "change the mix: levels, sends, groups, automation";
    if (p == "export") return "render the mix and stems to files";
    if (p == "signals") return "send signals to devices (lights, OSC, serial) and offer signal tracks";
    if (p == "show") return "turn show-safe mode on and off and preload the next song";
    if (p == "theme") return "switch and save themes";
    if (p == "layout") return "rearrange the window and save layouts";
    if (p == "sync") return "change sync (MIDI clock, Link)";
    return juce::String(p);
}

// ------------------------------------------------------------------ Row

// One item in the list, or an example that can be installed.
class ExtensionManager::Row final : public juce::Component {
public:
    Row(ExtensionManager& owner, json item, const Example* example)
        : owner_(owner), item_(std::move(item)), example_(example ? std::make_unique<Example>(*example) : nullptr) {
        id_ = example_ ? "example:" + example_->manifest.value("id", std::string()) : item_.value("id", std::string());
        if (example_) {
            install_.setButtonText("Install");
            install_.setEnabled(!owner_.locked());
            install_.onClick = [this] { owner_.installExample(*example_); };
            addAndMakeVisible(install_);
        } else if (item_["can"].value("toggle", false)) {
            switch_.setToggleState(item_.value("enabled", false), juce::dontSendNotification);
            switch_.setEnabled(!owner_.locked());
            switch_.setTooltip(item_.value("enabled", false) ? "Turn off" : "Turn on");
            switch_.onClick = [this] { owner_.setEnabled(item_, switch_.getToggleState()); };
            addAndMakeVisible(switch_);
        } else if (item_.value("active", false)) {
            // Themes and layouts: the one in use is marked, not switched.
        }
        setRepaintsOnMouseActivity(true);
    }

    void resized() override {
        auto r = getLocalBounds().reduced(10, 0);
        if (example_) install_.setBounds(r.removeFromRight(72).withSizeKeepingCentre(72, 24));
        else switch_.setBounds(r.removeFromRight(44).withSizeKeepingCentre(44, 24));
    }

    void paint(juce::Graphics& g) override {
        const bool selected = owner_.selected_ == id_;
        auto box = getLocalBounds().reduced(4, 2).toFloat();
        if (selected || isMouseOver()) {
            g.setColour(selected ? T().panelAlt : T().panel);
            g.fillRoundedRectangle(box, T().radius);
        }
        if (selected) {
            g.setColour(T().accent.withAlpha(0.7f));
            g.drawRoundedRectangle(box.reduced(0.5f), T().radius, 1.0f);
        }
        const json& m = example_ ? example_->manifest : item_;
        const std::string type = example_ ? "extension" : item_.value("type", "");
        auto r = getLocalBounds().reduced(12, 8);
        drawGlyph(g, type, r.removeFromLeft(34).removeFromTop(34).toFloat());
        r.removeFromLeft(10);
        r.removeFromRight(example_ ? 82 : 50);
        const bool dim = !example_ && !item_.value("enabled", true);
        // Name and version.
        g.setColour(dim ? T().textDim : T().text);
        const auto nameFont = T().font(T().fontSize + 0.5f, true);
        g.setFont(nameFont);
        auto line = r.removeFromTop(18);
        const juce::String name = str(m, "name");
        g.drawText(name, line, juce::Justification::centredLeft, true);
        const float nameW = juce::GlyphArrangement::getStringWidth(nameFont, name);
        if (const auto v = str(m, "version"); v.isNotEmpty()) {
            g.setColour(T().textDim);
            g.setFont(T().font(T().smallFontSize));
            g.drawText(v, line.withTrimmedLeft(static_cast<int>(nameW) + 8), juce::Justification::centredLeft, true);
        }
        // What it is, in a sentence.
        g.setColour(T().textDim);
        g.setFont(T().font(T().smallFontSize + 0.5f));
        g.drawText(str(m, "description"), r.removeFromTop(16), juce::Justification::centredLeft, true);
        // Where it came from, status and use.
        r.removeFromTop(3);
        float x = static_cast<float>(r.getX());
        const float y = static_cast<float>(r.getY());
        if (example_) {
            drawPill(g, "Comes with Signalbox", x, y, T().textDim);
            return;
        }
        juce::String label = typeLabel(type);
        if (type == "module" && !item_["adds"].empty()) {
            const juce::String what(item_["adds"][0].value("type", ""));
            label = what.substring(0, 1).toUpperCase() + what.substring(1);
        }
        x += drawPill(g, label, x, y, typeColour(type), true) + 5.0f;
        x += drawPill(g, sourceText(item_), x, y, T().textDim) + 5.0f;
        const auto [words, colour] = statusLook(item_);
        if (!(words == "On" && item_["can"].value("toggle", false)))  // the switch already says "on"
            x += drawPill(g, words, x, y, colour, true) + 5.0f;
        if (const int uses = item_.value("inUse", 0); uses > 0)
            drawPill(g, "Used " + juce::String(uses) + (uses == 1 ? " time" : " times") + " in this project", x, y, T().textDim);
        // What it said last, so a quiet extension shows what it is waiting for.
        if (type == "extension") {
            r.removeFromTop(21);
            const json last = item_.value("lastLine", json());
            juce::String text = last.is_object() ? str(last, "line").trim() : juce::String();
            const std::string stream = last.is_object() ? last.value("stream", "") : "";
            if (text.isEmpty()) text = item_.value("enabled", false) ? "Nothing printed yet" : "";
            g.setColour(stream == "stderr" ? T().error : stream == "host" || !last.is_object() ? T().textDim : T().text.withAlpha(0.85f));
            g.setFont(T().mono(T().smallFontSize));
            g.drawText(juce::String(juce::CharPointer_UTF8("\xe2\x80\xba ")) + text, r.removeFromTop(16),
                       juce::Justification::centredLeft, true);
        }
    }

    void mouseUp(const juce::MouseEvent& e) override {
        if (e.mouseWasClicked()) owner_.select(id_);
    }

private:
    ExtensionManager& owner_;
    json item_;
    std::unique_ptr<Example> example_;
    std::string id_;
    Switch switch_;
    juce::TextButton install_;
};

// ------------------------------------------------------------------ Detail

namespace {

// The words about the selected item, drawn into a scrolling view: heading,
// status, description, what it adds, what it works with, what it may do and
// where it lives. render() both measures (g null) and draws.
class InfoView final : public juce::Component {
public:
    json item;
    const json* manifest = nullptr;  // an example's manifest, when showing one
    juce::String examplePath;

    int render(juce::Graphics* g, int width) const {
        juce::Rectangle<int> r(0, 0, width, 100000);
        const int top = r.getY();
        if (!manifest && !item.is_object()) {
            if (g) {
                g->setColour(T().textDim);
                g->setFont(T().font(T().fontSize));
                g->drawFittedText("Nothing selected", r.removeFromTop(60), juce::Justification::centred, 1);
            }
            return 60;
        }
        const bool example = manifest != nullptr;
        const json& m = example ? *manifest : item;
        const std::string type = example ? "extension" : item.value("type", "");
        // Heading.
        auto head = r.removeFromTop(44);
        if (g) {
            drawGlyph(*g, type, head.removeFromLeft(44).toFloat());
            head.removeFromLeft(12);
            g->setColour(T().text);
            g->setFont(T().font(T().titleFontSize + 2.0f, true));
            g->drawText(str(m, "name"), head.removeFromTop(24), juce::Justification::centredLeft, true);
            g->setColour(T().textDim);
            g->setFont(T().font(T().smallFontSize + 0.5f));
            juce::String sub = typeLabel(type);
            if (const auto v = str(m, "version"); v.isNotEmpty()) sub << "  " << v;
            g->drawText(sub, head, juce::Justification::centredLeft, true);
        }
        r.removeFromTop(10);
        if (g) {
            float x = static_cast<float>(r.getX());
            const float y = static_cast<float>(r.getY());
            if (example) {
                drawPill(*g, "Comes with Signalbox, not installed", x, y, T().textDim);
            } else {
                const auto [words, colour] = statusLook(item);
                x += drawPill(*g, words, x, y, colour, true) + 6.0f;
                x += drawPill(*g, sourceText(item), x, y, T().textDim) + 6.0f;
                if (const int uses = item.value("inUse", 0); uses > 0)
                    drawPill(*g, "Used " + juce::String(uses) + (uses == 1 ? " time" : " times"), x, y, T().textDim);
            }
        }
        r.removeFromTop(28);

        auto para = [&](const juce::String& text, juce::Colour colour, float size = 0.0f) {
            if (text.isEmpty()) return;
            juce::AttributedString as;
            as.append(text, T().font(size > 0.0f ? size : T().fontSize), colour);
            juce::TextLayout tl;
            tl.createLayout(as, static_cast<float>(r.getWidth()));
            const auto area = r.removeFromTop(static_cast<int>(std::ceil(tl.getHeight())));
            if (g) tl.draw(*g, area.toFloat());
            r.removeFromTop(8);
        };
        auto heading = [&](const juce::String& text) {
            r.removeFromTop(6);
            const auto area = r.removeFromTop(18);
            if (!g) return;
            g->setColour(T().textDim);
            g->setFont(T().font(T().smallFontSize, true));
            g->drawText(text.toUpperCase(), area, juce::Justification::centredLeft);
        };
        para(str(m, "description"), T().text);
        if (!example) para(str(item, "problem"), T().error, T().smallFontSize + 0.5f);
        if (const auto usage = str(m, "usage"); usage.isNotEmpty()) {
            heading("How to use it");
            para(usage, T().text, T().smallFontSize + 1.0f);
        }

        // What it adds, and the hardware it works with.
        json adds = json::array();
        if (!example) adds = item.value("adds", json::array());
        else {
            if (!m.value("panel", "").empty()) adds.push_back({{"type", "panel"}, {"name", "Its own page"}, {"detail", ""}});
            for (const auto& v : m.value("views", json::array()))
                adds.push_back({{"type", "view"}, {"name", v.value("title", "")}, {"detail", ""}});
            for (const auto& h : m.value("hardware", json::array()))
                adds.push_back({{"type", "hardware"}, {"name", h.get<std::string>()}, {"detail", ""}});
        }
        json adding = json::array(), works = json::array();
        for (const auto& a : adds) (a.value("type", "") == "hardware" ? works : adding).push_back(a);
        if (!adding.empty()) {
            heading(type == "extension" ? "What it adds" : "What it gives you");
            for (const auto& a : adding) {
                auto row = r.removeFromTop(20);
                if (!g) continue;
                const juce::String kind = juce::String(a.value("type", ""));
                g->setColour(T().textDim);
                g->setFont(T().font(T().smallFontSize));
                g->drawText(kind.substring(0, 1).toUpperCase() + kind.substring(1), row.removeFromLeft(92),
                            juce::Justification::centredLeft, true);
                g->setColour(T().text);
                g->setFont(T().font(T().smallFontSize + 1.0f));
                juce::String text = str(a, "name");
                if (const auto d = str(a, "detail"); d.isNotEmpty() && kind != "panel") text << "  (" << d << ")";
                g->drawText(text, row, juce::Justification::centredLeft, true);
            }
            r.removeFromTop(6);
        }
        if (!works.empty()) {
            heading("Works with");
            juce::StringArray names;
            for (const auto& w : works) names.add(str(w, "name"));
            para(names.joinIntoString(", "), T().text, T().smallFontSize + 1.0f);
        }
        if (type == "extension") {
            heading("It may");
            const json perms = m.value("permissions", json::array());
            juce::String text;
            if (perms.empty()) text = "Only listen: it asks for no permissions.";
            const json waiting = example ? json::array() : item.value("pendingPermissions", json::array());
            auto isWaiting = [&](const json& p) { return std::find(waiting.begin(), waiting.end(), p) != waiting.end(); };
            // What it asks for and has never called on is worth knowing before trusting it with more.
            const json used = item.value("usedPermissions", json::array());
            auto isUsed = [&](const json& p) { return example || std::find(used.begin(), used.end(), p) != used.end(); };
            for (const auto& p : perms)
                if (!isWaiting(p))
                    text << juce::String(juce::CharPointer_UTF8("\xe2\x80\xa2 ")) << ExtensionManager::describePermission(p.get<std::string>())
                         << (isUsed(p) ? "" : " (not used so far)") << "\n";
            if (text.isEmpty()) text = "Only listen, for now.";
            para(text.trimEnd(), T().text, T().smallFontSize + 1.0f);
            if (!waiting.empty()) {
                heading("It also asks to");
                juce::String more;
                for (const auto& p : waiting)
                    more << juce::String(juce::CharPointer_UTF8("\xe2\x80\xa2 ")) << ExtensionManager::describePermission(p.get<std::string>()) << "\n";
                para(more.trimEnd(), T().text, T().smallFontSize + 1.0f);
            }
            const json refused = example ? json::array() : item.value("refusedCalls", json::array());
            if (!refused.empty()) {
                heading("It tried without permission");
                juce::String lines;
                for (const auto& c : refused) {
                    const int calls = c.value("calls", 1);
                    lines << juce::String(juce::CharPointer_UTF8("\xe2\x80\xa2 ")) << str(c, "method");
                    if (calls > 1) lines << " (" << calls << " times)";
                    lines << "\n";
                }
                para(lines.trimEnd(), T().textDim, T().smallFontSize + 1.0f);
            }
        }
        const juce::String path = example ? examplePath : str(item, "path");
        if (path.isNotEmpty()) {
            heading("Where it lives");
            para(path, T().textDim, T().smallFontSize);
        }
        return r.getY() - top + 4;
    }

    void paint(juce::Graphics& g) override { render(&g, getWidth()); }
};

}  // namespace

// The selected item: what it is and adds, what it may do, where it lives,
// and what can be done with it. Extensions can also show their recent output.
class ExtensionManager::Detail final : public juce::Component {
public:
    explicit Detail(ExtensionManager& owner) : owner_(owner) {
        log_.setMultiLine(true);
        log_.setReadOnly(true);
        log_.setScrollbarsShown(true);
        log_.setFont(T().mono(T().smallFontSize));
        viewport_.setViewedComponent(&info_, false);
        viewport_.setScrollBarsShown(true, false);
        addAndMakeVisible(viewport_);
        addChildComponent(log_);
        from_.onClick = [this] { owner_.select("extension:" + item_.value("from", std::string())); };
        primary_.onClick = [this] {
            if (example_) owner_.installExample(*example_);
            else if (item_["can"].value("toggle", false)) owner_.setEnabled(item_, !item_.value("enabled", false));
            else if (item_["can"].value("use", false)) owner_.use(item_);
        };
        panel_.onClick = [this] { owner_.openPanel(item_["id"].get<std::string>().substr(10)); };
        output_.setClickingTogglesState(true);
        output_.onClick = [this] {
            showLog_ = output_.getToggleState();
            log_.setVisible(showLog_);
            viewport_.setVisible(!showLog_);
            lastLog_.clear();
            updateLog();
        };
        allow_.onClick = [this] { owner_.allowPermissions(item_); };
        allow_.setTooltip("Let it do what it has asked for since you installed it");
        reload_.onClick = [this] { owner_.reload(item_); };
        reveal_.onClick = [this] {
            if (example_) example_->folder.revealToUser();
            else owner_.reveal(item_);
        };
        remove_.onClick = [this] { owner_.remove(item_); };
        for (auto* b : buttons()) addChildComponent(b);
        output_.setTooltip("What it printed lately, and notes from Signalbox about it");
        reload_.setTooltip("Read its files again (an extension restarts)");
        reveal_.setTooltip("Show where it lives on this computer");
        from_.setTooltip("It comes with this extension; turn it off or remove it there");
    }

    std::vector<juce::Button*> buttons() { return {&primary_, &allow_, &panel_, &output_, &from_, &reload_, &reveal_, &remove_}; }

    void show(const json* item, const ExtensionManager::Example* example) {
        const std::string before = item_.is_object() ? item_.value("id", "") : std::string();
        item_ = item ? *item : json();
        example_ = example;
        info_.item = item_;
        info_.manifest = example ? &example->manifest : nullptr;
        info_.examplePath = example ? example->folder.getFullPathName() : juce::String();
        const bool locked = owner_.locked();
        for (auto* b : buttons()) b->setVisible(false);
        const std::string type = item_.is_object() ? item_.value("type", "") : std::string();
        if (example_) {
            primary_.setButtonText("Install");
            primary_.setEnabled(!locked);
            primary_.setVisible(true);
            reveal_.setVisible(true);
        } else if (item) {
            const json& can = item_["can"];
            if (can.value("toggle", false)) {
                primary_.setButtonText(item_.value("enabled", false) ? "Turn off" : "Turn on");
                primary_.setEnabled(!locked);
                primary_.setVisible(true);
            } else if (can.value("use", false)) {
                const bool active = item_.value("active", false);
                primary_.setButtonText(active ? "In use" : "Use it");
                primary_.setEnabled(!active);
                primary_.setVisible(true);
            }
            if (type == "extension") {
                bool hasPanel = false;
                for (const auto& a : item_["adds"]) hasPanel = hasPanel || a.value("type", "") == "panel";
                panel_.setEnabled(item_.value("enabled", false));
                panel_.setVisible(hasPanel);
                output_.setVisible(true);
                allow_.setVisible(!item_.value("pendingPermissions", json::array()).empty());
                allow_.setEnabled(!locked);
            }
            reload_.setVisible(can.value("reload", false));
            reveal_.setVisible(can.value("reveal", false) && !item_.value("path", "").empty());
            remove_.setVisible(can.value("remove", false));
            remove_.setEnabled(!locked);
            if (!item_.value("from", "").empty()) {
                from_.setButtonText("Go to " + str(item_, "fromName"));
                from_.setVisible(true);
            }
        }
        // The output stays open while the same extension is selected.
        const std::string now = item_.is_object() ? item_.value("id", "") : std::string();
        if (now != before || type != "extension") {
            showLog_ = false;
            output_.setToggleState(false, juce::dontSendNotification);
        }
        log_.setVisible(showLog_);
        viewport_.setVisible(!showLog_);
        lastLog_.clear();
        updateLog();
        resized();
        info_.repaint();
        repaint();
    }

    void updateLog() {
        if (!showLog_ || example_ || !item_.is_object()) return;
        const auto text = owner_.logFor(item_["id"].get<std::string>().substr(10));
        if (text == lastLog_) return;
        lastLog_ = text;
        log_.setText(text.isEmpty() ? juce::String("Nothing yet.") : text, false);
        log_.moveCaretToEnd();
    }

    void resized() override {
        auto r = getLocalBounds().reduced(14, 12);
        // Two rows of buttons along the bottom: what to do with it, then
        // reload / show / remove.
        auto row2 = r.removeFromBottom(26);
        r.removeFromBottom(6);
        auto row1 = r.removeFromBottom(26);
        auto place = [](juce::Button& b, juce::Rectangle<int>& row, int w) {
            if (!b.isVisible()) return;
            b.setBounds(row.removeFromLeft(w));
            row.removeFromLeft(6);
        };
        place(primary_, row1, 92);
        place(allow_, row1, 72);
        place(panel_, row1, 96);
        place(output_, row1, 80);
        place(from_, row1, std::max(0, row1.getWidth()));
        place(reload_, row2, 72);
        place(reveal_, row2, 110);
        if (remove_.isVisible()) remove_.setBounds(row2.removeFromRight(80));
        r.removeFromBottom(10);
        viewport_.setBounds(r);
        log_.setBounds(r);
        const int w = viewport_.getMaximumVisibleWidth();
        info_.setSize(w, std::max(r.getHeight(), info_.render(nullptr, w)));
    }

    void paint(juce::Graphics& g) override {
        g.setColour(T().panel);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), T().radius + 2.0f);
    }

private:
    ExtensionManager& owner_;
    json item_;
    const ExtensionManager::Example* example_ = nullptr;
    InfoView info_;
    juce::Viewport viewport_;
    juce::TextButton from_, primary_, allow_{"Allow"}, panel_{"Open panel"}, output_{"Output"}, reload_{"Reload"},
        reveal_{
#if JUCE_MAC
            "Show in Finder"
#else
            "Show folder"
#endif
        },
        remove_{"Remove..."};
    juce::TextEditor log_;
    juce::String lastLog_;
    bool showLog_ = false;
};

// ------------------------------------------------------------------ manager

ExtensionManager::ExtensionManager(api::ApiHost& host, juce::File bundled, juce::File installRoot)
    : host_(host), bundled_(std::move(bundled)), installRoot_(std::move(installRoot)) {
    title_.setText("Extensions", juce::dontSendNotification);
    subtitle_.setText("Everything that adds to Signalbox on this computer. Switch things on and off, or remove them.",
                      juce::dontSendNotification);
    nodeStatus_.setJustificationType(juce::Justification::centredRight);
    // Signalbox's own instruments and effects are plugins, so they are not
    // listed here: Settings > Plugins > Signalbox shows them (setSoundsOnly).
    const juce::StringArray chipNames{"All", "Extensions", "Track types", "Themes and layouts"};
    const juce::StringArray chipIds{"all", "extensions", "tracks", "looks"};
    for (int i = 0; i < chipNames.size(); ++i) {
        auto* b = chips_.add(new juce::TextButton(chipNames[i]));
        b->setRadioGroupId(9101);
        b->setClickingTogglesState(false);
        b->setWantsKeyboardFocus(false);
        b->onClick = [this, id = chipIds[i]] { setFilter(id); };
        addAndMakeVisible(b);
    }
    search_.setTextToShowWhenEmpty("Search", T().textDim);
    search_.onTextChange = [this] { rebuildRows(); };
    search_.onEscapeKey = [this] { search_.clear(); rebuildRows(); };
    add_.setTooltip("Install an extension, or open the folders things are kept in");
    add_.onClick = [this] { showAddMenu(); };
    viewport_.setViewedComponent(&list_, false);
    viewport_.setScrollBarsShown(true, false);
    detail_ = std::make_unique<Detail>(*this);
    for (juce::Component* c : std::initializer_list<juce::Component*>{&title_, &subtitle_, &nodeStatus_, &search_, &add_,
                                                                     &viewport_, detail_.get()})
        addAndMakeVisible(c);

    examples_ = scanExamples();
    if (auto* ext = host_.extensions()) {
        const auto node = ext->findNode();
        nodeStatus_.setText(node.empty() ? "Extensions need Node.js 22 or later (nodejs.org, or brew install node)" : juce::String(),
                            juce::dontSendNotification);
    } else {
        nodeStatus_.setText("Extensions are turned off in this Signalbox", juce::dontSendNotification);
    }
    lookAndFeelChanged();
    setFilter("all");
    refresh(true);
    startTimer(700);
    setSize(800, 560);
}

ExtensionManager::~ExtensionManager() { stopTimer(); }

void ExtensionManager::lookAndFeelChanged() {
    title_.setFont(T().font(T().titleFontSize + 3.0f, true));
    title_.setColour(juce::Label::textColourId, T().text);
    subtitle_.setFont(T().font(T().fontSize));
    subtitle_.setColour(juce::Label::textColourId, T().textDim);
    nodeStatus_.setFont(T().font(T().smallFontSize));
    nodeStatus_.setColour(juce::Label::textColourId, T().warning);
    for (auto* b : chips_) setRole(*b, "accent");
    repaint();
}

void ExtensionManager::setFilter(const juce::String& group) {
    filter_ = soundsOnly_ ? juce::String("sounds") : (group == "sounds" ? juce::String("all") : group);
    const juce::StringArray ids{"all", "extensions", "tracks", "looks"};
    for (int i = 0; i < chips_.size(); ++i) chips_[i]->setToggleState(ids[i] == filter_, juce::dontSendNotification);
    rebuildRows();
}

void ExtensionManager::setSoundsOnly() {
    soundsOnly_ = true;
    title_.setText({}, juce::dontSendNotification);  // the Plugins page has the title
    subtitle_.setText("Instruments and effects that come with Signalbox, and Faust or WebAssembly ones you add.",
                      juce::dontSendNotification);
    nodeStatus_.setText({}, juce::dontSendNotification);
    for (auto* b : chips_) b->setVisible(false);
    add_.setTooltip("Open the folder Faust and WebAssembly plugins are read from");
    setFilter("sounds");
    resized();
}

std::vector<ExtensionManager::Example> ExtensionManager::scanExamples() const {
    std::vector<Example> out;
    if (!bundled_.isDirectory()) return out;
    for (const auto& dir : bundled_.findChildFiles(juce::File::findDirectories, false)) {
        const auto manifest = dir.getChildFile("signalbox-extension.json");
        if (!manifest.existsAsFile()) continue;
        json m = json::parse(manifest.loadFileAsString().toStdString(), nullptr, false);
        if (m.is_discarded() || !m.is_object() || !m.contains("id")) continue;
        out.push_back({dir, std::move(m)});
    }
    std::sort(out.begin(), out.end(),
              [](const Example& a, const Example& b) { return a.manifest.value("name", "") < b.manifest.value("name", ""); });
    return out;
}

json ExtensionManager::call(const std::string& method, const json& params) {
    api::CallContext ctx;  // the app itself: local, every permission
    ctx.peer = "app";
    return host_.api().call(method, params, ctx);
}

void ExtensionManager::alert(const juce::String& message) {
    juce::AlertWindow::showAsync(juce::MessageBoxOptions()
                                     .withIconType(juce::MessageBoxIconType::WarningIcon)
                                     .withTitle("Extensions")
                                     .withMessage(message)
                                     .withButton("OK", 0),
                                 nullptr);
}

bool ExtensionManager::tryCall(const std::string& method, const json& params) {
    bool ok = true;
    try {
        call(method, params);
    } catch (const std::exception& e) {
        alert(e.what());
        ok = false;
    }
    // Rebuild later: this often runs inside a row's own button handler.
    juce::MessageManager::callAsync([safe = juce::Component::SafePointer<ExtensionManager>(this)] {
        if (safe) safe->refresh(true);
    });
    return ok;
}

void ExtensionManager::refresh(bool force) {
    if (!host_.running()) return;
    json result;
    try {
        result = call("library.list", json::object());
    } catch (const std::exception&) {
        return;
    }
    const bool lockedNow = locked();
    const std::string dump = result.dump() + (lockedNow ? "L" : "");
    if (force || dump != lastDump_) {
        lastDump_ = dump;
        items_ = result.value("items", json::array());
        folders_ = result.value("folders", json::object());
        wasLocked_ = lockedNow;
        rebuildRows();
    }
    detail_->updateLog();
}

bool ExtensionManager::visible(const json& item) const {
    const auto group = groupOf(item.value("type", ""));
    if ((group == "sounds") != soundsOnly_) return false;
    if (filter_ != "all" && group != filter_) return false;
    const auto q = search_.getText().trim();
    if (q.isEmpty()) return true;
    return str(item, "name").containsIgnoreCase(q) || str(item, "description").containsIgnoreCase(q) ||
           str(item, "fromName").containsIgnoreCase(q) || typeLabel(item.value("type", "")).containsIgnoreCase(q);
}

void ExtensionManager::rebuildRows() {
    const int scroll = viewport_.getViewPositionY();
    rows_.clear();
    list_.removeAllChildren();
    const int width = viewport_.getMaximumVisibleWidth();
    int y = 0;
    auto place = [&](std::unique_ptr<juce::Component> c, int h) {
        c->setBounds(0, y, width, h);
        y += h;
        list_.addAndMakeVisible(*c);
        rows_.push_back(std::move(c));
    };
    bool any = false;
    for (const auto& group : kGroups) {
        if (filter_ != "all" && filter_ != group.id) continue;
        if ((juce::String(group.id) == "sounds") != soundsOnly_) continue;
        std::vector<const json*> in;
        for (const auto& it : items_)
            if (groupOf(it.value("type", "")) == group.id && visible(it)) in.push_back(&it);
        if (in.empty()) continue;
        any = true;
        place(std::make_unique<SectionHeader>(group.name, group.blurb, static_cast<int>(in.size())), kSectionHeight);
        for (const auto* it : in)
            place(std::make_unique<Row>(*this, *it, nullptr),
                  it->value("type", "") == "extension" ? kExtensionRowHeight : kRowHeight);
    }
    // Examples not installed yet come last, under All and Extensions.
    std::vector<const Example*> examples;
    if ((filter_ == "all" || filter_ == "extensions") && !soundsOnly_ && host_.extensions())
        for (const auto& ex : examples_) {
            const std::string id = "extension:" + ex.manifest.value("id", "");
            const bool have = std::any_of(items_.begin(), items_.end(), [&](const json& e) { return e.value("id", "") == id; });
            const auto q = search_.getText().trim();
            if (!have && (q.isEmpty() || str(ex.manifest, "name").containsIgnoreCase(q) ||
                          str(ex.manifest, "description").containsIgnoreCase(q)))
                examples.push_back(&ex);
        }
    if (!examples.empty()) {
        any = true;
        place(std::make_unique<SectionHeader>("Ready to install", "Extensions that come with Signalbox. Each asks before it gets any permissions.",
                                              static_cast<int>(examples.size())),
              kSectionHeight);
        for (const auto* ex : examples) place(std::make_unique<Row>(*this, json::object(), ex), kRowHeight);
    }
    if (!any)
        place(std::make_unique<SectionHeader>("Nothing here", search_.isEmpty() ? "Nothing of this kind is installed yet."
                                                                                : "Nothing matches the search.", -1),
              kSectionHeight);
    list_.setSize(width, y + 8);
    viewport_.setViewPosition(0, std::min(scroll, std::max(0, list_.getHeight() - viewport_.getHeight())));
    // Keep a selection when it is still in the list, else pick the first item.
    const json* sel = selectedItem();
    if ((!sel || !visible(*sel)) && !(selectedExample() && (filter_ == "all" || filter_ == "extensions"))) {
        selected_.clear();
        for (const auto& it : items_)
            if (visible(it)) {
                selected_ = it.value("id", "");
                break;
            }
    }
    detail_->show(selectedItem(), selectedExample());
}

const json* ExtensionManager::selectedItem() const {
    for (const auto& it : items_)
        if (it.value("id", "") == selected_) return &it;
    return nullptr;
}

const ExtensionManager::Example* ExtensionManager::selectedExample() const {
    for (const auto& ex : examples_)
        if ("example:" + ex.manifest.value("id", std::string()) == selected_) return &ex;
    return nullptr;
}

void ExtensionManager::select(const std::string& id) {
    selected_ = id;
    // Going to an item that is filtered out shows everything again.
    if (const json* it = selectedItem(); it && !visible(*it)) {
        search_.clear();
        setFilter("all");
    }
    for (auto& r : rows_) r->repaint();
    detail_->show(selectedItem(), selectedExample());
}

juce::String ExtensionManager::logFor(const std::string& extensionId) {
    json lines;
    try {
        lines = call("extensions.logs", {{"extension", extensionId}, {"lines", 120}}).value("lines", json::array());
    } catch (const std::exception&) {
        return {};
    }
    juce::String text;
    for (const auto& l : lines) {
        const auto at = static_cast<std::time_t>(l.value("atMs", int64_t{0}) / 1000);
        char stamp[16] = {0};
        if (std::tm tm{}; localtime_r(&at, &tm)) std::strftime(stamp, sizeof stamp, "%H:%M:%S", &tm);
        const std::string stream = l.value("stream", "");
        text << stamp << (stream == "stderr" ? "  ! " : stream == "host" ? "  - " : "    ")
             << juce::String::fromUTF8(l.value("line", "").c_str()) << "\n";
    }
    return text;
}

// ------------------------------------------------------------------ actions

void ExtensionManager::setEnabled(const json& item, bool on) {
    tryCall("library.setEnabled", {{"item", item["id"]}, {"enabled", on}});
}

void ExtensionManager::allowPermissions(const json& item) {
    const json waiting = item.value("pendingPermissions", json::array());
    if (waiting.empty()) return;
    juce::String message = str(item, "name") + " asks to also:\n";
    for (const auto& p : waiting) message << "\n  - " << describePermission(p.get<std::string>());
    const std::string id = item["id"].get<std::string>().substr(10);
    juce::Component::SafePointer<ExtensionManager> safe(this);
    juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon, "Allow more?", message, "Allow", "Not now", this,
                                       juce::ModalCallbackFunction::create([safe, id](int ok) {
                                           if (!ok || !safe) return;
                                           safe->tryCall("extensions.grant", {{"extension", id}});
                                           safe->refresh(true);
                                       }));
}

void ExtensionManager::reload(const json& item) {
    try {
        const json r = call("library.reload", {{"item", item["id"]}});
        if (const auto errors = r.value("errors", json::array()); !errors.empty()) {
            juce::String text = "Some packages could not be read:\n";
            for (const auto& e : errors) text << "\n  - " << juce::String(e.get<std::string>());
            alert(text);
        }
    } catch (const std::exception& e) {
        alert(e.what());
    }
    refresh(true);
}

void ExtensionManager::reveal(const json& item) {
    const juce::File f(str(item, "path"));
    if (f.exists()) f.revealToUser();
}

void ExtensionManager::use(const json& item) {
    const std::string type = item.value("type", ""), id = item["id"].get<std::string>().substr(type.size() + 1);
    tryCall(type == "theme" ? "theme.set" : "layout.set", {{"id", id}});
}

void ExtensionManager::remove(const json& item) {
    const auto name = str(item, "name");
    const std::string type = item.value("type", "");
    juce::String what;
    if (type == "extension")
        what = "Signalbox stops it and forgets it. Its folder stays where it is:\n" + str(item, "path");
    else if (type == "kind" || type == "module")
        what = "Its files move to the \"removed\" folder next to your other Signalbox folders, so you can put them back "
               "later.\n\nTracks and slots that use it keep their contents.";
    else
        what = "Its file is deleted:\n" + str(item, "path");
    juce::AlertWindow::showAsync(juce::MessageBoxOptions()
                                     .withIconType(juce::MessageBoxIconType::QuestionIcon)
                                     .withTitle("Remove " + name + "?")
                                     .withMessage(what)
                                     .withButton("Remove", 1)
                                     .withButton("Cancel", 0),
                                 [safe = juce::Component::SafePointer<ExtensionManager>(this), id = item["id"]](int result) {
                                     if (!safe || result != 1) return;
                                     if (safe->selected_ == id.get<std::string>()) safe->selected_.clear();
                                     safe->tryCall("library.remove", {{"item", id}});
                                 });
}

void ExtensionManager::openPanel(const std::string& extensionId) {
    json ext;
    try {
        for (const auto& e : call("extensions.list", json::object()).value("extensions", json::array()))
            if (e.value("id", "") == extensionId) ext = e;
    } catch (const std::exception&) {
    }
    const std::string panel = ext.is_object() ? ext.value("panel", "") : std::string();
    if (panel.empty() || !host_.running()) return;
    if (showView)
        for (const auto& v : ext.value("views", json::array()))
            if (showView(v.value("id", std::string()))) return;
    juce::String base(host_.localLink());
    if (base.endsWithChar('/')) base = base.dropLastCharacters(1);
    juce::URL(base + juce::String(panel)).launchInDefaultBrowser();
}

void ExtensionManager::confirmInstall(const juce::String& name, const json& permissions, std::function<void()> then) {
    juce::String message;
    if (permissions.empty()) {
        message = name + " asks for no permissions: it can only listen to events.";
    } else {
        message = name + " will be able to:\n";
        for (const auto& p : permissions) message << "\n  - " << describePermission(p.get<std::string>());
    }
    message << "\n\nIt runs as its own Node.js process with these permissions only, and can be turned off or "
               "removed at any time.";
    juce::AlertWindow::showAsync(juce::MessageBoxOptions()
                                     .withIconType(juce::MessageBoxIconType::QuestionIcon)
                                     .withTitle("Install " + name + "?")
                                     .withMessage(message)
                                     .withButton("Install", 1)
                                     .withButton("Cancel", 0),
                                 [safe = juce::Component::SafePointer<ExtensionManager>(this), then](int result) {
                                     if (safe && result == 1) then();
                                 });
}

void ExtensionManager::installExample(const Example& ex) {
    if (locked()) return;
    const juce::String name = str(ex.manifest, "name");
    confirmInstall(name, ex.manifest.value("permissions", json::array()), [this, ex] {
        // Install a copy, so the example's config.json can be edited and the
        // app's own files stay untouched. An earlier copy keeps its config.
        const auto dest = installRoot_.getChildFile(ex.folder.getFileName());
        const auto config = dest.getChildFile("config.json");
        const juce::String keep = config.existsAsFile() ? config.loadFileAsString() : juce::String();
        installRoot_.createDirectory();
        if (!ex.folder.copyDirectoryTo(dest)) {
            alert("Could not copy " + ex.folder.getFileName() + " to " + dest.getFullPathName());
            return;
        }
        for (const auto& t : dest.findChildFiles(juce::File::findFiles, true, "*.test.mjs")) t.deleteFile();
        if (keep.isNotEmpty()) config.replaceWithText(keep);
        if (tryCall("extensions.install", {{"path", dest.getFullPathName().toStdString()}}))
            selected_ = "extension:" + ex.manifest.value("id", std::string());
    });
}

void ExtensionManager::installFolder(const juce::File& folder) {
    const auto manifestFile = folder.getChildFile("signalbox-extension.json");
    json m = json::parse(manifestFile.loadFileAsString().toStdString(), nullptr, false);
    if (!manifestFile.existsAsFile() || m.is_discarded() || !m.is_object()) {
        tryCall("extensions.install", {{"path", folder.getFullPathName().toStdString()}});  // explains what is wrong
        return;
    }
    confirmInstall(str(m, "name").isEmpty() ? folder.getFileName() : str(m, "name"),
                   m.value("permissions", json::array()), [this, folder, id = m.value("id", std::string())] {
                       if (tryCall("extensions.install", {{"path", folder.getFullPathName().toStdString()}}))
                           selected_ = "extension:" + id;
                   });
}

void ExtensionManager::showAddMenu() {
    juce::PopupMenu m;
    if (soundsOnly_) {
        const auto p = folders_.value("modules", std::string());
        const juce::File dir = p.empty() ? juce::File() : juce::File(juce::String::fromUTF8(p.c_str()));
        m.addItem("Open the Signalbox plugins folder (Faust and Wasm)", dir != juce::File(), false, [dir] {
            dir.createDirectory();
            dir.revealToUser();
        });
        m.addItem("Read the folder again", [this] {
            try {
                call("library.reload", json::object());
            } catch (const std::exception& e) {
                alert(e.what());
            }
            refresh(true);
        });
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(add_));
        return;
    }
    m.addItem("Install an extension from a folder...", host_.extensions() != nullptr && !locked(), false, [this] {
        chooser_ = std::make_unique<juce::FileChooser>("Choose an extension folder (it holds signalbox-extension.json)",
                                                       installRoot_);
        chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [this](const juce::FileChooser& fc) {
                                  const auto f = fc.getResult();
                                  if (f.isDirectory()) installFolder(f);
                              });
    });
    m.addSeparator();
    auto folder = [&](const juce::String& label, const juce::File& dir) {
        m.addItem(label, dir != juce::File(), false, [dir] {
            dir.createDirectory();
            dir.revealToUser();
        });
    };
    auto fromList = [&](const char* key) {
        const auto p = folders_.value(key, std::string());
        return p.empty() ? juce::File() : juce::File(juce::String::fromUTF8(p.c_str()));
    };
    folder("Open the extensions folder", installRoot_);
    folder("Open the track kinds folder", fromList("kinds"));
    folder("Open the themes folder", fromList("themes"));
    folder("Open the layouts folder", fromList("layouts"));
    m.addSeparator();
    m.addItem("Read all folders again", [this] {
        try {
            call("library.reload", json::object());
        } catch (const std::exception& e) {
            alert(e.what());
        }
        refresh(true);
    });
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(add_));
}

void ExtensionManager::timerCallback() {
    if (locked() != wasLocked_) {
        wasLocked_ = locked();
        resized();  // makes room for the show-safe band, and rebuilds the rows
        repaint();
    }
    refresh(false);
}

void ExtensionManager::resized() {
    auto r = getLocalBounds();
    auto top = r.removeFromTop(26);
    add_.setBounds(top.removeFromRight(80).withSizeKeepingCentre(80, 26));
    title_.setBounds(top.removeFromLeft(220));
    nodeStatus_.setBounds(top.withTrimmedRight(10));
    subtitle_.setBounds(r.removeFromTop(22));
    r.removeFromTop(8);
    auto bar = r.removeFromTop(26);
    search_.setBounds(bar.removeFromRight(160));
    bar.removeFromRight(8);
    const int widths[] = {44, 86, 92, 140};
    for (int i = 0; i < chips_.size(); ++i) {
        chips_[i]->setBounds(bar.removeFromLeft(widths[i]));
        bar.removeFromLeft(4);
    }
    r.removeFromTop(10);
    if (locked()) r.removeFromTop(30);
    detail_->setBounds(r.removeFromRight(kDetailWidth));
    r.removeFromRight(10);
    viewport_.setBounds(r);
    rebuildRows();
}

void ExtensionManager::paint(juce::Graphics& g) {
    g.fillAll(T().window);
    if (locked()) {
        auto band = juce::Rectangle<int>(0, viewport_.getY() - 36, getWidth(), 28).toFloat();
        g.setColour(T().show.withAlpha(0.18f));
        g.fillRoundedRectangle(band, T().radius);
        g.setColour(T().show);
        g.setFont(T().font(T().fontSize, true));
        g.drawText("Show-safe is on, so nothing here can be switched, installed or removed.", band.reduced(10, 0),
                   juce::Justification::centredLeft);
    }
}

}  // namespace signalbox::app
