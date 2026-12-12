// Signalbox Tune
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Pulls a voice or any one-note-at-a-time sound onto the notes of the
// clock's key. It listens for the pitch, finds the nearest note that is in
// the key (or in the chord of the moment, or any semitone) and moves the
// sound there. Slowly, it tidies a take; at once, it is the hard, stepping
// robot voice. It works on one note at a time: chords confuse it.
//
//   notes     which notes are allowed: the clock's key, the clock's chord, or every semitone
//   amount    how much of the way to the note the sound is moved
//   speed     how long it takes to get there: 0 jumps (the robot), longer glides
//   shift     moves everything by semitones on top, for a harmony when mixed with the original
//   mix       0 is the sound as it came, 1 only the tuned sound

declare name "Tune";
declare category "Pitch and voice";
declare description "Pitch correction: pulls a voice onto the notes of the clock's key or chord, gently or as a hard robot step";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// Filled in by Signalbox before every block from the track's own clock: the
// notes of the key and of the chord as twelve bits (bit 0 is C), and the
// pitch of the A above middle C.
key   = hslider("key [signalbox:key] [hidden:1]", 0, 0, 4095, 1);
chord = hslider("chord [signalbox:chord] [hidden:1]", 0, 0, 4095, 1);
a4    = hslider("a4 [signalbox:a4] [hidden:1]", 440, 300, 500, 0.01);

notes  = nentry("[1]notes [style:menu{'Key':0;'Chord':1;'Every semitone':2}]", 0, 0, 2, 1);
amount = hslider("[2]amount", 1, 0, 1, 0.01) : glide(0.02);
speed  = hslider("[3]speed [unit:ms]", 40, 0, 400, 1);
shift  = hslider("[4]shift [unit:st]", 0, -12, 12, 1);
mix    = hslider("[5]mix", 1, 0, 1, 0.01) : glide(0.02);

// The notes to land on. A clock with no key, or a moment with no chord,
// allows every semitone.
asked = ba.selectn(3, notes, key, chord, 4095);
allowed = select2(asked < 1, asked, 4095) : int;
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

// The nearest allowed note: of the thirteen around the pitch, the allowed
// one that is least far away.
nearest(p) = par(i, 13, option(i - 6)) : closest(13) : (!, _)
with {
    base = int(floor(p + 0.5));
    option(d) = abs(base + d - p) + 100 * (1 - has(base + d)), base + d;
    closest(1) = _, _;
    closest(n) = (_, _), closest(n - 1) : better;
    better(da, na, db, nb) = select2(db < da, da, db), select2(db < da, na, nb);
};

// How far to move, in semitones. While the sound is too quiet to have a
// pitch the last answer stands, so tails and breaths are not thrown about.
// At speed 0 the move is a step; otherwise it glides.
move(x) = (nearest(p) - p) * amount : ba.sAndH(loud) : si.smooth(ba.tau2pole(speed * 0.001) * (speed > 0))
with {
    p = heard(x);
    loud = an.amp_follower_ar(0.005, 0.05, x) > 0.003;
};

process(l, r) = side(l), side(r)
with {
    // One ear for both sides, so left and right move together.
    by = move((l + r) * 0.5) + shift;
    side(x) = x * (1 - mix) + ef.transpose(ma.SR * 0.04, ma.SR * 0.02, by, x) * mix;
};
