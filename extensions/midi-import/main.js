// MIDI file import: reads a .mid file and adds one MIDI track per part, each
// with one clip holding all its notes, then exits. Tracks already imported
// (same name) are left alone. Settings in config.json:
//   { "file": "example.mid", "prefix": "", "clock": null }
// "file" is relative to this folder or absolute. Try: node make-example.mjs
// SPDX-License-Identifier: MIT
import { readFileSync, existsSync } from 'node:fs';
import { basename, resolve } from 'node:path';
import { parseMidi } from './smf.js';

const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const config = { file: 'example.mid', prefix: '', clock: null, ...(existsSync('config.json') ? JSON.parse(readFileSync('config.json', 'utf8')) : {}) };
const path = resolve(config.file);
if (!existsSync(path)) {
  console.error(`No MIDI file at ${path}. Set "file" in config.json.`);
  process.exit(0);
}
const song = parseMidi(readFileSync(path));
const ms = await connect({ client: 'midi-import' });
const { tracks } = await ms.tracks.list();
const prefix = config.prefix || '';
for (const part of song.tracks) {
  const name = `${prefix}${part.name}`;
  if (tracks.some((t) => t.name === name)) {
    console.log(`"${name}" is already there; skipping`);
    continue;
  }
  const end = Math.max(...part.notes.map((n) => n.start + n.length));
  const length = Math.ceil(end / 4) * 4;
  const track = await ms.tracks.add({ kind: 'midi', name, ...(config.clock ? { clock: config.clock } : {}) });
  await ms.clips.addMidi({ track: track.id, start: 0, length, notes: part.notes });
  console.log(`Imported "${name}": ${part.notes.length} notes, ${length / 4} bars`);
}
console.log(`Done with ${basename(path)} (format ${song.format}, ${song.ppq} ticks per quarter). Tempo in the file is ignored: the track follows its clock.`);
ms.close();
process.exit(0);
