# Right-click menus

Right-click (Ctrl-click on a Mac trackpad) anything on the timeline to see what can be done there. The
menus only gather commands that exist elsewhere (the menu bar, shortcuts, double-clicks), so nothing
in them is new behaviour. In show-safe mode the items that change the project are greyed out.

## The ruler, the markers lane and empty lanes

A right-click on the ruler, on an empty spot in the markers lane, or on an empty spot in a track's lane
opens the same menu for that moment. The moment snaps to the grid like a click does; hold Alt (Option)
to use the exact spot.

| Item | What it does |
| --- | --- |
| Add marker here | A new marker at that moment (`markers.add`). Double-clicking the markers lane does the same. |
| Move the playhead here | Locates there, as a left-click does. |
| Paste here | Empty lanes only: pastes the copied clip on this track at that moment (Edit > Paste does the same at the playhead). |
| New MIDI clip here | Empty MIDI lanes only: a one-bar clip at that bar, as a double-click does. |
| Set loop start here / Set loop end here | Moves one end of the loop. With no loop yet, the loop is one bar long and switched on. |
| Loop the time selection | Shown when a range has been dragged across the lanes; the same as Cmd-L. |
| Insert silence | Shown with a time selection: opens a gap as long as the selection at its start, on every track (see [TIME-EDITS.md](TIME-EDITS.md)). |
| Delete time | Shown with a time selection: cuts that stretch out of every track and closes the gap. |
| Duplicate time | Shown with a time selection: repeats that stretch right after itself on every track. |
| Insert a bar here / Delete this bar | Shown with no time selection: the same edits for the bar under the pointer, on every track. |
| Loop | The loop on or off (Transport > Loop). |
| Chord lane | Shows or hides the chord lane (see [CHORDS.md](CHORDS.md)). |
| Zoom to fit | The whole song in view (View > Zoom to Fit). |

## Other surfaces

- **A clip:** Copy, Split here (at the clicked moment, every selected clip with it), Split at playhead,
  **Slice** (into pieces at every bar, quarter note or eighth note, or at the song's markers, so a long take
  becomes one clip for each section; `clips.slice` with `bars`, `every`, or `at` for the markers' places),
  **Rearrange selected clips** (reverse their order or shuffle them over the stretch they occupy;
  `clips.arrange` takes any order),
  join, duplicate, repeat, rename, crop to the time selection, links, fades, crossfades, warp, takes and
  lanes, colour (with **Select every clip of this colour**, on every track), **Loop playback over this clip**
  (the loop ends go to the clip's ends and the loop turns on), bounce, convert to MIDI, delete.
- **A marker:** jump, rename, colour, loop to the next marker, select, duplicate, move or delete its section
  (see [TIME-EDITS.md](TIME-EDITS.md)), delete.
- **A track header or group row:** the track's or group's own menu (duplicate, colour, height, takes, swing,
  automation, freeze and so on).
- **A chord or key change in the chord lane, a device card, a mixer strip, the cue list, the piano roll
  and the audio editor** each have their own menus.

## Duplicating a track

Right-click a track's header and pick **Duplicate track**. The copy appears right below with the same
instrument, effects and MIDI effects, each set the way the first one is, and the same level, pan, output,
sends, automation and modulators. Its clips are copies with ids of their own, so editing one track's notes
leaves the other's alone; clips that were linked stay linked to the ones they were copied from
([LINKED-CLIPS.md](LINKED-CLIPS.md)). **Duplicate without clips** gives the same track, empty: the same
sound ready for a second part.

The copy is named after the track with the next free number ("Bass" gives "Bass 2", and "Bass 2" gives
"Bass 3"). It is not armed, a frozen track's copy starts unfrozen, and MIDI learn and OSC learn mappings
stay with the first track. One undo takes the copy away.

```js
const copy = await sb.tracks.duplicate({ track: "bass" });            // with its clips
const empty = await sb.tracks.duplicate({ track: "bass", clips: false });
```

```sh
signalbox tracks duplicate bass
```

### Doubling a part

On a track that plays notes, the header menu also has **Double this track**: an octave up, an octave down,
a fifth up or two octaves up. It is Duplicate track with every note of the copy moved, for the old trick of
thickening a line with itself at another pitch. The copy is named for the move ("Lead +12") and its clips are
unlinked from the first track's, so the double can be thinned or changed alone; lower its level to taste.
Drum tracks and audio tracks have no such item.

```js
await sb.tracks.duplicate({ track: "lead", transpose: 12 });    // the same part an octave up
```

### Tidying up

When some tracks have clips and some have none, the header menu has **Remove the N tracks without clips** (or **Remove the track without clips**).
It is for the end of a sketch that started from a template: the tracks nothing was written on go, with
their sounds and strips, in one undo step. A track kept empty on purpose (a live input, an instrument played
by hand) goes too, so undo if that was not meant. The item is not there while the whole project is empty.

```js
const { removed } = await sb.tracks.removeEmpty({});   // the ids that went
```

### A part in another register

**Move this track's notes**, on the same menu, moves the part itself: up or down an octave, or a semitone.
Every note in the track's MIDI clips moves in one undo step; the key, the chords and the other tracks stay.
It is for the melody that came out too high or the bass that sits an octave too low. Linked clips on the
track move together and stay linked; a clip linked to one on another track is unlinked first, so the other
track does not move with it. To move the whole song use Edit > Transpose the Song.

```js
await sb.tracks.transpose({ track: "bass", semitones: -12 });   // { clips, track }
```

## Instruments by the tracks' names

A track you add, or one a MIDI file brought, plays the instrument every new track starts with. **Choose
instruments by the tracks' names** on a track header's menu gives each such track an installed instrument
that fits what it is called: Bass the bass guitar, Upright bass the upright, Piano, Keys or Rhodes, Organ,
Guitar, Strings or Pad, Cello, Flute, Sax, Brass or Horns, Choir, Lead or Melody, Bells, Marimba or Vibes
and so on. A track named after any installed instrument gets that one, and one named Drums, Kit or Beat
gets the Drum Machine. Whole words count, in any case. A track whose instrument you already chose is left
alone, and so is one whose name says nothing. It is one undo step.

```js
await sb.tracks.add({ kind: 'midi', name: 'Bass', clock: 'a' });
await sb.tracks.add({ kind: 'midi', name: 'Strings', clock: 'a' });
const { tracks } = await sb.tracks.instrumentsByName({});
// [{ id: 't3', instrument: 'Bass Guitar', kind: 'faust', path: '.../bassguitar.dsp' }, ...]
```

`tracks.instrumentsByName {tracks?, replace?}` returns the tracks that got an instrument; `replace: true`
also changes tracks whose instrument is not the default one. It needs the `slots` permission and sends
`slot.changed` for each. It goes well before `project.fromChart` on tracks just added and named.

## Effects by the tracks' names

The item under it, **Choose effects by the tracks' names**, does the same for a first effect chain. Each
track that has no effect yet gets one of the [rack presets](RACKS.md) that come with Signalbox, in the slot
after its instrument: a track named Drums, Kit or Beat gets Glue (a compressor and an EQ); Lead, Melody,
Solo, Vocal, Flute, Sax, Bells or Kalimba gets Space (an echo into a reverb); Pad, Strings, Choir, Organ,
Keys or Synth gets Wide beside dry; Electric guitar or Lead guitar gets Crunch; Bass or Sub gets Low end
(a compressor into a bass enhancer); Piano, Guitar or Harp gets Room (a short reverb). A track whose name
says nothing stays dry, and so does one that already has an effect. Each chain
comes with its macro knobs on the device card, so it is quick to turn up, turn down or bypass. It is one
undo step.

```js
const { tracks } = await sb.tracks.effectsByName({});
// [{ id: 't1', preset: 'Glue', slot: 1 }, { id: 't5', preset: 'Space', slot: 1 }]
```

`tracks.effectsByName {tracks?}` needs the `slots` permission, and `slot.changed` follows for each track.
The presets are built from Faust effects, so a Signalbox built without Faust picks nothing.

## Two tracks trade parts

Right-click a track's header and choose **Trade parts with**, then another track: every clip of the one
goes to the other and the other's come back, each in the same place. The sounds, effects, mix strips and
automation stay where they are, so this is the quick way to hear the bass line on the keys, or the arpeggio
on the other synth. The menu lists the tracks that play notes on the same clock; picking the same track
again trades the parts back, and so does undo.

```js
await sb.tracks.swapClips({ track: "keys", with: "bass" });   // { clips, tracks }
```

Over the API two drum tracks can trade as well. Tracks with audio clips cannot.

## A track's colour

A track is drawn in its kind's colour until you give it one of its own: right-click its header, **Colour**,
and pick one of the six. They are the theme's six colours, the ones clocks, groups and markers use, so a
track's colour changes with the theme and still tells it apart. The bar on the track's edge, its clips
and the bar at the top of its mixer strip take the colour. **Default** goes back to the kind's colour. The colour is saved with the project and a
duplicated track keeps it.

```js
await sb.tracks.update({ track: "bass", colour: 3 });   // 0 to 5
await sb.tracks.update({ track: "bass", colour: -1 });  // its kind's colour again
```

`tracks.get` and `tracks.list` give `colour` only for a track that has one.

## Starting a song from a loop

Right-click an audio clip and choose **Set the tempo so this clip is** 1, 2, 4, 8 or 16 bars. The clock the
track follows gets the tempo at which that is true, so the grid, the click and every other track line up
with the loop. A clip that follows the tempo is given the new tempo as its source tempo too, so it keeps
playing at its own speed. It is refused on a clock with tempo changes, and when the answer would be slower
than 20 or faster than 400 BPM (choose another number of bars).

```js
const clock = await sb.clocks.tempoFromClip({ track: "loop", clip: "c1", bars: 4 });
console.log(clock.bpm);
```

## Repeating and renaming a clip

Right-click a clip and choose **Repeat** to put 2, 3, 4, 8 or 16 more of it on the track, one after another
from its end: a one-bar beat becomes a verse in one step, and one undo takes the copies away. A clip that
was in the way is pushed along after them. The same menu has **To fill the time selection** and **To the
end of the song**: as many copies as it takes to get there, the last one cut short to end on the spot. **To the next
marker** does the same up to the first marker after the clip, which fills the rest of a section once the song's
sections are laid out. These three stop at the next clip on the lane and leave it where it is. **Rename...** asks for the clip's name, the text drawn on it.

```js
const { clips } = await sb.clips.repeat({ track: "drums", clip: "c1", times: 7 });  // eight bars from one
await sb.clips.repeat({ track: "bass", clip: "c4", until: 96 });   // up to 96 seconds in
await sb.clips.repeat({ track: "bass", clip: "c4", toEnd: true }); // up to where the last clip ends
await sb.clips.rename({ track: "drums", clip: "c1", name: "Verse beat" });
```

`clips.repeat` takes 1 to 64 copies (1 when `times` is left out) and gives the copies in order. To have the
copies share their notes, link them afterwards with `clips.link` (see [LINKED-CLIPS.md](LINKED-CLIPS.md)).

## Each pitch on a track of its own

Right-click a MIDI clip and choose **Put each pitch on a track of its own**. For every pitch in the clip
Signalbox makes a copy of the clip's track right below it, with the same sounds, settings and mix strip,
named after the track and the note (`Drums C2`, `Drums D2`), the highest pitch on top. Each new track gets
a clip in the same place with that pitch's notes as they are heard, loops unrolled. The clip you clicked
stays as it was, so mute or delete it once the new tracks play.

This is how a kick, a snare and the hats that were played into one clip get their own strips, effects and
automation. It needs at least two pitches and makes at most 16 tracks. One undo step takes all of it back.

```js
const { tracks } = await sb.clips.toTracksByPitch({ track: 'drums', clip: 'c1' });
```

## A call and an answer

Right-click a MIDI clip and choose **Split into a call and an answer**, then how the two trade: **bar for
bar**, **two bars each** or **four bars each**. Signalbox makes a copy of the clip's track right below it
(same sounds, settings and mix strip, named `Lead answer`), leaves the first, third and fifth phrase in the
clip you clicked and puts the phrases between in a clip on the new track, in the same place. Phrases are
counted from the clip's start.

Give the new track another instrument, move it an octave (**Move this track's notes** on its header) or pan
the two apart, and one line becomes a conversation. Both clips hold the notes as they were heard: a loop is
unrolled, a linked clip is unlinked and a clip written as a pattern becomes plain notes. It is refused when
one side would get no notes, such as four bars each on a four-bar clip. One undo step takes it back.

```js
const { track, clip } = await sb.clips.callAndAnswer({ track: 'lead', clip: 'c1', bars: 2 });
```

## One clip in another's rhythm

Right-click a MIDI clip and choose **Copy its rhythm**, then right-click another MIDI clip and choose
**Play in the copied rhythm**. The second clip keeps its pitches where they sound and takes the first
clip's note starts, lengths and velocities: held chords become the bass line's pushes, or a pad plays on
the kick. The rhythm is read as the first clip is heard and repeated end to end over the second clip's
length; notes that start together in it count as one hit. Where the second clip has a gap, the notes that
started last before it are played. The clip the rhythm came from is not changed, and it can be on any
track, a drum track included. One undo step.

```js
await sb.clips.applyRhythm({ track: 'keys', clip: 'c3', rhythm: { track: 'drums', clip: 'c1' } });
```

## Cropping clips to the time selection

Drag a time selection across a clip, right-click the clip and choose **Crop to the time selection**: the
clip keeps only the part inside the selection, and that part stays where it was. When the clip is one of
several selected, they are all cropped, one step to undo. The item shows only when the selection cuts into
the clip. It is the quick way to keep the good two bars of a long take.

```js
// Seconds from the start of the timeline, so tracks on different clocks are cropped to the same stretch.
await sb.clips.crop({ from: 8, to: 16, tracks: ["keys", "bass"] });
await sb.clips.crop({ from: 8, to: 16, clips: [{ track: "keys", clip: "c3" }] });
```

`clips.crop` gives back the clips it trimmed. A clip wholly outside the stretch is left alone (delete it
with `clips.remove` if you want it gone), and so is one that already fits inside.

## A clip's colour

A clip is drawn in its track's colour until you give it one of its own: right-click the clip, **Colour**,
and pick one of the same six. It is a quick way to mark a chorus, a take worth keeping or a part still to
fix. When the clip is one of several selected, they all take the colour, as one step to undo. **The
track's** takes it away again. Pieces split from the clip and copies of it keep the colour, and it is saved
with the project.

```js
await sb.clips.setColour({ track: "bass", clip: "c4", colour: 2 });   // 0 to 5
await sb.clips.setColour({ track: "bass", clip: "c4", colour: -1 });  // its track's colour again
```

A clip has `colour` only when it has one of its own.

## For agents

The menus are built in `app/Source/ArrangeView.cpp`: `ArrangeView::timelineMenu` for the ruler, markers
lane and empty lanes; `TrackRow::clipMenu` for clips; `ArrangeView::headerMenu` for track headers. Everything they do is also in the API (`markers.add`,
`transport.locate`, `transport.setLoop`, `clips.*`, `tracks.duplicate`), so a script or agent never needs the menus.
