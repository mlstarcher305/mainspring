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

## Sounds from Splice

Splice's desktop app and its Sounds plugin save what you download as ordinary audio files in a `Splice`
folder in your home folder, one folder per pack. Signalbox can use that folder as it is:

- **Folders > Add your sounds from Splice** appears when the folder is there. (Sounds downloaded through
  Splice's Ableton Live integration live in the Ableton User Library; that folder is offered the same way.)
- Files are indexed where they are. Signalbox never moves, renames or copies them, so the Splice app
  keeps working.
- Each **pack is a collection**: filter by it under Filters > Collection, or type part of its name in the
  search box. Your own collections sit beside the packs.
- Tempo and key come from Splice's file names first (`SO_LK_90_keys_loop_Am`), then from listening.
- Anything you download later, in Splice's app or plugin, **appears by itself** within a few seconds:
  Signalbox watches its library folders for new, changed and removed files.

To get every sound you have licensed onto the disk, use **Library > Sounds > Sync All** in the Splice
desktop app. Signalbox does not talk to Splice itself: Splice has no public API, and its terms do not
allow other programs to drive its site or app.

Samples from Splice are licensed to you, not to the people you share projects with. Keep them out of
anything you publish as files (a project folder, an extension, a sample pack); a finished recording is fine.

## Samples that are not on this computer

An extension can keep the library in a store somewhere else and list what is there
([Library sync](LIBRARY-SYNC.md) does this with a storage bucket of your own). Those samples are in the
list like any other, greyed and marked **Not downloaded**, and can be searched, starred and tagged.

- **Selecting** one downloads it and plays it when it has arrived.
- **Double-click** (or Return) downloads it and puts it on the selected track.
- Once it is here it drags like any other sample. Trying to drag one that is not here starts the download.
- **Filters > Where** shows only what is on this computer, or only what is not.

## What Signalbox works out

| | From the name and folders | From the sound |
| --- | --- | --- |
| Tempo | `124bpm`, `124 BPM`, `bpm_124`, a bare number in a loop's name (`Funk Loop 96`), or a bare number in a name that also has a key (`LK_90_keys_Am`) | Loops: onsets plus the loop's length (a trimmed loop holds a whole number of beats) |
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

`samples.sources` lists the folders sample apps are known to use (Splice's, today) and whether each is
there and already added. Every sample has a `pack` (the folder after one named `packs`), which is also in
its `collections`.

Samples kept somewhere else: `samples.addRemote` lists them with what is known about each (length, tempo,
key, waveform), `samples.search` takes `where: "here"` or `"away"`, and each sample says `away`, `fetching`
and `provider`. `samples.fetch` (or `samples.preview`) on an away sample sends the event
`samples.fetchRequested {path, provider}`; the provider downloads the file to `path` and calls
`samples.arrived`, which analyses it at once and starts a preview that was waiting for it.
`samples.removeRemote` forgets a provider's away samples. [extensions/library-sync](../extensions/library-sync/)
is a complete example.

```js
const { samples } = await ms.samples.search({ text: 'snare', type: 'one-shot', sort: 'recent', limit: 5 });
await ms.samples.preview({ path: samples[0].path });
```
