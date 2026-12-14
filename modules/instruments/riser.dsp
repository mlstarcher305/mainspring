// Signalbox Riser
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The sweep that leads into a drop: hold a key and noise and a tone climb
// for a set number of beats, getting louder, brighter and more restless,
// and stay at the top until you let go. Turned round it is the fall after
// the drop. The climb is counted in beats of the track's own tempo, so a
// key held for the last four bars arrives exactly on the next one. The key
// played sets the pitch of the tone. Up to 4 at once.
//
//   direction   up to the top, or down from it
//   length      how many beats the climb takes
//   noise       how much rushing noise there is
//   tone        how much of a pitched tone there is
//   range       how many octaves the noise sweeps through
//   bend        how many octaves the tone climbs
//   resonance   how much the noise whistles at the place it has got to
//   pump        a throb in the level that gets faster on the way up
//   release     how fast it stops when the key comes up
//   volume      output level in dB

declare name "Riser";
declare category "Synth";
declare description "The sweep into a drop: noise and a tone that climb for a set number of beats, louder, brighter and faster, or fall away after it";
declare options "[midi:on][nvoices:4]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// Filled in by Signalbox before every block with the track's tempo.
bpm = hslider("bpm [signalbox:bpm] [hidden:1]", 120, 20, 400, 0.01);

direction = nentry("[01]direction [style:menu{'Up':0;'Down':1}]", 0, 0, 1, 1);
length    = hslider("[02]length [unit:beats]", 16, 1, 64, 1);
noise     = hslider("[03]noise", 0.8, 0, 1, 0.01);
tone      = hslider("[04]tone", 0.4, 0, 1, 0.01);
range     = hslider("[05]range [unit:oct]", 6, 1, 8, 0.01);
bend      = hslider("[06]bend [unit:oct]", 1, 0, 3, 0.01);
resonance = hslider("[07]resonance", 0.4, 0, 1, 0.01);
pump      = hslider("[08]pump", 0.3, 0, 1, 0.01);
release   = hslider("[09]release [unit:s]", 0.3, 0.01, 5, 0.001);
volume    = hslider("[10]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// How far along the climb we are, 0 to 1: it starts with the key, takes
// `length` beats at the tempo of the moment, and waits at the end.
struck = gate > gate';
along = (+(max(bpm, 1) / 60 / max(length, 1) / ma.SR) : *(1 - struck) : min(1)) ~ _;
place = select2(direction, along, 1 - along);

// The noise goes through a filter that climbs by equal musical steps from 150 Hz.
at = 150 * pow(2, place * range) : min(ma.SR * 0.42);
q = 1 + resonance * resonance * 14;
rush(n) = no.noises(2, n) : fi.resonbp(at, q, 1) : *(noise * (0.6 + 0.4 * sqrt(q)));

// The tone: a saw that climbs from the note played.
f = max(20, min(freq, ma.SR * 0.05)) * pow(2, place * bend) : min(ma.SR * 0.2);
turn = (+(f / ma.SR) : \(x).(x - (x >= 1))) ~ _;
saw = (2 * turn - 1) : fi.lowpass(1, min(at * 2 + 400, ma.SR * 0.45)) : *(tone * 0.5);

// It gets louder on the way up, and the throb gets faster: from twice a
// second to sixteen times.
throb = (+(2 * pow(8, place) / ma.SR) : \(x).(x - (x >= 1))) ~ *(1 - struck);
level = (0.3 + 0.7 * place) * (1 - pump * 0.5 * (1 - cos(2 * ma.PI * throb)));

held = en.asr(0.01, 1, release, gate);
force = 0.4 + 0.6 * gain;
process = (rush(0) + saw) * level * held * force * 0.5, (rush(1) + saw) * level * held * force * 0.5;

// Runs once after all voices are mixed: the volume and a soft ceiling.
effect = *(volume), *(volume) : ma.tanh, ma.tanh;
