// The logic of Library sync, apart from Signalbox and the network: which key
// a file gets in the bucket, what the manifest holds, and what one round of
// syncing has to do. Tested on its own in library-sync.test.mjs.
// SPDX-License-Identifier: MIT

const slashes = (p) => p.replaceAll('\\', '/');

/**
 * The bucket key of a file. Files under the home folder are stored relative
 * to it ("files/~/Splice/sounds/kick.wav"), so the same library lands in the
 * same place under another user name; anything else keeps its whole path.
 */
export function keyFor(path, home, prefix = '') {
  const p = slashes(path), h = slashes(home).replace(/\/$/, '');
  if (h && p.startsWith(h + '/')) return `${prefix}files/~/${p.slice(h.length + 1)}`;
  return `${prefix}files/abs/${p.replace(/^\//, '').replace(/^([A-Za-z]):/, '$1')}`;
}

/** Where a key's file belongs on this computer, or null when it is not one of ours. */
export function pathFor(key, home, prefix = '') {
  if (!key.startsWith(prefix + 'files/')) return null;
  const rest = key.slice(prefix.length + 'files/'.length);
  if (rest.split('/').includes('..')) return null;
  if (rest.startsWith('~/')) return `${slashes(home).replace(/\/$/, '')}/${rest.slice(2)}`;
  if (rest.startsWith('abs/')) return '/' + rest.slice(4);
  return null;
}

/** What the manifest keeps about a sample (from samples.search's reply). */
export function entryFor(sample) {
  const user = {};
  if (sample.favorite) user.favorite = true;
  if (sample.tags?.length) user.tags = sample.tags;
  const collections = (sample.collections ?? []).filter((c) => c !== sample.pack);
  if (collections.length) user.collections = collections;
  if (sample.bpmFrom === 'user') user.bpm = sample.bpm;
  if (sample.keyFrom === 'user') user.key = sample.key;
  const e = {
    bytes: sample.bytes ?? 0, seconds: sample.seconds, sampleRate: sample.sampleRate, channels: sample.channels,
    type: sample.type, category: sample.category, peak: sample.peak, loudness: sample.loudness, overview: sample.overview,
  };
  if (sample.bpm) e.bpm = sample.bpm;
  if (sample.key) e.key = sample.key;
  if (Object.keys(user).length) e.user = user;
  return e;
}

/** The away sample samples.addRemote wants, from a manifest entry. */
export function remoteFor(path, e) {
  const r = { path, bytes: e.bytes ?? 0, seconds: e.seconds ?? 0, sampleRate: e.sampleRate ?? 0, channels: e.channels ?? 0, type: e.type === 'loop' ? 'loop' : 'one-shot', category: e.category ?? '' };
  if (e.bpm) r.bpm = e.bpm;
  if (e.key) r.key = e.key;
  if (typeof e.peak === 'number') r.peak = e.peak;
  if (typeof e.loudness === 'number') r.loudness = e.loudness;
  if (Array.isArray(e.overview)) r.overview = e.overview.slice(0, 96);
  return r;
}

const union = (a = [], b = []) => [...new Set([...a, ...b])].sort();
const same = (a, b) => JSON.stringify(a ?? null) === JSON.stringify(b ?? null);

/**
 * Tags, stars and collections from two computers, joined: a star on either
 * is a star, tags and collections add up. Nothing is taken away by a sync,
 * so removing a tag on one computer does not remove it on the other.
 */
export function mergeUser(local = {}, stored = {}) {
  const out = {};
  if (local.favorite || stored.favorite) out.favorite = true;
  const tags = union(local.tags, stored.tags);
  if (tags.length) out.tags = tags;
  const collections = union(local.collections, stored.collections);
  if (collections.length) out.collections = collections;
  const bpm = local.bpm ?? stored.bpm;
  if (bpm) out.bpm = bpm;
  const key = local.key ?? stored.key;
  if (key) out.key = key;
  return out;
}

/**
 * One round, decided: given the samples on this computer (samples.search with
 * where "here", plus each file's size) and the manifest in the bucket, says
 * what to upload, what to list as away, which samples' tags to bring in, and
 * the manifest to store afterwards.
 *   local: [{path, bytes, ...sample}]   manifest: {samples: {key: entry}}
 *   exists(path): is there a file here?
 */
export function plan({ local, manifest, home, prefix = '', exists }) {
  const stored = manifest?.samples ?? {};
  const next = { ...stored };
  const upload = [], away = [], updates = [];
  const here = new Set();
  let changed = false;
  for (const s of local) {
    const key = keyFor(s.path, home, prefix);
    here.add(key);
    const was = stored[key];
    const entry = entryFor(s);
    const user = mergeUser(entry.user, was?.user);
    if (Object.keys(user).length) entry.user = user;
    else delete entry.user;
    if (!was || was.bytes !== entry.bytes) upload.push({ key, path: s.path, bytes: entry.bytes });
    if (!same(user, entryFor(s).user ?? {})) updates.push({ path: s.path, user });
    if (!same(was, entry)) changed = true;
    next[key] = entry;
  }
  for (const [key, e] of Object.entries(stored)) {
    if (here.has(key)) continue;
    const path = pathFor(key, home, prefix);
    if (!path || exists(path)) continue;  // a file a scan has not taken in yet is not away
    away.push({ key, path, entry: e });
  }
  return { upload, away, updates, manifest: { format: 'signalbox-library-sync', version: 1, samples: next }, changed };
}
