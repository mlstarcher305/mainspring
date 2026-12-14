// Signalbox Chip
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The sound chip of an 8-bit games console or home computer. It has the
// few raw waves those chips had (squares of three widths, a triangle made
// of sixteen steps, and pitched noise), a volume that moves in sixteen
// steps and not smoothly, and the tricks composers used to get more out of
// three voices: a chord played as a very fast run of its notes, a pitch
// that swoops into each note, and a vibrato that comes in late. Up to 6
// notes at once.
//
//   wave      Square, Pulse 25%, Pulse 12.5% (thinner and more nasal), Triangle, Noise
//   chord     plays each key as a fast run: Off, Octaves, Major, Minor, Fifth
//   speed     how many notes of that run a second; 50 and 60 are the classic ones
//   swoop     how many semitones off the pitch starts; it is on the note within a moment
//   wobble    how much the width of the square moves, for a phasing sound
//   vibrato   how deep the vibrato on a held note is
//   decay     how fast the volume steps down to `hold`
//   hold      the volume a held note settles at; 0 makes every note a blip
//   release   how fast a note steps away when the key comes up
//   volume    output level in dB

declare name "Chip";
declare category "Synth";
declare description "An 8-bit sound chip: raw squares, a stepped triangle and pitched noise, volume in sixteen steps, fast-run chords, swoops and late vibrato";
declare options "[midi:on][nvoices:6]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 440, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

wave    = nentry("[1]wave [style:menu{'Square':0;'Pulse 25%':1;'Pulse 12.5%':2;'Triangle':3;'Noise':4}]", 0, 0, 4, 1);
chord   = nentry("[2]chord [style:menu{'Off':0;'Octaves':1;'Major':2;'Minor':3;'Fifth':4}]", 0, 0, 4, 1);
speed   = hslider("[3]speed [unit:Hz]", 50, 8, 120, 1);
swoop   = hslider("[4]swoop [unit:st]", 0, -24, 24, 0.1);
wobble  = hslider("[5]wobble", 0, 0, 1, 0.01);
vibrato = hslider("[6]vibrato", 0.3, 0, 1, 0.01);
decay   = hslider("[7]decay [unit:s]", 0.3, 0.01, 4, 0.001);
hold    = hslider("[8]hold", 0.6, 0, 1, 0.01);
release = hslider("[9]release [unit:s]", 0.08, 0.005, 3, 0.001);
volume  = hslider("[10]volume [unit:dB]", -12, -60, 6, 0.1) : ba.db2linear : glide(0.02);

struck = gate > gate';
since = (+(1 / ma.SR) : *(1 - struck)) ~ _;

// The fast run: which of three notes is sounding now. It starts again with
// every key so the first note is always the key itself.
place = int(since * speed) % 3;
second = (0, 12, 4, 3, 7) : ba.selectn(5, chord);
third  = (0, 24, 7, 7, 12) : ba.selectn(5, chord);
run = (0, second, third) : ba.selectn(3, place);

// The swoop is over in about 70 ms. The vibrato waits a quarter of a
// second, then moves the pitch up to half a semitone either way.
late = since > 0.25;
bent = swoop * exp(0 - since * 45) + 0.5 * vibrato * late * sin(2 * ma.PI * 6 * since);
f = max(20, min(freq, ma.SR * 0.1)) * pow(2, (run + bent) / 12);

turn = (+(f / ma.SR) : \(x).(x - (x >= 1))) ~ _;

// The squares: on for part of each cycle and off for the rest. `wobble`
// moves that part slowly.
width = (0.5, 0.25, 0.125, 0.5, 0.5) : ba.selectn(5, wave);
moved = width * (1 + 0.7 * wobble * sin(2 * ma.PI * 1.3 * since)) : max(0.04) : min(0.96);
square = 2 * (turn < moved) - 1;

// The triangle goes up and down in sixteen steps, which gives it a faint
// buzz no smooth triangle has.
steps = int((1 - abs(2 * turn - 1)) * 15 + 0.5) / 7.5 - 1;

// The noise: a new random level, high or low, sixteen times in each cycle
// of the note, so low keys rumble and high keys hiss.
fast = (+(min(16 * f, ma.SR * 0.5) / ma.SR) : \(x).(x - (x >= 1))) ~ _;
hiss = no.noise : ba.sAndH(fast < fast') : \(x).(2 * (x > 0) - 1) : *(0.7);

sound = (square, square, square, steps * 1.3, hiss) : ba.selectn(5, wave);

// The volume: straight to full, down to `hold`, away on release, and always
// one of sixteen levels.
smooth = en.adsr(0.001, decay, hold, release, gate);
level = int(smooth * 15 + 0.5) / 15;

process = sound * level * (0.4 + 0.6 * gain) * 0.72;

// Runs once after all voices are mixed: the volume and a soft ceiling so
// chords never hard-clip.
effect = *(volume) : ma.tanh <: _, _;
