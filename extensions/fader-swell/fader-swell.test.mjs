// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { withExtension, waitFor } from '../../tests/harness/extension.mjs';
import { shapePoints, DEFAULTS } from './shapes.js';

test('shapes', () => {
  assert.deepEqual(shapePoints({ ...DEFAULTS, shape: 'fade-in', quarters: 8 }), [{ quarter: 0, value: 0 }, { quarter: 8, value: 1 }]);
  const swell = shapePoints({ ...DEFAULTS, quarters: 4, resolution: 1 });
  assert.deepEqual(swell.map((p) => p.value), [0, 0.7071, 1, 0.7071, 0]);
  const trem = shapePoints({ ...DEFAULTS, shape: 'tremolo', quarters: 1, rate: 2, resolution: 0.25, low: 0.5, high: 1 });
  assert.deepEqual(trem.map((p) => p.value), [1, 0.5, 1, 0.5, 1]);
  assert.throws(() => shapePoints({ ...DEFAULTS, shape: 'wobble' }), /Unknown shape/);
});

test('writes the gain lane and turns automation on', () =>
  withExtension('fader-swell', { config: { shape: 'fade-out', start: 4, quarters: 8 } }, async ({ ms }) => {
    const { tracks } = await ms.tracks.list();
    const strip = await waitFor(async () => {
      const s = await ms.mixer.strip({ strip: tracks[0].id });
      return s.automation.some((l) => l.target === 'gain' && l.points.length === 2) && s;
    }, 5000, 'the gain lane');
    assert.equal(strip.automationEnabled, true);
    assert.deepEqual(strip.automation.find((l) => l.target === 'gain').points.map((p) => [p.quarter, p.value]), [[4, 1], [12, 0]]);
  }));
