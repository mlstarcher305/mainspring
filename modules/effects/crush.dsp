// Signalbox Crush
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Makes a sound cheaper on purpose, the way old samplers and game consoles
// did: fewer steps of level (bits) and fewer samples a second (rate).
//
//   bits  how many bits each sample keeps: 16 is clean, 8 is gritty, 2 is a buzz
//   rate  samples a second: lower gives the ringing, metallic tones of an old sampler
//   mix   0 = the original only, 1 = the crushed sound only

declare name "Crush";
declare category "Distortion";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

bits = hslider("[1]bits", 8, 1, 16, 0.01) : glide(0.02);
rate = hslider("[2]rate [unit:Hz] [scale:log]", 12000, 200, 48000, 1) : glide(0.02);
mix  = hslider("[3]mix", 1, 0, 1, 0.01) : glide(0.02);

// Rounds to one of 2^bits levels between -1 and 1.
steps(x) = floor(x * half + 0.5) / half
with {
    half = pow(2, bits - 1);
};

// A counter that wraps `rate` times a second; the sound is caught each time
// it wraps and held until the next. At or above the real sample rate every
// sample is caught.
tick = (rate >= ma.SR) | (os.phasor(1, min(rate, ma.SR)) : wrapped)
with {
    wrapped(p) = p < p';
};
held(x) = x : ba.sAndH(tick);

// Both sides are caught on the same tick.
side = _ <: _, (held : steps) : mixed
with {
    mixed(dry, wet) = dry * (1 - mix) + wet * mix;
};

process = side, side;
