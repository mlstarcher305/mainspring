// Arpeggiator: watches the MIDI clips on the source track (default "Chords")
// and writes arpeggiated copies to the target track (default "Arpeggio"),
// rewriting them whenever the chords change. Settings in config.json:
//   { "source": "Chords", "target": "Arpeggio", "mode": "up|down|updown",
//     "rate": 0.25, "octaves": 1, "gate": 0.8 }
// SPDX-License-Identifier: MIT
import { readFileSync, existsSync } from 'node:fs';
import { DEFAULTS, arpeggiate } from './arp.js';

const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const config = { ...DEFAULTS, ...(existsSync('config.json') ? JSON.parse(readFileSync('config.json', 'utf8')) : {}) };
const ms = await connect({ client: 'arpeggiator' });

async function findTrack(name) {
  const { tracks } = await ms.tracks.list();
  return tracks.find((t) => t.name === name && t.kind === 'midi');
}

let busy = false;
let again = false;
async function sync() {
  if (busy) return void (again = true);
  busy = true;
  try {
    const source = await findTrack(config.source);
    if (!source) return console.log(`Waiting for a MIDI track named "${config.source}"`);
    const src = await ms.tracks.get({ track: source.id });
    let target = await findTrack(config.target);
    if (!target) target = await ms.tracks.add({ kind: 'midi', name: config.target, clock: src.clock });
    const tgt = await ms.tracks.get({ track: target.id });
    // Rewrite the target: one arpeggio clip per chord clip, same place and length.
    for (const c of tgt.clips) await ms.clips.remove({ track: tgt.id, clip: c.id });
    let count = 0;
    for (const c of src.clips.filter((x) => x.type === 'midi')) {
      const notes = arpeggiate(c.notes, c.length, config);
      count += notes.length;
      await ms.clips.addMidi({ track: tgt.id, start: c.start, length: c.length, notes });
    }
    console.log(`Arpeggiated ${src.clips.length} clip(s) into "${config.target}": ${count} notes`);
  } catch (err) {
    console.error('Could not arpeggiate:', err.message);
  } finally {
    busy = false;
    if (again) {
      again = false;
      sync();
    }
  }
}

let sourceId = (await findTrack(config.source))?.id;
ms.on('clips.changed', (e) => {
  if (e.track === sourceId) sync();
});
ms.on('tracks.changed', async () => {
  const id = (await findTrack(config.source))?.id;
  if (id !== sourceId) {
    sourceId = id;
    sync();
  }
});
await sync();

process.on('SIGTERM', () => {
  ms.close();
  process.exit(0);
});
