// Tests for the signalbox CLI: argument handling on its own, then every
// method's schema example run through the real binary against signalboxd.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { spawnSync, spawn } from 'node:child_process';
import { join } from 'node:path';
import { commands, splitArgs, buildParams, findCommand, run, human, EXIT } from '../src/cli.js';
import { loadSchema } from '../../tools/apigen/lib.mjs';
import { withDaemon, repoRoot } from '../../tests/harness/daemon.mjs';

const doc = loadSchema();
const bin = join(repoRoot, 'cli', 'bin', 'signalbox.js');
const sh = (url, args, input) => spawnSync(process.execPath, [bin, ...args, '--url', url], { encoding: 'utf8', input, timeout: 15000 });
const capture = () => {
  const out = [];
  const err = [];
  return { out, err, io: { out: (t) => out.push(t), err: (t) => err.push(t), readStdin: () => '' } };
};

test('every API method except event subscription has a command', () => {
  for (const m of doc.methods) if (!m.name.startsWith('events.')) assert.ok(commands.some((c) => c.method === m.name), m.name);
});

test('commands accept singular namespaces and camelCase verbs', () => {
  assert.equal(findCommand('clock', 'setTempo').method, 'clocks.setTempo');
  assert.equal(findCommand('clocks', 'set-tempo').method, 'clocks.setTempo');
});

test('arguments become typed params', () => {
  const cmd = findCommand('tracks', 'update');
  const { words, flags } = splitArgs(['bells', '--muted', '--gain', '0.5', '--pan=-0.25', '--solo', 'false']);
  assert.deepEqual(buildParams(cmd, words, flags), { track: 'bells', muted: true, gain: 0.5, pan: -0.25, solo: false });
  const notes = findCommand('clips', 'set-notes');
  const a = splitArgs(['t1', 'c1', '[{"start":0,"length":1,"pitch":60}]']);
  assert.deepEqual(buildParams(notes, a.words, a.flags).notes, [{ start: 0, length: 1, pitch: 60 }]);
  const b = splitArgs(['--params', '{"track":"x","clip":"y","notes":[]}']);
  assert.deepEqual(buildParams(notes, b.words, b.flags), { track: 'x', clip: 'y', notes: [] });
});

test('a flag that is a switch in one command can take a value in another', () => {
  const set = splitArgs(['signals', 'set', 't3', '--loop', '3.5']);
  assert.deepEqual(buildParams(findCommand('signals', 'set'), set.words.slice(2), set.flags), { track: 't3', loop: 3.5 });
  const preview = splitArgs(['samples', 'preview', '--loop', '/x/a.wav']);
  assert.deepEqual(preview.flags, { loop: true });
  assert.deepEqual(preview.words.slice(2), ['/x/a.wav']);
});

test('bad arguments are usage errors (exit 2) before anything is sent', async () => {
  for (const args of [['clocks', 'set-tempo', 'a', 'fast'], ['clocks', 'set-tempo', 'a'], ['tracks', 'add'], ['clocks', 'set-tempo', 'a', '120', '--nope', '1'], ['nonsense'], ['clocks', 'fly']]) {
    const c = capture();
    assert.equal(await run([...args, '--url', 'ws://127.0.0.1:1/api'], c.io), EXIT.usage, args.join(' '));
    assert.match(c.err.join('\n'), /signalbox: /);
  }
});

test('help comes from the schema', async () => {
  const c = capture();
  assert.equal(await run(['clocks', 'set-tempo', '--help'], c.io), 0);
  assert.match(c.out[0], /^signalbox clocks set-tempo <clock> <bpm>/);
  assert.match(c.out[0], /Change a clock's tempo/);
  const all = capture();
  await run(['commands'], all.io);
  assert.equal(JSON.parse(all.out[0]).length, commands.length);
});

test('human output', () => {
  assert.equal(human({ playing: false, loop: { enabled: false } }), 'playing: false\nloop:\n  enabled: false');
  assert.equal(human({ tracks: [{ id: 'a', name: 'x' }] }), 'tracks:\n  - id=a  name=x');
});

test('not reachable is exit 3 with a hint', () => {
  const r = sh('ws://127.0.0.1:1/api', ['transport', 'get']);
  assert.equal(r.status, EXIT.unreachable);
  assert.match(r.stderr, /signalbox daemon/);
});

// Every method's first example, through the real binary, each against a fresh
// demo project (the examples assume it).
for (const m of doc.methods) {
  if (m.name.startsWith('events.')) continue;
  // State that belongs to the calling connection (a port) cannot be set up by
  // one CLI run and used by the next.
  if (m['x-connection-scoped']) continue;
  const ex = m.examples.find((e) => !e['x-error']);
  const cmd = commands.find((c) => c.method === m.name);
  if (!ex) continue;
  test(`signalbox ${cmd.example.argv.slice(0, 2).join(' ')} runs its example "${ex.name}"`, () =>
    withDaemon(({ url, tmp }) => {
      const swap = (s) => s.replaceAll('{tmp}', tmp).replaceAll('{repo}', repoRoot);
      for (const step of ex['x-setup'] ?? []) {
        const r = sh(url, ['call', step.method, swap(JSON.stringify(step.params ?? {}))]);
        assert.equal(r.status, 0, `setup ${step.method}: ${r.stderr}`);
      }
      const r = sh(url, cmd.example.argv.map(swap));
      assert.equal(r.status, 0, `${cmd.example.argv.join(' ')}: ${r.stderr}`);
      JSON.parse(r.stdout);
    }));
}

test('API errors print JSON to stderr and exit 1', () =>
  withDaemon(({ url }) => {
    const r = sh(url, ['tracks', 'get', 'nope']);
    assert.equal(r.status, EXIT.apiError);
    assert.equal(JSON.parse(r.stderr).error.code, 1001);
  }));

test('stdin and --human', () =>
  withDaemon(({ url }) => {
    const add = sh(url, ['tracks', 'add', 'midi', '--name', 'Piped']);
    const track = JSON.parse(add.stdout);
    const clip = JSON.parse(sh(url, ['clips', 'add-midi', track.id, '0', '4']).stdout);
    const r = sh(url, ['clips', 'set-notes', track.id, clip.id, '-'], '[{"start":1,"length":1,"pitch":62}]');
    assert.equal(r.status, 0, r.stderr);
    assert.equal(JSON.parse(r.stdout).notes[0].pitch, 62);
    const h = sh(url, ['transport', 'get', '--human']);
    assert.match(h.stdout, /^playing: false$/m);
  }));

test('watch prints events as JSON lines', () =>
  withDaemon(async ({ url }) => {
    const child = spawn(process.execPath, [bin, 'watch', 'transport.changed', '--count', '3', '--seconds', '3', '--url', url], { stdio: ['ignore', 'pipe', 'pipe'] });
    let out = '';
    child.stdout.on('data', (d) => (out += d));
    // Give the watcher time to start and subscribe (slow on CI runners).
    await new Promise((r) => setTimeout(r, 1200));
    assert.equal(sh(url, ['transport', 'play']).status, 0);
    const code = await new Promise((r) => child.on('exit', r));
    assert.equal(code, 0);
    // Other transport changes may come too; the play must be among them.
    const lines = out.trim().split('\n').map((l) => JSON.parse(l));
    assert.ok(lines.length >= 1 && lines.length <= 3);
    assert.ok(lines.every((l) => l.event === 'transport.changed'));
    assert.ok(lines.some((l) => l.params.playing === true), out);
  }));

test('ext logs starts with the lines printed before it was listening', () =>
  withDaemon(async ({ url }) => {
    const path = join(repoRoot, 'extensions', 'event-logger');
    assert.equal(sh(url, ['extensions', 'install', path]).status, 0);
    // Wait until the extension has said something.
    for (let i = 0; i < 100; i++) {
      const r = sh(url, ['extensions', 'logs', 'org.signalbox.event-logger']);
      if (JSON.parse(r.stdout).lines.length) break;
      await new Promise((res) => setTimeout(res, 100));
    }
    const r = sh(url, ['ext', 'logs', 'org.signalbox.event-logger', '--seconds', '0.5']);
    assert.equal(r.status, 0, r.stderr);
    const lines = r.stdout.trim().split('\n').map((l) => JSON.parse(l));
    assert.ok(lines.length >= 1);
    assert.ok(lines.every((l) => l.extension === 'org.signalbox.event-logger'));
    assert.ok(lines.some((l) => l.stream === 'host'), r.stdout);
  }));
