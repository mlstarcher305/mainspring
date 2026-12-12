// The setlist itself: a list of songs and which one is up. Shared by the
// process (main.js) and the panel; no imports, so both can load it.
// SPDX-License-Identifier: MIT

export const TOPIC = 'org.signalbox.setlist';

export function emptySetlist() {
  return { name: 'Setlist', songs: [], current: -1 };
}

export const THEN = ['wait', 'next', 'play'];

/** Cleans one song: its path and title, and what was set for the show (all optional). */
export function cleanSong(x) {
  const song = { path: x.path, title: String(x.title || titleFromPath(x.path)) };
  if (typeof x.notes === 'string' && x.notes.trim()) song.notes = x.notes.slice(0, 2000);
  if (THEN.includes(x.then) && x.then !== 'wait') song.then = x.then;
  if (Number.isFinite(x.length) && x.length > 0) song.length = Math.round(x.length * 10) / 10;
  if (x.skip === true) song.skip = true;
  return song;
}

/** Cleans a setlist read from disk or sent by a panel. */
export function normalise(s) {
  const songs = Array.isArray(s?.songs) ? s.songs.filter((x) => x && typeof x.path === 'string' && x.path).map(cleanSong) : [];
  let current = Number.isInteger(s?.current) ? s.current : -1;
  if (current >= songs.length) current = songs.length - 1;
  return { name: String(s?.name || 'Setlist'), songs, current };
}

/** Changes a song's show settings: title, notes, then, length (seconds, 0 for none), skip. */
export function edit(s, index, changes) {
  if (!s.songs[index]) return s;
  const merged = { ...s.songs[index] };
  for (const key of ['title', 'notes', 'then', 'length', 'skip']) if (key in changes) merged[key] = changes[key];
  if (!String(merged.title ?? '').trim()) merged.title = s.songs[index].title;
  return { ...s, songs: s.songs.map((song, i) => (i === index ? cleanSong(merged) : song)) };
}

/** "3:45", "225" or "3m45" as seconds; null when it is not a length; 0 for empty (no length). */
export function parseLength(text) {
  const t = String(text ?? '').trim();
  if (!t) return 0;
  const m = t.match(/^(\d+)\s*[:m]\s*(\d{1,2}(?:\.\d+)?)?s?$/);
  if (m) return Number(m[1]) * 60 + Number(m[2] ?? 0);
  return /^\d+(\.\d+)?s?$/.test(t) ? parseFloat(t) : null;
}

/** Seconds as m:ss. */
export function formatLength(seconds) {
  const s = Math.max(0, Math.round(seconds || 0));
  return `${Math.floor(s / 60)}:${String(s % 60).padStart(2, '0')}`;
}

/** How long the songs still to come add up to (skipped ones left out); `unknown` counts songs with no length. */
export function timeLeft(s, fromIndex = 0) {
  let seconds = 0, unknown = 0;
  s.songs.forEach((song, i) => {
    if (i < fromIndex || song.skip) return;
    if (song.length) seconds += song.length;
    else unknown++;
  });
  return { seconds, unknown };
}

export function titleFromPath(path) {
  const base = path.replace(/[\\/]+$/, '').replace(/[\\/]project\.json$/i, '').split(/[\\/]/).pop() ?? path;
  return base.replace(/\.(signalbox|mainspring)$/i, '') || path;
}

/** The next song to play after current (skipped songs passed over), or -1 at the end. */
export function nextIndex(s) {
  for (let i = s.current + 1; i < s.songs.length; ++i) if (!s.songs[i].skip) return i;
  return -1;
}

/** The song before current that is not skipped, or -1 at the start. */
export function prevIndex(s) {
  for (let i = s.current - 1; i >= 0; --i) if (!s.songs[i].skip) return i;
  return -1;
}

export function add(s, path, title) {
  return { ...s, songs: [...s.songs, { path, title: title || titleFromPath(path) }] };
}

export function remove(s, index) {
  if (index < 0 || index >= s.songs.length) return s;
  const songs = s.songs.filter((_, i) => i !== index);
  let current = s.current;
  if (index < current) current--;
  else if (index === current) current = -1;
  return { ...s, songs, current };
}

export function move(s, from, to) {
  if (from < 0 || from >= s.songs.length || to < 0 || to >= s.songs.length || from === to) return s;
  const songs = [...s.songs];
  const [song] = songs.splice(from, 1);
  songs.splice(to, 0, song);
  let current = s.current;
  if (current === from) current = to;
  else if (from < current && to >= current) current--;
  else if (from > current && to <= current) current++;
  return { ...s, songs, current };
}
