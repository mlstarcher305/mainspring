// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { withExtension, waitFor, trackNamed } from '../../tests/harness/extension.mjs';
import { melody, scalePitches, DEFAULTS } from './melody.js';

test('same seed, same melody; every note in the scale; ends on the root', () => {
  const a = melody(DEFAULTS);
  assert.deepEqual(a, melody(DEFAULTS));
  assert.notDeepEqual(a, melody({ ...DEFAULTS, seed: 2 }));
  const allowed = new Set(scalePitches(DEFAULTS.scale, DEFAULTS.root, DEFAULTS.octaves));
  for (const n of a) assert.ok(allowed.has(n.pitch), `${n.pitch} is not in the scale`);
  assert.equal(a.at(-1).pitch, DEFAULTS.root);
  assert.ok(a.every((n) => n.start + n.length <= 32));
});

test('unknown scales are named in the error', () => {
  assert.throws(() => scalePitches('lydian-ish', 60, 1), /Known: major/);
});

test('writes the melody into a track', () =>
  withExtension('melody-maker', { config: { seed: 7, bars: 2 } }, async ({ ms }) => {
    const expected = melody({ ...DEFAULTS, seed: 7, bars: 2 });
    const t = await waitFor(async () => (await trackNamed(ms, 'Melody'))?.clips[0]?.notes.length === expected.length && trackNamed(ms, 'Melody'), 5000, 'the melody');
    assert.deepEqual(t.clips[0].notes.map((n) => n.pitch), expected.map((n) => n.pitch));
  }));
