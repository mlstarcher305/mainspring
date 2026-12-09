// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { withExtension, waitFor } from '../../tests/harness/extension.mjs';
import { driftedTempo, DEFAULTS } from './drift.js';

test('the curve stays within depth of the base tempo', () => {
  for (let s = 0; s < 32; s += 0.5) {
    const bpm = driftedTempo(100, s, DEFAULTS);
    assert.ok(bpm >= 92 && bpm <= 108, `${bpm} at ${s}s`);
  }
  assert.equal(driftedTempo(100, 0, DEFAULTS), 100);
  assert.equal(driftedTempo(100, 4, DEFAULTS), 108);
});

test('drifts the clock in Signalbox', () =>
  withExtension('tempo-drift', { config: { depth: 0.2, periodSeconds: 2, updateMs: 50 } }, async ({ ms }) => {
    const { clocks } = await ms.clocks.list();
    const base = clocks[0].bpm;
    await waitFor(async () => (await ms.clocks.get({ clock: clocks[0].id })).bpm > base * 1.05, 4000, 'the tempo to rise');
  }));
