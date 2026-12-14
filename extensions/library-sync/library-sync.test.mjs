// Library sync: request signing, the sync plan, and an end-to-end run of two
// "computers" (two signalboxd, two home folders) sharing one S3-style bucket
// served on localhost.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createServer } from 'node:http';
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { withExtension, waitFor } from '../../tests/harness/extension.mjs';
import { Bucket, encodePath, sign } from './lib/s3.js';
import { keyFor, mergeUser, pathFor, plan } from './lib/sync.js';

const KEYS = { accessKeyId: 'AKIAIOSFODNN7EXAMPLE', secretAccessKey: 'wJalrXUtnFEMI/K7MDENG/bPxRfiCYEXAMPLEKEY' };

test('requests are signed as Signature Version 4 says (the worked example in the S3 documentation)', () => {
  const signed = sign({
    method: 'GET', host: 'examplebucket.s3.amazonaws.com', path: '/test.txt', headers: { range: 'bytes=0-9' },
    region: 'us-east-1', date: new Date('2013-05-24T00:00:00Z'), ...KEYS,
  });
  assert.equal(signed['x-amz-date'], '20130524T000000Z');
  assert.match(signed.authorization, /SignedHeaders=host;range;x-amz-content-sha256;x-amz-date, Signature=f0e8bdb87c964420e857bd35b5d6ed310bd44f0170aba48dd91039c6036bdb41$/);
  assert.equal(encodePath('packs/Lo-Fi Keys/kick #1.wav'), 'packs/Lo-Fi%20Keys/kick%20%231.wav');
});

test('keys do not depend on the user name, and never climb out of a folder', () => {
  assert.equal(keyFor('/Users/ann/Splice/sounds/packs/P/kick.wav', '/Users/ann'), 'files/~/Splice/sounds/packs/P/kick.wav');
  assert.equal(pathFor('files/~/Splice/sounds/packs/P/kick.wav', '/Users/bo'), '/Users/bo/Splice/sounds/packs/P/kick.wav');
  assert.equal(keyFor('/Volumes/Drive/Samples/a.wav', '/Users/ann', 'lib/'), 'lib/files/abs/Volumes/Drive/Samples/a.wav');
  assert.equal(pathFor('lib/files/abs/Volumes/Drive/Samples/a.wav', '/Users/bo', 'lib/'), '/Volumes/Drive/Samples/a.wav');
  assert.equal(pathFor('files/~/../../etc/passwd.wav', '/Users/bo'), null);
  assert.equal(pathFor('manifest.json', '/Users/bo'), null);
});

test('a round: new files go up, missing ones are away, tags from both computers add up', () => {
  const sample = (path, extra = {}) => ({ path, bytes: 100, seconds: 1, sampleRate: 44100, channels: 2, type: 'one-shot', category: '', peak: 1, loudness: 0.5, overview: [1, 2], favorite: false, tags: [], collections: [], pack: '', bpm: null, key: null, bpmFrom: '', keyFrom: '', ...extra });
  const manifest = { samples: {
    'files/~/S/known.wav': { bytes: 100, user: { tags: ['warm'], favorite: true } },
    'files/~/S/grown.wav': { bytes: 50 },
    'files/~/S/far.wav': { bytes: 7, type: 'loop', bpm: 120 },
    'files/~/S/unscanned.wav': { bytes: 7 },
  } };
  const p = plan({
    local: [sample('/h/S/known.wav', { tags: ['dark'] }), sample('/h/S/grown.wav'), sample('/h/S/new.wav', { collections: ['Pack', 'Mine'], pack: 'Pack' })],
    manifest, home: '/h', exists: (path) => path === '/h/S/unscanned.wav',
  });
  assert.deepEqual(p.upload.map((u) => u.key), ['files/~/S/grown.wav', 'files/~/S/new.wav']);
  assert.deepEqual(p.away.map((a) => a.path), ['/h/S/far.wav']);
  assert.deepEqual(p.updates, [{ path: '/h/S/known.wav', user: { favorite: true, tags: ['dark', 'warm'] } }]);
  assert.deepEqual(p.manifest.samples['files/~/S/known.wav'].user, { favorite: true, tags: ['dark', 'warm'] });
  assert.deepEqual(p.manifest.samples['files/~/S/new.wav'].user, { collections: ['Mine'] }, 'the pack is not stored as the user\'s collection');
  assert.ok(p.manifest.samples['files/~/S/far.wav'], 'what is not here stays in the manifest');
  assert.ok(p.changed);
  assert.deepEqual(mergeUser({}, {}), {});

  // In step: a second round has nothing to do.
  const again = plan({ local: [sample('/h/S/known.wav', { tags: ['dark', 'warm'], favorite: true })], manifest: { samples: { 'files/~/S/known.wav': p.manifest.samples['files/~/S/known.wav'] } }, home: '/h', exists: () => false });
  assert.deepEqual([again.upload, again.away, again.updates, again.changed], [[], [], [], false]);
});

// ---- a bucket on localhost: path-style S3, refusing requests that are not signed with KEYS
async function fakeS3() {
  const objects = new Map();
  let refused = 0;
  const server = createServer((req, res) => {
    const chunks = [];
    req.on('data', (c) => chunks.push(c));
    req.on('end', () => {
      const body = Buffer.concat(chunks);
      const url = new URL(req.url, `http://${req.headers.host}`);
      const auth = req.headers.authorization ?? '';
      const names = /SignedHeaders=([^,]+)/.exec(auth)?.[1].split(';') ?? [];
      const headers = Object.fromEntries(names.filter((n) => n !== 'host' && !n.startsWith('x-amz-')).map((n) => [n, req.headers[n]]));
      const stamp = req.headers['x-amz-date'] ?? '';
      const date = new Date(stamp.replace(/^(\d{4})(\d\d)(\d\d)T(\d\d)(\d\d)(\d\d)Z$/, '$1-$2-$3T$4:$5:$6Z'));
      const expected = sign({ method: req.method, host: req.headers.host, path: url.pathname, query: Object.fromEntries(url.searchParams), headers, body, date, region: 'auto', ...KEYS });
      if (expected.authorization !== auth) {
        ++refused;
        res.writeHead(403, { 'content-type': 'application/xml' }).end('<Error><Code>SignatureDoesNotMatch</Code><Message>bad signature</Message></Error>');
        return;
      }
      const [, bucket, ...rest] = decodeURIComponent(url.pathname).split('/');
      const key = rest.join('/');
      if (bucket !== 'samples') return res.writeHead(404).end('<Error><Code>NoSuchBucket</Code></Error>');
      if (req.method === 'PUT') { objects.set(key, body); return res.writeHead(200).end(); }
      if (req.method === 'GET' && !key) {
        const prefix = url.searchParams.get('prefix') ?? '';
        const items = [...objects.keys()].filter((k) => k.startsWith(prefix)).sort();
        return res.writeHead(200, { 'content-type': 'application/xml' }).end(`<ListBucketResult><IsTruncated>false</IsTruncated>${items.map((k) => `<Contents><Key>${k.replaceAll('&', '&amp;')}</Key><Size>${objects.get(k).length}</Size></Contents>`).join('')}</ListBucketResult>`);
      }
      if (!objects.has(key)) return res.writeHead(404).end('<Error><Code>NoSuchKey</Code></Error>');
      res.writeHead(200, { 'content-length': objects.get(key).length });
      res.end(req.method === 'HEAD' ? undefined : objects.get(key));
    });
  });
  await new Promise((r) => server.listen(0, '127.0.0.1', r));
  return { objects, endpoint: `http://127.0.0.1:${server.address().port}`, refused: () => refused, close: () => new Promise((r) => server.close(r)) };
}

// A short 16-bit mono WAV: a decaying tone.
function wav(hz, seconds = 0.4, rate = 22050) {
  const n = Math.round(seconds * rate);
  const b = Buffer.alloc(44 + n * 2);
  b.write('RIFF', 0); b.writeUInt32LE(36 + n * 2, 4); b.write('WAVEfmt ', 8); b.writeUInt32LE(16, 16);
  b.writeUInt16LE(1, 20); b.writeUInt16LE(1, 22); b.writeUInt32LE(rate, 24); b.writeUInt32LE(rate * 2, 28);
  b.writeUInt16LE(2, 32); b.writeUInt16LE(16, 34); b.write('data', 36); b.writeUInt32LE(n * 2, 40);
  for (let i = 0; i < n; ++i) b.writeInt16LE(Math.round(20000 * Math.sin((2 * Math.PI * hz * i) / rate) * Math.exp((-4 * i) / n)), 44 + i * 2);
  return b;
}

test('the bucket client stores, reads, lists, and says why it was refused', async () => {
  const s3 = await fakeS3();
  try {
    const bucket = new Bucket({ endpoint: s3.endpoint, bucket: 'samples', ...KEYS });
    await bucket.put('files/~/a b/kick #1.wav', Buffer.from('abc'));
    assert.equal((await bucket.get('files/~/a b/kick #1.wav')).toString(), 'abc');
    assert.equal(await bucket.get('files/none.wav'), null);
    assert.deepEqual(await bucket.head('files/~/a b/kick #1.wav'), { bytes: 3 });
    assert.deepEqual(await bucket.list('files/'), [{ key: 'files/~/a b/kick #1.wav', bytes: 3 }]);
    const wrong = new Bucket({ endpoint: s3.endpoint, bucket: 'samples', accessKeyId: KEYS.accessKeyId, secretAccessKey: 'nope' });
    await assert.rejects(wrong.put('x.wav', Buffer.from('x')), /403 SignatureDoesNotMatch \(bad signature\)/);
  } finally {
    await s3.close();
  }
});

test('end to end: one computer sends its library, another lists it as away and fetches on demand', async () => {
  const s3 = await fakeS3();
  const homes = mkdtempSync(join(tmpdir(), 'signalbox-sync-'));
  const homeA = join(homes, 'ann'), homeB = join(homes, 'bo');
  const rel = ['Splice/sounds/packs/Lo-Fi Keys/LK_kick.wav', 'Splice/sounds/packs/Lo-Fi Keys/LK_snare.wav', 'Splice/sounds/packs/Dusty/DD_hat.wav'];
  rel.forEach((r, i) => {
    mkdirSync(dirname(join(homeA, r)), { recursive: true });
    writeFileSync(join(homeA, r), wav(110 * (i + 1)));
  });
  const config = (home) => ({ endpoint: s3.endpoint, bucket: 'samples', ...KEYS, home, intervalSeconds: 10 });
  try {
    // Computer A has the files.
    await withExtension('library-sync', {
      config: config(homeA),
      before: async (ms) => {
        await ms.samples.addRoot({ path: join(homeA, 'Splice/sounds') });
        await waitFor(async () => (await ms.samples.roots()).scan.scanning === false && (await ms.samples.facets()).total === 3, 8000, 'the scan');
        await ms.samples.update({ path: join(homeA, rel[0]), favorite: true, tags: ['punchy'] });
      },
    }, async () => {
      await waitFor(() => s3.objects.has('manifest.json') && rel.every((r) => s3.objects.has(`files/~/${r}`)), 15000, 'the upload');
      assert.deepEqual(s3.objects.get(`files/~/${rel[0]}`), readFileSync(join(homeA, rel[0])));
      const manifest = JSON.parse(s3.objects.get('manifest.json'));
      assert.deepEqual(manifest.samples[`files/~/${rel[0]}`].user, { favorite: true, tags: ['punchy'] });
      assert.deepEqual(manifest.roots, ['files/~/Splice/sounds']);
    });

    // Computer B has nothing but the settings.
    await withExtension('library-sync', { config: config(homeB) }, async ({ ms }) => {
      await waitFor(async () => (await ms.samples.facets()).away === 3, 15000, 'the away samples');
      const kick = join(homeB, rel[0]);
      const listed = await ms.samples.get({ path: kick });
      assert.equal(listed.away, true);
      assert.equal(listed.provider, 'org.signalbox.library-sync');
      assert.equal(listed.pack, 'Lo-Fi Keys');
      assert.ok(listed.seconds > 0.3 && listed.overview.length > 0, 'what the first computer worked out comes along');
      await waitFor(async () => (await ms.samples.get({ path: kick })).favorite, 5000, 'the star');
      assert.deepEqual((await ms.samples.get({ path: kick })).tags, ['punchy']);
      assert.ok(!existsSync(kick), 'nothing is downloaded until it is asked for');
      assert.deepEqual((await ms.samples.search({ text: 'dusty' })).samples.map((s) => s.name), ['DD_hat']);

      // Playing it brings it down and then plays it.
      const first = await ms.samples.preview({ path: kick });
      assert.equal(first.fetching, true);
      await waitFor(async () => (await ms.samples.previewState()).playing || (await ms.samples.get({ path: kick })).away === false, 8000, 'the download');
      assert.deepEqual(readFileSync(kick), readFileSync(join(homeA, rel[0])));
      const now = await ms.samples.get({ path: kick });
      assert.equal(now.away, false);
      assert.equal(now.favorite, true);
      assert.equal((await ms.samples.facets()).away, 2);
      await ms.samples.stopPreview();

      // samples.fetch does the same without playing.
      const snare = join(homeB, rel[1]);
      assert.equal((await ms.samples.fetch({ path: snare })).fetching, true);
      await waitFor(async () => (await ms.samples.get({ path: snare })).away === false, 8000, 'the second download');
      assert.ok(!existsSync(join(homeB, rel[2])), 'the third stays in the bucket');
    });
    assert.equal(s3.refused(), 0, 'every request was signed correctly');
  } finally {
    await s3.close();
    rmSync(homes, { recursive: true, force: true });
  }
});
