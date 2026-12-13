// Signalbox Harmony
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Sings along. It listens for the pitch of a voice or any one-note-at-a-time
// sound and adds up to two more voices a number of notes of the clock's key
// above or below, so a third above is major or minor as the key asks. The
// added voices land on the notes of the key even when the singer is a
// little off. It works on one note at a time: chords confuse it.
//
//   first     the first voice: how many notes of the key above (or below) the sound; 0 is off
//   second    the second voice, the same way
//   speed     how long a voice takes to reach a new note: 0 jumps, longer glides
//   wide      how far apart the two voices sit, left and right
//   mix       0 is the sound as it came, 1 only the added voices

declare name "Harmony";
declare category "Pitch and voice";
declare description "Adds one or two voices that sing along a third, a fifth or any number of notes away, staying in the clock's key";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// Filled in by Signalbox before every block from the track's own clock: the
// notes of the key as twelve bits (bit 0 is C), and the pitch of the A above
// middle C.
key = hslider("key [signalbox:key] [hidden:1]", 0, 0, 4095, 1);
a4  = hslider("a4 [signalbox:a4] [hidden:1]", 440, 300, 500, 0.01);

first  = hslider("[1]first [unit:notes]", 2, -7, 7, 1) : int;
second = hslider("[2]second [unit:notes]", 0, -7, 7, 1) : int;
speed  = hslider("[3]speed [unit:ms]", 30, 0, 400, 1);
wide   = hslider("[4]wide", 0.5, 0, 1, 0.01) : glide(0.02);
mix    = hslider("[5]mix", 0.5, 0, 1, 0.01) : glide(0.02);

// A clock with no key allows every semitone, and a voice then moves by
// semitones.
allowed = select2(key < 1, key, 4095) : int;
has(n) = (allowed >> ((n % 12 + 12) % 12)) & 1;

// The pitch of what comes in, as a note number with a fraction (69 is A).
// A rough tracker says about where the pitch is; that sets a low-pass which
// leaves little but the fundamental, and the time from one upward zero
// crossing of that to the next, measured to a fraction of a sample, is the
// period.
heard(x) = 69 + 12 * log(max(pitch, 20) / a4) / log(2)
with {
    rough = an.pitchTracker(4, 0.05, x);
    y = fi.highpass(1, 30, x) : fi.lowpass(2, max(60, min(3000, rough * 1.5)) : si.smoo);
    up = (y' <= 0) & (y > 0);
    part = select2(up, 0, 0 - y' / max(y - y', 0.000001));
    count = loop ~ _ with { loop(c) = select2(up', c + 1, 1); };
    before = ba.sAndH(up, part)';
    period = (count + part - before) : ba.sAndH(up);
    pitch = ma.SR / max(period, 2) : si.smooth(ba.tau2pole(0.01));
};

// The nearest note of the key: of the thirteen around the pitch, the allowed
// one that is least far away.
nearest(p) = par(i, 13, option(i - 6)) : closest(13) : (!, _)
with {
    base = int(floor(p + 0.5));
    option(d) = abs(base + d - p) + 100 * (1 - has(base + d)), base + d;
    closest(1) = _, _;
    closest(n) = (_, _), closest(n - 1) : better;
    better(da, na, db, nb) = select2(db < da, da, db), select2(db < da, na, nb);
};

// The note `k` notes of the key away from note `n`: walk a semitone at a
// time and count the allowed ones passed, up to two octaves. With nothing
// that far it stays on `n`.
away(n, k) = n + select2(k < 0, walk(1, k), 0 - walk(-1, 0 - k))
with {
    walk(dir, steps) = sum(d, 24, (d + 1) * (has(n + dir * (d + 1)) & (passed(dir, d + 1) == steps) & (steps > 0)));
    passed(dir, d) = sum(i, d, has(n + dir * (i + 1)));
};

// How far each voice is from the sound, in semitones. While the sound is
// too quiet to have a pitch the last answer stands.
moves(x) = voice(first), voice(second)
with {
    p = heard(x);
    home = nearest(p);
    loud = an.amp_follower_ar(0.005, 0.05, x) > 0.003;
    voice(k) = away(home, k) - p : ba.sAndH(loud) : si.smooth(ba.tau2pole(speed * 0.001) * (speed > 0));
};

sung(by, x) = ef.transpose(ma.SR * 0.04, ma.SR * 0.02, by, x);

process(l, r) = moves(in) : out
with {
    in = (l + r) * 0.5;
    on(k) = (k != 0) : si.smooth(ba.tau2pole(0.01));
    out(m1, m2) = l * (1 - mix) + (v1 * (0.5 + 0.5 * wide) + v2 * (0.5 - 0.5 * wide)) * mix,
                  r * (1 - mix) + (v1 * (0.5 - 0.5 * wide) + v2 * (0.5 + 0.5 * wide)) * mix
    with {
        v1 = sung(m1, in) * on(first);
        v2 = sung(m2, in) * on(second);
    };
};
