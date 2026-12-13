// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "signalbox/Sampler.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>

namespace signalbox {

namespace fs = std::filesystem;

namespace {

bool isSeparator(char c) { return c == ' ' || c == '-' || c == '_' || c == '.'; }

// A whole note name ("C4", "f#2", "Db-1") from `s` starting at `i`; sets the
// end. -1 when there is none.
int parseNoteName(const std::string& s, size_t i, size_t& end) {
    static const int kPitch[7] = {9, 11, 0, 2, 4, 5, 7};  // A..G
    if (i >= s.size()) return -1;
    const char letter = static_cast<char>(std::tolower(static_cast<unsigned char>(s[i])));
    if (letter < 'a' || letter > 'g') return -1;
    int pc = kPitch[letter - 'a'];
    size_t j = i + 1;
    if (j < s.size() && (s[j] == '#' || s[j] == 'b')) {
        // "b" is a flat only when an octave follows it.
        if (s[j] == '#' || (j + 1 < s.size() && (std::isdigit(static_cast<unsigned char>(s[j + 1])) || s[j + 1] == '-'))) {
            pc += s[j] == '#' ? 1 : -1;
            ++j;
        }
    }
    bool negative = false;
    if (j + 1 < s.size() && s[j] == '-' && std::isdigit(static_cast<unsigned char>(s[j + 1]))) {
        negative = true;
        ++j;
    }
    if (j >= s.size() || !std::isdigit(static_cast<unsigned char>(s[j]))) return -1;
    int octave = 0;
    while (j < s.size() && std::isdigit(static_cast<unsigned char>(s[j])) && octave < 100) octave = octave * 10 + (s[j++] - '0');
    if (j < s.size() && !isSeparator(s[j])) return -1;
    end = j;
    const int note = ((negative ? -octave : octave) + 1) * 12 + pc;
    return note >= 0 && note <= 127 ? note : -1;
}

// 4-point Hermite read of one channel at a fractional frame.
inline float readAt(const std::vector<float>& x, double pos) {
    const auto n = static_cast<int64_t>(x.size());
    const double fl = std::floor(pos);
    const auto i = static_cast<int64_t>(fl);
    const auto f = static_cast<float>(pos - fl);
    auto at = [&](int64_t k) { return k < 0 || k >= n ? 0.0f : x[static_cast<size_t>(k)]; };
    const float xm1 = at(i - 1), x0 = at(i), x1 = at(i + 1), x2 = at(i + 2);
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * f + c2) * f + c1) * f + x0;
}

bool isWav(const fs::path& p) {
    std::string ext = p.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return std::tolower(c); });
    return ext == ".wav";
}

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
    return s;
}

}  // namespace

int Sampler::noteFromName(const std::string& stem) {
    if (stem.empty()) return -1;
    // A leading note number, not zero-padded ("01 kick" is an order, not a note).
    if (std::isdigit(static_cast<unsigned char>(stem[0])) && stem[0] != '0') {
        size_t j = 0;
        int n = 0;
        while (j < stem.size() && std::isdigit(static_cast<unsigned char>(stem[j])) && n < 1000) n = n * 10 + (stem[j++] - '0');
        if ((j == stem.size() || isSeparator(stem[j])) && n <= 127) return n;
    }
    size_t end = 0;
    if (const int n = parseNoteName(stem, 0, end); n >= 0) return n;
    // A trailing note name after a separator ("bell-c4").
    for (size_t i = stem.size(); i-- > 0;)
        if (isSeparator(stem[i])) {
            const int n = parseNoteName(stem, i + 1, end);
            return n >= 0 && end == stem.size() ? n : -1;
        }
    return -1;
}

std::unique_ptr<Sampler> Sampler::load(const std::string& path, std::string& error) {
    if (path.empty()) return std::make_unique<Sampler>(std::vector<Zone>{}, false);
    std::error_code ec;
    auto readZone = [&](const fs::path& p, Zone& z) {
        auto audio = std::make_shared<AudioData>();
        std::string e;
        if (!readWav(p.string(), *audio, e)) {
            error = p.filename().string() + ": " + e;
            return false;
        }
        if (audio->numFrames() == 0) {
            error = p.filename().string() + " is empty";
            return false;
        }
        z.audio = std::move(audio);
        z.name = p.stem().string();
        return true;
    };
    if (fs::is_directory(path, ec)) {
        std::vector<fs::path> files;
        for (const auto& entry : fs::directory_iterator(path, ec))
            if (entry.is_regular_file(ec) && isWav(entry.path()) && entry.path().filename().string()[0] != '.')
                files.push_back(entry.path());
        std::sort(files.begin(), files.end(),
                  [](const fs::path& a, const fs::path& b) { return lower(a.filename().string()) < lower(b.filename().string()); });
        if (files.empty()) {
            error = "no WAV files in " + path;
            return nullptr;
        }
        std::vector<Zone> zones;
        std::array<bool, 128> used{};
        std::vector<fs::path> unnamed;
        // Named notes first, so the others fill in around them.
        for (const auto& f : files) {
            const int note = noteFromName(f.stem().string());
            if (note < 0 || used[static_cast<size_t>(note)]) {
                unnamed.push_back(f);
                continue;
            }
            Zone z;
            if (!readZone(f, z)) return nullptr;
            z.note = note;
            used[static_cast<size_t>(note)] = true;
            zones.push_back(std::move(z));
        }
        int next = 36;
        for (const auto& f : unnamed) {
            while (next < 128 && used[static_cast<size_t>(next)]) ++next;
            if (next >= 128) break;
            Zone z;
            if (!readZone(f, z)) return nullptr;
            z.note = next;
            used[static_cast<size_t>(next)] = true;
            zones.push_back(std::move(z));
        }
        std::sort(zones.begin(), zones.end(), [](const Zone& a, const Zone& b) { return a.note < b.note; });
        return std::make_unique<Sampler>(std::move(zones), true);
    }
    Zone z;
    if (!fs::exists(path, ec)) {
        error = "no file at " + path;
        return nullptr;
    }
    if (!readZone(path, z)) return nullptr;
    const int note = noteFromName(z.name);
    z.note = note >= 0 ? note : 60;
    return std::make_unique<Sampler>(std::vector<Zone>{std::move(z)}, false);
}

Sampler::Sampler(std::vector<Zone> zones, bool kit) : zones_(std::move(zones)), kit_(kit) {
    zoneByNote_.fill(-1);
    if (kit_) {
        for (size_t i = 0; i < zones_.size(); ++i) zoneByNote_[static_cast<size_t>(zones_[i].note)] = static_cast<int>(i);
        oneShot_ = true;
    } else if (!zones_.empty()) {
        root_ = static_cast<float>(zones_[0].note);
    }
}

std::vector<ParameterInfo> Sampler::parameters() const {
    return {
        {"root", "Root note", 0.0f, 127.0f, kit_ || zones_.empty() ? 60.0f : static_cast<float>(zones_[0].note)},
        inUnit({"tune", "Tune", -100.0f, 100.0f, 0.0f}, "cents"),
        inUnit({"attack", "Attack", 0.001f, 2.0f, 0.002f}, "s", 0.05f),
        inUnit({"release", "Release", 0.005f, 8.0f, 0.3f}, "s", 0.3f),
        {"oneShot", "One shot", 0.0f, 1.0f, kit_ ? 1.0f : 0.0f},
        {"start", "Start", 0.0f, 0.99f, 0.0f},
        inUnit({"volume", "Volume", -60.0f, 6.0f, 0.0f}, "dB"),
        {"velocity", "Velocity", 0.0f, 1.0f, 1.0f},
        inUnit({"pressure", "Pressure", 0.0f, 12.0f, 6.0f}, "dB"),
        {"timbre", "Timbre", 0.0f, 1.0f, 1.0f},
        {"loop", "Loop", 0.0f, 1.0f, 0.0f},
        {"loopStart", "Loop start", 0.0f, 0.99f, 0.0f},
        {"loopEnd", "Loop end", 0.01f, 1.0f, 1.0f},
        {"reverse", "Reverse", 0.0f, 1.0f, 0.0f},
    };
}

void Sampler::setParameter(int index, float value) {
    switch (index) {
        case 0: root_ = std::round(std::clamp(value, 0.0f, 127.0f)); break;
        case 1: tune_ = std::clamp(value, -100.0f, 100.0f); break;
        case 2: attack_ = std::clamp(value, 0.001f, 2.0f); break;
        case 3: release_ = std::clamp(value, 0.005f, 8.0f); break;
        case 4: oneShot_ = value >= 0.5f; break;
        case 5: start_ = std::clamp(value, 0.0f, 0.99f); break;
        case 6: volume_ = std::pow(10.0f, std::clamp(value, -60.0f, 6.0f) / 20.0f); break;
        case 7: velocityAmount_ = std::clamp(value, 0.0f, 1.0f); break;
        case 8:
            pressureDb_ = std::clamp(value, 0.0f, 12.0f);
            for (auto& v : voices_)
                if (v.stage != 0) express(v, false);
            break;
        case 9:
            timbreAmount_ = std::clamp(value, 0.0f, 1.0f);
            for (auto& v : voices_)
                if (v.stage != 0) express(v, false);
            break;
        case 10: loop_ = value >= 0.5f; break;
        case 11: loopStart_ = std::clamp(value, 0.0f, 0.99f); break;
        case 12: loopEnd_ = std::clamp(value, 0.01f, 1.0f); break;
        case 13: reverse_ = value >= 0.5f; break;
        default: break;
    }
}

void Sampler::prepare(double sampleRate, int) {
    sampleRate_ = sampleRate;
    reset();
}

void Sampler::reset() {
    for (auto& v : voices_) v = Voice{};
    pedal_.reset();
    pressure_.fill(0.0f);
    timbre_.fill(0.5f);
}

void Sampler::express(Voice& v, bool now) {
    // A kit plays each sound as it is. Channel 1 speaks for every note; channels 2 to 16 for their own.
    if (kit_) return;
    const auto ch = static_cast<size_t>(v.channel & 0x0F);
    const float pressure = std::max({pressure_[0], pressure_[ch], v.press});
    const float timbre = std::min(timbre_[0], timbre_[ch]);
    v.swellTarget = std::pow(10.0f, pressureDb_ * pressure / 20.0f);
    // From the middle down, timbre closes the filter: six octaves below 18 kHz at the bottom.
    const float closed = std::clamp((0.5f - timbre) * 2.0f, 0.0f, 1.0f) * timbreAmount_;
    v.openTarget = closed <= 0.0f ? 1.0f
                                  : 1.0f - std::exp(-6.2831853f * 18000.0f * std::pow(2.0f, -6.0f * closed) / static_cast<float>(sampleRate_));
    if (now) {
        v.swell = v.swellTarget;
        v.open = v.openTarget;
    }
}

int Sampler::zoneFor(int note) const {
    if (note < 0 || note > 127 || zones_.empty()) return -1;
    return kit_ ? zoneByNote_[static_cast<size_t>(note)] : 0;
}

void Sampler::noteOn(int note, float velocity, int channel) {
    const int z = zoneFor(note);
    if (z < 0) return;
    const Zone& zone = zones_[static_cast<size_t>(z)];
    Voice* v = &voices_[0];
    for (auto& candidate : voices_) {
        if (candidate.stage == 0) {
            v = &candidate;
            break;
        }
        if (candidate.age < v->age) v = &candidate;
    }
    const double semis = (kit_ ? 0.0 : note - root_) + tune_ / 100.0;
    v->zone = z;
    v->note = note;
    v->channel = channel;
    v->baseIncrement = std::pow(2.0, semis / 12.0) * zone.audio->sampleRate / sampleRate_;
    // A kit plays each sound at its own pitch, so bends and tunings pass it by.
    v->increment = kit_ ? v->baseIncrement : v->baseIncrement * std::pow(2.0, bends_.semitones(channel) / 12.0);
    v->position = static_cast<double>(start_) * static_cast<double>(zone.audio->numFrames());
    v->gain = 1.0f - velocityAmount_ + velocityAmount_ * velocity;
    v->env = 0.0f;
    v->stage = 1;
    v->age = ++ageCounter_;
    v->press = 0.0f;
    v->low[0] = v->low[1] = 0.0f;
    express(*v, true);
}

void Sampler::bendVoices(int channel) {
    if (kit_) return;
    for (auto& v : voices_)
        if (v.stage != 0 && (channel == 0 || v.channel == channel))
            v.increment = v.baseIncrement * std::pow(2.0, bends_.semitones(v.channel) / 12.0);
}

void Sampler::noteOff(int note) {
    if (oneShot_) return;
    for (auto& v : voices_)
        if (v.note == note && (v.stage == 1 || v.stage == 2)) v.stage = 3;
}

void Sampler::render(float* const* audio, int numChannels, int start, int end) {
    if (start >= end) return;
    const float attackStep = 1.0f / std::max(1.0f, attack_ * static_cast<float>(sampleRate_));
    const float releaseStep = 1.0f / std::max(1.0f, release_ * static_cast<float>(sampleRate_));
    const float glide = 1.0f - std::exp(-1.0f / (0.005f * static_cast<float>(sampleRate_)));
    for (auto& v : voices_) {
        if (v.stage == 0) continue;
        const AudioData& a = *zones_[static_cast<size_t>(v.zone)].audio;
        const auto frames = static_cast<double>(a.numFrames());
        const auto& left = a.channels[0];
        const auto& right = a.channels.size() > 1 ? a.channels[1] : a.channels[0];
        // Backwards: the same walk through the file, read from its other end, so start and the loop points
        // count from the end too. A kit plays its files forwards.
        const bool back = reverse_ && !kit_;
        const double last = frames - 1.0;
        // A loop: a note that is held (and its release) goes round between two points of the file. The last
        // stretch before the end fades into what comes before the start, so the seam does not click; with
        // nothing before the start to fade from, it is a plain jump.
        const double loopFrom = static_cast<double>(loopStart_) * frames;
        const double loopTo = std::min(frames, static_cast<double>(loopEnd_) * frames);
        const bool looping = loop_ && !oneShot_ && !kit_ && loopTo - loopFrom >= 8.0;
        const double seam = looping ? std::min({(loopTo - loopFrom) * 0.25, 0.02 * a.sampleRate, loopFrom}) : 0.0;
        for (int i = start; i < end; ++i) {
            if (looping && v.position >= loopTo) v.position = loopFrom + std::fmod(v.position - loopTo, loopTo - loopFrom);
            if (v.position >= frames) {
                v.stage = 0;
                break;
            }
            if (v.stage == 1) {
                v.env += attackStep;
                if (v.env >= 1.0f) {
                    v.env = 1.0f;
                    v.stage = 2;
                }
            } else if (v.stage == 3) {
                v.env -= releaseStep;
                if (v.env <= 0.0f) {
                    v.stage = 0;
                    break;
                }
            }
            // Pressure and timbre glide to where they were last sent (about 5 ms).
            v.swell += (v.swellTarget - v.swell) * glide;
            v.open += (v.openTarget - v.open) * glide;
            const float g = v.env * v.gain * volume_ * v.swell;
            float l = readAt(left, back ? last - v.position : v.position);
            float r = numChannels > 1 ? readAt(right, back ? last - v.position : v.position) : 0.0f;
            if (looping && seam >= 1.0 && v.position > loopTo - seam) {
                const double before = v.position - (loopTo - loopFrom);
                const auto mix = static_cast<float>((v.position - (loopTo - seam)) / seam);
                l += (readAt(left, back ? last - before : before) - l) * mix;
                if (numChannels > 1) r += (readAt(right, back ? last - before : before) - r) * mix;
            }
            if (v.open < 0.999f || v.openTarget < 1.0f) {
                v.low[0] += (l - v.low[0]) * v.open;
                v.low[1] += (r - v.low[1]) * v.open;
                l = v.low[0];
                r = v.low[1];
            } else {
                v.low[0] = l;
                v.low[1] = r;
            }
            if (numChannels > 1) {
                audio[0][i] += l * g;
                audio[1][i] += r * g;
            } else if (numChannels == 1) {
                audio[0][i] += l * g;
            }
            v.position += v.increment;
        }
    }
}

void Sampler::process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                      const TimeInfo&) {
    int cursor = 0;
    for (const auto& e : midi) {
        const int at = std::clamp(e.offset, 0, numFrames);
        render(audio, numChannels, cursor, at);
        cursor = at;
        if (e.isNoteOn()) {
            // A key the sustain pedal was still holding is struck again: its old note ends first.
            if (pedal_.struck(e.status & 0x0F, e.data1)) noteOff(e.data1);
            noteOn(e.data1, static_cast<float>(e.data2) / 127.0f, e.status & 0x0F);
        } else if (e.isNoteOff()) {
            if (!pedal_.holds(e.status & 0x0F, e.data1)) noteOff(e.data1);
        } else if (pedal_.handle(e, [this](int, int key) { noteOff(key); })) {
        } else if ((e.status & 0xF0) == 0xB0 && (e.data1 == 120 || e.data1 == 123)) {
            for (auto& v : voices_)
                if (v.stage == 1 || v.stage == 2) v.stage = 3;  // all sound / notes off
        } else if (const int kind = e.status & 0xF0; kind == 0xD0 || kind == 0xA0 || (kind == 0xB0 && e.data1 == 74)) {
            // Pressure (a channel's or one note's) and timbre: the level and brightness of notes as they sound.
            const int ch = e.status & 0x0F;
            if (kind == 0xD0) pressure_[static_cast<size_t>(ch)] = static_cast<float>(e.data1) / 127.0f;
            else if (kind == 0xB0) timbre_[static_cast<size_t>(ch)] = static_cast<float>(e.data2) / 127.0f;
            for (auto& v : voices_) {
                if (v.stage == 0) continue;
                if (kind == 0xA0) {
                    if (v.note != e.data1 || v.channel != ch) continue;
                    v.press = static_cast<float>(e.data2) / 127.0f;
                } else if (ch != 0 && v.channel != ch) {
                    continue;
                }
                express(v, false);
            }
        } else if (const int bent = bends_.handle(e); bent >= 0) {
            bendVoices(bent);
        }
    }
    render(audio, numChannels, cursor, numFrames);
}

}  // namespace signalbox
