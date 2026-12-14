// Signalbox Erode
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Wears a sound away. The sound goes through a very short delay whose
// length is shaken by noise or by a tone, thousands of times a second, so
// every pitch in it is smeared into a halo of hash around itself. Unlike a
// noise layer it is made out of the sound: silence stays silent, and the
// grit follows every hit. A little puts dirt on hats and snares; a lot
// with a tone gives the metallic buzz of a bad digital connection.
//
//   amount   how far the delay is shaken
//   shake    what shakes it: noise (both sides alike), wide noise (each side its own) or a tone
//   pitch    where the noise is centred, or the pitch of the tone
//   focus    how narrow the band of noise is
//   mix      how much of the worn sound against the sound that came in

declare name "Erode";
declare category "Distortion";
declare description "Wears a sound away: a very short delay shaken by noise or a tone, so every hit grows a halo of grit made out of itself and silence stays silent";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

amount = hslider("[1]amount", 0.3, 0, 1, 0.01) : glide(0.02);
shake  = nentry("[2]shake [style:menu{'Noise':0;'Wide noise':1;'Tone':2}]", 0, 0, 2, 1);
pitch  = hslider("[3]pitch [unit:Hz] [scale:log]", 5000, 200, 16000, 1) : glide(0.02);
focus  = hslider("[4]focus", 0.3, 0, 1, 0.01) : glide(0.02);
mix    = hslider("[5]mix", 1, 0, 1, 0.01) : glide(0.02);

hz = min(pitch, ma.SR * 0.42);

// What shakes the delay, between -1 and 1 or so: a band of noise around
// `pitch` (turned up as it gets narrower, so it shakes as far), or a tone.
band(n) = no.noises(2, n) : fi.resonbp(hz, q, 1) : *(1.4 * sqrt(q) * sqrt(ma.SR / (2 * ma.PI * hz))) : max(-2) : min(2)
with {
    q = 0.7 + 11 * focus * focus;
};
tone = ((+(hz / ma.SR) : \(x).(x - (x >= 1))) ~ _) * 2 * ma.PI : sin;
shaker(side) = select3(shake, band(0), band(side), tone);

// The delay is never longer than a millisecond, and at amount 0 it is no
// delay at all: the sound passes as it came.
worn(side, x) = x : de.fdelay(256, amount * amount * 0.00045 * ma.SR * (1 + 0.5 * shaker(side)));

process = (_ <: _ * (1 - mix), worn(0) * mix :> _), (_ <: _ * (1 - mix), worn(1) * mix :> _);
