// Signalbox Grains
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A granular delay: the sound is kept for a few seconds and played back as
// six overlapping grains, short slices that fade in and out. Each grain can
// be taken from a different moment, at a different pitch, backwards, and
// from a different side, so a plain delay turns into a cloud. With everything
// at zero it is a clean echo; turn things up from there.
//
//   size      how long each grain is
//   delay     how far back the grains are taken from
//   scatter   how much further back, at random, each grain may reach (up to a second)
//   pitch     grains play this many semitones up or down
//   reverse   the chance that a grain plays backwards
//   feedback  how much of the grains goes back in, to be cut into grains again
//   spread    how far from the centre each grain may land
//   mix       0 = the sound as it came, 1 = only the grains

declare name "Grains";
declare category "Delay and reverb";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

size     = hslider("[1]size [unit:ms] [scale:log]", 120, 20, 500, 1);
delay    = hslider("[2]delay [unit:ms]", 250, 0, 2000, 1);
scatter  = hslider("[3]scatter", 0, 0, 1, 0.01);
pitch    = hslider("[4]pitch [unit:st]", 0, -12, 12, 0.01);
reverse  = hslider("[5]reverse", 0, 0, 1, 0.01);
feedback = hslider("[6]feedback", 0, 0, 0.95, 0.01) : glide(0.05);
spread   = hslider("[7]spread", 0.5, 0, 1, 0.01);
mix      = hslider("[8]mix", 0.35, 0, 1, 0.01) : glide(0.02);

grains = 6;
room = 262144;  // samples kept: over five seconds at 48 kHz
clock = (+(1000 / size / ma.SR) : ma.frac) ~ _;

// One grain: where it is in its fade (0..1), and what was decided for it
// when it began, which then holds until it ends.
grain(i, x) = x : de.fdelay(room, back) : *(fade) <: *(sqrt(1 - place)), *(sqrt(1 + place))
with {
    at = ma.frac(clock + i / grains);
    begins = at < at';
    held = ba.sAndH(begins + (1 - 1'));  // also takes a value on the very first sample
    dice(k) = no.noise : @(17 * i + 5 * k + 1) : held;  // -1..1, its own for each grain and use
    length = size * 0.001 * ma.SR : held;
    speed = ba.semi2ratio(pitch) * ba.if(dice(1) * 0.5 + 0.5 < reverse, -1, 1) : held;
    start = delay * 0.001 * ma.SR + (dice(0) * 0.5 + 0.5) * scatter * ma.SR : held;
    // Playing faster or slower than the sound came in means moving through
    // what is kept: towards now when faster, further back when slower or backwards.
    travel = (1 - speed) * length;
    back = start + ba.if(travel >= 0, at * travel, (at - 1) * travel) : max(0) : min(room - 2);
    fade = sin(ma.PI * at) : \(s).(s * s);
    place = dice(2) * spread : held;
};

// Six fades, evenly staggered, always add up to three: so a third each, and
// with nothing turned up the grains join into the sound as it was, later.
cloud(x) = par(i, grains, grain(i, x)) :> *(1 / 3), *(1 / 3);
// What comes back in is kept under a soft ceiling, so pitched feedback cannot run away.
kept = (\(l, r, inl, inr).((inl + inr) * 0.5 + ma.tanh((l + r) * 0.5) * feedback : cloud)) ~ (_, _);

process = _, _ <: (kept, _, _) : (\(wl, wr, l, r).(l * (1 - mix) + wl * mix, r * (1 - mix) + wr * mix));
