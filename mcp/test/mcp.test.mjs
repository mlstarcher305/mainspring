// Tests the MCP server against a real signalboxd.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { join } from 'node:path';
import { Client, InMemoryTransport } from '@modelcontextprotocol/client';
import { StdioClientTransport } from '@modelcontextprotocol/client/stdio';
import { createServer, SignalboxLink, tools } from '../src/server.js';
import { loadSchema } from '../../tools/apigen/lib.mjs';
import { withDaemon, repoRoot } from '../../tests/harness/daemon.mjs';

const doc = loadSchema();

async function inMemory(url, fn) {
  const link = new SignalboxLink({ url });
  const server = createServer(link);
  const [a, b] = InMemoryTransport.createLinkedPair();
  await server.connect(a);
  const client = new Client({ name: 'test', version: '1' });
  await client.connect(b);
  try {
    return await fn(client);
  } finally {
    await client.close();
    link.close();
  }
}

const json = (r) => JSON.parse(r.content[0].text);

test('every API method except event subscription is a tool', () => {
  const names = new Set(tools.map((t) => t.method));
  for (const m of doc.methods) if (!m.name.startsWith('events.')) assert.ok(names.has(m.name), `${m.name} has no tool`);
});

test('tool input schemas have no $ref left', () => {
  for (const t of tools) assert.ok(!JSON.stringify(t.inputSchema).includes('$ref'), t.name);
});

test('lists tools, resources and prompts', () =>
  withDaemon(({ url }) =>
    inMemory(url, async (client) => {
      const { tools: listed } = await client.listTools();
      const names = listed.map((t) => t.name);
      for (const t of tools) assert.ok(names.includes(t.name));
      assert.ok(names.includes('events_wait'));
      assert.ok(names.includes('docs_read'));
      const { resources } = await client.listResources();
      assert.ok(resources.some((r) => r.uri === 'signalbox://docs/EXTENSIONS.md'));
      const { prompts } = await client.listPrompts();
      assert.ok(prompts.some((p) => p.name === 'new_extension'));
    }),
  ));

// Each method's first example with a result, in a fresh demo project (the
// examples assume it), through the MCP tool rather than the WebSocket.
for (const m of doc.methods) {
  if (m.name.startsWith('events.')) continue;
  const ex = m.examples.find((e) => !e['x-error']);
  if (!ex) continue;
  test(`tool ${m.name.replace('.', '_')} runs its example "${ex.name}"`, () =>
    withDaemon(({ url, tmp }) =>
      inMemory(url, async (client) => {
        const swap = (v) => JSON.parse(JSON.stringify(v).replaceAll('{tmp}', tmp).replaceAll('{repo}', repoRoot));
        for (const step of ex['x-setup'] ?? []) {
          const r = await client.callTool({ name: step.method.replace('.', '_'), arguments: swap(step.params ?? {}) });
          assert.ok(!r.isError, `setup ${step.method}: ${r.content[0].text}`);
        }
        if (ex['x-setup']?.length) await new Promise((r) => setTimeout(r, 100));
        const args = swap(Object.fromEntries(ex.params.map((p) => [p.name, p.value])));
        const r = await client.callTool({ name: m.name.replace('.', '_'), arguments: args });
        assert.ok(!r.isError, r.content[0].text);
      }),
    ),
  );
}

test('Signalbox errors come back as tool errors with the code', () =>
  withDaemon(({ url }) =>
    inMemory(url, async (client) => {
      const r = await client.callTool({ name: 'tracks_get', arguments: { track: 'nope' } });
      assert.equal(r.isError, true);
      assert.match(r.content[0].text, /1001/);
    }),
  ));

test('arguments that break the schema are refused before reaching Signalbox', () =>
  withDaemon(({ url }) =>
    inMemory(url, async (client) => {
      const r = await client.callTool({ name: 'clocks_setTempo', arguments: { clock: 'a', bpm: 'fast' } });
      assert.equal(r.isError, true);
    }),
  ));

test('events_wait collects events caused by other calls', () =>
  withDaemon(({ url }) =>
    inMemory(url, async (client) => {
      await client.callTool({ name: 'clocks_add', arguments: { id: 'a', bpm: 120 } });
      const waiting = client.callTool({ name: 'events_wait', arguments: { events: ['clocks.tick', 'transport.changed'], seconds: 3, max: 5 } });
      await new Promise((r) => setTimeout(r, 200));
      await client.callTool({ name: 'transport_play', arguments: {} });
      const got = json(await waiting);
      assert.ok(got.events.length > 0, 'no events');
      assert.ok(got.events.some((e) => e.event === 'transport.changed'));
      await client.callTool({ name: 'transport_stop', arguments: {} });
    }),
  ));

test('extending_guide says which kind of thing to build, and the tool list leads agents to it', () =>
  withDaemon(({ url }) =>
    inMemory(url, async (client) => {
    const { tools: listed } = await client.listTools();
    const guide = listed.find((t) => t.name === 'extending_guide');
    assert.match(guide.description, /BEFORE building/);
    assert.match(guide.description, /A sound is never a track kind/);
    assert.match(listed.find((t) => t.name === 'kinds_register').description, /audio effect/);
    const r = await client.callTool({ name: 'extending_guide', arguments: {} });
    assert.match(r.content[0].text, /^# Extending Signalbox/);
    assert.match(r.content[0].text, /Tape as a track type/);
    }),
  ));

test('docs_read returns a page', () =>
  withDaemon(({ url }) =>
    inMemory(url, async (client) => {
      const r = await client.callTool({ name: 'docs_read', arguments: { page: 'EXTENSIONS' } });
      assert.match(r.content[0].text, /# Writing a Signalbox extension/);
    }),
  ));

test('a clear message when Signalbox is not running', () =>
  inMemory('ws://127.0.0.1:1/api', async (client) => {
    const r = await client.callTool({ name: 'transport_get', arguments: {} });
    assert.equal(r.isError, true);
    assert.match(r.content[0].text, /not reachable/);
  }));

test('the stdio binary serves a client, including the older initialize handshake', () =>
  withDaemon(async ({ url }) => {
    const bin = join(repoRoot, 'mcp', 'bin', 'signalbox-mcp.js');
    const client = new Client({ name: 'test', version: '1' });
    await client.connect(new StdioClientTransport({ command: process.execPath, args: [bin, '--url', url] }));
    const r = await client.callTool({ name: 'session_hello', arguments: { client: 'stdio-test' } });
    assert.ok(!r.isError, r.content[0].text);
    assert.ok(json(r).apiVersion);
    await client.close();

    // A 2025-era client: raw initialize over stdio.
    const proc = spawn(process.execPath, [bin, '--url', url], { stdio: ['pipe', 'pipe', 'inherit'] });
    const lines = [];
    let buf = '';
    proc.stdout.on('data', (d) => {
      buf += d;
      let i;
      while ((i = buf.indexOf('\n')) >= 0) {
        lines.push(JSON.parse(buf.slice(0, i)));
        buf = buf.slice(i + 1);
      }
    });
    const send = (m) => proc.stdin.write(JSON.stringify(m) + '\n');
    const reply = async (id) => {
      for (let n = 0; n < 100; n++) {
        const m = lines.find((x) => x.id === id);
        if (m) return m;
        await new Promise((r) => setTimeout(r, 50));
      }
      throw new Error(`no reply to ${id}`);
    };
    send({ jsonrpc: '2.0', id: 1, method: 'initialize', params: { protocolVersion: '2025-06-18', capabilities: {}, clientInfo: { name: 'old', version: '1' } } });
    const init = await reply(1);
    assert.equal(init.result.serverInfo.name, 'signalbox');
    send({ jsonrpc: '2.0', method: 'notifications/initialized' });
    send({ jsonrpc: '2.0', id: 2, method: 'tools/call', params: { name: 'transport_get', arguments: {} } });
    const call = await reply(2);
    assert.equal(call.result.isError ?? false, false);
    assert.equal(JSON.parse(call.result.content[0].text).playing, false);
    proc.stdin.end();
    await new Promise((r) => proc.on('exit', r));
  }));
