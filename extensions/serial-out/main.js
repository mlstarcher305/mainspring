// Serial out: the extension's process.
// SPDX-License-Identifier: MIT
//
// Registers the output port "serial" and three signal track types. Each
// lane's address is the name its lines start with. Signalbox computes frames
// ahead of time and stamps them with when to send; this process waits until
// then and writes one line per message to every device:
//   - curve lanes: `name value` when the value changes (and every
//     resendSeconds, so a board that was reset catches up);
//   - cue lanes: `name cue data...` once per cue.
//
// Settings (all optional) in config.json beside this file, else
// ~/.signalbox/serial-out.json:
//   devices: [{path: "/dev/cu.usbmodem1101", baud: 115200}]   (several are fine)
//   format ("text" or "json"), decimals (3),
//   rateHz (30), latencyMs (0), leadMs (60), resendSeconds (2)

import { readFileSync } from 'node:fs';
import { homedir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { SerialDevice, cueLine, validName, valueLine } from './lib/lines.js';

export const PORT_ID = 'serial';
export const TYPE_PREFIX = 'org.signalbox.serial-out/';

const DEFAULTS = { devices: [], format: 'text', decimals: 3, rateHz: 30, latencyMs: 0, leadMs: 60, resendSeconds: 2 };

function loadConfig() {
  const here = dirname(fileURLToPath(import.meta.url));
  for (const file of [join(here, 'config.json'), join(homedir(), '.signalbox', 'serial-out.json')]) {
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

// Track types offered in Add track > Signal track. Names are examples to rename.
const TYPES = [
  { id: 'value', name: 'Serial value (1 curve)', lanes: [{ id: 'value', name: 'Value', kind: 'curve', min: 0, max: 1, default: 0, address: 'value' }] },
  {
    id: 'servo', name: 'Serial servo (angle 0 to 180)',
    lanes: [{ id: 'angle', name: 'Angle', kind: 'curve', min: 0, max: 180, default: 90, address: 'servo' }],
  },
  { id: 'cues', name: 'Serial cues', lanes: [{ id: 'cues', name: 'Cues', kind: 'cues', address: 'cue' }] },
];

const config = loadConfig();
const format = config.format === 'json' ? 'json' : 'text';
const opts = { format, decimals: Number.isFinite(config.decimals) ? config.decimals : 3 };
const rateHz = Math.min(200, Math.max(1, Number(config.rateHz) || 30));
const devices = (Array.isArray(config.devices) ? config.devices : [])
  .filter((d) => d && typeof d.path === 'string' && d.path)
  .map((d) => new SerialDevice(d));
if (!devices.length) console.warn('No devices in the settings: frames are received but go nowhere.');

const last = new Map();  // name -> {text, at}
let lastSentAt = 0;
const warned = new Set();

function ok(name) {
  if (validName(name)) return true;
  if (!warned.has(name)) console.warn(`Skipped lane with address "${name}": a name is one word of letters, digits and . _ - /`);
  warned.add(name);
  return false;
}

function send(frame) {
  const now = Date.now();
  let text = '';
  for (const v of frame.values) {
    if (!ok(v.address)) continue;
    const line = valueLine(v.address, v.value, opts);
    const prev = last.get(v.address);
    if (prev && prev.text === line && now - prev.at < config.resendSeconds * 1000) continue;
    last.set(v.address, { text: line, at: now });
    text += line;
  }
  for (const c of frame.cues) if (ok(c.address)) text += cueLine(c.address, c, opts);
  if (!text) return;
  for (const d of devices) {
    const was = d.connected;
    const wrote = d.write(text);
    // A device that just came (back): everything is sent again next frame.
    if (wrote && !was) last.clear();
  }
}

function schedule(frame) {
  const due = frame.sendAtMs;
  const go = () => {
    if (due < lastSentAt) return;  // a later frame already went out
    lastSentAt = due;
    send(frame);
  };
  const wait = due - Date.now();
  if (wait > 1) setTimeout(go, wait);
  else go();
}

const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const sb = await connect({ client: 'serial-out' });

async function register() {
  await sb.ports.register({ id: PORT_ID, name: 'Serial', rateHz, latencyMs: config.latencyMs, leadMs: config.leadMs });
  for (const t of TYPES) await sb.signals.registerType({ id: TYPE_PREFIX + t.id, name: t.name, port: PORT_ID, loop: 0, lanes: t.lanes });
  console.log(`Port "${PORT_ID}" at ${rateHz} Hz; ${TYPES.length} track types ready.`);
}

sb.on('ports.frame', (f) => {
  if (f.port === PORT_ID) schedule(f);
});
sb.onState?.((s) => {
  if (s === 'open') register().catch((e) => console.error('Could not register again:', e.message));
});
await register();

function stop() {
  for (const d of devices) d.close();
  sb.close();
  process.exit(0);
}
process.on('SIGTERM', stop);
process.on('SIGINT', stop);
