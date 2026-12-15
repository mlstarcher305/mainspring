// MIDI files in and out.
// Import (the default): reads a .mid file and adds one MIDI track per part,
// each with one clip holding all its notes, then exits. Tracks already
// imported (same name) are left alone.
// Export: writes the notes of the song as it plays to a .mid file, one part
// per track, with the tempo and meter of a clock.
// Settings in config.json:
//   { "file": "example.mid", "prefix": "", "clock": null, "export": "" }
// "file" is relative to this folder or absolute. "clock" is an existing
// clock's id to put the tracks on (import) or to take the tempo from (export;
// default the first clock). Set "export" to a file name to write instead of
// read. Try: node make-example.mjs
// SPDX-License-Identifier: MIT
import { readFileSync, writeFileSync, existsSync } from 'node:fs';
import { basename, extname, resolve } from 'node:path';
import { parseMidi, writeMidi, heardNotes } from './smf.js';

const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const config = { file: 'example.mid', prefix: '', clock: null, export: '', ...(existsSync('config.json') ? JSON.parse(readFileSync('config.json', 'utf8')) : {}) };

if (config.export) {
  const ms = await connect({ client: 'midi-import' });
  const { clocks } = await ms.clocks.list();
  const listed = clocks.find((c) => c.id === config.clock) ?? clocks[0];
  const clock = listed ? await ms.clocks.get({ clock: listed.id }) : undefined;
  const { tracks } = await ms.tracks.list();
  const parts = [];
  let next = 0;
  for (const entry of tracks) {
    const t = await ms.tracks.get({ track: entry.id });
    const notes = (t.clips ?? []).filter((c) => c.type === 'midi' && !c.muted).flatMap(heardNotes);
    if (!notes.length) continue;
    if (clock && t.clock !== clock.id) console.log(`"${t.name}" follows clock ${t.clock}; its notes keep their bar positions, but the file has only the tempo of clock ${clock.id}`);
    // Channel 10 is the drum channel in a General MIDI file; the other parts take the channels around it.
    const drums = t.kind === 'trigger' || t.slots?.[0]?.kind === 'drums';
    let channel = 9;
    if (!drums) {
      channel = next % 15;
      if (channel >= 9) ++channel;
      ++next;
    }
    notes.sort((a, b) => a.start - b.start || a.pitch - b.pitch);
    parts.push({ name: t.name, channel, notes });
  }
  const tempos = clock?.tempos?.length ? clock.tempos.map((t) => ({ at: t.at, bpm: t.bpm })) : [{ at: 0, bpm: clock?.bpm ?? 120 }];
  const path = resolve(config.export);
  const bytes = Buffer.from(
    writeMidi(parts, 480, {
      name: basename(config.export, extname(config.export)),
      tempos,
      numerator: clock?.meters?.[0]?.numerator ?? clock?.meter?.numerator ?? 4,
      denominator: clock?.meters?.[0]?.denominator ?? clock?.meter?.denominator ?? 4,
    }),
  );
  // The same bytes are not written twice: a new file in this folder restarts
  // the extension, and it would export for ever.
  if (existsSync(path) && readFileSync(path).equals(bytes)) console.log(`${path} is already up to date`);
  else {
    writeFileSync(path, bytes);
    console.log(`Wrote ${parts.length} tracks to ${path} at ${tempos[0].bpm} BPM`);
  }
  ms.close();
  process.exit(0);
}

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
