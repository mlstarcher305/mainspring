// `signalbox ext new`: each starter kind installs and runs as written.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { mkdtempSync, readFileSync, writeFileSync, existsSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { KINDS, slug, starterFiles, writeStarter } from '../../cli/src/scaffold.js';
import { run, EXIT } from '../../cli/src/cli.js';
import { withExtension, waitFor } from '../harness/extension.mjs';

const fresh = (name) => join(mkdtempSync(join(tmpdir(), 'sb-starter-')), name);
const logged = (logs, re) => logs.some((l) => re.test(l.line));

test('names become ids, and bad ones are refused', () => {
  assert.equal(slug('My Thing!'), 'my-thing');
  const m = JSON.parse(starterFiles({ name: 'Bar Counter' })['signalbox-extension.json']);
  assert.equal(m.id, 'local.bar-counter');
  assert.equal(m.name, 'Bar Counter');
  assert.equal(m.api, '^0.1');
  assert.throws(() => starterFiles({ name: 'x', id: 'NoDots' }), /not a valid id/);
  assert.throws(() => starterFiles({ name: 'x', kind: 'synth' }), /unknown kind/);
  assert.throws(() => starterFiles({ name: '!!!' }), /no letters/);
  for (const kind of Object.keys(KINDS)) {
    const files = starterFiles({ name: 'A', kind });
    assert.ok(files['AGENTS.md'].includes('signalbox commands'), kind);
    assert.ok(JSON.parse(files['signalbox-extension.json']).usage.length > 40, kind);
  }
});

test('the command writes the folder, and refuses one with files in it', async () => {
  const dir = fresh('light-chaser');
  const out = [];
  const err = [];
  const io = { out: (t) => out.push(t), err: (t) => err.push(t), readStdin: () => '' };
  assert.equal(await run(['ext', 'new', dir, '--kind', 'panel', '--id', 'org.example.chaser'], io), EXIT.ok);
  const made = JSON.parse(out[0]);
  assert.equal(made.id, 'org.example.chaser');
  assert.ok(existsSync(join(dir, 'panel', 'index.html')));
  assert.equal(JSON.parse(readFileSync(join(dir, 'signalbox-extension.json'), 'utf8')).name, 'Light chaser');
  assert.equal(await run(['ext', 'new', dir], io), EXIT.usage);
  assert.match(err[0], /not empty/);
  assert.equal(await run(['ext', 'new', fresh('x'), '--kind', 'reverb'], io), EXIT.usage);
  assert.equal(await run(['ext', 'new'], io), EXIT.usage);
});

test('the program starter runs and counts bars', async () => {
  const { folder } = writeStarter(fresh('bar-counter'));
  await withExtension(folder, {}, async ({ ms, ext, logs }) => {
    assert.equal(ext.state, 'running');
    assert.deepEqual(ext.permissions, ['clocks']);
    await waitFor(() => logged(logs, /^Clock \S+: \d+(\.\d+)? bpm$/), 5000, 'the tempo line');
    await ms.transport.play();
    await waitFor(() => logged(logs, /^Clock \S+: bar 1$/), 5000, 'a bar line');
    await ms.transport.stop();
  });
});

test('the driver starter registers its port and type, and prints values when they are due', async () => {
  const { folder, id } = writeStarter(fresh('my-robot'), { kind: 'driver' });
  await withExtension(folder, {}, async ({ ms, logs }) => {
    await waitFor(() => logged(logs, /Port "my-robot" at 30 Hz is ready/), 5000, 'the port');
    const { types } = await ms.signals.listTypes();
    const type = types.find((t) => t.id === `${id}/value`);
    assert.ok(type, 'the track type is offered');
    const track = await ms.tracks.add({ kind: 'signal', type: type.id });
    const lanes = (await ms.signals.get({ track: track.id })).lanes.map((l) => ({ ...l, points: [{ quarter: 0, value: 0.25 }] }));
    await ms.signals.set({ track: track.id, lanes });
    // Stopped: the value at the playhead goes out.
    await waitFor(() => logged(logs, /^value 0\.250$/), 5000, 'a value line');
  });
});

test('the panel starter serves its page', async () => {
  const { folder, id } = writeStarter(fresh('big-button'), { kind: 'panel', name: 'Big button' });
  await withExtension(folder, {}, async ({ ext, url }) => {
    assert.equal(ext.panel, `/extensions/${id}/`);
    const http = url.replace(/^ws/, 'http').replace(/\/api.*$/, '');
    const page = await (await fetch(http + ext.panel)).text();
    assert.match(page, /<h1>Big button<\/h1>/);
    assert.match(page, /from '\/sdk\/index\.js'/);
  });
});

for (const [kind, role, category] of [
  ['effect', 'effect', 'EQ and filter'],
  ['instrument', 'instrument', 'Synth'],
]) {
  test(`the ${kind} starter brings a sound with its kind, its sentence and its presets`, async () => {
    const { folder, id, files } = writeStarter(fresh('warm-thing'), { kind });
    assert.deepEqual(files, ['signalbox-extension.json', 'modules/warm-thing.dsp', 'modules/warm-thing.presets.json', 'README.md', 'AGENTS.md']);
    const manifest = JSON.parse(readFileSync(join(folder, 'signalbox-extension.json'), 'utf8'));
    assert.equal(manifest.entry, undefined);
    assert.equal(manifest.permissions, undefined);
    assert.deepEqual(manifest.modules, ['modules/warm-thing.dsp']);
    // Every preset names controls the module has, within their ranges.
    const dsp = readFileSync(join(folder, 'modules', 'warm-thing.dsp'), 'utf8');
    const controls = new Map();
    for (const m of dsp.matchAll(/(?:hslider|nentry)\("(?:\[\d+\])?([a-z ]+?)(?: \[[^"]*)?", ([-\d.]+), ([-\d.]+), ([-\d.]+)/g)) controls.set(m[1], [Number(m[3]), Number(m[4])]);
    const { presets } = JSON.parse(readFileSync(join(folder, 'modules', 'warm-thing.presets.json'), 'utf8'));
    assert.ok(presets.length >= 3);
    for (const p of presets)
      for (const [name, value] of Object.entries(p.values)) {
        assert.ok(controls.has(name), `${p.name}: ${name}`);
        const [min, max] = controls.get(name);
        assert.ok(value >= min && value <= max, `${p.name}: ${name} = ${value}`);
      }
    await withExtension(folder, {}, async ({ ms }) => {
      const { items } = await ms.library.list({ type: 'module' });
      const mine = items.find((i) => i.from === id);
      assert.ok(mine, 'the module is listed');
      assert.equal(mine.name, 'Warm thing');
      assert.equal(mine.adds[0].type, role);
      assert.equal(mine.category, category);
      assert.match(mine.description, kind === 'effect' ? /low-pass filter with drive/ : /sawtooth synth/);
      // Where the engine has Faust, the sound loads and shows its controls and presets.
      if (!(await ms.session.hello({})).capabilities.includes('faust')) return;
      const track = await ms.tracks.add({ kind: 'midi' });
      const slot = kind === 'effect' ? 1 : 0;
      await ms.slots.set({ track: track.id, slot, kind: 'faust', path: mine.path });
      const params = await waitFor(async () => {
        const { parameters } = await ms.mixer.parameters({ strip: track.id, slot });
        return parameters.some((p) => p.id === 'cutoff') && parameters;
      }, 8000, 'the controls of the sound');
      assert.equal(params.find((p) => p.id === 'cutoff').unit, 'Hz');
      assert.deepEqual(params.find((p) => p.id === (kind === 'effect' ? 'slope' : 'wave')).choices?.length, 2);
      const listed = await ms.mixer.presets({ strip: track.id, slot });
      assert.deepEqual(listed.presets.map((p) => p.name).sort(), presets.map((p) => p.name).sort());
    });
  });
}
