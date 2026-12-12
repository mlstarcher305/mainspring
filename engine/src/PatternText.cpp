// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/PatternText.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <memory>
#include <numeric>

#include "signalbox/Scales.h"

namespace signalbox {

namespace {

struct Fail {
    std::string what;
    int at;
};

struct Node {
    enum Kind { Rest, Notes, Seq, Stack, Alt, Pick, Fast, Slow, Euclid, Chance, Velocity, Poly };
    Kind kind = Rest;
    std::vector<int> pitches;                    // Notes
    std::vector<std::unique_ptr<Node>> children;
    std::vector<double> weights;                 // Seq: how many steps each child takes
    int n = 1;                                   // Fast, Slow: the factor; Euclid: steps; Poly: steps in a cycle
    bool bracketed = false;                      // a [group]: one step, however many it holds
    int k = 0, rotate = 0;                       // Euclid: hits, rotation
    float chance = 1.0f;                         // Chance
    float velocity = 1.0f;                       // Velocity
    uint64_t seed = 0;                           // Pick: tells one a|b from another, so they do not move together
};
using NodePtr = std::unique_ptr<Node>;

struct DrumName {
    const char* name;
    int note;
};
// General MIDI drum notes, by the short names drum patterns are written in.
const DrumName kDrums[] = {{"bd", 36}, {"kick", 36}, {"rim", 37}, {"rs", 37}, {"sn", 38}, {"sd", 38}, {"snare", 38},
                           {"cp", 39}, {"clap", 39}, {"hh", 42}, {"ch", 42}, {"ph", 44}, {"oh", 46}, {"lt", 45},
                           {"mt", 47}, {"ht", 50}, {"cr", 49}, {"crash", 49}, {"rd", 51}, {"ride", 51}, {"tamb", 54},
                           {"cb", 56}, {"sh", 70}};

// A word: a drum name, a MIDI note number, or a note name with an optional
// octave (c4 = 60, no octave = 4) and an optional chord after ' (c4'min7).
// A step of the key: s1 is its first note (in the octave from middle C up),
// s3 its third, s8 the first again an octave higher, s0 and s-1 the notes
// below. s1' is the key's own triad on that step (every other note of the
// scale), s1'7 its seventh chord and s1'9 its ninth.
bool stepPitches(const std::string& word, const PatternKey& key, std::vector<int>& out, std::string& why) {
    std::vector<int> scale;  // semitones above the root
    for (int i = 0; i < 12; ++i)
        if (key.mask >> i & 1) scale.push_back(i);
    if (scale.empty()) scale = {0, 2, 4, 5, 7, 9, 11};
    std::string number = word.substr(1), chord;
    if (const auto q = number.find('\''); q != std::string::npos) {
        chord = number.substr(q);
        number = number.substr(0, q);
    }
    const bool negative = !number.empty() && number[0] == '-';
    const std::string digits = negative ? number.substr(1) : number;
    if (digits.empty() || digits.size() > 2 || !std::all_of(digits.begin(), digits.end(), [](char ch) {
            return std::isdigit(static_cast<unsigned char>(ch)) != 0;
        })) {
        why = "'" + word + "' is not a step of the key (s1, s5, s-2)";
        return false;
    }
    int tones = 1;
    if (chord == "'") tones = 3;
    else if (chord == "'7") tones = 4;
    else if (chord == "'9") tones = 5;
    else if (!chord.empty()) {
        why = "A step's chord is written s1' (a triad), s1'7 or s1'9";
        return false;
    }
    const int step = (negative ? -1 : 1) * std::stoi(digits) - 1;  // 0 is the key's first note
    const int size = static_cast<int>(scale.size());
    out.clear();
    for (int t = 0; t < tones; ++t) {
        const int at = step + t * 2;
        const int octave = at >= 0 ? at / size : -((-at + size - 1) / size);
        const int pitch = 60 + ((key.root % 12) + 12) % 12 + octave * 12 + scale[static_cast<size_t>(at - octave * size)];
        if (pitch < 0 || pitch > 127) {
            if (t == 0) {
                why = "'" + word + "' is outside the 128 MIDI notes";
                return false;
            }
            break;
        }
        out.push_back(pitch);
    }
    return true;
}

bool wordPitches(const std::string& word, const PatternKey& key, std::vector<int>& out, std::string& why) {
    for (const auto& d : kDrums)
        if (word == d.name) {
            out = {d.note};
            return true;
        }
    if (word.size() > 1 && word[0] == 's' && (std::isdigit(static_cast<unsigned char>(word[1])) != 0 || word[1] == '-'))
        return stepPitches(word, key, out, why);
    if (!word.empty() && (std::isdigit(static_cast<unsigned char>(word[0])) != 0)) {
        for (char ch : word)
            if (std::isdigit(static_cast<unsigned char>(ch)) == 0) {
                why = "'" + word + "' is not a note number";
                return false;
            }
        const int v = word.size() > 3 ? 999 : std::stoi(word);
        if (v > 127) {
            why = "Note numbers go from 0 to 127";
            return false;
        }
        out = {v};
        return true;
    }
    std::string name = word, chord;
    if (const auto q = word.find('\''); q != std::string::npos) {
        name = word.substr(0, q);
        chord = word.substr(q + 1);
    }
    static const int kLetters[] = {9, 11, 0, 2, 4, 5, 7};  // a b c d e f g
    if (name.empty() || name[0] < 'a' || name[0] > 'g') {
        why = "'" + word + "' is not a note or a drum name";
        return false;
    }
    int pitch = kLetters[name[0] - 'a'];
    size_t i = 1;
    for (; i < name.size(); ++i) {
        if (name[i] == '#' || name[i] == 's') ++pitch;
        else if (name[i] == 'b' || name[i] == 'f') --pitch;
        else break;
    }
    int octave = 4;
    if (i < name.size()) {
        const std::string rest = name.substr(i);
        const bool negative = rest[0] == '-';
        const std::string digits = negative ? rest.substr(1) : rest;
        if (digits.empty() || digits.size() > 1 || std::isdigit(static_cast<unsigned char>(digits[0])) == 0) {
            why = "'" + word + "' is not a note or a drum name";
            return false;
        }
        octave = (negative ? -1 : 1) * (digits[0] - '0');
    }
    pitch += (octave + 1) * 12;
    if (pitch < 0 || pitch > 127) {
        why = "'" + word + "' is outside the 128 MIDI notes";
        return false;
    }
    if (chord.empty()) {
        out = {pitch};
        return true;
    }
    const std::string type = chord == "major" ? "maj"
                             : chord == "minor" || chord == "m" ? "min"
                             : chord == "dom7" ? "7"
                             : chord == "min7" ? "m7"
                             : chord == "min6" ? "m6"
                             : chord == "min7b5" ? "m7b5"
                             : chord;
    const ChordDef* def = type == "none" ? nullptr : findChord(type);
    if (!def) {
        why = "No chord called '" + chord + "'";
        return false;
    }
    out.clear();
    // The chord's tones as bits above the root, one octave of them (9ths and the like fold in).
    for (int semitone = 0; semitone < 12; ++semitone)
        if ((def->mask >> semitone & 1) && pitch + semitone <= 127) out.push_back(pitch + semitone);
    if (out.empty()) out = {pitch};
    return true;
}

class Parser {
public:
    Parser(const std::string& text, PatternKey key) : s_(text), key_(key) {}

    NodePtr parse() {
        NodePtr root = sequence('\0');
        if (pos_ < s_.size()) throw Fail{std::string("Unexpected '") + s_[pos_] + "'", static_cast<int>(pos_)};
        return root;
    }

private:
    const std::string& s_;
    PatternKey key_;
    size_t pos_ = 0;
    int depth_ = 0;

    void space() {
        while (pos_ < s_.size() && std::isspace(static_cast<unsigned char>(s_[pos_])) != 0) ++pos_;
    }
    bool at(char c) const { return pos_ < s_.size() && s_[pos_] == c; }

    double number(const char* what) {
        const size_t from = pos_;
        while (pos_ < s_.size() && (std::isdigit(static_cast<unsigned char>(s_[pos_])) != 0 || s_[pos_] == '.')) ++pos_;
        if (pos_ == from || pos_ - from > 8) throw Fail{std::string("A number is expected after ") + what, static_cast<int>(from)};
        try {
            return std::stod(s_.substr(from, pos_ - from));
        } catch (...) {
            throw Fail{std::string("A number is expected after ") + what, static_cast<int>(from)};
        }
    }
    int whole(const char* what, int most) {
        const size_t from = pos_;
        const double v = number(what);
        if (v != std::floor(v) || v < 1 || v > most)
            throw Fail{std::string("The number after ") + what + " is a whole number from 1 to " + std::to_string(most), static_cast<int>(from)};
        return static_cast<int>(v);
    }

    // Steps up to `close` (or the end of the text), split into layers by commas.
    NodePtr sequence(char close) {
        if (++depth_ > 24) throw Fail{"Brackets are nested too deep", static_cast<int>(pos_)};
        std::vector<NodePtr> layers;
        std::vector<NodePtr> choices;  // a | b: one of them each cycle, by chance
        const size_t groupFrom = pos_;
        size_t lastStepFrom = pos_;
        auto seq = std::make_unique<Node>();
        seq->kind = Node::Seq;
        // "a b . c d e": a dot on its own splits a layer into feet, each a group of its own.
        std::vector<NodePtr> feet;
        auto closeFoot = [&](size_t where) {
            if (seq->children.empty()) throw Fail{"A '.' needs steps on both sides of it", static_cast<int>(where)};
            if (seq->children.size() == 1 && seq->weights[0] == 1.0) {
                feet.push_back(std::move(seq->children[0]));
            } else {
                seq->bracketed = true;
                feet.push_back(std::move(seq));
            }
            if (feet.size() > 512) throw Fail{"Too many steps in one group", static_cast<int>(where)};
            seq = std::make_unique<Node>();
            seq->kind = Node::Seq;
        };
        auto closeLayer = [&] {
            if (!feet.empty()) {
                closeFoot(pos_ > 0 ? pos_ - 1 : 0);
                seq->children = std::move(feet);
                seq->weights.assign(seq->children.size(), 1.0);
                feet.clear();
            }
            if (seq->children.size() == 1 && seq->weights[0] == 1.0) layers.push_back(std::move(seq->children[0]));
            else layers.push_back(std::move(seq));
            seq = std::make_unique<Node>();
            seq->kind = Node::Seq;
        };
        // The layers gathered so far, as one node.
        auto closeChoice = [&]() -> NodePtr {
            NodePtr made;
            if (layers.size() == 1) {
                made = std::move(layers[0]);
            } else {
                made = std::make_unique<Node>();
                made->kind = Node::Stack;
                made->children = std::move(layers);
            }
            layers.clear();
            return made;
        };
        for (;;) {
            space();
            if (pos_ >= s_.size() || (close != '\0' && at(close))) break;
            if (at(']') || at('>') || at(')') || at('}')) throw Fail{std::string("'") + s_[pos_] + "' closes nothing", static_cast<int>(pos_)};
            if (at(',')) {
                ++pos_;
                closeLayer();
                continue;
            }
            if (at('|')) {
                ++pos_;
                closeLayer();
                choices.push_back(closeChoice());
                if (choices.size() > 64) throw Fail{"Too many choices in one group", static_cast<int>(pos_)};
                continue;
            }
            if (at('.') && (pos_ + 1 >= s_.size() || std::isspace(static_cast<unsigned char>(s_[pos_ + 1])) != 0 ||
                            (close != '\0' && s_[pos_ + 1] == close) || s_[pos_ + 1] == ',' || s_[pos_ + 1] == '|')) {
                closeFoot(pos_);
                ++pos_;
                continue;
            }
            if (at('_')) {  // the step before lasts one step longer
                if (seq->children.empty()) throw Fail{"'_' needs a step before it to hold", static_cast<int>(pos_)};
                ++pos_;
                seq->weights.back() += 1.0;
                continue;
            }
            if (at('!')) {  // the step before, again
                if (seq->children.empty()) throw Fail{"'!' needs a step before it to repeat", static_cast<int>(pos_)};
                const size_t from = pos_;
                ++pos_;
                pos_ = lastStepFrom;
                const double w = seq->weights.back();
                NodePtr again = step(nullptr);
                pos_ = from + 1;
                seq->children.push_back(std::move(again));
                seq->weights.push_back(w);
                continue;
            }
            lastStepFrom = pos_;
            double weight = 1.0;
            int copies = 1;
            const size_t from = pos_;
            NodePtr node = step(&weight, &copies);
            seq->children.push_back(std::move(node));
            seq->weights.push_back(weight);
            for (int i = 1; i < copies; ++i) {
                const size_t after = pos_;
                pos_ = from;
                seq->children.push_back(step(nullptr));
                seq->weights.push_back(weight);
                pos_ = after;
            }
            if (seq->children.size() > 512) throw Fail{"Too many steps in one group", static_cast<int>(pos_)};
        }
        closeLayer();
        --depth_;
        if (choices.empty()) return closeChoice();
        choices.push_back(closeChoice());
        auto pick = std::make_unique<Node>();
        pick->kind = Node::Pick;
        pick->seed = static_cast<uint64_t>(groupFrom) + 1;
        pick->children = std::move(choices);
        return pick;
    }

    // One step with what is written after it. `weight` (@) and `copies` (!n) belong to the group it sits in.
    NodePtr step(double* weight, int* copies = nullptr) {
        NodePtr node;
        const size_t from = pos_;
        if (at('[')) {
            ++pos_;
            node = sequence(']');
            if (!at(']')) throw Fail{"'[' is never closed", static_cast<int>(from)};
            ++pos_;
            node->bracketed = true;
        } else if (at('{')) {
            // {a b c}%4: a polymeter. Each cycle takes the next 4 steps, going round the 3 again and again,
            // so the two lengths drift against each other. Layers after a comma step at the same pace;
            // with no %n the first layer's length is the pace.
            ++pos_;
            NodePtr inner = sequence('}');
            if (!at('}')) throw Fail{"'{' is never closed", static_cast<int>(from)};
            ++pos_;
            std::vector<NodePtr> layers;
            if (inner->kind == Node::Stack && !inner->bracketed) layers = std::move(inner->children);
            else layers.push_back(std::move(inner));
            std::vector<NodePtr> polys;
            for (auto& layer : layers) {
                auto poly = std::make_unique<Node>();
                poly->kind = Node::Poly;
                if (layer->kind == Node::Seq && !layer->bracketed) {
                    for (double w : layer->weights)
                        if (w != 1.0) throw Fail{"Steps in { } all last one step: no _ or @ there", static_cast<int>(from)};
                    poly->children = std::move(layer->children);
                } else if (layer->kind != Node::Seq || !layer->children.empty()) {
                    poly->children.push_back(std::move(layer));
                }
                if (!poly->children.empty()) polys.push_back(std::move(poly));
            }
            int steps = polys.empty() ? 1 : static_cast<int>(std::min<size_t>(64, polys[0]->children.size()));
            if (at('%')) {
                ++pos_;
                steps = whole("%", 64);
            }
            for (auto& poly : polys) poly->n = steps;
            if (polys.empty()) {
                node = std::make_unique<Node>();
            } else if (polys.size() == 1) {
                node = std::move(polys[0]);
            } else {
                node = std::make_unique<Node>();
                node->kind = Node::Stack;
                node->children = std::move(polys);
            }
        } else if (at('<')) {
            ++pos_;
            NodePtr inner = sequence('>');
            if (!at('>')) throw Fail{"'<' is never closed", static_cast<int>(from)};
            ++pos_;
            node = std::make_unique<Node>();
            node->kind = Node::Alt;
            // <a b c>: one of them each cycle, in turn. Layers alternate side by side.
            auto alternate = [](NodePtr seq) {
                auto alt = std::make_unique<Node>();
                alt->kind = Node::Alt;
                if (seq->kind == Node::Seq) alt->children = std::move(seq->children);
                else alt->children.push_back(std::move(seq));
                return alt;
            };
            if (inner->kind == Node::Stack) {
                node->kind = Node::Stack;
                for (auto& layer : inner->children) node->children.push_back(alternate(std::move(layer)));
            } else {
                node = alternate(std::move(inner));
            }
            if (node->kind == Node::Alt && node->children.empty()) node->kind = Node::Rest;
        } else if (at('~')) {
            ++pos_;
            node = std::make_unique<Node>();
        } else {
            while (pos_ < s_.size() && (std::isalnum(static_cast<unsigned char>(s_[pos_])) != 0 || s_[pos_] == '#' || s_[pos_] == '\'' ||
                                        (s_[pos_] == '-' && pos_ > from)))
                ++pos_;
            if (pos_ == from) throw Fail{std::string("Unexpected '") + s_[pos_] + "'", static_cast<int>(pos_)};
            std::string word = s_.substr(from, pos_ - from);
            for (auto& ch : word) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            node = std::make_unique<Node>();
            node->kind = Node::Notes;
            std::string why;
            if (!wordPitches(word, key_, node->pitches, why)) throw Fail{why, static_cast<int>(from)};
        }
        // What follows, in any order: *n /n (k,n,r) ?p ^v @w !n
        for (;;) {
            if (at('*') || at('/')) {
                const bool fast = at('*');
                ++pos_;
                auto outer = std::make_unique<Node>();
                outer->kind = fast ? Node::Fast : Node::Slow;
                outer->n = whole(fast ? "*" : "/", 64);
                outer->children.push_back(std::move(node));
                node = std::move(outer);
            } else if (at('(')) {
                const size_t open = pos_;
                ++pos_;
                auto outer = std::make_unique<Node>();
                outer->kind = Node::Euclid;
                space();
                const size_t kAt = pos_;
                const double hits = number("(");
                space();
                if (!at(',')) throw Fail{"A rhythm is written (hits,steps), like (3,8)", static_cast<int>(open)};
                ++pos_;
                space();
                outer->n = whole(",", 64);
                if (hits != std::floor(hits) || hits < 0 || hits > outer->n)
                    throw Fail{"The hits are a whole number, no more than the steps", static_cast<int>(kAt)};
                outer->k = static_cast<int>(hits);
                space();
                if (at(',')) {
                    ++pos_;
                    space();
                    const double r = number(",");
                    outer->rotate = static_cast<int>(r) % outer->n;
                    space();
                }
                if (!at(')')) throw Fail{"'(' is never closed", static_cast<int>(open)};
                ++pos_;
                outer->children.push_back(std::move(node));
                node = std::move(outer);
            } else if (at('?')) {
                ++pos_;
                auto outer = std::make_unique<Node>();
                outer->kind = Node::Chance;
                outer->chance = 0.5f;
                if (pos_ < s_.size() && (std::isdigit(static_cast<unsigned char>(s_[pos_])) != 0 || s_[pos_] == '.')) {
                    const size_t numAt = pos_;
                    const double drop = number("?");
                    if (drop < 0.0 || drop > 1.0) throw Fail{"The number after ? is from 0 to 1: how often the step is left out", static_cast<int>(numAt)};
                    outer->chance = static_cast<float>(1.0 - drop);
                }
                outer->children.push_back(std::move(node));
                node = std::move(outer);
            } else if (at('^')) {
                // An accent (full velocity), or with a number that velocity.
                ++pos_;
                auto outer = std::make_unique<Node>();
                outer->kind = Node::Velocity;
                outer->velocity = 1.0f;
                if (pos_ < s_.size() && (std::isdigit(static_cast<unsigned char>(s_[pos_])) != 0 || s_[pos_] == '.')) {
                    const size_t numAt = pos_;
                    const double v = number("^");
                    if (!(v > 0.0) || v > 1.0) throw Fail{"The number after ^ is a velocity, above 0 and up to 1", static_cast<int>(numAt)};
                    outer->velocity = static_cast<float>(v);
                }
                outer->children.push_back(std::move(node));
                node = std::move(outer);
            } else if (at('@')) {
                const size_t mark = pos_;
                ++pos_;
                const double w = number("@");
                if (!(w > 0.0) || w > 64.0) throw Fail{"The number after @ is from 0 up to 64: how many steps it lasts", static_cast<int>(mark)};
                if (weight) *weight = w;
            } else if (at('!') && pos_ + 1 < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_ + 1])) != 0) {
                ++pos_;
                const int n = whole("!", 64);
                if (copies) *copies = n;
            } else {
                break;
            }
        }
        return node;
    }
};

int64_t lcm(int64_t a, int64_t b) { return a / std::gcd(a, b) * b; }

// How many cycles a random choice (a|b) runs before the clip repeats.
constexpr int64_t kPickCycles = 8;

// Which of `count` choices cycle `cycle` takes: the same every time the text is read.
size_t pickOf(uint64_t seed, int64_t cycle, size_t count) {
    uint64_t x = seed * 0x9E3779B97F4A7C15ull + static_cast<uint64_t>(cycle) * 0xBF58476D1CE4E5B9ull;
    x ^= x >> 30;
    x *= 0xBF58476D1CE4E5B9ull;
    x ^= x >> 27;
    x *= 0x94D049BB133111EBull;
    x ^= x >> 31;
    return static_cast<size_t>(x % count);
}

// Cycles until a node comes round again.
int64_t period(const Node& n) {
    constexpr int64_t kCap = 1 << 20;
    int64_t p = 1;
    for (const auto& c : n.children) p = std::min(kCap, lcm(p, period(*c)));
    switch (n.kind) {
        case Node::Alt: return std::min(kCap, p * static_cast<int64_t>(std::max<size_t>(1, n.children.size())));
        case Node::Pick: return std::min(kCap, p * kPickCycles);  // chance, but the clip is notes: it comes round after this many
        case Node::Fast: return p / std::gcd<int64_t>(p, n.n);
        case Node::Slow: return std::min(kCap, p * n.n);
        case Node::Poly: {
            // Round again when the steps taken are a whole number of passes through the children's own turns.
            const int64_t all = std::min(kCap, p * static_cast<int64_t>(std::max<size_t>(1, n.children.size())));
            return all / std::gcd<int64_t>(all, n.n);
        }
        default: return p;
    }
}

// The steps a Euclidean rhythm of `k` hits in `n` plays: Bjorklund's spread, in the order Tidal gives it.
std::vector<bool> euclid(int k, int n) {
    std::vector<std::vector<bool>> xs(static_cast<size_t>(std::max(0, k)), std::vector<bool>{true});
    std::vector<std::vector<bool>> ys(static_cast<size_t>(std::max(0, n - k)), std::vector<bool>{false});
    while (std::min(xs.size(), ys.size()) > 1) {
        const size_t pairs = std::min(xs.size(), ys.size());
        std::vector<std::vector<bool>> joined, rest;
        for (size_t i = 0; i < pairs; ++i) {
            joined.push_back(xs[i]);
            joined.back().insert(joined.back().end(), ys[i].begin(), ys[i].end());
        }
        if (xs.size() > ys.size()) rest.assign(xs.begin() + static_cast<std::ptrdiff_t>(pairs), xs.end());
        else rest.assign(ys.begin() + static_cast<std::ptrdiff_t>(pairs), ys.end());
        xs = std::move(joined);
        ys = std::move(rest);
    }
    std::vector<bool> out;
    for (const auto& x : xs) out.insert(out.end(), x.begin(), x.end());
    for (const auto& y : ys) out.insert(out.end(), y.begin(), y.end());
    return out;
}

struct Render {
    std::vector<ClipNote>& out;
    double cycleQuarters;
    bool full = false;

    // Plays `n` in cycle `cycle` over [t0, t1) (in cycles); only onsets inside [w0, w1) sound.
    void run(const Node& n, int64_t cycle, double t0, double t1, double w0, double w1, float chance, float velocity) {
        if (full || t1 <= w0 || t0 >= w1) return;
        const double d = t1 - t0;
        switch (n.kind) {
            case Node::Rest: return;
            case Node::Notes:
                if (t0 < w0 - 1e-9 || t0 >= w1 - 1e-9) return;
                for (int pitch : n.pitches) {
                    if (out.size() >= kMaxPatternNotes) {
                        full = true;
                        return;
                    }
                    ClipNote note;
                    note.start = t0 * cycleQuarters;
                    note.length = std::max(1e-4, d * cycleQuarters);
                    note.pitch = pitch;
                    note.velocity = velocity;
                    note.chance = std::clamp(chance, 0.0f, 1.0f);
                    out.push_back(note);
                }
                return;
            case Node::Seq: {
                double total = 0.0;
                for (double w : n.weights) total += w;
                if (!(total > 0.0)) return;
                double at = t0;
                for (size_t i = 0; i < n.children.size(); ++i) {
                    const double len = d * n.weights[i] / total;
                    run(*n.children[i], cycle, at, at + len, w0, w1, chance, velocity);
                    at += len;
                }
                return;
            }
            case Node::Stack:
                for (const auto& c : n.children) run(*c, cycle, t0, t1, w0, w1, chance, velocity);
                return;
            case Node::Alt: {
                const auto count = static_cast<int64_t>(n.children.size());
                if (count == 0) return;
                run(*n.children[static_cast<size_t>(cycle % count)], cycle / count, t0, t1, w0, w1, chance, velocity);
                return;
            }
            case Node::Pick:
                if (!n.children.empty()) run(*n.children[pickOf(n.seed, cycle, n.children.size())], cycle, t0, t1, w0, w1, chance, velocity);
                return;
            case Node::Fast:
                for (int i = 0; i < n.n; ++i)
                    run(*n.children[0], cycle * n.n + i, t0 + d * i / n.n, t0 + d * (i + 1) / n.n, w0, w1, chance, velocity);
                return;
            case Node::Slow: {
                // One pass of the child lasts n cycles; this cycle shows the part of it that falls here.
                const int64_t part = cycle % n.n;
                const double from = t0 - d * static_cast<double>(part);
                run(*n.children[0], cycle / n.n, from, from + d * n.n, std::max(w0, t0), std::min(w1, t1), chance, velocity);
                return;
            }
            case Node::Euclid: {
                const std::vector<bool> hits = euclid(n.k, n.n);
                for (int i = 0; i < n.n; ++i)
                    if (hits[static_cast<size_t>((i + n.rotate) % n.n)])
                        run(*n.children[0], cycle, t0 + d * i / n.n, t0 + d * (i + 1) / n.n, w0, w1, chance, velocity);
                return;
            }
            case Node::Poly: {
                const auto count = static_cast<int64_t>(n.children.size());
                if (count == 0) return;
                for (int i = 0; i < n.n; ++i) {
                    const int64_t stepNo = cycle * n.n + i;
                    run(*n.children[static_cast<size_t>(stepNo % count)], stepNo / count, t0 + d * i / n.n, t0 + d * (i + 1) / n.n, w0, w1,
                        chance, velocity);
                }
                return;
            }
            case Node::Velocity:
                // The mark nearest the note wins: [a b^]^0.3 plays a soft and b loud.
                run(*n.children[0], cycle, t0, t1, w0, w1, chance, n.velocity);
                return;
            case Node::Chance:
                run(*n.children[0], cycle, t0, t1, w0, w1, chance * n.chance, velocity);
                return;
        }
    }
};

}  // namespace

PatternNotes patternNotes(const std::string& text, double cycleQuarters, float velocity, PatternKey key) {
    PatternNotes r;
    if (text.size() > kMaxPatternText) {
        r.error = "A pattern is at most " + std::to_string(kMaxPatternText) + " characters";
        r.errorAt = static_cast<int>(kMaxPatternText);
        return r;
    }
    if (!(cycleQuarters >= 1.0 / 16.0) || !(cycleQuarters <= 1024.0)) {
        r.error = "A cycle lasts from a 64th note to 1024 quarters";
        return r;
    }
    NodePtr root;
    try {
        root = Parser(text, key).parse();
    } catch (const Fail& f) {
        r.error = f.what;
        r.errorAt = f.at;
        return r;
    }
    r.cycles = static_cast<int>(std::clamp<int64_t>(period(*root), 1, kMaxPatternCycles));
    Render render{r.notes, cycleQuarters};
    for (int c = 0; c < r.cycles; ++c) render.run(*root, c, c, c + 1.0, c, c + 1.0, 1.0f, std::clamp(velocity, 0.01f, 1.0f));
    // A note held across the end of the last cycle stops there, where the pattern starts again.
    const double end = r.cycles * cycleQuarters;
    for (auto& n : r.notes) n.length = std::max(1e-4, std::min(n.length, end - n.start));
    std::stable_sort(r.notes.begin(), r.notes.end(), [](const ClipNote& a, const ClipNote& b) {
        return a.start != b.start ? a.start < b.start : a.pitch < b.pitch;
    });
    r.ok = true;
    return r;
}

}  // namespace signalbox
