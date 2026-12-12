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
