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
| Loop | The loop on or off (Transport > Loop). |
| Chord lane | Shows or hides the chord lane (see [CHORDS.md](CHORDS.md)). |
| Zoom to fit | The whole song in view (View > Zoom to Fit). |

## Other surfaces

- **A clip:** Copy, Split here (at the clicked moment, every selected clip with it), Split at playhead,
  join, duplicate, links, fades, crossfades, warp, takes and lanes, bounce, convert to MIDI, delete.
- **A marker:** jump, rename, colour, loop to the next marker, delete.
- **A track header or group row:** the track's or group's own menu (duplicate, height, takes, swing,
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

## For agents

The menus are built in `app/Source/ArrangeView.cpp`: `ArrangeView::timelineMenu` for the ruler, markers
lane and empty lanes; `TrackRow::clipMenu` for clips; `ArrangeView::headerMenu` for track headers. Everything they do is also in the API (`markers.add`,
`transport.locate`, `transport.setLoop`, `clips.*`, `tracks.duplicate`), so a script or agent never needs the menus.
