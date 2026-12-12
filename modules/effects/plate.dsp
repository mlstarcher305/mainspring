// Signalbox Plate
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The dense, bright, even wash of a plate reverb: no room, no early echoes,
// just a tail that starts at once and fades smoothly. The classic choice for
// voices and snares. Built on Jon Dattorro's plate design (re.dattorro_rev in
// the Faust libraries, by Jakob Zerbian, STK-4.3 licence). For a room or a
// hall, use Reverb instead.
//
//   predelay  a gap before the tail starts, which keeps a voice in front of it
//   length    how long the tail rings: 0 is a short splash, 1 goes on and on
//   damping   how fast the top of the tail dies: more is darker
//   tone      how bright the sound going into the plate is
//   low cut   takes the bottom out of the tail so it does not cloud the mix
//   mix       0 = the sound as it came, 1 = only the plate

declare name "Plate";
declare category "Delay and reverb";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

predelay = hslider("[1]predelay [unit:ms]", 10, 0, 150, 1) : glide(0.05);
length   = hslider("[2]length", 0.5, 0, 1, 0.01) : glide(0.05);
damping  = hslider("[3]damping", 0.3, 0, 1, 0.01) : glide(0.05);
tone     = hslider("[4]tone", 0.8, 0, 1, 0.01) : glide(0.05);
lowCut   = hslider("[5]low cut [unit:Hz] [scale:log]", 120, 20, 800, 1) : glide(0.05);
mix      = hslider("[6]mix", 0.25, 0, 1, 0.01) : glide(0.02);

wait = de.fdelay(8192, predelay * 0.001 * ma.SR);
// How much comes back round the plate each time, kept under 1 so it always dies away.
back = 0.3 + 0.67 * length;
plate = wait, wait : re.dattorro_rev(0, 0.2 + 0.7995 * tone, 0.75, 0.625, back, 0.7, 0.5, damping * 0.85)
        : fi.highpass(1, lowCut), fi.highpass(1, lowCut);

process = _, _ <: (plate, _, _) : (\(wl, wr, l, r).(l * (1 - mix) + wl * mix, r * (1 - mix) + wr * mix));
