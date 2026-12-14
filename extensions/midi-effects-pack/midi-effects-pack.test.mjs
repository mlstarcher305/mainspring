// The MIDI effects pack: an extension with no program, only sound modules.
// Installing it adds its WebAssembly MIDI effects to midifx.catalog, and
// they load into a track's MIDI-effect chain.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { existsSync, readFileSync, readdirSync } from 'node:fs';
import { withExtension, waitFor } from '../../tests/harness/extension.mjs';

test('its twenty-three MIDI effects show up and load into a MIDI track', async () => {
  await withExtension('midi-effects-pack', {}, async ({ ms, ext }) => {
    assert.equal(ext.state, 'stopped', 'nothing to run');
    const { effects } = await ms.midifx.catalog();
    const fromPack = effects.filter((e) => e.from === 'org.signalbox.midi-effects-pack');
    assert.deepEqual(fromPack.map((e) => e.name).sort(), ['Accent', 'Bounce', 'Chance', 'Chord tones', 'Euclid', 'Grace', 'Hold', 'In key', 'Key range', 'Lay back', 'Legato', 'Mirror', 'Note echo', 'One note', 'Pedal', 'Ratchet', 'Run', 'Strum', 'Swing', 'Transpose', 'Trill', 'Velocity', 'Voices']);
    assert.ok(effects.some((e) => e.kind === 'builtin' && e.name === 'arpeggiator'));

    const track = await ms.tracks.add({ kind: 'midi' });
    const transpose = fromPack.find((e) => e.name === 'Transpose');
    await ms.midifx.add({ track: track.id, kind: 'wasm', path: transpose.path });
    const loaded = await waitFor(async () => {
      const [fx] = (await ms.midifx.list({ track: track.id })).effects;
      return fx && !fx.loading && fx.loaded ? fx : null;
    }, 5000, 'Transpose to load');
    assert.equal(loaded.error, '');
    assert.deepEqual(loaded.params.map((p) => p.id), ['semitones', 'octaves']);
    const set = await ms.midifx.setParameter({ track: track.id, index: 0, id: 'semitones', value: 7 });
    assert.equal(set.params[0].value, 7);

    // Every effect of the pack loads in the host with its parameters.
    for (const fx of fromPack.filter((e) => e.name !== 'Transpose')) {
      await ms.midifx.add({ track: track.id, kind: 'wasm', path: fx.path });
      const index = (await ms.midifx.list({ track: track.id })).effects.length - 1;
      const there = await waitFor(async () => {
        const one = (await ms.midifx.list({ track: track.id })).effects[index];
        return one && !one.loading && (one.loaded || one.error) ? one : null;
      }, 5000, `${fx.name} to load`);
      assert.equal(there.error, '', fx.name);
      assert.ok(there.params.length >= 1, `${fx.name} has parameters`);
    }
  });
});

// Runs a module the way the host does: messages in, then one block, and what it sent comes back.
async function load(name) {
  const bytes = readFileSync(new URL(`./modules/${name}.wasm`, import.meta.url));
  const { instance } = await WebAssembly.instantiate(bytes, {});
  const x = instance.exports;
  if (x.sb_init) x.sb_init(48000, 512);
  const params = JSON.parse(readCString(x, x.sb_meta())).params;
  return {
    params,
    set: (id, value) => x.sb_set_param(params.findIndex((p) => p.id === id), value),
    // The clock's key and chord, as the host gives them before each block.
    harmony: (keyRoot, keyMask, chordRoot = 0, chordMask = 0) => x.sb_harmony(keyRoot, keyMask, chordRoot, chordMask),
    // `time` is the clock at the start of the block: tempo, place in quarters, playing or not.
    block(messages, frames = 512, time = [120, 0, 1]) {
      if (x.sb_time) x.sb_time(...time);
      for (const [status, d1, d2, frame = 0] of messages) x.sb_midi(status, d1, d2, frame);
      const count = x.sb_process_midi(frames);
      const out = new Int32Array(x.memory.buffer, x.sb_midi_out(), count * 4);
      return Array.from({ length: count }, (_, i) => Array.from(out.slice(i * 4, i * 4 + 4)));
    },
  };
}
function readCString(x, at) {
  const bytes = new Uint8Array(x.memory.buffer);
  let end = at;
  while (bytes[end]) ++end;
  return new TextDecoder().decode(bytes.subarray(at, end));
}

test('Chance: a note that is left out never gets its note-off, and one that plays ends at the pitch it played', async () => {
  const fx = await load('chance');
  assert.deepEqual(fx.params.map((p) => p.id), ['chance', 'spread', 'octave']);
  // At 100% everything passes as it is.
  assert.deepEqual(fx.block([[0x90, 60, 100], [0x80, 60, 0, 10], [0xb0, 1, 64, 20]]), [[0x90, 60, 100, 0], [0x80, 60, 0, 10], [0xb0, 1, 64, 20]]);
  // At 0% no note plays, and no note-off arrives for a note that never started; other messages pass.
  fx.set('chance', 0);
  assert.deepEqual(fx.block([[0x90, 60, 100], [0x80, 60, 0, 10], [0xe0, 0, 64, 20]]), [[0xe0, 0, 64, 20]]);
  // At 50% about half play, and every note-on has a note-off of the same pitch after it.
  fx.set('chance', 50);
  fx.set('spread', 7);
  fx.set('octave', 50);
  let played = 0;
  for (let i = 0; i < 400; ++i) {
    const out = fx.block([[0x90, 60, 100], [0x80, 60, 0, 100]]);
    assert.ok(out.length === 0 || out.length === 2, JSON.stringify(out));
    if (out.length === 2) {
      ++played;
      assert.equal(out[0][0], 0x90);
      assert.equal(out[1][0], 0x80);
      assert.equal(out[0][1], out[1][1], 'the note ends at the pitch it played');
      assert.ok(out[0][1] >= 53 && out[0][1] <= 79, `pitch ${out[0][1]} within a fifth, maybe an octave up`);
    }
  }
  assert.ok(played > 140 && played < 260, `${played} of 400 played`);
});

test('Ratchet: a note becomes a run of repeats on the clock, each started and ended once', async () => {
  const fx = await load('ratchet');
  assert.deepEqual(fx.params.map((p) => p.id), ['repeats', 'time', 'chance', 'fade']);
  fx.set('repeats', 3);
  fx.set('time', 1);  // sixteenths: 6000 samples at 120 bpm and 48 kHz
  const all = [];
  let at = 0;
  const run = (messages) => {
    for (const m of fx.block(messages)) all.push([m[0], m[1], m[2], at + m[3]]);
    at += 512;
  };
  run([[0x90, 36, 100, 12]]);
  for (let i = 0; i < 40; ++i) run(i === 3 ? [[0x80, 36, 0, 0]] : []);
  const ons = all.filter((m) => m[0] === 0x90), offs = all.filter((m) => m[0] === 0x80);
  assert.deepEqual(ons.map((m) => m[3]), [12, 6012, 12012]);
  assert.deepEqual(offs.map((m) => m[3]), [3012, 9012, 15012], 'each repeat lasts half a step; the key coming up adds no stop');
  assert.deepEqual(ons.map((m) => m[2]), [100, 85, 72], 'each repeat is softer');
  // With one repeat, or when chance says no, the note and its end pass as they are.
  fx.set('chance', 0);
  assert.deepEqual(fx.block([[0x90, 40, 90, 5], [0x80, 40, 0, 300]]), [[0x90, 40, 90, 5], [0x80, 40, 0, 300]]);
  // All notes off ends what sounds and forgets the repeats still to come.
  fx.set('chance', 100);
  fx.block([[0x90, 38, 100, 0]]);
  const panic = fx.block([[0xb0, 123, 0, 0]]);
  assert.ok(panic.some((m) => m[0] === 0x80 && m[1] === 38), 'the sounding repeat is ended');
  assert.deepEqual(panic[panic.length - 1].slice(0, 3), [0xb0, 123, 0]);
  for (let i = 0; i < 40; ++i) assert.deepEqual(fx.block([]), []);
});

test('Strum: notes that start together go out one after another, and each ends as late as it started', async () => {
  const fx = await load('strum');
  assert.deepEqual(fx.params.map((p) => p.id), ['time', 'direction']);
  fx.set('time', 2);  // 96 samples at 48 kHz
  // A chord written high to low is strummed from the bottom; a single note is not held back.
  assert.deepEqual(fx.block([[0x90, 67, 100, 10], [0x90, 60, 90, 10], [0x90, 64, 80, 10], [0x90, 72, 70, 400]]), [
    [0x90, 60, 90, 10],
    [0x90, 64, 80, 106],
    [0x90, 67, 100, 202],
    [0x90, 72, 70, 400],
  ]);
  // The ends are as late as the starts were, so every note keeps its length.
  assert.deepEqual(fx.block([[0x80, 67, 0, 0], [0x80, 60, 0, 0], [0x80, 64, 0, 0]]), [[0x80, 60, 0, 0], [0x80, 64, 0, 96], [0x80, 67, 0, 192]]);
  // Down, and a strum longer than the block carries into the next one.
  fx.set('direction', 1);
  fx.set('time', 10);  // 480 samples
  assert.deepEqual(fx.block([[0x90, 60, 100, 100], [0x90, 64, 100, 100], [0x90, 67, 100, 100]]), [[0x90, 67, 100, 100]]);
  assert.deepEqual(fx.block([]), [[0x90, 64, 100, 68]]);
  assert.deepEqual(fx.block([]), [[0x90, 60, 100, 36]]);
  // All notes off forgets what was still to start and passes on.
  fx.block([[0x90, 50, 100, 0], [0x90, 55, 100, 0]]);
  const panic = fx.block([[0xb0, 123, 0, 0]]);
  assert.deepEqual(panic.map((m) => m.slice(0, 2)), [[0xb0, 123]]);
  assert.deepEqual(fx.block([]), []);
  // Other messages pass at their own moment; a bend sent before a note still comes before it.
  fx.set('time', 0);
  const mixed = fx.block([[0xe0, 0, 64, 5], [0x90, 60, 100, 5], [0xb0, 1, 10, 5]]);
  assert.deepEqual([...mixed].sort((x, y) => x[0] - y[0]), [[0x90, 60, 100, 5], [0xb0, 1, 10, 5], [0xe0, 0, 64, 5]]);
  assert.ok(mixed.findIndex((m) => m[0] === 0xe0) < mixed.findIndex((m) => m[0] === 0x90));
});

test('Key range: only notes between two keys and two velocities pass, and their note-offs follow', async () => {
  const fx = await load('range');
  assert.deepEqual(fx.params.map((p) => p.id), ['low', 'high', 'soft', 'hard']);
  // Wide open, everything passes as it is.
  assert.deepEqual(fx.block([[0x90, 20, 5, 0], [0x80, 20, 0, 9]]), [[0x90, 20, 5, 0], [0x80, 20, 0, 9]]);
  // The upper half of a split: from middle C up.
  fx.set('low', 60);
  assert.deepEqual(
    fx.block([[0x90, 59, 100, 0], [0x90, 60, 100, 1], [0x90, 72, 100, 2], [0xb0, 1, 64, 3], [0xe0, 0, 80, 4]]),
    [[0x90, 60, 100, 1], [0x90, 72, 100, 2], [0xb0, 1, 64, 3], [0xe0, 0, 80, 4]],
    'the key below the range is kept out; controllers and bends pass');
  // Pressure on one key goes with its note.
  assert.deepEqual(fx.block([[0xa0, 59, 50, 0], [0xa0, 60, 50, 1]]), [[0xa0, 60, 50, 1]]);
  // A note that got through is ended even after the range moved away from it, and a kept-out key's end is dropped.
  fx.set('low', 70);
  assert.deepEqual(fx.block([[0x80, 59, 0, 0], [0x80, 60, 0, 1], [0x80, 60, 0, 2]]), [[0x80, 60, 0, 1]]);
  // A velocity layer: only soft playing. Channels are told apart.
  fx.set('low', 0);
  fx.set('hard', 80);
  assert.deepEqual(
    fx.block([[0x90, 64, 80, 0], [0x90, 65, 81, 1], [0x91, 65, 40, 2], [0x80, 65, 0, 3], [0x81, 65, 0, 4]]),
    [[0x90, 64, 80, 0], [0x91, 65, 40, 2], [0x81, 65, 0, 4]]);
  // After all notes off nothing is owed an end.
  fx.block([[0xb0, 123, 0, 0]]);
  assert.deepEqual(fx.block([[0x80, 64, 0, 0], [0x80, 72, 0, 1]]), [], 'the held keys 64 and 72 were forgotten');
});

test('Hold: keys keep sounding after they are let go, until the next chord or the same key again', async () => {
  const fx = await load('hold');
  assert.deepEqual(fx.params.map((p) => p.id), ['hold', 'mode']);
  assert.deepEqual(fx.params[1].choices, ['The next chord takes over', 'Keys add up, a key again ends it']);
  // A chord is played and let go: the notes start, and no note-off follows.
  assert.deepEqual(fx.block([[0x90, 60, 100, 0], [0x90, 64, 90, 1], [0x80, 60, 0, 50], [0x80, 64, 0, 51]]), [[0x90, 60, 100, 0], [0x90, 64, 90, 1]]);
  // A key added while the others are down... there are none down now, so the next key is a new chord:
  // the old notes end at that moment, before the new one starts.
  assert.deepEqual(fx.block([[0x90, 67, 100, 7]]), [[0x80, 60, 0, 7], [0x80, 64, 0, 7], [0x90, 67, 100, 7]]);
  // With a finger still down, more keys join the chord.
  assert.deepEqual(fx.block([[0x90, 71, 100, 3], [0x80, 67, 0, 9], [0x80, 71, 0, 9]]), [[0x90, 71, 100, 3]]);
  // A held note played again starts afresh, with the rest of the old chord gone.
  assert.deepEqual(fx.block([[0x90, 71, 80, 0], [0x80, 71, 0, 5]]), [[0x80, 67, 0, 0], [0x80, 71, 0, 0], [0x90, 71, 80, 0]]);
  // Pressure goes with a sounding note only; controllers and bends pass.
  assert.deepEqual(fx.block([[0xa0, 71, 40, 0], [0xa0, 50, 40, 1], [0xb0, 1, 64, 2], [0xe0, 0, 70, 3]]), [[0xa0, 71, 40, 0], [0xb0, 1, 64, 2], [0xe0, 0, 70, 3]]);
  // Switching Hold off lets go of what no finger is on, and keys then behave as usual.
  fx.block([[0x90, 72, 100, 0]]);  // a new chord with a finger kept on it
  fx.set('hold', 0);
  assert.deepEqual(fx.block([]), [], '72 is still under a finger');
  assert.deepEqual(fx.block([[0x80, 72, 0, 4], [0x90, 74, 100, 5], [0x80, 74, 0, 9]]), [[0x80, 72, 0, 4], [0x90, 74, 100, 5], [0x80, 74, 0, 9]]);
  fx.set('hold', 1);
  fx.block([[0x90, 60, 100, 0], [0x80, 60, 0, 1]]);
  fx.set('hold', 0);
  assert.deepEqual(fx.block([]), [[0x80, 60, 0, 0]], 'the held note ends when Hold goes off');

  // Adding up: every key stays, on its own channel, and the same key again ends that note without playing.
  fx.set('hold', 1);
  fx.set('mode', 1);
  assert.deepEqual(fx.block([[0x90, 60, 100, 0], [0x80, 60, 0, 1], [0x91, 60, 100, 2], [0x81, 60, 0, 3], [0x90, 64, 100, 4], [0x80, 64, 0, 5]]),
    [[0x90, 60, 100, 0], [0x91, 60, 100, 2], [0x90, 64, 100, 4]]);
  assert.deepEqual(fx.block([[0x90, 60, 100, 0], [0x80, 60, 0, 9]]), [[0x80, 60, 0, 0]]);
  assert.deepEqual(fx.block([[0x90, 60, 100, 0], [0x80, 60, 0, 9]]), [[0x90, 60, 100, 0]], 'and once more starts it again');
  // After all notes off on a channel nothing there is owed an end.
  fx.block([[0xb0, 123, 0, 0]]);
  fx.set('hold', 0);
  assert.deepEqual(fx.block([]), [[0x81, 60, 0, 0]], 'only the note on the other channel was still held');
});

test('One note: of the keys held only the lowest, highest or latest sounds, and the next one takes over', async () => {
  const fx = await load('one-note');
  assert.deepEqual(fx.params.map((p) => p.id), ['which', 'octaves', 'takesOver']);
  assert.deepEqual(fx.params[0].choices, ['Lowest', 'Highest', 'Latest']);
  // Lowest: a chord from the top down. Each lower key takes the note over; higher ones are not heard.
  assert.deepEqual(fx.block([[0x90, 64, 100, 0], [0x90, 67, 90, 1], [0x90, 60, 80, 2]]), [[0x90, 64, 100, 0], [0x80, 64, 0, 2], [0x90, 60, 80, 2]]);
  // Letting go of a key that is not sounding does nothing; letting go of the one that is hands over to
  // the lowest still held, as hard as that key was played.
  assert.deepEqual(fx.block([[0x80, 67, 0, 0]]), []);
  assert.deepEqual(fx.block([[0x80, 60, 0, 5]]), [[0x80, 60, 0, 5], [0x90, 64, 100, 5]]);
  assert.deepEqual(fx.block([[0x80, 64, 0, 9]]), [[0x80, 64, 0, 9]]);
  // The same key again starts its note afresh.
  assert.deepEqual(fx.block([[0x90, 60, 100, 0], [0x90, 60, 70, 4], [0x80, 60, 0, 8]]), [[0x90, 60, 100, 0], [0x80, 60, 0, 4], [0x90, 60, 70, 4], [0x80, 60, 0, 8]]);
  // Highest and Latest.
  fx.set('which', 1);
  assert.deepEqual(fx.block([[0x90, 60, 100, 0], [0x90, 67, 100, 1], [0x90, 64, 100, 2], [0x80, 67, 0, 3]]),
    [[0x90, 60, 100, 0], [0x80, 60, 0, 1], [0x90, 67, 100, 1], [0x80, 67, 0, 3], [0x90, 64, 100, 3]]);
  fx.block([[0x80, 60, 0, 0], [0x80, 64, 0, 0]]);
  fx.set('which', 2);
  assert.deepEqual(fx.block([[0x90, 67, 100, 0], [0x90, 60, 100, 1], [0x90, 64, 100, 2], [0x80, 64, 0, 3]]),
    [[0x90, 67, 100, 0], [0x80, 67, 0, 1], [0x90, 60, 100, 1], [0x80, 60, 0, 2], [0x90, 64, 100, 2], [0x80, 64, 0, 3], [0x90, 60, 100, 3]]);
  assert.deepEqual(fx.block([[0x80, 60, 0, 0], [0x80, 67, 0, 1]]), [[0x80, 60, 0, 0], [0x90, 67, 100, 0], [0x80, 67, 0, 1]]);
  // Silence when it is let go: the other held keys stay quiet.
  fx.set('which', 0);
  fx.set('takesOver', 0);
  assert.deepEqual(fx.block([[0x90, 60, 100, 0], [0x90, 64, 100, 1], [0x80, 60, 0, 2], [0x80, 64, 0, 3]]), [[0x90, 60, 100, 0], [0x80, 60, 0, 2]]);
  fx.set('takesOver', 1);
  // Octaves move the note, as far as fits on the keyboard, and a change while a note sounds still ends
  // the note that was sent. Each channel has its own note.
  fx.set('octaves', -1);
  assert.deepEqual(fx.block([[0x90, 60, 100, 0], [0x91, 5, 100, 1]]), [[0x90, 48, 100, 0], [0x91, 5, 100, 1]]);
  fx.set('octaves', 2);
  assert.deepEqual(fx.block([[0x80, 60, 0, 0], [0x81, 5, 0, 1], [0x90, 120, 100, 2], [0x80, 120, 0, 3]]),
    [[0x80, 48, 0, 0], [0x81, 5, 0, 1], [0x90, 120, 100, 2], [0x80, 120, 0, 3]]);
  fx.set('octaves', 0);
  // Pressure goes with the sounding key only; controllers and bends pass; all notes off clears what is held.
  assert.deepEqual(fx.block([[0x90, 60, 100, 0], [0x90, 64, 100, 0], [0xa0, 60, 40, 1], [0xa0, 64, 40, 2], [0xb0, 1, 64, 3], [0xe0, 0, 70, 4]]),
    [[0x90, 60, 100, 0], [0xa0, 60, 40, 1], [0xb0, 1, 64, 3], [0xe0, 0, 70, 4]]);
  assert.deepEqual(fx.block([[0xb0, 123, 0, 0], [0x80, 60, 0, 1], [0x80, 64, 0, 2]]), [[0xb0, 123, 0, 0]]);
});

test('Lay back: every note comes late by a fixed and a loose amount, ends as late as it began, and chords stay together', async () => {
  const fx = await load('lay-back');
  assert.deepEqual(fx.params.map((p) => p.id), ['late', 'loose', 'chords']);
  assert.equal(fx.params[0].unit, 'ms');
  assert.deepEqual(fx.params[2].choices, ['Every note for itself', 'Stay together']);
  // 10 ms at 48 kHz is 480 samples: the note starts later in this block and ends in the next.
  // Everything that is not a note passes as it comes.
  fx.set('late', 10);
  assert.deepEqual(fx.block([[0x90, 60, 100, 0], [0xb0, 1, 64, 5], [0x80, 60, 0, 100]]), [[0xb0, 1, 64, 5], [0x90, 60, 100, 480]]);
  assert.deepEqual(fx.block([]), [[0x80, 60, 0, 68]]);
  // A note that starts and stops on the same sample still starts first.
  assert.deepEqual(fx.block([[0x90, 62, 100, 0], [0x80, 62, 0, 0]]), [[0x90, 62, 100, 480], [0x80, 62, 0, 480]]);
  // A change of "late" while a key is down does not move its end.
  fx.block([[0x91, 40, 90, 0]]);
  fx.set('late', 0);
  assert.deepEqual(fx.block([[0x81, 40, 0, 10]]), [[0x81, 40, 0, 490]]);
  // With nothing set it passes notes as they come.
  assert.deepEqual(fx.block([[0x90, 60, 100, 3], [0x80, 60, 0, 9]]), [[0x90, 60, 100, 3], [0x80, 60, 0, 9]]);
  // Loose: each note is late by its own amount, up to 5 ms (240 samples) here, and ends as late.
  fx.set('loose', 5);
  fx.set('chords', 0);
  const starts = [];
  for (let i = 0; i < 40; ++i) {
    const out = fx.block([[0x90, 60, 100, 0], [0x80, 60, 0, 200]]);
    assert.deepEqual(out.map((m) => m[0]), [0x90, 0x80]);
    assert.equal(out[1][3] - out[0][3], 200, 'the note keeps its length');
    assert.ok(out[0][3] >= 0 && out[0][3] <= 240);
    starts.push(out[0][3]);
  }
  assert.ok(new Set(starts).size > 20, 'the amounts differ');
  assert.ok(Math.max(...starts) > 150 && Math.min(...starts) < 90, 'and cover the range');
  // The notes of a chord each go their own way, or stay together.
  let apart = 0;
  for (let i = 0; i < 20; ++i) {
    const on = fx.block([[0x90, 60, 100, 0], [0x90, 64, 100, 1], [0x90, 67, 100, 2]]);
    // Each key's lateness is where it came out less where it went in (samples 0, 1 and 2).
    apart += new Set(on.map((m) => m[3] - [60, 64, 67].indexOf(m[1]))).size > 1 ? 1 : 0;
    fx.block([[0x80, 60, 0, 0], [0x80, 64, 0, 0], [0x80, 67, 0, 0]]);
    fx.block([]);
  }
  assert.ok(apart > 15, 'for itself, the notes of a chord spread');
  fx.set('chords', 1);
  for (let i = 0; i < 20; ++i) {
    const on = fx.block([[0x90, 60, 100, 0], [0x90, 64, 100, 1], [0x90, 67, 100, 2]]);
    assert.deepEqual(on.map((m) => m[1]), [60, 64, 67]);
    assert.deepEqual(on.map((m) => m[3] - on[0][3]), [0, 1, 2], 'together, they keep their places');
    fx.block([[0x80, 60, 0, 0], [0x80, 64, 0, 0], [0x80, 67, 0, 0]]);
    fx.block([]);
  }
  // All notes off takes back a note that has not started yet; its note-off still passes.
  fx.set('loose', 0);
  fx.set('late', 20);
  assert.deepEqual(fx.block([[0x90, 60, 100, 0], [0xb0, 123, 0, 10]]), [[0xb0, 123, 0, 10]]);
  assert.deepEqual(fx.block([]), []);
});

test('Euclid: held keys play on hits spread evenly over the steps of the clock, and stop with the keys', async () => {
  const fx = await load('euclid');
  assert.deepEqual(fx.params.map((p) => p.id), ['hits', 'steps', 'rotate', 'rate', 'gate']);
  // At 120 BPM and 48 kHz a sixteenth is 6000 samples, so 48000 samples are eight steps.
  // 3 over 8 is the tresillo: steps 0, 3 and 6. Each note lasts half a step. The key itself is not passed on.
  const bar = (messages, quarter = 0, playing = 1) => fx.block(messages, 48000, [120, quarter, playing]);
  const starts = (out) => out.filter((m) => (m[0] & 0xf0) === 0x90).map((m) => m[3]);
  let out = bar([[0x90, 60, 100, 0]]);
  assert.deepEqual(out, [[0x90, 60, 100, 0], [0x80, 60, 0, 3000], [0x90, 60, 100, 18000], [0x80, 60, 0, 21000], [0x90, 60, 100, 36000], [0x80, 60, 0, 39000]]);
  // The rhythm sits on the clock: the next two beats are the same, and a block that starts between steps
  // waits for the next one.
  assert.deepEqual(starts(bar([], 2)), [0, 18000, 36000]);
  assert.deepEqual(starts(fx.block([], 12000, [120, 4.625, 1])), [3000]);
  // A chord plays on every hit, each key as hard as it was pressed, and a key pressed after a hit in
  // the same block waits for the next.
  out = bar([[0x90, 64, 80, 100]], 8);
  assert.deepEqual(out.filter((m) => m[0] === 0x90).map((m) => [m[1], m[2], m[3]]),
    [[60, 100, 0], [60, 100, 18000], [64, 80, 18000], [60, 100, 36000], [64, 80, 36000]]);
  // Keys up: nothing more starts, and nothing is left sounding.
  out = bar([[0x80, 60, 0, 0], [0x80, 64, 0, 0]], 10);
  assert.deepEqual(out, []);
  // Other rhythms: 5 over 8 is the cinquillo, 4 over 16 four on the floor in sixteenths, and more hits
  // than steps is every step.
  const rhythm = (hits, steps, rotate = 0) => {
    fx.set('hits', hits);
    fx.set('steps', steps);
    fx.set('rotate', rotate);
    const on = starts(fx.block([[0x90, 60, 100, 0]], 6000 * steps, [120, 0, 1])).map((f) => f / 6000);
    fx.block([[0x80, 60, 0, 0]], 6000 * steps, [120, steps / 4, 1]);
    return on;
  };
  assert.deepEqual(rhythm(5, 8), [0, 2, 4, 5, 7]);
  assert.deepEqual(rhythm(4, 16), [0, 4, 8, 12]);
  assert.deepEqual(rhythm(9, 4), [0, 1, 2, 3]);
  assert.equal(rhythm(7, 12).length, 7);
  assert.equal(rhythm(5, 16).length, 5);
  // Rotate starts the rhythm on a later step of it.
  assert.deepEqual(rhythm(3, 8, 3), [0, 3, 5]);
  // Step: in eighths the tresillo takes twice as long. Gate 1 holds each note until the next hit.
  fx.set('hits', 3);
  fx.set('steps', 8);
  fx.set('rotate', 0);
  fx.set('rate', 1);
  fx.set('gate', 1);
  out = fx.block([[0x90, 60, 100, 0]], 96000, [120, 0, 1]);
  assert.deepEqual(out, [[0x90, 60, 100, 0], [0x80, 60, 0, 12000], [0x90, 60, 100, 36000], [0x80, 60, 0, 48000], [0x90, 60, 100, 72000], [0x80, 60, 0, 84000]]);
  fx.block([[0x80, 60, 0, 0]], 512, [120, 4, 1]);
  fx.set('rate', 3);
  fx.set('gate', 0.5);
  // With the clock stopped the rhythm starts on the first key, wherever in the block that is.
  out = fx.block([[0x90, 62, 90, 200]], 24000, [120, 7.3, 0]);
  assert.deepEqual(out, [[0x90, 62, 90, 200], [0x80, 62, 0, 3200], [0x90, 62, 90, 18200], [0x80, 62, 0, 21200]]);
  assert.deepEqual(starts(fx.block([], 24000, [120, 7.3, 0])), [12200]);
  // All notes off lets go of the keys and ends what sounds; other messages pass.
  fx.block([[0x80, 62, 0, 0]], 512, [120, 0, 0]);
  fx.set('rate', 0);
  assert.deepEqual(fx.block([[0x90, 60, 100, 0]], 512, [120, 0, 1]), [[0x90, 60, 100, 0]]);
  out = fx.block([[0xb0, 1, 64, 5], [0xb0, 123, 0, 10]], 512, [120, 512 / 24000, 1]);
  assert.deepEqual(out, [[0xb0, 1, 64, 5], [0x80, 60, 0, 10], [0xb0, 123, 0, 10]]);
  assert.deepEqual(fx.block([], 48000, [120, 2, 1]), []);
});

test('Accent: notes on the strong steps of the clock play harder, the rest softer, and a stopped clock leaves them alone', async () => {
  const fx = await load('accent');
  assert.deepEqual(fx.params.map((p) => p.id), ['rate', 'group', 'first', 'harder', 'softer']);
  // At 120 BPM and 48 kHz a sixteenth is 6000 samples. As it starts, every fourth sixteenth is strong:
  // 80 goes halfway to 127 on the beat and loses 0.8 * 0.3 of itself between beats.
  const bar = (messages, quarter = 0, playing = 1) => fx.block(messages, 48000, [120, quarter, playing]);
  const hard = (out) => out.filter((m) => m[0] === 0x90).map((m) => m[2]);
  const sixteenths = [0, 1, 2, 3, 4, 5, 6, 7].map((i) => [0x90, 60 + i, 80, i * 6000]);
  let out = bar(sixteenths);
  assert.deepEqual(hard(out), [104, 61, 61, 61, 104, 61, 61, 61]);
  // Keys, places and everything that is not a note-on stay as they were.
  assert.deepEqual(out.map((m) => [m[1], m[3]]), sixteenths.map((m) => [m[1], m[3]]));
  assert.deepEqual(bar([[0x80, 60, 64, 10], [0xb0, 1, 99, 20], [0x90, 61, 0, 30]], 2), [[0x80, 60, 64, 10], [0xb0, 1, 99, 20], [0x90, 61, 0, 30]]);
  // The steps sit on the clock, wherever a block starts: at quarter 0.75 the beat is 6000 samples in.
  assert.deepEqual(hard(bar([[0x90, 60, 80, 0], [0x90, 60, 80, 6000]], 0.75)), [61, 104]);
  // A note a little early or late still counts as on its step; halfway between two it is on neither.
  assert.deepEqual(hard(bar([[0x90, 60, 80, 1200], [0x90, 60, 80, 22900], [0x90, 60, 80, 3000]])), [104, 104, 61]);
  // Every second quarter starting at the second one is the backbeat.
  fx.set('rate', 0);
  fx.set('group', 2);
  fx.set('first', 1);
  assert.deepEqual(hard(fx.block([0, 1, 2, 3].map((i) => [0x90, 60, 80, i * 24000]), 96000, [120, 0, 1])), [61, 104, 61, 104]);
  // Every third eighth, and how much harder and softer: all the way is 127, and never softer than 1.
  fx.set('rate', 1);
  fx.set('group', 3);
  fx.set('first', 0);
  fx.set('harder', 1);
  fx.set('softer', 1);
  assert.deepEqual(hard(fx.block([0, 1, 2, 3, 4, 5].map((i) => [0x90, 60, i ? 80 : 3, i * 12000]), 72000, [120, 0, 1])), [127, 16, 16, 127, 16, 16]);
  assert.deepEqual(hard(bar([[0x90, 60, 2, 12000]])), [1]);
  fx.set('harder', 0);
  fx.set('softer', 0);
  assert.deepEqual(hard(bar(sixteenths)), sixteenths.map(() => 80));
  // With the clock stopped there is no beat to go by.
  fx.set('harder', 1);
  assert.deepEqual(hard(bar([[0x90, 60, 80, 0]], 0, 0)), [80]);
});

test('Swing: notes on every second step of the clock come late and end as late, and the rest stay', async () => {
  const fx = await load('swing');
  assert.deepEqual(fx.params.map((p) => p.id), ['rate', 'amount']);
  // At 120 BPM and 48 kHz an eighth is 12000 samples. At 60 the off eighths come a fifth of an eighth late.
  const bar = (messages, quarter = 0, playing = 1) => fx.block(messages, 48000, [120, quarter, playing]);
  const eighths = [0, 1, 2, 3].flatMap((i) => [[0x90, 60 + i, 100, i * 12000], [0x80, 60 + i, 0, i * 12000 + 6000]]);
  const places = (out) => out.map((m) => [m[0], m[1], m[3]]);
  assert.deepEqual(places(bar(eighths)), [
    [0x90, 60, 0], [0x80, 60, 6000], [0x90, 61, 14400], [0x80, 61, 20400],
    [0x90, 62, 24000], [0x80, 62, 30000], [0x90, 63, 38400], [0x80, 63, 44400]]);
  // The steps sit on the clock: a block that starts on an off eighth swings its first note.
  assert.deepEqual(places(fx.block([[0x90, 60, 100, 0], [0x80, 60, 0, 100]], 12000, [120, 4.5, 1])), [[0x90, 60, 2400], [0x80, 60, 2500]]);
  // A note that would land past the end of the block comes in the next one, and its end follows it.
  assert.deepEqual(fx.block([[0x90, 60, 100, 11000]], 12000, [120, 0, 1]), []);
  assert.deepEqual(places(fx.block([[0x80, 60, 0, 500]], 12000, [120, 0.5, 1])), [[0x90, 60, 1400], [0x80, 60, 2900]]);
  // Triplet swing: the off eighth falls two thirds of the way through the pair.
  fx.set('amount', 66.6667);
  assert.deepEqual(bar([[0x90, 60, 100, 12000]]).map((m) => m[3]), [16000]);
  bar([[0x80, 60, 0, 0]], 2);
  // 50 is straight.
  fx.set('amount', 50);
  assert.deepEqual(places(bar(eighths)), eighths.map((m) => [m[0], m[1], m[3]]));
  // Sixteenths: every second sixteenth moves, and eighths are all on the beat now. A note between
  // two steps is on neither and stays.
  fx.set('rate', 1);
  fx.set('amount', 60);
  const starts = (out) => out.filter((m) => m[0] === 0x90).map((m) => m[3]);
  assert.deepEqual(starts(bar([0, 1, 2, 3].map((i) => [0x90, 60 + i, 100, i * 6000]))), [0, 7200, 12000, 19200]);
  bar([0, 1, 2, 3].map((i) => [0x80, 60 + i, 0, 0]), 2);
  assert.deepEqual(starts(bar([[0x90, 60, 100, 12000], [0x90, 61, 100, 9000]])), [9000, 12000]);
  bar([[0x80, 60, 0, 0], [0x80, 61, 0, 0]], 2);
  // Other messages pass as they come, and with the clock stopped so do notes.
  assert.deepEqual(bar([[0xb0, 1, 64, 6000]]), [[0xb0, 1, 64, 6000]]);
  assert.deepEqual(starts(bar([[0x90, 60, 100, 6000]], 0, 0)), [6000]);
});

test('In key: every note gets others so many steps of the key away, which end with it', async () => {
  const fx = await load('in-key');
  assert.deepEqual(fx.params.map((p) => p.id), ['first', 'second', 'level', 'played']);
  const notes = (out) => out.map((m) => [m[0], m[1], m[2]]);
  // With no key the steps are C major's: a third above C is E, above D is F. The added note is softer.
  assert.deepEqual(notes(fx.block([[0x90, 60, 100, 5]])), [[0x90, 60, 100], [0x90, 64, 80]]);
  assert.deepEqual(fx.block([[0x80, 60, 0, 9]]), [[0x80, 60, 0, 9], [0x80, 64, 0, 9]]);
  assert.deepEqual(notes(fx.block([[0x90, 62, 100], [0x80, 62, 0, 10]])), [[0x90, 62, 100], [0x90, 65, 80], [0x80, 62, 0], [0x80, 65, 0]]);
  // In D major (root 2) a third above D is F sharp.
  fx.harmony(2, 0xab5);
  assert.deepEqual(notes(fx.block([[0x90, 62, 100], [0x80, 62, 0, 10]])), [[0x90, 62, 100], [0x90, 66, 80], [0x80, 62, 0], [0x80, 66, 0]]);
  // A note outside the key still gets a voice inside it: the second note of D major above C is D.
  assert.deepEqual(notes(fx.block([[0x90, 60, 100], [0x80, 60, 0, 10]])).filter((m) => m[0] === 0x90), [[0x90, 60, 100], [0x90, 62, 80]]);
  // Two voices, one below: a sixth below D in D major is F sharp, and 7 steps is the octave.
  fx.set('first', -5);
  fx.set('second', 7);
  fx.set('level', 0.5);
  assert.deepEqual(notes(fx.block([[0x90, 62, 100]])), [[0x90, 62, 100], [0x90, 54, 50], [0x90, 74, 50]]);
  // The key changes while the note is held: the voices that started still end.
  fx.harmony(0, 0xab5);
  assert.deepEqual(notes(fx.block([[0x80, 62, 0]])), [[0x80, 62, 0], [0x80, 54, 0], [0x80, 74, 0]]);
  // Only the harmony: the note played is left out, and its end still passes.
  fx.set('played', 0);
  fx.set('second', 0);
  fx.set('first', 2);
  assert.deepEqual(notes(fx.block([[0x90, 60, 100], [0x80, 60, 0, 10]])), [[0x90, 64, 50], [0x80, 60, 0], [0x80, 64, 0]]);
  // Off the top of the keyboard there is no voice; other messages pass; all notes off ends the voices.
  fx.set('played', 1);
  assert.deepEqual(notes(fx.block([[0x90, 127, 100], [0x80, 127, 0, 10]])), [[0x90, 127, 100], [0x80, 127, 0]]);
  fx.block([[0x90, 60, 100]]);
  assert.deepEqual(notes(fx.block([[0xb0, 123, 0], [0xe0, 0, 64, 3]])), [[0x80, 64, 0], [0xb0, 123, 0], [0xe0, 0, 64]]);
  assert.deepEqual(notes(fx.block([[0x80, 60, 0]])), [[0x80, 60, 0]]);
});

test('Legato: a note is held until the next one starts and a little longer, and the last one ends by itself', async () => {
  const fx = await load('legato');
  assert.deepEqual(fx.params.map((p) => p.id), ['overlap', 'longest']);
  // At 48 kHz the overlap of 20 ms is 960 samples. A short note, a gap, then the next: the first ends
  // 960 samples after the second begins.
  const block = (messages, frames = 12000) => fx.block(messages, frames);
  assert.deepEqual(block([[0x90, 60, 100, 0], [0x80, 60, 0, 2000]]), [[0x90, 60, 100, 0]]);
  assert.deepEqual(block([]), []);
  assert.deepEqual(block([[0x90, 62, 90, 3000], [0x80, 62, 0, 5000]]), [[0x90, 62, 90, 3000], [0x80, 60, 0, 3960]]);
  // An overlap that runs past the end of the block ends in the next one.
  assert.deepEqual(block([[0x90, 64, 90, 11500]]), [[0x90, 64, 90, 11500]]);
  assert.deepEqual(block([]), [[0x80, 62, 0, 460]]);
  // Notes that end where the next begins, as drawn end to end in a clip.
  assert.deepEqual(block([[0x80, 64, 0, 6000], [0x90, 65, 90, 6000]]), [[0x90, 65, 90, 6000], [0x80, 64, 0, 6960]]);
  // A key still down is the player's own legato and is left alone; it ends after the next note once let go.
  assert.deepEqual(block([[0x90, 67, 90, 100]]), [[0x90, 67, 90, 100]]);
  assert.deepEqual(block([[0x80, 65, 0, 0], [0x80, 67, 0, 10], [0x90, 69, 90, 1000]]), [[0x90, 69, 90, 1000], [0x80, 65, 0, 1960], [0x80, 67, 0, 1960]]);
  // The same key again ends its old note first.
  assert.deepEqual(block([[0x80, 69, 0, 0], [0x90, 69, 80, 500]]), [[0x80, 69, 0, 500], [0x90, 69, 80, 500]]);
  // With nothing after it a note ends after the longest wait: 2 s is 96000 samples after the key came up.
  assert.deepEqual(fx.block([[0x80, 69, 0, 1000]], 48000), []);
  assert.deepEqual(fx.block([], 48000), []);
  assert.deepEqual(fx.block([], 48000), [[0x80, 69, 0, 1000]]);
  // No overlap: the old note ends as the new one begins. Other messages pass, and all notes off ends
  // what is being kept.
  fx.set('overlap', 0);
  block([[0x90, 60, 100, 0], [0x80, 60, 0, 10]]);
  assert.deepEqual(block([[0x90, 62, 100, 700], [0x80, 62, 0, 900]]), [[0x90, 62, 100, 700], [0x80, 60, 0, 700]]);
  assert.deepEqual(block([[0xb0, 1, 5, 3], [0xb0, 123, 0, 20]]), [[0xb0, 1, 5, 3], [0x80, 62, 0, 20], [0xb0, 123, 0, 20]]);
  assert.deepEqual(fx.block([], 480000), []);
  // What is sent is in the order it sounds: an end left over from the block before comes ahead of a
  // note that starts later in this one.
  const again = await load('legato');
  again.block([[0x90, 60, 100, 0], [0x80, 60, 0, 10]], 12000);
  again.block([[0x90, 62, 100, 11900], [0x80, 62, 0, 11950]], 12000);
  assert.deepEqual(again.block([[0x90, 64, 100, 5000]], 12000), [[0x80, 60, 0, 860], [0x90, 64, 100, 5000], [0x80, 62, 0, 5960]]);
});

test('Pedal: one low note sounds from the first key to the last, at the root of the key or a note of your choice', async () => {
  const fx = await load('pedal');
  assert.deepEqual(fx.params.map((p) => p.id), ['note', 'octave', 'level']);
  // With no key the root counts as C: C2 is 36. It comes ahead of the first key, softer than it.
  assert.deepEqual(fx.block([[0x90, 60, 100, 5]]), [[0x90, 36, 80, 5], [0x90, 60, 100, 5]]);
  // More keys do not start it again, and it stays until the last key is up.
  assert.deepEqual(fx.block([[0x90, 64, 90, 0], [0x80, 60, 0, 10]]), [[0x90, 64, 90, 0], [0x80, 60, 0, 10]]);
  assert.deepEqual(fx.block([[0x80, 64, 0, 7]]), [[0x80, 64, 0, 7], [0x80, 36, 0, 7]]);
  // In D the pedal is D2. When the key of the music changes under held keys, the next key moves it.
  fx.harmony(2, 0xab5);
  assert.deepEqual(fx.block([[0x90, 62, 100, 0]]), [[0x90, 38, 80, 0], [0x90, 62, 100, 0]]);
  fx.harmony(7, 0xab5);
  assert.deepEqual(fx.block([[0x90, 67, 50, 3]]), [[0x80, 38, 0, 3], [0x90, 43, 40, 3], [0x90, 67, 50, 3]]);
  assert.deepEqual(fx.block([[0x80, 62, 0, 0], [0x80, 67, 0, 1]]), [[0x80, 62, 0, 0], [0x80, 67, 0, 1], [0x80, 43, 0, 1]]);
  // A note of your choice, another octave and level: A1 is 33.
  fx.set('note', 10);
  fx.set('octave', 1);
  fx.set('level', 1);
  assert.deepEqual(fx.block([[0x90, 60, 100, 0]]), [[0x90, 33, 100, 0], [0x90, 60, 100, 0]]);
  // Other messages pass, and all notes off lets go of the pedal.
  assert.deepEqual(fx.block([[0xe0, 0, 64, 2], [0xb0, 123, 0, 9]]), [[0xe0, 0, 64, 2], [0x80, 33, 0, 9], [0xb0, 123, 0, 9]]);
  assert.deepEqual(fx.block([[0x80, 60, 0, 0]]), [[0x80, 60, 0, 0]]);
});

test('Mirror: the keyboard turned upside down around one note, kept to the key or sounding with the notes played', async () => {
  const fx = await load('mirror');
  assert.deepEqual(fx.params.map((p) => p.id), ['middle', 'inKey', 'plays']);
  // Around D4 (62) a key two above plays the note two below, and the middle note stays.
  assert.deepEqual(fx.block([[0x90, 64, 100, 5], [0x90, 62, 90, 6]]), [[0x90, 60, 100, 5], [0x90, 62, 90, 6]]);
  assert.deepEqual(fx.block([[0x80, 64, 0, 1], [0x80, 62, 0, 2]]), [[0x80, 60, 0, 1], [0x80, 62, 0, 2]]);
  // A C major chord around middle C comes out as F minor's notes: C, A flat, F.
  fx.set('middle', 60);
  assert.deepEqual(fx.block([[0x90, 60, 100, 0], [0x90, 64, 100, 0], [0x90, 67, 100, 0]]), [[0x90, 60, 100, 0], [0x90, 56, 100, 0], [0x90, 53, 100, 0]]);
  // A note-off ends the note its key started, even when the middle has moved since.
  fx.set('middle', 62);
  assert.deepEqual(fx.block([[0x80, 64, 0, 3], [0x80, 67, 0, 4], [0x80, 60, 0, 5]]), [[0x80, 56, 0, 3], [0x80, 53, 0, 4], [0x80, 60, 0, 5]]);
  // Kept to C major around middle C: A flat (56) moves down to G (55), and notes already in the key stay.
  fx.set('middle', 60);
  fx.set('inKey', 1);
  fx.harmony(0, 0xab5);
  assert.deepEqual(fx.block([[0x90, 64, 100, 0], [0x90, 67, 100, 1]]), [[0x90, 55, 100, 0], [0x90, 53, 100, 1]]);
  assert.deepEqual(fx.block([[0x80, 64, 0, 0], [0x80, 67, 0, 1]]), [[0x80, 55, 0, 0], [0x80, 53, 0, 1]]);
  // The key is counted from its root: in D major the mirror of G is F, which moves down to E (52).
  fx.harmony(2, 0xab5);
  assert.deepEqual(fx.block([[0x90, 67, 100, 0], [0x80, 67, 0, 1]]), [[0x90, 52, 100, 0], [0x80, 52, 0, 1]]);
  // With no key on the clock nothing is moved.
  fx.harmony(0, 0);
  assert.deepEqual(fx.block([[0x90, 64, 100, 0], [0x80, 64, 0, 9]]), [[0x90, 56, 100, 0], [0x80, 56, 0, 9]]);
  // Both: the note played and its mirror, and the middle note only once.
  fx.set('inKey', 0);
  fx.set('plays', 1);
  assert.deepEqual(fx.block([[0x90, 65, 80, 0], [0x90, 60, 70, 2]]), [[0x90, 65, 80, 0], [0x90, 55, 80, 0], [0x90, 60, 70, 2]]);
  // Pressure on a key goes to both of its notes, and a key struck twice ends its first notes.
  assert.deepEqual(fx.block([[0xa0, 65, 40, 0], [0x90, 65, 90, 4]]), [[0xa0, 65, 40, 0], [0xa0, 55, 40, 0], [0x80, 65, 0, 4], [0x80, 55, 0, 4], [0x90, 65, 90, 4], [0x90, 55, 90, 4]]);
  // Other messages pass, and all notes off ends what is sounding.
  assert.deepEqual(fx.block([[0xe0, 0, 64, 2], [0xb0, 123, 0, 9]]), [[0xe0, 0, 64, 2], [0x80, 60, 0, 9], [0x80, 65, 0, 9], [0x80, 55, 0, 9], [0xb0, 123, 0, 9]]);
  assert.deepEqual(fx.block([[0x80, 65, 0, 0]]), []);
  // A mirror that would fall off the keyboard plays nothing.
  fx.set('plays', 0);
  fx.set('middle', 24);
  assert.deepEqual(fx.block([[0x90, 100, 100, 0], [0x80, 100, 0, 5]]), []);
});

test('Bounce: a note comes again like a dropped ball, sooner and softer each time, in the order it sounds', async () => {
  const fx = await load('bounce');
  assert.deepEqual(fx.params.map((p) => p.id), ['first', 'bounces', 'springy', 'fade']);
  fx.set('first', 250);
  fx.set('bounces', 3);
  fx.set('springy', 0.5);
  fx.set('fade', 0.5);
  // 250 ms is 12000 samples: bounces at 12000, 18000 and 21000, each half as loud and held for half the next gap.
  assert.deepEqual(fx.block([[0x90, 60, 100, 0], [0x80, 60, 0, 100]], 24000), [
    [0x90, 60, 100, 0], [0x80, 60, 0, 100],
    [0x90, 60, 50, 12000], [0x80, 60, 0, 15000],
    [0x90, 60, 25, 18000], [0x80, 60, 0, 19500],
    [0x90, 60, 12, 21000], [0x80, 60, 0, 21750],
  ]);
  // Across blocks the bounces arrive where they fall, and a note played meanwhile takes its place among them.
  assert.deepEqual(fx.block([[0x90, 64, 80, 500]], 12000), [[0x90, 64, 80, 500]]);
  assert.deepEqual(fx.block([[0x90, 67, 100, 400], [0x80, 64, 0, 600]], 12000), [[0x90, 67, 100, 400], [0x90, 64, 40, 500], [0x80, 64, 0, 600], [0x80, 64, 0, 3500], [0x90, 64, 20, 6500], [0x80, 64, 0, 8000], [0x90, 64, 10, 9500], [0x80, 64, 0, 10250]]);
  // A bounce softer than the softest note is left out: 3 fades to 1.5, then to nothing.
  fx.block([[0x80, 67, 0, 0]], 48000);
  assert.deepEqual(fx.block([], 48000), []);
  assert.deepEqual(fx.block([[0x90, 72, 3, 0]], 24000), [[0x90, 72, 3, 0], [0x90, 72, 1, 12000], [0x80, 72, 0, 15000]]);
  // Other messages pass in their place, and all notes off stops the bounces still to come.
  assert.deepEqual(fx.block([[0x90, 60, 100, 0], [0xe0, 0, 64, 5], [0xb0, 123, 0, 9]], 24000).filter((m) => (m[0] & 0xf0) !== 0x80), [[0xe0, 0, 64, 5], [0xb0, 123, 0, 9]]);
});

test('Trill: a held key and the next note of the key take turns on the tempo, and stop with the key', async () => {
  const fx = await load('trill');
  assert.deepEqual(fx.params.map((p) => p.id), ['steps', 'rate', 'level', 'starts']);
  // At 120 a sixteenth is 6000 samples. C and the D above it take turns, the D a little softer.
  assert.deepEqual(fx.block([[0x90, 60, 100, 0]], 24000), [
    [0x90, 60, 100, 0],
    [0x80, 60, 0, 6000], [0x90, 62, 90, 6000],
    [0x80, 62, 0, 12000], [0x90, 60, 100, 12000],
    [0x80, 60, 0, 18000], [0x90, 62, 90, 18000],
  ]);
  // The turn at the start of the next block comes before the key coming up, which ends the note that sounds.
  assert.deepEqual(fx.block([[0x80, 60, 0, 100]], 24000), [[0x80, 62, 0, 0], [0x90, 60, 100, 0], [0x80, 60, 0, 100]]);
  assert.deepEqual(fx.block([], 24000), []);
  // The other note is a note of the key, counted from the key's root: in D major the note above E is F sharp.
  fx.harmony(2, 0xab5);
  assert.deepEqual(fx.block([[0x90, 64, 80, 10], [0x80, 64, 0, 7000]], 12000), [[0x90, 64, 80, 10], [0x80, 64, 0, 6010], [0x90, 66, 72, 6010], [0x80, 66, 0, 7000]]);
  fx.harmony(0, 0);
  // Below, faster, and starting on the other note: B under C, in thirty-seconds.
  fx.set('steps', -1);
  fx.set('rate', 4);
  fx.set('starts', 1);
  fx.set('level', 1);
  assert.deepEqual(fx.block([[0x90, 60, 100, 0], [0x80, 60, 0, 7000]], 12000), [[0x90, 59, 100, 0], [0x80, 59, 0, 3000], [0x90, 60, 100, 3000], [0x80, 60, 0, 6000], [0x90, 59, 100, 6000], [0x80, 59, 0, 7000]]);
  // Two keys trill together, each with its own neighbour, and a key that comes up on a turn does not take it.
  fx.set('steps', 1);
  fx.set('rate', 2);
  fx.set('starts', 0);
  assert.deepEqual(fx.block([[0x90, 60, 100, 0], [0x90, 64, 100, 0], [0x80, 60, 0, 6000]], 8000), [
    [0x90, 60, 100, 0], [0x90, 64, 100, 0],
    [0x80, 60, 0, 6000],
    [0x80, 64, 0, 6000], [0x90, 65, 100, 6000],
  ]);
  // Other messages pass in their place, and all notes off ends what is sounding.
  assert.deepEqual(fx.block([[0xe0, 0, 64, 5], [0xb0, 123, 0, 9]], 512), [[0xe0, 0, 64, 5], [0x80, 65, 0, 9], [0xb0, 123, 0, 9]]);
  assert.deepEqual(fx.block([[0x80, 64, 0, 0]], 24000), [[0x80, 64, 0, 0]]);
  // With nothing to trill to, the note plays as it is.
  fx.set('steps', 0);
  assert.deepEqual(fx.block([[0x90, 60, 100, 0], [0x80, 60, 0, 9000]], 12000), [[0x90, 60, 100, 0], [0x80, 60, 0, 9000]]);
});

test('the presets beside the effects name parameters the effect has, at values it takes', async () => {
  const folder = new URL('./modules/', import.meta.url);
  const files = readdirSync(folder).filter((f) => f.endsWith('.presets.json'));
  assert.ok(files.length >= 5);
  for (const file of files) {
    const name = file.replace('.presets.json', '');
    assert.ok(existsSync(new URL(`${name}.wasm`, folder)), `${file} is beside its effect`);
    const fx = await load(name);
    const { format, presets } = JSON.parse(readFileSync(new URL(file, folder), 'utf8'));
    assert.equal(format, 'signalbox-presets');
    assert.ok(presets.length >= 3, file);
    assert.equal(new Set(presets.map((p) => p.name)).size, presets.length, `${file}: every name once`);
    // The first one is the effect as it starts.
    assert.deepEqual(presets[0].values, {}, file);
    for (const preset of presets) {
      assert.match(preset.name, /^[^/\\:*?"<>|]{1,80}$/, `${file}: ${preset.name}`);
      for (const [id, value] of Object.entries(preset.values)) {
        const param = fx.params.find((p) => p.id === id);
        assert.ok(param, `${file}: ${preset.name} names ${id}`);
        assert.ok(value >= param.min && value <= param.max, `${file}: ${preset.name} sets ${id} to ${value}`);
        if (param.choices) assert.ok(Number.isInteger(value), `${file}: ${preset.name} picks a whole choice for ${id}`);
      }
    }
  }
});

test('Grace: a quick note of the key leads into each note, which comes as late as the grace note is long and ends as late', async () => {
  const fx = await load('grace');
  assert.deepEqual(fx.params.map((p) => p.id), ['from', 'length', 'level', 'on']);
  // With no key set it is C major: the note under middle C is B. It sounds at once, softer, for 60 ms
  // (2880 samples), and then the note played begins.
  assert.deepEqual(fx.block([[0x90, 60, 100, 5]]), [[0x90, 59, 70, 5]]);
  for (let i = 0; i < 4; i++) assert.deepEqual(fx.block([]), []);
  assert.deepEqual(fx.block([]), [[0x80, 59, 0, 325], [0x90, 60, 100, 325]]);
  // The key comes up and the note ends 60 ms after that, so it is as long as it was played.
  assert.deepEqual(fx.block([[0x80, 60, 0, 10]]), []);
  for (let i = 0; i < 4; i++) assert.deepEqual(fx.block([]), []);
  assert.deepEqual(fx.block([]), [[0x80, 60, 0, 330]]);
  // A short note keeps its length too, and everything comes out in the order it sounds.
  fx.set('length', 20);
  assert.deepEqual(fx.block([[0x90, 64, 80, 0], [0x80, 64, 0, 100]], 2048), [[0x90, 62, 56, 0], [0x80, 62, 0, 960], [0x90, 64, 80, 960], [0x80, 64, 0, 1060]]);
  // In D major the note under F sharp is E, and from above it is G; two away is A.
  fx.harmony(2, 0xab5);
  assert.deepEqual(fx.block([[0x90, 66, 100, 0], [0x80, 66, 0, 10]], 2048), [[0x90, 64, 70, 0], [0x80, 64, 0, 960], [0x90, 66, 100, 960], [0x80, 66, 0, 970]]);
  fx.set('from', 1);
  assert.deepEqual(fx.block([[0x90, 66, 100, 0], [0x80, 66, 0, 10]], 2048).slice(0, 1), [[0x90, 67, 70, 0]]);
  fx.set('from', 2);
  fx.set('level', 1);
  assert.deepEqual(fx.block([[0x90, 66, 100, 0], [0x80, 66, 0, 10]], 2048).slice(0, 1), [[0x90, 69, 100, 0]]);
  // A chord gets a grace note on each of its notes.
  fx.set('from', -1);
  assert.deepEqual(fx.block([[0x90, 62, 90, 0], [0x90, 66, 90, 0], [0x80, 62, 0, 50], [0x80, 66, 0, 50]], 2048), [
    [0x90, 61, 90, 0], [0x90, 64, 90, 0], [0x80, 61, 0, 960], [0x90, 62, 90, 960], [0x80, 64, 0, 960], [0x90, 66, 90, 960], [0x80, 62, 0, 1010], [0x80, 66, 0, 1010],
  ]);
  // Only the first of a phrase: a note played while another key is down comes plain and on time.
  fx.set('on', 1);
  assert.deepEqual(fx.block([[0x90, 62, 90, 0], [0x90, 64, 90, 1500], [0x80, 62, 0, 1600]], 2048), [
    [0x90, 61, 90, 0], [0x80, 61, 0, 960], [0x90, 62, 90, 960], [0x90, 64, 90, 1500],
  ]);
  assert.deepEqual(fx.block([[0x80, 64, 0, 0]], 2048), [[0x80, 64, 0, 0], [0x80, 62, 0, 512]]);
  // Where there is no note of the key to come from, the note plays as it is.
  fx.set('on', 0);
  fx.set('from', -3);
  assert.deepEqual(fx.block([[0x90, 1, 90, 0], [0x80, 1, 0, 5]]), [[0x90, 1, 90, 0], [0x80, 1, 0, 5]]);
  // Other messages pass on time, and all notes off stops a note that has not begun yet.
  fx.set('from', -1);
  assert.deepEqual(fx.block([[0x90, 62, 90, 0], [0xe0, 0, 64, 3], [0xb0, 123, 0, 9]], 2048), [[0x90, 61, 90, 0], [0xe0, 0, 64, 3], [0xb0, 123, 0, 9], [0x80, 61, 0, 960]]);
  assert.deepEqual(fx.block([[0x80, 62, 0, 0]], 2048), [[0x80, 62, 0, 0]]);
});

test('Voices: no more than so many notes sound at once, and one that is sounding gives way to a new one', async () => {
  const fx = await load('voices');
  assert.deepEqual(fx.params.map((p) => p.id), ['voices', 'gives']);
  fx.set('voices', 2);
  // Two notes sound; the third ends the oldest first.
  assert.deepEqual(fx.block([[0x90, 60, 100, 0], [0x90, 64, 90, 1]]), [[0x90, 60, 100, 0], [0x90, 64, 90, 1]]);
  assert.deepEqual(fx.block([[0x90, 67, 80, 5]]), [[0x80, 60, 0, 5], [0x90, 67, 80, 5]]);
  // The key of the note that gave way comes up: nothing more to end. The others end as usual.
  assert.deepEqual(fx.block([[0x80, 60, 0, 0], [0x80, 64, 0, 1], [0x80, 67, 0, 2]]), [[0x80, 64, 0, 1], [0x80, 67, 0, 2]]);
  // A key struck again while it sounds is still one note, and becomes the newest.
  assert.deepEqual(fx.block([[0x90, 60, 100, 0], [0x90, 64, 100, 1], [0x90, 60, 100, 2], [0x90, 67, 100, 3]]), [
    [0x90, 60, 100, 0], [0x90, 64, 100, 1], [0x90, 60, 100, 2], [0x80, 64, 0, 3], [0x90, 67, 100, 3],
  ]);
  assert.deepEqual(fx.block([[0x80, 60, 0, 0], [0x80, 67, 0, 0], [0x80, 64, 0, 0]]), [[0x80, 60, 0, 0], [0x80, 67, 0, 0]]);
  // The lowest gives way, so the top of a chord is kept.
  fx.set('gives', 1);
  assert.deepEqual(fx.block([[0x90, 64, 100, 0], [0x90, 60, 100, 1], [0x90, 67, 100, 2]]), [[0x90, 64, 100, 0], [0x90, 60, 100, 1], [0x80, 60, 0, 2], [0x90, 67, 100, 2]]);
  assert.deepEqual(fx.block([[0x80, 64, 0, 0], [0x80, 60, 0, 0], [0x80, 67, 0, 0]]), [[0x80, 64, 0, 0], [0x80, 67, 0, 0]]);
  // The highest gives way, so the bass is kept.
  fx.set('gives', 2);
  assert.deepEqual(fx.block([[0x90, 48, 100, 0], [0x90, 72, 100, 1], [0x90, 60, 100, 2]]), [[0x90, 48, 100, 0], [0x90, 72, 100, 1], [0x80, 72, 0, 2], [0x90, 60, 100, 2]]);
  assert.deepEqual(fx.block([[0x80, 48, 0, 0], [0x80, 72, 0, 0], [0x80, 60, 0, 0]]), [[0x80, 48, 0, 0], [0x80, 60, 0, 0]]);
  // The new note is left out, and so is its note-off; once a key is up there is room again.
  fx.set('gives', 3);
  assert.deepEqual(fx.block([[0x90, 60, 100, 0], [0x90, 64, 100, 1], [0x90, 67, 100, 2], [0x80, 67, 0, 3]]), [[0x90, 60, 100, 0], [0x90, 64, 100, 1]]);
  assert.deepEqual(fx.block([[0x80, 60, 0, 0], [0x90, 67, 100, 1]]), [[0x80, 60, 0, 0], [0x90, 67, 100, 1]]);
  // Turned down to one voice while two sound: the next note ends both. The same key on another channel is another note.
  fx.set('gives', 0);
  fx.set('voices', 1);
  assert.deepEqual(fx.block([[0x91, 67, 100, 4]]), [[0x80, 64, 0, 4], [0x80, 67, 0, 4], [0x91, 67, 100, 4]]);
  // Other messages pass, and after all notes off nothing is counted as sounding.
  assert.deepEqual(fx.block([[0xe1, 0, 64, 0], [0xb1, 123, 0, 1], [0x91, 72, 100, 2]]), [[0xe1, 0, 64, 0], [0xb1, 123, 0, 1], [0x91, 72, 100, 2]]);
});

test('Run: the gap from the last note is filled with the notes of the key between, and the note played arrives at the end', async () => {
  const fx = await load('run');
  assert.deepEqual(fx.params.map((p) => p.id), ['rate', 'most', 'level', 'on']);
  const wait = () => assert.deepEqual(fx.block([], 4800), []);
  // The first note has nothing to run from.
  assert.deepEqual(fx.block([[0x90, 60, 100, 0]]), [[0x90, 60, 100, 0]]);
  wait();
  // C up to G in C major (no key set): D, E and F lead to it, a thirty-second each (3000 samples at
  // 120), softer, and the G arrives after them.
  assert.deepEqual(fx.block([[0x80, 60, 0, 0], [0x90, 67, 100, 100]], 16384), [
    [0x80, 60, 0, 0], [0x90, 62, 70, 100], [0x80, 62, 0, 3100], [0x90, 64, 70, 3100], [0x80, 64, 0, 6100],
    [0x90, 65, 70, 6100], [0x80, 65, 0, 9100], [0x90, 67, 100, 9100],
  ]);
  // The key comes up, and the note ends as late as it began.
  assert.deepEqual(fx.block([[0x80, 67, 0, 50]], 16384), [[0x80, 67, 0, 9050]]);
  // Down again: F, E and D on the way to C. At twice the tempo the run is twice as fast.
  assert.deepEqual(fx.block([[0x90, 60, 80, 0], [0x80, 60, 0, 10]], 16384, [240, 0, 1]), [
    [0x90, 65, 56, 0], [0x80, 65, 0, 1500], [0x90, 64, 56, 1500], [0x80, 64, 0, 3000],
    [0x90, 62, 56, 3000], [0x80, 62, 0, 4500], [0x90, 60, 80, 4500], [0x80, 60, 0, 4510],
  ]);
  // A neighbouring note has nothing between, and the same note again does not run.
  assert.deepEqual(fx.block([[0x90, 62, 80, 0], [0x80, 62, 0, 10]], 16384), [[0x90, 62, 80, 0], [0x80, 62, 0, 10]]);
  assert.deepEqual(fx.block([[0x90, 62, 80, 0], [0x80, 62, 0, 10]], 16384), [[0x90, 62, 80, 0], [0x80, 62, 0, 10]]);
  // "Most notes" keeps the ones nearest the note played: from D up to the C above, only A and B.
  fx.set('most', 2);
  fx.set('level', 1);
  assert.deepEqual(fx.block([[0x90, 72, 90, 0], [0x80, 72, 0, 10]], 16384), [
    [0x90, 69, 90, 0], [0x80, 69, 0, 3000], [0x90, 71, 90, 3000], [0x80, 71, 0, 6000], [0x90, 72, 90, 6000], [0x80, 72, 0, 6010],
  ]);
  // In D major the notes between D and A are E, F sharp and G. Rate 1/16 is 6000 samples a note.
  fx.harmony(2, 0xab5);
  fx.set('most', 6);
  fx.set('rate', 0);
  assert.deepEqual(fx.block([[0x90, 62, 90, 0], [0x80, 62, 0, 10]], 32768).slice(-2), [[0x90, 62, 90, 30000], [0x80, 62, 0, 30010]]);
  assert.deepEqual(fx.block([[0x90, 69, 90, 0], [0x80, 69, 0, 10]], 32768).filter((m) => (m[0] & 0xf0) === 0x90), [
    [0x90, 64, 90, 0], [0x90, 66, 90, 6000], [0x90, 67, 90, 12000], [0x90, 69, 90, 18000],
  ]);
  // The notes of a chord come together: they do not run into each other.
  wait();
  assert.deepEqual(fx.block([[0x90, 69, 90, 0], [0x90, 62, 90, 5], [0x90, 66, 90, 9]]), [[0x90, 69, 90, 0], [0x90, 62, 90, 5], [0x90, 66, 90, 9]]);
  assert.deepEqual(fx.block([[0x80, 69, 0, 0], [0x80, 62, 0, 0], [0x80, 66, 0, 0]]), [[0x80, 69, 0, 0], [0x80, 62, 0, 0], [0x80, 66, 0, 0]]);
  // "Notes joined to the last": a run only from a note whose key is still down.
  fx.set('on', 1);
  fx.set('rate', 2);
  wait();
  assert.deepEqual(fx.block([[0x90, 74, 90, 0]], 16384), [[0x90, 74, 90, 0]]);
  assert.deepEqual(fx.block([[0x90, 69, 90, 0], [0x80, 74, 0, 20]], 16384).filter((m) => (m[0] & 0xf0) === 0x90), [
    [0x90, 73, 90, 0], [0x90, 71, 90, 3000], [0x90, 69, 90, 6000],
  ]);
  // Other messages pass on time. All notes off stops the rest of a run and the note it led to;
  // the run's note that is sounding still ends.
  fx.set('on', 0);
  fx.block([[0x80, 69, 0, 0]], 16384);
  wait();
  assert.deepEqual(fx.block([[0x90, 74, 90, 0], [0xe0, 0, 64, 3], [0xb0, 123, 0, 9]], 16384), [
    [0x90, 71, 90, 0], [0xe0, 0, 64, 3], [0xb0, 123, 0, 9], [0x80, 71, 0, 3000],
  ]);
  assert.deepEqual(fx.block([[0x80, 74, 0, 0]], 16384), [[0x80, 74, 0, 0]]);
});
