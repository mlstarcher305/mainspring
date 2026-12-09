// Euclidean rhythm: writes the pattern into a MIDI track (made if missing),
// then exits. Change config.json to get a new pattern: Signalbox restarts
// the extension when its files change. Settings (all optional):
//   { "track": "Euclid", "clock": "a", "steps": 16, "pulses": 5, "rotate": 0,
//     "pitch": 60, "velocity": 0.9, "stepQuarters": 0.25, "quarters": 64 }
// SPDX-License-Identifier: MIT
import { readFileSync, existsSync } from 'node:fs';
import { DEFAULTS, patternNotes } from './euclid.js';

const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const config = { ...DEFAULTS, ...(existsSync('config.json') ? JSON.parse(readFileSync('config.json', 'utf8')) : {}) };
const ms = await connect({ client: 'euclid' });

const { tracks } = await ms.tracks.list();
let summary = tracks.find((t) => t.name === config.track && t.kind === 'midi');
if (!summary) summary = await ms.tracks.add({ kind: 'midi', name: config.track, ...(config.clock ? { clock: config.clock } : {}) });
const track = await ms.tracks.get({ track: summary.id });

const notes = patternNotes(config);
const clip = track.clips.find((c) => c.type === 'midi');
if (clip) {
  if (clip.length < config.quarters) await ms.clips.setLength({ track: track.id, clip: clip.id, length: config.quarters });
  await ms.clips.setNotes({ track: track.id, clip: clip.id, notes });
} else {
  await ms.clips.addMidi({ track: track.id, start: 0, length: config.quarters, notes });
}
console.log(`Wrote E(${config.pulses},${config.steps}) rotated ${config.rotate} to track "${config.track}": ${notes.length} notes`);
ms.close();
// Exiting with 0 means "done": Signalbox does not restart it until its files change.
process.exit(0);
