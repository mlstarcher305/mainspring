# Insert, delete and duplicate time

Three edits that work on the whole arrangement at once. Use them to make room for a new section, to take a
section out, or to play a section twice, without moving every track by hand.

In the app, drag a range across the lanes to make a time selection, right-click the timeline and pick one:

| Item | What it does |
| --- | --- |
| Insert silence | Opens a gap as long as the selection at its start. Everything from there on moves later. |
| Delete time | Cuts the selected stretch out and closes the gap. |
| Duplicate time | Repeats the selected stretch right after itself. What came after moves later. |

With no time selection the same menu has **Insert a bar here** and **Delete this bar**, which do the same for
the bar under the pointer (a bar of the timeline's reference clock).

Each is one undo step.

## What moves

Times are measured in seconds from the start of the timeline, so tracks that follow different clocks move
together.

- **Clips** on every track. A clip that an edge of the edit falls inside is cut there first, so only the part
  after the edge moves (or only the part inside is deleted or copied).
- **Automation** on every track and group. A line holds its value across an inserted gap, and keeps its
  shape on both sides of a cut.
- **Markers**. A marker inside a deleted stretch goes, with the cues that start at it. Markers are not
  copied by Duplicate time.
- **Signal tracks** that do not loop: their points and cues.
- **Chords and key changes** along each clock. The chord and key that held at the end of a deleted stretch
  hold from the cut on. A copy starts with the chord and key that held where the original starts.
- **The loop**. A loop after the edit moves with it. A loop the edit falls inside grows or shrinks. A loop
  that lay inside a deleted stretch is switched off. Duplicate time leaves a loop around the stretch on the
  original.

Tempo and meter changes stay where they are. With a tempo change after the edit, a clip that is counted in
beats can last a different time once it has moved past it.

## Clear: a gap, and nothing moves

With a time selection, the timeline menu also has **Clear this track here** and **Clear every track
here**. Clips are cut at the edges of the selection and the pieces inside are removed; everything after
stays where it is. Use it to drop the drums for two bars, or to make a break before a chorus. Automation,
markers and chords are left alone. Over the API it is `clips.clear`:

```js
await sb.clips.clear({ from: 16, to: 20, tracks: ["drums"] });  // a four-second drop on the drum track
await sb.clips.clear({ from: 16, to: 20 });                     // on every track
```

## Sections: from a marker to the next

A section runs from its marker to the next marker, unless the marker has an **end marker**. Drag the right
edge of a marker's flag to give it one where you let go (the pointer turns into a left-right arrow there), or
right-click a marker and choose **Add an end marker** (it starts where the section would end anyway, or four bars on for
the last marker), then drag its handle (the small flag pointing back at the marker) to where the section
stops. The section, and the marker's cue in the cue list, end there instead. Sections with ends can leave
gaps (a cue that goes on jumps across them) or overlap. Moving a marker moves its end with it; the end can't
come before its marker; **Remove the end marker** (on the marker's menu, or a right-click on the handle)
makes it a classic marker again. Over the API a marker has `end` (seconds, or null): `markers.add {seconds,
end}`, `markers.update {id, end}`, and `end: null` removes it. Duplicating a section copies its end;
inserting or deleting time moves ends like markers (an end inside a deleted stretch comes to its start).

Markers name the sections of a song, so the edits you reach for most are on a marker's own menu.
Right-click a marker:

- **Select this section** makes the stretch from this marker to the next one the time selection, on every
  track, ready for anything that works on a time selection: looping it, cropping clips to it, exporting it
  with Loop only once it is the loop.
- **Duplicate this section** plays the stretch from this marker to the next one twice. The copy gets a
  marker with the same name and colour, so a Verse, Chorus arrangement becomes Verse, Verse, Chorus in one
  step.
- **Tracks in this section** lists the tracks with a tick on each one that plays in the section. Untick a
  track to drop it there (no drums in the intro, no bass in the breakdown): its clips are cut at the
  section's edges and the pieces inside are muted, so they stay in place, greyed, and ticking the track
  brings them back. Tracks with nothing in the section are greyed in the list. Over the API:
  `markers.muteTrack {id, track, muted?}`, which returns how many clips changed.
  Under the list are the usual ways to thin a section in one step: **Only the drums**, **Drums and bass**,
  **Everything but the drums** and **Every track**, which brings every part back. The bass is the MIDI
  track with the lowest notes in the section. Over the API: `markers.breakDown {id, keep}` with `keep` one
  of `drums`, `rhythm`, `noDrums` or `all`; it is refused when nothing would be left playing.
  **Bring the tracks in one by one** makes an intro of the section and **Take the tracks out one by one** an
  outro: the drums come first, then the bass, then the other tracks from the top, a whole number of bars
  apart so that the entrances fill the section (leaving, the order runs backwards and the drums play to the
  end). The clips are cut on those bar lines and the waiting pieces are muted, so **Every track** brings
  everything back. Over the API: `markers.stagger {id, direction}` with `in` or `out`; it needs two tracks
  playing and a section of two bars or more.
  **Trade parts here** lists the pairs of tracks that play notes, and picking one swaps what the two play
  in this section alone: the keys take the guitar's line for the bridge and the guitar takes the keys'
  part, while both play their own parts everywhere else. A track with nothing in the section simply
  receives the other one's part. Over the API: `markers.swapParts {id, track, with}`, which returns how
  many clips changed tracks (`tracks.swapClips` trades over the whole song).
  At the bottom, **Write a part on every empty track** gives each track with nothing in the section a part
  from the chords under it, picked by the track's name ([CHORDS.md](CHORDS.md), "A part on every empty
  track"); over the API that is `clips.partsFromChords` with the section's `from` and `to` in quarters.
- **Fade this section** > **Out** or **In** writes a fade over the section as volume automation on the
  groups (and any tracks) that go straight to the mix outputs: out falls from the level at the section's
  start to silence at its end, in rises from silence to the level at its end. The ramp is bent so it sounds
  even. Automation outside the section reads as before; a fade out of the last section stays silent after
  it, so reverb tails do not come back. The points are ordinary volume automation to reshape in the lanes
  ([MIXING.md](MIXING.md)). Over the API: `markers.fadeSection {id, direction?}`.
- **Add a drum fill before this section** puts one of the stock fills (snare roll, tom run, build-up, last
  beat) in the bar before the marker, on the selected drum track or, when another kind of track is
  selected, the first drum track. What that track had in that bar gives way; it is one undo step. The fills
  are the ones under **Add a beat here** ([DRUMS.md](DRUMS.md)).
  The last item of that submenu, **A fill before every section**, does the whole song at once: every marker
  after the start gets a fill in the bar before it, and the four fills take turns so two sections in a row
  do not start alike. A section with a break or a stop before it is passed over, so the silence stays (a
  fill chosen on that marker's own menu is still written). It is one undo step. Over the API both are `markers.fillBefore`: with a marker's `id`
  for one fill (and `fill`: `snareRoll`, `tomRun`, `buildUp` or `lastBeat`), without one for the whole song;
  `track` names the drum track. It returns the pattern clips it wrote. A bar in 3/4, 5/4, 6/8, 7/8 or 12/8 gets the
  fill written for that meter (the same four, counted in the bar's own beats), so a waltz's fill is three
  beats long and a slow blues rolls in triplets; any other bar gets the four-beat fill fitted to its length.
- **A crash cymbal on** puts a crash on the first beat of this section, or of every section, on the same
  drum track the fills use. What the drums already played in that beat stays under the crash; the two are
  written together as a one-beat clip named Crash, so it is easy to find and to delete. **Every section's
  first beat** skips the sections the drums do not start (an intro without drums stays quiet) and the ones
  that already begin with a crash, so it can be run again after the song changes. It is one undo step. Over
  the API: `markers.crash {id?, track?}`, which returns the clips it wrote (none when there was nothing to
  do).
- **Export this section...** asks for a file and renders just that stretch of the mix to it, with the
  section's name in the suggested file name. It is the mix as File > Export Mix writes it, cut at the
  section's ends with no tail, so a section that loops cleanly in the song loops cleanly as a file. Over the
  API: `export.start` with `startSeconds` and `endSeconds` (see [MIXING.md](MIXING.md)).
- **Delete this section** takes that stretch out, with its marker, and closes the gap.
- **Move this section later** and **Move this section earlier** swap it with the section after or before
  it, with everything in both. The markers travel with their sections and keep their ids; the clips of the section that ends up later are
  copies, so they have new ids. Over the API this is
  `markers.moveSection` with `direction` `later` or `earlier`.
- **Sketch a song from this section** turns a loop into the outline of a song. Start with one section in
  which every part plays. Five copies follow it and the six sections are named Intro, Verse, Chorus,
  Breakdown, Chorus and Outro, with parts sitting out: no drums and no bass in the intro, no lead in the
  verse, no drums and no lead in the breakdown, no drums in the outro. A part sits out by having its
  clips in that section muted, so **Tracks in this section** brings it back or sends another one out, and
  everything else on this menu (move, duplicate, transpose, twice as long) then shapes the song. Drums are
  trigger tracks and tracks with a Drum Machine; the bass is the MIDI track with the lowest notes and the
  lead the one with the highest. It needs clips on two tracks or more. Over the API this is
  `markers.sketchSong` with the marker's `id`; it returns the markers. The menu offers two more
  layouts, and the API takes them as `form`: **A longer song** (`long`: Intro, Verse, Chorus, Verse, Chorus,
  Bridge, Chorus, Outro, the bridge without drums or lead) and **A dance track** (`dance`: Intro, Build, Drop,
  Break, Build, Drop, Outro, where the bass waits for each drop, the lead joins in the builds and the break
  has no drums). The short song above is `song`. The last item, **A form of your own...**, asks for the
  sections in order (`Intro | Verse | Pre-chorus | Chorus | Solo | Chorus | Outro`) and makes that song: a
  copy of the section for each name, with parts sitting out by what the names say, as **Let parts sit out by
  section name** below reads them. Over the API the names go in `sections`, a list of 2 to 24. When the
  clock has a key and the section has chords, three names get more than a copy: a Pre-chorus takes chords
  that climb to the one leading home (ii, IV, V and V in a major key, spread over its bars), a Bridge the
  bridge's (vi, IV, ii and V; in a minor key VI, VII, iv and V), with the parts moved onto them, and in a
  Solo the lead plays a tune of its own. The stock layouts follow the same rule, so the longer song's
  bridge leaves the loop's chords.
- **Let parts sit out by section name** is on the timeline's own menu (right-click a lane) once the song has
  markers. It reads what the sections are called and thins out the ones whose names say so, the way Sketch
  a song does for the sections it makes: no drums and no bass in a section whose name starts with Intro, no
  lead in a Verse, no drums and no lead in a Breakdown, Bridge or Break, no bass in a Build or a Pre-chorus,
  no drums in an Outro or Ending. "Verse 2" counts as a verse; a Chorus, a Drop and any other name keep
  every part. It only mutes clips, never leaves a section silent, and is one undo step, so running it on a
  song typed with **Type the song's sections** or pasted as a chord chart gives a first arrangement to
  shape by hand with **Tracks in this section**. Over the API this is `markers.arrangeByName` with no
  parameters; it returns `clips` (how many it muted) and `sections`, each with the tracks sent `out`.
- **Play the sections softer or louder by their names** is its companion for how hard the parts play. The
  choruses are the measure (a Chorus, Refrain, Hook or Drop, and any section whose name says nothing, is
  never changed); a Pre-chorus or Build is set to nine tenths of them, a Verse to about four fifths, a
  Bridge, Intro, Outro or Ending to about three quarters and a Breakdown a little lower. Each section's
  notes are scaled together, so its accents keep their shape, and a section that already sits at its level
  is left alone: running it twice changes nothing the second time. Only plain notes move; a clip written as
  a pattern keeps its text. One undo step. Over the API this is `markers.dynamicsByName` with no parameters;
  it returns `notes` (how many changed) and `sections`, each with the `gain` its velocities were multiplied
  by. **Play this section** on a marker's menu does one section by hand.
- **Insert a section before this one** opens 1, 2, 4, 8 or 16 empty bars where the marker is: the marker
  and everything after it move later on every track, and a new marker called Section starts the gap, ready
  to be renamed and filled. This is how a bridge or a longer intro gets its room. Over the API this is
  `markers.insertSection` with `before` (the marker), `bars` (default 4) and `name`.
- **A break before this section** stops the music just before the marker so the section lands harder:
  **Everything stops for a beat**, **Everything stops for a bar**, **Everyone hits beat one, then
  silence**, **The drums stop for a bar** or **Only the drums play the bar**. The clips are cut and the
  piece before the marker is removed (by the first clock's beat or bar), so reverb and delay tails ring
  into the gap. The stop keeps the first beat of the last bar, so the band lands on it together and the
  rest of the bar is empty. Over the API this is `markers.breakBefore` with the marker's `id`, `length`
  (`bar`, `beat` or `stop`) and `tracks` (`all`, `drums` or `others`); it returns how many pieces were
  `removed`.
- **A turnaround before this section** is the harmony's way in: the bar before the marker gets the
  dominant seventh of the chord the section starts on, G7 before a chorus that starts on C (without chords,
  the dominant of the key there). Chords written inside that bar are replaced, the section's first chord
  is written at the marker when none starts there, and the pitched parts playing in that bar are moved
  onto the new chord. A bar that already holds that dominant in any colour (G13, G7b9) is left as it is.
  Over the API this is `markers.turnaround` with the marker's `id` (and `fit: false`
  to leave the notes alone); it returns the `chord` written, where it starts (`at`) and how many `notes`
  moved.
- **Other chords for this section** tries a different progression under one section and leaves the rest of
  the song alone. The submenu lists common ones for the key at the marker, by their places in it (I V vi IV,
  vi IV I V, ii V I I and so on; i VI III VII and its kin in a minor key). The one you pick is repeated to
  fill the section, written over the chords that were there, and the notes the pitched parts play in the
  section are moved onto the new chords, so the bass and the tune follow. It needs a key (the key button)
  and is one undo step. Over the API this is `markers.setChords` with the marker's `id` and `chords`
  written bar by bar, by name or by place in the key (`"F | Dm"`, `"IV | ii"`), and `fit: false` to leave
  the notes alone; it returns every bar as written (`chords`) and how many `notes` moved.
- **A pickup into this section on** is one player's way in. Pick a track from the submenu (the pitched
  MIDI tracks that play in the section) and it gets three eighth notes in the last beat and a half before
  the marker, walking up the scale into the first note it plays in the section (the top note when it
  starts on a chord). The scale is the key at the marker, or without a key the major or minor scale of
  the chord sounding there. What the track played in that beat and a half is cut away, and the notes go
  in a clip of their own named "Pickup", a little softer than the note they lead to, so they are easy to
  edit or delete. Over the API this is `markers.pickup` with the marker's `id` and the `track`; it
  returns the new `clip`.
- **A build into this section** does the opposite: the notes in the bar before the marker (or the two or
  four bars before it) grow louder as the section comes closer, from a little over half their velocity up
  to a touch above it. MIDI clips are cut at the edges of that stretch, and a linked piece is unlinked so
  the same clip elsewhere keeps its dynamics; clips written as a pattern and audio clips stay as they
  are. Picking it again deepens the build. Over the API this is `markers.buildInto` with the marker's
  `id` and `bars` (1 to 4, default 1); it returns how many `notes` changed.
- **Play this section** has **Softer**, **Much softer** and **Louder**: every note in the section gets its
  velocity scaled (to 80, 60 or 125 percent), so a verse can sit under its chorus or a last chorus can
  lift. Clips are cut and unlinked as for a build, and clips written as a pattern and audio clips stay as
  they are (**Fade this section** and gain lanes are for those). Over the API this is
  `markers.scaleVelocities` with the marker's `id` and a `factor` from 0.25 to 2; it returns how many
  `notes` changed.
  **With the parts doubled an octave up** makes the section bigger without a new track: every note of
  the pitched parts there (the bass left out) gets a copy an octave above, a little softer. Notes that
  already have their octave are left, so choosing it twice changes nothing more. Over the API this is
  `markers.doubleOctave` with the marker's `id` and, to pick the parts yourself, `tracks`.
  **With the chords an inversion higher**, **an inversion lower** or **opened out** plays the same chords
  in another shape, which is the quiet way to make a second verse differ from the first; bass lines and
  melodies, being single notes, stay. Over the API this is `markers.turnChords` with the marker's `id`,
  a `direction` (`up`, `down`, `open`, `close` or `smooth`) and, to pick the parts, `tracks`.
  Under those, **With the drums in half time** and **With the drums in double time** change the pace of
  the drums alone: the tempo and the other parts stay. Half time spreads what each drum clip plays in the
  section over twice the time, so the backbeat lands half as often (a heavy chorus, a breakdown); double
  time plays it twice, each time in half the time (a last verse that pushes). Drum clips are cut at the
  section's edges; a clip written as a pattern keeps its text and gets a cycle twice or half as long, and
  other clips are unlinked and become plain notes. Over the API this is `markers.drumFeel` with the
  marker's `id` and `feel` `half` or `double`; it returns how many `clips` changed.
  **With only the kick and snare** thins the drums there instead: the kick, rim, snare and clap stay
  (and a crash), the hats, rides and toms go, which suits a verse that should leave room or a breakdown
  that keeps its pulse. A clip written as a pattern becomes plain notes in the section; a clip that
  would fall silent is left alone. Over the API this is the same method with `feel` `simple`, and
  `clips` is 0 when the drums there are already that thin.
  **With the hats on the ride cymbal** goes the other way for a chorus: nothing is taken out, and the
  closed hi-hats move to the ride (`feel` `ride`).
- **Make this section** has **Twice as long** and **Half as long**. Twice as long repeats everything in
  the section straight after it and leaves the marker where it is, so the verse simply goes round again.
  Half as long takes the second half out; the cut sits on the bar line nearest the middle (by the first
  clock). What comes after the section moves with it. Over the API this is `markers.resizeSection` with
  `length` `double` or `half`.

- **Copy this section to the others of its name** clears every other section whose marker has the same name
  and puts copies of this section's clips there: write the verse once, then fill every Verse with it. A
  shorter section gets as much as fits and a longer one stays empty after the copies. Only clips are copied
  (with their automation when automation follows clips); markers, chords and tempo stay. Over the API this is
  `markers.fillSections {id}`, which returns how many sections were filled.

- **Transpose this section** moves the notes of the MIDI clips in the section, and the chords over it, up or
  down a semitone, a whole tone or an octave: the last chorus a tone higher. Drum tracks and audio clips are
  left alone, and clips that cross the section's edges are cut there. When the clock has a key, the key moves
  over the section too: a key change at its start and one back at its end, so the Scale effect, the in-key
  note tools and the piano roll's tint follow the new key there. Over the API this is
  `markers.transposeSection {id, semitones, key?}`; there the key stays unless `key` is true.
  The last two items of the submenu, **From here to the end, up a semitone** and **up a whole tone**, are
  the key change that stays: everything from the marker to the end of the song moves, with the key, and
  nothing is put back afterwards. Over the API that is `toEnd: true`.
  **One part an octave up** and **One part an octave down** list the pitched tracks that play in the
  section and move just the one chosen: the lead an octave higher for the last chorus, or the bass an octave
  lower in the bridge. The chords and the key stay as they are. Over the API that is `tracks: [...]`, with
  any number of semitones.
  **Repeat the last chorus**, on the timeline's own menu (right-click a lane) once the song has markers,
  does the whole move in one step: the last section named Chorus (or Refrain, or Hook) is played once more
  right after itself, and the repeat and everything after it go up **A semitone higher** or **A whole tone
  higher**, chords and key included. An outro after the chorus moves later and stays in the new key. Over
  the API: `markers.repeatLifted {id?, semitones?}`, where `id` picks another section to repeat.
- **Set the verses and the last chorus apart**, on the same menu, uses the section tools in one step for a
  song whose parts play every verse and every chorus alike: each Verse has its drums thinned to the kick
  and snare, a later Verse that plays note for note what the first one plays gets its chords an inversion
  higher, each Chorus has its hi-hats moved to the ride cymbal, and when there are two or more sections
  named Chorus the last one gets a stop in the bar before it and its parts doubled an octave up. Choosing
  it again changes nothing more. One undo step. Over the API: `markers.varyByName {}`, which returns each
  change made (`simpleDrums`, `turnedChords`, `rideCymbal`, `stop`, `doubled`) with its section.
- **Add an intro from the opening bars**, on the same menu, gives a song that starts at full strength a
  way in. The first **Two**, **Four** or **Eight bars** are played once more before the song under a new
  marker named Intro, and in that copy the drums and the lowest part rest, so the band comes in where the
  song used to start. The marker the song started with moves along with it. One undo step; refused when
  the song already starts with a section named Intro. Over the API: `markers.addIntro {bars?}`, which
  returns the intro's marker and the tracks that sit `out`.
- **Add a bridge before the last chorus**, on the same menu, gives a verse and chorus song the one place it
  goes somewhere else. Eight empty bars named Bridge open before the last section called Chorus (the rest
  of the song moves later), four chords of the key are written over them that leave home and end on the
  chord that leads back (vi, IV, ii and V in a major key; VI, VII, iv and V in a minor one), and every track
  gets a part from those chords, as **Write a part on every empty track** would. It needs a key (the key
  button) and is one undo step. Afterwards **Let parts sit out by section name** takes the drums and the
  lead out of it. The bridge is played the way the song already is: a song sketched as a swing tune keeps
  the ride, a chord on every beat and the walking bass through it, told by the name of its drum clips
  (Ride swing, Disco, One drop and so on). Over the API: `markers.addBridge {before?, bars?, style?}` with
  4, 8 or 16 bars, which returns the bridge's marker, the chords as written and the clips; `style` asks for
  another feel than the song's own.
- **Add a pre-chorus before each chorus**, right under it, gives every chorus something to arrive from.
  Four empty bars named Pre-chorus open before each section called Chorus that a verse leads into (a chorus
  that follows another chorus, or that already has a pre-chorus, is left alone), chords of the key that
  climb to the one leading into the chorus are written over them (ii, IV, V and V in a major key; iv, VI,
  VII and V in a minor one), and every track gets a part from them in the song's own feel. It needs a key
  and is one undo step; **A build into this section** on a chorus's marker afterwards makes the last bar swell. Over
  the API: `markers.addPreChorus {bars?, style?}` with 2 or 4 bars (two bars get IV and V, or VI and V),
  which returns the new markers, the chords as written and the clips.
- **Add a solo before the last chorus**, the next row, opens a section named Solo as long as the first
  section called Verse, writes that verse's chords over it bar for bar and gives every track a part from
  them in the song's feel. A track that plays the tune (one named Lead, Melody, Flute, Vocal or Voice) gets
  a clip named Solo with another tune than the verse's, a busier one that runs in eighth notes. It needs a section called Verse with chords and one
  called Chorus, and is one undo step. Over the API: `markers.addSolo {before?, style?}`, which returns the
  solo's marker, the chords as written and the clips; `before` names another section for it to lead into.
- **A solo in this section** (right-click a marker) does it in a section that is there already. What the
  track plays there is cut out at the section's edges and a clip named Solo takes its place, with a
  tune over the section's chords; picked again it brings another tune. Its submenu says who plays it:
  **On the lead** takes the track named Lead, Melody, Solo, Flute, Vocal or Voice, and without one the
  track that sits highest in the section, and under it every track that plays notes is listed by name,
  so the piano or the guitar can take a chorus of their own, and a track that was carrying a tune there
  rests while they do (its clips in the section are muted; **Tracks in this section** brings it back). A bass gets the tune octaves lower, a
  little above where it usually plays. One
  undo step. Over the API: `markers.solo {id, track?, variation?}` (eight tunes, 0 to 7), which returns the
  track, the clip and the marker. A chord chart with a section called Solo gets one from
  `project.fromChart` and from **Sketch a song from the chord chart on the clipboard**.

The last marker's section ends where the last clip ends. Each is one step to undo, and they move exactly
what the time edits above move.

To lay a whole song out before anything is recorded, right-click the timeline and choose **Type the song's
sections...**, then write the form with a number of bars for each part: `Intro 4 | Verse 8 | Chorus 8 |
Verse 8 | Chorus 8 | Outro 4`. A marker lands on the bar line where each part starts, from the bar at or
after the place clicked, and one named End closes the last part. Parts with the same name get the same
colour, a part with no number gets eight bars, and markers that were in the way go. Over the API this is
`markers.writeForm {text, clock?, at?}`; the reader behind it is `parseSongForm` in
`engine/include/signalbox/SongForm.h`.

A song that was arranged first and never given markers can have them found. While there are no markers
the same menu has **Mark the sections where the tracks change**: bar by bar it looks at which tracks have a
clip playing, and puts a marker on each bar line where that set changes, where the drums come in or the
lead drops out. Stretches with the same tracks playing get the same letter and colour (A, B, A, C), so a
verse that comes back shows as one, and a stretch of silence gets no marker. Rename the letters and every
section tool on a marker's menu works from there. Over the API this is `markers.fromClips {clock?}`; it is
refused when the same tracks play from start to end.

**Name the sections by how full they are**, on the same menu once there are two markers or more, makes a
first guess at those names. The sections with the most tracks playing become Chorus and thinner ones Verse;
a thinner first section is the Intro, a thinner last one the Outro, and a section in the middle with half
the tracks or fewer, after a chorus, a Breakdown. Only sections with a letter for a name (or "Section 3",
"Marker 2") are renamed, so a name you chose stays, and sections of one name share a colour. It is one undo
step and a guess to correct by renaming. Over the API this is `markers.nameByParts {clock?}`, which returns
the markers it renamed; it is refused when every section has a name or as many tracks play in each.

Once there are markers, the same menu has **Edit the song's sections...**: the form the markers make now is
already in the box (`Intro 4 | Verse 8 | Chorus 8`), so making the second verse twice as long or adding a
bridge is a matter of changing the text. It is written again from the first marker and replaces every marker there was. Only the markers move;
clips stay where they are. Over the API, `markers.form {clock?}` returns `{clock, text, at}` to change and
hand back to `markers.writeForm` with `replace: true`, which also clears the markers after the new form's end.

### Reading the whole song

`markers.outline {clock?}` returns the arrangement in one read: every section with its marker and name, where
it is in seconds, its first bar and length in bars, the chords sounding in it bar by bar, and the ids of the
tracks that sound in it (a clip there that is not muted). A section with notes also has a `level`, the
mean velocity of the notes that start in it from 0 to 1, so the dynamics can be read across the song. What lies before the first marker is a section
without a marker, and a song with no markers is one section. When the drums play one of the styles' stock
beats the result also has `style` (`rock`, `swing` and so on), the feel a part added later should match.
`text` says the same in a line a section:

```
Intro: bars 1 to 4. Am F | C G | Am F | C E7. Guitar, Piano.
Verse: bars 5 to 8. Am F | C G | Am F | C E7. Drums, Bass, Guitar, Piano.
```

It changes nothing. For agents this is the call to make before editing an arrangement and again afterwards,
to check that the edit did what was meant: which sections exist, which part sits out where, and which chords
a new part has to fit.

```sh
signalbox call markers.outline '{}'
```

`project.describe` puts the same lines in a description of the whole project: the clocks with tempo, meter
and key, the tracks with their instruments, effects and clip counts, the sections, and the song's length
in bars and seconds. It takes no arguments and changes nothing, so it is a good first call for a script or
an agent that has just connected:

```
Clock A: 80 BPM, 4/4, C Major, 16 chords.
Tracks:
- Drums (t1, midi, clock A): Drum Machine into Tape; 2 clips.
- Bass (t2, midi, clock A): Upright Bass; 2 clips.
Sections on clock A:
Intro: bars 1 to 4. Dm9 | G13 | Cmaj9 | A7b13. Keys, Guitar.
The song is 16 bars long (48 seconds).
```

`project.review` is the companion that says what stands out: a track with notes and no instrument, three
or more parts that still play the instrument a new track starts with (`sameSound`; `tracks.instrumentsByName`
gives each one that fits its name), a muted
track that holds clips, tracks without clips, a clock whose parts play but which has no key or no chords, a
part that spends a fifth or more of its notes outside the key, three or more pitched parts with none of
them in the bass register (or with two or more crowding it), chords and a bass with no part above them
that moves a note at a time and no recording that could be the singer (`noTune`; `clips.fromChords` with
the part `melody` sketches a tune), a part whose notes are all hit equally hard
(sixteen notes or more with one velocity), a long song without markers, a section where
nothing plays, sections that all have the same tracks (pointing at `markers.arrangeByName` when the
sections have names such as Intro and Verse to go by), drums that play straight into every section with
no fill (`markers.fillBefore`), a song that just stops with its parts still playing (`clips.addEnding`,
or `markers.fadeOutEnding` for a fade), a song that opens with every part at once and no intro
(`markers.addIntro`), a verse that comes round note for note as it was the first time
(`markers.varyByName`), a chorus that has the verse's chords bar for bar (`sameChords`; `markers.setChords`
gives it its own), a song in a key with two or more verses and choruses and no bridge, break or solo
(`noBridge`; `markers.addBridge`), three or more sections that all play equally hard although
their names tell a verse from a chorus (`markers.dynamicsByName`), and a mix nobody has started: four or
more tracks with every fader at one level (`tracks.roughLevels`) or every pan in the middle
(`tracks.spreadPans`). Each finding names the track, clock or marker
and the `method` that usually deals with it, and `text` lists them (or says "Nothing stands out."). They
are things to look at, and some are meant: a blues leaves its key on purpose. It changes nothing.

`project.finish` acts on the findings that have one plain answer, as a single undo step: it gives parts
that all still play the default instrument sounds by their tracks' names (`sounds`), gives a song where
no track has an effect yet a first effect chain on the tracks whose names ask for one (`effects`), sets the verses
and the last chorus apart, writes fills and crashes when the drums play straight into every section,
closes a song that just stops with a held chord, levels the sections by their names, and gives an untouched mix a
first stereo picture and a first balance. Each step is taken only when it is still to do, so a second call
changes nothing. It returns the `steps` it took and the review as it stands afterwards. In the app it is
**Give the song its finishing touches** on the timeline's right-click menu (shown once the song has
markers); the log line says what was done.

Both `project.finish` and `project.fromChart` take `listen: true` to set that first balance by ear
instead of by the tracks' names ([Mixing](MIXING.md#by-ear)): the other steps are made first, then
`tracks.levelByListening` starts, the result says `listening: true`, and the faders move when the render
ends, as an undo step of their own. The app's two menu items work this way, so the faders settle a
moment after the song appears.

`project.fromChart {text, clock?, band?, style?, listen?}` goes all the way from a chord chart to a song in one undo step, on a
project whose tracks are still empty (a template just opened): the chart and its section markers
(`clocks.writeChart`), a part on every track (`clips.partsFromChords`), parts sitting out by section name
(`markers.arrangeByName`) and the finishing touches (`project.finish`). It returns the `markers`, the
`parts` each track got, the `steps` of the finishing touches and the review of the result. A first line such as
`A Minor, 90 BPM, 3/4` sets the clock's key, tempo and meter in the same step, each only when the line
gives it. It is refused
when a track on the clock already has a clip or the chart cannot be read. In the app it is **Sketch a song
from the chord chart on the clipboard** on the timeline's right-click menu, offered while no track has a
clip, and there it brings the players too. A chart whose first line names its meter is offered only the
feels that play in it (a chart in 3/4 only the waltz; the others are greyed out), and over the API a call
without `style` takes the one the meter asks for (`waltz` for 3/4, `sixeight` for 6/8, `twelveeight` for
12/8, `fivefour` for 5/4, `seveneight` for 7/8, `rock` otherwise) and returns it as `style`. The guide [Sketch a song](guides/sketch-a-song.md) walks
through the same steps one by one.

With `band: true` the project needs no tracks of its own. When fewer than three tracks on the clock hold
MIDI, tracks named Drums, Bass, Piano, Strings and Lead are added (those no track is named for already)
and given instruments by their names (`tracks.instrumentsByName`) and, where a name asks for one, a
first effect chain (`tracks.effectsByName`, listed in `effects`), inside the same undo step; `added`
lists them. A project that has its players, such as a template, is left as it is.

`style` picks the feel of the sketch: `rock` (the default), `ballad`, `disco`, `reggae`, `bossa`, `swing`,
`house`, `hiphop`, `shuffle`, `motown`, `funk`, `reggaeton`, `trap`, `waltz` (in 3/4), `sixeight` (in 6/8), `twelveeight` (a slow blues
in 12/8), `fivefour` (in 5/4) or `seveneight` (in 7/8; the clock is set to the style's meter when the chart names none).
Each is a beat, a part for the chord player and a way for the bass to move (the table is in
[CHORDS.md](CHORDS.md#a-part-on-every-empty-track)); `swing` and `shuffle` also give the pitched tracks
swung eighths, a third of the way, as their beats play them. In the app the menu item is a submenu with the
eighteen, from **As a rock song** and **As a ballad** to **As a tune in 5/4** and **As a tune in 7/8**.

With no chart to hand, **Sketch a song from scratch** on the same menu (a project without clips) brings one:
pick a feel and Signalbox writes a chart the style is known for (rock is I V vi IV, a shuffle is a twelve-bar
blues, house and hip-hop are in a minor key) with an intro, two verses and choruses, a bridge, a last
chorus and an outro (a blues has a solo in the bridge's place: once more round its twelve bars with a new
tune on the lead), at a
tempo that suits it, in the key the clock has or the style's own, and sketches the song from it as above.
It is one undo step, and the chords are there on the chord lane to change. Each feel has three progressions:
undo the sketch and pick the feel again, and the next one comes, the first again after the third. Over the
API the chart is `project.stockChart {style?, root?, variation?, bridge?}` (`bridge: true` for the form the
menu writes; without it the chart stops after the second chorus), which only returns text (with the
`variation` given and how many `variations` the style has) to pass to `project.fromChart`:

```sh
signalbox call project.stockChart '{"style": "shuffle", "root": 4}'
```

`project.review` also looks at the mix meter: `mixOver` says the mix went over full scale the last time the song
played (its `peak` is the highest true peak since the meters were reset, in dBTP), and names
`tracks.levelByListening`, which sets the faders with room at the top. It is the one finding that needs the
song to have been played.

`beatOffMeter` names a drum `track` and the first `clip` on it that plays a stock beat counted another way
than its bar: a beat in four in a bar of 6/8 or 3/4, or the Waltz in a bar of four. That happens when a
clock's meter is changed under a song. `clips.setPattern` writes a beat that fits, and in the app **Change
the beat to** on the clip offers the ones that do ([DRUMS.md](DRUMS.md)). A beat of your own is never judged.

`project.styles {}` lists the styles for a script or an agent choosing one: each row has the style's `id`, its
drum `beat`, the `chords` and `bass` parts it plays, whether it is `swung`, the `beats` of the bar it needs
(4 fits any bar but 3/4, 5/4, 6/8, 7/8 and 12/8), and the `bpm`, `meter` and `minor` of its stock chart with
the number of `charts` it has.

A song that already plays can change its feel without starting over. **Play the song as** (right-click the
timeline; it is there once the drums play one of the styles' beats, with a tick beside the feel the song has
now) writes the beat, the chords and the bass again where they stand: every drum clip named for a style's
beat gets the new beat, every clip named Chords the style's chord part and every clip named Bass line its
bass, each from the chords under it. The sections, the rests, the fills, the crashes, the tune and the
strummed guitar stay as they are, and a verse whose drums were thinned to the kick and snare is thinned the
same way in the new beat. Going to a swing tune swings the pitched tracks, and leaving it straightens them.
A waltz is three beats to the bar, a 6/8 ballad six eighths, a slow blues twelve, a tune in 5/4 five and one in 7/8 seven eighths, so a song in four
cannot become any of them and none of them can become anything else: those rows are greyed out.
Notes changed by hand in a Chords or Bass line clip are replaced, so it is one to use before the detail
work; it is one undo step. Over the API: `project.restyle {style, clock?}` returns the `style`, the one it
`was` and the `clips` written, and refuses a song already in that style or one with nothing a style decides.

The song keeps its tempo unless you ask. **At the feel's own tempo**, the last row of that menu, is a switch
that stays on until you turn it off: with it a song played as a ballad also drops to 72 BPM and one played as
a trap beat goes to 140, in the same undo step. A clock with tempo changes, a link or an outside sync keeps
its tempo either way. Over the API it is `tempo: true` on `project.restyle`, whose result then has the `bpm`
the clock ends on.

```sh
signalbox call project.restyle '{"style": "bossa"}'
```

```sh
signalbox call project.review '{}'
```

```js
const { marker } = await sb.markers.duplicateSection({ id: "m2" });  // the copy's marker
await sb.markers.removeSection({ id: marker.id });                    // and out again
```

## From the API and the command line

`project.insertTime {at, length}`, `project.deleteTime {from, to}` and `project.duplicateTime {from, to}`,
all in seconds. Each returns `{from, length}` and needs the `clips` permission.

```sh
signalbox project insert-time 8 4        # four seconds of room at second 8
signalbox project delete-time 8 12       # take seconds 8 to 12 out
signalbox project duplicate-time 0 8     # the first eight seconds twice
```

## For agents

To repeat a chorus, find its markers with `markers.list` and pass their `seconds` to
`project.duplicateTime`. To add a bar before a section at 120 beats a minute in 4/4, insert 2 seconds at
the section's marker. The engine functions are `Session::insertTime`, `deleteTime` and `duplicateTime` in
`engine/src/SessionTimeEdit.cpp`.
