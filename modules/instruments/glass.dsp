// Signalbox Glass
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Glass and metal made to sing: a wet finger round the rim of a wine
// glass, a glass harmonica, a singing bowl. The note swells in slowly, is
// nearly pure, and wavers as two edges of the rim that are a hair apart in
// pitch drift against each other; under it is the faint hiss of the finger
// rubbing. A bowl can be struck first and then left to sing, and it rings
// on long after the key comes up. Up to 8 notes at once.
//
//   swell     how long the note takes to come in under the finger
//   ring      how long it rings on after the key comes up
//   shimmer   how fast the note wavers between the two sides
//   rub       how much of the finger on the rim is heard
//   strike    how hard the glass is tapped as the note starts
//   bright    how much of the glass's higher pitches there is
//   volume    output level in dB

declare name "Glass";
declare category "Pad";
declare description "Singing glass and bowls: pure notes that swell in, waver between the sides and ring on, with a finger on the rim or a tap to start";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 440, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder rubs harder (louder,
// more of the finger); sliding up brings out the higher pitches.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

swell   = hslider("[1]swell [unit:s]", 0.5, 0.02, 4, 0.01);
ring    = hslider("[2]ring [unit:s]", 3, 0.05, 12, 0.01);
shimmer = hslider("[3]shimmer", 0.4, 0, 1, 0.01);
rub     = hslider("[4]rub", 0.3, 0, 1, 0.01);
strike  = hslider("[5]strike", 0.15, 0, 1, 0.01);
bright  = hslider("[6]bright", 0.3, 0, 1, 0.01);
volume  = hslider("[7]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

struck = gate > gate';
since = (+(1 / ma.SR) : *(1 - struck)) ~ _;
played = gate : max ~ _;

f = max(20, min(freq, ma.SR * 0.08));
force = (0.35 + 0.65 * gain) * (1 + 0.4 * pressure);
top = bright + timbre : max(0) : min(1);

// The two sides are up to four cycles a second apart, half each way.
apart = shimmer * shimmer * 4;
turn(hz) = ((+(hz / ma.SR) : \(x).(x - (x >= 1))) ~ *(1 - struck))';
sine(hz) = sin(2 * ma.PI * turn(hz));

// The finger brings the note in slowly and keeps it going; let go and the
// glass rings on by itself.
sung = en.asr(swell, 1, ring, gate);
// A tap sets the glass ringing at once, the higher pitches most, and they die away first.
tap(t) = strike * exp(0 - since * 6.9 / t) * (since > 0) * (1 - exp(0 - since * 3000)) * played;

// A glass rings at its note and at pitches above that are not whole multiples of it.
side(detune) = sine(f + detune) * (sung + tap(ring * 0.7))
             + sine(f * 2.32 + detune * 2) * (0.25 * top * sung + (0.3 + 0.5 * top) * tap(ring * 0.25))
             + sine(f * 4.25 + detune * 3) * (0.08 * top * sung + (0.15 + 0.4 * top) * tap(ring * 0.08));

// The finger: a hiss around the note that comes and goes as it slips and grips.
finger(n) = no.noises(2, n) : fi.resonbp(min(f * 2, ma.SR * 0.4), 3, 1)
          : *(rub * (1 + pressure) * 0.5 * gate : si.smooth(0.999)) : *(0.6 + 0.4 * os.osc(3.3 + n));

process = (side(0 - apart / 2) + finger(0)) * force * 0.42, (side(apart / 2) + finger(1)) * force * 0.42;

// Runs once after all voices are mixed: the volume and a soft ceiling.
effect = *(volume), *(volume) : ma.tanh, ma.tanh;
