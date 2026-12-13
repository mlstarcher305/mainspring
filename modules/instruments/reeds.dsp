// Signalbox Reeds
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Free reeds: accordion, harmonica, melodica, harmonium. A reed buzzes at
// one steady pitch with a bright, even tone, and the character comes from
// how many reeds sound on each key: a second one a little sharp for the
// beating musette of a French accordion, one an octave below for body, one
// an octave above for bite. A bend pulls each note up from under its pitch
// like a harmonica, and a shake is the bellows or the cupped hand.
// Up to 8 notes at once.
//
//   tone     how bright the reeds are
//   musette  a second reed a little sharp: the beating gets faster as it goes up
//   low      a reed an octave below
//   high     a reed an octave above
//   speak    how long a reed takes to start sounding
//   bend     how far under the pitch each note starts
//   shake    how deep the bellows shake or the hand tremolo is
//   nasal    a small, boxy body: harmonica and melodica
//   release  how fast a note stops when the key comes up
//   volume   output level in dB

declare name "Reeds";
declare category "Wind";
declare description "Free reeds: accordion with a beating musette, harmonica with bends, melodica and harmonium";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder is more air (louder and
// brighter); sliding up brightens the note.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

tone    = hslider("[01]tone", 0.6, 0, 1, 0.01);
musette = hslider("[02]musette", 0.4, 0, 1, 0.01);
low     = hslider("[03]low", 0.3, 0, 1, 0.01);
high    = hslider("[04]high", 0, 0, 1, 0.01);
speak   = hslider("[05]speak [unit:s]", 0.04, 0.005, 0.5, 0.001);
bend    = hslider("[06]bend", 0, 0, 1, 0.01);
shake   = hslider("[07]shake", 0, 0, 1, 0.01);
nasal   = hslider("[08]nasal", 0, 0, 1, 0.01);
release = hslider("[09]release [unit:s]", 0.08, 0.01, 2, 0.001);
volume  = hslider("[10]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// A bent note starts up to a semitone and a half under and comes up to
// pitch in about a fifth of a second.
found = en.asr(0.2, 1, 0.5, gate);
f = max(20, min(freq, ma.SR * 0.1)) * pow(2, (0 - 1.5 * bend * (1 - found)) / 12);

// The second reed comes in over the first quarter of the knob, and from 3
// to 25 cents sharp over the whole of it.
second = min(1, musette * 4);
sharp = pow(2, (3 + 22 * musette) / 1200);
bank = (os.sawtooth(f) + second * os.sawtooth(f * sharp) + low * os.sawtooth(f * 0.5) + high * 0.7 * os.sawtooth(f * 2))
     / pow(1 + second + low + 0.7 * high, 0.7);

// More air is a little brighter. Reeds have little under their own note.
air = 0.6 + 0.4 * gain + 0.5 * pressure + timbre;
top = (700 + 9000 * tone * tone) * max(0.3, air) : min(ma.SR * 0.45);
thin = fi.highpass(1, f * select2(low > 0.05, 0.6, 0.3));

boxed(x) = x * (1 - 0.8 * nasal) + (x : fi.resonbp(1500, 2.5, 1)) * nasal * 1.8;

held = en.asr(speak, 1, release, gate);
shaken = 1 - shake * 0.6 * (0.5 - 0.5 * os.osc(5.8));

voice = bank : fi.lowpass(2, top) : thin : boxed : *(held * shaken);

process = voice * (0.35 + 0.65 * gain) * (1 + 0.4 * pressure) * 0.35;

// Runs once after all voices are mixed: the volume, and a soft ceiling so
// big chords never hard-clip.
effect = *(volume) : ma.tanh <: _, _;
