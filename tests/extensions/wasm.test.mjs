// A WebAssembly module loads into a slot through the API, shows its
// parameters, and hot-reloads when its file changes.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { copyFileSync, readFileSync, utimesSync } from 'node:fs';
import { join } from 'node:path';
import { connect } from '../../sdk/dist/index.js';
import { withDaemon, repoRoot } from '../harness/daemon.mjs';
import { waitFor } from '../harness/extension.mjs';

const wasm = (name) => join(repoRoot, 'modules', 'wasm', `${name}.wasm`);

test('a wasm effect loads into an insert slot and exposes its parameters', () =>
  withDaemon(async ({ url, tmp }) => {
    const ms = await connect({ url, client: 'wasm test' });
    try {
      const { id: track } = await ms.tracks.add({ kind: 'midi', name: 'Pluck' });
      const path = join(tmp, 'gain.wasm');
      copyFileSync(wasm('gain'), path);
      await ms.slots.set({ track, slot: 1, kind: 'wasm', path });
      const slot = await waitFor(async () => {
        const s = (await ms.tracks.get({ track })).slots.find((x) => x.index === 1);
        return s?.loaded && s;
      }, 5000, 'the wasm slot to load');
      assert.equal(slot.kind, 'wasm');
      const { parameters } = await ms.mixer.parameters({ strip: track, slot: 1 });
      const names = parameters.map((p) => p.name ?? p.id);
      assert.ok(names.some((n) => /gain/i.test(n)), JSON.stringify(parameters));

      // Instrument: the pluck goes into slot 0.
      await ms.slots.set({ track, slot: 0, kind: 'wasm', code: readFileSync(wasm('pluck')).toString('base64') });
      await waitFor(async () => (await ms.tracks.get({ track })).slots.find((x) => x.index === 0 && x.kind === 'wasm' && x.loaded), 5000, 'the pluck');

      // Hot reload: a newer file on disk loads again by itself.
      const reloaded = new Promise((resolve) => ms.on('slot.changed', (e) => e.index === 1 && e.loaded && resolve(e)));
      await ms.tracks.get({ track }); // the subscription is in place after a round trip
      const later = new Date(Date.now() + 5000);
      utimesSync(path, later, later);
      const e = await Promise.race([reloaded, new Promise((_, no) => setTimeout(() => no(new Error('no reload')), 8000))]);
      assert.equal(e.loaded, slot.loaded);
    } finally {
      ms.close();
    }
  }));

test('the Rust example from docs/WASM.md loads and keeps its parameter value', () =>
  withDaemon(async ({ url }) => {
    const ms = await connect({ url, client: 'wasm test' });
    try {
      const { id: track } = await ms.tracks.add({ kind: 'midi', name: 'Rust' });
      const code = readFileSync(join(repoRoot, 'tests', 'wasm', 'rust-gain.wasm')).toString('base64');
      await ms.slots.set({ track, slot: 1, kind: 'wasm', code });
      const s = await waitFor(async () => {
        const x = (await ms.tracks.get({ track })).slots.find((y) => y.index === 1);
        return (x?.loaded || x?.error) && x;
      }, 5000, 'the Rust module');
      assert.equal(s.error, '');
      assert.equal(s.loaded, 'Rust gain');
      await ms.mixer.setParameter({ strip: track, slot: 1, id: 'gain', value: 0.5 });
      const { parameters } = await ms.mixer.parameters({ strip: track, slot: 1 });
      assert.equal(parameters.find((p) => p.id === 'gain').value, 0.5);
    } finally {
      ms.close();
    }
  }));

test('a wasm module that is not valid is refused with an error', () =>
  withDaemon(async ({ url }) => {
    const ms = await connect({ url, client: 'wasm test' });
    try {
      const { id: track } = await ms.tracks.add({ kind: 'midi', name: 'Bad' });
      const res = await ms.slots.set({ track, slot: 1, kind: 'wasm', code: Buffer.from('not wasm').toString('base64') }).catch((e) => e);
      const s = await waitFor(async () => {
        const x = (await ms.tracks.get({ track })).slots.find((y) => y.index === 1);
        return (res instanceof Error || x?.error) && (x ?? {});
      }, 5000, 'the error');
      assert.ok(res instanceof Error || s.error);
    } finally {
      ms.close();
    }
  }));
