// Signalbox Pitch Shifter
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Moves the sound up or down in pitch without changing how long it lasts.
// It reads the sound back from a short delay at a different speed, in two
// overlapping grains that fade into each other so the joins do not click.
//
//   pitch     how far to move, in semitones (12 = an octave up)
//   fine      a further move in cents, for detuning and doubling
//   grain     how long each grain is: short follows fast playing but warbles
//             on low notes, long is smoother but smears hits
//   feedback  sends the result round again, so each repeat climbs or sinks further
//   mix       0 = the original only, 1 = the moved sound only

declare name "Pitch Shifter";
declare category "Pitch and voice";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

pitch    = hslider("[1]pitch [unit:st]", 7, -24, 24, 1);
fine     = hslider("[2]fine [unit:cents]", 0, -100, 100, 1);
grain    = hslider("[3]grain [unit:ms]", 60, 20, 200, 1) * 0.001;
feedback = hslider("[4]feedback", 0, 0, 0.9, 0.01) : glide(0.02);
mix      = hslider("[5]mix", 0.5, 0, 1, 0.01) : glide(0.02);

ratio = pow(2, (pitch + fine / 100) / 12) : glide(0.02);
// The grain length in samples.
length = grain * ma.SR : min(32000);

// Where the first grain is in its sweep of the delay, 0 to 1. Reading
// faster than the sound arrives shortens the delay, so it runs backwards
// for a move up. The second grain is always half a sweep away.
place = (+((1 - ratio) / length) : ma.frac) ~ _;

// One grain: loudest in the middle of its sweep and silent at the ends,
// where the delay jumps. Two of them half a sweep apart always add up to 1.
tap(p, x) = de.fdelay(32768, p * length, x) * (0.5 - 0.5 * cos(2 * ma.PI * p));

moved(x) = tap(place, x) + tap(ma.frac(place + 0.5), x);

side(x) = x * (1 - mix) + wet * mix
with {
    wet = (+(x) : moved) ~ *(feedback);
};

process = side, side;
