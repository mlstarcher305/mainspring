// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { withExtension, waitFor, trackNamed } from '../../tests/harness/extension.mjs';
import { pulseNotes, meetingPoint, DEFAULTS } from './meters.js';

test('pulses and meeting points', () => {
  const n = pulseNotes({ numerator: 7, denominator: 8, pitch: 60 }, 2);
  assert.equal(n.length, 14);
  assert.equal(n[7].start, 3.5);
  assert.equal(n[7].velocity, 1);
  assert.equal(meetingPoint(DEFAULTS.layers), 140); // lcm of 4, 5 and 3.5 quarters
});

test('sets up a clock and a track per layer', () =>
  withExtension('polymeter', { config: { bars: 4 } }, async ({ ms }) => {
    await waitFor(async () => trackNamed(ms, 'Pulse 7/8'), 5000, 'the last layer');
    const { clocks } = await ms.clocks.list();
    const seven = clocks.find((c) => c.id === 'poly-7');
    assert.deepEqual([seven.meter.numerator, seven.meter.denominator], [7, 8]);
    const t = await trackNamed(ms, 'Pulse 7/8');
    assert.equal(t.clock, 'poly-7');
    assert.equal(t.clips[0].notes.length, 28);
    assert.equal(t.clips[0].length, 14);
  }));
