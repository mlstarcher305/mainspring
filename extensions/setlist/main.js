// Setlist: the extension's process.
// SPDX-License-Identifier: MIT
//
// Keeps a setlist of projects, opens the song you pick and preloads the one
// after it while you play, so the change between songs is instant. The panel
// talks to this process over the message bus (bus.post, topic
// "org.signalbox.setlist"), so a panel on a phone or tablet works too: only
// this process opens files.
//
// Settings (config.json beside this file, all optional):
//   file: where the setlist is kept (default ~/.signalbox/setlist.json)
//   stopBeforeChange: stop the transport before opening a song (default true)

import { existsSync, mkdirSync, readFileSync, renameSync, writeFileSync } from 'node:fs';
import { homedir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { TOPIC, add, emptySetlist, move, nextIndex, normalise, remove } from './panel/setlist.js';

const here = dirname(fileURLToPath(import.meta.url));
const config = { stopBeforeChange: true, ...(existsSync(join(here, 'config.json')) ? JSON.parse(readFileSync(join(here, 'config.json'), 'utf8')) : {}) };
const file = config.file ? resolve(here, config.file) : join(homedir(), '.signalbox', 'setlist.json');

function load() {
  try {
    return normalise(JSON.parse(readFileSync(file, 'utf8')));
  } catch (e) {
    if (e.code !== 'ENOENT') console.error(`Could not read ${file}: ${e.message}`);
    return emptySetlist();
  }
}

function save() {
  mkdirSync(dirname(file), { recursive: true });
  writeFileSync(file + '.tmp', JSON.stringify(setlist, null, 2));
  renameSync(file + '.tmp', file);
}

let setlist = load();
let show = { safe: false, preload: null };
let playing = false;
let busy = '';      // what is happening now, for the panel
let lastError = '';

const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const sb = await connect({ client: 'setlist' });

async function post() {
  await sb.bus.post({ topic: TOPIC, data: { type: 'state', setlist, show, playing, busy, error: lastError } }).catch(() => {});
}

async function preloadNext() {
  const n = nextIndex(setlist);
  if (n < 0) return;
  try {
    await sb.project.preload({ path: setlist.songs[n].path });
    console.log(`Preloading "${setlist.songs[n].title}"`);
  } catch (e) {
    lastError = `Could not preload "${setlist.songs[n].title}": ${e.message}`;
    console.error(lastError);
  }
}

async function go(index) {
  if (index < 0 || index >= setlist.songs.length) return;
  const song = setlist.songs[index];
  busy = `Opening ${song.title}`;
  lastError = '';
  await post();
  try {
    if (playing && config.stopBeforeChange) await sb.transport.stop();
    const t0 = Date.now();
    const ready = show.preload?.path && samePath(show.preload.path, song.path) && show.preload.ready;
    await sb.project.open({ path: song.path });
    console.log(`Opened "${song.title}" in ${Date.now() - t0} ms${ready ? ' (preloaded)' : ''}`);
    setlist = { ...setlist, current: index };
    save();
    await preloadNext();
    // Read show state now rather than wait for show.changed, so the state
    // posted next says what is (or is not) preloaded after this song.
    show = await sb.show.get().catch(() => show);
  } catch (e) {
    lastError = `Could not open "${song.title}": ${e.message}`;
    console.error(lastError);
  }
  busy = '';
  await post();
}

function samePath(a, b) {
  const clean = (p) => p.replace(/[\\/]+$/, '').replace(/[\\/]project\.json$/, '');
  return clean(a) === clean(b);
}

const handlers = {
  state: async () => {},
  go: async (d) => go(d.index),
  next: async () => go(nextIndex(setlist)),
  prev: async () => go(Math.max(0, setlist.current - 1)),
  add: async (d) => {
    if (typeof d.path !== 'string' || !d.path) return;
    setlist = add(setlist, d.path, d.title);
    save();
    if (nextIndex(setlist) === setlist.songs.length - 1) await preloadNext();
  },
  remove: async (d) => {
    setlist = remove(setlist, d.index);
    save();
  },
  move: async (d) => {
    setlist = move(setlist, d.from, d.to);
    save();
    await preloadNext();
  },
  rename: async (d) => {
    if (!setlist.songs[d.index]) return;
    setlist = { ...setlist, songs: setlist.songs.map((s, i) => (i === d.index ? { ...s, title: String(d.title || s.title) } : s)) };
    save();
  },
  replace: async (d) => {
    setlist = normalise(d.setlist);
    save();
    await preloadNext();
  },
  show: async (d) => {
    show = await sb.show.set({ safe: !!d.safe });
  },
};

// Commands from panels. Our own state posts come back here too; skip them.
let queue = Promise.resolve();
sb.on('bus.message', ({ topic, data }) => {
  if (topic !== TOPIC || !data || data.type === 'state') return;
  const h = handlers[data.cmd];
  if (!h) return;
  // One command at a time, in order, so a double-tapped Next cannot open two songs at once.
  queue = queue.then(async () => {
    try {
      await h(data);
    } catch (e) {
      lastError = e.message;
      console.error(`${data.cmd}: ${e.message}`);
    }
    await post();
  });
});
sb.on('show.changed', (s) => {
  show = s;
  post();
});
sb.on('transport.changed', (t) => {
  if (t.playing === playing) return;
  playing = t.playing;
  post();
});

show = await sb.show.get();
playing = (await sb.transport.get()).playing;
console.log(`Setlist "${setlist.name}": ${setlist.songs.length} songs, kept in ${file}`);
await preloadNext();
await post();

process.on('SIGTERM', () => {
  sb.close();
  process.exit(0);
});
