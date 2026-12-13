// Signalbox Spring
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A spring reverb, the kind in a guitar amplifier: a short, splashy tail with
// the "drip" a plucked note or a snare sets off, because a spring passes low
// notes sooner than high ones. Two springs of different lengths, one a side.
// The drip comes from a long chain of all-pass filters inside each spring's
// loop, after Julian Parker and Vesa Välimäki's spring models. For a smooth
// tail, use Plate or Reverb.
//
//   decay   how long the springs ring
//   drip    how much each pass smears a hit into a chirp: 0 is nearly an echo
//   size    how long the springs are: the gap between one splash and the next
//   tone    how bright the springs are; a real tank has nothing above 4 kHz or so
//   mix     0 = the sound as it came, 1 = only the springs

declare name "Spring";
declare category "Delay and reverb";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

decay = hslider("[1]decay [unit:s] [scale:log]", 2.5, 0.5, 8, 0.01) : glide(0.05);
drip  = hslider("[2]drip", 0.6, 0, 1, 0.01) : glide(0.05);
size  = hslider("[3]size", 0.5, 0, 1, 0.01) : glide(0.2);
tone  = hslider("[4]tone [unit:Hz] [scale:log]", 4000, 1000, 8000, 1) : glide(0.05);
mix   = hslider("[5]mix", 0.25, 0, 1, 0.01) : glide(0.02);

// One all-pass stage whose delay is `k` samples: everything passes at the same
// level, but the top of the spring's range comes out later than the bottom.
stages = 36;
k = max(1, int(ma.SR / 8000 + 0.5));
bend = 0.1 + 0.7 * drip;
stage = (+ : _) ~ (de.delay(64, k - 1) : *(0 - bend)) <: *(bend), de.delay(64, k) : +;
chirp = seq(i, stages, stage);

// Once round a spring of `ms` milliseconds; `turn` is about how long that
// takes with the chain's own delay, which sets how much to give back.
spring(ms) = (+ : chirp : de.fdelay(8192, ms * 0.001 * ma.SR * (0.6 + 0.8 * size))
                : fi.lowpass(2, tone) : fi.dcblockerat(90)) ~ *(back)
with {
    turn = ms * 0.001 * (0.6 + 0.8 * size) + stages * k / ma.SR;
    back = 0 - pow(10, -3 * turn / decay);  // turned over each time round, as a real spring does
};

tank = _, _ :> *(0.5) : fi.lowpass(2, tone) <: spring(37), spring(46.3);

process = _, _ <: (tank, _, _) : (\(wl, wr, l, r).(l * (1 - mix) + wl * mix, r * (1 - mix) + wr * mix));
