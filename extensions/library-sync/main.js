// Library sync: the extension's process.
// SPDX-License-Identifier: MIT
//
// Keeps a copy of the sample library in a storage bucket of the user's own,
// and brings samples down on a computer that does not have them yet.
//
//   - Every sample in the library (samples.search) is uploaded once, under a
//     key that does not depend on the user name: files/~/Splice/sounds/...
//   - manifest.json in the bucket lists them with what Signalbox knows about
//     each (length, tempo, key, waveform) and the user's stars, tags and
//     collections, so another computer can show the whole library at once.
//   - Samples in the manifest that are not on this disk are listed as away
//     (samples.addRemote). When someone plays or asks for one, Signalbox sends
//     samples.fetchRequested; this process downloads the file to its place
//     and calls samples.arrived.
//   - Nothing is ever deleted from the bucket, and nothing on disk is ever
//     overwritten or deleted.
//
// Settings in config.json beside this file, else ~/.signalbox/library-sync.json
// (see config.example.json):
//   endpoint, bucket, accessKeyId, secretAccessKey   required
//   region ("auto"), prefix ("")                     a folder inside the bucket, ending in /
//   upload (true)            false: only bring samples down, never send
//   downloadAll (false)      true: fetch every away sample, not only the ones used
//   intervalSeconds (120)    how often to look again when nothing changed

import { existsSync, mkdirSync, readFileSync, renameSync, statSync, writeFileSync } from 'node:fs';
import { readFile } from 'node:fs/promises';
import { homedir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { Bucket } from './lib/s3.js';
import { keyFor, pathFor, plan, remoteFor } from './lib/sync.js';

const here = dirname(fileURLToPath(import.meta.url));
const ID = process.env.SIGNALBOX_EXTENSION_ID ?? 'org.signalbox.library-sync';
const DEFAULTS = { region: 'auto', prefix: '', upload: true, downloadAll: false, intervalSeconds: 120 };

function loadConfig() {
  for (const file of [join(here, 'config.json'), join(homedir(), '.signalbox', 'library-sync.json')]) {
    try {
      const c = JSON.parse(readFileSync(file, 'utf8'));
      if (process.platform !== 'win32' && (statSync(file).mode & 0o077))
        console.warn(`${file} holds a secret key and other users of this computer can read it. Run: chmod 600 "${file}"`);
      console.log(`Settings from ${file}`);
      return { ...DEFAULTS, ...c };
    } catch (e) {
      if (e.code !== 'ENOENT') console.error(`Could not read ${file}: ${e.message}; skipped.`);
    }
  }
  return null;
}

const config = loadConfig();
const missing = ['endpoint', 'bucket', 'accessKeyId', 'secretAccessKey'].filter((k) => !config?.[k] || String(config[k]).includes('<'));
if (missing.length) {
  console.log(config ? `Not set up yet: ${missing.join(', ')} missing in the settings.` : 'Not set up yet: copy config.example.json to config.json and fill it in.');
  process.exit(0);  // finished; saving config.json starts it again
}

const home = config.home ?? homedir();
const prefix = config.prefix ?? '';
const manifestKey = `${prefix}manifest.json`;
const bucket = new Bucket(config);
const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const ms = await connect({ client: 'library-sync' });

async function everySampleHere() {
  const out = [];
  for (let offset = 0; ; offset += 500) {
    const { samples, total } = await ms.samples.search({ where: 'here', offset, limit: 500 });
    out.push(...samples.filter((s) => !s.error));
    if (offset + samples.length >= total || !samples.length) return out;
  }
}

async function readManifest() {
  const raw = await bucket.get(manifestKey);
  if (!raw) return { samples: {}, roots: [] };
  const m = JSON.parse(raw.toString('utf8'));
  return { samples: m.samples ?? {}, roots: m.roots ?? [] };
}

let running = false, again = false, lastSummary = '';

async function round() {
  if (running) { again = true; return; }
  running = true;
  try {
    const [{ roots }, local, manifest] = await Promise.all([ms.samples.roots(), everySampleHere(), readManifest()]);
    const p = plan({ local, manifest, home, prefix, exists: existsSync });
    const next = p.manifest;
    next.roots = [...new Set([...manifest.roots, ...roots.map((r) => keyFor(r.path, home, prefix))])].sort();
    let changed = p.changed || next.roots.length !== manifest.roots.length;

    // Send what the bucket does not have.
    let sent = 0, failed = 0;
    if (config.upload) {
      for (const u of p.upload) {
        try {
          await bucket.put(u.key, await readFile(u.path));
          ++sent;
          if (sent % 50 === 0) {
            await bucket.put(manifestKey, Buffer.from(JSON.stringify(withoutPending(next, p.upload.slice(sent + failed), manifest))), 'application/json');
            console.log(`Sent ${sent} of ${p.upload.length}...`);
          }
        } catch (e) {
          ++failed;
          restore(next, u.key, manifest);
          console.error(`${u.path}: ${e.message}`);
          if (e.status === 403 || e.status === 401) throw new Error('the bucket refused the access key; check the settings');
        }
      }
    } else {
      for (const u of p.upload) restore(next, u.key, manifest);
    }
    if (config.upload && (changed || sent)) await bucket.put(manifestKey, Buffer.from(JSON.stringify(next)), 'application/json');

    // Tags and stars another computer added.
    for (const u of p.updates) {
      const change = { path: u.path, favorite: !!u.user.favorite, tags: u.user.tags ?? [], collections: u.user.collections ?? [] };
      if (u.user.bpm) change.bpm = u.user.bpm;
      if (u.user.key) change.key = u.user.key;
      await ms.samples.update(change).catch((e) => console.error(`${u.path}: ${e.message}`));
    }

    // Library folders the other computer has: made here too, so what arrives is scanned like the rest.
    if (p.away.length) {
      const have = (await ms.samples.roots()).roots.map((r) => r.path);
      for (const key of next.roots) {
        const path = pathFor(key, home, prefix);
        if (!path || have.some((r) => path === r || path.startsWith(r + '/'))) continue;
        if (!p.away.some((a) => a.path.startsWith(path + '/'))) continue;
        try {
          mkdirSync(path, { recursive: true });
          await ms.samples.addRoot({ path });
        } catch (e) {
          console.error(`${path}: ${e.message}`);
        }
      }
    }

    // What is in the bucket and not here: listed as away, with its tags.
    let listed = 0;
    for (let i = 0; i < p.away.length; i += 500) {
      const batch = p.away.slice(i, i + 500);
      listed += (await ms.samples.addRemote({ samples: batch.map((a) => remoteFor(a.path, a.entry)) })).listed;
      for (const a of batch) {
        const u = a.entry.user;
        if (!u) continue;
        const now = await ms.samples.get({ path: a.path }).catch(() => null);
        if (!now?.away || now.favorite || now.tags.length || now.collections.some((c) => c !== now.pack)) continue;
        await ms.samples.update({ path: a.path, favorite: !!u.favorite, tags: u.tags ?? [], collections: u.collections ?? [] }).catch(() => {});
      }
    }
    if (config.downloadAll) for (const a of p.away) queue(a.path);

    const summary = `${local.length} here, ${sent} sent${failed ? `, ${failed} failed` : ''}, ${p.away.length} away`;
    if (summary !== lastSummary || sent) console.log(`In step with ${config.bucket}: ${summary}.`);
    lastSummary = summary;
  } catch (e) {
    console.error(`Sync stopped: ${e.message}`);
  } finally {
    running = false;
    if (again) { again = false; setTimeout(round, 500); }
  }
}

// A failed or skipped upload is not in the bucket: the manifest keeps what it said before.
function restore(next, key, manifest) {
  if (manifest.samples[key]) next.samples[key] = manifest.samples[key];
  else delete next.samples[key];
}
function withoutPending(next, pending, manifest) {
  const copy = { ...next, samples: { ...next.samples } };
  for (const u of pending) restore(copy, u.key, manifest);
  return copy;
}

// ---- bringing files down, one at a time
const waiting = [];
let fetching = false;
function queue(path) {
  if (!waiting.includes(path)) waiting.push(path);
  if (!fetching) void drain();
}
async function drain() {
  fetching = true;
  while (waiting.length) {
    const path = waiting.shift();
    try {
      if (!existsSync(path)) {
        const data = await bucket.get(keyFor(path, home, prefix));
        if (!data) throw new Error('it is no longer in the bucket');
        mkdirSync(dirname(path), { recursive: true });
        const part = `${path}.part`;
        writeFileSync(part, data);
        if (existsSync(path)) throw new Error('a file appeared there meanwhile');
        renameSync(part, path);
      }
      await ms.samples.arrived({ path });
    } catch (e) {
      console.error(`${path}: ${e.message}`);
      await ms.samples.arrived({ path, error: `Could not download: ${e.message}` }).catch(() => {});
    }
  }
  fetching = false;
}

ms.on('samples.fetchRequested', ({ path, provider }) => {
  if (provider === ID) queue(path);
});

// A scan that finished, or a new tag: look again soon. Otherwise every so often.
let soon = null;
ms.on('samples.changed', ({ scanning }) => {
  if (scanning || fetching) return;
  clearTimeout(soon);
  soon = setTimeout(round, 3000);
});
setInterval(round, Math.max(10, config.intervalSeconds) * 1000);
await round();
console.log(`Library sync running with bucket ${config.bucket}`);
