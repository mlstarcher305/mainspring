// Signalbox Flute
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Blown pipes: flute, recorder, pan pipes, ocarina, whistle. A pipe gives a
// nearly pure tone with a few partials above it, and with it comes the
// sound of the breath itself: air hissing at the pitch of the note, and a
// puff as each note starts. A vibrato comes in on long notes, as a
// player's would. Up to 6 notes at once.
//
//   bright    how much there is above the note itself: 0 is an ocarina, 1 a metal flute blown hard
//   hollow    which partials: 0 all of them (flute), 1 only the odd ones (recorder, pan pipe)
//   breath    how much air is heard along with the note
//   chiff     how strong the puff at the start of each note is
//   vibrato   how deep the vibrato on a held note is
//   wait      how long a note is held before the vibrato comes in
//   attack    how fast a note starts
//   release   how fast a note stops when the key comes up
//   volume    output level in dB

declare name "Flute";
declare category "Wind";
declare description "Blown pipes: flute, recorder, pan pipes, ocarina and whistle, with breath, a puff at the start of each note and a vibrato on long ones";
declare options "[midi:on][nvoices:6]";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 440, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder blows harder (louder,
// more air, deeper vibrato); sliding up brightens the note.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

bright  = hslider("[1]bright", 0.4, 0, 1, 0.01);
hollow  = hslider("[2]hollow", 0, 0, 1, 0.01);
breath  = hslider("[3]breath", 0.3, 0, 1, 0.01);
chiff   = hslider("[4]chiff", 0.4, 0, 1, 0.01);
vibrato = hslider("[5]vibrato", 0.3, 0, 1, 0.01);
wait    = hslider("[6]wait [unit:s]", 0.35, 0, 2, 0.01);
attack  = hslider("[7]attack [unit:s]", 0.05, 0.005, 1, 0.001);
release = hslider("[8]release [unit:s]", 0.15, 0.01, 3, 0.001);
volume  = hslider("[9]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// The vibrato: nothing for the first half of its rise, so short notes have
// none, then it grows. A flute's vibrato moves the pitch less than a
// string's: a third of a semitone at most, and the level with it.
grown = en.asr(max(0.02, wait), 1, 0.03, gate) : *(2) : -(1) : max(0);
wobble = os.osc(5.2) * (vibrato * grown + 0.4 * pressure);

f = max(20, min(freq, ma.SR * 0.1)) * pow(2, wobble * 0.33 / 12);

// How hard the pipe is blown: a hard note has more above it.
blown = max(0, min(1, bright * (0.5 + 0.5 * gain) + timbre + 0.3 * pressure));
all = 1 - hollow;
tone = os.osc(f) + blown * (0.45 * all * os.osc(2 * f) + 0.28 * os.osc(3 * f) + 0.12 * all * os.osc(4 * f) + 0.08 * os.osc(5 * f));

// Air: noise that rings at the note and at the partial above it, so it
// hisses in tune. The puff is a short burst of the same as a note starts.
air = no.noise <: fi.resonbp(f, 12, 1), fi.resonbp(min(2 * f * (1 + hollow * 0.5), ma.SR * 0.4), 8, 0.5) :> *(0.25);
held = en.asr(attack, 1, release, gate);
puff = en.ar(0.003, 0.07, gate);

voice = tone * held * (1 + 0.15 * wobble) + air * (breath * (1 + pressure) * held + chiff * 2.5 * puff);

process = voice * (0.35 + 0.65 * gain) * (1 + 0.5 * pressure) * 0.48;

// Runs once after all voices are mixed: the volume and a soft ceiling so
// big chords never hard-clip.
effect = *(volume) : ma.tanh <: _, _;
