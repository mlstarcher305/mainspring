// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync, existsSync } from 'node:fs';
import { join } from 'node:path';
import { withExtension, waitFor, trackNamed } from '../../tests/harness/extension.mjs';
import { parseDawproject, buildDawproject, wavInfo } from './dawproject.js';
import { readZip, writeZip, crc32 } from './zip.js';
import { parseXml, writeXml, el } from './xml.js';

const example = readFileSync(new URL('./example.dawproject', import.meta.url));

test('zip: reads back what it writes, stored and deflated', () => {
  const text = Buffer.from('hello '.repeat(500));
  const zip = writeZip([{ name: 'a.txt', data: text }, { name: 'dir/b.bin', data: Buffer.from([1, 2, 3]), store: true }]);
  const files = readZip(zip);
  assert.deepEqual([...files.keys()], ['a.txt', 'dir/b.bin']);
  assert.ok(files.get('a.txt').equals(text));
  assert.deepEqual([...files.get('dir/b.bin')], [1, 2, 3]);
  assert.ok(zip.length < text.length, 'the text was deflated');
  assert.equal(crc32(Buffer.from('123456789')), 0xcbf43926);
  assert.ok(writeZip([{ name: 'a.txt', data: text }]).equals(writeZip([{ name: 'a.txt', data: text }])), 'the same input gives the same bytes');
  assert.throws(() => readZip(Buffer.from('not a zip at all, just some text')), /not a zip file/);
});

test('xml: attributes, entities, comments and nesting', () => {
  const doc = parseXml(`<?xml version="1.0"?>\n<!-- note -->\n<A x="1 &amp; 2" y='&#65;&lt;'><B/><C k="v">text &gt; here</C><!-- <D/> --></A>`);
  assert.equal(doc.name, 'A');
  assert.deepEqual(doc.attrs, { x: '1 & 2', y: 'A<' });
  assert.deepEqual(doc.children.map((c) => c.name), ['B', 'C']);
  assert.equal(doc.children[1].text, 'text > here');
  const again = parseXml(writeXml(el('T', { name: 'a "b" <c>' }, [el('U', { n: 1 })])));
  assert.equal(again.attrs.name, 'a "b" <c>');
  assert.equal(again.children[0].attrs.n, '1');
  assert.throws(() => parseXml('<A><B></A>'), /does not close/);
});

test('the example reads back as it was written', () => {
  const song = parseDawproject(example);
  assert.equal(song.title, 'Signalbox example');
  assert.equal(song.bpm, 96);
  assert.deepEqual(song.tracks.map((t) => [t.name, t.kind, t.gain, t.pan]), [
    ['Bass line', 'midi', 0.9, 0],
    ['Pads', 'midi', 0.6, -0.2],
    ['Shaker', 'audio', 0.7, 0.3],
  ]);
  assert.equal(song.tracks[0].clips[0].notes.length, 16);
  assert.deepEqual(song.tracks[0].clips[0].notes[1], { start: 1.5, length: 0.5, pitch: 33, velocity: 0.8 });
  assert.deepEqual(song.tracks[2].clips.map((c) => c.start), [0, 4, 8, 12]);
  assert.equal(wavInfo(song.files.get('audio/shaker.wav')).seconds, 2.5);
});

test('a file the way other programs write it', () => {
  // Group tracks, decibel volume, clips inside clips, a clip that starts part
  // of the way into its notes, a lane in seconds, and audio that is not in the file.
  const project = `<?xml version="1.0" encoding="UTF-8"?>
<Project version="1.0">
  <Application name="Other DAW" version="9"/>
  <Transport><Tempo unit="bpm" value="120" id="t"/><TimeSignature numerator="3" denominator="4" id="s"/></Transport>
  <Structure>
    <Track contentType="tracks" id="g" name="Group">
      <Channel role="regular" id="gc"/>
      <Track contentType="notes" id="k" name="Keys">
        <Channel role="regular" id="kc"><Volume unit="decibel" value="-6" id="kv"/><Pan unit="linear" value="-1" id="kp"/><Mute value="true" id="km"/></Channel>
      </Track>
    </Track>
    <Track contentType="audio" id="a" name="Vox"><Channel role="regular" id="ac"/></Track>
    <Track contentType="audio notes" id="m" name="Master"><Channel role="master" id="mc"/></Track>
  </Structure>
  <Arrangement id="arr">
    <Lanes timeUnit="beats" id="l0">
      <Lanes track="k" id="l1">
        <Clips id="c1">
          <Clip time="4" duration="2" playStart="1" name="Riff">
            <Notes id="n1">
              <Note time="0" duration="0.5" key="60" vel="1"/>
              <Note time="1" duration="0.5" key="62" vel="0.5"/>
              <Note time="2.5" duration="4" key="64" vel="0.25"/>
              <Note time="9" duration="1" key="65" vel="0.25"/>
            </Notes>
          </Clip>
          <Clip time="8" duration="4">
            <Clips id="c2"><Clip time="1" duration="2"><Notes id="n2"><Note time="0.5" duration="1" key="72" vel="0.9"/></Notes></Clip></Clips>
          </Clip>
        </Clips>
      </Lanes>
      <Lanes track="a" timeUnit="seconds" id="l2">
        <Clips id="c3">
          <Clip time="2" duration="1" contentTimeUnit="seconds">
            <Clips id="c4"><Clip time="0" duration="1" contentTimeUnit="seconds"><Warps contentTimeUnit="seconds" timeUnit="beats"><Audio channels="1" duration="1" sampleRate="8000" id="au"><File path="audio/take.wav"/></Audio></Warps></Clip></Clips>
          </Clip>
          <Clip time="5" duration="1"><Audio channels="1" duration="1" sampleRate="8000" id="au2"><File path="/somewhere/else.wav" external="true"/></Audio></Clip>
        </Clips>
      </Lanes>
    </Lanes>
  </Arrangement>
</Project>`;
  const song = parseDawproject(writeZip([{ name: 'project.xml', data: project }, { name: 'audio/take.wav', data: Buffer.alloc(64), store: true }]));
  assert.equal(song.application, 'Other DAW');
  assert.deepEqual([song.bpm, song.numerator, song.denominator], [120, 3, 4]);
  assert.deepEqual(song.tracks.map((t) => t.name), ['Keys', 'Vox']);
  const keys = song.tracks[0];
  assert.ok(Math.abs(keys.gain - 0.501187) < 1e-5);
  assert.equal(keys.pan, -1);
  assert.equal(keys.muted, true);
  // playStart 1: the note at 0 is before the clip, the note at 1 is its first, the long one is cut at the clip end.
  assert.deepEqual(keys.clips[0], { start: 4, length: 2, name: 'Riff', notes: [
    { start: 0, length: 0.5, pitch: 62, velocity: 0.5 },
    { start: 1.5, length: 0.5, pitch: 64, velocity: 0.25 },
  ] });
  assert.deepEqual(keys.clips[1].notes, [{ start: 1.5, length: 1, pitch: 72, velocity: 0.9 }]);
  // Seconds at 120 BPM: 2 s is quarter 4, 1 s is 2 quarters.
  assert.deepEqual(song.tracks[1].clips.map((c) => [c.start, c.length, c.file]), [[4, 2, 'audio/take.wav']]);
  assert.equal(song.skipped.length, 1);
  assert.match(song.skipped[0], /else\.wav/);
});

test('tempo and meter changes are written and read back', () => {
  const song = {
    title: 'Changes', bpm: 100, numerator: 4, denominator: 4, tracks: [],
    tempos: [{ at: 0, bpm: 100, ramp: false }, { at: 8, bpm: 100, ramp: true }, { at: 16, bpm: 140, ramp: false }],
    meters: [{ bar: 1, numerator: 4, denominator: 4 }, { bar: 3, numerator: 7, denominator: 8 }, { bar: 5, numerator: 3, denominator: 4 }],
  };
  const back = parseDawproject(buildDawproject(song));
  assert.deepEqual(back.tempos, song.tempos);
  assert.deepEqual(back.meters, song.meters);
  assert.equal(back.bpm, 100);
  // 7/8 from bar 3 is quarter 8; 3/4 from bar 5 is two 7/8 bars (7 quarters) later.
  const xml = readZip(buildDawproject(song)).get('project.xml').toString('utf8');
  assert.match(xml, /<TimeSignaturePoint time="8" numerator="7" denominator="8"\/>/);
  assert.match(xml, /<TimeSignaturePoint time="15" numerator="3" denominator="4"\/>/);
  assert.match(xml, /<RealPoint time="8" value="100" interpolation="linear"\/>/);
  // A file whose first tempo point comes late starts at that tempo; one point alone is just the tempo.
  const late = buildDawproject({ ...song, meters: undefined, tempos: [{ at: 0, bpm: 90, ramp: false }, { at: 4, bpm: 90, ramp: false }] });
  const lateXml = readZip(late).get('project.xml').toString('utf8').replace('<RealPoint time="0" value="90" interpolation="hold"/>', '');
  const one = parseDawproject(writeZip([{ name: 'project.xml', data: lateXml }]));
  assert.equal(one.bpm, 90);
  assert.equal(one.tempos, undefined);
  assert.equal(one.meters, undefined);
});

test('refuses files that are not DAWproject', () => {
  assert.throws(() => parseDawproject(Buffer.from('MThd....')), /not a zip file/);
  assert.throws(() => parseDawproject(writeZip([{ name: 'readme.txt', data: 'hi' }])), /no project\.xml/);
});

test('the example imports as three tracks on a clock of its own', () =>
  withExtension('dawproject', {}, async ({ ms, dir }) => {
    const shaker = await waitFor(async () => {
      const t = await trackNamed(ms, 'Shaker');
      return t && t.clips.length === 4 ? t : null;
    }, 8000, 'the Shaker track');
    const bass = await trackNamed(ms, 'Bass line');
    const pads = await trackNamed(ms, 'Pads');
    const { clocks } = await ms.clocks.list();
    const clock = clocks.find((c) => c.id === bass.clock);
    assert.equal(clock.bpm, 96);
    assert.notEqual(clock.id, clocks[0].id, 'the first clock is left alone');
    assert.equal(pads.clock, clock.id);
    assert.equal(bass.kind, 'midi');
    assert.equal(bass.clips[0].notes.length, 16);
    assert.equal(bass.clips[0].length, 16);
    assert.ok(Math.abs(bass.gain - 0.9) < 1e-6);
    assert.ok(Math.abs(pads.pan + 0.2) < 1e-6);
    assert.equal(shaker.kind, 'audio');
    assert.deepEqual(shaker.clips.map((c) => c.start), [0, 4, 8, 12]);
    assert.ok(Math.abs(shaker.clips[0].length - 4) < 0.01, 'a 2.5 s loop is one bar at 96 BPM');
    assert.ok(existsSync(join(dir, '.audio', 'example', 'shaker.wav')));
  }));

test('tempo and meter changes come in on the new clock and go out again', async () => {
  const song = {
    title: 'Changes', bpm: 100, numerator: 3, denominator: 4,
    tempos: [{ at: 0, bpm: 100, ramp: true }, { at: 12, bpm: 150, ramp: false }],
    meters: [{ bar: 1, numerator: 3, denominator: 4 }, { bar: 5, numerator: 4, denominator: 4 }],
    tracks: [{ name: 'Tune', kind: 'midi', gain: 1, pan: 0, muted: false, clips: [{ start: 0, length: 3, name: '', notes: [{ start: 0, length: 1, pitch: 60, velocity: 0.8 }] }] }],
  };
  const { writeFileSync, mkdtempSync } = await import('node:fs');
  const { tmpdir } = await import('node:os');
  const file = join(mkdtempSync(join(tmpdir(), 'dawproject-')), 'changes.dawproject');
  writeFileSync(file, buildDawproject(song));
  let clockId;
  await withExtension('dawproject', { config: { file } }, async ({ ms }) => {
    const tune = await waitFor(async () => {
      const t = await trackNamed(ms, 'Tune');
      return t?.clips.length === 1 ? t : null;
    }, 8000, 'the Tune track');
    const clock = await ms.clocks.get({ clock: tune.clock });
    clockId = clock.id;
    assert.deepEqual(clock.tempos.map((t) => [t.at, t.bpm, t.ramp === true]), [[0, 100, true], [12, 150, false]]);
    assert.deepEqual(clock.meters, song.meters);
  });
  assert.ok(clockId);
});

test('an audio clip that starts part of the way into its file comes in that way', async () => {
  const wav = parseDawproject(example).files.get('audio/shaker.wav');
  const info = wavInfo(wav);
  const song = {
    title: 'Cut', bpm: 120, numerator: 4, denominator: 4,
    // Half a second into the file, for one second: at 120 BPM that is two quarters of sound.
    tracks: [{ name: 'Cut shaker', kind: 'audio', gain: 1, pan: 0, muted: false, clips: [{ start: 4, length: 2, name: '', file: 'audio/shaker.wav', data: wav, playStart: 0.5 }] }],
  };
  const { writeFileSync, mkdtempSync } = await import('node:fs');
  const { tmpdir } = await import('node:os');
  const dir = mkdtempSync(join(tmpdir(), 'dawproject-'));
  const file = join(dir, 'cut.dawproject');
  writeFileSync(file, buildDawproject(song));
  assert.equal(parseDawproject(readFileSync(file)).tracks[0].clips[0].playStart, 1, 'half a second is one quarter at 120 BPM');
  await withExtension('dawproject', { config: { file } }, async ({ ms }) => {
    const track = await waitFor(async () => {
      const t = await trackNamed(ms, 'Cut shaker');
      return t?.clips.length === 1 && Math.abs(t.clips[0].start - 4) < 1e-6 && t.clips[0].source?.offset > 0 ? t : null;
    }, 8000, 'the cut clip');
    const clip = track.clips[0];
    assert.ok(Math.abs(clip.length - 2) < 0.01, `two quarters long, not ${clip.length}`);
    assert.ok(Math.abs(clip.source.offset - 0.5 * info.sampleRate) <= 2, `starts half a second in, not at frame ${clip.source.offset}`);
  });
});

test('a second run adds nothing', () =>
  withExtension('dawproject', {}, async ({ ms, ext, logs }) => {
    await waitFor(async () => (await trackNamed(ms, 'Shaker'))?.clips.length === 4, 8000, 'the first import');
    const before = (await ms.tracks.list()).tracks.length;
    await ms.extensions.restart({ extension: ext.id });
    await waitFor(() => logs.some((l) => /Nothing to import/.test(l.line)), 8000, 'the second run to finish');
    assert.equal((await ms.tracks.list()).tracks.length, before);
    assert.equal((await ms.clocks.list()).clocks.length, 2, 'no third clock');
  }));

test('export writes the project, and the file imports again', () =>
  withExtension(
    'dawproject',
    {
      config: { export: 'out.dawproject' },
      before: async (ms) => {
        const { clocks } = await ms.clocks.list();
        await ms.clocks.setTempo({ clock: clocks[0].id, bpm: 132 });
        await ms.clocks.setMeter({ clock: clocks[0].id, numerator: 3, denominator: 4 });
        await ms.clocks.setTempoChanges({ clock: clocks[0].id, tempos: [{ at: 0, bpm: 132 }, { at: 6, bpm: 90 }] });
        const lead = await ms.tracks.add({ kind: 'midi', name: 'Lead & "friends"' });
        await ms.tracks.update({ track: lead.id, gain: 0.5, pan: 0.25, muted: true });
        await ms.clips.addMidi({ track: lead.id, start: 8, length: 4, notes: [{ start: 0, length: 1, pitch: 60, velocity: 0.7 }, { start: 2, length: 0.5, pitch: 67, velocity: 0.4 }] });
        const song = parseDawproject(example);
        const audio = await ms.tracks.add({ kind: 'audio', name: 'Loop' });
        const wav = join(process.env.TMPDIR ?? '/tmp', `dawproject-test-${process.pid}.wav`);
        (await import('node:fs')).writeFileSync(wav, song.files.get('audio/shaker.wav'));
        await ms.clips.addAudio({ track: audio.id, file: wav, start: 4 });
      },
    },
    async ({ dir, logs }) => {
      const path = join(dir, 'out.dawproject');
      await waitFor(() => existsSync(path) && logs.some((l) => /Wrote 4 tracks|already up to date/.test(l.line)), 8000, 'the export');
      const song = parseDawproject(readFileSync(path));
      assert.equal(song.bpm, 132);
      assert.deepEqual([song.numerator, song.denominator], [3, 4]);
      assert.deepEqual(song.tempos, [{ at: 0, bpm: 132, ramp: false }, { at: 6, bpm: 90, ramp: false }]);
      assert.equal(song.application, 'Signalbox');
      // A new project starts with one audio and one MIDI track; ours come after them.
      assert.equal(song.tracks.length, 4);
      song.tracks.splice(0, 2);
      assert.deepEqual(song.tracks.map((t) => [t.name, t.kind, t.gain, t.pan, t.muted]), [
        ['Lead & "friends"', 'midi', 0.5, 0.25, true],
        ['Loop', 'audio', song.tracks[1].gain, 0, false],
      ]);
      assert.deepEqual(song.tracks[0].clips, [{ start: 8, length: 4, name: song.tracks[0].clips[0].name, notes: [
        { start: 0, length: 1, pitch: 60, velocity: 0.7 },
        { start: 2, length: 0.5, pitch: 67, velocity: 0.4 },
      ] }]);
      assert.equal(song.tracks[1].clips[0].start, 4);
      assert.equal(wavInfo(song.files.get(song.tracks[1].clips[0].file)).seconds, 2.5);
      // The new file in the folder restarts the extension once; the second run must not write again.
      await waitFor(() => logs.some((l) => /already up to date/.test(l.line)), 8000, 'the second run to leave the file alone');
    },
  ));
