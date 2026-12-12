// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { join } from 'node:path';
import { readFileSync } from 'node:fs';
import { withExtension, waitFor } from '../../tests/harness/extension.mjs';
import { TOPIC, add, edit, formatLength, move, nextIndex, normalise, parseLength, prevIndex, remove, timeLeft, titleFromPath } from './panel/setlist.js';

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

test('songs carry notes, a length, skip and what comes next', () => {
  let s = normalise({ songs: [{ path: '/a/One' }, { path: '/a/Two' }, { path: '/a/Three' }, { path: '/a/Four' }], current: 0 });
  s = edit(s, 0, { notes: 'Capo 2', length: 200, then: 'play' });
  s = edit(s, 1, { skip: true, length: 100 });
  s = edit(s, 2, { length: 61.26, then: 'nonsense', title: '  ' });
  assert.deepEqual(s.songs[0], { path: '/a/One', title: 'One', notes: 'Capo 2', then: 'play', length: 200 });
  assert.deepEqual(s.songs[2], { path: '/a/Three', title: 'Three', length: 61.3 });
  assert.equal(nextIndex(s), 2, 'the skipped song is passed over');
  assert.equal(prevIndex({ ...s, current: 2 }), 0);
  assert.deepEqual(timeLeft(s), { seconds: 261.3, unknown: 1 });
  assert.deepEqual(timeLeft(s, 2), { seconds: 61.3, unknown: 1 });
  // Clearing a setting takes it off the song; what is saved survives a round trip.
  s = edit(s, 0, { notes: '', length: 0, then: 'wait' });
  assert.deepEqual(s.songs[0], { path: '/a/One', title: 'One' });
  assert.deepEqual(normalise(JSON.parse(JSON.stringify(s))), s);
  assert.equal(parseLength('3:45'), 225);
  assert.equal(parseLength('90'), 90);
  assert.equal(parseLength('2m'), 120);
  assert.equal(parseLength(''), 0);
  assert.equal(parseLength('soon'), null);
  assert.equal(formatLength(225), '3:45');
  assert.equal(formatLength(61.3), '1:01');
});

test('a song that ends plays straight on into the next when it says so', () =>
  withExtension('setlist', { config: { file: '.setlist.json' } }, async ({ ms, tmp, logs }) => {
    const paths = [];
    for (const [name, bpm] of [['Short', 100], ['After', 140], ['Last', 80]]) {
      await ms.project.new();
      await ms.clocks.setTempo({ clock: (await ms.clocks.list()).clocks[0].id, bpm });
      // The last song ends at a marker called End rather than a length in the setlist.
      if (name === 'Last') await ms.markers.add({ seconds: 0.4, name: 'End' });
      const path = join(tmp, `${name}.signalbox`);
      await ms.project.save({ folder: path });
      paths.push(path);
    }
    const states = [];
    ms.on('bus.message', ({ topic, data }) => {
      if (topic === TOPIC && data.type === 'state') states.push(data);
    });
    const post = (data) => ms.bus.post({ topic: TOPIC, data });
    const last = () => states.at(-1);
    await waitFor(async () => (await post({ cmd: 'state' }), last()), 5000, 'the setlist state');
    for (const p of paths) await post({ cmd: 'add', path: p });
    await post({ cmd: 'edit', index: 0, changes: { length: 0.5, then: 'play', notes: 'Count it in' } });
    await post({ cmd: 'edit', index: 1, changes: { length: 0.4, then: 'next' } });
    await waitFor(() => last()?.setlist.songs[1]?.then === 'next', 3000, 'the edits');
    assert.equal(last().setlist.songs[0].notes, 'Count it in');

    await post({ cmd: 'go', index: 0 });
    await waitFor(() => last()?.setlist.current === 0 && !last().busy, 3000, 'the first song');
    assert.equal(last().ends, 0.5);
    await ms.transport.play();
    // Short ends after half a second: After opens and plays by itself...
    await waitFor(async () => last()?.setlist.current === 1 && (await ms.clocks.list()).clocks[0].bpm === 140, 5000, 'the second song');
    // ...then ends too, and Last is opened but waits for someone to press play.
    await waitFor(() => last()?.setlist.current === 2 && !last().busy, 5000, 'the last song');
    assert.equal((await ms.clocks.list()).clocks[0].bpm, 80);
    await new Promise((r) => setTimeout(r, 300));
    assert.equal((await ms.transport.get()).playing, false, 'then: next opens the song and waits');
    assert.equal(last().ends, 0.4, 'its End marker says where it ends');
    assert.ok(logs.some((l) => /"Short" ended: on to "After"/.test(l.line)));
    // Played to its end, the last song stops and stays.
    await ms.transport.play();
    await waitFor(async () => !(await ms.transport.get()).playing, 5000, 'the last song to stop at its end');
    assert.equal(last().setlist.current, 2);
  }));
