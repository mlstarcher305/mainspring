// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/Modulator.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace signalbox {

namespace {

const std::vector<std::string> kDivisionNames = {"4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/16", "1/32", "1/2T", "1/4T", "1/8T", "1/16T"};
// In bars (negative) or quarters.
const double kDivisions[] = {-4.0, -2.0, -1.0, 2.0, 1.0, 0.5, 0.25, 0.125, 4.0 / 3.0, 2.0 / 3.0, 1.0 / 3.0, 1.0 / 6.0};

ParameterInfo param(std::string id, std::string name, float min, float max, float def) {
    ParameterInfo p;
    p.id = std::move(id);
    p.name = std::move(name);
    p.min = min;
    p.max = max;
    p.defaultValue = def;
    return p;
}

ParameterInfo choice(const std::string& id, const std::string& name, std::vector<std::string> choices, int def) {
    ParameterInfo p;
    p.id = id;
    p.name = name;
    p.min = 0.0f;
    p.max = static_cast<float>(choices.size() - 1);
    p.defaultValue = static_cast<float>(def);
    p.choices = std::move(choices);
    return p;
}

}  // namespace

const std::vector<std::string>& modTypeNames() {
    static const std::vector<std::string> types = {"lfo", "random", "steps", "envelope", "follower", "signal"};
    return types;
}

bool modTypeFrom(const std::string& name, ModType& out) {
    const auto& names = modTypeNames();
    for (size_t i = 0; i < names.size(); ++i)
        if (names[i] == name) {
            out = static_cast<ModType>(i);
            return true;
        }
    return false;
}

const char* modTypeName(ModType t) { return modTypeNames()[static_cast<size_t>(t)].c_str(); }

const char* modTypeTitle(ModType t) {
    switch (t) {
        case ModType::Lfo: return "LFO";
        case ModType::Random: return "Random";
        case ModType::Steps: return "Steps";
        case ModType::Envelope: return "Envelope";
        case ModType::Follower: return "Follower";
        case ModType::Signal: return "Signal";
    }
    return "Modulator";
}

double modDivisionQuarters(int index, const Meter& meter) {
    const double d = kDivisions[std::clamp(index, 0, static_cast<int>(std::size(kDivisions)) - 1)];
    return d < 0.0 ? -d * meter.quartersPerBar() : d;
}

std::vector<ParameterInfo> modSettings(ModType t, int steps) {
    std::vector<ParameterInfo> ps;
    ps.push_back(param("on", "On", 0.0f, 1.0f, 1.0f));
    ps.push_back(param("depth", "Depth", 0.0f, 1.0f, 1.0f));
    auto timing = [&] {
        ps.push_back(choice("sync", "Sync", {"Free", "Tempo"}, 1));
        ps.push_back(inUnit(param("rate", "Rate", 0.01f, 40.0f, 1.0f), "Hz", 2.0f));
        ps.push_back(choice("division", "Division", kDivisionNames, 4));
    };
    switch (t) {
        case ModType::Lfo:
            ps.push_back(choice("shape", "Shape", {"Sine", "Triangle", "Saw up", "Saw down", "Square"}, 0));
            timing();
            ps.push_back(param("phase", "Phase", 0.0f, 1.0f, 0.0f));
            break;
        case ModType::Random:
            timing();
            ps.push_back(param("smooth", "Smooth", 0.0f, 1.0f, 0.0f));
            break;
        case ModType::Steps:
            ps.push_back(choice("division", "Division", kDivisionNames, 6));
            ps.push_back(param("glide", "Glide", 0.0f, 1.0f, 0.0f));
            for (int i = 0; i < steps; ++i)
                ps.push_back(param("s" + std::to_string(i + 1), "Step " + std::to_string(i + 1), 0.0f, 1.0f, i % 2 == 0 ? 1.0f : 0.3f));
            break;
        case ModType::Envelope:
            ps.push_back(inUnit(param("attack", "Attack", 0.0f, 5000.0f, 10.0f), "ms", 500.0f));
            ps.push_back(inUnit(param("decay", "Decay", 0.0f, 5000.0f, 300.0f), "ms", 500.0f));
            ps.push_back(param("sustain", "Sustain", 0.0f, 1.0f, 0.6f));
            ps.push_back(inUnit(param("release", "Release", 0.0f, 10000.0f, 500.0f), "ms", 1000.0f));
            break;
        case ModType::Follower:
            ps.push_back(inUnit(param("attack", "Attack", 0.0f, 1000.0f, 10.0f), "ms", 100.0f));
            ps.push_back(inUnit(param("release", "Release", 0.0f, 5000.0f, 200.0f), "ms", 500.0f));
            ps.push_back(param("gain", "Gain", 0.0f, 8.0f, 1.0f));
            break;
        case ModType::Signal:
            ps.push_back(param("value", "Value", 0.0f, 1.0f, 0.0f));
            ps.push_back(param("smooth", "Smooth", 0.0f, 1.0f, 0.0f));
            break;
    }
    return ps;
}

bool ModValues::set(const std::string& id, float v) {
    static const std::pair<const char*, float ModValues::*> fields[] = {
        {"shape", &ModValues::shape},     {"sync", &ModValues::sync},       {"rate", &ModValues::rate},
        {"division", &ModValues::division}, {"phase", &ModValues::phase},   {"smooth", &ModValues::smooth},
        {"glide", &ModValues::glide},     {"attack", &ModValues::attack},   {"decay", &ModValues::decay},
        {"sustain", &ModValues::sustain}, {"release", &ModValues::release}, {"gain", &ModValues::gain},
        {"value", &ModValues::value}};
    for (const auto& [name, field] : fields)
        if (id == name) {
            this->*field = v;
            return true;
        }
    if (id.size() >= 2 && id[0] == 's' && std::all_of(id.begin() + 1, id.end(), ::isdigit)) {
        const int k = std::atoi(id.c_str() + 1);
        if (k >= 1 && k <= kMaxModSteps) {
            steps[k - 1] = v;
            return true;
        }
    }
    return false;
}

float runModulator(ModType type, const ModValues& v, ModState& s, const ModTime& t) {
    // Where a timed modulator is, in cycles: locked to the clock while it
    // plays, else running free from where it was.
    auto cycles = [&] {
        const bool tempo = v.sync >= 0.5f || type == ModType::Steps;
        if (tempo) {
            const double len = std::max(1e-6, modDivisionQuarters(static_cast<int>(std::lround(v.division)), t.meter));
            if (t.playing) {
                s.freePhase = t.quarterPosition / len;
                return s.freePhase;
            }
            s.freePhase += t.quarters / len;
        } else {
            s.freePhase += t.seconds * std::max(0.0f, v.rate);
        }
        return s.freePhase;
    };
    auto coef = [&](float ms) { return ms <= 0.0f ? 1.0f : static_cast<float>(1.0 - std::exp(-t.seconds * 1000.0 / ms)); };
    auto rnd = [](uint32_t& seed) {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return static_cast<float>(seed & 0xFFFFFF) / static_cast<float>(0xFFFFFF);
    };

    switch (type) {
        case ModType::Lfo: {
            double c = cycles() + v.phase;
            c -= std::floor(c);
            const int shape = static_cast<int>(std::lround(v.shape));
            const float x = static_cast<float>(c);
            return shape == 1 ? (x < 0.5f ? 4.0f * x - 1.0f : 3.0f - 4.0f * x)
                 : shape == 2 ? 2.0f * x - 1.0f
                 : shape == 3 ? 1.0f - 2.0f * x
                 : shape == 4 ? (x < 0.5f ? 1.0f : -1.0f)
                              : static_cast<float>(std::sin(2.0 * 3.14159265358979323846 * c));
        }
        case ModType::Random: {
            const double c = cycles();
            const double step = std::floor(c);
            if (step != s.lastCycle) {
                s.lastCycle = step;
                s.from = s.held;
                s.held = rnd(s.seed) * 2.0f - 1.0f;
            }
            const float sm = std::clamp(v.smooth, 0.0f, 1.0f);
            const float frac = static_cast<float>(c - step);
            const float k = sm <= 0.0f ? 1.0f : std::min(1.0f, frac / sm);
            return s.from + (s.held - s.from) * k;
        }
        case ModType::Steps: {
            const int count = std::clamp(v.numSteps, 0, kMaxModSteps);
            if (count == 0) return 0.0f;
            const double c = cycles();
            const double step = std::floor(c);
            const auto at = [&](double n) {
                const auto k = static_cast<int>(static_cast<int64_t>(std::fmod(std::fmod(n, static_cast<double>(count)) + count, count)));
                return v.steps[std::min(k, count - 1)];
            };
            const float here = at(step), before = at(step - 1.0);
            const float g = std::clamp(v.glide, 0.0f, 1.0f);
            const float frac = static_cast<float>(c - step);
            return g <= 0.0f ? here : before + (here - before) * std::min(1.0f, frac / g);
        }
        case ModType::Envelope: {
            const float sus = std::clamp(v.sustain, 0.0f, 1.0f);
            if (s.stage == 1) {
                s.env += v.attack <= 0.0f ? 1.0f : static_cast<float>(t.seconds * 1000.0 / v.attack);
                if (s.env >= 1.0f) {
                    s.env = 1.0f;
                    s.stage = 2;
                }
            } else if (s.stage == 2) {
                s.env += (sus - s.env) * coef(v.decay / 4.0f);
                if (std::abs(s.env - sus) < 1e-3f) s.stage = 3;
            } else if (s.stage == 3) {
                s.env = sus;
            } else if (s.stage == 4) {
                s.env -= s.env * coef(v.release / 4.0f);
                if (s.env < 1e-4f) {
                    s.env = 0.0f;
                    s.stage = 0;
                }
            }
            return s.env;
        }
        case ModType::Follower: {
            const float target = std::clamp(t.level * v.gain, 0.0f, 1.0f);
            s.env += (target - s.env) * coef(target > s.env ? v.attack : v.release);
            return s.env;
        }
        case ModType::Signal: {
            const float target = std::clamp(v.value, 0.0f, 1.0f);
            const float sm = std::clamp(v.smooth, 0.0f, 1.0f);
            s.env += (target - s.env) * (sm <= 0.0f ? 1.0f : coef(sm * 1000.0f));
            return s.env;
        }
    }
    return 0.0f;
}

}  // namespace signalbox
