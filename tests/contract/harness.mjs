// Contract test harness: starts signalboxd, talks to it over WebSocket and
// OSC, and checks answers against the schema. The tests themselves are
// generated (contract.generated.test.mjs).
// SPDX-License-Identifier: MIT
import { spawn } from 'node:child_process';
import { createSocket } from 'node:dgram';
import { existsSync, mkdtempSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import assert from 'node:assert/strict';
import { loadSchema, repoRoot, validate } from '../../tools/apigen/lib.mjs';

const doc = loadSchema();
const daemon = process.env.SIGNALBOXD ?? join(repoRoot, 'build', 'tools', 'signalboxd');
if (!existsSync(daemon)) throw new Error(`signalboxd not found at ${daemon}; build it or set SIGNALBOXD`);

class Session {
  constructor(proc, ports, stderr) {
    this.proc = proc;
    this.ports = ports;
    this.stderr = stderr;
    this.nextId = 1;
    this.pending = new Map();
    this.events = [];
    this.eventWaiters = [];
  }
  async open() {
    this.ws = new WebSocket(`ws://127.0.0.1:${this.ports.httpPort}/api`);
    await new Promise((resolve, reject) => {
      this.ws.onopen = resolve;
      this.ws.onerror = () => reject(new Error('cannot connect to signalboxd'));
    });
    this.ws.onmessage = (e) => {
      const m = JSON.parse(e.data);
      if (m.id != null) {
        this.pending.get(m.id)?.(m);
        this.pending.delete(m.id);
      } else if (m.method) {
        this.events.push(m);
        for (const w of this.eventWaiters) w();
      }
    };
  }
  rpc(method, params) {
    const id = this.nextId++;
    return new Promise((resolve, reject) => {
      const t = setTimeout(() => reject(new Error(`no reply to ${method}`)), 5000);
      this.pending.set(id, (m) => {
        clearTimeout(t);
        resolve(m);
      });
      this.ws.send(JSON.stringify({ jsonrpc: '2.0', id, method, params }));
    });
  }
  async waitForEvent(name, ms = 2000) {
    const deadline = Date.now() + ms;
    for (;;) {
      const e = this.events.find((x) => x.method === name);
      if (e) return e;
      if (Date.now() > deadline) return null;
      await new Promise((r) => {
        this.eventWaiters.push(r);
        setTimeout(r, 50);
      });
    }
  }
}

// Examples write files under {tmp}, and each test gets its own folder.
// {repo} is this checkout (examples install extensions from it).
function withTmp(value, tmp) {
  return JSON.parse(
    JSON.stringify(value)
      .replaceAll('{tmp}', tmp.replaceAll('\\', '/'))
      .replaceAll('{repo}', repoRoot.replaceAll('\\', '/')),
  );
}

export async function withServer(setupIn, fnIn) {
  const tmp = mkdtempSync(join(tmpdir(), 'signalbox-contract-'));
  const setup = withTmp(setupIn, tmp);
  const fn = (s) => {
    s.tmp = tmp;
    return fnIn(s);
  };
  try {
    await runServer(setup, fn, tmp);
  } finally {
    rmSync(tmp, { recursive: true, force: true });
  }
}

async function runServer(setup, fn, tmp) {
  const args = ['--port', '0', '--osc-port', '0', '--token', 'contract-test-token-0123', '--ready-json'];
  args.push('--extensions-file', join(tmp, 'extensions.json'));
  args.push('--themes-dir', join(tmp, 'themes'));
  args.push('--kinds-dir', join(tmp, 'kinds'));
  args.push('--modules-dir', join(tmp, 'modules'));
  args.push('--samples-dir', join(tmp, 'samples'));
  const proc = spawn(daemon, args, {
    stdio: ['ignore', 'pipe', 'pipe'],
  });
  let stderr = '';
  proc.stderr.on('data', (d) => (stderr += d));
  const ports = await new Promise((resolve, reject) => {
    let buf = '';
    proc.stdout.on('data', (d) => {
      buf += d;
      const line = buf.split('\n')[0];
      if (buf.includes('\n')) resolve(JSON.parse(line));
    });
    proc.on('exit', (code) => reject(new Error(`signalboxd exited with ${code}: ${stderr}`)));
  });
  const s = new Session(proc, ports, () => stderr);
  try {
    await s.open();
    for (const step of setup) {
      const r = await s.rpc(step.method, step.params ?? {});
      assert.equal(r.error, undefined, `setup ${step.method} failed: ${JSON.stringify(r.error)}`);
    }
    if (setup.length) await new Promise((r) => setTimeout(r, 100));  // let the engine apply them
    await fn(s);
  } finally {
    s.ws?.close();
    proc.kill('SIGTERM');
    await new Promise((r) => proc.on('exit', r));
  }
}

function method(name) {
  const m = doc.methods.find((x) => x.name === name);
  assert.ok(m, `${name} is not in the schema`);
  return m;
}

function pointer(v, p) {
  return p.split('/').slice(1).reduce((o, k) => o?.[k.replace(/~1/g, '/').replace(/~0/g, '~')], v);
}

export async function expectResult(s, name, paramsIn, exampleIn, checks) {
  const params = withTmp(paramsIn, s.tmp);
  const example = withTmp(exampleIn, s.tmp);
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name} failed: ${JSON.stringify(reply.error)}`);
  const err = validate(doc, reply.result, method(name).result.schema);
  assert.equal(err, null, `${name} result does not match the schema at ${err?.path}: ${err?.message}`);
  for (const p of checks) assert.deepEqual(pointer(reply.result, p), pointer(example, p), `${name} result ${p}`);
}

export async function expectError(s, name, paramsIn, code) {
  const params = withTmp(paramsIn, s.tmp);
  const reply = await s.rpc(name, params);
  assert.ok(reply.error, `${name} should have failed`);
  assert.equal(reply.error.code, code, `${name}: ${reply.error.message}`);
}

export async function expectEvent(s, name, paramsIn, event) {
  const params = withTmp(paramsIn, s.tmp);
  const sub = await s.rpc('events.subscribe', { events: [event] });
  assert.equal(sub.error, undefined);
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name} failed: ${JSON.stringify(reply.error)}`);
  const e = await s.waitForEvent(event);
  assert.ok(e, `${name} did not send ${event}`);
  const schema = doc['x-events'].find((x) => x.name === event).schema;
  const err = validate(doc, e.params, schema);
  assert.equal(err, null, `${event} does not match the schema at ${err?.path}: ${err?.message}`);
}

export function oscMessage(address, args) {
  const pad = (b) => Buffer.concat([b, Buffer.alloc(4 - (b.length % 4))]);
  let tags = ',';
  const body = [];
  for (const a of args) {
    if (a === null) {
      tags += 'N';
    } else if (typeof a === 'string') {
      tags += 's';
      body.push(pad(Buffer.from(a)));
    } else if (typeof a === 'boolean') {
      tags += a ? 'T' : 'F';
    } else if (Number.isInteger(a)) {
      tags += 'i';
      const b = Buffer.alloc(4);
      b.writeInt32BE(a);
      body.push(b);
    } else {
      tags += 'f';
      const b = Buffer.alloc(4);
      b.writeFloatBE(a);
      body.push(b);
    }
  }
  return Buffer.concat([pad(Buffer.from(address)), pad(Buffer.from(tags)), ...body]);
}

export async function expectOscAccepted(s, name, args) {
  const address = '/signalbox/' + name.replace('.', '/');
  const sock = createSocket('udp4');
  await new Promise((r) => sock.send(oscMessage(address, args), s.ports.oscPort, '127.0.0.1', r));
  sock.close();
  // OSC has no replies: give the server time to run the call, then make sure
  // it did not complain about it and is still answering.
  await new Promise((r) => setTimeout(r, 150));
  const alive = await s.rpc('transport.get', {});
  assert.equal(alive.error, undefined);
  const complaints = s.stderr().split('\n').filter((l) => l.includes(address));
  assert.deepEqual(complaints, [], `OSC ${address} was refused`);
}
