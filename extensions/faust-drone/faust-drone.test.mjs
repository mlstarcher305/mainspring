// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { withExtension, waitFor, trackNamed } from '../../tests/harness/extension.mjs';

test('adds the drone track with held notes and the right instrument', () =>
  withExtension('faust-drone', { config: { root: 40, quarters: 16 } }, async ({ ms }) => {
    const hello = await ms.session.hello({});
    const faust = hello.capabilities.includes('faust');
    const t = await waitFor(async () => {
      const x = await trackNamed(ms, 'Drone');
      return x?.clips[0] && (!faust || x.slots[0].kind === 'faust') && x;
    }, 8000, 'the drone track');
    assert.deepEqual(t.clips[0].notes.map((n) => n.pitch), [40, 47, 52]);
    assert.ok(t.clips[0].notes.every((n) => n.length === 16));
    assert.equal(t.slots[0].kind, faust ? 'faust' : 'builtin');
  }));
