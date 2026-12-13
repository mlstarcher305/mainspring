// Signalbox Drone
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Long, slowly moving tones for beds, drones and swells. Each note is a
// handful of pure tones stacked on the note (the note, its octave, the fifth
// above that, and the octave above that), and they wander a little in pitch
// and in level at slow speeds of their own, so a held chord never stands
// still. Up to 8 notes at once.
//
//   attack     how slowly a note swells in, up to 20 seconds
//   release    how long it takes to go after the key comes up
//   harmonics  0 = the pure note alone, 1 = all the tones above it as well
//   sub        how much of the octave below is added
//   drift      how far each tone wanders in pitch, in cents
//   motion     how much the tones swell and fade against each other
//   air        breath: noise around the note
//   width      0 = the same on both sides, 1 = wide
//   volume     output level in dB

declare name "Drone";
declare category "Pad";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder brings in the upper tones.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

attack    = hslider("[1]attack [unit:s]", 3, 0.01, 20, 0.01);
release   = hslider("[2]release [unit:s]", 5, 0.01, 30, 0.01);
harmonics = hslider("[3]harmonics", 0.5, 0, 1, 0.01) : glide(0.05);
sub       = hslider("[4]sub", 0.2, 0, 1, 0.01) : glide(0.05);
drift     = hslider("[5]drift [unit:cents]", 6, 0, 30, 0.1);
motion    = hslider("[6]motion", 0.5, 0, 1, 0.01) : glide(0.05);
air       = hslider("[7]air", 0.1, 0, 1, 0.01) : glide(0.05);
width     = hslider("[8]width", 0.7, 0, 1, 0.01) : glide(0.05);
volume    = hslider("[9]volume [unit:dB]", -12, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// Each note moves at speeds of its own, so the notes of a chord do not
// rise and fall together.
own = 0.7 + 0.6 * ma.frac(freq * 0.618);

// A slow wave between -1 and 1 that starts in the middle: straight lines up
// and down, which is all a slow wander needs. `n` picks its speed.
wander(n) = 1 - 4 * abs(turn - 0.25)
with {
    // Counts round from -0.25 to 0.75, so the wave starts in the middle.
    turn = (+((0.05 + 0.031 * n) * own / ma.SR) : \(x).(x - (x >= 0.75))) ~ _;
};

// One cycle of a sine wave, looked up by how far through the cycle we are.
sine(phase) = rdtable(4096, os.sinwaveform(4096), int(phase * 4096));

// Counts from 0 to 1, `hz` times a second. (A compare and a subtract are
// much cheaper here than the floor inside os.phasor, and a drone has five
// of these to a note.)
round1(hz) = ((+(hz / ma.SR) : \(x).(x - (x >= 1))) ~ _)';

// One pure tone: `times` the note, as loud as `amount`. Its pitch wanders
// by up to `drift` cents (a cent is very nearly 0.058% of the pitch) and its
// level dips by up to `motion`, following another of the three wanders.
tone(n, times, amount) = sine(round1(freq * times * (1 + 0.00057779 * drift * wander(n % 3))))
                       * amount * (1 - motion * (0.5 + 0.5 * wander((n + 1) % 3)));

upper = harmonics * (1 + pressure + timbre) : max(0) : min(2);
tones = tone(0, 1, 1)
      + tone(1, 2, 0.5 * upper)
      + tone(2, 3, 0.35 * upper)
      + tone(3, 4, 0.2 * upper)
      + tone(4, 0.5, 0.7 * sub);

// Noise kept close to the note.
breath = no.noise : fi.resonbp(min(freq * 2, ma.SR * 0.4), 3, 1) * air * 6;

swell = en.asr(attack, 1, release, gate);

process = (tones + breath) * swell * (0.5 + 0.5 * gain) * 0.2;

// Runs once after all voices are mixed: the right side goes through a short
// delay that swings slowly, which spreads the sound; then a soft ceiling.
effect = _ <: (_ : out), (wide : out)
with {
    swing = 0.009 + 0.004 * sin(2 * ma.PI * os.phasor(1, 0.13));
    wide = _ <: *(1 - width * 0.5), (de.fdelay(2048, swing * ma.SR) : *(width * 0.5)) :> _;
    out = *(volume) : ma.tanh;
};
