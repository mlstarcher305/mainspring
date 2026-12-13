// Signalbox Steel Pan
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The steel drum of Trinidad: notes hammered into the top of an oil drum.
// Each note is tuned so that it rings at its own pitch, an octave above
// and a twelfth above, which is what gives the pan its sweet, singing
// tone. Hit harder and the dented steel bends, the upper pitches jump out
// and the note bites; the pitch sags a hair as it settles. Hold a key and
// roll it for the tremolo players use on long notes. Up to 10 notes at
// once.
//
//   stick     how hard the rubber of the stick is: soft is round, hard is bright
//   ring      how long a note rings
//   bite      how much a hard hit bends the steel and brings out the top
//   roll      holding a key repeats the note this fast; 0 = one hit
//   pan       which drum: lead (bright and short) to bass (round and long)
//   release   how fast a note stops when the key comes up
//   volume    output level in dB

declare name "Steel Pan";
declare category "Percussion";
declare description "The steel drum of Trinidad: sweet, singing notes that bite when hit hard, with a roll for long notes";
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

stick   = hslider("[1]stick", 0.5, 0, 1, 0.01);
ring    = hslider("[2]ring [unit:s]", 1.2, 0.1, 6, 0.01);
bite    = hslider("[3]bite", 0.5, 0, 1, 0.01);
roll    = hslider("[4]roll [unit:Hz]", 0, 0, 16, 0.1);
pan     = hslider("[5]pan", 0.3, 0, 1, 0.01);
release = hslider("[6]release [unit:s]", 0.3, 0.01, 3, 0.001);
volume  = hslider("[7]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// The hits: one as the key goes down, and with `roll` one more every so
// often while it is held.
count = (+(roll / ma.SR) : \(x).(x - (x >= 1))) ~ *(gate);
hit = gate * (1 - (roll > 0) * (count < count'));
struck = hit > hit';
since = (+(1 / ma.SR) : *(1 - struck)) ~ _;

// How hard this note is hit, and how hard the stick is.
force = (0.3 + 0.7 * gain) * (1 + 0.4 * pressure);
hard = stick + timbre + 0.3 * pressure : max(0) : min(1);

// High notes ring for less time than low ones, and a bass pan rings longer.
length = ring * (0.6 + 1.2 * pan) * pow(2, 0 - log(max(freq, 20) / 440) / log(2) / 2) : max(0.03) : min(20);
fade(t) = exp(0 - since * 6.9 / max(t, 0.01)) * (since > 0) * (1 - exp(0 - since * 3000));

// The pitch sags a few cents as a hard hit settles.
f = max(20, min(freq, ma.SR * 0.1)) * (1 + 0.004 * bite * force * exp(0 - since * 30));
turn = ((+(f / ma.SR) : \(x).(x - (x >= 1))) ~ *(1 - struck))';
part(n) = sin(2 * ma.PI * n * turn);

// The note, its octave and its twelfth, then two untuned pitches of the
// steel that a hard stick wakes for a moment.
top = (0.25 + 0.75 * hard) * (1 - 0.6 * pan);
tone = part(1) * fade(length)
     + part(2) * 0.5 * top * fade(length * 0.75)
     + part(3) * 0.3 * top * fade(length * 0.55)
     + sin(2 * ma.PI * 4.2 * turn) * 0.12 * top * hard * fade(length * 0.12)
     + sin(2 * ma.PI * 6.3 * turn) * 0.06 * top * hard * fade(length * 0.07);

// The dented steel: a hard hit is bent out of shape while it is loud,
// which adds pitches above that fade as the note does.
bent(x) = x + bite * force * 0.7 * (x * x * x - 0.5 * x * x) * exp(0 - since * 12);

held = en.asr(0.001, 1, release, gate);
process = tone : bent : *(force * held * 0.3);

// Runs once after all voices are mixed: the volume and a soft ceiling so
// big chords never hard-clip.
effect = *(volume) : ma.tanh <: _, _;
