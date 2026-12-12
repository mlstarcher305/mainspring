// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "LoudnessView.h"

#include <algorithm>
#include <cmath>

#include "Theme.h"

namespace signalbox::app {

namespace {

const Theme& T() { return Theme::current(); }

int targetIndex = 1;  // streaming, -14 LUFS

constexpr float kLow = -60.0f, kHigh = 0.0f;  // LUFS range of the bars and the graph

// 0..1 across a bar for a LUFS (or dB) value between low and high.
float along(float v, float low, float high) { return std::clamp((v - low) / (high - low), 0.0f, 1.0f); }

// The colour of a loudness reading against the target: dim well under it,
// the accent within a couple of LU, red above it.
juce::Colour readingColour(float lufs) {
    const auto& t = T();
    const float target = loudnessTarget();
    if (lufs <= Loudness::kSilence + 1.0f) return t.textDim;
    if (target == 0.0f) return t.text;
    if (lufs > target + 1.0f) return t.meterHigh;
    if (lufs >= target - 2.0f) return t.meterLow;
    return t.text;
}

}  // namespace

const std::vector<LoudnessTarget>& loudnessTargets() {
    static const std::vector<LoudnessTarget> list = {
        {"No target", 0.0f, -1.0f},
        {"Streaming (Spotify, YouTube, Tidal): -14 LUFS", -14.0f, -1.0f},
        {"Apple Music, podcasts: -16 LUFS", -16.0f, -1.0f},
        {"Broadcast, EBU R128: -23 LUFS", -23.0f, -1.0f},
        {"Broadcast, ATSC A/85: -24 LUFS", -24.0f, -2.0f},
        {"Loud master, club: -9 LUFS", -9.0f, -0.3f},
    };
    return list;
}

int loudnessTargetIndex() { return targetIndex; }
float loudnessTarget() { return loudnessTargets()[static_cast<size_t>(targetIndex)].lufs; }
float loudnessTruePeakLimit() { return loudnessTargets()[static_cast<size_t>(targetIndex)].truePeak; }

void loadLoudnessTarget(const juce::File& appData) {
    const auto v = juce::JSON::parse(appData.getChildFile("loudness.json"));
    const int i = static_cast<int>(v.getProperty("target", targetIndex));
    if (i >= 0 && i < static_cast<int>(loudnessTargets().size())) targetIndex = i;
}

void setLoudnessTarget(const juce::File& appData, int index) {
    if (index < 0 || index >= static_cast<int>(loudnessTargets().size())) return;
    targetIndex = index;
    auto* o = new juce::DynamicObject();
    o->setProperty("target", index);
    appData.getChildFile("loudness.json").replaceWithText(juce::JSON::toString(juce::var(o)));
}

juce::String lufsText(float lufs) {
    if (lufs <= Loudness::kSilence + 1.0f) return juce::String::fromUTF8("-\xe2\x88\x9e");  // -inf
    return juce::String(lufs, 1);
}

// ------------------------------------------------------------------ badge

LoudnessBadge::LoudnessBadge() { setMouseCursor(juce::MouseCursor::PointingHandCursor); }

void LoudnessBadge::setReading(const LoudnessInfo& l) {
    info_ = l;
    const juce::String text = lufsText(l.shortTerm) + "|" + lufsText(l.integrated) + "|" + juce::String(l.maxTruePeak, 1);
    if (text == shown_) return;
    shown_ = text;
    setTooltip("Loudness: short-term " + lufsText(l.shortTerm) + " LUFS, integrated " + lufsText(l.integrated) +
               " LUFS, range " + juce::String(l.range, 1) + " LU, true peak " + lufsText(l.maxTruePeak) +
               " dBTP. Click for the full meter.");
    repaint();
}

void LoudnessBadge::paint(juce::Graphics& g) {
    const auto& t = T();
    auto r = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(t.meterBack);
    g.fillRoundedRectangle(r, 2.5f);
    // The bar: short-term along the bottom edge, with the target as a tick.
    auto bar = r.removeFromBottom(2.5f).reduced(2.0f, 0.0f);
    const float st = info_.shortTerm;
    g.setColour(readingColour(st).withAlpha(0.9f));
    g.fillRect(bar.withWidth(bar.getWidth() * along(st, kLow, kHigh)));
    if (loudnessTarget() != 0.0f) {
        g.setColour(t.text.withAlpha(0.7f));
        g.fillRect(bar.getX() + bar.getWidth() * along(loudnessTarget(), kLow, kHigh) - 0.5f, bar.getY() - 1.5f, 1.0f,
                   bar.getHeight() + 1.5f);
    }
    // The numbers: short-term, then integrated where there is room: side
    // by side when wide, one above the other when tall, else short-term alone.
    auto text = r.reduced(3.0f, 0.0f);
    g.setFont(t.mono(t.smallFontSize));
    auto labelled = [&](juce::Rectangle<float> area, const char* label, float value) {
        g.setColour(t.textDim);
        g.drawText(label, area.removeFromLeft(8.0f), juce::Justification::centredLeft);
        g.setColour(readingColour(value));
        g.drawText(lufsText(value), area, juce::Justification::centredRight);
    };
    if (text.getWidth() >= 100.0f) {
        auto right = text.removeFromRight(text.getWidth() * 0.5f);
        labelled(right.withTrimmedLeft(4.0f), "I", info_.integrated);
        labelled(text, "S", st);
    } else if (text.getHeight() >= 22.0f) {
        auto top = text.removeFromTop(text.getHeight() * 0.5f);
        labelled(top, "S", st);
        labelled(text, "I", info_.integrated);
    } else {
        g.setColour(readingColour(st));
        g.drawText(lufsText(st), text, juce::Justification::centred);
    }
    // True peak over the limit: a red corner.
    if (info_.maxTruePeak > loudnessTruePeakLimit()) {
        g.setColour(t.meterHigh);
        juce::Path p;
        p.addTriangle(r.getRight() - 6.0f, r.getY(), r.getRight(), r.getY(), r.getRight(), r.getY() + 6.0f);
        g.fillPath(p);
    }
}

void LoudnessBadge::mouseUp(const juce::MouseEvent& e) {
    if (e.mouseWasClicked() && getLocalBounds().contains(e.getPosition()) && onClick) onClick();
}

// ------------------------------------------------------------------ full view

LoudnessView::LoudnessView(Session& session, juce::File appData) : session_(session), appData_(std::move(appData)) {
    loadLoudnessTarget(appData_);
    source_.setTooltip("What to measure: the mix outputs or a group");
    source_.onChange = [this] {
        const int i = source_.getSelectedId() - 1;
        if (i >= 0 && i < static_cast<int>(sourceIds_.size())) showStrip(sourceIds_[static_cast<size_t>(i)]);
    };
    addAndMakeVisible(source_);
    target_.setTooltip("The loudness to aim for: a line on the meters, and the colour of the readings");
    target_.onClick = [this] { showTargetMenu(); };
    addAndMakeVisible(target_);
    reset_.setTooltip("Start integrated loudness, loudness range and the maxima again");
    reset_.onClick = [this] {
        session_.resetLoudness(strip_);
        historyCount_ = 0;
        repaint();
    };
    addAndMakeVisible(reset_);
    rebuildSources();
    startTimerHz(20);
}

LoudnessView::~LoudnessView() = default;

void LoudnessView::showStrip(const std::string& strip) {
    const std::string s = strip.empty() ? "mix" : strip;
    if (s != strip_) {
        strip_ = s;
        historyCount_ = 0;
    }
    rebuildSources();
    timerCallback();
}

void LoudnessView::rebuildSources() {
    // The mix outputs, then every sum group (vca groups have no audio of their own), then the tracks,
    // which show their spectrum only.
    std::vector<std::string> ids = {"mix"};
    juce::StringArray names = {"Mix outputs"};
    for (const auto& g : session_.groups())
        if (g.kind != "vca") {
            ids.push_back(g.id);
            names.add(g.name);
        }
    const size_t firstTrack = ids.size();
    for (const auto& tr : session_.state().tracks) {
        ids.push_back(tr.id);
        names.add(juce::String(tr.name) + " (spectrum)");
    }
    const juce::String sig = names.joinIntoString("\n") + "\n" + juce::String(strip_);
    if (std::find(ids.begin(), ids.end(), strip_) == ids.end()) {
        strip_ = "mix";  // the group went away
        historyCount_ = 0;
    }
    if (sig != sourceSignature_) {
        sourceSignature_ = sig;
        sourceIds_ = ids;
        source_.clear(juce::dontSendNotification);
        for (int i = 0; i < names.size(); ++i) source_.addItem(names[i], i + 1);
    }
    const auto it = std::find(sourceIds_.begin(), sourceIds_.end(), strip_);
    trackChosen_ = static_cast<size_t>(it - sourceIds_.begin()) >= firstTrack && it != sourceIds_.end();
    source_.setSelectedId(static_cast<int>(it - sourceIds_.begin()) + 1, juce::dontSendNotification);
    const float target = loudnessTarget();
    target_.setButtonText(target == 0.0f ? juce::String("No target") : "Target " + juce::String(target, 0));
}

void LoudnessView::showTargetMenu() {
    juce::PopupMenu m;
    const auto& list = loudnessTargets();
    for (size_t i = 0; i < list.size(); ++i)
        m.addItem(static_cast<int>(i) + 1, list[i].name, true, static_cast<int>(i) == loudnessTargetIndex());
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target_), [this](int r) {
        if (r <= 0) return;
        setLoudnessTarget(appData_, r - 1);
        rebuildSources();
        repaint();
    });
}

void LoudnessView::timerCallback() {
    // The spectrum moves 20 times a second, the loudness readings 10.
    ++tick_;
    if (isShowing()) {
        Session::SpectrumInfo sp;
        if (session_.spectrum(strip_, 96, sp)) {
            if (spectrum_.size() != sp.levels.size()) spectrum_.assign(sp.levels.size(), Spectrum::kFloor);
            for (size_t i = 0; i < sp.levels.size(); ++i) spectrum_[i] = std::max(sp.levels[i], spectrum_[i] - 2.5f);
            spectrumHz_ = std::move(sp.frequencies);
        } else {
            spectrum_.clear();
        }
    }
    if (tick_ % 2 != 0) {
        if (isShowing() && !spectrum_.empty()) repaint();
        return;
    }
    if (trackChosen_) {
        if (tick_ % 20 == 0) rebuildSources();  // the track renamed or removed
        if (isShowing()) repaint();
        return;
    }
    valid_ = session_.loudness(strip_, info_);
    if (!valid_) {
        rebuildSources();  // the group is gone: back to the mix
        valid_ = session_.loudness(strip_, info_);
    }
    if (tick_ % 20 == 0) rebuildSources();  // groups renamed, added or removed
    shortHistory_[static_cast<size_t>(historyHead_)] = info_.shortTerm;
    momentaryHistory_[static_cast<size_t>(historyHead_)] = info_.momentary;
    historyHead_ = (historyHead_ + 1) % kHistory;
    historyCount_ = std::min(historyCount_ + 1, kHistory);
    if (isShowing()) repaint();
}

void LoudnessView::resized() {
    auto r = getLocalBounds().reduced(8, 6);
    auto top = r.removeFromTop(24);
    reset_.setBounds(top.removeFromRight(56).reduced(0, 1));
    top.removeFromRight(4);
    target_.setBounds(top.removeFromRight(std::min(90, top.getWidth() / 3)).reduced(0, 1));
    top.removeFromRight(4);
    source_.setBounds(top.reduced(0, 1));
    r.removeFromTop(6);
    body_ = r;
}

void LoudnessView::paintSpectrum(juce::Graphics& g, juce::Rectangle<int> spectrumArea) {
    const auto& t = T();
    auto area = spectrumArea.toFloat().reduced(0.0f, 6.0f);
    auto dbScale = area.removeFromLeft(26.0f);
    auto hzScale = area.removeFromBottom(13.0f);
    g.setColour(t.meterBack);
    g.fillRoundedRectangle(area, 3.0f);
    constexpr float kTop = 0.0f, kBottom = -90.0f, kLowHz = 20.0f, kHighHz = 20000.0f;
    auto yOfDb = [&](float db) { return area.getY() + area.getHeight() * std::clamp((kTop - db) / (kTop - kBottom), 0.0f, 1.0f); };
    auto xOfHz = [&](float hz) {
        return area.getX() + area.getWidth() * std::clamp(std::log(hz / kLowHz) / std::log(kHighHz / kLowHz), 0.0f, 1.0f);
    };
    g.setFont(t.font(t.smallFontSize - 1.0f));
    for (float db = -30.0f; db > kBottom; db -= 30.0f) {
        g.setColour(t.gridBeat);
        g.drawHorizontalLine(static_cast<int>(yOfDb(db)), area.getX(), area.getRight());
        g.setColour(t.textDim);
        g.drawText(juce::String(static_cast<int>(db)), dbScale.withY(yOfDb(db) - 6.0f).withHeight(12.0f).toNearestInt(),
                   juce::Justification::centredRight);
    }
    const std::pair<float, const char*> marks[] = {{100.0f, "100"}, {1000.0f, "1k"}, {10000.0f, "10k"}};
    for (const auto& [hz, name] : marks) {
        const float x = xOfHz(hz);
        g.setColour(t.gridBeat);
        g.drawVerticalLine(static_cast<int>(x), area.getY(), area.getBottom());
        g.setColour(t.textDim);
        g.drawText(name, juce::Rectangle<float>(x - 16.0f, hzScale.getY(), 32.0f, hzScale.getHeight()).toNearestInt(),
                   juce::Justification::centred);
    }
    juce::Path curve;
    const size_t n = std::min(spectrum_.size(), spectrumHz_.size());
    for (size_t i = 0; i < n; ++i) {
        const float x = xOfHz(spectrumHz_[i]), y = yOfDb(spectrum_[i]);
        if (i == 0) curve.startNewSubPath(x, y);
        else curve.lineTo(x, y);
    }
    if (n > 1) {
        juce::Path fill = curve;
        fill.lineTo(xOfHz(spectrumHz_[n - 1]), area.getBottom());
        fill.lineTo(xOfHz(spectrumHz_[0]), area.getBottom());
        fill.closeSubPath();
        g.saveState();
        g.reduceClipRegion(area.toNearestInt());
        g.setColour(t.accent.withAlpha(0.18f));
        g.fillPath(fill);
        g.setColour(t.accent);
        g.strokePath(curve, juce::PathStrokeType(1.4f));
        g.restoreState();
    }
}

void LoudnessView::paint(juce::Graphics& g) {
    const auto& t = T();
    g.fillAll(t.panel);
    auto r = body_;
    if (r.getHeight() < 40) return;
    // A track has a spectrum and no loudness meter: the spectrum gets the whole view.
    if (trackChosen_) {
        if (!spectrum_.empty()) paintSpectrum(g, r);
        return;
    }
    const float target = loudnessTarget();

    // The headline: integrated loudness, large, and the loudness range,
    // each followed by its unit.
    {
        auto head = r.removeFromTop(46);
        auto number = [&](juce::Rectangle<int> area, const juce::String& label, const juce::String& value,
                          const juce::String& unit, juce::Colour colour, float size) {
            g.setColour(t.textDim);
            g.setFont(t.font(t.smallFontSize));
            g.drawText(label, area.removeFromTop(14), juce::Justification::centredLeft);
            const auto font = t.mono(size, true);
            g.setColour(colour);
            g.setFont(font);
            const int w = juce::GlyphArrangement::getStringWidthInt(font, value) + 4;
            g.drawText(value, area.removeFromLeft(w), juce::Justification::centredLeft);
            g.setColour(t.textDim);
            g.setFont(t.font(t.smallFontSize));
            g.drawText(unit, area.withTrimmedTop(area.getHeight() / 3), juce::Justification::centredLeft);
        };
        auto left = head.removeFromLeft(head.getWidth() * 3 / 5);
        number(left, "Integrated", lufsText(info_.integrated), "LUFS", readingColour(info_.integrated), 26.0f);
        number(head, "Range", juce::String(info_.range, 1), "LU", t.text, 20.0f);
    }
    r.removeFromTop(6);

    // A labelled horizontal bar: the value, a max tick and the target line.
    const int labelW = 64, valueW = 52;
    auto bar = [&](const juce::String& label, float value, float max, float low, float high, float line,
                   juce::Colour colour, const juce::String& valueText) {
        auto row = r.removeFromTop(18);
        r.removeFromTop(4);
        g.setColour(t.textDim);
        g.setFont(t.font(t.smallFontSize));
        g.drawText(label, row.removeFromLeft(labelW), juce::Justification::centredLeft);
        g.setColour(colour);
        g.setFont(t.mono(t.smallFontSize + 1.0f));
        g.drawText(valueText, row.removeFromRight(valueW), juce::Justification::centredRight);
        row.removeFromRight(6);
        auto b = row.reduced(0, 4).toFloat();
        g.setColour(t.meterBack);
        g.fillRoundedRectangle(b, 2.0f);
        if (value > low) {
            g.setColour(colour.withAlpha(0.85f));
            g.fillRoundedRectangle(b.withWidth(b.getWidth() * along(value, low, high)), 2.0f);
        }
        if (max > low) {
            g.setColour(t.text);
            g.fillRect(b.getX() + b.getWidth() * along(max, low, high) - 1.0f, b.getY(), 2.0f, b.getHeight());
        }
        if (line != 0.0f) {
            g.setColour(t.text.withAlpha(0.5f));
            const float x = b.getX() + b.getWidth() * along(line, low, high);
            g.drawVerticalLine(static_cast<int>(x), b.getY() - 3.0f, b.getBottom() + 3.0f);
        }
    };
    bar("Momentary", info_.momentary, info_.maxMomentary, kLow, kHigh, target, readingColour(info_.momentary),
        lufsText(info_.momentary));
    bar("Short-term", info_.shortTerm, info_.maxShortTerm, kLow, kHigh, target, readingColour(info_.shortTerm),
        lufsText(info_.shortTerm));
    const float limit = loudnessTruePeakLimit();
    const juce::Colour tpColour = info_.maxTruePeak > limit         ? t.meterHigh
                                  : info_.maxTruePeak > limit - 3.0f ? t.meterMid
                                                                     : t.meterLow;
    bar("True peak", info_.truePeak, info_.maxTruePeak, -60.0f, 3.0f, limit, tpColour, lufsText(info_.maxTruePeak));

    // Correlation: a bar from the centre, -1 on the left, +1 on the right.
    {
        auto row = r.removeFromTop(18);
        r.removeFromTop(4);
        g.setColour(t.textDim);
        g.setFont(t.font(t.smallFontSize));
        g.drawText("Phase", row.removeFromLeft(labelW), juce::Justification::centredLeft);
        const float c = info_.correlation;
        const auto colour = c < 0.0f ? t.meterHigh : c < 0.3f ? t.meterMid : t.meterLow;
        g.setColour(valid_ ? colour : t.textDim);
        g.setFont(t.mono(t.smallFontSize + 1.0f));
        g.drawText((c > 0.0f ? "+" : "") + juce::String(c, 2), row.removeFromRight(valueW), juce::Justification::centredRight);
        row.removeFromRight(6);
        auto b = row.reduced(0, 4).toFloat();
        g.setColour(t.meterBack);
        g.fillRoundedRectangle(b, 2.0f);
        const float mid = b.getCentreX();
        const float x = b.getX() + b.getWidth() * (c + 1.0f) * 0.5f;
        g.setColour(colour.withAlpha(0.85f));
        g.fillRect(juce::Rectangle<float>(std::min(mid, x), b.getY(), std::abs(x - mid) + 1.0f, b.getHeight()));
        g.setColour(t.text.withAlpha(0.5f));
        g.drawVerticalLine(static_cast<int>(mid), b.getY() - 3.0f, b.getBottom() + 3.0f);
    }
    // Width and balance, as numbers.
    {
        auto row = r.removeFromTop(16);
        r.removeFromTop(6);
        const int w = row.getWidth() / 2;
        auto cell = [&](juce::Rectangle<int> c, const juce::String& label, const juce::String& value) {
            g.setColour(t.textDim);
            g.setFont(t.font(t.smallFontSize));
            g.drawText(label, c.removeFromLeft(labelW), juce::Justification::centredLeft);
            g.setColour(t.text);
            g.setFont(t.mono(t.smallFontSize + 1.0f));
            g.drawText(value, c, juce::Justification::centredLeft);
        };
        cell(row.removeFromLeft(w), "Width", juce::String(juce::roundToInt(info_.width * 200.0f)) + "%");
        const float bal = info_.balance;
        const juce::String balText = std::abs(bal) < 0.05f ? juce::String("C")
                                     : bal > 0.0f          ? "L " + juce::String(bal, 1) + " dB"
                                                           : "R " + juce::String(-bal, 1) + " dB";
        cell(row, "Balance", balText);
    }

    // History: a minute of short-term loudness (momentary faint behind it),
    // the target and the integrated loudness as lines.
    if (r.getHeight() < 60) return;
    // With room to spare the lower part shows the spectrum.
    juce::Rectangle<int> spectrumArea;
    if (r.getHeight() >= 200 && !spectrum_.empty()) spectrumArea = r.removeFromBottom(r.getHeight() * 45 / 100);
    if (!spectrumArea.isEmpty()) paintSpectrum(g, spectrumArea);
    auto graph = r.toFloat().reduced(0.0f, 6.0f);
    auto scale = graph.removeFromLeft(26.0f);
    g.setColour(t.meterBack);
    g.fillRoundedRectangle(graph, 3.0f);
    auto yOf = [&](float lufs) { return graph.getBottom() - graph.getHeight() * along(lufs, kLow, kHigh); };
    g.setFont(t.font(t.smallFontSize - 1.0f));
    for (float v = kHigh; v >= kLow; v -= 10.0f) {
        const float y = yOf(v);
        g.setColour(t.gridBeat);
        g.drawHorizontalLine(static_cast<int>(y), graph.getX(), graph.getRight());
        g.setColour(t.textDim);
        g.drawText(juce::String(static_cast<int>(v)), scale.withY(y - 6.0f).withHeight(12.0f).toNearestInt(),
                   juce::Justification::centredRight);
    }
    auto line = [&](float lufs, juce::Colour c, bool dashed) {
        if (lufs <= kLow) return;
        const float y = yOf(lufs);
        g.setColour(c);
        if (dashed) {
            const float dashes[] = {4.0f, 3.0f};
            g.drawDashedLine(juce::Line<float>(graph.getX(), y, graph.getRight(), y), dashes, 2, 1.0f);
        } else {
            g.drawHorizontalLine(static_cast<int>(y), graph.getX(), graph.getRight());
        }
    };
    if (target != 0.0f) line(target, t.text.withAlpha(0.45f), false);
    line(info_.integrated, readingColour(info_.integrated).withAlpha(0.8f), true);
    auto trace = [&](const std::array<float, kHistory>& h, juce::Colour c, float thickness) {
        juce::Path p;
        bool started = false;
        const float step = graph.getWidth() / static_cast<float>(kHistory - 1);
        for (int i = 0; i < historyCount_; ++i) {
            const int idx = (historyHead_ - historyCount_ + i + kHistory) % kHistory;
            const float v = h[static_cast<size_t>(idx)];
            const float x = graph.getRight() - static_cast<float>(historyCount_ - 1 - i) * step;
            if (v <= kLow) {
                started = false;
                continue;
            }
            if (!started) p.startNewSubPath(x, yOf(v));
            else p.lineTo(x, yOf(v));
            started = true;
        }
        g.setColour(c);
        g.strokePath(p, juce::PathStrokeType(thickness));
    };
    g.saveState();
    g.reduceClipRegion(graph.toNearestInt());
    trace(momentaryHistory_, t.accent.withAlpha(0.3f), 1.0f);
    trace(shortHistory_, t.accent, 1.6f);
    g.restoreState();
}

}  // namespace signalbox::app
