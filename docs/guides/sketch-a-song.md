# Sketch a song from a chord chart

From nothing to the outline of a whole song in a few minutes: a template with
sounds on its tracks, four bars of chords, a part on every track, six sections
with parts coming and going, a break, an ending and a first stereo picture.
Every step is a menu item in the app and one call over the API, so this page
works for a person with a mouse and for an agent with a script. Each step is
one undo step.

It is a sketch. The parts are plain on purpose, and every clip it writes is an
ordinary clip to open and change afterwards.

## In the app

1. **Start from a template.** File > New from Template > Band (or Electronic,
   Lo-fi, Ambient, Orchestra sketch). The tracks come with instruments.
2. **Write four bars of chords.** Double-click the chord lane under the ruler
   at bar 1 and type a chord, or right-click a chord and pick from
   **Write a progression from here**. Set a key first (the key button on the
   clock's strip in the header) and the chord menu offers the chords of that
   key. See [Chords](../CHORDS.md) and [Keys](../KEYS.md).
3. **Give every track a part.** Right-click a chord and choose
   **Write a part on every empty track**. The bass gets roots and fifths, the
   other pitched tracks get a part that suits their names (chords for a
   piano, a strum for a guitar, a slow line for an organ beside it, an
   arpeggio, a melody sketch), and the drum track gets a backbeat. Press Space to hear it.
4. **Change what you do not like.** Right-click the drum clip and choose
   **Change the beat to** for another stock beat. Delete a part and write
   another from the chord's **Write to a clip** submenu (a walking bass,
   offbeat stabs). **Chord colour** on the chord menu makes the chords
   sevenths or ninths.
5. **Turn the section into a song.** Right-click the ruler at bar 1,
   **Add marker here**, then right-click the marker and choose
   **Sketch a song from this section** > **A short song**. Six sections
   follow one another: Intro, Verse, Chorus, Breakdown, Chorus, Outro, with
   parts sitting out (no drums or bass in the intro, no lead in the verse,
   and so on). The same submenu has a longer song with a bridge and a dance
   track with builds and drops (`form: 'long'` or `'dance'` in a script).
   **A form of your own...** takes any order of sections you type, such as
   `Intro | Verse | Pre-chorus | Chorus | Solo | Chorus | Outro`
   (`sections: [...]` in a script).
6. **Shape it.** Everything on a marker's menu works on its section:
   **Tracks in this section** brings a part back or sends one out,
   **Make this section** twice or half as long, **Transpose this section**,
   **Move**, **Duplicate**, **Delete**. See [Time edits](../TIME-EDITS.md).
7. **Lead into the sections.** On a marker's menu, **Add a drum fill before
   this section** (its last item does every section at once) and **A break
   before this section** for a beat or a bar of silence before a chorus.
8. **End it.** Right-click an empty part of a lane and choose
   **End the song on a held chord**. **Fade this section** > Out on the
   Outro's marker fades the song out instead, or as well.
9. **A first mix.** Right-click a track header and choose
   **Pan the tracks apart**. Drums, bass and the lead stay in the middle.
   **Set rough levels by part**, just under it, sets the faders: drums in
   front, the bass just under them, the accompaniment a step back.
   Then File > Export Mix with **Normalize** ticked gives a WAV file at a
   sensible level ([Mixing](../MIXING.md)).

## As a script

The same song over the API. Save as `sketch.mjs` in the repository folder,
with Signalbox running ([Your first script](first-script.md) covers the
set-up):

```js
import { connect } from './sdk/dist/index.js';

const sb = await connect({ client: 'sketch' });
await sb.project.new({ template: 'band' });
const clock = 'A';

// Key and chords: four bars, two chords a bar.
await sb.clocks.setKey({ clock, root: 9, scale: 'minor' });
await sb.clocks.writeChords({ clock, text: 'Am F | C G | Am F | C E7' });
await sb.clocks.colourChords({ clock, colour: 'sevenths' });

// A part on every track, with a stock beat of your choice.
const { clips } = await sb.clips.partsFromChords({ clock, beat: 'Boom bap' });
console.log(clips.map((c) => `${c.track}: ${c.part}`).join(', '));

// One section becomes six.
const loop = await sb.markers.add({ seconds: 0, name: 'Loop' });
const { markers } = await sb.markers.sketchSong({ id: loop.id });

// A drum fill into every section.
await sb.markers.fillBefore({});

// A beat of silence before each chorus, and an ending the band slows into.
for (const m of markers.filter((m) => m.name === 'Chorus')) {
  await sb.markers.breakBefore({ id: m.id, length: 'beat' });
}
await sb.clocks.slowEnding({ clock, bars: 2 });
await sb.clips.addEnding({ clock, bars: 2 });

// Loosen the playing a little, give the parts a first stereo picture and a first balance, then listen.
await sb.project.humanize({ timing: 0.01, velocity: 0.05 });
await sb.tracks.spreadPans({});
await sb.tracks.roughLevels({});
await sb.transport.play({});
sb.close();
```

```
node sketch.mjs
```

## From a whole chart

When the song already exists on paper, start from its chart instead of from one loop. A chart is rows of
chords with a line naming each section, the same text **Copy the chord chart** gives and **Paste a chord
chart here** takes (right-click a chord). Three calls turn it into an arrangement: the chart becomes the
chords and the section markers, every empty track gets a part across the whole song, and the parts then
sit out where the section names say so (no drums or bass in the intro, the highest part resting in the
verses, no drums in the outro).

```js
const chart = `Intro:
G | C
Verse:
G | Em | C | D
Chorus:
C | D | G | Em
Verse:
G | Em | C | D
Chorus:
C | D | G | Em
Outro:
C | G`;

await sb.project.new({ template: 'band' });
await sb.clocks.setKey({ clock: 'A', root: 7, scale: 'major' });
await sb.clocks.writeChart({ clock: 'A', text: chart });
await sb.clips.partsFromChords({ clock: 'A' });
const { sections } = await sb.markers.arrangeByName({});
console.log((await sb.markers.outline({ clock: 'A' })).text);
```

In the app the same three steps are **Paste a chord chart here**, **Write a part on every empty track**
(both on a chord's menu) and **Let parts sit out by section name** (right-click the timeline). With a key
set, the chart can be written by the chords' places in the key instead: `I | IV` for the intro above.

The whole route, with the finishing touches described further down, is also one call and one undo step
on a project whose tracks are still empty:

```js
await sb.project.new({ template: 'band' });
await sb.clocks.setKey({ clock: 'A', root: 7, scale: 'major' });
const song = await sb.project.fromChart({ text: chart });
console.log(song.parts, song.steps, song.text);   // which part each track got, what was finished, what is left
```

A chart that starts with a line such as `G Major, 96 BPM, 4/4` (which is how `clocks.chordChart` and
**Copy the chord chart** begin one) brings its key, tempo and meter with it: `project.fromChart` sets them
on the clock in the same undo step, so the `clocks.setKey` call above is only needed for a chart without
that line.

Without a template, `band: true` brings the players: on a project with fewer than three tracks that hold
MIDI it adds Drums, Bass, Piano, Strings and Lead, each with an instrument that fits its name, before the
chart is written.

```js
const song = await sb.project.fromChart({ text: chart, band: true });
console.log(song.added);   // the tracks it made, e.g. ['t3', 't4', 't5', 't6', 't7']
```

The same chart can come out in another feel. `style` is `rock` (the default), `ballad`, `disco`, `reggae`,
`bossa`, `swing`, `house`, `hiphop`, `shuffle`, `motown`, `funk`, `reggaeton`, `trap`, `waltz`, `sixeight`,
`twelveeight`, `fivefour` or `seveneight`: each brings its own beat,
its own way of playing the chords and its own bass line, `swing` and `shuffle` swing the eighths as well,
`waltz` puts the song in 3/4, `sixeight` in 6/8, `twelveeight` (a slow blues) in 12/8, `fivefour` in 5/4 and `seveneight` in 7/8.

```js
const tune = await sb.project.fromChart({ text: chart, band: true, style: 'swing' });
console.log(tune.parts);   // the piano plays 'stabs', the bass 'bassWalk', the drums the ride swing beat
```

In the app: copy the chart and open **Sketch a song from the chord chart on the clipboard** (right-click
the timeline; it is offered while no track has a clip), then pick the feel, from **As a rock song** to
**As a swing tune**. On a new project it adds the band; on a template it uses the tracks that are there.

Leave `style` out and a chart whose first line names 3/4, 6/8, 12/8, 5/4 or 7/8 is sketched as a waltz, a 6/8 ballad,
a slow blues or a tune in 5/4 or 7/8, and any other chart as a rock song; the result's `style` says which.

Not sure which style? `project.styles` lists them with the beat and parts each one plays and the tempo its
chart starts at.

No chart yet? `project.stockChart` writes one a style is known for, in any key, and the same two calls make a
song of it (in the app: **Sketch a song from scratch**, on the same menu):

```js
const { text } = await sb.project.stockChart({ style: 'reggae', root: 7 });   // "G Major, 76 BPM, 4/4\nIntro:\n..."
await sb.project.fromChart({ text, style: 'reggae', band: true });
```

Each style has three progressions. `variation: 1` or `2` gives another song in the same key, tempo and meter,
and the result's `variations` says how many there are. `bridge: true` adds an eight-bar Bridge and a third
Chorus before the Outro.

Changed your mind once the song is there? `project.restyle` plays the finished song in another style where
it stands (in the app: **Play the song as**, on the same menu):

```js
const heard = await sb.project.restyle({ style: 'bossa' });   // { style: 'bossa', was: 'rock', clips: [...] }
```

Add `tempo: true` and the clock takes the style's own tempo in the same undo step (the result's `bpm`).

## A bridge and a lifted last chorus

A song of verses and choruses often wants one new idea before the end and a last chorus that stands
above the others. Two calls add both to the chart above, and they go between `partsFromChords` and
`arrangeByName` so the bridge gets its rests along with the rest of the song:

```js
await sb.markers.addBridge({ bars: 8 });           // before the last chorus: vi | IV | ii | V of the key, a part on every track
await sb.markers.repeatLifted({ semitones: 2 });  // the last chorus once more, a whole tone up, the key changing with it
```

The bridge is played in the style the song's drums already play (a swing tune's bridge swings), or in the
`style` you pass. The bridge starts away from the home chord and ends on the fifth, so it leads back into the chorus; the
drums and the highest part rest through it once `arrangeByName` has run. Everything after the lifted
chorus moves up with it, so the outro above ends in A Major. In the app these are **Add a bridge before
the last chorus** and **Repeat the last chorus** (right-click the timeline).

A third call gives each chorus something to arrive from: `markers.addPreChorus` opens four bars (or two,
with `bars: 2`) before every chorus a verse leads into and writes chords that climb to it (ii | IV | V | V
in a major key), with a part on every track in the song's feel. In the app it is **Add a pre-chorus before
each chorus** on the same menu.

A fourth, `markers.addSolo`, opens a section named Solo before the last chorus, as long as the first verse
and over its chords, where the lead track plays a tune of its own. In the app it is **Add a solo before the
last chorus**. A chart that already has a section called Solo needs neither: `project.fromChart` gives its
lead track a tune of its own there, and `markers.solo` does the same for any section afterwards.

```js
const pre = await sb.markers.addPreChorus({});    // { markers: [...], chords: 'ii | IV | V | V', clips: [...] }
```

## A tune and its answer

The parts so far are a band without a singer. A track for the tune, a sketch of one from the chords, and
a second voice that moves when the tune holds still, and a harmony under the tune in the choruses, give
the song something to follow:

```js
const lead = await sb.tracks.add({ kind: 'midi', name: 'Lead', clock: 'A' });
await sb.clips.fromChords({ track: lead.id, part: 'melody' });    // a first draft of a tune, phrase by phrase
const fills = await sb.tracks.add({ kind: 'midi', name: 'Fills', clock: 'A' });
await sb.clips.fromChords({ track: fills.id, part: 'answer' });   // short phrases where the tune rests or holds a long note
const verse2 = (await sb.markers.list({})).markers.filter((m) => m.name === 'Verse')[1];
await sb.markers.swapParts({ id: verse2.id, track: lead.id, with: fills.id });  // the two trade places for the second verse
const voice = await sb.tracks.add({ kind: 'midi', name: 'Second voice', clock: 'A' });
const { sections } = await sb.markers.outline({ clock: 'A' });
for (const chorus of sections.filter((x) => x.name === 'Chorus')) {
  const from = (chorus.bar - 1) * 4;   // quarters, in 4/4
  await sb.clips.fromChords({ track: voice.id, part: 'harmony', from, to: from + chorus.bars * 4 });  // the choruses sung in two parts
}
```

The melody is a sketch to edit, and `variation` (1 to 7) on `clips.fromChords` gives another one. The
answer is written against the highest other part, so write it after the tune and write it again when the
tune changes. In the app: select the track, right-click a chord and pick **Write to a clip** > **Melody
sketch**, **An answering line where the melody rests** or **A harmony under the melody** (drag a time
selection over the chorus first to write only there); the trade is **Tracks in this section** >
**Trade parts here** on a marker's menu.

## Sections that differ

Parts written from a chart play every verse alike and every chorus alike. A few calls, each on one
section, give the song a shape a listener can follow: a way in, verses that leave room, a second verse
that is not the first again, and a last chorus that arrives and is bigger than the ones before.

```js
await sb.markers.addIntro({ bars: 2 });   // the opening bars once more before the song, drums and bass resting
const { markers } = await sb.markers.list({});
const verses = markers.filter((m) => m.name === 'Verse');
const lastChorus = markers.filter((m) => m.name === 'Chorus').at(-1);
for (const verse of verses) await sb.markers.drumFeel({ id: verse.id, feel: 'simple' });  // kick and snare only
await sb.markers.turnChords({ id: verses[1].id });                        // the second verse's chords an inversion higher
await sb.markers.breakBefore({ id: lastChorus.id, length: 'stop' });      // beat one, then silence
await sb.markers.doubleOctave({ id: lastChorus.id });                     // its parts doubled an octave up
```

The verse and chorus steps come as one call too, which goes by the markers' names and does only what is
still to do:

```js
const { sections } = await sb.markers.varyByName({});   // each row: a section and simpleDrums, turnedChords, rideCymbal, stop or doubled
```

`project.review` asks for the intro itself: it reports `abruptStart` when a song opens with every part at
once. In the app these are **Add an intro from the opening bars** (right-click the timeline) and, on a
marker's menu, **Play this section** > **With only the kick and snare**, **With the chords an inversion
higher** and **With the parts doubled an octave up**, and **A break before this section** > **Everyone
hits beat one, then silence**; the one call is **Set the verses and the last chorus apart** (right-click
the timeline). The fills of the finishing touches below leave the stop alone: a fill
before every section skips a bar the drums were cut out of.

A section can take other chords too, without the rest of the song changing: the parts that play there move
onto them (in the app: **Other chords for this section**, on a marker's menu).

```js
await sb.markers.setChords({ id: lastChorus.id, chords: 'IV | I | V | vi' });   // repeated to fill the section
```

## Finishing touches

An arrangement made this way still plays like a machine: every note at one strength, the drums running
straight through each change, the last bar simply stopping, and a mix nobody has started. `project.review`
says as much (it reports `flatDynamics`, `noFills`, `abruptEnd`, `evenFaders` and `allCentre`, and
`sameVerses` when a verse repeats the first one note for note). Seven more calls deal with all of it,
carrying on from the script above:

```js
await sb.markers.varyByName({});      // simpler drums and turned chords in the verses, a ride and a stop for the choruses
await sb.markers.fillBefore({});      // a drum fill in the bar before each section, the fills taking turns
await sb.markers.crash({});           // a crash cymbal where the drums start a section
await sb.markers.dynamicsByName({});  // verses under the choruses, the intro and outro lower still
await sb.clips.addEnding({ clock: 'A' });  // a held last chord
await sb.tracks.spreadPans({});       // drums, bass and lead in the middle, the rest either side
await sb.tracks.roughLevels({});      // drums in front, the bass just under, the accompaniment a step back
console.log((await sb.project.review({})).text);
```

All seven come as one call too, which does only what is still to do and takes one undo step. On a band
of your own that is still on the default instrument and has no effects, the same call starts with the
sounds and effects by name described below:

```js
const { steps, text } = await sb.project.finish({});   // steps: what it did; text: what the review still says
```

Once the tracks have the instruments they will keep, `sb.project.finish({ listen: true })` sets the levels
by ear: the last step then starts `tracks.levelByListening`, and `tracks.listening` says when the
faders have moved.

What the review still lists after these is the tune: the Vocal track is empty (`emptyTracks`) and no part
carries a melody (`noTune`). Record one, or sketch one as in "A tune and its answer" above. A song of only
verses and choruses is also told it has no bridge (`noBridge`); `markers.addBridge`, in "A bridge and a
lifted last chorus" above, writes one.

Write the fills and crashes after the parts sit out, so the crashes land only where the drums really
come in.
In the app the one call is **Give the song its finishing touches** (right-click the timeline). One by one
they are **Set the verses and the last chorus apart** (right-click the timeline), **Add a drum fill before this section** > **A fill before every section** and
**A crash cymbal on** > **Every section's first beat** (right-click a marker), **Play the sections softer
or louder by their names** and **End the song on a held chord** (right-click the timeline), then **Pan the
tracks apart** and **Set rough levels by part** (right-click a track header). For a key
change into the last chorus, see **Transpose this section** > **From here to the end**
([TIME-EDITS.md](../TIME-EDITS.md)).

## Sounds, space and a balance by ear

A band you put together yourself starts with every track on the same instrument and no effects. Name the
tracks for what they play and three calls take it from there: the first gives each track an instrument
that fits its name, the second a first effect chain where the name asks for one (glue on the drums, space
on a lead, width on strings or a pad, a compressor and an enhancer on the bass, a room on the piano), and
the third sets the faders by hearing
the song's fullest section instead of guessing from names.

```js
for (const name of ['Drums', 'Bass', 'Piano', 'Strings', 'Lead'])
  await sb.tracks.add({ kind: 'midi', name, clock });
await sb.tracks.instrumentsByName({});             // [{ id, instrument, kind, path }, ...]
await sb.tracks.effectsByName({});                 // [{ id, preset: 'Glue', slot: 1 }, ...]
const song = await sb.project.fromChart({ text: chart });

const chorus = song.markers.find((m) => m.name === 'Chorus');
await sb.tracks.levelByListening({ marker: chorus.id });
let heard;
do heard = await sb.tracks.listening({}); while (!heard.finished);
console.log(heard.tracks);                          // what was heard and where each fader went
```

`project.fromChart` with `band: true` does the first two for the tracks it adds (`song.added`,
`song.effects`). Instruments and effects that are Faust modules need a Signalbox built with Faust; without
it the calls pick only what the build can load. In the app these are **Choose instruments by the tracks'
names** and **Choose effects by the tracks' names** (right-click a track header) and **Set levels by
listening to this section** (right-click a marker).

## For agents

- Read before you write: `project.describe` says what the project holds
  (clocks, tracks with their instruments, sections, length), and
  `markers.outline` gives the whole song in one call
  (each section with its bars, its chords and the tracks that sound in it,
  and the same as a few lines of text). `clocks.get` shows the chords and
  key, `tracks.list` the tracks, `markers.form` the form as text.
- Check after you write: `project.review` lists what stands out (a part with
  no instrument, notes outside the key, sections that are all alike) with the
  method that usually deals with each.
- `clips.partsFromChords` fills only tracks that are empty in the stretch, so
  it is safe to call again after deleting a part. For one chosen part on one
  track use `clips.fromChords` (parts: `chords`, `bass`, `arpeggio`, `stabs`,
  `offbeat`, `bassEighths`, `bassFifths`, `bassWalk`, `melody`).
- The section tools take a marker's `id`: `markers.muteTrack`,
  `markers.resizeSection`, `markers.transposeSection`, `markers.moveSection`,
  `markers.duplicateSection`, `markers.insertSection`, `markers.fadeSection`,
  `markers.breakBefore`, `markers.buildInto`, `markers.fillBefore` and `markers.crash` (without an `id`
  they write a drum fill before, and a crash at the start of, every section). `markers.arrangeByName` and
  `markers.dynamicsByName` take no `id`: they go by what the sections are called.
- Chord tools: `clocks.keyChords` lists the chords of the key, `clocks.chordNumerals` reads the chart as
  Roman numerals,
  `clocks.colourChords`, `clocks.paceChords`, `clocks.repeatChords` and
  `clocks.stepBass` change the chart. Write the parts after the chart is
  settled; clips do not follow later chord changes (use `clips.fitToChords`
  for that).
- Every call above is one undo step, so `project.undo` takes back exactly
  one decision. Tell the person what you wrote and where.
- You cannot hear the result. Say so, and check levels with an export
  (`export.start` with `normalize`, then `export.get`) when a level matters.
