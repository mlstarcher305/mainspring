// Reads and writes .dawproject files (https://github.com/bitwig/dawproject):
// a zip holding project.xml, metadata.xml and the audio files.
//
// The song model both directions use:
//   { title, bpm, numerator, denominator,
//     tracks: [{ name, kind: 'midi' | 'audio', gain, pan, muted,
//                clips: [{ start, length, name, notes }           (midi)
//                        { start, length, name, file, seconds }]  (audio) }],
//     files: Map of path inside the zip -> Buffer }
// Times are in quarters, gain is linear (1 = unchanged), pan is -1 to 1.
// SPDX-License-Identifier: MIT
import { readZip, writeZip } from './zip.js';
import { parseXml, writeXml, el, child, children } from './xml.js';

const num = (v, fallback = 0) => {
  const n = Number(v);
  return Number.isFinite(n) ? n : fallback;
};
const round = (v) => Math.round(v * 1e6) / 1e6;

function gainOf(volume) {
  if (!volume) return 1;
  const v = num(volume.attrs.value, 1);
  const unit = volume.attrs.unit ?? 'linear';
  if (unit === 'decibel') return Math.pow(10, v / 20);
  return Math.max(0, v); // linear, and normalized is read the same way
}

function panOf(pan) {
  if (!pan) return 0;
  const v = num(pan.attrs.value, 0.5);
  const unit = pan.attrs.unit ?? 'normalized';
  const p = unit === 'normalized' ? v * 2 - 1 : v;
  return Math.max(-1, Math.min(1, p));
}

/** Parses the bytes of a .dawproject file into the song model. */
export function parseDawproject(bytes) {
  const files = readZip(bytes);
  const xml = files.get('project.xml');
  if (!xml) throw new Error('not a DAWproject file: there is no project.xml inside');
  const project = parseXml(xml.toString('utf8'));
  if (project.name !== 'Project') throw new Error('not a DAWproject file: project.xml does not start with <Project>');

  const transport = child(project, 'Transport');
  const bpm = num(child(transport, 'Tempo')?.attrs.value, 120) || 120;
  const signature = child(transport, 'TimeSignature');
  const song = {
    title: '',
    application: child(project, 'Application')?.attrs.name ?? '',
    bpm,
    numerator: Math.round(num(signature?.attrs.numerator, 4)) || 4,
    denominator: Math.round(num(signature?.attrs.denominator, 4)) || 4,
    tracks: [],
    files,
    skipped: [],
  };
  const meta = files.get('metadata.xml');
  if (meta) {
    try {
      song.title = child(parseXml(meta.toString('utf8')), 'Title')?.text.trim() ?? '';
    } catch {
      // A broken metadata.xml only costs the title.
    }
  }

  // Tracks, in order, with tracks inside group tracks listed after their group.
  const byId = new Map();
  const walk = (node) => {
    for (const t of children(node, 'Track')) {
      const channel = child(t, 'Channel');
      const content = (t.attrs.contentType ?? '').split(/\s+/);
      const kind = content.includes('notes') ? 'midi' : content.includes('audio') ? 'audio' : null;
      if (kind && channel?.attrs.role !== 'master') {
        const track = {
          name: t.attrs.name || `Track ${song.tracks.length + 1}`,
          kind,
          gain: round(gainOf(child(channel, 'Volume'))),
          pan: round(panOf(child(channel, 'Pan'))),
          muted: child(channel, 'Mute')?.attrs.value === 'true',
          clips: [],
        };
        song.tracks.push(track);
        if (t.attrs.id) byId.set(t.attrs.id, track);
      }
      walk(t);
    }
  };
  walk(child(project, 'Structure'));

  const toQuarters = (value, unit) => (unit === 'seconds' ? (value * bpm) / 60 : value);

  // Notes of a clip's content, as quarters from the start of the content.
  const notesIn = (node, unit, shift, out) => {
    for (const c of node.children) {
      if (c.name === 'Notes') {
        for (const n of children(c, 'Note')) {
          out.push({
            start: toQuarters(num(n.attrs.time), unit) + shift,
            length: toQuarters(num(n.attrs.duration, 0.25), unit),
            pitch: Math.max(0, Math.min(127, Math.round(num(n.attrs.key, 60)))),
            velocity: Math.max(0, Math.min(1, num(n.attrs.vel, 0.8))),
          });
        }
      } else if (c.name === 'Clips' || c.name === 'Lanes') {
        const inner = c.attrs.timeUnit ?? unit;
        for (const k of children(c, 'Clip')) {
          notesIn(k, k.attrs.contentTimeUnit ?? inner, shift + toQuarters(num(k.attrs.time), inner) - toQuarters(num(k.attrs.playStart), k.attrs.contentTimeUnit ?? inner), out);
        }
        if (c.name === 'Lanes') notesIn(c, inner, shift, out);
      }
    }
  };
  const audioIn = (node) => {
    for (const c of node.children) {
      if (c.name === 'Audio') return c;
      const found = audioIn(c);
      if (found) return found;
    }
    return null;
  };

  const lanes = (node, unit, track) => {
    for (const c of node.children) {
      if (c.name === 'Lanes') {
        lanes(c, c.attrs.timeUnit ?? unit, byId.get(c.attrs.track) ?? track);
      } else if (c.name === 'Clips') {
        const target = byId.get(c.attrs.track) ?? track;
        const u = c.attrs.timeUnit ?? unit;
        if (!target) continue;
        for (const k of children(c, 'Clip')) {
          const start = toQuarters(num(k.attrs.time), u);
          const length = toQuarters(num(k.attrs.duration), u);
          if (!(length > 0) || start < 0) continue;
          const content = k.attrs.contentTimeUnit ?? u;
          const playStart = toQuarters(num(k.attrs.playStart), content);
          const name = k.attrs.name ?? '';
          if (target.kind === 'midi') {
            const all = [];
            notesIn(k, content, -playStart, all);
            const notes = all
              .filter((n) => n.start >= 0 && n.start < length && n.length > 0)
              .map((n) => ({ start: round(n.start), length: round(Math.min(n.length, length - n.start)), pitch: n.pitch, velocity: round(n.velocity) }))
              .sort((a, b) => a.start - b.start || a.pitch - b.pitch);
            target.clips.push({ start: round(start), length: round(length), name, notes });
          } else {
            const audio = audioIn(k);
            const path = audio ? child(audio, 'File')?.attrs.path : undefined;
            if (!path) {
              song.skipped.push(`a clip on "${target.name}" at quarter ${round(start)} has no audio file`);
              continue;
            }
            if (child(audio, 'File')?.attrs.external === 'true' || !files.has(path)) {
              song.skipped.push(`"${path}" on "${target.name}" is not inside the file`);
              continue;
            }
            target.clips.push({ start: round(start), length: round(length), name, file: path, seconds: num(audio.attrs.duration), playStart: round(playStart) });
          }
        }
      }
    }
  };
  const arrangement = child(project, 'Arrangement');
  if (arrangement) lanes(arrangement, 'beats', null);
  return song;
}

/** What a WAV file holds: { sampleRate, channels, seconds }, or null when it is not a WAV. */
export function wavInfo(bytes) {
  if (bytes.length < 12 || bytes.toString('latin1', 0, 4) !== 'RIFF' || bytes.toString('latin1', 8, 12) !== 'WAVE') return null;
  let at = 12;
  let format = null;
  while (at + 8 <= bytes.length) {
    const id = bytes.toString('latin1', at, at + 4);
    const size = bytes.readUInt32LE(at + 4);
    if (id === 'fmt ' && at + 24 <= bytes.length) {
      format = { channels: bytes.readUInt16LE(at + 10), sampleRate: bytes.readUInt32LE(at + 12), blockAlign: bytes.readUInt16LE(at + 20) };
    } else if (id === 'data' && format && format.blockAlign > 0 && format.sampleRate > 0) {
      const frames = Math.floor(Math.min(size, bytes.length - at - 8) / format.blockAlign);
      return { sampleRate: format.sampleRate, channels: format.channels, seconds: frames / format.sampleRate };
    }
    at += 8 + size + (size & 1);
  }
  return null;
}

/** Writes the song model as the bytes of a .dawproject file. */
export function buildDawproject(song) {
  let next = 0;
  const id = () => `id${next++}`;
  const param = (name, value, min, max, unit) => el(name, { value: round(value), min, max, unit, id: id(), name });
  const masterChannel = id();
  const tracks = song.tracks.map((t) => ({ ...t, id: id() }));
  const structure = el('Structure', {}, [
    ...tracks.map((t) =>
      el('Track', { contentType: t.kind === 'midi' ? 'notes' : 'audio', loaded: 'true', id: t.id, name: t.name }, [
        el('Channel', { audioChannels: 2, destination: masterChannel, role: 'regular', solo: 'false', id: id() }, [
          el('Mute', { value: t.muted ? 'true' : 'false', id: id(), name: 'Mute' }),
          param('Pan', ((t.pan ?? 0) + 1) / 2, 0, 1, 'normalized'),
          param('Volume', t.gain ?? 1, 0, 2, 'linear'),
        ]),
      ]),
    ),
    el('Track', { contentType: 'audio notes', loaded: 'true', id: id(), name: 'Master' }, [
      el('Channel', { audioChannels: 2, role: 'master', solo: 'false', id: masterChannel }, [
        el('Mute', { value: 'false', id: id(), name: 'Mute' }),
        param('Pan', 0.5, 0, 1, 'normalized'),
        param('Volume', 1, 0, 2, 'linear'),
      ]),
    ]),
  ]);

  const used = new Map(); // path inside the zip -> Buffer
  const lanes = el('Lanes', { timeUnit: 'beats', id: id() }, tracks.map((t) =>
    el('Lanes', { track: t.id, id: id() }, [
      el('Clips', { id: id() }, t.clips.map((c) => {
        const attrs = { time: round(c.start), duration: round(c.length), playStart: 0, ...(c.name ? { name: c.name } : {}) };
        if (t.kind === 'midi') {
          return el('Clip', attrs, [
            el('Notes', { id: id() }, (c.notes ?? []).map((n) =>
              el('Note', { time: round(n.start), duration: round(n.length), channel: 0, key: n.pitch, vel: round(n.velocity ?? 0.8), rel: round(n.velocity ?? 0.8) }))),
          ]);
        }
        const info = wavInfo(c.data) ?? { sampleRate: 48000, channels: 2, seconds: 0 };
        used.set(c.file, c.data);
        return el('Clip', { ...attrs, contentTimeUnit: 'seconds' }, [
          el('Audio', { algorithm: 'raw', channels: info.channels, duration: round(info.seconds), sampleRate: info.sampleRate, id: id() }, [
            el('File', { path: c.file }),
          ]),
        ]);
      })),
    ]),
  ));

  const project = el('Project', { version: '1.0' }, [
    el('Application', { name: 'Signalbox', version: song.version ?? '0' }),
    el('Transport', {}, [
      el('Tempo', { max: 666, min: 20, unit: 'bpm', value: round(song.bpm ?? 120), id: id(), name: 'Tempo' }),
      el('TimeSignature', { denominator: song.denominator ?? 4, numerator: song.numerator ?? 4, id: id() }),
    ]),
    structure,
    el('Arrangement', { id: id() }, [lanes]),
    el('Scenes'),
  ]);
  const title = el('Title');
  title.text = song.title ?? '';
  const header = '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n';
  const entries = [{ name: 'project.xml', data: header + writeXml(project) }];
  entries.push({ name: 'metadata.xml', data: header + writeXml(el('MetaData', {}, [title])) });
  for (const [name, data] of used) entries.push({ name, data, store: true });
  return writeZip(entries);
}
