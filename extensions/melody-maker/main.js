// Melody maker: writes a seeded melody into a MIDI track (made if missing)
// and exits. Edit config.json (try another "seed") for a new melody.
//   { "track": "Melody", "seed": 1, "scale": "minor-pentatonic", "root": 57,
//     "octaves": 2, "bars": 8, "beatsPerBar": 4, "density": 0.7, "step": 0.5 }
// SPDX-License-Identifier: MIT
import { readFileSync, existsSync } from 'node:fs';
import { DEFAULTS, melody } from './melody.js';

const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const config = { ...DEFAULTS, ...(existsSync('config.json') ? JSON.parse(readFileSync('config.json', 'utf8')) : {}) };
const ms = await connect({ client: 'melody-maker' });

const notes = melody(config);
const length = config.bars * config.beatsPerBar;
const { tracks } = await ms.tracks.list();
let summary = tracks.find((t) => t.name === config.track && t.kind === 'midi');
if (!summary) summary = await ms.tracks.add({ kind: 'midi', name: config.track, ...(config.clock ? { clock: config.clock } : {}) });
const track = await ms.tracks.get({ track: summary.id });
const clip = track.clips.find((c) => c.type === 'midi');
if (clip) {
  await ms.clips.setLength({ track: track.id, clip: clip.id, length });
  await ms.clips.setNotes({ track: track.id, clip: clip.id, notes });
} else {
  await ms.clips.addMidi({ track: track.id, start: 0, length, notes });
}
console.log(`Seed ${config.seed}: ${notes.length} notes of ${config.scale} from ${config.root} on "${config.track}"`);
ms.close();
process.exit(0);
