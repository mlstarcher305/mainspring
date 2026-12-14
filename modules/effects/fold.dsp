// Signalbox Fold
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A wavefolder. Where a fuzz flattens the top of a wave, this folds it back
// down, and a louder wave is folded again and again. A plain tone grows a
// glassy, bell-like set of overtones that moves as the playing gets louder
// and softer, the west coast synthesizer sound.
//
//   fold      how hard the sound is pushed into the folds
//   symmetry  off centre, the two halves fold differently and the octave above appears
//   tone      overtones above this are taken off
//   level     output level in dB
//   mix       folded sound against the original

declare name "Fold";
declare category "Distortion";
declare description "Wavefolder: folds the tops of the wave back down for glassy, bell-like overtones that move with how loud you play";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

amount   = hslider("[1]fold", 0.4, 0, 1, 0.01) : glide(0.02);
symmetry = hslider("[2]symmetry", 0, -1, 1, 0.01) : glide(0.02);
tone     = hslider("[3]tone [unit:Hz] [scale:log]", 9000, 200, 18000, 1) : glide(0.02);
level    = hslider("[4]level [unit:dB]", 0, -24, 12, 0.1) : ba.db2linear : glide(0.02);
mix      = hslider("[5]mix", 1, 0, 1, 0.01) : glide(0.02);

// A sine as the folding curve: gentle rounding at 1, and each further
// half turn is one more fold. The lean moves the wave off the middle of it.
push = 1 + 11 * amount * amount;
lean = symmetry * ma.PI / 4;
// Off centre the wave reaches further one way; `room` keeps it inside full
// scale, with a little over for what the filters add at the edges.
room = 0.32 / (1 + abs(sin(lean)));
folded(x) = (sin(x * push * ma.PI / 2 + lean) - sin(lean)) * room : fi.dcblocker : fi.lowpass(2, min(tone, ma.SR * 0.45));

one(x) = x * (1 - mix) + folded(x) * mix * level;

process = one, one;
