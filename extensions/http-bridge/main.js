// HTTP bridge: plain HTTP for devices that can't do WebSockets or OSC.
//   GET  /state                          transport and clocks as JSON
//   POST /play  /stop                    transport
//   POST /locate?seconds=0
//   POST /tempo?clock=a&bpm=128
//   POST /mute?track=bells&on=1          (also /solo)
// Every answer is JSON. Settings in config.json:
//   { "port": 7410, "host": "127.0.0.1" }
// host "0.0.0.0" lets other devices on your network in. There is no
// password, so only do that on a network you trust.
// SPDX-License-Identifier: MIT
import { createServer } from 'node:http';
import { readFileSync, existsSync } from 'node:fs';

const config = { port: 7410, host: '127.0.0.1', ...(existsSync('config.json') ? JSON.parse(readFileSync('config.json', 'utf8')) : {}) };
const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const ms = await connect({ client: 'http-bridge' });

const num = (q, k) => {
  const v = Number(q.get(k));
  if (q.get(k) === null || !Number.isFinite(v)) throw Object.assign(new Error(`"${k}" must be a number`), { status: 400 });
  return v;
};
const need = (q, k) => {
  const v = q.get(k);
  if (!v) throw Object.assign(new Error(`"${k}" is required`), { status: 400 });
  return v;
};
const flag = (q) => !['0', 'false', 'off'].includes(q.get('on') ?? '1');

const routes = {
  'GET /state': async () => ({ transport: await ms.transport.get(), clocks: (await ms.clocks.list()).clocks }),
  'POST /play': () => ms.transport.play(),
  'POST /stop': () => ms.transport.stop(),
  'POST /locate': (q) => ms.transport.locate({ seconds: num(q, 'seconds') }),
  'POST /tempo': (q) => ms.clocks.setTempo({ clock: need(q, 'clock'), bpm: num(q, 'bpm') }),
  'POST /mute': (q) => ms.tracks.update({ track: need(q, 'track'), muted: flag(q) }),
  'POST /solo': (q) => ms.tracks.update({ track: need(q, 'track'), solo: flag(q) }),
};

const server = createServer(async (req, res) => {
  const url = new URL(req.url, 'http://x');
  const route = routes[`${req.method} ${url.pathname}`];
  const send = (status, body) => {
    res.writeHead(status, { 'content-type': 'application/json' });
    res.end(JSON.stringify(body));
  };
  if (!route) return send(404, { error: `No route ${req.method} ${url.pathname}`, routes: Object.keys(routes) });
  try {
    send(200, (await route(url.searchParams)) ?? {});
  } catch (err) {
    send(err.status ?? 502, { error: err.message, code: err.code });
  }
});
server.listen(config.port, config.host, () => {
  console.log(`HTTP bridge listening on http://${config.host}:${server.address().port}`);
});

process.on('SIGTERM', () => {
  server.close();
  ms.close();
  process.exit(0);
});
