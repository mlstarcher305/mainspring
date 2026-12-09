// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { withExtension, waitFor, trackNamed } from '../../tests/harness/extension.mjs';
import { TRACK_NAME, CLIP_QUARTERS } from './panel/pattern.js';

test('sets up its track and clip, serves its panel, and rebuilds the track if it is removed', () =>
  withExtension('step-sequencer', {}, async ({ ms, url, ext }) => {
    const t = await waitFor(async () => (await trackNamed(ms, TRACK_NAME))?.clips[0] && trackNamed(ms, TRACK_NAME), 8000, 'the sequencer track');
    assert.equal(t.clips[0].length, CLIP_QUARTERS);
    const panel = await fetch(url.replace(/^ws/, 'http').replace(/\/api$/, '') + ext.panel);
    assert.equal(panel.status, 200);
    await ms.tracks.remove({ track: t.id });
    await waitFor(async () => trackNamed(ms, TRACK_NAME), 8000, 'the track to come back');
  }));
