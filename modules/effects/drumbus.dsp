// Signalbox Drum Bus
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Everything a drum group usually wants, in one place. Put the drums in a
// group and this on the group: drive glues and thickens the whole kit,
// crunch roughens only the top (snare wires, hats), snap brings the start
// of every hit forward or tucks it back, and boom hangs a low note under
// the kick that rings on after it, tuned to the song.
//
//   drive   how hard the whole kit is pushed into a soft ceiling
//   crunch  grit on the top end only; the low end stays clean
//   snap    the start of each hit: up is punchier, down is softer
//   boom    how much of the low ring under the kick there is
//   tune    the pitch of the boom
//   decay   how long the boom rings
//   damp    takes the very top off, after everything else
//   level   output level in dB

declare name "Drum Bus";
declare category "Dynamics";
declare description "One effect for a drum group: drive to glue it, crunch on the top, snap for the start of each hit and a tuned boom that rings under the kick";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

drive  = hslider("[1]drive", 0.2, 0, 1, 0.01) : glide(0.02);
crunch = hslider("[2]crunch", 0, 0, 1, 0.01) : glide(0.02);
snap   = hslider("[3]snap", 0, -1, 1, 0.01) : glide(0.02);
boom   = hslider("[4]boom", 0, 0, 1, 0.01) : glide(0.02);
tune   = hslider("[5]tune [unit:Hz]", 55, 30, 120, 0.1) : glide(0.02);
decay  = hslider("[6]decay", 0.5, 0, 1, 0.01) : glide(0.02);
damp   = hslider("[7]damp [unit:Hz] [scale:log]", 20000, 2000, 20000, 1) : glide(0.02);
level  = hslider("[8]level [unit:dB]", 0, -24, 12, 0.1) : ba.db2linear : glide(0.02);

// Drive: a soft ceiling the kit is pushed into, turned down again by about
// what the push added so the knob changes the feel more than the volume.
// It fades in over the first tenth of the knob, so 0 is the sound untouched.
pushed(x) = x * (1 - w) + ma.tanh(x * k) / pow(k, 0.7) * w
with {
    k = 1 + 7 * drive;
    w = min(1, drive * 10);
};

// Crunch: what is above about 1.5 kHz is taken out, bent hard and put back
// in place of itself, so cymbals and snare wires roughen and the kick's
// body is not touched.
rough(x) = x + crunch * (bent - top)
with {
    top = x : fi.highpass(1, 1500);
    bent = ma.tanh(top * 9) * 0.3;
};

// Boom: the low end of the kit rings a narrow band at `tune`, which sings
// on after each kick for longer the higher `decay` is.
ringing(x) = x + boom * 1.6 * (x : fi.lowpass(1, 150) : fi.resonbp(tune, q, 1 / sqrt(q)))
with {
    q = 3 + 37 * decay * decay;
};

// The very top comes off last. Fully open it is left out altogether.
topOff(x) = select2(damp > 19900, x : fi.lowpass(1, min(damp, ma.SR * 0.45)), x);

process(l, r) = one(l), one(r)
with {
    // Snap: the same three-follower idea as the Transient effect, with one
    // knob. During a hit's start the quick follower is ahead of the slow one.
    loud = max(abs(l), abs(r));
    quick = loud : an.amp_follower_ar(0.001, 0.06);
    rising = loud : an.amp_follower_ar(0.04, 0.06);
    start = (quick - rising) / max(quick, 1e-5) : max(0) : min(1);
    g = ba.db2linear(snap * 9 * start) : si.smooth(ba.tau2pole(0.002) * 1');
    one(x) = x * g : ringing : pushed : rough : topOff : *(level);
};
