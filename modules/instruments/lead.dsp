// Signalbox Lead
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A lead synth that plays one note at a time, for melodies. Two oscillators
// a little apart in tune, or a fifth or an octave apart, go through a
// filter that follows the keys. Play a new note while the last is held and
// the pitch slides there; hold a note and a vibrato comes in after a moment,
// as a player's would.
//
//   shape      0 = sawtooth (bright), 1 = square (hollow)
//   detune     how far apart in tune the two oscillators are
//   second     where the second oscillator sits: semitones above or below the first
//   glide      how long the pitch takes to slide to the next note, in seconds
//   vibrato    how deep the vibrato on a held note is
//   wait       how long a note is held before the vibrato comes in
//   cutoff     where the filter rests for a middle C; it follows the keys up and down
//   resonance  a peak at the cutoff; high values whistle
//   envelope   how far each note opens the filter, in octaves
//   attack     how fast a note starts
//   release    how fast a note stops when the key comes up
//   volume     output level in dB

declare name "Lead";
declare category "Synth";
declare description "Mono lead synth for melodies: two oscillators, glide between held notes and a vibrato that comes in on long notes";
declare options "[midi:on][nvoices:1]";   // one voice: a new note takes over the old one

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 440, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- The note's own expression: pressing harder deepens the vibrato and
// opens the filter; sliding up opens the filter.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

shape     = hslider("[01]shape", 0, 0, 1, 0.01);
detune    = hslider("[02]detune [unit:cents]", 8, 0, 50, 0.1);
second    = hslider("[03]second [unit:st]", 0, -12, 12, 1);
slide     = hslider("[04]glide [unit:s]", 0.08, 0, 1, 0.001);
vibrato   = hslider("[05]vibrato", 0.3, 0, 1, 0.01);
wait      = hslider("[06]wait [unit:s]", 0.3, 0, 2, 0.01);
cutoff    = hslider("[07]cutoff [unit:Hz] [scale:log]", 1800, 100, 12000, 1) : glide(0.03);
resonance = hslider("[08]resonance", 0.3, 0, 1, 0.01) : glide(0.03);
envelope  = hslider("[09]envelope [unit:oct]", 1.5, 0, 5, 0.01);
attack    = hslider("[10]attack [unit:s]", 0.005, 0.001, 1, 0.001);
release   = hslider("[11]release [unit:s]", 0.12, 0.005, 3, 0.001);
volume    = hslider("[12]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// The vibrato: nothing until the note has been held for `wait`, then it
// grows over about as long again. At full depth it reaches a semitone
// either way; pressure adds to it.
grown = en.asr(max(0.02, wait), 1, 0.03, gate * (wait < 1000)) : late
with {
    // Still for the first half of the rise, so short notes have none at all.
    late(x) = max(0, 2 * x - 1);
};
wobble = os.osc(5.6) * (vibrato * grown + 0.5 * pressure);

// The pitch slides in octaves, so a slide sounds even from any note to any
// other. The very first note starts on its pitch.
pitch = freq : max(20) : log : glide(slide / 3) : exp : *(pow(2, wobble / 12));

wave(f) = os.sawtooth(f) * (1 - shape) + os.square(f) * shape;
osc = (wave(pitch * pow(2, 0 - detune / 2400)) + wave(pitch * pow(2, (second + detune / 200) / 12))) * 0.5;

held = en.asr(attack, 1, release, gate);
snap = en.adsre(attack, 0.4, 0.35, release, gate);

// The filter follows the keys two thirds of the way, so high notes are not
// dull and low notes not harsh.
turn = cutoff * pow(pitch / 261.63, 0.66) * pow(2, envelope * snap * (0.5 + 0.5 * gain) + 3 * timbre + 2 * pressure)
       : max(40) : min(ma.SR * 0.45);
q = 0.707 * pow(12, resonance);

process = osc * 0.5 : fi.resonlp(turn, q, 1) : fi.lowpass(1, turn * 2) : *(held * (0.4 + 0.6 * gain)) : *(volume) : ma.tanh;
