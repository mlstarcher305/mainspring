// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { withExtension, waitFor, trackNamed } from '../../tests/harness/extension.mjs';
import { euclid, patternNotes, DEFAULTS } from './euclid.js';

const show = (p) => p.map((x) => (x ? 'x' : '.')).join('');

test('classic patterns', () => {
  assert.equal(show(euclid(3, 8)), 'x..x..x.');
  assert.equal(show(euclid(5, 8)), 'x.xx.xx.');
  assert.equal(show(euclid(4, 16)), 'x...x...x...x...');
  assert.equal(show(euclid(3, 8, 1)), '.x..x..x');
  assert.equal(euclid(5, 13).filter(Boolean).length, 5);
});

test('notes repeat the pattern to fill the clip', () => {
  const notes = patternNotes({ ...DEFAULTS, steps: 8, pulses: 3, quarters: 4 });
  assert.deepEqual(notes.map((n) => n.start), [0, 0.75, 1.5, 2, 2.75, 3.5]);
});

test('writes the pattern into a track', () =>
  withExtension('euclid', { config: { pulses: 3, steps: 8, quarters: 8, track: 'Tresillo' } }, async ({ ms }) => {
    const track = await waitFor(async () => {
      const t = await trackNamed(ms, 'Tresillo');
      return t?.clips[0]?.notes.length === 12 && t;
    }, 5000, 'the pattern');
    assert.equal(track.kind, 'midi');
    assert.equal(track.clips[0].length, 8);
  }));
