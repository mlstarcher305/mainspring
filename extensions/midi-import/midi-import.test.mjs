// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync, existsSync } from 'node:fs';
import { join } from 'node:path';
import { withExtension, waitFor, trackNamed } from '../../tests/harness/extension.mjs';
import { parseMidi, writeMidi, heardNotes, gmName, gmProgram } from './smf.js';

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

test('a part without a name is called after its sound, and the program comes back', () => {
  const notes = [{ start: 0, length: 1, pitch: 40, velocity: 0.8 }];
  const song = parseMidi(writeMidi([
    { name: '', channel: 0, program: 33, notes },
    { name: '', channel: 1, program: 48, notes },
    { name: '', channel: 9, notes },
    { name: 'Riff', channel: 2, program: 30, notes },
    { name: '', channel: 3, notes },
  ]));
  assert.deepEqual(song.tracks.map((t) => t.name), ['Bass', 'Strings', 'Drums', 'Riff', 'Channel 4']);
  assert.deepEqual(song.tracks.map((t) => t.program), [33, 48, undefined, 30, undefined]);
  assert.deepEqual([0, 19, 24, 27, 32, 38, 42, 52, 60, 65, 73, 81, 90, 108, 118, 125].map(gmName),
    ['Piano', 'Organ', 'Guitar', 'Electric Guitar', 'Upright Bass', 'Synth Bass', 'Cello', 'Choir', 'Brass', 'Sax', 'Flute', 'Lead', 'Pad', 'Kalimba', 'Percussion', '']);
});

test('an instrument or a part name gives its General MIDI program', () => {
  assert.deepEqual(['Bass Guitar', 'Upright Bass', 'Piano', 'Keys', 'Warm Strings 2', 'Electric Guitar', 'Lead', 'Basic synth', '', undefined].map(gmProgram),
    [33, 32, 0, 4, 48, 27, 80, undefined, undefined, undefined]);
  // What the importer calls a sound comes back as a program of the same family.
  for (const p of [0, 16, 24, 27, 33, 48, 61, 65, 73, 80, 88]) assert.equal(gmName(gmProgram(gmName(p))), gmName(p), String(p));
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
    // The Bass part got a bass to play, where this build can load one; Chords says nothing and keeps the default.
    const { capabilities } = await ms.session.hello({});
    if (capabilities.includes('faust')) {
      await waitFor(async () => {
        const slot = (await trackNamed(ms, 'Bass')).slots?.[0];
        return slot?.kind === 'faust' && /bass/i.test(slot.loaded ?? '') ? slot : null;
      }, 20000, 'the bass instrument on the Bass track');
    }
    assert.notEqual((await trackNamed(ms, 'Chords')).slots?.[0]?.kind, 'faust');
  }));

test('a tempo track carries the tempo and meter and is not a part', () => {
  const notes = [{ start: 0, length: 1, pitch: 60, velocity: 1 }];
  const song = parseMidi(writeMidi([{ name: 'Lead', channel: 0, notes }], 480, { name: 'Song', tempos: [{ at: 0, bpm: 96 }, { at: 8, bpm: 132.5 }], numerator: 6, denominator: 8 }));
  assert.deepEqual(song.tracks.map((t) => t.name), ['Lead']);
  assert.deepEqual(song.tempos, [{ at: 0, bpm: 96 }, { at: 8, bpm: 132.5 }]);
  assert.deepEqual([song.numerator, song.denominator], [6, 8]);
});

test('a clip gives the notes that are heard: looped, offset and cut at its end', () => {
  const notes = [
    { start: 0, length: 0.5, pitch: 36, velocity: 1 },
    { start: 1.5, length: 1, pitch: 38, velocity: 0.5 },
    { start: 2, length: 1, pitch: 99, velocity: 1 }, // past the loop: never heard
  ];
  assert.deepEqual(
    heardNotes({ start: 8, length: 5, loop: 2, notes }).map((n) => [n.start, n.length, n.pitch]),
    [[8, 0.5, 36], [10, 0.5, 36], [12, 0.5, 36], [9.5, 1, 38], [11.5, 1, 38]],
  );
  // An offset of 1 starts the clip a quarter into its content; the last note is cut at the clip's end.
  assert.deepEqual(
    heardNotes({ start: 4, length: 1, offset: 1, notes }).map((n) => [n.start, n.length, n.pitch]),
    [[4.5, 0.5, 38]],
  );
});

test('export writes the song as it plays, with drums on channel 10', () =>
  withExtension(
    'midi-import',
    {
      config: { export: 'out.mid' },
      before: async (ms) => {
        const { clocks } = await ms.clocks.list();
        await ms.clocks.setTempo({ clock: clocks[0].id, bpm: 132 });
        await ms.clocks.setMeter({ clock: clocks[0].id, numerator: 3, denominator: 4 });
        const lead = await ms.tracks.add({ kind: 'midi', name: 'Lead' });
        await ms.clips.addMidi({ track: lead.id, start: 6, length: 3, notes: [{ start: 0, length: 1, pitch: 60, velocity: 0.7 }, { start: 2, length: 0.5, pitch: 67, velocity: 0.4 }] });
        const unused = await ms.clips.addMidi({ track: lead.id, start: 12, length: 3, notes: [{ start: 0, length: 1, pitch: 72, velocity: 0.7 }] });
        await ms.clips.setMuted({ track: lead.id, clip: unused.id, muted: true });
        const kit = await ms.tracks.add({ kind: 'trigger', name: 'Kit' });
        const beat = await ms.clips.addMidi({ track: kit.id, start: 0, length: 6, notes: [] });
        await ms.clips.setPattern({ track: kit.id, clip: beat.id, pattern: 'bd sd', cycle: 3 });
        await ms.tracks.add({ kind: 'midi', name: 'Empty' });
      },
    },
    async ({ dir, logs }) => {
      const path = join(dir, 'out.mid');
      await waitFor(() => existsSync(path) && logs.some((l) => /Wrote 2 tracks|already up to date/.test(l.line)), 8000, 'the export');
      const song = parseMidi(readFileSync(path));
      assert.equal(song.format, 1);
      assert.deepEqual(song.tempos, [{ at: 0, bpm: 132 }]);
      assert.deepEqual([song.numerator, song.denominator], [3, 4]);
      assert.deepEqual(song.tracks.map((t) => [t.name, t.channel]), [['Lead', 0], ['Kit', 9]]);
      // The Lead plays the default synth, which names no General MIDI sound, so its name gives the program; drums carry none.
      assert.deepEqual(song.tracks.map((t) => t.program), [80, undefined]);
      assert.deepEqual(song.tracks[0].notes.map((n) => [n.start, n.length, n.pitch]), [[6, 1, 60], [8, 0.5, 67]]);
      // The one-bar pattern plays twice in its six quarters.
      assert.deepEqual(song.tracks[1].notes.map((n) => n.start), [0, 1.5, 3, 4.5]);
      // The new file in the folder restarts the extension once; the second run must not write again.
      await waitFor(() => logs.some((l) => /already up to date/.test(l.line)), 8000, 'the second run to leave the file alone');
    },
  ));

test('export of one section writes only its bars, counted from the start of the file', () =>
  withExtension(
    'midi-import',
    {
      config: { export: 'chorus.mid', section: 'chorus' },
      before: async (ms) => {
        const { clocks } = await ms.clocks.list();
        await ms.clocks.setTempo({ clock: clocks[0].id, bpm: 120 });
        const lead = await ms.tracks.add({ kind: 'midi', name: 'Lead' });
        // Three bars of 4/4: a note in each, the middle one running into the third bar.
        await ms.clips.addMidi({
          track: lead.id, start: 0, length: 12,
          notes: [{ start: 0, length: 1, pitch: 60, velocity: 0.7 }, { start: 5, length: 4, pitch: 64, velocity: 0.7 }, { start: 9, length: 1, pitch: 67, velocity: 0.7 }],
        });
        await ms.markers.add({ seconds: 0, name: 'Verse' });
        await ms.markers.add({ seconds: 2, name: 'Chorus' });
        await ms.markers.add({ seconds: 4, name: 'Outro' });
      },
    },
    async ({ dir, logs }) => {
      const path = join(dir, 'chorus.mid');
      await waitFor(() => existsSync(path) && logs.some((l) => /Wrote 1 tracks of chorus|already up to date/.test(l.line)), 8000, 'the section export');
      const song = parseMidi(readFileSync(path));
      assert.deepEqual(song.tempos, [{ at: 0, bpm: 120 }]);
      // Only the chorus's note, a quarter into the file, cut where the chorus ends.
      assert.deepEqual(song.tracks.map((t) => t.name), ['Lead']);
      assert.deepEqual(song.tracks[0].notes.map((n) => [n.start, n.length, n.pitch]), [[1, 3, 64]]);
    },
  ));
