// Signalbox Fuzz
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A fuzz box: the sound is pushed so far into a hard ceiling that it comes
// out nearly square, thick and buzzing, and holds its level as a note fades.
// `octave` folds the wave over so a note an octave up sings on top of it,
// `sputter` starves it so quiet notes break up and cut out, like a pedal on
// a dying battery, and `tone` goes from a dark wall to a thin rasp with the
// middle scooped out in between.
//
//   fuzz     how hard the sound is pushed, in dB
//   octave   how much of the folded-over wave is mixed in: the octave above
//   sputter  notes quieter than this break up and cut out
//   tone     0 = dark, 0.5 = scooped, 1 = thin and bright
//   level    output level in dB
//   mix      0 = the original only, 1 = the fuzz only

declare name "Fuzz";
declare category "Distortion";
declare description "Fuzz box: a nearly square, buzzing wall of sound with an octave above on top, a sputter that cuts quiet notes out, and a scooped tone";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

fuzz    = hslider("[1]fuzz [unit:dB]", 36, 6, 60, 0.1) : glide(0.02);
octave  = hslider("[2]octave", 0, 0, 1, 0.01) : glide(0.02);
sputter = hslider("[3]sputter", 0, 0, 1, 0.01) : glide(0.02);
tone    = hslider("[4]tone", 0.5, 0, 1, 0.01) : glide(0.03);
level   = hslider("[5]level [unit:dB]", -6, -30, 12, 0.1) : glide(0.02);
mix     = hslider("[6]mix", 1, 0, 1, 0.01) : glide(0.02);

// The ceiling: flat on top, a little lower underneath, as a transistor
// leaves it, with the corners only just rounded.
ceiling(x) = max(-0.8, min(1, x)) : fi.lowpass(1, min(9000, ma.SR * 0.45));

// Folding the wave over (every dip becomes a peak) doubles its pitch.
folded(x) = x * (1 - octave) + (abs(x) * 2 - 1.2 * loudness(x)) * octave
with {
    loudness = abs : si.smooth(ba.tau2pole(0.02));
};

// Under the sputter's threshold the sound is shut off; just over it, it is
// only part open, so a fading note crackles before it goes.
starved(x) = x * open
with {
    loud = x : an.amp_follower_ar(0.001, 0.03);
    under = 0.25 * sputter * sputter;
    open = (loud - under) / (under * 0.6 + 0.00001) : max(0) : min(1);
};

// Dark at one end, thin at the other, and both a little in the middle,
// which leaves a dip where the two meet.
voiced = _ <: fi.lowpass(2, 500) * (1 - tone) * 0.7, fi.highpass(2, 1400) * tone * 0.7 :> _;

box = fi.highpass(1, 60) : starved : folded : *(ba.db2linear(fuzz)) : ceiling : fi.dcblocker : voiced;

side = _ <: _, box : (\(dry, wet).(dry * (1 - mix) + wet * mix * ba.db2linear(level)));

process = side, side;
