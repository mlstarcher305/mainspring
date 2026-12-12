# Build an extension

This tutorial builds **Chord stabs**: an extension that writes a chord on
every off-beat into a track, with the chord and the rhythm set in a config
file. Along the way it covers the manifest, permissions, configuration, logs,
hot reload and testing. It takes about fifteen minutes.

Chord stabs is a **program**: it edits the project once and nothing of it runs
while the music plays. If your idea makes sound, changes audio or changes notes
as they are played, it is an instrument, an audio effect or a MIDI effect
instead; [EXTENDING.md](../EXTENDING.md) says which and where to go.

The rules this follows are in [EXTENSIONS.md](../EXTENSIONS.md). Finished
examples are in [extensions/](../../extensions/README.md).

## The short way: a starter

`signalbox ext new` writes a small extension that installs and runs as it is, to change into your own:

```sh
signalbox ext new ~/signalbox-extensions/bar-counter --install     # a program (the default)
signalbox ext new ~/signalbox-extensions/my-robot --kind driver    # sends signal tracks to a device
signalbox ext new ~/signalbox-extensions/big-button --kind panel   # a page with controls
signalbox ext new ~/signalbox-extensions/warm-filter --kind effect      # an audio effect (a Faust module)
signalbox ext new ~/signalbox-extensions/my-synth --kind instrument     # an instrument (a Faust module)
```

Each folder has the manifest, `main.js`, a `README.md` and an `AGENTS.md`: notes for a coding agent on
what an extension may do, how to look up the API and how to try a change. The two sound starters have no
`main.js`: they bring a Faust module under `modules/` with its presets beside it, and their `AGENTS.md` is
about writing sounds (see [Starter instruments and effects](../faust-modules.md#writing-your-own)). With those in place, asking
an agent "make this light a lamp on every downbeat" in that folder has what it needs. `--name` and
`--id` set the name and the id (the default id is `local.<folder name>`).

The rest of this page builds one by hand, which is the way to understand each part.

## 1. The folder and the manifest

Make a folder anywhere, for example `~/signalbox-extensions/chord-stabs`, with
`signalbox-extension.json`:

<!-- file: signalbox-extension.json -->
```json
{
  "id": "org.example.chord-stabs",
  "name": "Chord stabs",
  "version": "0.1.0",
  "description": "Writes a chord on every off-beat into a track.",
  "licence": "MIT",
  "api": "^0.1",
  "entry": "main.js",
  "permissions": ["tracks", "clips"]
}
```

`permissions` lists the method groups it calls: it adds a track (`tracks`)
and a clip (`clips`). A call outside them fails with error 1009. Listening to
events needs no permission.

## 2. Keep the musical logic separate

Put what the extension *computes* in its own module, with no API calls, so
you can test it on its own. `stabs.js`:

<!-- file: stabs.js -->
```js
export const DEFAULTS = { track: 'Stabs', chord: [60, 64, 67], every: 1, offset: 0.5, length: 0.25, bars: 8 };

/** A chord at `offset` into every `every` quarters, for `bars` bars of 4/4. */
export function stabNotes({ chord, every, offset, length, bars }) {
  const notes = [];
  for (let q = 0; q < bars * 4; q += every)
    for (const pitch of chord) notes.push({ start: q + offset, length, pitch, velocity: 0.7 });
  return notes;
}
```

## 3. The process

`main.js` connects, reads its settings and writes the clip. Signalbox gives
every extension the SDK's location in `SIGNALBOX_SDK`, so no `npm install`
is needed:

<!-- file: main.js -->
```js
import { readFileSync, existsSync } from 'node:fs';
import { DEFAULTS, stabNotes } from './stabs.js';

const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const config = { ...DEFAULTS, ...(existsSync('config.json') ? JSON.parse(readFileSync('config.json', 'utf8')) : {}) };
const ms = await connect({ client: 'chord-stabs' });

const { tracks } = await ms.tracks.list();
let track = tracks.find((t) => t.name === config.track);
if (!track) track = await ms.tracks.add({ kind: 'midi', name: config.track });
const full = await ms.tracks.get({ track: track.id });

const notes = stabNotes(config);
const length = config.bars * 4;
const clip = full.clips.find((c) => c.type === 'midi');
if (clip) {
  await ms.clips.setLength({ track: track.id, clip: clip.id, length });
  await ms.clips.setNotes({ track: track.id, clip: clip.id, notes });
} else {
  await ms.clips.addMidi({ track: track.id, start: 0, length, notes });
}
console.log(`${notes.length} notes on "${config.track}"`);
ms.close();
process.exit(0);
```

Three habits worth copying:

- **Find before you add.** The process runs again whenever its files change,
  so it looks for its track by name and reuses it.
- **Exit with 0 when the job is done.** Signalbox treats that as finished and
  does not restart it until a file changes. A crash (any other exit) is
  restarted with back-off.
- **Log with `console.log`.** Lines show up in `signalbox-ext logs` and as
  `extensions.log` events.

## 4. Install it

With Signalbox running, from the repository folder:

```
node tools/signalbox-ext.mjs install ~/signalbox-extensions/chord-stabs
```

It prints the state. Press play in Signalbox and you should hear stabs on
the off-beats. To see its output:

```
node tools/signalbox-ext.mjs logs org.example.chord-stabs
```

There is no backlog, so start `logs` first, then save a file (or run
`node tools/signalbox-ext.mjs restart org.example.chord-stabs`) to see the
startup lines.

## 5. Configure it by editing a file

Create `config.json` beside the manifest:

<!-- file: config.json -->
```json
{ "chord": [57, 60, 64, 67], "every": 0.75, "offset": 0, "bars": 4 }
```

Save it. Signalbox notices within a second, restarts the extension, and the
clip is rewritten as a dotted-eighth pattern on an A minor seventh. The log
shows `files changed, reloading`.

Signalbox watches every file in the folder except `node_modules` and hidden
files. If your extension writes files, give them a name starting with a dot
or put them elsewhere, or each write will restart it.

## 6. Test it

Two kinds of test pay off. A plain unit test of `stabs.js`:

```js
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { stabNotes, DEFAULTS } from './stabs.js';

test('three notes per off-beat', () => {
  const notes = stabNotes({ ...DEFAULTS, bars: 1 });
  assert.equal(notes.length, 12);
  assert.equal(notes[0].start, 0.5);
});
```

And a contract test that installs the extension into a throwaway
`signalboxd` and checks the result through the API. If your extension lives
under `extensions/` in this repository, the helper does the work:

```js
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { withExtension, waitFor, trackNamed } from '../../tests/harness/extension.mjs';

test('writes the stabs', () =>
  withExtension('chord-stabs', { config: { bars: 2 } }, async ({ ms }) => {
    const t = await waitFor(async () => (await trackNamed(ms, 'Stabs'))?.clips[0] && trackNamed(ms, 'Stabs'));
    assert.equal(t.clips[0].notes.length, 24);
  }));
```

`withExtension` copies the folder to a temporary place, writes `config.json`,
starts `signalboxd` on a free port with a new empty project, installs the
copy, waits for it to run, and on failure prints the extension's log. Run
with `node --test`.

## 7. Add a panel (optional)

A panel is a web page served by Signalbox at `/extensions/<id>/`. Add
`"panel": "panel"` to the manifest and a `panel/index.html` that connects
with `import { connect } from '/sdk/index.js'`. Only the panel folder is
served, so code shared by the page and `main.js` lives there and `main.js`
imports it (`import ... from './panel/stabs.js'`). See
[Tap tempo](../../extensions/tap-tempo/) for a small one and the
[step sequencer](../../extensions/step-sequencer/) for a full one.

## Checklist before sharing

- The manifest asks only for the permissions it uses.
- It finds its own things by name, so restarting it is harmless.
- It handles a missing track or clock with a log line, not a crash loop.
- It writes no visible files into its own folder.
- It has a test.
