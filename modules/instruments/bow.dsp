// Signalbox Bow
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A single bowed string: violin, viola, cello or double bass. The bow
// drags the string into a buzzing, saw-like wave; the wooden body then
// rings at its own pitches whatever note is played, which is what makes a
// cello sound like a cello on every string. Notes start as the bow gets
// going, a vibrato comes in on long notes, and a little rosin scratch
// rides along. Up to 4 notes at once.
//
//   body      which instrument's body the string sits on
//   bow       how hard the bow is pressed: 0 soft and flute-like, 1 hard and edgy
//   scratch   how much of the bow's own noise is heard
//   vibrato   how deep the vibrato on a held note is
//   wait      how long a note is held before the vibrato comes in
//   attack    how fast the bow gets the string going
//   release   how long the string rings when the key comes up
//   volume    output level in dB

declare name "Bow";
declare category "Bowed";
declare description "A single bowed string on the body of a violin, viola, cello or double bass, with bow pressure, rosin scratch and a vibrato on long notes";
declare options "[midi:on][nvoices:4]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 440, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder leans on the bow,
// sliding up moves it toward the bridge, where the sound is thinner and
// edgier.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

body    = nentry("[1]body [style:menu{'Violin':0;'Viola':1;'Cello':2;'Double bass':3}]", 2, 0, 3, 1);
bow     = hslider("[2]bow", 0.5, 0, 1, 0.01);
scratch = hslider("[3]scratch", 0.3, 0, 1, 0.01);
vibrato = hslider("[4]vibrato", 0.5, 0, 1, 0.01);
wait    = hslider("[5]wait [unit:s]", 0.3, 0, 2, 0.01);
attack  = hslider("[6]attack [unit:s]", 0.08, 0.005, 2, 0.001);
release = hslider("[7]release [unit:s]", 0.25, 0.01, 4, 0.001);
volume  = hslider("[8]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// The vibrato: nothing for the first half of its rise, so short notes have
// none, then it grows to as much as a third of a semitone each way.
grown = en.asr(max(0.02, wait), 1, 0.03, gate) : *(2) : -(1) : max(0);
wobble = os.osc(5.6) * (vibrato * grown + 0.3 * pressure);
f = max(20, min(freq, ma.SR * 0.1)) * pow(2, wobble * 0.3 / 12);

// The string under the bow: a saw. A count that wraps is cheaper here than
// the library's.
turn = ((+(f / ma.SR) : \(x).(x - (x >= 1))) ~ _)';
saw = 2 * turn - 1;

// How hard the bow leans: a soft bow lets only the bottom of the wave
// through, a hard one all of its buzz.
lean = max(0, min(1, bow * (0.6 + 0.4 * gain) + 0.4 * pressure + timbre));
string = saw : fi.lowpass(1, min(f * (2 + 20 * lean * lean), ma.SR * 0.4));

// Rosin: noise that roughens the wave a little, and more as a note starts.
held = en.asr(attack, 1, release, gate);
grip = en.ar(0.005, 0.12, gate);
rosin = no.noise : fi.resonbp(min(f * 6, ma.SR * 0.3), 1.5, 1) : *(scratch * (0.12 + 0.5 * grip));

// The body: the same few rings on every note, lower for the bigger
// instruments. Some of the string comes through as it is.
size = ba.selectn(4, body, 1, 0.75, 0.42, 0.21);
wood = _ <: *(0.5),
            ring(280 * size, 5, 1.2),
            ring(460 * size, 6, 1.0),
            ring(700 * size, 5, 0.7),
            (ring(min(2600 * size, ma.SR * 0.4), 2, 1.0) : *(0.3 + 0.7 * lean)) :> _
with {
    // A ring that lets its own pitch through `level` times as loud.
    ring(hz, sharp, level) = fi.resonbp(hz, sharp, level / sharp);
};

voice = (string * (1 + rosin * 3) + rosin) * held : wood;

process = voice * (0.35 + 0.65 * gain) * (1 + 0.4 * pressure) * 0.22;

// Runs once after all voices are mixed: the volume and a soft ceiling.
effect = *(volume) : ma.tanh <: _, _;
