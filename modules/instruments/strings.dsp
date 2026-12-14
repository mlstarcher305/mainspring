// Signalbox Strings
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A string machine: the slow, wide pad of 1970s string synthesizers. Each
// note is a pair of sawtooth waves a little apart in pitch; all the notes
// together then go through an ensemble, three delays that drift at their own
// speeds, which is what makes a few plain waves sound like a section. Up to
// 12 notes at once.
//
//   attack      how slowly a note swells in
//   release     how long it lingers after the key comes up
//   brightness  0 = dark and soft, 1 = bright and buzzy
//   octave      how much of the octave above is mixed in
//   detune      how far apart the two waves of a note are, in cents
//   ensemble    0 = the plain waves, 1 = the full section
//   volume      output level in dB

declare name "Strings";
declare category "Pad";
declare options "[midi:on][nvoices:12]";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder swells and brightens that note.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

attack     = hslider("[1]attack [unit:s]", 0.25, 0.005, 4, 0.001);
release    = hslider("[2]release [unit:s]", 0.8, 0.01, 8, 0.001);
brightness = hslider("[3]brightness", 0.5, 0, 1, 0.01) : glide(0.03);
octave     = hslider("[4]octave", 0.3, 0, 1, 0.01);
detune     = hslider("[5]detune [unit:cents]", 8, 0, 40, 0.1);
ensemble   = hslider("[6]ensemble", 0.8, 0, 1, 0.01) : glide(0.03);
volume     = hslider("[7]volume [unit:dB]", -12, -60, 6, 0.1) : ba.db2linear : glide(0.02);

apart = ba.semi2ratio(detune / 200);
pair(f) = (os.sawtooth(f * apart) + os.sawtooth(f / apart)) * 0.5;
waves = pair(freq) + pair(freq * 2) * octave;

// The top end follows the note, so high notes are not duller than low ones.
top = max(freq, 20) * pow(2, 1 + 5 * brightness + pressure * 1.5 + timbre * 3) : max(200) : min(ma.SR * 0.45);

swell = en.asr(attack, 1, release, gate);

// Velocity counts only a little: a string machine has no touch.
process = waves : fi.lowpass(2, top) : *(swell * (0.6 + 0.4 * gain) * (1 + 0.5 * pressure) * 0.42);

// Runs once after all voices are mixed: the ensemble, then a soft ceiling.
effect = _ <: side(0), side(1 / 6)
with {
    // Three delays a third of a turn apart, each swinging slowly and, on top, quickly.
    slow = os.phasor(1, 0.6);
    fast = os.phasor(1, 6.1);
    swing(turn) = 0.006 + 0.0022 * sin(2 * ma.PI * (slow + turn)) + 0.0003 * sin(2 * ma.PI * (fast + turn));
    line(turn) = de.fdelay(1024, swing(turn) * ma.SR);
    section(offset) = _ <: line(offset), line(offset + 1 / 3), line(offset + 2 / 3) :> *(0.5);
    side(offset) = _ <: *(1 - ensemble), (section(offset) : *(ensemble)) :> *(volume) : ma.tanh;
};
