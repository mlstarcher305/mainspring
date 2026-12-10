// The setlist itself: a list of songs and which one is up. Shared by the
// process (main.js) and the panel; no imports, so both can load it.
// SPDX-License-Identifier: MIT

export const TOPIC = 'org.signalbox.setlist';

export function emptySetlist() {
  return { name: 'Setlist', songs: [], current: -1 };
}

/** Cleans a setlist read from disk or sent by a panel. */
export function normalise(s) {
  const songs = Array.isArray(s?.songs)
    ? s.songs.filter((x) => x && typeof x.path === 'string' && x.path).map((x) => ({ path: x.path, title: String(x.title || titleFromPath(x.path)) }))
    : [];
  let current = Number.isInteger(s?.current) ? s.current : -1;
  if (current >= songs.length) current = songs.length - 1;
  return { name: String(s?.name || 'Setlist'), songs, current };
}

export function titleFromPath(path) {
  const base = path.replace(/[\\/]+$/, '').replace(/[\\/]project\.json$/i, '').split(/[\\/]/).pop() ?? path;
  return base.replace(/\.(signalbox|mainspring)$/i, '') || path;
}

/** The index after current, or -1 at the end. */
export function nextIndex(s) {
  return s.current + 1 < s.songs.length ? s.current + 1 : -1;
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
