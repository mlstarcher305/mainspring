// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { withExtension, waitFor, trackNamed } from '../../tests/harness/extension.mjs';
import { arpeggiate, cycle, DEFAULTS } from './arp.js';

const cmaj = [60, 64, 67].map((pitch) => ({ start: 0, length: 2, pitch, velocity: 0.7 }));

test('cycle orders', () => {
  assert.deepEqual(cycle([67, 60, 64], 'up'), [60, 64, 67]);
  assert.deepEqual(cycle([67, 60, 64], 'down'), [67, 64, 60]);
  assert.deepEqual(cycle([60, 64, 67], 'updown'), [60, 64, 67, 64]);
  assert.deepEqual(cycle([60, 64], 'up', 2), [60, 64, 72, 76]);
});

test('arpeggiates only while notes are held, and restarts on a new chord', () => {
  const am = [57, 60, 64].map((pitch) => ({ start: 2, length: 1, pitch }));
  const out = arpeggiate([...cmaj, ...am], 4, { ...DEFAULTS, rate: 0.5 });
  assert.deepEqual(out.map((n) => n.pitch), [60, 64, 67, 60, 57, 60]);
  assert.equal(out.at(-1).start, 2.5);
});

test('follows the chord track in Signalbox', () =>
  withExtension(
    'arpeggiator',
    {
      before: async (ms) => {
        const t = await ms.tracks.add({ kind: 'midi', name: 'Chords' });
        await ms.clips.addMidi({ track: t.id, start: 0, length: 2, notes: cmaj });
      },
    },
    async ({ ms }) => {
      const arp = await waitFor(async () => (await trackNamed(ms, 'Arpeggio'))?.clips[0]?.notes.length === 8 && trackNamed(ms, 'Arpeggio'), 5000, 'the arpeggio');
      assert.deepEqual(arp.clips[0].notes.slice(0, 4).map((n) => n.pitch), [60, 64, 67, 60]);
      // Edit the chords: the arpeggio follows.
      const chords = await trackNamed(ms, 'Chords');
      await ms.clips.setNotes({ track: chords.id, clip: chords.clips[0].id, notes: cmaj.map((n) => ({ ...n, pitch: n.pitch + 2 })) });
      await waitFor(async () => (await trackNamed(ms, 'Arpeggio'))?.clips[0]?.notes[0]?.pitch === 62, 5000, 'the arpeggio to follow');
    },
  ));
