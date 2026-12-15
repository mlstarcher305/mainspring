# MIDI files

A Standard MIDI File (`.mid`) holds notes, a tempo and a time signature, and nearly every music program
and notation editor reads one. The **MIDI files** extension (`extensions/midi-import/`) brings one in as
new tracks, and writes the notes of the song here out as one. It is a program extension: it runs once,
does its work over the public API and stops.

To move whole tracks with their audio, volume and pan between programs, use
[DAWproject](DAWPROJECT.md) instead. A MIDI file carries the notes only.

## Bringing a file in

1. Install the extension: Settings > Extensions, or `node tools/signalbox-ext.mjs install extensions/midi-import`.
2. Press Show in Finder on its card, put your `.mid` file in that folder and name it in `config.json`:

   ```json
   { "file": "my-song.mid" }
   ```

It imports as soon as you save. Each part of the file (a track of a format 1 file, a channel of a
format 0 file) becomes a MIDI track with one clip that holds all its notes. A track with the same name
that is already there is left alone, so running it twice adds nothing. `"prefix"` puts text in front of
every track name, and `"clock"` names the clock the new tracks follow. The tempo in the file is not
applied: the tracks follow their clock.

Each new track then gets an instrument that fits its name, the way **Choose instruments by the tracks'
names** does ([CONTEXT-MENUS.md](CONTEXT-MENUS.md)): a part called Bass plays a bass, one called Strings the
strings. A part the file gives no name is called after its sound, Drums on channel 10 and otherwise the
General MIDI name of its program (Piano, Organ, Electric Guitar, Bass, Strings, Brass, Sax, Flute, Lead, Pad
and so on), so files from other programs usually arrive with the right sort of instrument on every track.
A name that says nothing keeps the default instrument. `"instruments": false` leaves every track on it. The
extension asks for the `slots` permission for this.

## Writing the song out

```json
{ "export": "my-song.mid" }
```

The file appears in the extension's folder. It is a format 1 file with:

- a tempo track first, with the tempo, the tempo changes and the time signature of the first clock (or
  the clock named by `"clock"`);
- one part per track that has notes, named after the track, with the General MIDI program nearest its
  instrument (a bass guitar is program 34, strings 49; a track whose instrument names no such sound goes by
  its own name), so another program opens the file with fitting sounds.

The notes are written **as the song plays**: a looped clip is written out for its whole length, a clip
written as a pattern gives the notes the pattern makes, a clip that starts partway into its content
starts there, a note that runs past its clip's end is cut there, and muted clips are left out. Muted
tracks are written, because a mute is a mixing choice. Audio clips, controller curves and note
expression are not written.

To write one section only, name its marker:

```json
{ "export": "chorus.mid", "section": "Chorus" }
```

The file then holds the bars of the first section with that name (any case), counted from the start of
the file: a note that begins in the section is written, cut at the section's end, and the tempo is the
one in force there. It needs markers ([Time edits](TIME-EDITS.md)) and a clock with one meter; an unknown
name lists the sections in the log.

Trigger tracks and tracks with the Drum Machine go on channel 10, the drum channel of a General MIDI
file; the other tracks take channels 1 to 9 and 11 to 16 in order. A track that follows another clock
keeps its positions in quarter notes, and the log says so, because the file has one tempo map.

Exporting again after a change rewrites the file; when nothing changed the file is left as it is.

## For agents and scripts

Write `config.json` and install or restart the extension (`extensions.install`, `extensions.restart`);
the `extensions.log` event carries "Wrote N tracks to <path> at <bpm> BPM" when the file is there.
`extensions/midi-import/smf.js` has no API code and can be used on its own:

- `parseMidi(bytes)` returns `{ format, ppq, tracks: [{ name, channel, notes }], tempos?, numerator?, denominator? }`
  with times in quarter notes and velocity from 0 to 1.
- `writeMidi(tracks, ppq, song)` returns the bytes; `song` (`{ name, tempos: [{ at, bpm }], numerator, denominator }`)
  adds the tempo track.
- `heardNotes(clip)` turns a clip from `tracks.get` into the notes that are heard, in quarters of the song.

Tests: `node --test extensions/midi-import/midi-import.test.mjs`.
