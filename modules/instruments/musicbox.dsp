// Signalbox Music Box
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The steel comb of a music box: a pin on the turning drum lifts a tooth and
// lets it go, and the tooth rings like a tiny bell. Each note here is two
// teeth tuned a hair apart, as the better boxes have them, so held notes
// shimmer; a tooth is a bar held at one end, so above its note it chimes at
// about 6.3 times the pitch for a moment. The pin clicks as it leaves, and
// the wooden case the works are screwed to sings along. Up to 10 notes at once.
//
//   tooth    how bright the chime of each tooth is
//   ring     how long a middle A rings, in seconds (high teeth ring for less)
//   pair     how far apart the two teeth of a note are tuned, as beats a second
//   pin      the click of the pin leaving the tooth
//   case     how much the wooden case sings along
//   release  how fast a note stops when the key comes up; long lets it ring as a box does
//   volume   output level in dB

declare name "Music Box";
declare category "Plucked";
declare description "The steel comb of a music box: tiny bell-like teeth in pairs that shimmer, the click of the pins and a wooden case that sings along";
declare options "[midi:on][nvoices:10]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 440, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder or sliding up brightens that note.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

tooth   = hslider("[1]tooth", 0.5, 0, 1, 0.01);
ring    = hslider("[2]ring [unit:s]", 2.2, 0.2, 8, 0.01);
pair    = hslider("[3]pair [unit:Hz]", 1.2, 0, 8, 0.1);
pin     = hslider("[4]pin", 0.3, 0, 1, 0.01);
wooden  = hslider("[5]case", 0.4, 0, 1, 0.01) : glide(0.02);
release = hslider("[6]release [unit:s]", 1.5, 0.01, 6, 0.001);
volume  = hslider("[7]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

struck = gate > gate';
since = (+(1 / ma.SR) : *(1 - struck)) ~ _;
played = gate : max ~ _;

force = (0.3 + 0.7 * gain) * (1 + 0.4 * pressure);
bright = tooth + timbre + 0.3 * pressure : max(0) : min(1);

// High teeth are short and ring for less time than low ones.
length = ring * pow(2, 0 - log(max(freq, 20) / 440) / log(2) / 2) : max(0.03) : min(30);
fade(t) = exp(0 - since * 6.9 / max(t, 0.01)) * (since > 0) * (1 - exp(0 - since * 4000)) * played;

f = max(20, min(freq, ma.SR * 0.2));
turn(hz) = ((+(min(hz, ma.SR * 0.45) / ma.SR) : \(x).(x - (x >= 1))) ~ *(1 - struck))';
part(hz) = sin(2 * ma.PI * turn(hz)) * (hz < ma.SR * 0.45);

// Two teeth for the note, and the chime above it that is gone in a moment.
tone = (part(f - pair / 2) + part(f + pair / 2)) * 0.5 * fade(length)
     + part(f * 6.27) * (0.06 + 0.3 * bright) * force * fade(length * 0.07)
     + part(f * 12.4) * 0.1 * bright * force * fade(length * 0.02);

// The pin leaving the tooth.
click = no.noise * exp(0 - since * 500) * (since > 0) * played : fi.highpass(1, 3500) : *(pin * 0.5);

held = en.asr(0.001, 1, release, gate);
process = (tone + click) * force * held * 0.6;

// The case: two rings of the wood under everything the comb plays.
wood(x) = x + wooden * 0.6 * (fi.resonbp(480, 6, 1 / 6, x) + fi.resonbp(1150, 8, 0.7 / 8, x));
effect = wood : *(volume) <: _, _;
