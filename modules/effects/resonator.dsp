// Signalbox Resonator
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Four tuned strings that ring when the sound passes through them, so drums,
// noise or speech come out singing a chord. Each string is a short delay
// that feeds back into itself; its length sets its pitch.
//
//   note    the chord's lowest note, as a key number (60 = middle C)
//   chord   which four notes ring: 0 = octaves, 1 = fifths, 2 = major,
//           3 = minor, 4 = fourth and fifth, 5 = seventh, 6 = minor seventh
//   decay   how long the strings ring
//   tone    0 = dull strings whose top fades first, 1 = bright
//   spread  0 = all four in the middle, 1 = two a side
//   mix     0 = the original only, 1 = the strings only

declare name "Resonator";
declare category "Pitch and voice";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

note   = hslider("[1]note", 48, 24, 84, 1);
chord  = nentry("[2]chord [style:menu{'Octaves':0;'Fifths':1;'Major':2;'Minor':3;'Fourth and fifth':4;'Seventh':5;'Minor seventh':6}]", 2, 0, 6, 1);
decay  = hslider("[3]decay [unit:s]", 2, 0.1, 10, 0.01);
tone   = hslider("[4]tone", 0.6, 0, 1, 0.01);
spread = hslider("[5]spread", 0.7, 0, 1, 0.01) : glide(0.02);
mix    = hslider("[6]mix", 0.5, 0, 1, 0.01) : glide(0.02);

// Semitones above the note for each of the four strings, by chord.
step(0) = 0;
step(1) = ba.selectn(7, chord, 12, 7, 4, 3, 5, 4, 3);
step(2) = ba.selectn(7, chord, 24, 12, 7, 7, 7, 7, 7);
step(3) = ba.selectn(7, chord, 36, 19, 12, 12, 12, 10, 10);

// How much of the last sample the damping keeps: none when bright.
damp = 0.7 * (1 - tone);

// One string. What comes back is a little quieter each time round, so it
// has faded by 60 dB after `decay` seconds; the damping takes more off the
// top. The delay is shortened by what the damping and the loop itself add,
// so the string stays in tune.
string(n) = *(0.25) : (+ ~ (de.fdelay(8192, length) : si.smooth(damp) : *(back)))
with {
    hz = ba.midikey2hz(note + step(n)) : glide(0.02);
    length = ma.SR / hz - 1 - damp / (1 - damp) : max(1) : min(8190);
    back = pow(0.001, 1 / (hz * decay)) : min(0.9999);
};

// Strings 0 and 2 lean left, 1 and 3 lean right.
process(l, r) = out(l, left), out(r, right)
with {
    in = (l + r) * 0.5;
    s(n) = in : string(n);
    near = 0.5 + 0.5 * spread;
    far = 0.5 - 0.5 * spread;
    left = (s(0) + s(2)) * near + (s(1) + s(3)) * far;
    right = (s(0) + s(2)) * far + (s(1) + s(3)) * near;
    // A soft ceiling, because a note that matches a string rings very loud.
    out(x, wet) = x * (1 - mix) + ma.tanh(wet) * mix;
};
