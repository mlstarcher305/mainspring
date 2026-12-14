// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// What a sample is, from its name and its sound: tempo, key, loop or
// one-shot, and a category. Everything here is a pure function.
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <numeric>
#include <regex>

#include "signalbox/SampleLibrary.h"
#include "signalbox/Transients.h"

namespace signalbox {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr const char* kNoteNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

std::string lower(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// Splits on anything but letters, digits, '#' and the flat sign's bytes.
std::vector<std::string> splitWords(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    for (char ch : s) {
        const auto u = static_cast<unsigned char>(ch);
        if (std::isalnum(u) || ch == '#' || u >= 0x80) {
            cur += ch;
        } else if (!cur.empty()) {
            out.push_back(cur);
            cur.clear();
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

// Lower-case words, also split where letters meet digits ("kick01" -> kick, 01).
std::vector<std::string> fineWords(const std::string& s) {
    std::vector<std::string> out;
    for (const auto& w : splitWords(lower(s))) {
        std::string cur;
        for (size_t i = 0; i < w.size(); ++i) {
            const bool digit = std::isdigit(static_cast<unsigned char>(w[i])) != 0;
            if (!cur.empty() && digit != (std::isdigit(static_cast<unsigned char>(cur.back())) != 0)) {
                out.push_back(cur);
                cur.clear();
            }
            cur += w[i];
        }
        if (!cur.empty()) out.push_back(cur);
    }
    return out;
}

struct CategoryWords {
    const char* category;
    std::vector<const char*> words;
};

// First match wins, so the specific sounds come before the general ones.
const std::vector<CategoryWords>& categoryTable() {
    static const std::vector<CategoryWords> table = {
        {"kick", {"kick", "kicks", "kik", "bd", "bassdrum"}},
        {"snare", {"snare", "snares", "snr", "sd", "rimshot"}},
        {"clap", {"clap", "claps", "clp", "snap", "snaps"}},
        {"hihat", {"hat", "hats", "hihat", "hihats", "hh", "oh", "ch", "openhat", "closedhat"}},
        {"cymbal", {"cymbal", "cymbals", "crash", "ride", "splash", "china"}},
        {"tom", {"tom", "toms", "floortom"}},
        {"percussion",
         {"perc", "percs", "percussion", "shaker", "shakers", "tamb", "tambourine", "conga", "congas", "bongo",
          "bongos", "rim", "cowbell", "clave", "claves", "woodblock", "triangle", "cabasa", "guiro", "timbale"}},
        {"drums", {"drum", "drums", "break", "breaks", "breakbeat", "beat", "beats", "groove", "grooves", "top",
                   "tops", "kit", "fill", "fills"}},
        {"bass", {"bass", "basses", "808", "sub", "subbass", "reese"}},
        {"vocal", {"vox", "vocal", "vocals", "voice", "voices", "acapella", "chant", "chants", "choir", "adlib",
                   "spoken", "phrase"}},
        {"fx", {"fx", "sfx", "riser", "risers", "sweep", "sweeps", "impact", "impacts", "whoosh", "noise",
                "downlifter", "uplifter", "transition", "foley", "glitch", "reverse", "hit"}},
        {"pad", {"pad", "pads", "atmos", "atmosphere", "ambient", "ambience", "drone", "drones", "texture",
                 "textures", "soundscape"}},
        {"guitar", {"guitar", "guitars", "gtr", "acoustic", "strum"}},
        {"keys", {"piano", "keys", "rhodes", "organ", "epiano", "wurli", "clav", "keyboard"}},
        {"strings", {"string", "strings", "violin", "cello", "viola", "orchestra", "orchestral"}},
        {"brass", {"brass", "horn", "horns", "trumpet", "sax", "trombone", "flute", "woodwind"}},
        {"synth", {"synth", "synths", "lead", "leads", "pluck", "plucks", "arp", "arps", "chord", "chords", "stab",
                   "stabs", "melody", "melodies", "seq"}},
    };
    return table;
}

std::string categoryOf(const std::vector<std::string>& words) {
    for (const auto& row : categoryTable())
        for (const auto* w : row.words)
            if (std::find(words.begin(), words.end(), w) != words.end()) return row.category;
    return {};
}

bool isDrumHit(const std::string& category) {
    static const std::set<std::string> hits = {"kick", "snare", "clap", "hihat", "cymbal", "tom", "percussion"};
    return hits.count(category) > 0;
}

bool isUntuned(const std::string& category) {
    return isDrumHit(category) || category == "drums" || category == "fx";
}

std::vector<float> monoOf(const AudioData& audio, int64_t frames) {
    std::vector<float> m(static_cast<size_t>(frames), 0.0f);
    if (audio.channels.empty()) return m;
    const float scale = 1.0f / static_cast<float>(audio.channels.size());
    for (const auto& ch : audio.channels)
        for (int64_t i = 0; i < frames; ++i) m[static_cast<size_t>(i)] += ch[static_cast<size_t>(i)] * scale;
    return m;
}

int64_t framesFor(const AudioData& audio, double maxSeconds) {
    const auto total = static_cast<int64_t>(audio.numFrames());
    if (maxSeconds <= 0.0) return total;
    return std::min(total, static_cast<int64_t>(maxSeconds * audio.sampleRate));
}

// Onset strength in 10 ms hops: how much louder each hop is than the last.
struct OnsetCurve {
    std::vector<double> values;
    double hopsPerSecond = 100.0;
};

OnsetCurve onsetCurve(const AudioData& audio, double maxSeconds) {
    OnsetCurve c;
    const int64_t frames = framesFor(audio, maxSeconds);
    if (frames < 2 || audio.sampleRate <= 0) return c;
    const auto hop = std::max<int64_t>(32, static_cast<int64_t>(std::lround(audio.sampleRate / 100.0)));
    c.hopsPerSecond = audio.sampleRate / static_cast<double>(hop);
    const auto mono = monoOf(audio, frames);
    // A gentle high-pass (first difference) so sustained bass does not hide
    // the hits, then amplitude per hop.
    double prevLevel = 0.0;
    float prev = 0.0f;
    for (int64_t a = 0; a + hop <= frames; a += hop) {
        double sum = 0.0;
        for (int64_t i = a; i < a + hop; ++i) {
            const float v = mono[static_cast<size_t>(i)];
            const double d = v - prev;
            prev = v;
            sum += d * d + 0.25 * v * v;
        }
        const double level = std::sqrt(sum / static_cast<double>(hop));
        c.values.push_back(std::max(0.0, level - prevLevel));
        prevLevel = level;
    }
    return c;
}

// How alike the onset curve is to itself `lag` hops later (fractional lags
// interpolate), normalised so a perfect repeat is near 1.
double periodicity(const std::vector<double>& x, double lag) {
    if (lag < 1.0 || x.size() < static_cast<size_t>(lag) + 4) return 0.0;
    const double mean = std::accumulate(x.begin(), x.end(), 0.0) / static_cast<double>(x.size());
    double energy = 0.0;
    for (double v : x) energy += (v - mean) * (v - mean);
    if (energy <= 1e-12) return 0.0;
    auto at = [&](double lagHops) {
        const auto l0 = static_cast<size_t>(lagHops);
        const double f = lagHops - static_cast<double>(l0);
        double s = 0.0;
        for (size_t i = 0; i + l0 + 1 < x.size(); ++i) {
            const double later = (x[i + l0] - mean) * (1.0 - f) + (x[i + l0 + 1] - mean) * f;
            s += (x[i] - mean) * later;
        }
        return s / energy;
    };
    return at(lag);
}

double bpmScore(const OnsetCurve& c, double bpm) {
    const double lag = c.hopsPerSecond * 60.0 / bpm;
    // A beat repeats at one and two beats; eighths add a little.
    return periodicity(c.values, lag) + 0.5 * periodicity(c.values, 2.0 * lag) +
           0.25 * periodicity(c.values, lag / 2.0);
}

// Accents every other beat make half the tempo look strongest; the beat is
// the fastest pulse that repeats nearly as well.
double preferFaster(const OnsetCurve& c, double bpm, double limit) {
    while (bpm * 2.0 <= limit + 1e-9) {
        const double slow = periodicity(c.values, c.hopsPerSecond * 60.0 / bpm);
        const double fast = periodicity(c.values, c.hopsPerSecond * 60.0 / (bpm * 2.0));
        if (slow <= 0.0 || fast < 0.6 * slow) break;
        bpm *= 2.0;
    }
    return bpm;
}

double tidyBpm(double bpm) {
    const double r = std::round(bpm);
    if (std::abs(bpm - r) < 0.06) return r;
    return std::round(bpm * 100.0) / 100.0;
}

// Pitch-class energy with a Goertzel filter per note from C2 to B6.
std::array<double, 12> chroma(const AudioData& audio, double maxSeconds) {
    std::array<double, 12> pcs{};
    const int64_t frames = framesFor(audio, maxSeconds);
    if (frames < 256 || audio.sampleRate <= 0) return pcs;
    const auto mono = monoOf(audio, frames);
    // Down to about 11 kHz by averaging; plenty for notes up to B6.
    const int decim = std::max(1, static_cast<int>(std::lround(audio.sampleRate / 11025.0)));
    const double rate = audio.sampleRate / decim;
    std::vector<float> x;
    x.reserve(mono.size() / static_cast<size_t>(decim) + 1);
    for (size_t i = 0; i + static_cast<size_t>(decim) <= mono.size(); i += static_cast<size_t>(decim)) {
        float s = 0.0f;
        for (int k = 0; k < decim; ++k) s += mono[i + static_cast<size_t>(k)];
        x.push_back(s / static_cast<float>(decim));
    }
    const size_t n = 4096;
    std::vector<float> window(n);
    for (size_t i = 0; i < n; ++i)
        window[i] = static_cast<float>(0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / (n - 1)));
    std::vector<float> frame(n);
    for (size_t start = 0; start + n <= x.size() || (start == 0 && x.size() >= n / 4); start += n / 2) {
        const size_t len = std::min(n, x.size() - start);
        for (size_t i = 0; i < n; ++i) frame[i] = i < len ? x[start + i] * window[i] : 0.0f;
        std::array<double, 12> f{};
        double total = 0.0;
        for (int note = 36; note < 96; ++note) {
            const double hz = 440.0 * std::pow(2.0, (note - 69) / 12.0);
            const double w = 2.0 * kPi * hz / rate;
            const double coeff = 2.0 * std::cos(w);
            double s1 = 0.0, s2 = 0.0;
            for (size_t i = 0; i < n; ++i) {
                const double s0 = frame[i] + coeff * s1 - s2;
                s2 = s1;
                s1 = s0;
            }
            const double power = s1 * s1 + s2 * s2 - coeff * s1 * s2;
            const double mag = std::sqrt(std::max(0.0, power));
            f[static_cast<size_t>(note % 12)] += mag;
            total += mag;
        }
        if (total > 1e-6)
            for (int k = 0; k < 12; ++k) pcs[static_cast<size_t>(k)] += f[static_cast<size_t>(k)] / total;
        if (start + n > x.size()) break;
    }
    return pcs;
}

double correlate(const std::array<double, 12>& a, const double* profile, int shift) {
    double ma = 0.0, mb = 0.0;
    for (int i = 0; i < 12; ++i) {
        ma += a[static_cast<size_t>(i)];
        mb += profile[i];
    }
    ma /= 12.0;
    mb /= 12.0;
    double num = 0.0, da = 0.0, db = 0.0;
    for (int i = 0; i < 12; ++i) {
        const double x = a[static_cast<size_t>((i + shift) % 12)] - ma;
        const double y = profile[i] - mb;
        num += x * y;
        da += x * x;
        db += y * y;
    }
    return da > 0 && db > 0 ? num / std::sqrt(da * db) : 0.0;
}

}  // namespace

std::string normaliseKey(const std::string& text) {
    std::string t;
    for (char ch : text)
        if (!std::isspace(static_cast<unsigned char>(ch)) && ch != '_' && ch != '-') t += ch;
    if (t.empty()) return {};
    const char letter = static_cast<char>(std::toupper(static_cast<unsigned char>(t[0])));
    static const std::string letters = "CDEFGAB";
    static const int semis[7] = {0, 2, 4, 5, 7, 9, 11};
    const auto li = letters.find(letter);
    if (li == std::string::npos) return {};
    int pc = semis[li];
    std::string rest = t.substr(1);
    auto eat = [&](const std::string& prefix) {
        if (lower(rest.substr(0, prefix.size())) != prefix) return false;
        rest = rest.substr(prefix.size());
        return true;
    };
    if (eat("#") || eat("sharp") || eat("\xE2\x99\xAF")) pc += 1;
    else if (eat("\xE2\x99\xAD") || eat("flat")) pc += 11;
    else if (!rest.empty() && rest[0] == 'b' && (rest.size() == 1 || lower(rest.substr(1, 1)) == "m"))
        rest = rest.substr(1), pc += 11;
    pc %= 12;
    bool minor = false;
    if (rest.empty() || rest == "M" || lower(rest) == "maj" || lower(rest) == "major") minor = false;
    else if (rest == "m" || lower(rest) == "min" || lower(rest) == "minor" || lower(rest) == "mi") minor = true;
    else return {};
    return std::string(kNoteNames[pc]) + (minor ? "m" : "");
}

NameHints readNameHints(const std::string& fileName, const std::string& folders) {
    NameHints h;
    const std::string lowName = lower(fileName);

    // Tempo: "124bpm", "124 BPM", "bpm_124", "124.5bpm".
    static const std::regex bpmAfter(R"((\d{2,3}(?:\.\d+)?)\s*[-_ ]?\s*bpm)");
    static const std::regex bpmBefore(R"(bpm\s*[-_ ]?\s*(\d{2,3}(?:\.\d+)?))");
    std::smatch m;
    if (std::regex_search(lowName, m, bpmAfter) || std::regex_search(lowName, m, bpmBefore)) {
        const double v = std::stod(m[1].str());
        if (v >= 40.0 && v <= 300.0) h.bpm = v;
    }

    const auto words = fineWords(fileName);
    auto has = [&](const char* w) { return std::find(words.begin(), words.end(), w) != words.end(); };
    if (has("loop") || has("loops") || has("lp")) h.type = "loop";
    else if (has("oneshot") || (has("one") && has("shot")) || has("shot") || has("shots") || has("hit"))
        h.type = "one-shot";

    // A bare number in a loop's name is usually its tempo ("Funk Loop 96").
    if (h.bpm == 0.0 && h.type == "loop") {
        for (const auto& w : words) {
            if (w.size() < 2 || w.size() > 3 || !std::all_of(w.begin(), w.end(), ::isdigit)) continue;
            const int v = std::stoi(w);
            if (v >= 60 && v <= 200) {
                h.bpm = v;
                break;
            }
        }
    }

    // Key: a word that spells one, or a note followed by major/minor.
    const auto raw = splitWords(fileName);
    for (size_t i = 0; i < raw.size() && h.key.empty(); ++i) {
        std::string w = raw[i];
        if (i + 1 < raw.size()) {
            const auto next = lower(raw[i + 1]);
            if (next == "major" || next == "minor" || next == "maj" || next == "min") {
                if (auto k = normaliseKey(w + next); !k.empty()) {
                    h.key = k;
                    break;
                }
            }
        }
        // Lower-case single letters ("a", "e") are words, not keys; so are
        // bare letters early in a name ("A Kick"). Accept a bare note only
        // later in the name of a loop or a tempo-marked file.
        const bool bare = w.size() <= 2 && (w.size() == 1 || w[1] == '#' || w[1] == 'b');
        if (bare) {
            if (!std::isupper(static_cast<unsigned char>(w[0])) || i == 0 || (h.type != "loop" && h.bpm == 0.0))
                continue;
        } else if (!std::isupper(static_cast<unsigned char>(w[0]))) {
            // "amin", "cmaj" are fine; anything else in lower case is a word.
            const auto lw = lower(w);
            if (lw.find("min") == std::string::npos && lw.find("maj") == std::string::npos) continue;
        }
        if (w.size() > 8) continue;
        h.key = normaliseKey(w);
    }

    // A name with a key and a bare number that could be a tempo is a pitched
    // loop ("LK_90_keys_Am", "guitar_70_Dbm"): sample packs often leave the
    // word "loop" to the folder.
    if (h.bpm == 0.0 && !h.key.empty() && h.type != "one-shot") {
        for (const auto& w : words) {
            if (w.size() < 2 || w.size() > 3 || !std::all_of(w.begin(), w.end(), ::isdigit)) continue;
            const int v = std::stoi(w);
            if (v >= 60 && v <= 200) {
                h.bpm = v;
                if (h.type.empty()) h.type = "loop";
                break;
            }
        }
    }

    h.category = categoryOf(words);
    if (h.category.empty() && !folders.empty()) {
        // Nearest folder first: "Drums/Kicks" is about kicks.
        std::vector<std::string> parts;
        std::string cur;
        for (char ch : folders) {
            if (ch == '/' || ch == '\\') {
                if (!cur.empty()) parts.push_back(cur);
                cur.clear();
            } else {
                cur += ch;
            }
        }
        if (!cur.empty()) parts.push_back(cur);
        for (auto it = parts.rbegin(); it != parts.rend() && h.category.empty(); ++it) h.category = categoryOf(fineWords(*it));
        if (h.type.empty()) {
            for (const auto& p : parts) {
                const auto fw = fineWords(p);
                if (std::find(fw.begin(), fw.end(), "loops") != fw.end() || std::find(fw.begin(), fw.end(), "loop") != fw.end())
                    h.type = "loop";
                else if (std::find(fw.begin(), fw.end(), "oneshots") != fw.end() ||
                         std::find(fw.begin(), fw.end(), "shots") != fw.end())
                    h.type = "one-shot";
            }
        }
    }
    return h;
}

double detectLoopBpm(const AudioData& audio, double maxSeconds) {
    const auto c = onsetCurve(audio, maxSeconds);
    if (c.values.size() < 50) return 0.0;  // under half a second
    const double seconds = audio.sampleRate > 0 ? static_cast<double>(audio.numFrames()) / audio.sampleRate : 0.0;
    const bool whole = maxSeconds <= 0.0 || seconds <= maxSeconds;

    // A trimmed loop holds a whole number of beats, so its length gives a few
    // exact candidates; the onsets pick between them.
    double best = 0.0, bestScore = -1.0;
    if (whole) {
        for (int beats : {1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64, 96, 128}) {
            const double bpm = 60.0 * beats / seconds;
            if (bpm < 60.0 || bpm > 200.0) continue;
            double score = bpmScore(c, bpm);
            if (beats % 4 == 0) score += 0.1;
            if (bpm >= 85.0 && bpm <= 150.0) score += 0.05;
            if (score > bestScore) {
                bestScore = score;
                best = bpm;
            }
        }
        if (best > 0.0 && bestScore > 0.25) return tidyBpm(preferFaster(c, best, 200.0));
    }

    // Otherwise the strongest periodicity between 60 and 200 BPM, folded
    // into the usual 70..180.
    best = 0.0;
    bestScore = -1.0;
    for (double bpm = 60.0; bpm <= 200.0; bpm += 0.5) {
        const double score = bpmScore(c, bpm);
        if (score > bestScore) {
            bestScore = score;
            best = bpm;
        }
    }
    if (bestScore < 0.35) return 0.0;
    best = preferFaster(c, best, 180.0);
    while (best < 70.0) best *= 2.0;
    while (best >= 180.0) best /= 2.0;
    return tidyBpm(best);
}

std::string detectKey(const AudioData& audio, double maxSeconds) {
    static const double major[12] = {6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88};
    static const double minor[12] = {6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17};
    const auto pcs = chroma(audio, maxSeconds);
    if (std::accumulate(pcs.begin(), pcs.end(), 0.0) <= 0.0) return {};
    double best = -2.0, second = -2.0;
    std::string key;
    for (int tonic = 0; tonic < 12; ++tonic) {
        for (int mode = 0; mode < 2; ++mode) {
            const double r = correlate(pcs, mode == 0 ? major : minor, tonic);
            if (r > best) {
                second = best;
                best = r;
                key = std::string(kNoteNames[tonic]) + (mode == 1 ? "m" : "");
            } else if (r > second) {
                second = r;
            }
        }
    }
    // Only a clear winner: noise and drums correlate weakly with everything.
    return best >= 0.6 ? key : std::string();
}

SampleAnalysis analyseSample(const AudioData& audio, const std::string& fileName, const std::string& folders,
                             double maxSeconds) {
    SampleAnalysis a;
    const auto hints = readNameHints(fileName, folders);
    a.category = hints.category;
    a.sampleRate = audio.sampleRate;
    a.channels = static_cast<int>(audio.channels.size());
    const auto total = static_cast<int64_t>(audio.numFrames());
    a.seconds = audio.sampleRate > 0 ? static_cast<double>(total) / audio.sampleRate : 0.0;

    // Peak and the waveform overview over the whole file.
    a.overview.assign(SampleAnalysis::kOverviewPoints, 0);
    for (int p = 0; p < SampleAnalysis::kOverviewPoints && total > 0; ++p) {
        const int64_t s0 = total * p / SampleAnalysis::kOverviewPoints;
        const int64_t s1 = std::max(s0 + 1, total * (p + 1) / SampleAnalysis::kOverviewPoints);
        float m = 0.0f;
        for (const auto& ch : audio.channels)
            for (int64_t i = s0; i < s1 && i < total; ++i) m = std::max(m, std::abs(ch[static_cast<size_t>(i)]));
        a.peak = std::max(a.peak, m);
        a.overview[static_cast<size_t>(p)] = static_cast<uint8_t>(std::lround(std::clamp(m, 0.0f, 1.0f) * 255.0f));
    }

    const int64_t frames = framesFor(audio, maxSeconds);
    const auto mono = monoOf(audio, frames);
    const auto win = std::max<int64_t>(1, static_cast<int64_t>(audio.sampleRate * 0.4));
    double loudest = 0.0;
    for (int64_t s = 0; s < frames; s += win / 2) {
        double sum = 0.0;
        const int64_t e = std::min(frames, s + win);
        for (int64_t i = s; i < e; ++i) sum += static_cast<double>(mono[static_cast<size_t>(i)]) * mono[static_cast<size_t>(i)];
        if (e > s) loudest = std::max(loudest, std::sqrt(sum / static_cast<double>(e - s)));
    }
    a.loudness = static_cast<float>(loudest);
    a.onsets = static_cast<int>(detectTransients(audio, 0, frames, 0.5).size());

    // The end's level, to tell a decaying hit from a sound that keeps going.
    double tailLevel = 0.0;
    if (frames > 10) {
        const int64_t s = frames - std::max<int64_t>(1, frames / 10);
        double sum = 0.0;
        for (int64_t i = s; i < frames; ++i) sum += static_cast<double>(mono[static_cast<size_t>(i)]) * mono[static_cast<size_t>(i)];
        tailLevel = std::sqrt(sum / static_cast<double>(frames - s));
    }
    const bool decays = loudest > 0 && tailLevel < 0.08 * loudest;

    double audioBpm = -1.0;  // not measured yet
    auto measuredBpm = [&] {
        if (audioBpm < 0.0) audioBpm = detectLoopBpm(audio, maxSeconds);
        return audioBpm;
    };
    if (!hints.type.empty()) a.type = hints.type;
    else if (hints.bpm > 0.0) a.type = "loop";
    else if (a.seconds < 1.0) a.type = "one-shot";
    else if (isDrumHit(a.category) && a.seconds < 2.5) a.type = "one-shot";
    else if (decays && a.onsets <= 2) a.type = "one-shot";
    else if (a.onsets >= 3 && measuredBpm() > 0.0) a.type = "loop";
    else a.type = "one-shot";

    if (hints.bpm > 0.0) {
        a.bpm = hints.bpm;
        a.bpmFrom = "name";
    } else if (a.type == "loop" && measuredBpm() > 0.0) {
        a.bpm = measuredBpm();
        a.bpmFrom = "audio";
    }

    if (!hints.key.empty()) {
        a.key = hints.key;
        a.keyFrom = "name";
    } else if (!isUntuned(a.category) && a.seconds >= 0.3) {
        a.key = detectKey(audio, maxSeconds);
        if (!a.key.empty()) a.keyFrom = "audio";
    }
    return a;
}

}  // namespace signalbox
