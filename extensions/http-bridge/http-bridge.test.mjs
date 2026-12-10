// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { withExtension, waitFor } from '../../tests/harness/extension.mjs';

test('drives Signalbox over HTTP', () =>
  withExtension('http-bridge', { config: { port: 0 } }, async ({ ms, logs }) => {
    const line = await waitFor(() => logs.find((l) => l.line.includes('listening on')), 5000, 'the server to listen');
    const base = line.line.match(/http:\/\/\S+/)[0];
    const state = await (await fetch(`${base}/state`)).json();
    const clock = state.clocks[0].id;
    assert.equal(state.transport.playing, false);

    assert.equal((await fetch(`${base}/tempo?clock=${clock}&bpm=133`, { method: 'POST' })).status, 200);
    assert.equal((await ms.clocks.get({ clock })).bpm, 133);

    await fetch(`${base}/play`, { method: 'POST' });
    // The engine starts on its next audio block, which can take a moment on a busy machine.
    await waitFor(async () => (await ms.transport.get()).playing, 2000, 'the transport to start');
    await fetch(`${base}/stop`, { method: 'POST' });

    const { tracks } = await ms.tracks.list();
    await fetch(`${base}/mute?track=${tracks[0].id}`, { method: 'POST' });
    assert.equal((await ms.tracks.get({ track: tracks[0].id })).muted, true);

    const bad = await fetch(`${base}/tempo?clock=${clock}&bpm=fast`, { method: 'POST' });
    assert.equal(bad.status, 400);
    const missing = await fetch(`${base}/tempo?clock=nope&bpm=100`, { method: 'POST' });
    assert.equal(missing.status, 502);
    assert.equal((await missing.json()).code, 1001);
    assert.equal((await fetch(`${base}/nothing`)).status, 404);
  }));
