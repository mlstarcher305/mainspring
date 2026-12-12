# DAWproject files

A `.dawproject` file is an open exchange format for moving a song between programs. Bitwig Studio,
Studio One and Cubase read and write it. The **DAWproject import and export** extension
(`extensions/dawproject/`) brings one in as new tracks, and writes the tracks here out as one.

Kind: a program extension that runs once (see [EXTENDING.md](EXTENDING.md)). It only uses the public API,
so it is also an example to copy from when another file format is wanted.

## Bringing a file in

1. Install the extension: Settings > Extensions, or `node tools/signalbox-ext.mjs install extensions/dawproject`.
   Out of the box it imports a small example (a bass line, pads and a shaker loop).
2. Put your file in the extension's folder (Show in Finder) and write its name in `config.json`:

   ```json
   { "file": "my-song.dawproject" }
   ```

   It imports when the file is saved.

What comes across:

| In the file | Here |
| --- | --- |
| Tempo and time signature, with their changes along the song | A new clock with that tempo and meter, its tempo changes (steps and ramps) and its meter changes. The tracks follow it; the clocks already in the project are not touched. Set `"clock": "ID"` to use an existing clock instead; an existing clock keeps its own tempo. |
| Notes tracks | MIDI tracks with the built-in synth, one clip per clip, with the notes and velocities |
| Audio tracks | Audio tracks with one clip per clip. The audio is unpacked into `.audio/` in the extension's folder and copied into the project when it is saved. |
| Volume, pan, mute | The track's volume, pan and mute |
| Group tracks | Their tracks come in; the grouping does not |

Tracks whose names are already in the project are skipped, so running it twice adds nothing. Set
`"prefix": "v2 "` to bring the same file in again beside the first copy.

## Writing a file out

```json
{ "export": "my-song.dawproject" }
```

writes every MIDI and audio track with its clips, notes, volume, pan and mute, and the WAV files the audio
clips play. Tempo and meter, with their changes, come from the first clock, or from the clock named in `"clock"`. A relative
name lands in the extension's folder; an absolute path works too. Save the project first: an audio clip
that was just recorded has no file until then.

## Limits

- Instruments, effects, sends and automation are not read or written. The format describes plugins by
  their own state files, which only mean something to the program that wrote them.
- A meter change that is not on a bar line moves to the nearest one.
- A clip that starts part of the way into its audio comes in from the start of the audio (the log says
  so). Notes clips do keep their offset.
- Audio must be WAV. Other formats are skipped with a line in the log.
- A track here that follows another clock keeps its bar positions, but the file has room for one tempo.
- Signal and trigger tracks have no place in the format and are left out.

## For agents

`extensions/dawproject/dawproject.js` exports `parseDawproject(bytes)` and `buildDawproject(song)`; the
song model is described at the top of that file. `zip.js` and `xml.js` are small and have no dependencies.
Tests: `node --test extensions/dawproject/dawproject.test.mjs`.
