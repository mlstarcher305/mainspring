// Faust drone: makes a "Drone" MIDI track with long held notes (root, fifth
// and octave) and loads drone.dsp into its instrument slot. When this Signalbox
// was built without Faust, it keeps the built-in synth and says so. Editing
// drone.dsp restarts the extension, which loads the new code. Settings in
// config.json:
//   { "track": "Drone", "root": 45, "intervals": [0, 7, 12], "quarters": 256 }
// SPDX-License-Identifier: MIT
import { readFileSync, existsSync } from 'node:fs';

const config = { track: 'Drone', root: 45, intervals: [0, 7, 12], quarters: 256, ...(existsSync('config.json') ? JSON.parse(readFileSync('config.json', 'utf8')) : {}) };
const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const ms = await connect({ client: 'faust-drone' });
const hello = await ms.session.hello({ client: 'faust-drone' });

const { tracks } = await ms.tracks.list();
let summary = tracks.find((t) => t.name === config.track && t.kind === 'midi');
if (!summary) summary = await ms.tracks.add({ kind: 'midi', name: config.track });
const track = await ms.tracks.get({ track: summary.id });

const notes = config.intervals.map((i) => ({ start: 0, length: config.quarters, pitch: config.root + i, velocity: 0.7 }));
const clip = track.clips.find((c) => c.type === 'midi');
if (clip) await ms.clips.setNotes({ track: track.id, clip: clip.id, notes });
else await ms.clips.addMidi({ track: track.id, start: 0, length: config.quarters, notes });

if (hello.capabilities.includes('faust')) {
  const code = readFileSync('drone.dsp', 'utf8');
  await ms.slots.set({ track: track.id, slot: 0, kind: 'faust', name: 'Drone', code });
  // Loading happens in the background; look until it is done.
  for (let i = 0; i < 100; i++) {
    const slot = (await ms.tracks.get({ track: track.id })).slots[0];
    if (!slot.loading) {
      if (slot.error) console.error(`drone.dsp did not load: ${slot.error}`);
      else console.log(`Playing ${slot.loaded} on "${config.track}"`);
      break;
    }
    await new Promise((r) => setTimeout(r, 100));
  }
} else {
  console.log('This Signalbox has no Faust; the drone plays on the built-in synth.');
}
// Done: the track keeps playing without us. Editing drone.dsp runs this again.
ms.close();
process.exit(0);
