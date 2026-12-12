// The port an OSC controller gave with /signalbox/reply is kept between runs when the server has a state file.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { createSocket } from 'node:dgram';
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { test } from 'node:test';
import { fileURLToPath } from 'node:url';
import { oscMessage } from './harness.mjs';

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const daemon = process.env.SIGNALBOXD ?? join(root, 'build', 'tools', 'signalboxd');
const token = 'osc-reply-test-token-0123';

async function withDaemon(tmp, fn) {
  const args = [join(root, 'examples', 'api-demo.json'), '--port', '0', '--osc-port', '0', '--token', token, '--ready-json', '--no-extensions'];
  for (const d of ['themes', 'kinds', 'modules', 'samples']) args.push(`--${d}-dir`, join(tmp, d));
  args.push('--osc-state', join(tmp, 'state', 'osc.json'));
  const proc = spawn(daemon, args, { stdio: ['ignore', 'pipe', 'pipe'] });
  let stderr = '';
  proc.stderr.on('data', (d) => (stderr += d));
  try {
    const ports = await new Promise((resolve, reject) => {
      let buf = '';
      proc.stdout.on('data', (d) => {
        buf += d;
        if (buf.includes('\n')) resolve(JSON.parse(buf.split('\n')[0]));
      });
      proc.on('exit', (code) => reject(new Error(`signalboxd exited with ${code}: ${stderr}`)));
    });
    const ws = new WebSocket(`ws://127.0.0.1:${ports.httpPort}/api?token=${token}`);
    await new Promise((resolve, reject) => {
      ws.onopen = resolve;
      ws.onerror = () => reject(new Error('no connection'));
    });
    let id = 0;
    const rpc = (method, params) =>
      new Promise((resolve) => {
        const mine = ++id;
        const on = (e) => {
          const m = JSON.parse(e.data);
          if (m.id !== mine) return;
          ws.removeEventListener('message', on);
          resolve(m);
        };
        ws.addEventListener('message', on);
        ws.send(JSON.stringify({ jsonrpc: '2.0', id: mine, method, params }));
      });
    await fn({ ports, rpc });
    ws.close();
  } finally {
    proc.kill('SIGTERM');
    await new Promise((r) => (proc.exitCode !== null ? r() : proc.on('exit', r)));
  }
}

test('a reply port outlives the server that was told it', async () => {
  const tmp = mkdtempSync(join(tmpdir(), 'signalbox-osc-reply-'));
  const out = createSocket('udp4');
  const listen = createSocket('udp4');
  await new Promise((r) => out.bind(0, '127.0.0.1', r));
  await new Promise((r) => listen.bind(0, '127.0.0.1', r));
  const heard = [];
  listen.on('message', (m) => heard.push(m));
  const send = async (port, address, args) => {
    await new Promise((r) => out.send(oscMessage(address, args), port, '127.0.0.1', r));
    await new Promise((r) => setTimeout(r, 250));
  };
  try {
    await withDaemon(tmp, async ({ ports }) => {
      await send(ports.oscPort, '/signalbox/reply', [listen.address().port]);
    });
    const saved = JSON.parse(readFileSync(join(tmp, 'state', 'osc.json'), 'utf8'));
    assert.deepEqual(saved, { replyPorts: { '127.0.0.1': listen.address().port } });

    // A new server: the controller only moves a fader, and the answer still goes to the port it gave before.
    await withDaemon(tmp, async ({ ports, rpc }) => {
      assert.equal((await rpc('mixer.learn', { strip: 'bells', control: 'gain' })).error, undefined);
      await send(ports.oscPort, '/1/fader1', [0.5]);
      assert.equal(heard.length, 1);
      // 0 forgets it, in the file too.
      await send(ports.oscPort, '/signalbox/reply', [0]);
    });
    assert.deepEqual(JSON.parse(readFileSync(join(tmp, 'state', 'osc.json'), 'utf8')), { replyPorts: {} });
  } finally {
    out.close();
    listen.close();
    rmSync(tmp, { recursive: true, force: true });
  }
});
