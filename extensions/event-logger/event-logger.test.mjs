// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync, existsSync } from 'node:fs';
import { join } from 'node:path';
import { withExtension, waitFor } from '../../tests/harness/extension.mjs';

test('writes events as JSON lines, without restarting itself', () =>
  withExtension('event-logger', { config: { events: ['transport.changed', 'tracks.changed'], ticksEvery: 5 } }, async ({ ms, dir, ext }) => {
    const file = join(dir, '.events.jsonl');
    await new Promise((r) => setTimeout(r, 300)); // let it subscribe
    await ms.tracks.add({ kind: 'midi', name: 'Logged' });
    await ms.transport.play();
    await new Promise((r) => setTimeout(r, 600));
    await ms.transport.stop();
    const lines = await waitFor(() => {
      if (!existsSync(file)) return false;
      const l = readFileSync(file, 'utf8').trim().split('\n').map((x) => JSON.parse(x));
      return l.some((x) => x.event === 'transport.changed' && x.params.playing === false) && l;
    }, 4000, 'the stop to be logged');
    assert.ok(lines.some((x) => x.event === 'tracks.changed'));
    assert.ok(lines.some((x) => x.event === 'clocks.tick'));
    await new Promise((r) => setTimeout(r, 1500)); // a folder scan happens every second
    const now = (await ms.extensions.list()).extensions.find((x) => x.id === ext.id);
    assert.equal(now.restarts, 0, 'writing the log restarted the extension');
  }));
