// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Audio to MIDI. Melody: the YIN pitch detector (de Cheveigne and Kawahara,
// 2002) on a mono copy brought down to about 11 kHz, one estimate every
// 10 ms, then frames of one pitch are joined into notes. Drums: the
// transient detector, then each hit is sorted by its share of low and high
// energy. Runs on the message thread, never with the audio.
#include "signalbox/AudioToMidi.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "signalbox/Transients.h"

namespace signalbox {

namespace {

constexpr double kPi = 3.14159265358979323846;

// Frames [from, to) as mono, low-passed and decimated by `factor`.
std::vector<float> monoDown(const AudioData& audio, int64_t from, int64_t to, int factor) {
    const size_t channels = audio.channels.size();
    const auto n = static_cast<size_t>(to - from);
    std::vector<float> out;
    out.reserve(n / static_cast<size_t>(factor) + 1);
    // Two one-pole low-passes at a third of the new rate, then the mean of each group.
    const double cutoff = audio.sampleRate / factor / 3.0;
    const float a = static_cast<float>(1.0 - std::exp(-2.0 * kPi * cutoff / audio.sampleRate));
    float l1 = 0.0f, l2 = 0.0f, sum = 0.0f;
    int k = 0;
    for (size_t i = 0; i < n; ++i) {
        float v = 0.0f;
        for (size_t c = 0; c < channels; ++c) v += audio.channels[c][static_cast<size_t>(from) + i];
        v /= static_cast<float>(std::max<size_t>(1, channels));
        if (factor > 1) {
            l1 += a * (v - l1);
            l2 += a * (l1 - l2);
            v = l2;
        }
        sum += v;
        if (++k == factor) {
            out.push_back(sum / static_cast<float>(factor));
            sum = 0.0f;
            k = 0;
        }
    }
    return out;
}

struct Frame {
    float midi = 0.0f;  // 0: no pitch
    float rms = 0.0f;
};

float median(std::vector<float> v) {
    if (v.empty()) return 0.0f;
    std::nth_element(v.begin(), v.begin() + static_cast<long>(v.size() / 2), v.end());
    return v[v.size() / 2];
}

}  // namespace

float pitchPeriod(const float* x, int window, int tauMin, int tauMax, std::vector<float>& d, float& unsure) {
    d.assign(static_cast<size_t>(tauMax) + 1, 0.0f);
    for (int tau = 1; tau <= tauMax; ++tau) {
        float s = 0.0f;
        for (int j = 0; j < window; ++j) {
            const float e = x[j] - x[j + tau];
            s += e * e;
        }
        d[static_cast<size_t>(tau)] = s;
    }
    // Cumulative mean normalised difference.
    float running = 0.0f;
    d[0] = 1.0f;
    for (int tau = 1; tau <= tauMax; ++tau) {
        running += d[static_cast<size_t>(tau)];
        d[static_cast<size_t>(tau)] = running > 0.0f ? d[static_cast<size_t>(tau)] * static_cast<float>(tau) / running : 1.0f;
    }
    int best = 0;
    for (int tau = tauMin; tau < tauMax; ++tau) {
        if (d[static_cast<size_t>(tau)] < 0.15f) {
            while (tau + 1 < tauMax && d[static_cast<size_t>(tau) + 1] < d[static_cast<size_t>(tau)]) ++tau;
            best = tau;
            break;
        }
    }
    if (best == 0) {
        best = tauMin;
        for (int tau = tauMin; tau < tauMax; ++tau)
            if (d[static_cast<size_t>(tau)] < d[static_cast<size_t>(best)]) best = tau;
    }
    unsure = d[static_cast<size_t>(best)];
    if (best <= tauMin || best + 1 >= tauMax) return static_cast<float>(best);
    // A parabola through the three points around the dip gives a finer period.
    const float a = d[static_cast<size_t>(best) - 1], b = d[static_cast<size_t>(best)], c = d[static_cast<size_t>(best) + 1];
    const float denom = a - 2.0f * b + c;
    const float shift = std::abs(denom) > 1e-9f ? 0.5f * (a - c) / denom : 0.0f;
    return static_cast<float>(best) + std::clamp(shift, -0.5f, 0.5f);
}

std::vector<HeardNote> detectMelody(const AudioData& audio, int64_t from, int64_t to, double sensitivity, bool glides) {
    std::vector<HeardNote> out;
    const auto total = static_cast<int64_t>(audio.numFrames());
    from = std::clamp<int64_t>(from, 0, total);
    to = std::clamp<int64_t>(to, from, total);
    if (audio.channels.empty() || audio.sampleRate < 8000.0 || to - from < static_cast<int64_t>(audio.sampleRate * 0.05)) return out;
    sensitivity = std::clamp(std::isfinite(sensitivity) ? sensitivity : 0.5, 0.0, 1.0);

    const int factor = std::max(1, static_cast<int>(std::lround(audio.sampleRate / 11025.0)));
    const double rate = audio.sampleRate / factor;
    const std::vector<float> x = monoDown(audio, from, to, factor);
    const int tauMax = static_cast<int>(rate / 40.0);
    const int tauMin = std::max(2, static_cast<int>(rate / 1500.0));
    const int window = tauMax;
    const int hop = std::max(1, static_cast<int>(rate / 100.0));
    if (static_cast<int>(x.size()) < window + tauMax + hop) return out;

    // An estimate every hop.
    std::vector<Frame> frames;
    std::vector<float> d;
    float loudest = 0.0f;
    const float unsureLimit = static_cast<float>(0.12 + 0.3 * sensitivity);
    for (int i = 0; i + window + tauMax <= static_cast<int>(x.size()); i += hop) {
        Frame f;
        double e = 0.0;
        for (int j = 0; j < window; ++j) e += static_cast<double>(x[static_cast<size_t>(i + j)]) * x[static_cast<size_t>(i + j)];
        f.rms = static_cast<float>(std::sqrt(e / window));
        loudest = std::max(loudest, f.rms);
        if (f.rms > 1e-5f) {
            float unsure = 1.0f;
            const float period = pitchPeriod(x.data() + i, window, tauMin, tauMax, d, unsure);
            if (unsure < unsureLimit && period > 0.0f)
                f.midi = static_cast<float>(69.0 + 12.0 * std::log2(rate / period / 440.0));
        }
        frames.push_back(f);
    }
    if (loudest <= 1e-5f) return out;
    // Quieter than this next to the loudest frame is silence or the tail of a note.
    const float floor = loudest * static_cast<float>(std::pow(10.0, -(20.0 + 28.0 * sensitivity) / 20.0));
    for (auto& f : frames)
        if (f.rms < floor || f.midi < 20.0f || f.midi > 110.0f) f.midi = 0.0f;
    // Single-frame slips (an octave jump, a dropout) take their neighbours' value.
    for (size_t i = 1; i + 1 < frames.size(); ++i) {
        const float a = frames[i - 1].midi, b = frames[i].midi, c = frames[i + 1].midi;
        if (a > 0.0f && c > 0.0f && std::abs(a - c) < 0.5f && (b == 0.0f || std::abs(b - a) > 0.8f)) frames[i].midi = 0.5f * (a + c);
    }

    // Frames into notes.
    const int minFrames = 6;  // 60 ms
    struct Open {
        size_t first = 0, last = 0;
        std::vector<float> pitches;
        float peak = 0.0f;
        float dip = 0.0f;  // the quietest frame since the last peak
    };
    struct Done {
        size_t first, last;
        int pitch;
        float peak;
    };
    std::vector<Done> done;
    Open open;
    bool has = false;
    auto close = [&] {
        if (has && static_cast<int>(open.last - open.first + 1) >= minFrames)
            done.push_back({open.first, open.last, static_cast<int>(std::lround(median(open.pitches))), open.peak});
        has = false;
    };
    int gap = 0;
    for (size_t i = 0; i < frames.size(); ++i) {
        const Frame& f = frames[i];
        if (f.midi == 0.0f) {
            if (has && ++gap > 3) close();
            continue;
        }
        gap = 0;
        if (has) {
            const float centre = median(open.pitches);
            // Another pitch: only when the next frame agrees, so a slide's
            // one odd frame does not cut the note.
            bool moved = std::abs(f.midi - centre) > 0.7f && i + 1 < frames.size() && frames[i + 1].midi > 0.0f &&
                         std::abs(frames[i + 1].midi - f.midi) < 0.7f;
            if (moved) {
                // Vibrato swings away and comes back: over the next fifth of a second (a whole swing of a
                // slow vibrato) the pitch has to sit somewhere else, or this is still the same note.
                std::vector<float> ahead;
                for (size_t j = i; j < frames.size() && j < i + 20 && frames[j].midi > 0.0f; ++j) ahead.push_back(frames[j].midi);
                moved = std::abs(median(ahead) - centre) > 0.6f;
            }
            // The same pitch struck again: the level fell and jumps back up.
            const bool struck = static_cast<int>(i - open.first) >= minFrames && open.dip < open.peak * 0.5f && f.rms > open.dip * 2.2f &&
                                f.rms > open.peak * 0.5f;
            if (moved || struck) close();
        }
        if (!has) {
            open = {};
            open.first = i;
            open.dip = f.rms;
            has = true;
        }
        open.last = i;
        open.pitches.push_back(f.midi);
        if (f.rms >= open.peak) {
            open.peak = f.rms;
            open.dip = f.rms;
        } else {
            open.dip = std::min(open.dip, f.rms);
        }
    }
    close();

    if (glides) {
        // A slide between two notes: the pitch leaves the first and takes at least 50 ms to arrive at the
        // second, sounding all the way. A step from one note to the next gets there in a frame or two.
        std::vector<Done> joined;
        size_t longest = 0;  // frames of the stretch the joined note takes its pitch from
        for (const auto& b : done) {
            bool slide = false;
            if (!joined.empty()) {
                const Done& a = joined.back();
                size_t leave = a.last, arrive = b.first;
                while (leave > a.first && std::abs(frames[leave].midi - static_cast<float>(a.pitch)) > 0.35f) --leave;
                while (arrive < b.last && std::abs(frames[arrive].midi - static_cast<float>(b.pitch)) > 0.35f) ++arrive;
                slide = arrive > leave && arrive - leave - 1 >= 5 && std::abs(a.pitch - b.pitch) <= 12 && a.pitch != b.pitch;
                for (size_t i = leave; slide && i <= arrive; ++i)
                    if (frames[i].midi == 0.0f) slide = false;
            }
            if (!slide) {
                joined.push_back(b);
                longest = b.last - b.first + 1;
                continue;
            }
            Done& a = joined.back();
            const size_t mine = b.last - b.first + 1;
            if (mine > longest) {
                longest = mine;
                a.pitch = b.pitch;
            }
            a.last = b.last;
            a.peak = std::max(a.peak, b.peak);
        }
        done = std::move(joined);
    }

    float top = 0.0f;
    for (const auto& n : done) top = std::max(top, n.peak);
    for (const auto& n : done) {
        HeardNote h;
        h.start = from + static_cast<int64_t>(n.first) * hop * factor;
        // A frame's estimate covers the window after it; the note ends about half a window past its last frame.
        h.end = std::min<int64_t>(to, from + (static_cast<int64_t>(n.last) * hop + window / 2) * factor);
        if (!out.empty()) out.back().end = std::min(out.back().end, h.start);
        h.pitch = std::clamp(n.pitch, 0, 127);
        h.velocity = std::clamp(std::sqrt(n.peak / std::max(top, 1e-9f)), 0.1f, 1.0f);
        // The pitch inside the note, against the note it was rounded to: each frame smoothed with its
        // neighbours, then only the points where it has moved a twentieth of a semitone since the last one.
        std::vector<std::pair<size_t, float>> curve;
        for (size_t i = n.first; i <= n.last; ++i)
            if (frames[i].midi > 0.0f) curve.emplace_back(i, frames[i].midi - static_cast<float>(n.pitch));
        // The first and last frames of a note listen partly to what is outside it: left out when there is enough without them.
        if (curve.size() > 12) curve = {curve.begin() + 2, curve.end() - 3};
        float widest = 0.0f;
        for (size_t i = 0; i < curve.size(); ++i) {
            const float a = curve[i > 0 ? i - 1 : i].second, b = curve[i].second, c = curve[i + 1 < curve.size() ? i + 1 : i].second;
            const float smooth = std::clamp(std::max(std::min(a, b), std::min(std::max(a, b), c)), -12.0f, 12.0f);  // the middle of three
            widest = std::max(widest, std::abs(smooth));
            const int64_t frame = std::clamp<int64_t>(from + (static_cast<int64_t>(curve[i].first) * hop + window / 2) * factor, h.start, to);
            if (h.bend.empty() || std::abs(smooth - h.bend.back().semitones) >= 0.05f || i + 1 == curve.size()) {
                if (!h.bend.empty() && h.bend.back().frame >= frame) continue;
                h.bend.push_back({h.bend.empty() ? h.start : frame, smooth});
            }
        }
        if (widest < 0.1f) h.bend.clear();
        if (h.bend.size() > 256) {
            // Very long notes: every other point until it fits.
            while (h.bend.size() > 256) {
                std::vector<HeardNote::Bend> half;
                for (size_t i = 0; i < h.bend.size(); i += 2) half.push_back(h.bend[i]);
                h.bend = std::move(half);
            }
        }
        if (h.end > h.start) out.push_back(h);
    }
    return out;
}

std::vector<HeardNote> detectDrumHits(const AudioData& audio, int64_t from, int64_t to, double sensitivity) {
    std::vector<HeardNote> out;
    const auto total = static_cast<int64_t>(audio.numFrames());
    from = std::clamp<int64_t>(from, 0, total);
    to = std::clamp<int64_t>(to, from, total);
    if (audio.channels.empty() || audio.sampleRate < 8000.0 || to <= from) return out;
    const auto hits = detectTransients(audio, from, to, sensitivity);
    const size_t channels = audio.channels.size();
    const auto span = static_cast<int64_t>(audio.sampleRate * 0.06);
    const float lowA = static_cast<float>(1.0 - std::exp(-2.0 * kPi * 150.0 / audio.sampleRate));
    const float highA = static_cast<float>(1.0 - std::exp(-2.0 * kPi * std::min(6000.0, audio.sampleRate * 0.4) / audio.sampleRate));
    // For telling toms: a pitch estimate over 23 ms, periods from 420 Hz down to 60 Hz.
    const int factor = std::max(1, static_cast<int>(std::lround(audio.sampleRate / 11025.0)));
    const double rate = audio.sampleRate / factor;
    const int tauMax = static_cast<int>(rate / 60.0);
    const int tauMin = std::max(2, static_cast<int>(rate / 420.0));
    const int window = static_cast<int>(rate * 0.023);
    std::vector<float> scratch;
    const float midA = static_cast<float>(1.0 - std::exp(-2.0 * kPi * 1000.0 / audio.sampleRate));
    float top = 0.0f;
    for (size_t h = 0; h < hits.size(); ++h) {
        const int64_t start = hits[h];
        const int64_t end = std::min({to, start + span, h + 1 < hits.size() ? hits[h + 1] : to});
        if (end - start < 16) continue;
        double all = 0.0, low = 0.0, high = 0.0, rattle = 0.0;  // rattle: what is above 1 kHz
        float l1 = 0.0f, l2 = 0.0f, h1 = 0.0f, h2 = 0.0f, m1 = 0.0f, m2 = 0.0f, peak = 0.0f;
        for (int64_t i = start; i < end; ++i) {
            float v = 0.0f;
            for (size_t c = 0; c < channels; ++c) v += audio.channels[c][static_cast<size_t>(i)];
            v /= static_cast<float>(channels);
            l1 += lowA * (v - l1);
            l2 += lowA * (l1 - l2);
            h1 += highA * (v - h1);
            h2 += highA * (h1 - h2);
            const float hi = v - h2;
            m1 += midA * (v - m1);  // two high-passes in a row
            const float once = v - m1;
            m2 += midA * (once - m2);
            rattle += static_cast<double>(once - m2) * (once - m2);
            all += static_cast<double>(v) * v;
            low += static_cast<double>(l2) * l2;
            high += static_cast<double>(hi) * hi;
            peak = std::max(peak, std::abs(v));
        }
        if (all <= 1e-12) continue;
        HeardNote n;
        n.start = start;
        n.end = end;
        n.pitch = low / all > 0.35 ? 36 : high / all > 0.5 ? 42 : 38;
        // A tom rings at a pitch: a clear tone from 75 Hz up, a little after the stick lands, with little
        // above 1 kHz. A kick has dropped below that pitch by then, and a snare has its rattle on top of
        // whatever its shell rings at. Too short a hit to tell stays what its energy said.
        if (n.pitch != 42 && rattle / all < 0.03) {
            const int64_t listenFrom = start + static_cast<int64_t>(audio.sampleRate * 0.012);
            const std::vector<float> x = monoDown(audio, listenFrom, std::min<int64_t>(to, listenFrom + static_cast<int64_t>(audio.sampleRate * 0.05)), factor);
            if (h + 1 >= hits.size() || hits[h + 1] - start >= static_cast<int64_t>(audio.sampleRate * 0.062)) {
                if (static_cast<int>(x.size()) >= window + tauMax) {
                    float unsure = 1.0f;
                    const float period = pitchPeriod(x.data(), window, tauMin, tauMax, scratch, unsure);
                    const double f = period > 0.0f ? rate / period : 0.0;
                    if (unsure < 0.2f && f >= 75.0 && f <= 420.0) n.pitch = f < 115.0 ? 45 : f < 185.0 ? 47 : 50;  // low, mid, high tom
                }
            }
        }
        // A bright hit that goes on ringing is an open hat, and one that rings for half a second a cymbal.
        // How much of what is above 6 kHz is left a tenth of a second on, and half a second on, against
        // its first 30 ms; only told when the next hit leaves room to listen.
        if (n.pitch == 42) {
            const int64_t next = h + 1 < hits.size() ? hits[h + 1] : to;
            auto bright = [&](double fromSeconds, double toSeconds) {
                const int64_t a0 = start + static_cast<int64_t>(fromSeconds * audio.sampleRate);
                const int64_t a1 = std::min(to, start + static_cast<int64_t>(toSeconds * audio.sampleRate));
                // The filter settles over the 5 ms before.
                float f1 = 0.0f, f2 = 0.0f;
                double sum = 0.0;
                for (int64_t i = std::max<int64_t>(from, a0 - static_cast<int64_t>(0.005 * audio.sampleRate)); i < a1; ++i) {
                    float v = 0.0f;
                    for (size_t c = 0; c < channels; ++c) v += audio.channels[c][static_cast<size_t>(i)];
                    v /= static_cast<float>(channels);
                    f1 += highA * (v - f1);
                    f2 += highA * (f1 - f2);
                    if (i >= a0) sum += static_cast<double>(v - f2) * (v - f2);
                }
                return a1 > a0 ? sum / static_cast<double>(a1 - a0) : 0.0;
            };
            const double head = bright(0.0, 0.03);
            if (head > 1e-12 && next - start >= static_cast<int64_t>(0.2 * audio.sampleRate) &&
                bright(0.10, 0.18) / head > 0.02) {
                n.pitch = 46;
                n.end = std::min(next, start + static_cast<int64_t>(0.2 * audio.sampleRate));
                if (next - start >= static_cast<int64_t>(0.62 * audio.sampleRate) && bright(0.45, 0.6) / head > 0.01) {
                    n.pitch = 49;
                    n.end = std::min(next, start + static_cast<int64_t>(0.6 * audio.sampleRate));
                }
            }
        }
        n.velocity = peak;
        top = std::max(top, peak);
        out.push_back(n);
    }
    for (auto& n : out) n.velocity = std::clamp(std::sqrt(n.velocity / std::max(top, 1e-9f)), 0.1f, 1.0f);
    return out;
}

}  // namespace signalbox
