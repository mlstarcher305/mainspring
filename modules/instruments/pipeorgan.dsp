// Signalbox Pipe Organ
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A church organ. Each stop is a rank of pipes with its own voice, named
// as organists name them by the length of the longest pipe: an 8 sounds
// the note played, a 16 an octave below, a 4 an octave above and a 2 two
// octaves above. Draw more stops and the organ grows from one soft flute
// to the full blaze with the mixture and the trumpet. A pipe does not care
// how hard the key is pressed and sounds until it is let go; each one
// speaks with a little puff of wind. The organ stands in a church, which
// you can make larger or take away. Up to 12 notes at once.
//
//   sub 16        a stopped wooden pipe an octave below: soft and hollow
//   principal 8   the organ's own voice: full and singing
//   flute 8       a wide pipe: round and nearly pure
//   octave 4      a principal an octave above
//   fifteenth 2   a principal two octaves above
//   mixture       three ranks high above that make the full organ blaze
//   trumpet 8     a reed pipe: bright and brassy
//   chiff         how strong the puff is as each pipe speaks
//   tremulant     shakes the wind, so the sound wavers
//   space         how large the church is; 0 = no room at all
//   volume        output level in dB

declare name "Pipe Organ";
declare category "Keys";
declare description "A church organ: seven stops from a soft flute to the full organ with mixture and trumpet, a tremulant, and the church it stands in";
declare options "[midi:on][nvoices:12]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 440, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

sub16     = hslider("[01]sub 16", 0, 0, 1, 0.01);
principal = hslider("[02]principal 8", 1, 0, 1, 0.01);
flute     = hslider("[03]flute 8", 0.5, 0, 1, 0.01);
octave    = hslider("[04]octave 4", 0.6, 0, 1, 0.01);
fifteenth = hslider("[05]fifteenth 2", 0.3, 0, 1, 0.01);
mixture   = hslider("[06]mixture", 0, 0, 1, 0.01);
trumpet   = hslider("[07]trumpet 8", 0, 0, 1, 0.01);
chiff     = hslider("[08]chiff", 0.4, 0, 1, 0.01);
tremulant = hslider("[09]tremulant", 0, 0, 1, 0.01);
space     = hslider("[10]space", 0.5, 0, 1, 0.01) : glide(0.05);
volume    = hslider("[11]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// The tremulant shakes the wind: the level and, a little, the pitch.
shake = os.osc(5.6) * tremulant;
f = max(20, min(freq, ma.SR * 0.2)) * (1 + 0.003 * shake);

// One counter an octave below the note; every pipe is a whole number of
// turns of it, so the ranks stay locked together as real pipes are tuned.
turn = (+(f * 0.5 / ma.SR) : \(x).(x - (x >= 1))) ~ _;

// One cycle of each rank's voice, drawn once into a table.
part(k) = sin(float(ba.time) * 2 * ma.PI * k / 4096);
pipe(wave, times) = rdtable(4096, wave, int(ma.frac(turn * times) * 4096));
// A voice is left out where its top would be too high to play cleanly.
under(top) = f * 0.5 * top < ma.SR * 0.45;

stopped  = part(1) + 0.3 * part(3) + 0.08 * part(5);
open     = part(1) + 0.5 * part(2) + 0.3 * part(3) + 0.15 * part(4) + 0.08 * part(5) + 0.04 * part(6);
wide     = part(1) + 0.15 * part(3) + 0.05 * part(2);
blaze    = part(3) + part(4) + 0.7 * part(6);
reed     = part(1) + 0.9 * part(2) + 0.8 * part(3) + 0.65 * part(4) + 0.5 * part(5) + 0.4 * part(6)
         + 0.3 * part(7) + 0.22 * part(8) + 0.16 * part(9) + 0.12 * part(10) + 0.08 * part(11) + 0.05 * part(12);

// Big pipes take longer to speak than small ones.
slow = en.asr(0.045, 1, 0.09, gate);
quick = en.asr(0.02, 1, 0.07, gate);

ranks = pipe(stopped, 1) * sub16 * 0.9 * slow
      + pipe(open, 2) * principal * 0.7 * slow * under(12)
      + pipe(wide, 2) * flute * 0.8 * slow
      + pipe(open, 4) * octave * 0.45 * quick * under(24)
      + pipe(open, 8) * fifteenth * 0.3 * quick * under(48)
      + pipe(blaze, 4) * mixture * 0.22 * quick * under(24)
      + pipe(reed, 2) * trumpet * 0.45 * slow * under(24);

// The puff of wind as a pipe speaks, pitched a little above the note.
puff = no.noise : fi.resonbp(min(f * 3.4, ma.SR * 0.4), 4, 1) : *(en.ar(0.003, 0.06, gate) * chiff * 0.25)
     : *(min(1, sub16 + principal + flute + octave + fifteenth + mixture + trumpet));

// More stops are louder, but not in proportion, as in a real organ.
drawn = sub16 + principal + flute + octave + fifteenth + mixture + trumpet;
process = (ranks + puff) * (1 + 0.12 * shake) * 0.5 / (1 + 0.25 * drawn);

// Runs once after all voices are mixed: the church, the volume, and a
// soft ceiling so full chords never hard-clip.
effect = _ <: church : *(volume), *(volume) : ma.tanh, ma.tanh
with {
    room = re.zita_rev1_stereo(25, 200, 5000, 1 + 5 * space, 0.8 + 4 * space, 192000);
    church(l, r) = l * dry + wl * wet, r * dry + wr * wet
    with {
        wl = (l, r : room : _, !);
        wr = (l, r : room : !, _);
        dry = 1 - 0.35 * space;
        wet = space * 0.55;
    };
};
