// Drums: eight synthesized drums on the General MIDI drum notes.
// SPDX-License-Identifier: MIT
//
// Eight synthesized drums, no samples, played by MIDI notes on the General
// MIDI drum map, so any drum pattern or controller plays it:
//
//   36 kick     37 rim      38 snare    39 clap
//   42 closed hat   46 open hat   45 low tom   48 high tom
//
// Each note starts its drum and the drum rings out by itself: how long the
// note is held doesn't matter. Every drum is a few lines below; change a
// number and save, and Signalbox reloads it while it plays.

declare name "Drums";
declare category "Percussion";
declare options "[midi:on][nvoices:12]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (Signalbox looks for these names) ----
freq = hslider("freq", 440, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Levels and character (shared by every voice) ----
kickLevel  = hslider("[1]kick", 0.9, 0, 1, 0.01);
snareLevel = hslider("[2]snare", 0.7, 0, 1, 0.01);
hatLevel   = hslider("[3]hats", 0.5, 0, 1, 0.01);
clapLevel  = hslider("[4]clap", 0.6, 0, 1, 0.01);
tomLevel   = hslider("[5]toms", 0.7, 0, 1, 0.01);
decayScale = hslider("[6]decay", 1, 0.25, 3, 0.01);   // longer or shorter tails for every drum
tune       = hslider("[7]tune [unit:semitones]", 0, -12, 12, 0.1) : ba.semi2ratio;

// Which drum this voice plays, from the note number.
key = int(ba.hz2midikey(freq) + 0.5);
is(k) = key == k;

// A one-sample trigger when a note starts, and envelopes that decay from it.
trig = (gate > gate') * gain;
env(t) = trig : (+ : *(p)) ~ _ with { p = exp(-1 / (t * decayScale * ma.SR)); };
noise = no.noise;

// Kick: a sine that drops quickly from a click to a low thump.
kick = os.osc(50 * tune + 160 * env(0.025)) * env(0.4);
// Rim: a short knock.
rim = (noise : fi.resonbp(1800 * tune, 6, 1)) * env(0.018) * 3;
// Snare: a body tone and a burst of filtered noise.
snare = os.osc(185 * tune) * env(0.07) * 0.6 + (noise : fi.highpass(2, 1500)) * env(0.16) * 0.7;
// Clap: three quick bursts of band-passed noise, then a tail.
clapEnv = env(0.012) + env(0.012)@(0.011 * ma.SR) + env(0.012)@(0.022 * ma.SR) + env(0.15)@(0.03 * ma.SR) * 0.6;
clap = (noise : fi.resonbp(1200, 2, 1)) * clapEnv * 1.6;
// Hats: high noise, short or long.
hat(t) = (noise : fi.highpass(3, 7000)) * env(t) * 0.6;
// Toms: like the kick, higher and longer.
tom(f) = os.osc(f * tune * (1 + 0.5 * env(0.04))) * env(0.35);

voice = kick * is(36) * kickLevel
      + rim * is(37) * snareLevel
      + snare * is(38) * snareLevel
      + clap * is(39) * clapLevel
      + hat(0.045) * is(42) * hatLevel
      + hat(0.35) * is(46) * hatLevel
      + tom(110) * is(45) * tomLevel
      + tom(170) * is(48) * tomLevel;

volume = hslider("[8]volume [unit:dB]", -6, -60, 6, 0.1) : ba.db2linear : glide(0.02);

process = voice * volume <: _, _;
