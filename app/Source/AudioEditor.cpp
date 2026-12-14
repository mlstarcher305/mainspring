// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "AudioEditor.h"
#include "Snap.h"
#include "Theme.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "signalbox/Transients.h"

namespace signalbox::app {

namespace {

const Theme& T() { return Theme::current(); }

constexpr float kMaxShownGain = 2.0f;
constexpr float kPointRadius = 4.5f;

juce::String dbText(float gain) {
    if (gain <= 1e-6f) return "-inf dB";
    const float db = 20.0f * std::log10(gain);
    return (db >= 0 ? "+" : "") + juce::String(db, 1) + " dB";
}

juce::String timeText(double s, double step) {
    const int decimals = step >= 1.0 ? 0 : step >= 0.1 ? 1 : step >= 0.01 ? 2 : 3;
    if (s >= 60.0) {
        const int m = static_cast<int>(s / 60.0);
        return juce::String(m) + ":" + juce::String(s - m * 60.0, decimals).paddedLeft('0', decimals ? 3 + decimals : 2);
    }
    return juce::String(s, decimals);
}

}  // namespace

AudioEditor::AudioEditor(Session& session) : session_(session) {
    setWantsKeyboardFocus(true);
    title_.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    addAndMakeVisible(title_);
    hint_.setFont(juce::FontOptions(11.0f));
    hint_.setColour(juce::Label::textColourId, T().textDim);
    addAndMakeVisible(hint_);

    zoomOut_.onClick = [this] { zoom(1.6, static_cast<float>(waveArea().getCentreX())); };
    zoomIn_.onClick = [this] { zoom(1.0 / 1.6, static_cast<float>(waveArea().getCentreX())); };
    fit_.onClick = [this] { fit(); };
    zoomOut_.setTooltip("Zoom out (-)");
    zoomIn_.setTooltip("Zoom in (+)");
    fit_.setTooltip("Show the whole file (F)");

    hitsButton_.setClickingTogglesState(true);
    hitsButton_.setTooltip("Show where sounds start (transients), found at the sensitivity on the right");
    hitsButton_.onClick = [this] {
        showHits_ = hitsButton_.getToggleState();
        refreshHits();
        repaint();
    };
    sensitivity_.setSliderStyle(juce::Slider::LinearHorizontal);
    sensitivity_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    sensitivity_.setRange(0.0, 1.0, 0.01);
    sensitivity_.setValue(0.5, juce::dontSendNotification);
    sensitivity_.setTooltip("Transient sensitivity: left finds only strong hits, right finds soft attacks too");
    sensitivity_.onValueChange = [this] {
        refreshHits();
        repaint();
    };
    slice_.setTooltip("Cut the clip at every hit (one undo step)");
    slice_.onClick = [this] {
        if (!hasClip_) return;
        const auto at = session_.clipTransients(trackId_, clipId_, sensitivity_.getValue());
        if (at.empty()) {
            say("No hits to cut at. Try a higher sensitivity.", true);
            return;
        }
        std::string error;
        const auto pieces = session_.sliceClip(trackId_, clipId_, at, error);
        if (pieces.empty()) say(error, true);
        else say("Cut into " + juce::String(static_cast<int>(pieces.size())) + " clips.");
    };
    tools_.setTooltip("Reverse, normalize, envelope, fades, tempo");
    tools_.onClick = [this] { showTools(); };
    close_.onClick = [this] {
        if (onClose) onClose();
    };
    for (auto* b : {&zoomOut_, &zoomIn_, &fit_, &hitsButton_, &slice_, &tools_, &close_}) addAndMakeVisible(b);
    addAndMakeVisible(sensitivity_);
    setTooltip("Drag the envelope line to add a point, drag a point to move it, double-click or right-click a point "
               "to delete it. Click the bright part to move the playhead. Cmd or Ctrl + wheel zooms.");
}

void AudioEditor::setClip(const std::string& trackId, const std::string& clipId) {
    const bool sameSource = hasClip_ && trackId == trackId_;
    const AudioData* before = hasClip_ ? clip_.audio.get() : nullptr;
    trackId_ = trackId;
    clipId_ = clipId;
    hasClip_ = false;
    hint_.setText({}, juce::dontSendNotification);
    update(session_.state());
    if (!(sameSource && clip_.audio.get() == before)) fit();
    grabKeyboardFocus();
}

bool AudioEditor::update(const SessionState& state) {
    const TrackInfo* track = nullptr;
    for (const auto& t : state.tracks)
        if (t.id == trackId_) track = &t;
    const Clip* clip = nullptr;
    if (track)
        for (const auto& c : track->clips)
            if (c.id == clipId_ && c.type == Clip::Type::Audio && c.audio) clip = &c;
    if (!clip) {
        hasClip_ = false;
        return false;
    }
    auto same = [](double a, double b) { return !(a < b) && !(b < a); };
    const bool changed = !hasClip_ || clip->audio != clip_.audio || clip->sourceOffset != clip_.sourceOffset ||
                         clip->sourceFrames != clip_.sourceFrames || !same(clip->gain, clip_.gain) ||
                         !same(clip->fadeIn, clip_.fadeIn) || !same(clip->fadeOut, clip_.fadeOut) ||
                         clip->stretch != clip_.stretch || !same(clip->offset, clip_.offset) ||
                         !same(clip->length, clip_.length) || !same(clip->loopLength, clip_.loopLength) ||
                         clip->name != clip_.name || clip->envelope.size() != clip_.envelope.size() ||
                         !std::equal(clip->envelope.begin(), clip->envelope.end(), clip_.envelope.begin(),
                                     [&](const GainPoint& a, const GainPoint& b) { return same(a.time, b.time) && same(a.gain, b.gain); });
    clip_ = *clip;
    clock_ = track->clock;
    map_.reset();
    for (const auto& c : state.clocks)
        if (c.id == clock_) {
            map_ = c.map;
            bpm_ = c.bpm;
        }
    hasClip_ = true;
    const double head = timelineToSource(state.transport.positionSeconds);
    const bool headMoved = std::abs(head - playheadSource_) > 1e-4;
    playheadSource_ = head;
    if (changed) {
        juce::String t = juce::String(clip_.name) + "  (" + juce::String(track->name) + ")";
        title_.setText(t, juce::dontSendNotification);
        refreshHits();
        if (juce::Time::getMillisecondCounter() - saidAt_ > 4000)
            hint_.setText("Gain " + dbText(clip_.gain) + (clip_.stretch ? "   follows tempo" : "") +
                              (clip_.file.find("reversed") != std::string::npos ? "   reversed" : ""),
                          juce::dontSendNotification);
    }
    if (changed || headMoved) repaint();
    return true;
}

// ------------------------------------------------------------ geometry

juce::Rectangle<int> AudioEditor::waveArea() const {
    return getLocalBounds().withTrimmedTop(kToolbarHeight + kRulerHeight).reduced(0, 4);
}

double AudioEditor::sourceSeconds() const {
    if (!hasClip_ || !clip_.audio) return 1.0;
    return std::max(1e-3, static_cast<double>(clip_.audio->numFrames()) / clip_.audio->sampleRate);
}

float AudioEditor::secondsToX(double s) const {
    const auto a = waveArea();
    return static_cast<float>(a.getX() + (s - viewStart_) / viewSeconds_ * a.getWidth());
}

double AudioEditor::xToSeconds(float x) const {
    const auto a = waveArea();
    return viewStart_ + (x - static_cast<float>(a.getX())) / std::max(1, a.getWidth()) * viewSeconds_;
}

float AudioEditor::gainToY(float gain) const {
    const auto a = waveArea().toFloat();
    return a.getBottom() - std::clamp(gain, 0.0f, kMaxShownGain) / kMaxShownGain * a.getHeight();
}

float AudioEditor::yToGain(float y) const {
    const auto a = waveArea().toFloat();
    return std::clamp((a.getBottom() - y) / std::max(1.0f, a.getHeight()) * kMaxShownGain, 0.0f, kMaxShownGain);
}

std::pair<int64_t, int64_t> AudioEditor::playedFrames() const {
    const auto total = static_cast<int64_t>(clip_.audio->numFrames());
    int64_t from = clip_.sourceOffset, to = clip_.sourceOffset + clip_.sourceFrames;
    if (clip_.stretch) {
        const double a = clip_.loopLength > 0 ? 0.0 : clip_.offset;
        const double b = clip_.loopLength > 0 ? clip_.loopLength : clip_.offset + clip_.length;
        from = static_cast<int64_t>(std::floor(clip_.sourceFrameAt(a)));
        to = static_cast<int64_t>(std::ceil(clip_.sourceFrameAt(b)));
    }
    from = std::clamp<int64_t>(from, 0, total);
    return {from, std::clamp<int64_t>(to, from, total)};
}

double AudioEditor::timelineToSource(double seconds) const {
    if (!hasClip_) return -1.0;
    const double sr = clip_.audio->sampleRate;
    if (!clip_.stretch) {
        const double t = seconds - session_.secondsAt(clock_, clip_.start);
        if (t < 0 || t * sr >= static_cast<double>(clip_.sourceFrames)) return -1.0;
        return (static_cast<double>(clip_.sourceOffset) + t * sr) / sr;
    }
    const double q = session_.quarterAt(clock_, seconds) - clip_.start;
    if (q < 0 || q >= clip_.length) return -1.0;
    double cq = clip_.offset + q;
    if (clip_.loopLength > 0) cq = std::fmod(cq, clip_.loopLength);
    return clip_.sourceFrameAt(cq) / sr;
}

double AudioEditor::snapSource(double sourceSecond, bool free) const {
    if (free || !snap::on() || !map_) return sourceSecond;
    const double at = sourceToTimeline(sourceSecond);
    if (at < 0) return sourceSecond;
    const double q = session_.quarterAt(clock_, at);
    const Meter m = map_->meterAt(q);
    const double beatSeconds = 60.0 / std::max(1.0, bpm_) * m.quartersPerMeterBeat();
    const double pixelsPerSecond = std::max(1, waveArea().getWidth()) / std::max(1e-6, viewSeconds_);
    const double snapped = snap::toGrid(q, map_->barStartAtOrBefore(q), m.quartersPerBar(), m.quartersPerMeterBeat(),
                                        beatSeconds * pixelsPerSecond);
    const double back = timelineToSource(session_.secondsAt(clock_, snapped));
    return back < 0 ? sourceSecond : back;
}

double AudioEditor::sourceToTimeline(double sourceSecond) const {
    if (!hasClip_) return -1.0;
    const double sr = clip_.audio->sampleRate;
    const double f = sourceSecond * sr - static_cast<double>(clip_.sourceOffset);
    if (clip_.stretch) {
        double T = clip_.contentQuarterAt(sourceSecond * sr) - clip_.offset;
        if (clip_.loopLength > 0 && T < 0) T += std::ceil(-T / clip_.loopLength) * clip_.loopLength;
        if (T < 0 || T >= clip_.length) return -1.0;
        return session_.secondsAt(clock_, clip_.start + T);
    }
    if (!clip_.stretch) {
        if (f < 0 || f >= static_cast<double>(clip_.sourceFrames)) return -1.0;
        return session_.secondsAt(clock_, clip_.start) + f / sr;
    }
    const double cq = f / (60.0 / clip_.sourceBpm * sr);
    double T = cq - clip_.offset;
    if (clip_.loopLength > 0 && T < 0) T += std::ceil(-T / clip_.loopLength) * clip_.loopLength;
    if (T < 0 || T >= clip_.length) return -1.0;
    return session_.secondsAt(clock_, clip_.start + T);
}

int AudioEditor::pointAt(juce::Point<float> p) const {
    const auto& env = dragging_ ? dragEnvelope_ : clip_.envelope;
    for (int i = static_cast<int>(env.size()) - 1; i >= 0; --i) {
        const auto& pt = env[static_cast<size_t>(i)];
        if (p.getDistanceFrom({secondsToX(pt.time), gainToY(pt.gain)}) <= kPointRadius + 3.0f) return i;
    }
    return -1;
}

// ------------------------------------------------------------ actions

void AudioEditor::commitEnvelope(std::vector<GainPoint> points) {
    std::string error;
    if (!session_.setClipEnvelope(trackId_, clipId_, std::move(points), error)) say(error, true);
}

void AudioEditor::zoom(double factor, float anchorX) {
    const double anchor = xToSeconds(anchorX);
    const double total = sourceSeconds();
    const double minSeconds = 64.0 / (hasClip_ ? clip_.audio->sampleRate : 48000.0);
    viewSeconds_ = std::clamp(viewSeconds_ * factor, minSeconds, total * 1.05);
    const double frac = (anchorX - static_cast<float>(waveArea().getX())) / std::max(1, waveArea().getWidth());
    viewStart_ = std::clamp(anchor - frac * viewSeconds_, 0.0, std::max(0.0, total - viewSeconds_ * 0.5));
    repaint();
}

void AudioEditor::fit() {
    viewStart_ = 0.0;
    viewSeconds_ = sourceSeconds() * 1.02;
    repaint();
}

void AudioEditor::refreshHits() {
    if (!showHits_ || !hasClip_) {
        hits_.clear();
        hitsKey_.clear();
        return;
    }
    const auto [from, to] = playedFrames();
    const std::string key = std::to_string(reinterpret_cast<uintptr_t>(clip_.audio.get())) + ":" +
                            std::to_string(from) + ":" + std::to_string(to) + ":" +
                            std::to_string(sensitivity_.getValue());
    if (key == hitsKey_) return;
    hitsKey_ = key;
    hits_ = detectTransients(*clip_.audio, from, to, sensitivity_.getValue());
    const auto lead = static_cast<int64_t>(clip_.audio->sampleRate * 0.01);
    hits_.erase(std::remove_if(hits_.begin(), hits_.end(), [&](int64_t f) { return f - from < lead; }), hits_.end());
    say(juce::String(static_cast<int>(hits_.size())) + (hits_.size() == 1 ? " hit" : " hits"));
}

void AudioEditor::ensureSummary() {
    if (!hasClip_ || summaryOf_ == clip_.audio.get()) return;
    summaryOf_ = clip_.audio.get();
    const auto& chans = clip_.audio->channels;
    summaryMin_.assign(chans.size(), {});
    summaryMax_.assign(chans.size(), {});
    for (size_t c = 0; c < chans.size(); ++c) {
        const auto& x = chans[c];
        const size_t blocks = (x.size() + kSummaryBlock - 1) / kSummaryBlock;
        summaryMin_[c].resize(blocks);
        summaryMax_[c].resize(blocks);
        for (size_t b = 0; b < blocks; ++b) {
            const auto first = x.begin() + static_cast<std::ptrdiff_t>(b * kSummaryBlock);
            const auto last = x.begin() + static_cast<std::ptrdiff_t>(std::min(x.size(), (b + 1) * kSummaryBlock));
            const auto [lo, hi] = std::minmax_element(first, last);
            summaryMin_[c][b] = *lo;
            summaryMax_[c][b] = *hi;
        }
    }
}

void AudioEditor::say(const juce::String& text, bool isError) {
    hint_.setColour(juce::Label::textColourId, isError ? T().error : T().textDim);
    hint_.setText(text, juce::dontSendNotification);
    saidAt_ = juce::Time::getMillisecondCounter();
}

void AudioEditor::showTools(bool atMouse) {
    if (!hasClip_) return;
    juce::PopupMenu m;
    m.addItem(1, "Reverse");
    juce::PopupMenu norm;
    norm.addItem(10, "0 dBFS");
    norm.addItem(11, "-1 dBFS");
    norm.addItem(12, "-3 dBFS");
    norm.addItem(13, "-6 dBFS");
    m.addSubMenu("Normalize to", norm);
    m.addItem(2, "Reset gain to 0 dB", std::abs(clip_.gain - 1.0f) > 1e-6f);
    m.addSeparator();
    m.addItem(3, "Clear envelope", !clip_.envelope.empty());
    m.addItem(4, "Fade the envelope out to the end", true);
    m.addItem(5, "Fade the envelope in from the start", true);
    m.addSeparator();
    m.addItem(6, "Short fades (10 ms)");
    m.addItem(7, "Remove fades", clip_.fadeIn > 0 || clip_.fadeOut > 0);
    m.addSeparator();
    m.addItem(8, "Follow the track's tempo", true, clip_.stretch);
    juce::Component::SafePointer<AudioEditor> safe(this);
    m.showMenuAsync(atMouse ? juce::PopupMenu::Options() : juce::PopupMenu::Options().withTargetComponent(&tools_), [safe](int r) {
        if (!safe || !safe->hasClip_ || r == 0) return;
        Session& s = safe->session_;
        const std::string t = safe->trackId_, c = safe->clipId_;
        std::string error;
        const auto [from, to] = safe->playedFrames();
        const double sr = safe->clip_.audio->sampleRate;
        const double a = static_cast<double>(from) / sr, b = static_cast<double>(to) / sr;
        bool ok = true;
        if (r == 1) ok = s.reverseClip(t, c, error);
        if (r >= 10 && r <= 13) ok = s.normalizeClip(t, c, std::array<double, 4>{0.0, -1.0, -3.0, -6.0}[static_cast<size_t>(r - 10)], error);
        if (r == 2) ok = s.setClipGain(t, c, 1.0f);
        if (r == 3) ok = s.setClipEnvelope(t, c, {}, error);
        if (r == 4) ok = s.setClipEnvelope(t, c, {{a + (b - a) * 0.5, 1.0f}, {b, 0.0f}}, error);
        if (r == 5) ok = s.setClipEnvelope(t, c, {{a, 0.0f}, {a + (b - a) * 0.5, 1.0f}}, error);
        if (r == 6) ok = s.setClipFades(t, c, 0.01, 0.01);
        if (r == 7) ok = s.setClipFades(t, c, 0.0, 0.0);
        if (r == 8) ok = s.setClipStretch(t, c, !safe->clip_.stretch);
        if (!ok) safe->say(error.empty() ? juce::String("That didn't work on this clip.") : juce::String(error), true);
        else if (r == 1) safe->say("Reversed. The reversed audio is saved as a new file.");
        else if (r >= 10 && r <= 13) safe->say("Normalized.");
    });
}

// ------------------------------------------------------------ drawing

void AudioEditor::resized() {
    auto top = getLocalBounds().removeFromTop(kToolbarHeight).reduced(4, 2);
    close_.setBounds(top.removeFromRight(56));
    top.removeFromRight(8);
    tools_.setBounds(top.removeFromRight(58));
    top.removeFromRight(4);
    slice_.setBounds(top.removeFromRight(52));
    top.removeFromRight(2);
    sensitivity_.setBounds(top.removeFromRight(90));
    hitsButton_.setBounds(top.removeFromRight(46));
    top.removeFromRight(8);
    fit_.setBounds(top.removeFromRight(40));
    zoomIn_.setBounds(top.removeFromRight(26));
    zoomOut_.setBounds(top.removeFromRight(26));
    top.removeFromRight(8);
    title_.setBounds(top.removeFromLeft(std::min(240, top.getWidth())));
    hint_.setBounds(top);
}

void AudioEditor::paint(juce::Graphics& g) {
    g.fillAll(T().panel);
    g.setColour(T().header);
    g.fillRect(getLocalBounds().removeFromTop(kToolbarHeight));
    if (!hasClip_) return;
    ensureSummary();

    const auto area = waveArea();
    const double sr = clip_.audio->sampleRate;
    const auto [from, to] = playedFrames();
    const double playA = static_cast<double>(from) / sr, playB = static_cast<double>(to) / sr;

    // Ruler: seconds.
    auto ruler = getLocalBounds().withTrimmedTop(kToolbarHeight).removeFromTop(kRulerHeight);
    g.setColour(T().ruler);
    g.fillRect(ruler);
    const double pxPerSecond = area.getWidth() / viewSeconds_;
    double step = 0.001;
    for (double s : {0.001, 0.002, 0.005, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1.0, 2.0, 5.0, 10.0, 30.0, 60.0, 120.0, 300.0})
        if (s * pxPerSecond >= 70.0) {
            step = s;
            break;
        }
    g.setFont(T().font(T().smallFontSize));
    for (double s = std::floor(viewStart_ / step) * step; s <= viewStart_ + viewSeconds_; s += step) {
        const float x = secondsToX(s);
        if (x < area.getX()) continue;
        g.setColour(T().gridBeat);
        g.drawVerticalLine(juce::roundToInt(x), static_cast<float>(ruler.getY()), static_cast<float>(area.getBottom()));
        g.setColour(T().textDim);
        g.drawText(timeText(s, step), juce::roundToInt(x) + 3, ruler.getY(), 70, ruler.getHeight(),
                   juce::Justification::centredLeft);
    }

    // Waveform lanes.
    const auto& chans = clip_.audio->channels;
    const int lanes = std::clamp(static_cast<int>(chans.size()), 1, 2);
    const float laneH = static_cast<float>(area.getHeight()) / lanes;
    const double framesPerPixel = viewSeconds_ * sr / std::max(1, area.getWidth());
    const auto total = static_cast<int64_t>(clip_.audio->numFrames());
    const float playX0 = secondsToX(playA), playX1 = secondsToX(playB);
    for (int lane = 0; lane < lanes; ++lane) {
        const float top = static_cast<float>(area.getY()) + lane * laneH;
        const float mid = top + laneH * 0.5f;
        g.setColour(T().border);
        g.drawHorizontalLine(juce::roundToInt(mid), static_cast<float>(area.getX()), static_cast<float>(area.getRight()));
        // Lane 1 holds channel 1 and, for files with more, every channel after it.
        const size_t c0 = static_cast<size_t>(lane), c1 = lane == lanes - 1 ? chans.size() : c0 + 1;
        for (int px = area.getX(); px < area.getRight(); ++px) {
            const double s0 = xToSeconds(static_cast<float>(px)), s1 = xToSeconds(static_cast<float>(px + 1));
            auto f0 = static_cast<int64_t>(std::floor(s0 * sr)), f1 = static_cast<int64_t>(std::ceil(s1 * sr));
            f0 = std::clamp<int64_t>(f0, 0, total);
            f1 = std::clamp<int64_t>(f1, f0, total);
            if (f1 <= f0) continue;
            float lo = 0.0f, hi = 0.0f;
            for (size_t c = c0; c < c1; ++c) {
                if (framesPerPixel >= kSummaryBlock) {
                    const auto b0 = static_cast<size_t>(f0 / kSummaryBlock);
                    const auto b1 = std::min(summaryMin_[c].size(), static_cast<size_t>((f1 + kSummaryBlock - 1) / kSummaryBlock));
                    for (size_t b = b0; b < b1; ++b) {
                        lo = std::min(lo, summaryMin_[c][b]);
                        hi = std::max(hi, summaryMax_[c][b]);
                    }
                } else {
                    for (int64_t f = f0; f < f1; ++f) {
                        lo = std::min(lo, chans[c][static_cast<size_t>(f)]);
                        hi = std::max(hi, chans[c][static_cast<size_t>(f)]);
                    }
                }
            }
            const bool inPlay = px >= playX0 && px < playX1;
            g.setColour(inPlay ? T().waveform : T().waveform.withMultipliedAlpha(0.3f));
            const float y0 = mid - std::clamp(hi, -1.0f, 1.0f) * laneH * 0.48f;
            const float y1 = mid - std::clamp(lo, -1.0f, 1.0f) * laneH * 0.48f;
            g.drawVerticalLine(px, y0, std::max(y1, y0 + 1.0f));
        }
    }

    // Outside what the clip plays: dimmed.
    g.setColour(T().window.withAlpha(0.45f));
    if (playX0 > area.getX()) g.fillRect(juce::Rectangle<float>(static_cast<float>(area.getX()), static_cast<float>(area.getY()), playX0 - area.getX(), static_cast<float>(area.getHeight())));
    if (playX1 < area.getRight()) g.fillRect(juce::Rectangle<float>(playX1, static_cast<float>(area.getY()), area.getRight() - playX1, static_cast<float>(area.getHeight())));
    g.setColour(T().clipAudio);
    g.drawVerticalLine(juce::roundToInt(playX0), static_cast<float>(area.getY()), static_cast<float>(area.getBottom()));
    g.drawVerticalLine(juce::roundToInt(playX1), static_cast<float>(area.getY()), static_cast<float>(area.getBottom()));

    // Fades, as shaded corners at the played part's ends.
    g.setColour(T().clipAudio.withAlpha(0.35f));
    if (clip_.fadeIn > 0) {
        juce::Path p;
        p.startNewSubPath(playX0, static_cast<float>(area.getY()));
        p.lineTo(secondsToX(playA + clip_.fadeIn), static_cast<float>(area.getY()));
        p.lineTo(playX0, static_cast<float>(area.getBottom()));
        p.closeSubPath();
        g.fillPath(p);
    }
    if (clip_.fadeOut > 0) {
        juce::Path p;
        p.startNewSubPath(playX1, static_cast<float>(area.getY()));
        p.lineTo(secondsToX(playB - clip_.fadeOut), static_cast<float>(area.getY()));
        p.lineTo(playX1, static_cast<float>(area.getBottom()));
        p.closeSubPath();
        g.fillPath(p);
    }

    // Hits.
    if (showHits_) {
        g.setColour(T().accent);
        for (int64_t f : hits_) {
            const float x = secondsToX(static_cast<double>(f) / sr);
            if (x < area.getX() || x > area.getRight()) continue;
            g.drawVerticalLine(juce::roundToInt(x), static_cast<float>(area.getY()), static_cast<float>(area.getBottom()));
            juce::Path tri;
            tri.addTriangle(x - 4, static_cast<float>(area.getY()), x + 4, static_cast<float>(area.getY()), x, static_cast<float>(area.getY()) + 6);
            g.fillPath(tri);
        }
    }

    // Envelope: the line across the played part, then its points.
    const auto& env = dragging_ ? dragEnvelope_ : clip_.envelope;
    {
        g.setColour(T().envelope.withAlpha(0.25f));
        g.drawHorizontalLine(juce::roundToInt(gainToY(1.0f)), std::max(playX0, static_cast<float>(area.getX())),
                             std::min(playX1, static_cast<float>(area.getRight())));
        juce::Path line;
        std::vector<double> xs{playA};
        for (const auto& p : env)
            if (p.time > playA && p.time < playB) xs.push_back(p.time);
        xs.push_back(playB);
        size_t envCursor = 0;
        for (size_t i = 0; i < xs.size(); ++i) {
            const juce::Point<float> pt{secondsToX(xs[i]), gainToY(envelopeGain(env, xs[i], envCursor))};
            if (i == 0) line.startNewSubPath(pt);
            else line.lineTo(pt);
        }
        g.setColour(T().envelope);
        g.strokePath(line, juce::PathStrokeType(1.6f));
        for (size_t i = 0; i < env.size(); ++i) {
            const auto& p = env[i];
            const juce::Point<float> c{secondsToX(p.time), gainToY(p.gain)};
            g.setColour(static_cast<int>(i) == dragPoint_ ? T().selection : T().envelope);
            g.fillEllipse(juce::Rectangle<float>(kPointRadius * 2, kPointRadius * 2).withCentre(c));
        }
        if (dragging_ && dragPoint_ >= 0 && dragPoint_ < static_cast<int>(env.size())) {
            const auto& p = env[static_cast<size_t>(dragPoint_)];
            g.setColour(T().text);
            g.setFont(T().font(T().smallFontSize));
            g.drawText(dbText(p.gain) + "  " + juce::String(p.time, 3) + " s",
                       juce::roundToInt(secondsToX(p.time)) + 8, juce::roundToInt(gainToY(p.gain)) - 16, 140, 14,
                       juce::Justification::centredLeft);
        }
    }

    // Playhead.
    if (playheadSource_ >= 0) {
        const float x = secondsToX(playheadSource_);
        if (x >= area.getX() && x <= area.getRight()) {
            g.setColour(T().playhead);
            g.drawVerticalLine(juce::roundToInt(x), static_cast<float>(area.getY() - kRulerHeight), static_cast<float>(area.getBottom()));
        }
    }
}

// ------------------------------------------------------------ mouse and keys

void AudioEditor::mouseDown(const juce::MouseEvent& e) {
    if (!hasClip_ || !waveArea().expanded(0, 6).contains(e.getPosition())) return;
    grabKeyboardFocus();
    const int hit = pointAt(e.position);
    if (e.mods.isPopupMenu()) {
        // On an envelope point: remove it. Anywhere else: the clip's tools
        // (reverse, normalize, envelope, fades, tempo) at the mouse.
        if (hit >= 0) {
            auto env = clip_.envelope;
            env.erase(env.begin() + hit);
            commitEnvelope(std::move(env));
        } else {
            showTools(true);
        }
        return;
    }
    const double t = std::clamp(xToSeconds(e.position.x), 0.0, sourceSeconds());
    size_t envCursor = 0;
    const float lineY = gainToY(envelopeGain(clip_.envelope, t, envCursor));
    const auto [from, to] = playedFrames();
    const double sr = clip_.audio->sampleRate;
    const bool inPlayed = t >= static_cast<double>(from) / sr && t < static_cast<double>(to) / sr;
    inserted_ = false;
    if (hit >= 0) {
        dragEnvelope_ = clip_.envelope;
        dragPoint_ = hit;
    } else if (inPlayed && std::abs(e.position.y - lineY) <= 6.0f) {
        // On the line: a new point right here, ready to drag.
        dragEnvelope_ = clip_.envelope;
        GainPoint p{std::clamp(snapSource(t, e.mods.isAltDown()), 0.0, sourceSeconds()), yToGain(lineY)};
        const auto it = std::upper_bound(dragEnvelope_.begin(), dragEnvelope_.end(), p,
                                         [](const GainPoint& a, const GainPoint& b) { return a.time < b.time; });
        dragPoint_ = static_cast<int>(it - dragEnvelope_.begin());
        dragEnvelope_.insert(it, p);
        inserted_ = true;
    } else {
        dragPoint_ = -1;
        const double at = sourceToTimeline(snapSource(t, e.mods.isAltDown()));
        if (at >= 0) session_.locateSeconds(at);
        return;
    }
    dragging_ = true;
    editOpen_ = false;
    repaint();
}

void AudioEditor::mouseDrag(const juce::MouseEvent& e) {
    if (!dragging_ || dragPoint_ < 0 || dragPoint_ >= static_cast<int>(dragEnvelope_.size())) return;
    auto& p = dragEnvelope_[static_cast<size_t>(dragPoint_)];
    // Points keep their order: a point stops at its neighbours.
    const double lo = dragPoint_ > 0 ? dragEnvelope_[static_cast<size_t>(dragPoint_ - 1)].time : 0.0;
    const double hi = dragPoint_ + 1 < static_cast<int>(dragEnvelope_.size())
                          ? dragEnvelope_[static_cast<size_t>(dragPoint_ + 1)].time
                          : sourceSeconds();
    p.time = std::clamp(snapSource(xToSeconds(e.position.x), e.mods.isAltDown()), lo, hi);
    p.gain = yToGain(e.position.y);
    if (e.mods.isShiftDown()) p.gain = 1.0f;  // Shift snaps to unchanged
    if (!editOpen_) {
        session_.beginEdit("Clip envelope");  // the whole drag is one undo step
        editOpen_ = true;
    }
    commitEnvelope(dragEnvelope_);
    repaint();
}

void AudioEditor::mouseUp(const juce::MouseEvent&) {
    if (!dragging_) return;
    dragging_ = false;
    dragPoint_ = -1;
    if (editOpen_) session_.endEdit();
    else if (inserted_) commitEnvelope(dragEnvelope_);  // a click on the line adds a point
    editOpen_ = inserted_ = false;
    repaint();
}

void AudioEditor::mouseDoubleClick(const juce::MouseEvent& e) {
    if (!hasClip_ || !waveArea().contains(e.getPosition())) return;
    auto env = clip_.envelope;
    if (const int hit = pointAt(e.position); hit >= 0) {
        env.erase(env.begin() + hit);
    } else {
        env.push_back({std::clamp(snapSource(xToSeconds(e.position.x), e.mods.isAltDown()), 0.0, sourceSeconds()), yToGain(e.position.y)});
    }
    commitEnvelope(std::move(env));
}

void AudioEditor::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    if (e.mods.isCommandDown() || e.mods.isCtrlDown()) {
        zoom(w.deltaY > 0 ? 0.8 : 1.25, e.position.x);
        return;
    }
    const float d = std::abs(w.deltaX) > std::abs(w.deltaY) ? w.deltaX : w.deltaY;
    viewStart_ = std::clamp(viewStart_ - d * viewSeconds_ * 0.5, 0.0, std::max(0.0, sourceSeconds() - viewSeconds_ * 0.5));
    repaint();
}

bool AudioEditor::keyPressed(const juce::KeyPress& key) {
    const auto c = key.getTextCharacter();
    const float mid = static_cast<float>(waveArea().getCentreX());
    if (c == '+' || c == '=') zoom(1.0 / 1.6, mid);
    else if (c == '-') zoom(1.6, mid);
    else if (c == 'f' || c == 'F') fit();
    else return false;
    return true;
}

}  // namespace signalbox::app
