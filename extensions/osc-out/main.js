// OSC out: the extension's process.
// SPDX-License-Identifier: MIT
//
// Registers the output port "osc" and three signal track types. Each lane's
// address is an OSC path such as /robot/arm/x. Signalbox computes frames
// ahead of time and stamps them with when to send; this process waits until
// then and sends:
//   - curve lanes: one message per lane, `<address> <value as float>`, when
//     the value changes (and every resendSeconds, so a receiver that starts
//     late catches up);
//   - cue lanes: one message per cue, `<address> <the cue's data>` (its
//     values in order, or the cue name when it has no data).
//
// Settings (all optional) in config.json beside this file, else
// ~/.signalbox/osc-out.json:
//   targets: [{host: "127.0.0.1", port: 9000}]   where to send (several are fine)
//   rateHz (60), latencyMs (0), leadMs (60), resendSeconds (2),
//   ints (false: whole numbers are sent as int32 instead of float when true)

import { createSocket } from 'node:dgram';
import { readFileSync } from 'node:fs';
import { homedir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { cueArgs, encodeMessage, validAddress } from './lib/osc.js';

export const PORT_ID = 'osc';
export const TYPE_PREFIX = 'org.signalbox.osc-out/';

const DEFAULTS = { targets: [{ host: '127.0.0.1', port: 9000 }], rateHz: 60, latencyMs: 0, leadMs: 60, resendSeconds: 2, ints: false };

function loadConfig() {
  const here = dirname(fileURLToPath(import.meta.url));
  for (const file of [join(here, 'config.json'), join(homedir(), '.signalbox', 'osc-out.json')]) {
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

// Track types offered in Add track > Signal track. Addresses are examples to rename.
const TYPES = [
  { id: 'value', name: 'OSC value (1 curve)', lanes: [{ id: 'value', name: 'Value', kind: 'curve', min: 0, max: 1, default: 0, address: '/signalbox/value' }] },
  {
    id: 'xy', name: 'OSC XY (2 curves)',
    lanes: [
      { id: 'x', name: 'X', kind: 'curve', min: 0, max: 1, default: 0.5, address: '/signalbox/x' },
      { id: 'y', name: 'Y', kind: 'curve', min: 0, max: 1, default: 0.5, address: '/signalbox/y' },
    ],
  },
  { id: 'cues', name: 'OSC cues', lanes: [{ id: 'cues', name: 'Cues', kind: 'cues', address: '/signalbox/cue' }] },
];

const config = loadConfig();
const socket = createSocket('udp4');
socket.on('error', (e) => console.error(`OSC socket: ${e.message}`));
const targets = (config.targets ?? []).filter((t) => t.host && t.port);
if (!targets.length) console.warn('No targets: frames are received but go nowhere.');
for (const t of targets) console.log(`Sending to ${t.host}:${t.port}`);

const last = new Map();  // address -> {value, at}
let lastSentAt = 0;
const warned = new Set();

function out(address, args) {
  if (!validAddress(address)) {
    if (!warned.has(address)) console.warn(`Skipped lane with address "${address}": OSC addresses start with /`);
    warned.add(address);
    return;
  }
  const msg = encodeMessage(address, args, { ints: config.ints });
  for (const t of targets) socket.send(msg, t.port, t.host);
}

function send(frame) {
  const now = Date.now();
  for (const v of frame.values) {
    const prev = last.get(v.address);
    if (prev && prev.value === v.value && now - prev.at < config.resendSeconds * 1000) continue;
    last.set(v.address, { value: v.value, at: now });
    out(v.address, [v.value]);
  }
  for (const c of frame.cues) out(c.address, cueArgs(c));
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
const sb = await connect({ client: 'osc-out' });

async function register() {
  await sb.ports.register({ id: PORT_ID, name: 'OSC', rateHz: config.rateHz, latencyMs: config.latencyMs, leadMs: config.leadMs });
  for (const t of TYPES) await sb.signals.registerType({ id: TYPE_PREFIX + t.id, name: t.name, port: PORT_ID, loop: 0, lanes: t.lanes });
  console.log(`Port "${PORT_ID}" at ${config.rateHz} Hz; ${TYPES.length} track types ready.`);
}

sb.on('ports.frame', (f) => {
  if (f.port === PORT_ID) schedule(f);
});
sb.onState?.((s) => {
  if (s === 'open') register().catch((e) => console.error('Could not register again:', e.message));
});
await register();

function stop() {
  socket.close();
  sb.close();
  process.exit(0);
}
process.on('SIGTERM', stop);
process.on('SIGINT', stop);
