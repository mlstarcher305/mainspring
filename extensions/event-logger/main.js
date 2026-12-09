// Event logger: appends every event it listens to as one JSON object per
// line ({"t": <ms since 1970>, "event": "...", "params": {...}}). Needs no
// permissions: any extension may listen to any event. Settings in config.json:
//   { "events": ["transport.changed", "tracks.changed", ...], "file": ".events.jsonl", "ticksEvery": 0 }
// ticksEvery: also log every Nth clocks.tick (0 for none; ticks come 20 times a second).
//
// The default file name starts with a dot on purpose: Signalbox restarts an
// extension when files in its folder change, but ignores hidden files. A log
// written to a visible file in this folder would restart it over and over.
// SPDX-License-Identifier: MIT
import { readFileSync, existsSync, appendFileSync } from 'node:fs';
import { resolve } from 'node:path';

const ALL = ['transport.changed', 'clocks.changed', 'tracks.changed', 'track.changed', 'clips.changed', 'slot.changed', 'mixer.changed', 'project.changed', 'recording.finished', 'session.error', 'export.progress', 'extensions.changed'];
const config = { events: ALL, file: '.events.jsonl', ticksEvery: 0, ...(existsSync('config.json') ? JSON.parse(readFileSync('config.json', 'utf8')) : {}) };
const file = resolve(config.file);
const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const ms = await connect({ client: 'event-logger' });

const write = (event, params) => appendFileSync(file, JSON.stringify({ t: Date.now(), event, params }) + '\n');
for (const name of config.events) ms.on(name, (params) => write(name, params));
if (config.ticksEvery > 0) {
  let n = 0;
  ms.on('clocks.tick', (params) => {
    if (n++ % config.ticksEvery === 0) write('clocks.tick', params);
  });
}
console.log(`Logging ${config.events.length} event types to ${file}`);

process.on('SIGTERM', () => {
  ms.close();
  process.exit(0);
});
