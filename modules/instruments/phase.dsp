// Signalbox Phase
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Phase distortion, the way some digital synths of the eighties made bright
// sounds with no filter: a cosine is read out at an uneven speed. Read
// evenly it is a pure tone; hurry through the first part of each cycle and
// dawdle through the rest and it bends toward a sawtooth, a square or a
// narrow pulse. How uneven the reading is has its own envelope, so a note
// can start bright and settle as if a filter were closing, and playing
// harder bends it further. Two lines a few cents apart thicken it. Up to 8
// notes.
//
//   wave     what the cosine bends toward: Sawtooth, Square or Pulse
//   depth    how far it is bent: 0 = a pure tone
//   bite     how much further each note starts
//   settle   how long that takes to pass
//   touch    how much playing harder bends it further
//   detune   how far apart the two lines are tuned, in cents
//   attack, decay, sustain, release   the loudness envelope
//   volume   output level in dB

declare name "Phase";
declare category "Synth";
declare description "Phase distortion: a pure tone bent toward a sawtooth, a square or a pulse with no filter, bright at the start of a note and settling, the glassy digital sound of the eighties";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder or sliding up bends that note further.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

wave    = nentry("[01]wave [style:menu{'Sawtooth':0;'Square':1;'Pulse':2}]", 0, 0, 2, 1);
depth   = hslider("[02]depth", 0.5, 0, 1, 0.01) : glide(0.02);
bite    = hslider("[03]bite", 0.4, -1, 1, 0.01);
settle  = hslider("[04]settle [unit:s]", 0.5, 0.01, 8, 0.01);
touch   = hslider("[05]touch", 0.5, 0, 1, 0.01);
detune  = hslider("[06]detune [unit:cents]", 6, 0, 50, 0.1);
attack  = hslider("[07]attack [unit:s]", 0.003, 0.001, 4, 0.001);
decay   = hslider("[08]decay [unit:s]", 1, 0.01, 12, 0.01);
sustain = hslider("[09]sustain", 0.7, 0, 1, 0.01);
release = hslider("[10]release [unit:s]", 0.3, 0.01, 8, 0.01);
volume  = hslider("[11]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

struck = gate > gate';
f = max(20, min(freq, ma.SR * 0.2));

// How far the reading is bent right now, 0 to 1.
bent = depth + bite * en.adsre(0.001, settle, 0, settle, gate) + touch * (gain - 0.8) * 1.5 + pressure * 0.5 + timbre
     : max(0) : min(1);

// Where in the cosine to read, for a place 0 to 1 in the note's cycle.
// Sawtooth: the first half of the cosine is over by the knee, which moves
// toward the start of the cycle; the second half takes the rest.
saw(p) = select2(p < knee, 0.5 + 0.5 * (p - knee) / (1 - knee), 0.5 * p / knee)
with { knee = 0.5 - 0.49 * bent; };
// Square: each half of the cycle hurries through half the cosine and waits.
square(p) = min(1, (2 * p - late) / (1 - 0.98 * bent)) * 0.5 + 0.5 * late
with { late = p >= 0.5; };
// Pulse: the whole cosine at the start of the cycle, then nothing.
pulse(p) = min(1, p / (1 - 0.95 * bent));

read(p) = 0 - cos(2 * ma.PI * select3(wave, saw(p), square(p), pulse(p)));
line(hz) = ((+(hz / ma.SR) : \(x).(x - (x >= 1))) ~ *(1 - struck))' : read;
apart = pow(2, detune / 2400);
voice = (line(f / apart) + line(f * apart)) * 0.5 : fi.dcblocker;

process = voice * en.adsre(attack, decay, sustain, release, gate) * (0.4 + 0.6 * gain) * 0.45;

// Runs once after all voices are mixed: the volume and a soft ceiling so big
// chords never hard-clip the track.
effect = *(volume) : ma.tanh <: _, _;
