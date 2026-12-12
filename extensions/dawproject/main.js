// DAWproject import and export. A .dawproject file is the open exchange
// format that Bitwig Studio, Studio One and Cubase read and write.
//
// Import (the default): adds a clock with the file's tempo and meter (and
// their changes along the song) and one
// track per notes or audio track in the file, with its clips, volume, pan and
// mute. Tracks already there (same name) are left alone. Then it exits.
// Export: writes the MIDI and audio tracks here to a .dawproject file.
//
// Settings in config.json:
//   { "file": "example.dawproject", "prefix": "", "clock": null, "export": "" }
// "file" is relative to this folder or absolute. "clock" is an existing
// clock's id to put the tracks on (import) or to take tempo and meter from
// (export; default the first clock). Set "export" to a file name to write
// instead of read. Try: node make-example.mjs
// SPDX-License-Identifier: MIT
import { readFileSync, writeFileSync, existsSync, mkdirSync } from 'node:fs';
import { basename, extname, join, resolve } from 'node:path';
import { parseDawproject, buildDawproject } from './dawproject.js';

const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const config = { file: 'example.dawproject', prefix: '', clock: null, export: '', ...(existsSync('config.json') ? JSON.parse(readFileSync('config.json', 'utf8')) : {}) };
const ms = await connect({ client: 'dawproject' });
const finish = () => {
  ms.close();
  process.exit(0);
};

if (config.export) {
  const { clocks } = await ms.clocks.list();
  const listed = clocks.find((c) => c.id === config.clock) ?? clocks[0];
  // clocks.get also has the tempo and meter changes along the clock.
  const clock = listed ? await ms.clocks.get({ clock: listed.id }) : undefined;
  const { tracks } = await ms.tracks.list();
  const song = {
    title: basename(config.export, extname(config.export)),
    bpm: clock?.tempos?.[0]?.bpm ?? clock?.bpm ?? 120,
    numerator: clock?.meters?.[0]?.numerator ?? clock?.meter?.numerator ?? 4,
    denominator: clock?.meters?.[0]?.denominator ?? clock?.meter?.denominator ?? 4,
    tempos: clock?.tempos,
    meters: clock?.meters,
    tracks: [],
  };
  const names = new Map(); // source file -> its path inside the zip
  for (const listed of tracks) {
    if (listed.kind !== 'midi' && listed.kind !== 'audio') {
      console.log(`"${listed.name}" is a ${listed.kind} track; the format has no place for it, so it is left out`);
      continue;
    }
    const t = await ms.tracks.get({ track: listed.id });
    if (clock && t.clock !== clock.id) console.log(`"${t.name}" follows clock ${t.clock}; its clips keep their bar positions, but the file has only the tempo of clock ${clock.id}`);
    const out = { name: t.name, kind: t.kind, gain: t.gain, pan: t.pan, muted: t.muted, clips: [] };
    for (const c of t.clips ?? []) {
      if (c.muted) continue;
      if (c.type === 'midi') {
        const from = c.offset ?? 0;
        const notes = (c.notes ?? []).map((n) => ({ ...n, start: n.start - from })).filter((n) => n.start >= 0 && n.start < c.length);
        out.clips.push({ start: c.start, length: c.length, name: c.name ?? '', notes });
      } else if (c.file && existsSync(c.file) && extname(c.file).toLowerCase() === '.wav') {
        let name = names.get(c.file);
        if (!name) {
          const stem = basename(c.file, extname(c.file));
          name = `audio/${stem}.wav`;
          for (let n = 2; [...names.values()].includes(name); ++n) name = `audio/${stem}-${n}.wav`;
          names.set(c.file, name);
        }
        // Where the clip starts in its audio, in seconds (clips that play at the file's own speed).
        const playStart = !c.followTempo && c.source?.offset > 0 && c.source.sampleRate > 0 ? c.source.offset / c.source.sampleRate : 0;
        out.clips.push({ start: c.start, length: c.length, name: c.name ?? '', file: name, data: readFileSync(c.file), playStart });
      } else {
        console.log(`An audio clip on "${t.name}" is left out: ${c.file ? `${c.file} cannot be read as a WAV file` : 'it has no file yet (save the project first)'}`);
      }
    }
    song.tracks.push(out);
  }
  const path = resolve(config.export);
  const bytes = buildDawproject(song);
  // The same bytes are not written twice: a new file in this folder restarts
  // the extension, and it would export for ever.
  if (existsSync(path) && readFileSync(path).equals(bytes)) console.log(`${path} is already up to date`);
  else {
    writeFileSync(path, bytes);
    console.log(`Wrote ${song.tracks.length} tracks to ${path} at ${song.bpm} BPM`);
  }
  finish();
}

const path = resolve(config.file);
if (!existsSync(path)) {
  console.error(`No DAWproject file at ${path}. Set "file" in config.json.`);
  finish();
}
const song = parseDawproject(readFileSync(path));
const { tracks } = await ms.tracks.list();
const prefix = config.prefix || '';
const wanted = song.tracks.filter((t) => {
  const there = tracks.some((x) => x.name === `${prefix}${t.name}`);
  if (there) console.log(`"${prefix}${t.name}" is already there; skipping`);
  return !there;
});
if (wanted.length === 0) {
  console.log(`Nothing to import from ${basename(path)}.`);
  finish();
}

let clock = config.clock;
if (!clock) {
  const made = await ms.clocks.add({ bpm: Math.max(20, Math.min(999, song.bpm)), numerator: song.numerator, denominator: song.denominator });
  clock = made.id;
  // Tempo and meter changes come along on a clock made for the file; an existing clock keeps its own.
  if (song.tempos) await ms.clocks.setTempoChanges({ clock, tempos: song.tempos.map((t) => ({ at: t.at, bpm: Math.max(20, Math.min(999, t.bpm)), ...(t.ramp ? { ramp: true } : {}) })) });
  if (song.meters) await ms.clocks.setMeterChanges({ clock, meters: song.meters });
}
// Audio is unpacked into a hidden folder here (hidden, so that it does not
// restart the extension); Signalbox copies it into the project when it saves.
const audioDir = join(process.cwd(), '.audio', basename(path, extname(path)));
for (const t of wanted) {
  const name = `${prefix}${t.name}`;
  const track = await ms.tracks.add({ kind: t.kind, name, clock });
  await ms.tracks.update({ track: track.id, gain: Math.min(t.gain, 4), pan: t.pan, muted: t.muted });
  let clips = 0;
  for (const c of t.clips) {
    if (t.kind === 'midi') {
      await ms.clips.addMidi({ track: track.id, start: c.start, length: c.length, notes: c.notes });
      ++clips;
      continue;
    }
    if (extname(c.file).toLowerCase() !== '.wav') {
      console.log(`"${c.file}" on "${name}" is not a WAV file; skipped`);
      continue;
    }
    mkdirSync(audioDir, { recursive: true });
    const file = join(audioDir, basename(c.file)); // the base name only: nothing is written outside the folder
    if (!existsSync(file)) writeFileSync(file, song.files.get(c.file));
    const clip = await ms.clips.addAudio({ track: track.id, file, start: c.start });
    if (c.playStart > 1e-6 && c.playStart < clip.length - 1e-6) {
      // The clip starts part of the way into its audio: cut the front away (the sound stays in place),
      // then put what is left where the clip belongs.
      const end = Math.min(c.start + clip.length, c.start + c.playStart + c.length);
      await ms.clips.trim({ track: track.id, clip: clip.id, start: c.start + c.playStart, end });
      await ms.clips.move({ track: track.id, clip: clip.id, start: c.start });
    } else {
      if (c.playStart > 1e-6) console.log(`A clip on "${name}" starts ${c.playStart} quarters into its audio, past the end of the file; here it starts at the beginning of the audio`);
      if (c.length < clip.length - 1e-6) await ms.clips.setLength({ track: track.id, clip: clip.id, length: c.length });
    }
    ++clips;
  }
  console.log(`Imported "${name}": ${clips} ${clips === 1 ? 'clip' : 'clips'}`);
}
for (const s of song.skipped) console.log(`Skipped: ${s}`);
console.log(`Done with ${basename(path)}${song.application ? ` (written by ${song.application})` : ''}: ${song.bpm} BPM in ${song.numerator}/${song.denominator} on clock ${clock}.`);
finish();
