// Signalbox Electric Piano
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// An electric piano made the FM way: a sine whose timing is pushed around by
// a second sine at the same pitch (the bark you get when you dig in) and, for
// a moment at the start of each note, by a much higher one (the bell of the
// tine). Soft playing is round, hard playing is bright. Notes fade while held,
// low notes more slowly than high ones. Up to 12 notes at once.
//
//   bark     how much the sound brightens, most of all on hard notes
//   bell     the chime at the start of each note
//   decay    how long a held middle C takes to fade away, in seconds
//   release  how fast a note stops when the key comes up
//   tremolo  how far the sound sways between left and right
//   speed    how fast it sways
//   volume   output level in dB

declare name "Electric Piano";
declare category "Keys";
declare options "[midi:on][nvoices:12]";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder or sliding up brightens that note.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

bark    = hslider("[1]bark", 0.5, 0, 1, 0.01);
bell    = hslider("[2]bell", 0.4, 0, 1, 0.01);
decay   = hslider("[3]decay [unit:s]", 6, 0.2, 12, 0.01);
release = hslider("[4]release [unit:s]", 0.15, 0.01, 2, 0.001);
tremolo = hslider("[5]tremolo", 0.3, 0, 1, 0.01) : glide(0.02);
speed   = hslider("[6]speed [unit:Hz]", 4.5, 0.1, 12, 0.01);
volume  = hslider("[7]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// High notes ring for less time than low ones: half as long two octaves up.
ring = decay * pow(2, 0 - log(max(freq, 20) / 261.63) / log(2) / 2) : max(0.05) : min(20);

body  = en.adsre(0.002, ring, 0, release, gate);
bite  = en.adsre(0.001, ring * 0.3, 0, release, gate);
chime = en.adsre(0.001, 0.07, 0, 0.05, gate);

// How far the second sine pushes the first, in radians.
depth = bark * (0.3 + 3 * gain * gain) + pressure * 2 + timbre * 2 : max(0);
push  = os.osc(freq) * depth * bite;
// The tine's chime, fourteen times the note, kept under what the sample rate can hold.
tine  = os.osc(min(freq * 14, ma.SR * 0.45)) * bell * gain * chime * 1.5;

process = os.oscp(freq, push + tine) * body * gain;

// Runs once after all voices are mixed: the sway between the sides, the
// volume, and a soft ceiling so big chords never hard-clip the track.
effect = _ <: side(1), side(-1)
with {
    sway = os.osc(speed);
    side(way) = *(1 - tremolo * (0.5 + 0.5 * way * sway)) : *(volume) : ma.tanh;
};
