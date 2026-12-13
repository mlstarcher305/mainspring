// Signalbox Brass
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Horns: trumpet, trombone, french horn, a section. What makes brass sound
// like brass is that it gets brighter as it gets louder: each note swells
// open after it starts, and a hard note opens much further than a soft
// one. Around that there is a little scoop up to the pitch, players a
// little apart in tune, a growl, a mute and a vibrato on long notes.
// Up to 8 notes at once.
//
//   bright    how far a note opens: low is a french horn, high a trumpet blown hard
//   swell     how long a note takes to open up
//   section   how many players and how far apart in tune: 0 is one, 1 is three well apart
//   scoop     how far under the pitch each note starts
//   growl     a rough flutter in the sound
//   mute      a mute in the bell: thin and nasal
//   vibrato   how deep the vibrato on a held note is
//   wait      how long a note is held before the vibrato comes in
//   release   how fast a note stops when the key comes up
//   volume    output level in dB

declare name "Brass";
declare category "Wind";
declare description "Horns that get brighter as they get louder: trumpet, trombone, french horn and sections, with scoop, growl, mute and vibrato";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder blows harder (brighter,
// louder, more vibrato); sliding up brightens the note.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

bright  = hslider("[01]bright", 0.5, 0, 1, 0.01);
swell   = hslider("[02]swell [unit:s]", 0.07, 0.005, 1.5, 0.001);
section = hslider("[03]section", 0.3, 0, 1, 0.01);
scoop   = hslider("[04]scoop", 0.2, 0, 1, 0.01);
growl   = hslider("[05]growl", 0, 0, 1, 0.01);
mute    = hslider("[06]mute", 0, 0, 1, 0.01);
vibrato = hslider("[07]vibrato", 0.25, 0, 1, 0.01);
wait    = hslider("[08]wait [unit:s]", 0.4, 0, 2, 0.01);
release = hslider("[09]release [unit:s]", 0.12, 0.01, 3, 0.001);
volume  = hslider("[10]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// The vibrato: nothing for the first half of its rise, so short notes have
// none, then it grows to half a semitone either way at most.
grown = en.asr(max(0.02, wait), 1, 0.03, gate) : *(2) : -(1) : max(0);
wobble = os.osc(5.4) * (vibrato * grown + 0.4 * pressure);

// The lips find the note: it starts up to a semitone under and is there
// within a tenth of a second.
found = en.asr(0.09, 1, 0.5, gate);
f = max(20, min(freq, ma.SR * 0.1)) * pow(2, (wobble * 0.5 - scoop * (1 - found)) / 12);

// One player, or three a little apart in tune and in time.
apart = section * 0.012;
horn = (os.sawtooth(f) + section * (os.sawtooth(f * (1 + apart)) + os.sawtooth(f * (1 - apart * 0.8)))) / (1 + 1.6 * section);

// How open the note is: it swells open as it starts and settles a little
// lower, and how far depends on how hard it is blown.
open = en.adsr(swell, 0.4, 0.8, release, gate);
blown = max(0, min(1.3, bright * (0.1 + 0.9 * gain) + timbre + 0.5 * pressure));
turn = f * (1 + (1.5 + 14 * blown) * open) : min(ma.SR * 0.45);

held = en.asr(0.012, 1, release, gate);
rough = 1 - growl * 0.45 * (0.5 + 0.5 * os.osc(27));

// A mute leaves a thin, nasal band of the sound.
muted(x) = x * (1 - mute) + (x : fi.resonbp(1900, 2.5, 1) : fi.highpass(1, 900)) * mute * 1.6;

voice = horn : fi.resonlp(turn, 1.1, 1) : fi.lowpass(1, turn * 1.5) : muted : *(held * rough);

process = voice * (0.3 + 0.7 * gain) * (1 + 0.4 * pressure) * 0.4;

// Runs once after all voices are mixed: the bell's own colour (a bump
// around 1.2 kHz), the volume, and a soft ceiling so big chords never
// hard-clip.
effect = fi.peak_eq(4, 1200, 900) : *(volume) : ma.tanh <: _, _;
