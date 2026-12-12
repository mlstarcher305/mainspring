// Serial in: the extension's process.
// SPDX-License-Identifier: MIT
//
// Reads lines such as "knob 512" from serial devices and does what
// config.json says each name does: an API call with the value scaled into one
// of its parameters, or a call when a button goes down. Every reading is also
// posted on the bus (topic "org.signalbox.serial-in", data {name, value}), so
// panels and other extensions can use the same sensors.
//
// This is for controls: levels, parameters, play and stop. It is not a way to
// play notes; a reading takes a few milliseconds to arrive and act.
//
// Settings in config.json beside this file, else ~/.signalbox/serial-in.json:
//   devices: [{path: "/dev/cu.usbmodem1101", baud: 115200}]
//   rateHz (30): the most calls a second for one name; the latest value wins
//   map: { name: {call, params, set, from, to, round, when, above} }
//     call    an API method, e.g. "tracks.update" (signalbox commands lists them)
//     params  its fixed parameters, e.g. {"track": "t1"}
//     set     the parameter that takes the value, e.g. "gain"
//     from    the device's range, e.g. [0, 1023]; to: the parameter's range, e.g. [0, 1]
//     round   true to send whole numbers
//     when    "rise": call once when the value goes above `above` (0.5); "fall": when it drops to it or below
import { readFileSync } from 'node:fs';
import { homedir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { Mapper, SerialReader, entryProblem, parseLine } from './lib/readings.js';

const TOPIC = 'org.signalbox.serial-in';
const DEFAULTS = { devices: [], rateHz: 30, map: {} };

function loadConfig() {
  const here = dirname(fileURLToPath(import.meta.url));
  for (const file of [join(here, 'config.json'), join(homedir(), '.signalbox', 'serial-in.json')]) {
    try {
      const c = JSON.parse(readFileSync(file, 'utf8'));
      console.log(`Settings from ${file}`);
      return { ...DEFAULTS, ...c };
    } catch (e) {
      if (e.code !== 'ENOENT') console.error(`Could not read ${file}: ${e.message}; skipped.`);
    }
  }
  return DEFAULTS;
}

const config = loadConfig();
const map = {};
for (const [name, entry] of Object.entries(config.map ?? {})) {
  const problem = entryProblem(entry);
  if (problem) console.error(`map "${name}": ${problem}; skipped.`);
  else map[name] = entry;
}
const mapper = new Mapper(map, config.rateHz);

const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const sb = await connect({ client: 'serial-in' });

const complained = new Set();
async function run({ call, params }) {
  const [group, verb] = call.split('.');
  try {
    if (typeof sb[group]?.[verb] !== 'function') throw new Error(`there is no API method ${call}`);
    await sb[group][verb](params);
  } catch (e) {
    // Say each kind of failure once, not thirty times a second.
    const text =
      e.code === 1009
        ? `${call} needs the "${e.data?.permission}" permission: add it to "permissions" in signalbox-extension.json, then press Allow in Settings > Extensions`
        : `${call} ${JSON.stringify(params)} failed: ${e.message}`;
    if (!complained.has(text)) console.error(text);
    complained.add(text);
  }
}

// Readings for the bus: the latest value of each name, at the same pace as calls.
const heard = new Map();
const unmapped = new Set();
function onLine(line) {
  const r = parseLine(line);
  if (!r) return;
  heard.set(r.name, r.value);
  if (!map[r.name] && !unmapped.has(r.name) && unmapped.size < 64) {
    unmapped.add(r.name);
    console.log(`Hearing "${r.name}" (${r.value}); nothing in "map" uses it yet.`);
  }
  for (const c of mapper.take(r.name, r.value, Date.now())) run(c);
}

const tick = setInterval(() => {
  for (const c of mapper.flush(Date.now())) run(c);
  for (const [name, value] of heard) sb.bus.post({ topic: TOPIC, data: { name, value } }).catch(() => {});
  heard.clear();
}, 1000 / Math.max(1, Math.min(200, config.rateHz)));

const readers = (config.devices ?? []).filter((d) => d && typeof d.path === 'string').map((d) => new SerialReader(d, onLine));
if (!readers.length) console.log('No device yet. Add one to config.json: {"devices": [{"path": "/dev/cu.usbmodem1101"}]}');
console.log(`${Object.keys(map).length} name${Object.keys(map).length === 1 ? '' : 's'} mapped.`);

function stop() {
  clearInterval(tick);
  for (const r of readers) r.close();
  sb.close();
  process.exit(0);
}
process.on('SIGTERM', stop);
process.on('SIGINT', stop);
