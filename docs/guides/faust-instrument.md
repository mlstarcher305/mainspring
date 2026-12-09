# Play a Faust instrument from code

[Faust](https://faust.grame.fr) is a language for sound. Signalbox compiles
Faust code while it plays, so a program (or an agent) can write an instrument
and hear it a moment later. This guide loads one into a track through the
API. It needs a build with Faust: check that `session.hello` lists `faust` in
`capabilities` (the Mac app does; `signalboxd` built with
`-DSIGNALBOX_WITH_FAUST=OFF` does not and answers error 1003).

## 1. An instrument

Three conventions make Faust code an instrument: declare MIDI and voices, and
name three controls `freq`, `gain` and `gate`. Signalbox plays one copy per
held note.

```faust
declare options "[midi:on][nvoices:8]";
import("stdfaust.lib");

freq = hslider("freq", 220, 20, 4000, 0.01);
gain = hslider("gain", 0.5, 0, 1, 0.01);
gate = button("gate");
cutoff = hslider("cutoff [unit:Hz]", 1200, 100, 8000, 1);

process = os.sawtooth(freq) : fi.lowpass(2, cutoff) : *(en.adsr(0.01, 0.2, 0.6, 0.3, gate) * gain * 0.2) <: _, _;
```

## 2. Load it

```js
import { readFileSync } from 'node:fs';
import { connect } from './sdk/dist/index.js';

const ms = await connect({ client: 'faust demo' });
const track = await ms.tracks.add({ kind: 'midi', name: 'Faust lead' });
await ms.slots.set({ track: track.id, slot: 0, kind: 'faust', name: 'Lead', code: readFileSync('lead.dsp', 'utf8') });

// Loading happens in the background while audio keeps playing.
let slot;
do {
  await new Promise((r) => setTimeout(r, 100));
  slot = (await ms.tracks.get({ track: track.id })).slots[0];
} while (slot.loading);
if (slot.error) throw new Error(slot.error);

await ms.clips.addMidi({ track: track.id, start: 0, length: 4, notes: [{ start: 0, length: 2, pitch: 57 }, { start: 2, length: 2, pitch: 60 }] });
await ms.transport.play();
```

A program on the same computer can pass `path` instead of `code`. If the code
does not compile, the reason comes back in `slot.error` and as a
`session.error` event.

## 3. Turn its knobs

Every slider is a parameter:

```js
const { parameters } = await ms.mixer.parameters({ strip: track.id, slot: 0 });
console.log(parameters.map((p) => p.id));
await ms.mixer.setParameter({ strip: track.id, slot: 0, id: parameters.find((p) => p.name.startsWith('cutoff')).id, value: 3000 });
```

Parameters can be automated too, with `mixer.setAutomation` and the target
`param:0:<id>`.

## 4. Follow the track's clock

Tags in a control's label make Signalbox feed it from the track's clock
before every block: `[signalbox:bpm]`, `[signalbox:playing]`,
`[signalbox:beat]` and `[signalbox:barbeat]`. A tempo-synced wobble:

```faust
bpm = hslider("bpm [signalbox:bpm] [hidden:1]", 120, 20, 999, 0.01);
wobble = os.osc(bpm / 60 / 2) * 0.5 + 0.5;   // one cycle every two beats
```

## Next

- [docs/faust-modules.md](../faust-modules.md) describes the starter
  instruments and effects in `modules/` and the full conventions (effects,
  samples, smoothing).
- The [Faust drone](../../extensions/faust-drone/) extension loads a `.dsp`
  file from its folder and reloads it when you save.
