// Signalbox De-esser
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Turns down the sharp "s" and "t" sounds of a voice, or the fizz of a
// cymbal, and leaves everything else alone. The sound is split in two at
// `frequency`; when the top part gets louder than the threshold, only the
// top part is turned down. Both sides are turned down together.
//
//   frequency  where the split is; what is above it can be turned down
//   threshold  the top part is turned down when it is louder than this
//   range      the most it is ever turned down
//   release    how fast it comes back
//   listen     1 = hear only the top part, to find the right frequency

declare name "De-esser";
declare category "Dynamics";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

frequency = hslider("[1]frequency [unit:Hz] [scale:log]", 6000, 2000, 12000, 1) : glide(0.02);
threshold = hslider("[2]threshold [unit:dB]", -30, -60, 0, 0.1);
range     = hslider("[3]range [unit:dB]", 12, 0, 24, 0.1);
release   = hslider("[4]release [unit:ms]", 60, 10, 500, 1) * 0.001;
listen    = nentry("[5]listen [style:menu{'Off':0;'On':1}]", 0, 0, 1, 1);

// The two parts. Added back together they are as loud as the original at
// every pitch.
low  = fi.lowpassLR4(frequency);
high = fi.highpassLR4(frequency);

// How loud the top part is, in dB: the louder side, followed quickly up
// and at the release time down.
loudness(l, r) = max(abs(l), abs(r)) : an.amp_follower_ar(0.001, release) : max(1e-6) : ba.linear2db;

// How far the top part is turned down right now, in dB (0 or less). The
// device card shows it as a meter.
reductionDb(l, r) = loudness(l, r) - threshold : max(0) : min(range) : *(-1)
                  : hbargraph("[6]gain reduction [unit:dB]", -24, 0);

process(l, r) = out(l, hl), out(r, hr)
with {
    hl = l : high;
    hr = r : high;
    g = reductionDb(hl, hr) : ba.db2linear;
    out(x, h) = select2(listen > 0.5, (x : low) + h * g, h);
};
