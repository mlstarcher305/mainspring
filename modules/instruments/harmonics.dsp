// Signalbox Harmonics
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A sound built up from its harmonics instead of carved out of a bright
// wave: eight sine waves at one, two, three ... eight times the note, each
// with its own loudness. Three things set those loudnesses. `bright` says
// how fast they fall away going up; `odd` leans toward the odd ones (hollow,
// like a clarinet) or the even ones (an octave brighter, like an organ
// stop); and a peak can be laid on any one of them and moved while a note
// sounds, which is what a mouth does to a voice. Clean, glassy, organ-like
// sounds with no buzz in them. Up to 6 notes.
//
//   bright   how slowly the harmonics fall away going up: 0 = nearly a sine, 1 = all eight alike
//   odd      over 0 takes the even harmonics away, under 0 the odd ones above the first
//   peak     which harmonic the peak sits on, 1 to 8
//   lift     how strong the peak is
//   sweep    how many harmonics above (or below) that the peak starts on each note
//   settle   how long it takes to come down
//   attack, decay, sustain, release   the loudness envelope
//   volume   output level in dB

declare name "Harmonics";
declare category "Synth";
declare description "Built up from eight harmonics instead of carved from a bright wave: how fast they fall away, odd against even, and a peak that moves through them like a mouth; clean, glassy and organ-like";
declare options "[midi:on][nvoices:6]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder or sliding up moves that note's peak up.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

bright  = hslider("[01]bright", 0.5, 0, 1, 0.01);
odd     = hslider("[02]odd", 0, -1, 1, 0.01);
peak    = hslider("[03]peak", 3, 1, 8, 0.01) : glide(0.02);
lift    = hslider("[04]lift", 0.3, 0, 1, 0.01) : glide(0.02);
sweep   = hslider("[05]sweep", 2, -7, 7, 0.01);
settle  = hslider("[06]settle [unit:s]", 0.5, 0.01, 8, 0.01);
attack  = hslider("[07]attack [unit:s]", 0.01, 0.001, 4, 0.001);
decay   = hslider("[08]decay [unit:s]", 1, 0.01, 12, 0.01);
sustain = hslider("[09]sustain", 0.8, 0, 1, 0.01);
release = hslider("[10]release [unit:s]", 0.3, 0.01, 8, 0.01);
volume  = hslider("[11]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

struck = gate > gate';
f = max(20, min(freq, ma.SR * 0.2));
cycle = ((+(f / ma.SR) : \(x).(x - (x >= 1))) ~ *(1 - struck))';

// Where the peak is right now, as a harmonic number.
at = peak + sweep * en.adsre(0.001, settle, 0, settle, gate) + pressure * 3 + timbre * 4;

// How loud harmonic k is. The first is never taken away.
evenOut = 1 - max(0, odd);
oddOut = 1 - max(0, 0 - odd);
kept(k) = select2(k % 2, evenOut, select2(k == 1, oddOut, 1));
fall(k) = pow(k, 0 - 3 * (1 - bright));
raised(k) = 1 + lift * 6 / (1 + (k - at) * (k - at) * 1.5);
loud(k) = fall(k) * kept(k) * raised(k) * (f * k < ma.SR * 0.45);

// The eight together, held at about the same level however they are set.
all = sum(i, 8, loud(i + 1));
tone = sum(i, 8, loud(i + 1) * sin(2 * ma.PI * (i + 1) * cycle)) / (0.6 + 0.4 * all);

process = tone * en.adsre(attack, decay, sustain, release, gate) * (0.4 + 0.6 * gain) * 0.45;

// Runs once after all voices are mixed: the volume and a soft ceiling so big
// chords never hard-clip the track.
effect = *(volume) : ma.tanh <: _, _;
