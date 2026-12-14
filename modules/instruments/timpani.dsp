// Signalbox Timpani
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Kettledrums: the tuned drums at the back of an orchestra. A drum head
// alone has no clear pitch, but the air in the kettle under it pulls the
// ways the head moves into line: the main one, one a fifth above, one
// close to the octave and two more above that, which is why a timpani
// sings a note. Hit near the edge it rings and sings; hit in the middle it
// only thuds. Hold a key and roll it for the swell under a climax. Up to
// 6 notes at once.
//
//   mallet    from soft felt (round, no attack) to wood (hard and bright)
//   ring      how long a low A rings, in seconds
//   strike    where the head is hit: 0 near the edge (sings), 1 in the middle (thuds)
//   roll      holding a key repeats the stroke this fast; 0 = one stroke
//   release   how fast a hand stops the head when the key comes up
//   volume    output level in dB

declare name "Timpani";
declare category "Percussion";
declare description "Orchestral kettledrums that sing a note: soft felt or hard wood, edge or middle of the head, with a roll for held keys";
declare options "[midi:on][nvoices:6]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 110, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: sliding up makes that stroke harder.
timbre = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

mallet  = hslider("[1]mallet", 0.4, 0, 1, 0.01);
ring    = hslider("[2]ring [unit:s]", 3, 0.2, 10, 0.01);
strike  = hslider("[3]strike", 0.15, 0, 1, 0.01);
roll    = hslider("[4]roll [unit:Hz]", 0, 0, 16, 0.1);
release = hslider("[5]release [unit:s]", 0.6, 0.02, 5, 0.001);
volume  = hslider("[6]volume [unit:dB]", -6, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// The strokes: one as the key goes down, and with `roll` one more every so
// often while it is held.
count = (+(roll / ma.SR) : \(x).(x - (x >= 1))) ~ *(gate);
hit = gate * (1 - (roll > 0) * (count < count'));
struck = hit > hit';
since = (+(1 / ma.SR) : *(1 - struck)) ~ _;

force = 0.25 + 0.75 * gain;
hard = mallet + timbre : max(0) : min(1);
edge = 1 - strike;

// High drums ring for less time than low ones. A stroke starts over a few
// milliseconds with felt and at once with wood.
length = ring * (0.25 + 0.75 * edge) * pow(2, 0 - log(max(freq, 20) / 110) / log(2) / 2) : max(0.03) : min(20);
fade(t) = exp(0 - since * 6.9 / max(t, 0.01)) * (since > 0) * (1 - exp(0 - since / (0.0004 + 0.004 * (1 - hard))));

// A hard stroke stretches the head, so the pitch starts a little high and settles.
f = max(20, min(freq, ma.SR * 0.1)) * (1 + 0.012 * force * hard * exp(0 - since * 25));

// One way the head moves, at `times` the pitch of the note. Each has its
// own counter, started again by every stroke.
mode(times) = sin(2 * ma.PI * turn)
with {
    turn = ((+(times * f / ma.SR) : \(x).(x - (x >= 1))) ~ *(1 - struck))';
};

// The note and the four above it that the kettle lines up, then the
// thud of the whole head moving as one, which the middle of the head gives
// most of and which is gone almost at once.
top = (0.15 + 0.85 * hard) * edge;
tone = mode(1) * (0.4 + 0.6 * edge) * fade(length)
     + mode(1.5) * 0.55 * edge * fade(length * 0.8)
     + mode(1.99) * 0.4 * edge * (0.5 + 0.5 * hard) * fade(length * 0.6)
     + mode(2.44) * 0.3 * top * fade(length * 0.4)
     + mode(2.89) * 0.2 * top * fade(length * 0.3)
     + mode(0.85) * (0.3 + 0.9 * strike) * fade(0.09);

// The mallet landing: a short puff of noise, sharper with wood.
landing = no.noise : fi.lowpass(2, 300 + 5000 * hard * hard) : *(fade(0.012 + 0.02 * (1 - hard)) * (0.15 + 0.5 * hard));

held = en.asr(0.001, 1, release, gate);
process = (tone + landing) * force * held * 0.32;

// Runs once after all voices are mixed: the kettle (a low bloom), the
// volume, and a soft ceiling so a roll on two drums never hard-clips.
effect = fi.peak_eq(3, 90, 60) : *(volume) : ma.tanh <: _, _;
