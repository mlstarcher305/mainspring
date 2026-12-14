// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { withExtension, waitFor, trackNamed } from '../../tests/harness/extension.mjs';
import { parseMidi, writeMidi } from './smf.js';

test('reads back what it writes', () => {
  const notes = [
    { start: 0, length: 1, pitch: 60, velocity: 1 },
    { start: 0.5, length: 0.25, pitch: 64, velocity: 0.5 },
    { start: 300, length: 2, pitch: 67, velocity: 0.25 },
  ];
  const song = parseMidi(writeMidi([{ name: 'Lead', channel: 3, notes }]));
  assert.equal(song.tracks.length, 1);
  assert.equal(song.tracks[0].name, 'Lead');
  assert.deepEqual(song.tracks[0].notes.map((n) => [n.start, n.length, n.pitch]), notes.map((n) => [n.start, n.length, n.pitch]));
  assert.ok(Math.abs(song.tracks[0].notes[1].velocity - 0.5) < 0.01);
});

test('running status, note-on with velocity 0, and format 0 split by channel', () => {
  // Hand-made format 0 file: ch1 C4 then (running status) its note-off as velocity 0; ch2 E4.
  const trk = [0, 0x90, 60, 100, 96, 60, 0, 0, 0x91, 64, 80, 0x60, 0x81, 64, 0, 0, 0xff, 0x2f, 0];
  const bytes = [...Buffer.from('MThd'), 0, 0, 0, 6, 0, 0, 0, 1, 0, 96, ...Buffer.from('MTrk'), 0, 0, 0, trk.length, ...trk];
  const song = parseMidi(Uint8Array.from(bytes));
  assert.equal(song.format, 0);
  assert.deepEqual(song.tracks.map((t) => t.name), ['Channel 1', 'Channel 2']);
  assert.deepEqual(song.tracks[0].notes[0], { start: 0, length: 1, pitch: 60, velocity: 0.787 });
  assert.equal(song.tracks[1].notes[0].start, 1);
});

test('refuses files that are not MIDI', () => {
  assert.throws(() => parseMidi(Buffer.from('RIFF....')), /not a MIDI file/);
});

test('example.mid imports into two tracks', () =>
  withExtension('midi-import', {}, async ({ ms }) => {
    // A track shows up a moment before its clip and notes do, so wait for those.
    const withClip = async (name) => {
      const track = await trackNamed(ms, name);
      return track?.clips?.[0]?.notes?.length ? track : null;
    };
    const chords = await waitFor(() => withClip('Chords'), 5000, 'the Chords track and its clip');
    const bass = await waitFor(() => withClip('Bass'), 5000, 'the Bass track and its clip');
    const expected = parseMidi(readFileSync(new URL('./example.mid', import.meta.url)));
    assert.equal(bass.clips[0].notes.length, expected.tracks[0].notes.length);
    assert.equal(chords.clips[0].notes.length, 12);
    assert.equal(chords.clips[0].length, 16);
  }));
