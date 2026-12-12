// Signalbox Choir
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Sung vowels. Each note is a buzz like the one a throat makes, passed
// through four resonances placed where a mouth puts them for "ah", "eh",
// "ee", "oh" or "oo", or anywhere between two of them. Several singers a
// note, each a little out of tune with the others, a breath of air and a
// vibrato that comes in after the start make it a section instead of a
// machine. Up to 8 notes.
//
//   vowel     which vowel: 0 ah, 0.25 eh, 0.5 ee, 0.75 oh, 1 oo
//   drift     how far the vowel wanders slowly while a note is held
//   size      how big the singers are: under 0 larger and darker, over 0 smaller and brighter
//   breath    how much air there is in the voice
//   vibrato   how deep the vibrato is once it has come in
//   singers   how far apart in tune the three singers of a note are
//   attack, release   how a note swells in and dies away
//   volume    output level in dB

declare name "Choir";
declare category "Pad";
declare options "[midi:on][nvoices:8]";
declare description "Sung vowels from ah to oo: three singers a note with breath and vibrato, for pads, choirs and talking leads";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder sings louder, sliding moves the vowel.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

vowel   = hslider("[1]vowel", 0, 0, 1, 0.001) : glide(0.05);
drift   = hslider("[2]drift", 0.1, 0, 1, 0.01);
size    = hslider("[3]size", 0, -1, 1, 0.01) : glide(0.05);
breath  = hslider("[4]breath", 0.2, 0, 1, 0.01);
vibrato = hslider("[5]vibrato", 0.3, 0, 1, 0.01);
singers = hslider("[6]singers", 0.4, 0, 1, 0.01);
attack  = hslider("[7]attack [unit:s]", 0.15, 0.005, 4, 0.001);
release = hslider("[8]release [unit:s]", 0.6, 0.02, 8, 0.01);
volume  = hslider("[9]volume [unit:dB]", -6, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// Where between the five vowels this note is, 0 to 4. Each note wanders at
// its own pace, set by its pitch, so a chord does not move as one.
place = vowel + drift * 0.25 * os.osc(0.11 + freq * 0.0002) + timbre * 0.5 : max(0) : min(1) : *(4);
share(k) = max(0, 1 - abs(place - k));
// One value for each vowel, mixed by where the note is.
of(a, e, i, o, u) = a * share(0) + e * share(1) + i * share(2) + o * share(3) + u * share(4);

// Smaller singers have shorter throats: every resonance moves up together.
scale = pow(2, size * 0.3);
top = ma.SR * 0.45;

// The four resonances and how loud each is.
f1 = of(700, 480, 280, 450, 310) * scale;
f2 = of(1150, 1750, 2250, 820, 870) * scale;
f3 = of(2600, 2500, 3000, 2700, 2250) * scale;
f4 = of(3300, 3400, 3600, 3300, 3300) * scale;
a2 = of(0.5, 0.4, 0.5, 0.4, 0.25);
a3 = of(0.3, 0.25, 0.35, 0.1, 0.08);
a4 = of(0.15, 0.12, 0.1, 0.06, 0.04);

// fi.resonbp is as loud as its sharpness at its centre, so divide by it.
ring(f, q) = fi.resonbp(min(f, top), q, 1) / q;
mouth = _ <: ring(f1, 6), ring(f2, 9) * a2, ring(f3, 11) * a3, ring(f4, 12) * a4 :> _;

// Vibrato comes in over the first half second of a note.
sway = vibrato * 0.012 * os.osc(5.3 + freq * 0.0005) * en.adsre(0.5, 0.01, 1, 0.5, gate);
f = min(freq * (1 + sway), top);
apart = singers * 0.012;
// Three singers: a buzz with every overtone, softer the higher it goes.
buzz = (os.sawtooth(f) + os.sawtooth(f * (1 + apart)) + os.sawtooth(f * (1 - apart * 0.8))) / 3 : fi.lowpass(1, 2500);
air = no.noise * breath * 0.6 : fi.highpass(1, 800);

swell = en.asr(attack, 1, release, gate);
process = (buzz + air) * swell * (0.35 + 0.65 * gain) * (1 + pressure) : mouth : *(2.5);

// Runs once after all voices are mixed: the singers spread between the
// sides (one singer stays in the middle), the volume and a soft ceiling.
spread = singers * 0.5;
wide(x) = x + spread * de.fdelay(2048, (0.011 + 0.004 * os.osc(0.31)) * ma.SR, x),
          x + spread * de.fdelay(2048, (0.013 + 0.004 * os.osc(0.23)) * ma.SR, x);
effect = *(volume) : wide : ma.tanh, ma.tanh;
