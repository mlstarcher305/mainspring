# Chords along a clock

A clock can carry a chord progression next to its tempo, meter and [key](KEYS.md): a list of chords, each
holding from its quarter until the next one. Like the key, the chords change no notes by themselves. They are
a fact about the music that other things read:

- **Scale MIDI effects** set to Key: `Chord` move each note to the nearest tone of the chord playing at that
  moment (looked up at the note's own time, not once per block). Where there is no chord they fall back to the
  clock's key, then to their own root and scale. Put one before an arpeggiator and held notes follow the
  progression.
- **The arrangement** shows the chords in a lane under the markers.
- **Programs and agents** read `clocks[].chords` from `state.get` to write bass lines, voicings and parts that
  fit, and can write the progression with one call.
- **Processors in the engine** get the chord at the start of each block in `TimeInfo` (`chordRoot`,
  `chordMask`) and can ask for the chord at any sample of the block with `TimeInfo::chordAtOffset`.

## In the app

The chord lane appears once a clock has chords; to show it empty, right-click the markers lane and tick
**Chord lane**. It shows the chords of the selected track's clock (the first clock when nothing is selected).

- Double-click an empty stretch to add a chord on that beat (hold Alt for the exact spot).
- Click a chord for its menu: pick a root and a type, **No chord**, **Delete**, or **New chord here** to start
  another chord at the beat you clicked.
- Drag a chord to move where it starts. It snaps to beats (hold Alt for the exact spot); a chord it is
  dropped onto gives way.
- **Type chords...** in the same menu writes a run of chords by name from that chord's place on: `C Am F G7`
  is four bars, and `C Am | F G7` is two bars of two chords each (see "By name" below).
- **Write to a clip on (track)** in the same menu turns the chords into notes on the selected track, when it
  holds MIDI clips and follows this clock: **Chords** (every tone of each chord, voiced between F3 and E4 so
  one chord leads to the next with little movement), **Bass line** (the root, or the bass note of a slash
  chord, low) or **Arpeggio** (the tones from middle C up in eighths). Under those are five with a rhythm:
  **Chords on every beat**, **Chords on the offbeats**, **Bass line in eighths**, **Bass line, root and
  fifth** and **Walking bass line** (quarters up the chord: root, third, fifth, then its seventh or sixth,
  with a step to a semitone from the next chord's bass note on the last quarter before it). With a time selection only that
  stretch is written; without one, every chord. A chord longer than a bar is played again at each bar.
  A clip already in that stretch of the lane gives way, as it does for any new clip.
- **The piano roll** tints the tones of each chord over the stretch it holds, so you can see which notes of a
  part sit in the harmony. (For a looped clip the tint covers its first pass.)

Every change is one undo step.

## From the API

```js
await sb.clocks.setChords({
  clock: 'A',
  chords: [
    { at: 0, root: 0, type: 'maj' },   // C
    { at: 4, root: 9, type: 'min' },   // Am
    { at: 8, root: 5, type: 'maj7' },  // Fmaj7
    { at: 12, root: 7, type: '7' },    // G7
  ],
});
```

```sh
signalbox clocks set-chords A '[{"at":0,"root":0,"type":"maj"},{"at":4,"root":9,"type":"min"}]'
```

- `at` is in quarters from the clock's start. `root` is 0 for C up to 11 for B.
- Types: `maj`, `min`, `dim`, `aug`, `sus2`, `sus4`, `6`, `m6`, `7`, `maj7`, `m7`, `m7b5`, `dim7`, `9`,
  `maj9`, `m9`, `add9`, `7sus4`, `11`, `m11`, `13`, `69`, `7b9`, `7#9`, `7#11`, `7b13`, `7b5`, `7#5`, and `none` for a stretch with no chord. The list lives in `engine/include/signalbox/Scales.h`.
- The list replaces the one before; an empty list clears it. Two chords at one place keep the later one, and a
  chord that repeats the one before it is dropped.
- `bass` (optional, 0 to 11) makes a slash chord: the note underneath when it is not the root.
  `{ "root": 0, "type": "maj", "bass": 4 }` is C/E. The bass note counts as a chord tone, so the Scale
  effect lets it through and the piano roll tints it. In the chord lane, a chord's menu has "Bass note".
- Results and `state.get` add each chord's `name` as written on a chart ("F#m7", "C/E").

## Chords as notes

`clips.fromChords {track, part?, from?, to?}` makes a MIDI clip on the track from the chords of its clock.
`part` is `chords` (the default), `bass`, `arpeggio`, `stabs`, `offbeat`, `bassEighths`, `bassFifths`, `strum`, `bassWalk`, `bassOctaves`, `bassKick`, `pedal`, `melody`, `line`, `answer` or `harmony`; `from` and `to` are quarters of the clock and default
to the first chord and the end of the bar the last chord starts in. It returns the clip. The notes are
ordinary notes afterwards, so the other note tools ([QUANTIZE.md](QUANTIZE.md)) work on them.

```sh
signalbox clocks write-chords a "Dm9 G13 | Cmaj9 A7"
signalbox clips from-chords keys --part chords
signalbox clips from-chords bass --part bass
```

In 6/8, 9/8 and 12/8 the beat is a dotted quarter, and the rhythm parts count in those beats: `stabs`
plays on each beat and `offbeat` on the two eighths after it, `bassFifths` and `bassWalk` move on the beats,
`bassOctaves` plays low on the beat and an octave up on the two eighths after it, and `strum` goes down on
each beat and up on its last eighth.

`bassKick` locks the bass to the drums: it plays the chord's bass note on every kick that the drum tracks
on the same clock play in the stretch (note 36, the `bd` of a pattern), each held until the next kick or
for a quarter. Change the beat and write it again to get the new rhythm. It needs a kick to follow, so it
is refused on a stretch without one; in the chord menu it is **Bass line on the kick drum**.

`answer` fills the gaps in a tune. It looks at the highest other pitched part on the clock (the melody,
as a rule) and, wherever that part rests for a beat or more after its first note, or holds one note
for about two beats or longer, writes a short phrase:
up to four eighth notes climbing the chord in force from G3, the last one held, with an eighth left free
before the tune comes back in. Write the melody first; it is refused when no other part plays in the
stretch or when the tune never rests or holds a long note. In the chord menu it is **An answering line where the melody
rests**.

`harmony` gives the tune a second voice: under each note of the highest other pitched part it writes a
note with the same start and length on the nearest chord tone a third to a sixth below, a little softer,
so the two move together and the lower one never leaves the chord. Write it again when the tune or the
chords change. In the chord menu it is **A harmony under the melody**.

`strum` plays the chords the way a rhythm guitar does: down strokes on beats 1, 2 and 4, up strokes on the
eighths between them (down, down up, up down up), counted from the bar line so a chord that changes in the
middle of a bar takes over the pattern where it is. Up strokes are softer and catch the top three notes,
and the notes of each stroke start a little apart, as strings do. In the chord menu it is **Strummed
chords**; it suits the Guitar and any plucked or struck instrument.

`bassOctaves` plays the bass note in eighths, low on each quarter and an octave up on the eighth after
it: the bouncing bass of disco and house, which sits well on the Disco and Four on the floor beats. In the
chord menu it is **Bass line in octaves**.

`pedal` holds one low note under every chord while the harmony moves above it: the first note of the
clock's key, or the root of the first chord in the stretch when the clock has no key. The note is struck
again where each chord starts, so it stays heard on an instrument that dies away. It is the sound of an
intro or a bridge that waits before the bass starts to move; in the chord menu it is **A held note under
the chords**.

`line` writes one long note a chord: the chord's third or its seventh (the sixth or the fifth when there is
no seventh), whichever is nearest the note before. Those are the two tones that tell one chord from the
next, so the line says the harmony with a single voice and moves by a step or holds where two chords share
a tone: Dm7 G7 Cmaj7 gives F, F, E. It suits strings, a pad or a soft lead under the tune, in the chord menu
as **A slow line through the chords**.

`melody` writes a first tune above the chords: four-bar phrases whose long notes land on tones of the chord
sounding there and whose short notes step between them through the clock's key (through the chord when the
clock has no key), each phrase ending on its chord's root. The same chords always give the same tune, so it
is a draft to change by hand or with the note tools, in the chord menu as **Melody sketch**.
When the tune is not the one, **Another melody sketch** right below it writes a different one in its place:
there are eight over any chords (another note to start from, the bars' rhythms in another order, the phrases
turning the other way), and the item goes round the other seven. It replaces the clips named Melody on the
selected track, in one undo step. From the API, `variation` (0 to 7) on `clips.fromChords` picks the tune.
The tune follows the meter. In 6/8, 9/8 and 12/8, where the beat is a dotted quarter, its rhythms are those
of dotted beats (a quarter and an eighth, three eighths, a dotted quarter), so no note is held across a beat
it did not start on. A bar longer than four quarters, such as 12/8 or 5/4, is sung to its end, and in 12/8
each phrase comes to rest on one long note over the last half bar.

**Arpeggio, another way** in the same submenu writes the arpeggio in one of five other shapes: **Falling**,
**Up and down**, **Broken** (the lowest tone, the top one, the middle, the top again, as a piano's left hand
often plays), **In sixteenths** and **Over two octaves**. From the API these are `variation` 1 to 5 with
`part: 'arpeggio'`; 0 is the plain rising arpeggio.

### A part on every empty track

`clips.partsFromChords {clock?, from?, to?, beat?, style?}` does the round in one call and one undo step, and so does
**Write a part on every empty track** on a chord's menu. Every track that follows the clock, holds MIDI
clips and has no clip in the stretch gets a part:

| Track | Part |
| --- | --- |
| the first with "bass" in its name | `bassFifths`: roots and fifths |
| other pitched tracks, by name | `chords`, `arpeggio`, `melody`, `strum` or `line` |
| up to three pitched tracks whose names say nothing | the `chords`, `arpeggio` and `melody` still free, in track order |
| the first drum track (a trigger track, one with the Drum Machine, or one named Drums, Kit, Perc or Beat) | `beat`: a stock beat as a pattern clip (the Backbeat, or the one `beat` names, such as `"Disco"`; the names are in [DRUMS.md](DRUMS.md)) |

A name picks the part: Keys, Piano or Chords play the chords; Arp, Pluck, Harp or Kalimba the arpeggio; Lead,
Melody, Flute or Voice the melody; Guitar, Strum, Ukulele or Banjo strummed chords. A Pad, Organ, Strings or
Choir plays the chords when no keyboard is there, and a slow line through them when one is, so a band of
Guitar, Piano and Organ gets a strum, the chords and a line. Tracks that already have a clip there are left
alone, so a second call fills only what is still empty. It returns `{clock, clips: [{track, part, clip}]}`.

```js
await sb.clocks.writeChords({ clock: 'A', text: 'Am F | C G' });
const { clips } = await sb.clips.partsFromChords({ clock: 'A' });   // one clip per empty track
```

`style` gives the whole band a feel in one word. It picks the beat (unless `beat` names another), what the
chord player does and how the bass moves; the arpeggio, the melody, the strum and the line are the same in
every style:

| Style | Beat | Chord player | Bass |
| --- | --- | --- | --- |
| `rock` (the default) | Backbeat | held `chords` | `bassFifths`: roots and fifths |
| `ballad` | Half-time | held `chords` | `bass`: held roots |
| `disco` | Disco | `offbeat`: chords on the offbeats | `bassOctaves` |
| `reggae` | One drop | `offbeat` | `bass` |
| `bossa` | Bossa nova | `stabs`: a chord on every beat | `bassFifths` |
| `swing` | Ride swing | `stabs` | `bassWalk`: a walking bass |
| `house` | Four on the floor | `offbeat` | `bassOctaves` |
| `hiphop` | Boom bap | held `chords` | `bass` |
| `shuffle` | Shuffle | `stabs` | `bassWalk` |
| `motown` | Motown | `stabs` | `bassFifths` |
| `funk` | Funk | `stabs` | `bassOctaves` |
| `reggaeton` | Dembow | `offbeat` | `bass` |
| `trap` | Trap | `chords` | `bass` |
| `waltz` | Waltz | `afterbeats`: the chord on beats two and three | `bass` |
| `sixeight` | Six eight | `arpeggio`: the chord rolled in eighths | `bass` |
| `twelveeight` | Slow blues | `arpeggio`: the chord rolled in eighths | `bass` |
| `fivefour` | Five four | `stabs` | `bass` |
| `seveneight` | Seven eight | `arpeggio`: the chord rolled in eighths | `bass` |

`project.styles` returns this table over the API, with the tempo, meter and mode of each style's stock chart.

`waltz` is the one style in three. It belongs on a clock in 3/4 (the stock beats are a bar long, and a bar
of this one is three beats) and is refused on any other; `project.fromChart` sets 3/4 itself when the
chart's first line names no meter. `sixeight` is the same for 6/8: its beat puts the kick on the first
eighth and the snare on the fourth, the chord player rolls the chord in eighths (a track named for an
arpeggio holds the chords instead), and it is refused on a clock that is not in 6/8. `twelveeight` is the slow blues, for a clock in 12/8 only:
four slow beats of three eighths each, with the snare on the second and fourth. `fivefour` is for a clock in
5/4 only: its beat counts three beats and two (kick on one and four), the chords are short on every beat and
the bass holds the root. `seveneight` is for a clock in 7/8 only: its beat counts two, two and three eighths
(kick on the first and fifth, snare on the third and seventh) and the chord rolls in eighths. On a clock in
3/4, 5/4, 6/8, 7/8 or 12/8 `project.restyle` refuses the styles in four.

```js
await sb.clips.partsFromChords({ clock: 'A', style: 'reggae' });   // one drop, offbeat chords, held roots
```

`project.restyle {style}` changes the style of parts that are already written: see
[TIME-EDITS.md](TIME-EDITS.md).

For agents: a template with instruments on its tracks, `clocks.writeChords` and this call give a sketch to
play in three steps. To choose the parts yourself, call `clips.fromChords` once per track.

### When the chords change afterwards

Clips do not follow the chord lane by themselves: change a chord and the parts written earlier still play the
old one. **Fit every part to the chords**, on a chord's menu, moves the notes of every MIDI clip on the
clock's pitched tracks onto the chords as they are now, each note to the nearest tone of the chord in force
where it starts (drum tracks are left alone; with a time selection, only the clips that overlap it). It is
one undo step, and nothing happens when every note already fits. Notes that step between chord tones land on
chord tones too, so a melody comes out plainer: for a tune, **Another melody sketch** is often the better
answer. A clip that loops is fitted to the chords under its first pass. From the API:

```js
await sb.clocks.writeChords({ clock: 'A', text: 'Am F | C E7' });   // a new last chord
const { clips, notes } = await sb.clocks.fitParts({ clock: 'A' });  // every part follows
```

### An ending

A sketch that just stops sounds unfinished. **End the song on a held chord**, on the timeline's right-click
menu, writes one more clip at the bar line after the last MIDI clip, on every track that plays: pitched
tracks strike the home chord once and hold it for two bars, a part whose notes lie low holds its root, and
drum tracks play one kick with a crash. The home chord is the tonic chord of the key there, or without a key the first
chord on the chord lane. The clips are named Ending; it is one undo step.

```js
await sb.clips.addEnding({ clock: 'A', bars: 2 });    // returns {clock, from, clips: [{track, part, clip}]}
```

**Slow down into the end**, the next item on that menu, makes the last two bars of the clock slow down
steadily to 70 percent of the tempo, the way a band eases into its last chord. It writes two tempo changes:
a ramp that starts at the bar line two bars before the end of the last clip, and the slower tempo at the
end. Use it before End the song on a held chord, so the band slows into the chord and the chord is held at
the slower tempo. It is refused when the tempo already changes in those bars, on a linked clock, and on a
clock with no clips; it is one undo step, and the tempo changes can be edited afterwards like any others.

**End the song on a repeat that fades out**, on the same menu once the song has markers, is the record
ending: the last section that has clips plays once more and the repeat fades to silence, as **Duplicate
this section** and **Fade this section** > Out would do by hand ([Time edits](TIME-EDITS.md)). It is one
undo step. Over the API this is `markers.fadeOutEnding` with no parameters; it returns the repeat's marker
and how many strips got the fade.

```js
await sb.clocks.slowEnding({ clock: 'A', bars: 2, to: 70 });  // 1 to 8 bars, to 30..95 percent; returns the clock
```

## The chords of the key

When the clock has a key, a chord's menu on the chord lane starts with **In C Major** (or whatever the key
is there): the seven chords built on the steps of the scale, as triads and as sevenths. Picking from that
list keeps a progression inside the key without working the chords out. Scales that do not have seven
notes offer no list.

```js
const { chords } = await sb.clocks.keyChords({ clock: 'A' });            // C Dm Em F G Am Bdim in C major
const one = (step) => chords.find((c) => c.step === step);
await sb.clocks.setChords({ clock: 'A', chords: [1, 6, 4, 5].map((s, i) => ({ at: i * 4, root: one(s).root, type: one(s).type })) });
```

`sevenths: true` gives four-note chords, and `at` picks the key in force at a quarter on a clock with key
changes. The function behind it is `chordsOfKey` in `engine/include/signalbox/Scales.h`.

Under it, **Write a progression from here** lists stock progressions spelled in that key, a bar a chord: in
C major `C G Am F`, `C Am F G`, `Am F C G`, `C F G F`, `C Bdim Am G`, `Dm7 G7 Cmaj7 Am7`, `Cmaj7 Am7 Dm7 G7`,
`C F Am G`, `Am G F G`, `F C G Am`, `Am7 Dm7 G7 Cmaj7`, `Fmaj7 G7 Em7 Am7`, the Canon's eight bars and a twelve-bar blues. Picking one writes it from the chord clicked on, over the
chords that were there. **The chords from here on** then makes each chord from that one on twice as long or
half as long, for a progression that should move every two bars, or twice a bar. The list is `progressions()` in the same header; from the API,
`clocks.progressions {clock, at?}` returns the same list spelled in the clock's key (`{name, steps, text, bars}`
each), and `text` goes straight to `clocks.writeChords`.

**Chord colour from here on** makes the chords from the one clicked on plainer or richer in one step:
**Plain triads**, **Sevenths** or **Ninths**. With a time selection it is **Chord colour of the selected
chords**. When the clock has a key the sevenths and ninths are the key's own, so in C major `C G Am F`
becomes `Cmaj7 G7 Am7 Fmaj7`, and a chord whose ninth lies outside the key (E minor in C major) stays a
seventh. Without a key a major chord gets a major seventh and a minor chord a minor seventh. Suspended and
augmented chords are left as they are and a bass note stays. It is `colourChords()` in
`engine/include/signalbox/Scales.h`.

**The chords from here on** also has **Pushed: each change an eighth early**. Every chord after the one
clicked that starts on a beat comes in an eighth before it, the way a band anticipates a change, and the
parts written from the chords afterwards take the pushed places. A chord already off the beat stays, so
choosing it twice does nothing more. **With every change back on the beat** moves the chords that are off
the beat to the next beat. It is `pushChords()` in `engine/include/signalbox/Scales.h`.

These chord tools are API methods too, so a script or an agent can shape a progression the same way:

```js
await sb.clocks.colourChords({ clock: 'a', colour: 'sevenths' });          // triads | sevenths | ninths, from?, to?
await sb.clocks.paceChords({ clock: 'a', factor: 2 });                     // each chord twice as long, from?
await sb.clocks.repeatChords({ clock: 'a', from: 0, to: 16, until: 64 });  // four bars fill sixteen
await sb.clocks.pushChords({ clock: 'a' });                                 // each change an eighth early; by: 'sixteenth' | 'none', from?, to?
await sb.clocks.stepBass({ clock: 'a' });                                  // C G Am becomes C G/B Am; roots: true undoes it
```

Each returns the clock with its chords and is one undo step.

**With the bass moving by step**, in the same **The chords from here on** submenu, looks for chords whose
root leaps from the bass note before and puts the chord's third or fifth in the bass when that note lies a
step from the bass notes on both sides: C G Am becomes C G/B Am, and F C Dm becomes F C/E Dm. Chords that
already connect, chords with a bass note of their own and those no inversion helps stay as they are, and the
item is grey when nothing would change. **With the roots in the bass** takes every bass note from there on
away again. Bass parts written from the chords follow the bass notes.

**Repeat the chords** fills the song with a progression written once. With a time selection it is **Repeat
the selected chords**, and the chords of that stretch are written again and again after it; without one the
stretch is every chord, up to the end of the bar the last one starts in. **To the end of the song** runs to
the end of the last clip, and **To the next marker** stops at the next section, so a verse can loop its own
four bars. The passes go over the chords that were there, a pass that does not fit is cut short, and what
comes after stays (`repeatChords` in `Scales.h`).

**Swap for** on a chord's menu lists chords that can stand in for it, each with a word on what it is: the
relative minor or major (`C` to `Am`, `Am7` to `Cmaj7`), the other mode on the same root, the suspended
chord, the chord with a seventh or a ninth added, the plain triad, and for a dominant seventh the chord a
tritone away (`G7` to `C#7`). **Lead into the next chord** puts the dominant seventh of the next chord half
way between the two: between `C` and `Am` it adds `E7`. It is greyed when there is no next chord, when the
two are under a quarter apart, or when the chord is already a dominant on that root. Both are edits of the
chord list (`chordSwaps` and `leadIntoNext` in `Scales.h`); from the API, write the chords you want with
`clocks.setChords`.

### What a chord is in the key

Rest the pointer on a chord in the chord lane and its tip says what the chord is in the key there: "G7 is
V7 in C Major", "Am is vi in C Major", and for a chord that borrows notes, "D7 is II7 in C Major, with
notes from outside the key". Roman numerals describe how a progression works whatever key it is in: the
steps count the key's own scale (in A minor, C is III), small letters mean a minor third, `°` is diminished
and `ø` half diminished, and a root between two steps is written flat (`bVII`).

Scripts and agents read the whole lane that way, which is the short form to compare, continue or explain
a progression:

```js
const { text, chords } = await sb.clocks.chordNumerals({ clock: 'A' });
// text: "I V7 vi II7"; chords: [{at, name, numeral, inKey, key: {root, scale}}]
```

A chord where the clock has no key has `numeral`, `inKey` and `key` null. The function behind both is
`chordNumeral` in `engine/include/signalbox/Scales.h`.

### A chord chart

Right-click a chord and choose **Copy the chord chart** to put the whole song's chords on the clipboard as
a chart, ready to paste into a message, a note or a page to print for the band. **By name** writes the
chords as they are; **By their place in the key** writes numerals, which read the same in any key.

```
C Major, 80 BPM, 4/4

Intro (3 bars)
| Dm9 | G13 | Cmaj9 |

Groove (6 bars)
| A7b13 | Dm9 | G13 | Cmaj9 |
| A7b13 | Dm9 |
```

The first line has the key at the start, the tempo and the meter. Each section (the stretch from one
marker to the next) follows with its name and length and its bars four to a line. Chords that share a bar
stand side by side, and a bar that repeats the single chord of the bar before is written `%`. What lies
before the first marker is called Start, and a song without markers or clips is charted as one stretch.

Scripts and agents get the same text from `clocks.chordChart {clock, numerals?}`. A row of the chart goes
back in through `clocks.writeChords` as it stands, bar lines and `%` included, and a row of numerals is
written in whatever key the clock has by then, which makes the pair a way to move a progression to another
key or another song.

**Paste a chord chart here**, on the same menu, goes the other way: the text on the clipboard is written
from the chord you clicked, and each section the chart names gets a marker. It takes a chart copied from
another Signalbox song, and also one typed anywhere:

```
Verse
| C | % | F G | G7 |

Chorus
Am F C G
```

Each line is a row of chords as **Type chords** reads them (with bar lines, or without them a bar for each
chord; numerals work where the clock has a key) or the name of the section that starts with the next row.
A line is a name when it is not chords. To call a section `A` or `B`, which are chords too, write `A:` or
`[A]`. Sections of the same name get the same colour, and markers that were inside the stretch the chart
covers are replaced when the chart names sections. It is one undo step. Over the API this is
`clocks.writeChart {clock, text, at?}`, which returns the clock, the `markers` it made and the quarter
where the chart ends; for an agent it is the shortest way to lay out a whole song's harmony and form in
one call, before `clips.partsFromChords` writes the parts.

## Chords from a clip

The other way round: play or draw the chords, then right-click the clip and choose **Write its chords to
the chord lane**. A chord is read wherever notes start and three or more notes of different names then
sound together, so a strummed chord counts once and a melody note over held notes is read with them. The
lowest note is the root when a chord fits that way (C, E, G, A over A is Am7) and the bass of a slash
chord when it does not (E, C, G is C/E). A chord may be played without its fifth. Notes that fit no chord in the list are passed over, and a lone
note or two notes leave the chord before them standing. The chords go on the track's clock over the
clip's stretch, in place of the chords that were there; chords before and after it stay, and the chord that held where the
clip ends takes over again there.

```js
const clock = await sb.clocks.chordsFromClip({ track: 'keys', clip: 'c3' });
console.log(clock.chords.map((c) => c.name).join(' '));
```

The call is refused when the clip holds no chords. The function behind it is `chordsFromNotes` in
`engine/include/signalbox/Quantize.h`.

### From all the parts together

Often no single clip holds the chord: the bass plays the root and a pad two notes above it. **Read the
chords from the parts** reads every pitched part on the clock together (MIDI clips that are not muted, on
tracks without a drum rack) and writes the chords over the stretch they cover. It is on a chord's
right-click menu, and on the timeline's right-click menu while the chord lane is still empty, which is
where a song that began as played parts starts using the chord tools.

It writes a chart by the bar. In each bar the time every note name sounds is added up, and the chord that
covers most of it wins, with the lowest note counting towards the root; a note heard for under a tenth of
the time is taken as passing, so a walking bass or a run in the melody does not write chords of its own. A
bar gets two chords only when its two halves plainly differ, and a bar with fewer than three note names
keeps the chord before it. The chart is as good as what is played: read back from the Demo song it gives
the written Dm9, G13, Cmaj9 again, and names the A7b13 as A7#5 because nobody plays its fifth.

```js
const clock = await sb.clocks.chordsFromParts({ clock: 'A' });
```

The call is refused when no chord sounds anywhere. It is one undo step. The function behind it is
`chordsByBar` in `engine/include/signalbox/Quantize.h`.

## Fitting notes to the chords

In the piano roll, **Tools > Fit to the chords** moves each note (or each selected note) to the nearest
tone of the chord in force where the note starts, so a melody or bass line written over one progression
fits another. Ties go down, a slash chord's bass note counts as a tone, and notes before the first chord
or under N.C. stay. The Scale effect does this to notes as they are played; this writes it into the clip.

```js
const { changed } = await sb.clips.fitToChords({ track: 'lead', clip: 'c7' });
```

The function behind it is `fitNotesToChords` in `engine/include/signalbox/Quantize.h`.

## By name

`clocks.writeChords` takes chords the way they are written on a chart:

```js
await sb.clocks.writeChords({ clock: 'A', text: 'Dm7 G7 | Cmaj7 | % A7', at: 16 });
```

```sh
signalbox clocks write-chords A "C Am F G7"
```

- Bars are separated by `|` and the chords inside a bar share it evenly. Without any `|`, each chord gets a
  bar of its own. A bar is as long as the clock's meter makes it at `at` (default 0).
- A chord is a root (`C`, `F#`, `Bb`) and a type from the list above, written as on a chart (`Am`, `F#m7`,
  `Bbmaj7`, `Gsus4`, `Bdim`). Other common spellings work too: `min` and `-` for minor, `M7` for maj7, `+`
  for aug, `sus` for sus4. A slash chord names the note underneath after a `/`: `C/E`, `Dm7/G`. Altered chords are written `G7b9`, `E7#9`, `C7#11`, `A7b13`, and six nine is `C6/9` (its slash belongs to the type, so `C6/9/E` puts E underneath). `N.C.` is a stretch with no chord and `%` holds the chord before it.
- Chords already inside the stretch the text covers are replaced and the rest stay. When chords follow
  further along, a chord the stretch cuts into picks up again where the text ends; typed past the last
  chord, the last typed chord holds. It is one undo step.
- A word that is not a chord fails with error 1004, names the word and changes nothing.

### By their place in the key

Where the clock has a key, a chord can be written as its place in the key instead of by name, so one line
gives the same progression in any key:

```js
await sb.clocks.setKey({ clock: 'A', root: 7, scale: 'major' });      // G major
await sb.clocks.writeChords({ clock: 'A', text: 'I V | vi IV' });     // G D | Em C
await sb.clocks.writeChords({ clock: 'A', text: 'ii7 V7 | Imaj7', at: 8 });
```

- Roman numerals count the steps of the key's own scale, as the chord tips and `clocks.chordNumerals` write
  them: capitals for major, small letters for minor (`vi`, `ii7` is a minor seventh), `b` or `#` in front
  for a root between two steps (`bVII`), `°` or `dim` for diminished (`vii°`) and `ø7` for half diminished.
  What follows the numeral is a chord type as above: `V7`, `Imaj7`, `IVsus4`, `V7b9`.
- Numbers work the same way for people who write charts that way: `1 6m | 4 5`, `2m7 5sus4`. A number
  alone is a major chord, so minor is written with its `m`.
- In a minor key the steps are those of the minor scale: in A minor `III` is C and `VII` is G.
- Names and numerals mix in one line (`I | Bb | IV`). They are read in the key where the text starts (`at`)
  and stored as the chords they name, so a later key change does not move them; to move a progression
  with the key, use Transpose.
- A numeral on a clock with no key there fails with error 1004 and says so.

In the app, **Type chords...** on the chord lane's menu takes the same text.

## In the project file

```json
"clocks": [{ "id": "A", "bpm": 120, "meter": [4, 4],
             "chords": [{ "at": 0, "root": 0, "type": "maj" }, { "at": 4, "root": 9, "type": "min" }] }]
```

A chord type this version does not know is left out on load.

## Not yet

- Plugins do not receive the chords. WebAssembly modules do: export `sb_harmony` ([WASM.md](WASM.md)).
