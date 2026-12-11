# The sample library

Signalbox keeps an index of the folders where you keep samples, so you can find a sound by what it is
(a kick, a 124 BPM loop in A minor, something you tagged "punchy") instead of where the file sits.

## In the app

Open the **Library** (View > Browser, or `B`) and choose **Samples**.

- **Add a sample folder** (or **Folders > Add a folder...**). Signalbox scans it in the background and keeps
  it up to date: it looks again each time it starts, and **Folders > Scan all again** does it on demand.
  Only new or changed files are analysed again.
- **Search** with the library's search box. Every word has to match the name, the folders, the category,
  a tag, a collection or the key. A word starting with `-` leaves matches out (`drums -loop`).
- **All / Loops / One-shots** and the **star** narrow the list. **Filters** adds category, key (optionally
  with its relative major or minor), tempo ranges including "near the project tempo", length, tag,
  collection and folder, and the sort order.
- **Audition**: selecting a sample plays it (turn **Auto** off to only play on the play button or the right
  arrow key; the left arrow or Escape stops). **Sync** plays loops at the project tempo, time-stretched
  with the pitch kept, starting in time with the beat when the transport runs. Click the waveform to start
  from that point. The preview goes to the main outputs whether or not the transport runs.
- **Use it**: drag a sample onto a track, below the tracks for a new one, or onto a device slot. Double-click
  (or Return) puts it on the selected track at the playhead.
- **Right-click** a sample to star it, tag it, add it to a collection (your own lists, such as the sounds for
  one song), correct its type, tempo (including half and double), key or category, or show it in the Finder.
  Stars and tags also appear in the library's Favorites and Tags pages.

## What Signalbox works out

| | From the name and folders | From the sound |
| --- | --- | --- |
| Tempo | `124bpm`, `124 BPM`, `bpm_124`, or a bare number in a loop's name (`Funk Loop 96`) | Loops: onsets plus the loop's length (a trimmed loop holds a whole number of beats) |
| Key | `Am`, `C#min`, `F sharp minor`, `Ebmaj`, a note after a loop's tempo | Pitch content matched against major and minor key profiles; not for drums and effects |
| Loop or one-shot | `loop`, `one shot`, `hit`, folders named Loops or One Shots | Short or decaying sounds are one-shots; sounds with a steady beat are loops |
| Category | kick, snare, clap, hihat, cymbal, tom, percussion, drums, bass, vocal, fx, pad, guitar, keys, strings, brass, synth | |

The name wins over the sound. Anything can be corrected by hand; corrections survive rescans.

## Where it is kept

`~/.signalbox/samples/index.json` holds what analysis found and can be deleted (the next scan rebuilds it).
`~/.signalbox/samples/user.json` holds your folders, stars, tags, collections and corrections, keyed by file path.

## Missing audio

A project whose audio files have moved opens anyway: the clips that use them stay silent and keep the
path they expect (saving does not lose it). Signalbox then offers to find the files in the sample library
(same name, same size first) or in a folder you pick. **File > Find Missing Audio...** asks again later.
Relinking is one undo step per file; files that aren't WAV are converted first.

## From code: `samples.*`

The same library is in the [public API](api/reference.md) (permission `samples`), so extensions, the CLI and
AI agents through the MCP server can use it: `samples.search`, `samples.get`, `samples.update` (star, tags,
collections, corrections), `samples.facets`, `samples.roots` / `addRoot` / `removeRoot` / `scan`,
`samples.preview` / `stopPreview` / `previewState`, and `samples.missing` / `relink` / `relinkFound`.
`samples.changed` reports scan progress and edits.

```js
const { samples } = await ms.samples.search({ text: 'snare', type: 'one-shot', sort: 'recent', limit: 5 });
await ms.samples.preview({ path: samples[0].path });
```
