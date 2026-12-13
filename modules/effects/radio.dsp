// Signalbox Radio
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The sound of a small speaker: a telephone, a transistor radio, a megaphone,
// a voice over an intercom. Everything under and over a band is cut away,
// what is left is pushed until the little speaker rattles, a honk sits in
// the middle of the band, and some static can run underneath. The static is
// made here, so it is there when the track is silent too.
//
//   low     nothing under this gets through
//   high    nothing over this gets through
//   honk    a boxy peak in the middle of the band: the horn of a megaphone
//   drive   how hard the small speaker is pushed
//   static  hiss from the air, heard through the same speaker
//   mono    1 = one speaker, as these things are; 0 keeps left and right apart
//   level   output level in dB
//   mix     the speaker's sound against the original

declare name "Radio";
declare category "EQ and filter";
declare description "A small speaker: telephone, transistor radio, megaphone or intercom, with a narrow band, a honk, drive and static";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

low   = hslider("[1]low [unit:Hz] [scale:log]", 400, 80, 2000, 1) : glide(0.02);
high  = hslider("[2]high [unit:Hz] [scale:log]", 3200, 800, 12000, 1) : glide(0.02);
honk  = hslider("[3]honk", 0.3, 0, 1, 0.01) : glide(0.02);
drive = hslider("[4]drive", 0.3, 0, 1, 0.01) : glide(0.02);
hiss  = hslider("[5]static", 0, 0, 1, 0.01) : glide(0.05);
mono  = hslider("[6]mono", 1, 0, 1, 0.01) : glide(0.02);
level = hslider("[7]level [unit:dB]", 0, -24, 12, 0.1) : ba.db2linear : glide(0.02);
mix   = hslider("[8]mix", 1, 0, 1, 0.01) : glide(0.02);

// The top of the band is always above the bottom.
top = max(high, low * 1.5) : min(ma.SR * 0.45);
middle = sqrt(low * top);

// Pushed into a soft ceiling, and turned down again by part of what it was
// turned up, so more drive is rougher more than it is louder.
push = 1 + 24 * drive * drive;
rattle(x) = ma.tanh(x * push) / pow(push, 0.6);

speaker = fi.highpass(3, low) : rattle : fi.lowpass(3, top) : fi.peak_eq(14 * honk, middle, middle * 0.7);

air(i) = no.noises(2, i) * hiss * 0.08;

process(l, r) = l * (1 - mix) + wl * mix * level, r * (1 - mix) + wr * mix * level
with {
    m = (l + r) * 0.5;
    wl = l * (1 - mono) + m * mono + air(0) : speaker;
    wr = r * (1 - mono) + m * mono + air(1) : speaker;
};
