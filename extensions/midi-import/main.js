// MIDI files in and out.
// Import (the default): reads a .mid file and adds one MIDI track per part,
// each with one clip holding all its notes, then exits. Tracks already
// imported (same name) are left alone.
// Export: writes the notes of the song as it plays to a .mid file, one part
// per track, with the tempo and meter of a clock.
// Settings in config.json:
//   { "file": "example.mid", "prefix": "", "clock": null, "instruments": true, "export": "", "section": "" }
// "file" is relative to this folder or absolute. "clock" is an existing
// clock's id to put the tracks on (import) or to take the tempo from (export;
// default the first clock). Set "export" to a file name to write instead of
// read, and "section" to a marker's name to write only that section, from
// its first bar. After an import each new track gets an instrument that fits
// its name ("Bass", "Strings"; a part without a name is called after its
// General MIDI sound); set "instruments" to false to leave them as they are.
// Try: node make-example.mjs
// SPDX-License-Identifier: MIT
import { readFileSync, writeFileSync, existsSync } from 'node:fs';
import { basename, extname, resolve } from 'node:path';
import { parseMidi, writeMidi, heardNotes, gmProgram } from './smf.js';

const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const config = { file: 'example.mid', prefix: '', clock: null, instruments: true, export: '', section: '', ...(existsSync('config.json') ? JSON.parse(readFileSync('config.json', 'utf8')) : {}) };

if (config.export) {
  const ms = await connect({ client: 'midi-import' });
  const { clocks } = await ms.clocks.list();
  const listed = clocks.find((c) => c.id === config.clock) ?? clocks[0];
  const clock = listed ? await ms.clocks.get({ clock: listed.id }) : undefined;
  const { tracks } = await ms.tracks.list();
  // One section only: the first whose marker has this name, by its bars on the clock.
  let from = 0;
  let to = Infinity;
  if (config.section) {
    const wanted = String(config.section).trim().toLowerCase();
    const { sections } = clock ? await ms.markers.outline({ clock: clock.id }) : { sections: [] };
    const section = sections.find((x) => x.marker && x.name.trim().toLowerCase() === wanted);
    if (!section) {
      console.error(`No section is called "${config.section}". The sections are: ${sections.filter((x) => x.marker).map((x) => x.name).join(', ') || 'none (add markers)'}.`);
      ms.close();
      process.exit(0);
    }
    if ((clock.meters?.length ?? 0) > 1) {
      console.error('The clock changes meter, and a section export counts bars of one meter. Export the whole song instead.');
      ms.close();
      process.exit(0);
    }
    const meter = clock.meters?.[0] ?? clock.meter ?? { numerator: 4, denominator: 4 };
    const bar = (meter.numerator * 4) / meter.denominator;
    from = (section.bar - 1) * bar;
    to = from + section.bars * bar;
  }
  const parts = [];
  let next = 0;
  for (const entry of tracks) {
    const t = await ms.tracks.get({ track: entry.id });
    const notes = (t.clips ?? [])
      .filter((c) => c.type === 'midi' && !c.muted)
      .flatMap(heardNotes)
      .filter((n) => n.start >= from - 1e-9 && n.start < to - 1e-9)
      .map((n) => ({ ...n, start: n.start - from, length: Math.min(n.length, to - n.start) }));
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
    // The General MIDI sound nearest the track's instrument, else its name, so another program opens the file with fitting sounds.
    const program = drums ? undefined : gmProgram(t.slots?.[0]?.loaded) ?? gmProgram(t.name);
    parts.push({ name: t.name, channel, ...(program === undefined ? {} : { program }), notes });
  }
  let tempos = clock?.tempos?.length ? clock.tempos.map((t) => ({ at: t.at, bpm: t.bpm })) : [{ at: 0, bpm: clock?.bpm ?? 120 }];
  if (config.section) {
    // The tempo in force where the section starts, then the changes inside it.
    const before = tempos.filter((t) => t.at <= from + 1e-9).at(-1) ?? tempos[0];
    tempos = [{ at: 0, bpm: before.bpm }, ...tempos.filter((t) => t.at > from + 1e-9 && t.at < to - 1e-9).map((t) => ({ at: t.at - from, bpm: t.bpm }))];
  }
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
    console.log(`Wrote ${parts.length} tracks${config.section ? ` of ${config.section}` : ''} to ${path} at ${tempos[0].bpm} BPM`);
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
const added = [];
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
  added.push(track.id);
  console.log(`Imported "${name}": ${part.notes.length} notes, ${length / 4} bars`);
}
// Sounds for the new parts, by what they are called. An older Signalbox has no such method: the parts keep the default instrument.
if (added.length && config.instruments !== false) {
  try {
    const { tracks: chosen } = await ms.tracks.instrumentsByName({ tracks: added });
    if (chosen.length) console.log(`Instruments by name: ${chosen.map((t) => t.instrument).join(', ')}`);
  } catch (e) {
    console.log(`The parts keep the default instrument (${e.message})`);
  }
}
console.log(`Done with ${basename(path)} (format ${song.format}, ${song.ppq} ticks per quarter). Tempo in the file is ignored: the track follows its clock.`);
ms.close();
process.exit(0);
