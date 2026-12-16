// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Quantize: pulls the notes of a MIDI clip toward a grid. An edit made on
// the notes themselves (unlike a track's swing, which only changes how they
// play), so it is undone like any other note edit.
#pragma once

#include <cstdint>
#include <utility>
#include <vector>

#include "signalbox/Clip.h"
#include "signalbox/Scales.h"

namespace signalbox {

struct QuantizeOptions {
    double grid = 0.25;      // quarters between grid lines (0.25 = sixteenths)
    double strength = 1.0;   // 0..1: how far each note moves toward its line
    double swing = 0.0;      // 0..Groove::kMaxSwing: every second line sits this share of a step late
    bool ends = false;       // also move note ends to the grid (never shorter than one step)
    // Where a grid line falls, in the notes' own quarters. A clip that starts
    // off the grid passes the distance back to the line before it, so notes
    // land on the timeline's grid and not the clip's.
    double origin = 0.0;
};

// The grid line (with swing) nearest to `q`.
double quantizeTarget(double q, const QuantizeOptions& options);

// Quantizes `notes` in place: all of them, or only the indices in `which`
// (out-of-range indices are skipped). Starts never go below 0. Returns how
// many notes changed.
int quantizeNotes(std::vector<ClipNote>& notes, const QuantizeOptions& options, const std::vector<int>& which = {});

// Glides: gives each note a bend of its own that slides, over its last
// `glide` quarters (at most its second half), to the pitch of the note that
// follows it, the way a singer or a fretless bass joins two notes. The note
// that follows is the one among `which` (all notes when empty) that starts
// next, within a quarter of a quarter after this one ends; of several
// starting together, the nearest in pitch. A note's earlier bend is
// replaced. Notes with nothing to slide to, or more than the bend range (48
// semitones) away, are left alone. Returns how many notes changed.
int glideNotes(std::vector<ClipNote>& notes, const std::vector<int>& which = {}, double glide = 0.25);

// Legato: each note lasts until the next one starts (the next start after
// its own among the notes looked at), so a line has no gaps and no overlaps.
// The last notes keep their length. Returns how many notes changed.
int legatoNotes(std::vector<ClipNote>& notes, const std::vector<int>& which = {});

// Humanize: moves each start up to `timing` quarters earlier or later and
// each velocity up to `velocity` up or down (kept from 0.05 to 1), by
// chance. The same `seed` gives the same result. Starts never go below 0.
// Returns how many notes changed.
int humanizeNotes(std::vector<ClipNote>& notes, const std::vector<int>& which = {}, double timing = 0.02, float velocity = 0.08f,
                  uint32_t seed = 1);

// Strums: where two or more of the notes start together (a chord), each
// starts `step` quarters after the one below it (above it when `down`), the
// way a hand crosses the strings. The notes still end where they ended, and
// none is made shorter than `step`, so a very short chord is strummed as far
// as it has room. Returns how many notes changed.
int strumNotes(std::vector<ClipNote>& notes, const std::vector<int>& which = {}, double step = 0.0625, bool down = false);

// Transpose: moves each note `steps` up (down when negative). With `mask` 0
// a step is a semitone. With a scale (`root` 0 to 11 and a mask from
// Scales.h) a step is the next note of that scale, and a note outside the
// scale counts from the scale note nearest to it. A note that would leave
// the 128 MIDI notes stays where it is. Returns how many notes changed.
int transposeNotes(std::vector<ClipNote>& notes, const std::vector<int>& which = {}, int steps = 12, int root = 0,
                   uint16_t mask = 0);

// Harmony: adds, for each note, a second note `steps` away that starts and
// ends with it, a little softer. Steps count as in transposeNotes: semitones
// with `mask` 0, notes of the scale otherwise, so 2 in a key is a third above
// and -5 a sixth below. A note whose harmony would leave the 128 MIDI notes,
// or already has a note there at its start, gets none. The new notes follow
// the old ones in the list. Returns how many were added.
int harmonizeNotes(std::vector<ClipNote>& notes, const std::vector<int>& which = {}, int steps = 2, int root = 0,
                   uint16_t mask = 0);

// Echo: after each note come `repeats` copies (1..16), `step` quarters apart
// (at least 1/64), each `decay` (0.1..1) times as loud as the one before. A
// copy that would start at or after `end` (0 = no end) is left out, and so
// is one that would start where a note of its pitch already starts. The new
// notes follow the old ones in the list. Returns how many were added.
int echoNotes(std::vector<ClipNote>& notes, const std::vector<int>& which = {}, double step = 0.5, int repeats = 3,
              double decay = 0.6, double end = 0.0);

// Makes notes last `factor` times as long and sit `factor` times as far
// apart: 2 is half speed, 0.5 double speed. Every note (`which` empty) is
// measured from the clip's start; chosen notes from the earliest of them, so
// a phrase stays where it begins. Each note's own expression is stretched
// with it. `factor` must be from 1/16 to 16. Returns how many notes changed.
int scaleNoteTimes(std::vector<ClipNote>& notes, const std::vector<int>& which = {}, double factor = 2.0);

// Divide: each note becomes `parts` notes of equal length filling the same
// time (a held hi-hat becomes a roll). The pieces keep the note's pitch,
// velocity and chance; its own expression is dropped. A note whose pieces
// would be shorter than 1/64 of a quarter is left whole. Returns how many
// notes were divided; 0 when parts is not from 2 to 64.
int divideNotes(std::vector<ClipNote>& notes, const std::vector<int>& which = {}, int parts = 2);

// Lengths. Each note lasts `fixed` quarters when that is above 0, else its
// own length times `scale` (0.5 is staccato). Starts stay. Kept from 1/64 of
// a quarter to 4096. Returns how many notes changed.
int changeNoteLengths(std::vector<ClipNote>& notes, const std::vector<int>& which = {}, double scale = 1.0, double fixed = 0.0);

// Join: notes of the same pitch that touch or overlap become one note, from
// the first start to the last end, with the first one's velocity, chance and
// expression. Undoes a Divide, and clears doubled notes left by recording
// over a part. Returns how many notes went away.
int joinNotes(std::vector<ClipNote>& notes, const std::vector<int>& which = {});

// Keep one line of a part: the top line (the melody over chords) or the
// bottom line (the bass under them). A note goes when another of the notes
// worked on sounds with it for more than 1/64 of a quarter and is higher
// (Top) or lower (Bottom). Notes sounding alone stay. Returns how many notes
// went away.
enum class NoteLine { Top, Bottom };
int keepNoteLine(std::vector<ClipNote>& notes, const std::vector<int>& which = {}, NoteLine line = NoteLine::Top);

// Rotate: every note starts `by` quarters later (earlier when negative) and
// a note pushed past `span` comes round to the front, so a pattern keeps its
// length and its notes while its downbeat moves. `span` is the length of
// the clip's content (its loop, when it loops) and must be above 0. A note's
// length is cut where it would pass the end. Returns how many notes moved.
int rotateNotes(std::vector<ClipNote>& notes, const std::vector<int>& which, double by, double span);

// Thin a part out. EveryOther: the notes worked on are taken place by place
// (notes starting within 1/64 of a quarter of each other are one place, so
// a chord stays whole) and every second place goes, the first stays.
// OnBeats: a note goes unless it starts within 1/32 of a whole quarter of
// the clock; `offset` is where the notes' zero lies on the clock (the clip's
// start less its offset). OddBars and EvenBars leave room for an answer:
// counted in bars of `bar` quarters from `offset` before the notes' zero
// (for these two, the clip's offset negated, so the count starts where the
// clip does), OddBars keeps the notes that start in the first, third, fifth
// bar and EvenBars those in the bars between. Returns how many notes went
// away.
enum class NoteThin { EveryOther, OnBeats, OddBars, EvenBars };
int thinNotes(std::vector<ClipNote>& notes, const std::vector<int>& which = {}, NoteThin keep = NoteThin::EveryOther,
              double offset = 0.0, double bar = 4.0);

// One part in another's rhythm: the pitches of `notes` played where `rhythm`
// plays. `rhythm` is the other part as heard (starts from 0), `rhythmSpan` its
// length; it is repeated end to end over `span`, the length of the notes'
// own content. Rhythm notes that start within 1/64 of a quarter are one
// place, with the longest length and the loudest velocity among them. At each
// place the pitches sounding in `notes` there are played (or, in a gap, those
// that started last before it; before the first note, the first ones), each
// for the rhythm's length. Returns the new notes; empty when either part has
// none or a span is not above 0.
std::vector<ClipNote> notesInRhythm(const std::vector<ClipNote>& notes, const std::vector<ClipNote>& rhythm, double rhythmSpan,
                                    double span);

// Brings notes into a range of pitches: each chosen note below `low` goes up
// by octaves until it is in the range, each above `high` comes down. The
// note names stay, so a part written for one instrument fits another (a bass,
// a kalimba). The range has to span an octave less a semitone at least (high
// - low >= 11) so every note name has a place. Returns how many notes moved,
// or -1 for a range too narrow or outside 0..127.
int foldNotes(std::vector<ClipNote>& notes, const std::vector<int>& which, int low, int high);

// Mirror. Time: the notes play backwards within the stretch they cover (from
// the first start to the last end), each keeping its length, and a note's own
// expression runs backwards with it. Pitch: the line turns upside down around
// the middle of its lowest and highest notes, so it stays in the same range.
// Returns how many notes changed.
enum class NoteMirror { Time, Pitch };
int mirrorNotes(std::vector<ClipNote>& notes, const std::vector<int>& which = {}, NoteMirror axis = NoteMirror::Time);

// Velocities. Without a ramp each becomes velocity x scale + offset. With one
// (rampFrom and rampTo from 0 to 1) the notes go from rampFrom at the first
// start to rampTo at the last, in a straight line: a crescendo or its
// opposite, or one level for all when the two are equal. Kept from 0.01 to 1.
// Returns how many notes changed.
struct VelocityChange {
    double scale = 1.0;
    double offset = 0.0;
    double rampFrom = -1.0, rampTo = -1.0;  // both 0..1 for a ramp
    // Accents, applied last: with `accent` above 0, a note that starts within
    // 1/32 of a quarter of a multiple of `accentEvery` quarters (counted from
    // `accentOffset` before the notes' zero) gets `accent` more and every
    // other note half of `accent` less.
    double accent = 0.0;
    double accentEvery = 1.0;
    double accentOffset = 0.0;
};
int changeNoteVelocities(std::vector<ClipNote>& notes, const std::vector<int>& which, const VelocityChange& change);

// Notes that play the chords along a clock between two quarters, with starts
// counted from `from`. Chords: every tone of each chord in one register
// (F3 up to E4), so one chord leads to the next with little movement. Bass:
// the root, or the bass note of a slash chord, low. Arpeggio: the tones from
// middle C up, one after another in eighths. A chord that lasts longer than
// `bar` quarters is played again at each bar from where it starts; a stretch
// with no chord is left empty. The rhythm parts count from where each chord
// starts: Stabs plays the chord short on every quarter, Offbeat on the
// eighth between quarters, BassEighths the bass note in eighths, and
// BassFifths the bass note and the fifth above it turn about, in quarters.
// BassWalk walks in quarters up the chord (root, third, fifth, then its
// seventh or sixth) and, on the last quarter before a chord on another bass
// note, steps to the note a semitone from that note.
// Melody sketches a tune above the chords in four-bar phrases counted from the
// bar `from` is in: long notes on a tone of the chord sounding there, short
// ones stepping between them through the key (`keyRoot` and `keyMask`, a
// scale's mask; without one, through the chord), each phrase ending on its
// chord's root. The same chords give the same tune; `variation` (0 to 7)
// gives seven others: another note to start from, the bars' rhythms in
// another order, the phrases turning the other way. `beat` is the length of
// the meter's beat in quarters: at 1.5 (6/8, 9/8, 12/8) the rhythms are those
// of dotted beats (a quarter and an eighth, three eighths, a dotted quarter).
// A bar longer than four quarters (three in dotted beats) is filled to its end.
// Variations 8 to 15 are the same eight as solos: lines in eighth notes that
// reach a little higher, which Session::soloInSection and addSolo write.
// The rhythm parts count in dotted beats too when `beat` is 1.5: Stabs and
// BassFifths land on the beats, BassWalk steps on them, Offbeat is the two
// eighths after each beat, BassOctaves goes up for those two eighths, and
// Strum is down on each beat and up on its last eighth.
// For Arpeggio `variation` picks the shape: up (0), down (1), up and down
// (2), broken as low, top, middle, top (3), up in sixteenths (4), up over two
// octaves (5); past 5 it starts over.
// Line writes one long note a chord, the kind of slow inner line strings or a
// pad voice play: the chord's third or its seventh (the sixth or the fifth
// when it has no seventh), whichever lies nearest the note before, so the
// line moves by a step or stays where a tone is shared (Dm7 G7 Cmaj7 gives
// F, F, E). It starts on the third nearest the F above middle C and stays
// between the A below middle C and the G an octave and a half above it.
// Strum is the chord strummed like a rhythm guitar: down on beats 1, 2 and 4 of each four quarters, up on the
// eighths between (down, down up, up down up), the up strokes softer and on the top three notes, each stroke
// spread a little from string to string.
// BassOctaves is the bass note in eighths, low on the beat and an octave up between the beats.
// Pedal holds one low note under every chord: the key's first note, or the first chord's root when
// there is no key; it is struck again where each chord starts.
// BassKick is a bass line locked to the kick drum; it needs the kick's hits,
// so Session::clipFromChords gathers them and calls bassOnHits below
// (notesFromChords itself writes nothing for it).
// Afterbeats is the chord short on every quarter but a bar's first (bars counted from quarter 0 in steps
// of `bar`): the "pah pah" of a waltz, over a bass that takes the one.
enum class ChordPart { Chords, Bass, Arpeggio, Stabs, Offbeat, BassEighths, BassFifths, BassWalk, Melody, Line, BassKick, Pedal, BassOctaves, Strum, Answer, Harmony, Afterbeats };
std::vector<ClipNote> notesFromChords(const std::vector<ChordPoint>& chords, double from, double to, ChordPart part,
                                      double bar = 4.0, int keyRoot = 0, uint16_t keyMask = 0, int variation = 0, double beat = 1.0);

// A bass note on every hit: at each of `hits` (quarters of the clock, any
// order; those within a hundredth of a quarter count once) inside [from, to)
// the bass note of the chord in force there, low as for the Bass part, held
// until the next hit or for a quarter, whichever is shorter. Hits before the
// first chord write nothing. Note starts are relative to `from`.
std::vector<ClipNote> bassOnHits(const std::vector<ChordPoint>& chords, double from, double to, std::vector<double> hits);

// An answering line: short rising phrases of chord tones in the rests of
// another part. `sounding` holds that part's notes as [start, end) in quarters
// of the clock. Wherever it rests for a quarter or more inside [from, to),
// after its first note, or holds one note for a quarter and three sixteenths
// more (then from an eighth after that note starts), up to four eighth notes
// climb the chord in force (in
// the octave and a half from G3), the last one held, with an eighth left free
// before the part comes back in. Note starts are relative to `from`.
std::vector<ClipNote> answerInRests(const std::vector<ChordPoint>& chords, double from, double to,
                                    std::vector<std::pair<double, double>> sounding);

// A second voice under a tune: for each note of `tune` (starts in quarters of
// the clock) that begins inside [from, to), a note with the same start and
// length on the nearest tone of the chord in force that lies a minor third to
// a major sixth below it, a little softer. A note with no chord under it gets
// none. Note starts are relative to `from`.
std::vector<ClipNote> harmonyUnder(const std::vector<ChordPoint>& chords, double from, double to, const std::vector<ClipNote>& tune);

// Chord inversion: in each chord (notes that start within an eighth of a
// quarter of one another, two or more of them), Up lifts the lowest note by
// octaves until it sits on top, and Down drops the highest note under the
// rest. The same chord in another shape. A note that would leave the MIDI
// range stays. Smooth leads one chord into the next: each note of a chord
// goes to the octave nearest the middle of the chord before it (the first
// chord stays), so the chords sit close together and the hands hardly move.
// Open spreads a chord of three or more pitches: the second note from the top
// drops an octave (a "drop 2" voicing), which lets a close chord breathe;
// Close gathers every note into the octave above the chord's lowest note (a
// note that doubles the lowest sits an octave above it). Neither moves a note
// onto a pitch the chord already holds.
// Returns how many notes moved.
enum class ChordTurn { Up, Down, Smooth, Open, Close };
int turnChords(std::vector<ClipNote>& notes, const std::vector<int>& which = {}, ChordTurn turn = ChordTurn::Up);

// Arpeggiate: each chord (as for chord inversion: chosen notes that start
// within an eighth of a quarter of one another, two or more pitches) is
// played one note at a time instead, a note every `step` quarters from the
// chord's start to where its longest note ends, going round its pitches Up,
// Down, or up and back (UpDown, the ends not repeated). Each note takes the
// velocity of the chord's note of that pitch; note expression is dropped. A
// chord too short for two steps stays. The notes kept come first in the list,
// then the new ones in time order. Returns how many chords were changed.
enum class ArpOrder { Up, Down, UpDown };
int arpeggiateNotes(std::vector<ClipNote>& notes, const std::vector<int>& which = {}, double step = 0.5, ArpOrder order = ArpOrder::Up);

// The other way round: names the chords a part plays. A chord is read at each
// place where notes start (starts within an eighth of a quarter of one another
// count as one place, so a strummed chord is one chord) and three or more
// notes of different names then sound together; fewer leave the chord before
// it standing. The lowest note is taken as the root when a chord fits that
// way ("C6" over C, "Am7" over A), and as the bass of a slash chord when it
// does not ("C/E"). A chord may be played without its fifth. Notes that fit
// no known chord are passed over. Each
// chord's quarter is the place its notes start, to the nearest sixteenth;
// a chord that repeats the one before it is left out.
std::vector<ChordPoint> chordsFromNotes(const std::vector<ClipNote>& notes);

// A chord chart from parts playing together: one chord a bar, or two when
// the halves of a bar plainly differ. `barLines` are the quarters where the
// bars start, with the end of the last bar as its last entry. In each bar the
// time every note name sounds is added up and the chord that covers most of
// it wins: time on its tones counts for it, time on other notes against it, a
// tone that never sounds a little against it, and the lowest note being its
// root for it. So passing notes and a walking bass do not write a chord of
// their own. A bar with fewer than three note names keeps the chord before
// it; a chord that repeats the one before is left out.
std::vector<ChordPoint> chordsByBar(const std::vector<ClipNote>& notes, const std::vector<double>& barLines);

// Fit to the chords: each note moves to the nearest tone of the chord in
// force where it starts (ties go down; a slash chord's bass note counts as a
// tone). `chords` are sorted by quarter on the clock; a note starts on the
// clock at `offset` + its own start. Notes before the first chord, and under
// "no chord", stay. Returns how many notes moved.
int fitNotesToChords(std::vector<ClipNote>& notes, const std::vector<int>& which, const std::vector<ChordPoint>& chords,
                     double offset = 0.0);

// Guesses the key a part is in: the major or minor key whose usual weight of
// notes (the Krumhansl-Kessler profiles) fits best how long each note name
// sounds. Needs notes of at least three different names; returns false
// otherwise. `root` is 0-11 with C = 0. A relative major and minor share
// their notes, so the guess between those two leans on which notes are held
// longest: check it by ear.
bool keyFromNotes(const std::vector<ClipNote>& notes, int& root, bool& minor);

}  // namespace signalbox
