// Signalbox control surface: what the page shows, read from the public API.
// Kept apart from the page so it can be tested without a browser.
// SPDX-License-Identifier: MIT

export const MIN_DB = -60;
export const MAX_DB = 12;

/** A strip's gain (1 = unity) as decibels; silence is MIN_DB. */
export function gainToDb(gain) {
  if (!(gain > 0.001)) return MIN_DB;
  return Math.max(MIN_DB, Math.min(MAX_DB, 20 * Math.log10(gain)));
}

/** Decibels as a gain; MIN_DB and below is silence. */
export function dbToGain(db) {
  if (!(db > MIN_DB)) return 0;
  return Math.pow(10, Math.min(MAX_DB, db) / 20);
}

/** "-6.0", "+1.5", "-inf". */
export function formatDb(db) {
  if (!(db > MIN_DB)) return '-inf';
  const r = Math.round(db * 10) / 10;
  return (r > 0 ? '+' : '') + r.toFixed(1);
}

/** What someone typed in a level field as decibels, or null when it is not a level. */
export function parseDb(text) {
  const t = String(text).trim().toLowerCase().replace(/db$/, '').trim();
  if (t === '-inf' || t === 'off' || t === '-∞') return MIN_DB;
  if (t === '' || Number.isNaN(Number(t))) return null;
  return Math.max(MIN_DB, Math.min(MAX_DB, Number(t)));
}

/** How full a meter is (0 to 1) for a peak in dBFS: -60 is empty, +6 is full. */
export function meterFill(peakDb) {
  return Math.max(0, Math.min(1, (peakDb + 60) / 66));
}

/** Seconds as m:ss.t */
export function formatTime(seconds) {
  const s = Math.max(0, seconds || 0);
  const m = Math.floor(s / 60);
  const rest = s - m * 60;
  return `${m}:${rest < 10 ? '0' : ''}${rest.toFixed(1)}`;
}

/** The loopers on a track: one entry per slot that holds the built-in Looper. */
export function loopersOn(track) {
  return (track.slots ?? [])
    .filter((s) => s.kind === 'builtin' && s.name === 'looper')
    .map((s) => ({ strip: track.id, stripName: track.name || track.id, slot: s.index }));
}

/** The tuners on a track: one entry per slot that holds the built-in Tuner. */
export function tunersOn(track) {
  return (track.slots ?? [])
    .filter((s) => s.kind === 'builtin' && s.name === 'tuner')
    .map((s) => ({ strip: track.id, stripName: track.name || track.id, slot: s.index }));
}

/** What a device shows now (mixer.readouts), by readout id. */
export async function readReadouts(ms, device) {
  const { readouts } = await ms.mixer.readouts({ strip: device.strip, slot: device.slot });
  return Object.fromEntries(readouts.map((r) => [r.id, r]));
}

/** Where the cents needle sits across its bar, 0 (50 flat) to 1 (50 sharp). */
export function centsPlace(cents) {
  return Math.max(0, Math.min(1, ((Number.isFinite(cents) ? cents : 0) + 50) / 100));
}

/** Within this many cents counts as in tune on the surface. */
export const IN_TUNE_CENTS = 5;

/** Turns a looper's Reverse (`which` "reverse") or Half speed (`which` "half") on or off, and notes it on the looper. */
export async function setLooperPlayback(ms, looper, which, on) {
  await ms.mixer.setParameter({ strip: looper.strip, slot: looper.slot, id: which === 'reverse' ? 'direction' : 'speed', value: on ? 1 : 0 });
  looper[which] = on;
}

/**
 * Waits until the engine has run `count` more audio blocks (two seconds at most; not at all when
 * no audio runs). A device only sees the latest value of a control at each block, so two changes
 * sent one after the other can reach it as one.
 */
export async function audioBlocks(ms, count) {
  const blocks = async () => (await ms.performance.get()).blocks ?? 0;
  const from = await blocks();
  if (!(from > 0)) return;
  for (let i = 0; i < 100 && (await blocks()) < from + count; ++i) await new Promise((r) => setTimeout(r, 20));
}

/**
 * Takes a looper's last dub out, or puts it back. `dub` is the looper's "dub" readout value
 * (1 can undo, 2 undone). The control acts on a change (to 1 undoes, to 0 redoes), so it is
 * moved to the other side first when it already sits where it has to end up.
 */
export async function undoLastDub(ms, looper, dub) {
  const set = (value) => ms.mixer.setParameter({ strip: looper.strip, slot: looper.slot, id: 'undo', value });
  if (dub === 1) {
    const { parameters } = await ms.mixer.parameters({ strip: looper.strip, slot: looper.slot });
    if (Math.round(parameters.find((p) => p.id === 'undo')?.value ?? 0) === 1) {
      await set(0);
      await audioBlocks(ms, 2);
    }
    await set(1);
  } else if (dub === 2) {
    await set(0);
  }
}

/**
 * The key and chords at a quarter of a clock (as clocks.list gives it): the key in force, the chord
 * playing, the chord after it and how many quarters away that is. Empty strings where there is none.
 */
export function harmonyAt(clock, quarter) {
  let key = clock.key?.name ?? '';
  for (const k of clock.keyChanges ?? []) if (k.at <= quarter + 1e-9) key = k.name ?? '';
  let now = null, next = null;
  for (const c of clock.chords ?? []) {
    if (c.at <= quarter + 1e-9) now = c;
    else { next = c; break; }
  }
  return { key, chord: now && now.type !== 'none' ? now.name : '', next: next ? next.name : '', nextIn: next ? next.at - quarter : 0 };
}

/** Everything the surface shows, in one read. */
export async function readSurface(ms) {
  const [{ tracks }, mixer, transport, { clocks }, cueList] = await Promise.all([
    ms.tracks.list(), ms.mixer.get(), ms.transport.get(), ms.clocks.list(), ms.cues.list(),
  ]);
  const full = await Promise.all(tracks.map((t) => ms.tracks.get({ track: t.id })));
  const strips = [
    ...tracks.map((t) => ({ id: t.id, name: t.name || t.id, type: 'track', db: gainToDb(t.gain), muted: t.muted, solo: t.solo })),
    ...(mixer.groups ?? []).map((g) => ({ id: g.id, name: g.name || g.id, type: 'group', db: gainToDb(g.gain), muted: g.muted, solo: false })),
  ];
  const loopers = [];
  for (const l of full.flatMap(loopersOn)) {
    const { parameters } = await ms.mixer.parameters({ strip: l.strip, slot: l.slot });
    const mode = parameters.find((p) => p.id === 'mode');
    const on = (id) => Math.round(parameters.find((p) => p.id === id)?.value ?? 0) === 1;
    loopers.push({ ...l, mode: mode ? Math.round(mode.value) : 0, modes: mode?.choices ?? ['Stop', 'Rec', 'Play', 'Dub'],
                   reverse: on('direction'), half: on('speed') });
  }
  const tuners = [];
  for (const t of full.flatMap(tunersOn)) {
    const { parameters } = await ms.mixer.parameters({ strip: t.strip, slot: t.slot });
    tuners.push({ ...t, muted: (parameters.find((p) => p.id === 'mute')?.value ?? 0) >= 0.5 });
  }
  return { strips, loopers, tuners, transport, clocks, cues: cueList.cues, cueState: cueList.state };
}

/** Sets a strip's level in decibels. */
export function setLevel(ms, strip, db) {
  const gain = dbToGain(db);
  return strip.type === 'group' ? ms.mixer.updateGroup({ group: strip.id, gain }) : ms.tracks.update({ track: strip.id, gain });
}

export function setMuted(ms, strip, muted) {
  return strip.type === 'group' ? ms.mixer.updateGroup({ group: strip.id, muted }) : ms.tracks.update({ track: strip.id, muted });
}

/** Sends one value at a time per key; while a send is out, only the newest waiting value is kept. */
export function latestOnly(send) {
  const waiting = new Map();
  const busy = new Set();
  return async function push(key, value) {
    waiting.set(key, value);
    if (busy.has(key)) return;
    busy.add(key);
    try {
      while (waiting.has(key)) {
        const v = waiting.get(key);
        waiting.delete(key);
        await send(key, v);
      }
    } finally {
      busy.delete(key);
    }
  };
}
