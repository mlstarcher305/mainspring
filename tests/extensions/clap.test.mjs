// CLAP plugins load into slots by file path through the API (kind "clap"),
// and that way in is closed to extensions.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { existsSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { connect } from '../../sdk/dist/index.js';
import { writeStarter } from '../../cli/src/scaffold.js';
import { withDaemon, repoRoot } from '../harness/daemon.mjs';
import { withExtension, waitFor } from '../harness/extension.mjs';

// Built with the C++ tests (tests/clap/TestPlugins.cpp).
const file = join(repoRoot, 'build', 'tests', 'clap', 'signalbox-test.clap');
const skip = existsSync(file) ? false : 'the test CLAP plugins are not built';

const slotOf = async (ms, track, index) => (await ms.tracks.get({ track })).slots.find((x) => x.index === index);

test('a CLAP effect and instrument load by path and show their parameters', { skip }, () =>
  withDaemon(async ({ url }) => {
    const ms = await connect({ url, client: 'clap test' });
    try {
      assert.ok((await ms.session.hello({})).capabilities.includes('clap'));
      const { id: track } = await ms.tracks.add({ kind: 'midi', name: 'Clap' });
      await ms.slots.set({ track, slot: 1, kind: 'clap', path: file, pluginId: 'org.signalbox.test.gain' });
      const slot = await waitFor(async () => {
        const s = await slotOf(ms, track, 1);
        return s?.loaded && s;
      }, 5000, 'the CLAP effect to load');
      assert.equal(slot.kind, 'clap');
      assert.equal(slot.loaded, 'Test Gain');
      const { parameters } = await ms.mixer.parameters({ strip: track, slot: 1 });
      assert.deepEqual(parameters.map((p) => p.name), ['Gain', 'Mode']);
      assert.deepEqual(parameters[1].choices, ['Normal', 'Invert', 'Mute']);

      await ms.slots.set({ track, slot: 0, kind: 'clap', path: file, pluginId: 'org.signalbox.test.sine' });
      await waitFor(async () => (await slotOf(ms, track, 0))?.loaded === 'Test Sine', 5000, 'the CLAP instrument');

      // A plugin the file does not hold: the slot reports why.
      await ms.slots.set({ track, slot: 2, kind: 'clap', path: file, pluginId: 'org.signalbox.test.nothing' });
      const bad = await waitFor(async () => {
        const s = await slotOf(ms, track, 2);
        return s?.error && s;
      }, 5000, 'the load error');
      assert.match(bad.error, /org\.signalbox\.test\.nothing/);
      await assert.rejects(ms.slots.set({ track, slot: 2, kind: 'clap' }), (e) => e.code === 1004);
    } finally {
      ms.close();
    }
  }));

test('an extension cannot load a CLAP plugin by path', { skip }, async () => {
  const { folder } = writeStarter(join(mkdtempSync(join(tmpdir(), 'sb-clap-')), 'loader'));
  writeFileSync(join(folder, 'main.js'), `
const { connect } = await import(process.env.SIGNALBOX_SDK);
const sb = await connect({ client: 'loader' });
try {
  const { tracks } = await sb.tracks.list();
  await sb.slots.set({ track: tracks[0].id, slot: 1, kind: 'clap', path: ${JSON.stringify(file)} });
  console.log('loaded');
} catch (err) {
  console.log('refused ' + err.code);
}
setInterval(() => {}, 1 << 30);
process.on('SIGTERM', () => process.exit(0));
`);
  const manifest = join(folder, 'signalbox-extension.json');
  writeFileSync(manifest, JSON.stringify({ ...JSON.parse(readFileSync(manifest, 'utf8')), permissions: ['tracks', 'slots'] }, null, 2));
  await withExtension(folder, { before: (ms) => ms.tracks.add({ kind: 'midi', name: 'Clap' }) }, async ({ logs }) => {
    await waitFor(() => logs.some((l) => l.line === 'refused 1009'), 5000, 'the refusal');
    assert.ok(!logs.some((l) => l.line === 'loaded'));
  });
});
