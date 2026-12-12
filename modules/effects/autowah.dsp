// Signalbox Auto Wah
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A filter that opens when you play harder: each note says "wah" on its own.
// The louder the sound coming in, the higher a resonant peak moves.
//
//   sensitivity  how easily the filter opens; turn up for quiet sounds
//   low          where the peak rests while it is quiet
//   range        how far it can open, in octaves
//   resonance    how sharp the peak is
//   attack       how fast it opens
//   release      how fast it falls back
//   direction    0 = opens when louder, 1 = closes when louder
//   mix          0 = the original only, 1 = the filtered sound only

declare name "Auto Wah";
declare category "EQ and filter";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

sensitivity = hslider("[1]sensitivity [unit:dB]", 12, -12, 36, 0.1) : ba.db2linear;
low         = hslider("[2]low [unit:Hz] [scale:log]", 300, 80, 2000, 1) : glide(0.03);
range       = hslider("[3]range [unit:oct]", 3, 0, 5, 0.01) : glide(0.03);
resonance   = hslider("[4]resonance", 0.6, 0, 1, 0.01) : glide(0.03);
attack      = hslider("[5]attack [unit:ms]", 10, 1, 200, 0.1) * 0.001;
release     = hslider("[6]release [unit:ms]", 150, 10, 2000, 1) * 0.001;
direction   = nentry("[7]direction [style:menu{'Opens':0;'Closes':1}]", 0, 0, 1, 1);
mix         = hslider("[8]mix", 1, 0, 1, 0.01) : glide(0.02);

// How loud it is now, 0 to 1, from the louder side.
loud(l, r) = max(abs(l), abs(r)) : an.amp_follower_ar(attack, release) : *(sensitivity) : min(1);

q = 1 + resonance * 11;

process(l, r) = wah(l), wah(r)
with {
    amount = loud(l, r);
    open = select2(direction, amount, 1 - amount);
    turn = low * pow(2, range * open) : max(20) : min(ma.SR * 0.45);
    // A low-pass with a peak, as a wah pedal has; the soft ceiling tames the peak.
    wah(x) = x * (1 - mix) + (x : fi.resonlp(turn, q, 1) : ma.tanh) * mix;
};
