// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { join } from 'node:path';
import { readFileSync } from 'node:fs';
import { withExtension, waitFor } from '../../tests/harness/extension.mjs';
import { TOPIC, add, move, nextIndex, normalise, remove, titleFromPath } from './panel/setlist.js';

test('setlist editing keeps the current song', () => {
  let s = normalise({ songs: [{ path: '/a/Opener.signalbox' }, { path: '/a/Two' }, { path: '/a/Three' }], current: 1 });
  assert.equal(s.songs[0].title, 'Opener');
  assert.equal(nextIndex(s), 2);
  s = move(s, 1, 0);
  assert.equal(s.current, 0);
  s = move(s, 2, 0);
  assert.equal(s.current, 1);
  s = remove(s, 0);
  assert.equal(s.current, 0);
  s = add(s, '/a/Encore/project.json');
  assert.equal(s.songs.at(-1).title, 'Encore');
  assert.equal(titleFromPath('C:\\Songs\\Ballad.signalbox\\'), 'Ballad');
});

test('plays a set: opens songs in order and preloads the next one', () =>
  withExtension('setlist', { config: { file: '.setlist.json' } }, async ({ ms, tmp, dir, logs }) => {
    const songs = [];
    for (const [name, bpm] of [['Opener', 100], ['Second', 128], ['Closer', 90]]) {
      await ms.project.new();
      const clock = (await ms.clocks.list()).clocks[0].id;
      await ms.clocks.setTempo({ clock, bpm });
      const path = join(tmp, `${name}.signalbox`);
      await ms.project.save({ folder: path });
      songs.push({ path, bpm });
    }
    const states = [];
    ms.on('bus.message', ({ topic, data }) => {
      if (topic === TOPIC && data.type === 'state') states.push(data);
    });
    const post = (data) => ms.bus.post({ topic: TOPIC, data });
    const lastState = () => states.at(-1);
    await waitFor(async () => (await post({ cmd: 'state' }), lastState()), 5000, 'the setlist state');

    for (const s of songs) await post({ cmd: 'add', path: s.path });
    await waitFor(() => lastState()?.setlist.songs.length === 3, 3000, 'three songs');
    await post({ cmd: 'go', index: 0 });
    await waitFor(() => lastState()?.setlist.current === 0, 3000, 'the opener to open');
    assert.equal((await ms.clocks.list()).clocks[0].bpm, 100);
    // The second song is preloaded while the opener plays.
    await ms.transport.play();
    await waitFor(async () => {
      const show = await ms.show.get();
      return show.preload?.ready && show.preload.path.endsWith('Second.signalbox');
    }, 3000, 'the second song to preload');

    await post({ cmd: 'show', safe: true });
    await waitFor(async () => (await ms.show.get()).safe, 2000, 'show-safe');
    await assert.rejects(ms.tracks.add({ kind: 'midi' }), (e) => e.code === 1010);

    await post({ cmd: 'next' });
    await waitFor(() => lastState()?.setlist.current === 1 && !lastState().busy, 3000, 'the second song');
    assert.equal((await ms.clocks.list()).clocks[0].bpm, 128);
    assert.equal((await ms.transport.get()).playing, false, 'stopped before changing songs');
    assert.ok(logs.some((l) => /Opened "Second" in \d+ ms \(preloaded\)/.test(l.line)), 'opened from the preload');

    await post({ cmd: 'next' });
    await waitFor(() => lastState()?.setlist.current === 2 && !lastState().busy, 3000, 'the closer');
    assert.equal((await ms.clocks.list()).clocks[0].bpm, 90);
    assert.equal(lastState().show.preload, null, 'nothing after the last song');

    // The setlist is kept on disk.
    const saved = JSON.parse(readFileSync(join(dir, '.setlist.json'), 'utf8'));
    assert.equal(saved.songs.length, 3);
    assert.equal(saved.current, 2);
  }));
