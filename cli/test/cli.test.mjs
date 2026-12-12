// Tests for the signalbox CLI: argument handling on its own, then every
// method's schema example run through the real binary against signalboxd.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { spawnSync, spawn } from 'node:child_process';
import { join } from 'node:path';
import { mkdtempSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { commands, compile, splitArgs, buildParams, findCommand, run, human, EXIT } from '../src/cli.js';
import { canonical, diffProjects, diffText, mergeProjects } from '../src/projectdiff.js';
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

// ---------------------------------------------------------------- project diff and merge

const baseProject = () => ({
  format: 'signalbox-project', version: 1,
  clocks: [{ id: 'A', bpm: 120, meter: [4, 4] }],
  tracks: [
    {
      id: 't1', name: 'Keys', kind: 'midi', clock: 'A', gain: 0.8,
      slots: [{ slot: 0, kind: 'builtin', name: 'synth' }],
      clips: [{ id: 'c1', name: 'Riff', type: 'midi', start: 0, length: 4, notes: [{ at: 0, pitch: 60, length: 1, velocity: 0.7 }, { at: 1, pitch: 62, length: 1, velocity: 0.7 }] }],
    },
    { id: 't2', name: 'Bass', kind: 'midi', clock: 'A', gain: 1, clips: [] },
  ],
});
const edited = (fn) => {
  const p = baseProject();
  fn(p);
  return p;
};

test('project diff names what changed, matched by id', () => {
  assert.deepEqual(diffProjects(baseProject(), baseProject()), []);
  assert.equal(diffText([]), 'No differences.');
  // Key order and track order of unchanged content are not differences in content.
  assert.equal(canonical({ a: 1, b: [1, { c: 2, d: 3 }] }), canonical({ b: [1, { d: 3, c: 2 }], a: 1 }));
  const b = edited((p) => {
    p.clocks[0].bpm = 100;
    p.tracks[0].name = 'Piano';
    p.tracks[0].clips[0].notes.push({ at: 2, pitch: 64, length: 1, velocity: 0.7 });
    p.tracks[0].slots.push({ slot: 1, kind: 'faust', name: 'chorus' });
    p.tracks.splice(1, 1);
    p.tracks.push({ id: 't3', name: 'Drums', kind: 'trigger', clock: 'A', clips: [] });
  });
  const texts = diffProjects(baseProject(), b).map((c) => `${c.where.join(' > ')} | ${c.text}`);
  assert.deepEqual(texts, [
    'clock A > bpm | bpm: 120 is now 100',
    'track "Piano" > name | name: "Keys" is now "Piano"',
    'track "Piano" > slot 1 (chorus) | slot 1 (chorus) added (faust)',
    'track "Piano" > clip "Riff" > notes | notes: 1 note added (2 before, 3 now)',
    'track "Bass" | track "Bass" removed',
    'track "Drums" | track "Drums" added (trigger, 0 clips)',
  ]);
  const moved = edited((p) => p.tracks.reverse());
  assert.deepEqual(diffProjects(baseProject(), moved).map((c) => c.text), ['tracks are in a different order']);
});

test('project merge keeps both sides, and reports what both changed differently', () => {
  const ours = edited((p) => {
    p.clocks[0].bpm = 100;
    p.tracks[0].clips[0].notes.push({ at: 2, pitch: 64, length: 1, velocity: 0.7 });
    p.tracks.splice(1, 1);
  });
  const theirs = edited((p) => {
    p.tracks[0].name = 'Piano';
    p.tracks[0].clips[0].notes.shift();
    p.tracks.push({ id: 't3', name: 'Drums', kind: 'trigger', clock: 'A', clips: [] });
  });
  const clean = mergeProjects(baseProject(), ours, theirs);
  assert.deepEqual(clean.conflicts, []);
  assert.equal(clean.project.clocks[0].bpm, 100);
  assert.deepEqual(clean.project.tracks.map((t) => t.name), ['Piano', 'Drums']);
  assert.deepEqual(clean.project.tracks[0].clips[0].notes.map((n) => n.pitch), [62, 64]);
  // The same change on both sides is not a conflict.
  assert.deepEqual(mergeProjects(baseProject(), ours, ours), { project: ours, conflicts: [] });

  const a = edited((p) => (p.tracks[0].gain = 0.5));
  const b = edited((p) => (p.tracks[0].gain = 0.6));
  const clash = mergeProjects(baseProject(), a, b);
  assert.equal(clash.project.tracks[0].gain, 0.5);
  assert.equal(clash.conflicts.length, 1);
  assert.match(clash.conflicts[0].text, /track "Keys" > gain: ours is 0.5, theirs is 0.6; kept ours/);

  // Removed on one side, changed on the other: the changed one is kept and reported.
  const gone = edited((p) => p.tracks.splice(1, 1));
  const louder = edited((p) => (p.tracks[1].gain = 0.3));
  const kept = mergeProjects(baseProject(), gone, louder);
  assert.equal(kept.project.tracks.length, 2);
  assert.match(kept.conflicts[0].text, /track "Bass": removed in ours, changed in theirs/);
});

test('project diff and merge as commands read folders and files', async () => {
  const dir = mkdtempSync(join(tmpdir(), 'sb-diff-'));
  const save = (name, p) => {
    mkdirSync(join(dir, name));
    writeFileSync(join(dir, name, 'project.json'), JSON.stringify(p));
    return join(dir, name);
  };
  const base = save('Base.signalbox', baseProject());
  const ours = save('Ours.signalbox', edited((p) => (p.clocks[0].bpm = 90)));
  const theirs = save('Theirs.signalbox', edited((p) => (p.clocks[0].bpm = 140)));
  const a = capture();
  assert.equal(await run(['project', 'diff', base, join(ours, 'project.json')], a.io), EXIT.ok);
  assert.deepEqual(JSON.parse(a.out[0]), { same: false, changes: [{ where: ['clock A', 'bpm'], change: 'changed', text: 'bpm: 120 is now 90' }] });
  const h = capture();
  assert.equal(await run(['project', 'diff', base, ours, '--human'], h.io), EXIT.ok);
  assert.equal(h.out[0], 'clock A\n  bpm: 120 is now 90');
  const m = capture();
  const out = join(dir, 'merged.json');
  assert.equal(await run(['project', 'merge', base, ours, theirs, '--out', out], m.io), EXIT.apiError);
  assert.match(m.err[0], /^conflict: clock A > bpm/);
  assert.equal(JSON.parse(readFileSync(out, 'utf8')).clocks[0].bpm, 90);
  const bad = capture();
  assert.equal(await run(['project', 'diff', base], bad.io), EXIT.usage);
  assert.equal(await run(['project', 'diff', base, join(dir, 'nothing')], bad.io), EXIT.usage);
});

// ---------------------------------------------------------------- eval and run

test('eval takes an expression or statements', async () => {
  assert.equal(await compile('1 + (await 2)')(null, []), 3);
  assert.equal(await compile('const a = 2; return a * args[0]')(null, [4]), 8);
  assert.throws(() => compile('if ('), SyntaxError);
  const bad = capture();
  assert.equal(await run(['eval', 'if ('], bad.io), EXIT.usage);
  assert.equal(await run(['eval'], bad.io), EXIT.usage);
  assert.equal(await run(['run', '/no/such/script.mjs'], bad.io), EXIT.usage);
});

test('eval and run call the API through a connected sb', async () => {
  await withDaemon(async ({ url, tmp }) => {
    const e = sh(url, ['eval', '(await sb.clocks.list()).clocks.length']);
    assert.equal(e.status, 0, e.stderr);
    assert.ok(JSON.parse(e.stdout) >= 1);
    const s = sh(url, ['eval', "const t = await sb.tracks.add({ kind: 'midi', name: 'From eval' }); return t.name"]);
    assert.equal(JSON.parse(s.stdout), 'From eval');
    const refused = sh(url, ['eval', "sb.clocks.setTempo({ clock: 'nope', bpm: 100 })"]);
    assert.equal(refused.status, EXIT.apiError);
    assert.equal(JSON.parse(refused.stderr).error.code, 1001);

    const script = join(tmp, 'names.mjs');
    writeFileSync(script, 'export default async (sb, args) => ({ names: (await sb.tracks.list()).tracks.map((t) => t.name), args });\n');
    const r = sh(url, ['run', script, 'one', 'two']);
    assert.equal(r.status, 0, r.stderr);
    const got = JSON.parse(r.stdout);
    assert.ok(got.names.includes('From eval'));
    assert.deepEqual(got.args, ['one', 'two']);

    // A script with no default export connects by itself through SIGNALBOX_SDK.
    const own = join(tmp, 'own.mjs');
    writeFileSync(own, "const { connect } = await import(process.env.SIGNALBOX_SDK);\nconst sb = await connect({ client: 'own' });\nconsole.log((await sb.clocks.list()).clocks[0].id);\nsb.close();\n");
    const o = sh(url, ['run', own]);
    assert.equal(o.status, 0, o.stderr);
    assert.match(o.stdout.trim(), /^\w+$/);
  });
  const away = spawnSync(process.execPath, [bin, 'eval', '1', '--url', 'ws://127.0.0.1:9/api'], { encoding: 'utf8', timeout: 15000 });
  assert.equal(away.status, EXIT.unreachable);
});
