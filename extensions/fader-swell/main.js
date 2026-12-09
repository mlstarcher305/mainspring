// Fader swell: replaces a track's gain automation with a shape, turns its
// automation on, and exits. Settings in config.json:
//   { "track": "Pad", "shape": "swell", "start": 0, "quarters": 16,
//     "low": 0, "high": 1, "rate": 1, "resolution": 0.25 }
// shape: fade-in, fade-out, swell (up and back down) or tremolo (rate cycles
// per quarter). track is a track name; default the first track. Gain is
// linear: 1 is unity, 0 silence.
// SPDX-License-Identifier: MIT
import { readFileSync, existsSync } from 'node:fs';
import { DEFAULTS, shapePoints } from './shapes.js';

const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const config = { ...DEFAULTS, ...(existsSync('config.json') ? JSON.parse(readFileSync('config.json', 'utf8')) : {}) };
const ms = await connect({ client: 'fader-swell' });
const { tracks } = await ms.tracks.list();
const track = config.track ? tracks.find((t) => t.name === config.track) : tracks[0];
if (!track) {
  console.error(`No track named "${config.track}"`);
  process.exit(0);
}
const points = shapePoints(config);
await ms.mixer.setAutomation({ strip: track.id, target: 'gain', points });
await ms.mixer.setAutomationEnabled({ strip: track.id, enabled: true });
console.log(`Wrote a ${config.shape} of ${points.length} points over ${config.quarters} quarters on "${track.name}"`);
ms.close();
process.exit(0);
