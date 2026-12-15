// A small Standard MIDI File reader and writer. Formats 0 and 1; notes, the
// tempo and the time signature; times in quarter notes. No API code here.
// SPDX-License-Identifier: MIT

function readVarLen(buf, pos) {
  let value = 0;
  for (let i = 0; i < 4; i++) {
    const b = buf[pos.at++];
    value = (value << 7) | (b & 0x7f);
    if (!(b & 0x80)) return value;
  }
  throw new Error('bad variable-length number');
}

/**
 * Parses a MIDI file. Returns { format, ppq, tracks: [{ name, channel, notes }] }
 * with note start and length in quarters and velocity 0 to 1. A format 0 file's
 * single track is split by channel. `tempos` ([{ at, bpm }]) and `numerator`,
 * `denominator` are there when the file sets them; a track without notes
 * (a tempo track) is not a part.
 */
export function parseMidi(bytes) {
  const buf = bytes instanceof Uint8Array ? bytes : new Uint8Array(bytes);
  const view = new DataView(buf.buffer, buf.byteOffset, buf.byteLength);
  const text = (at, n) => String.fromCharCode(...buf.subarray(at, at + n));
  if (text(0, 4) !== 'MThd') throw new Error('not a MIDI file (no MThd header)');
  const headerLength = view.getUint32(4);
  const format = view.getUint16(8);
  const division = view.getUint16(12);
  if (division & 0x8000) throw new Error('SMPTE time division is not supported');
  const ppq = division;
  let at = 8 + headerLength;
  const raw = [];
  while (at + 8 <= buf.length) {
    const id = text(at, 4);
    const len = view.getUint32(at + 4);
    if (id === 'MTrk') raw.push(buf.subarray(at + 8, at + 8 + len));
    at += 8 + len;
  }
  const tracks = [];
  const tempos = [];
  let meter;
  for (const data of raw) {
    const pos = { at: 0 };
    let tick = 0;
    let status = 0;
    let name = '';
    const open = new Map();
    const byChannel = new Map();
    while (pos.at < data.length) {
      tick += readVarLen(data, pos);
      let b = data[pos.at];
      if (b & 0x80) {
        status = b;
        pos.at++;
      }
      if (status === 0xff) {
        const type = data[pos.at++];
        const len = readVarLen(data, pos);
        if (type === 0x03 && !name) name = new TextDecoder().decode(data.subarray(pos.at, pos.at + len));
        if (type === 0x51 && len === 3) {
          const micros = (data[pos.at] << 16) | (data[pos.at + 1] << 8) | data[pos.at + 2];
          if (micros > 0) tempos.push({ at: tick / ppq, bpm: Math.round(60000000000 / micros) / 1000 });
        }
        if (type === 0x58 && len >= 2 && !meter) meter = { numerator: data[pos.at], denominator: 2 ** data[pos.at + 1] };
        pos.at += len;
        if (type === 0x2f) break;
        continue;
      }
      if (status === 0xf0 || status === 0xf7) {
        pos.at += readVarLen(data, pos);
        continue;
      }
      const kind = status & 0xf0;
      const channel = status & 0x0f;
      const d1 = data[pos.at++];
      const d2 = kind === 0xc0 || kind === 0xd0 ? 0 : data[pos.at++];
      const key = channel * 128 + d1;
      if (kind === 0x90 && d2 > 0) {
        if (!open.has(key)) open.set(key, []);
        open.get(key).push({ tick, velocity: d2 });
      } else if (kind === 0x80 || (kind === 0x90 && d2 === 0)) {
        const started = open.get(key)?.shift();
        if (!started) continue;
        if (!byChannel.has(channel)) byChannel.set(channel, []);
        byChannel.get(channel).push({
          start: started.tick / ppq,
          length: Math.max(1 / ppq, (tick - started.tick) / ppq),
          pitch: d1,
          velocity: Math.round((started.velocity / 127) * 1000) / 1000,
        });
      }
    }
    for (const [channel, notes] of [...byChannel].sort((a, b) => a[0] - b[0])) {
      notes.sort((a, b) => a.start - b.start || a.pitch - b.pitch);
      const label = name || `Channel ${channel + 1}`;
      tracks.push({ name: byChannel.size > 1 && name ? `${name} ch${channel + 1}` : label, channel, notes });
    }
  }
  tempos.sort((a, b) => a.at - b.at);
  return { format, ppq, tracks, ...(tempos.length ? { tempos } : {}), ...(meter ?? {}) };
}

/**
 * Writes a format 1 MIDI file: tracks = [{ name, channel, notes }] in quarters.
 * With `song` ({ name?, tempos?: [{ at, bpm }], numerator?, denominator? }) the
 * file starts with a tempo track, the way other programs expect it.
 */
export function writeMidi(tracks, ppq = 480, song = null) {
  const varLen = (n) => {
    const out = [n & 0x7f];
    while ((n >>= 7)) out.unshift((n & 0x7f) | 0x80);
    return out;
  };
  const u32 = (n) => [(n >>> 24) & 255, (n >>> 16) & 255, (n >>> 8) & 255, n & 255];
  const count = tracks.length + (song ? 1 : 0);
  const chunks = [[...Buffer.from('MThd'), ...u32(6), 0, 1, (count >> 8) & 255, count & 255, (ppq >> 8) & 255, ppq & 255]];
  if (song) {
    const nameBytes = [...Buffer.from(song.name ?? '')];
    const body = nameBytes.length ? [0, 0xff, 0x03, ...varLen(nameBytes.length), ...nameBytes] : [];
    const power = Math.max(0, Math.round(Math.log2(song.denominator ?? 4)));
    body.push(0, 0xff, 0x58, 4, song.numerator ?? 4, power, 24, 8);
    let last = 0;
    for (const t of [...(song.tempos ?? [])].sort((a, b) => a.at - b.at)) {
      const tick = Math.max(last, Math.round(t.at * ppq));
      const micros = Math.min(0xffffff, Math.max(1, Math.round(60000000 / t.bpm)));
      body.push(...varLen(tick - last), 0xff, 0x51, 3, (micros >> 16) & 255, (micros >> 8) & 255, micros & 255);
      last = tick;
    }
    body.push(0, 0xff, 0x2f, 0);
    chunks.push([...Buffer.from('MTrk'), ...u32(body.length), ...body]);
  }
  for (const t of tracks) {
    const events = [];
    for (const n of t.notes) {
      const v = Math.max(1, Math.round((n.velocity ?? 0.8) * 127));
      events.push({ tick: Math.round(n.start * ppq), bytes: [0x90 | t.channel, n.pitch, v] });
      events.push({ tick: Math.round((n.start + n.length) * ppq), bytes: [0x80 | t.channel, n.pitch, 0] });
    }
    events.sort((a, b) => a.tick - b.tick || (a.bytes[0] & 0xf0) - (b.bytes[0] & 0xf0));
    const nameBytes = [...Buffer.from(t.name)];
    const body = [0, 0xff, 0x03, ...varLen(nameBytes.length), ...nameBytes];
    let last = 0;
    for (const e of events) {
      body.push(...varLen(e.tick - last), ...e.bytes);
      last = e.tick;
    }
    body.push(0, 0xff, 0x2f, 0);
    chunks.push([...Buffer.from('MTrk'), ...u32(body.length), ...body]);
  }
  return Uint8Array.from(chunks.flat());
}

/** The notes of a clip as they are heard, in quarters of the song: looped content unrolled, cut at the clip's end. */
export function heardNotes(c) {
  const from = c.offset ?? 0;
  const out = [];
  const loop = c.loop > 0 ? c.loop : 0;
  for (const n of c.notes ?? []) {
    if (loop && n.start >= loop) continue;
    for (let at = n.start - from; at < c.length; at += loop || Infinity) {
      if (at < 0) continue;
      const length = Math.min(n.length, c.length - at);
      if (length > 0) out.push({ start: c.start + at, length, pitch: n.pitch, velocity: n.velocity });
    }
  }
  return out;
}
