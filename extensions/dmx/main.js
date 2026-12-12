// DMX lights: the extension's process.
// SPDX-License-Identifier: MIT
//
// Registers the output port "dmx" and the light track types (dimmer, RGB,
// RGBW, dimmer + RGB). Signalbox computes each frame ahead of time and stamps
// it with when to send it; this process waits until then and sends every
// universe to the configured outputs (Art-Net and/or an ENTTEC DMX USB Pro).
//
// Settings (all optional) come from config.json beside this file, else
// ~/.signalbox/dmx.json, which survives reinstalling. With neither it
// broadcasts Art-Net universe 0 on the local network. See README.md.
//   rateHz (40), latencyMs (0: how long your fixtures take to show a frame),
//   leadMs (120), statsEverySeconds (30),
//   outputs: [{type: "artnet", host, port, universeBase},
//             {type: "sacn", host (leave out for multicast), universeBase, priority},
//             {type: "usbpro", device: "/dev/cu.usbserial-...", universe: 1}]
//   fixtures: [{id, name, channels: ["Pan", "Tilt", "Dimmer", ...]}]  your own light types

import { readFileSync } from 'node:fs';
import { homedir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { ArtNetOutput } from './lib/artnet.js';
import { TimingStats } from './lib/stats.js';
import { PORT_ID, TYPE_PREFIX, allTypes, applyValues, lanesFor } from './panel/dmx.js';

const DEFAULTS = {
  rateHz: 40,
  latencyMs: 0,
  leadMs: 120,
  statsEverySeconds: 30,
  outputs: [{ type: 'artnet', host: '255.255.255.255', port: 6454, universeBase: 0 }],
};

function loadConfig() {
  const here = dirname(fileURLToPath(import.meta.url));
  const files = [join(here, 'config.json'), join(homedir(), '.signalbox', 'dmx.json')];
  for (const file of files) {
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

async function openOutputs(config) {
  const outputs = [];
  for (const o of config.outputs ?? []) {
    try {
      if (o.type === 'artnet') outputs.push(new ArtNetOutput(o));
      else if (o.type === 'sacn') {
        const { SacnOutput } = await import('./lib/sacn.js');
        outputs.push(new SacnOutput(o));
      } else if (o.type === 'usbpro') {
        const { UsbProOutput } = await import('./lib/usbpro.js');
        outputs.push(new UsbProOutput(o));
      } else console.error(`Unknown output type ${o.type}; skipped.`);
    } catch (e) {
      console.error(`Could not open output ${JSON.stringify(o)}: ${e.message}`);
    }
  }
  await Promise.all(outputs.map((o) => o.ready));
  for (const o of outputs) console.log(`Output: ${o.name}`);
  if (!outputs.length) console.warn('No outputs: frames are received and timed but go nowhere.');
  return outputs;
}

const config = loadConfig();
const types = allTypes(config.fixtures, (problem) => console.error(`Fixture skipped: ${problem}`));
const outputs = await openOutputs(config);
const stats = new TimingStats();
let lastSentAt = 0;

function send(frame) {
  // Frames are complete: every lane routed to the port is in each one, so a
  // universe starts from zero and a removed light goes dark.
  const universes = new Map();
  for (const o of outputs) if (o.universe) universes.set(o.universe, new Uint8Array(512));
  applyValues(universes, frame.values);
  if (!universes.size) universes.set(1, new Uint8Array(512));
  for (const [u, data] of universes) for (const o of outputs) o.send(u, data);
  stats.add(Date.now() - frame.sendAtMs);
}

function schedule(frame) {
  const due = frame.sendAtMs;
  const go = () => {
    if (due < lastSentAt) {
      stats.dropped++;  // a later frame already went out
      return;
    }
    lastSentAt = due;
    send(frame);
  };
  const wait = due - Date.now();
  if (wait > 1) setTimeout(go, wait);
  else go();
}

const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const sb = await connect({ client: 'dmx' });

async function register() {
  const port = await sb.ports.register({
    id: PORT_ID, name: 'DMX', rateHz: config.rateHz, latencyMs: config.latencyMs, leadMs: config.leadMs,
  });
  for (const t of types) {
    await sb.signals.registerType({ id: TYPE_PREFIX + t.id, name: t.name, port: PORT_ID, loop: 0, lanes: lanesFor(t) });
  }
  console.log(`Port "${port.id}" at ${port.rateHz} Hz, ${port.latencyMs} ms device latency; ${types.length} light types ready.`);
}

sb.on('ports.frame', (f) => {
  if (f.port === PORT_ID) schedule(f);
});

// A reconnect starts with no ports: register again.
sb.onState?.((s) => {
  if (s === 'open') register().catch((e) => console.error('Could not register again:', e.message));
});
await register();

const timer = setInterval(() => {
  if (!stats.sent) return;
  console.log(`Timing: ${stats.line()}`);
  stats.reset();
}, config.statsEverySeconds * 1000);

function stop() {
  clearInterval(timer);
  if (stats.sent) console.log(`Timing: ${stats.line()}`);
  for (const o of outputs) o.close();
  sb.close();
  process.exit(0);
}
process.on('SIGTERM', stop);
process.on('SIGINT', stop);
