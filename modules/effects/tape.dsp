// Tape: saturation, wow and a softer top end, as an effect for any track.
// SPDX-License-Identifier: MIT
//
// Three things tape does to sound, kept simple enough to read and change:
//   drive  pushes the signal into soft saturation (tanh), louder = warmer
//   wow    a slow, uneven wobble in pitch, from a gently moving delay
//   tone   rolls off the top end, as tape heads do

declare name "Tape";
declare category "Distortion";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

drive = hslider("[1]drive", 0.35, 0, 1, 0.01) : glide(0.02);
wow   = hslider("[2]wow", 0.2, 0, 1, 0.01) : glide(0.05);
tone  = hslider("[3]tone", 0.6, 0, 1, 0.01) : glide(0.05);

// Saturation. Most of the gain that pushes the sound into the tape is taken
// back afterwards, so turning drive up thickens the sound more than it
// raises it.
saturate(x) = ma.tanh(x * k) / pow(k, 0.75) with { k = 1 + drive * 6; };

// Wow: two slow sines at unrelated rates move a short delay, so the pitch
// drifts without an obvious repeating cycle. Up to about 1.5 ms of movement.
wobble = 0.65 * os.osc(0.55) + 0.35 * os.osc(1.37);
delaySamples = (0.003 + wow * 0.0015 * wobble) * ma.SR;
wowed = de.fdelay(4096, delaySamples);

// Tone: a gentle low-pass from 3 kHz (dark) to 18 kHz (open).
toned = fi.lowpass(2, 3000 + tone * 15000);

channel = saturate : wowed : toned;
process = channel, channel;
