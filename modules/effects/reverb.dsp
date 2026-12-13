// Signalbox Reverb
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A stereo room/hall reverb built on Fons Adriaensen's zita-rev1 design
// (re.zita_rev1_stereo in the Faust libraries, MIT-style STK-4.3 licence).
// It splits the tail into low, middle and high bands that can die away at
// different speeds: a long low end sounds like a big stone hall, a short
// high end sounds like a soft, furnished room.

declare name "Reverb";
declare category "Delay and reverb";
declare description "A stereo room or hall reverb whose low, middle and high parts can fade at different speeds.";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
// (1' is 0 on the very first sample and 1 after that.)
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// How long the tail takes to fade by 60 dB in the middle frequencies.
decay    = hslider("[1]decay [unit:s]", 2.2, 0.2, 12, 0.01);
// Low end decays this many times longer (>1) or shorter (<1) than the middle.
lowRatio = hslider("[2]low decay ratio", 1.3, 0.3, 3, 0.01);
// Above this frequency the tail dies quickly: lower = darker, softer room.
damping  = hslider("[3]damping [unit:Hz] [scale:log]", 6000, 1500, 20000, 1);
// Gap before the reverb starts, which makes a room sound bigger.
predelay = hslider("[4]predelay [unit:ms]", 20, 20, 100, 1);
mix      = hslider("[5]mix", 0.25, 0, 1, 0.01) : glide(0.02);

// The crossover between the "low" and "middle" bands.
lowFreq = 200;

reverb = re.zita_rev1_stereo(predelay, lowFreq, min(damping, ma.SR * 0.45),
                             decay * lowRatio, decay, 192000);

process = _, _ <: (reverb, _, _) : (\(wl, wr, l, r).(l * (1 - mix) + wl * mix, r * (1 - mix) + wr * mix));
