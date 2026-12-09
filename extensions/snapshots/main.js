// Project snapshots: a safety net while you experiment. Every intervalSeconds
// it checks the project, and if something changed since the last snapshot
// (and it has unsaved changes) it writes the project document to a
// timestamped JSON file, keeping the newest `keep`. It never saves the
// project itself or moves where it is saved. A snapshot holds the
// arrangement, clocks, mixer and settings; audio files stay where they are.
// To go back, open a snapshot with project.open (or File > Open).
// Settings in config.json:
//   { "folder": "~/Signalbox/Snapshots", "intervalSeconds": 120, "keep": 50 }
// SPDX-License-Identifier: MIT
import { readFileSync, existsSync, mkdirSync, writeFileSync } from 'node:fs';
import { homedir } from 'node:os';
import { join, resolve } from 'node:path';
import { snapshotName, prune } from './rotate.js';

const config = { folder: '~/Signalbox/Snapshots', intervalSeconds: 120, keep: 50, ...(existsSync('config.json') ? JSON.parse(readFileSync('config.json', 'utf8')) : {}) };
const folder = resolve(config.folder.replace(/^~(?=\/|$)/, homedir()));
mkdirSync(folder, { recursive: true });
const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const ms = await connect({ client: 'snapshots' });
console.log(`Snapshots every ${config.intervalSeconds} s into ${folder}`);

let last = '';
async function check() {
  try {
    const p = await ms.project.get({ document: true });
    const text = JSON.stringify(p.document, null, 2);
    if (!p.dirty || text === last) return;
    last = text;
    const name = snapshotName(new Date());
    writeFileSync(join(folder, name), text);
    const pruned = prune(folder, config.keep);
    console.log(`Wrote ${name}${pruned.length ? `, removed ${pruned.length} old` : ''}`);
  } catch (err) {
    console.error('Snapshot failed:', err.message);
  }
}
const timer = setInterval(check, config.intervalSeconds * 1000);

process.on('SIGTERM', async () => {
  clearInterval(timer);
  ms.close();
  process.exit(0);
});
