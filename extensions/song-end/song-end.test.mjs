// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { withExtension, waitFor } from '../../tests/harness/extension.mjs';

const fast = async (ms) => {
  const { clocks } = await ms.clocks.list();
  await ms.clocks.setTempo({ clock: clocks[0].id, bpm: 480 }); // a 4/4 bar every 0.5 s
};

test('stops at the bar', () =>
  withExtension('song-end', { config: { bar: 3 }, before: fast }, async ({ ms, logs }) => {
    await ms.transport.play();
    // transport.get can still read stopped for a block right after play.
    await waitFor(async () => (await ms.transport.get()).playing, 2000, 'the transport to start');
    await waitFor(async () => !(await ms.transport.get()).playing, 6000, 'the transport to stop');
    // The extension logs after its stop call returns, so the line can come a moment after the transport stops.
    await waitFor(async () => logs.some((l) => l.line.includes('Bar 3: stopped')), 2000, 'the stop to be logged');
  }));

test('or goes back to the start and keeps playing', () =>
  withExtension('song-end', { config: { bar: 2, action: 'restart' }, before: fast }, async ({ ms, logs }) => {
    await ms.transport.play();
    await waitFor(async () => logs.some((l) => l.line.includes('back to the start')), 6000, 'the restart');
    assert.equal((await ms.transport.get()).playing, true);
    await ms.transport.stop();
  }));
