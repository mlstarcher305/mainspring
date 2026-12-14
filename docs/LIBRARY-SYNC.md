# Library sync: your samples in a bucket of your own

Library sync is an extension that keeps a copy of your sample library in a storage bucket that belongs to
you, together with your stars, tags and collections. On another computer with the same settings, the whole
library shows up in the Samples section straight away, and each sample is downloaded the first time you
play or use it.

It is for backup and for working on more than one computer. The bucket must stay private: sample licences
(Splice's among them) let you keep copies for yourself and do not let you hand the files to other people.

## What you need

A bucket with any provider that speaks the S3 protocol, and an access key that can read and write it.
A sample library is usually a few gigabytes, which costs little or nothing:

| Provider | Endpoint to enter | Region | Notes |
| --- | --- | --- | --- |
| Cloudflare R2 | `https://<account id>.r2.cloudflarestorage.com` | `auto` | Create an R2 API token with Object Read & Write for the one bucket |
| Backblaze B2 | `https://s3.<region>.backblazeb2.com` | the bucket's region, such as `us-west-004` | Use an application key limited to the bucket |
| Google Cloud Storage | `https://storage.googleapis.com` | `auto` | Create an HMAC key under Settings > Interoperability |
| Amazon S3 | `https://s3.<region>.amazonaws.com` | the bucket's region | |
| MinIO or another server of your own | its address | `us-east-1` unless you changed it | |

Prices and free allowances change; check the provider's pricing page before choosing.

## Setting it up

1. Install it: **Settings > Extensions**, or `node tools/signalbox-ext.mjs install extensions/library-sync`.
2. Press **Show in Finder**, copy `config.example.json` to `config.json` and fill in `endpoint`, `region`,
   `bucket`, `accessKeyId` and `secretAccessKey`. The file holds a secret, so keep it readable by you only
   (`chmod 600 config.json`); the extension's log says so when it is not. The settings can also live in
   `~/.signalbox/library-sync.json`.
3. Saving the file starts the extension. Its log (Settings > Extensions) says how many samples are here,
   sent and away, or what the provider refused.

On a second computer, do the same with the same settings.

| Setting | Default | Meaning |
| --- | --- | --- |
| `prefix` | `""` | A folder inside the bucket, ending in `/`, when the bucket holds other things too |
| `upload` | `true` | `false`: only bring samples down, never send |
| `downloadAll` | `false` | `true`: download every away sample, not only the ones you use |
| `intervalSeconds` | `120` | How often to look again when nothing changed. It also looks a few seconds after every scan, tag or star |

## What it does, exactly

- Every sample in the library is uploaded once, and again if its size changes. A file under your home
  folder is stored relative to it (`files/~/Splice/sounds/packs/...`), so it lands in the same place on a
  computer with another user name. Other files keep their whole path (`files/abs/Volumes/...`).
- `manifest.json` in the bucket lists every sample with what Signalbox worked out about it (length, tempo,
  key, loop or one-shot, category, waveform) and your stars, tags, collections and corrections.
- On a computer where a listed file is missing, the sample is shown as **Not downloaded**
  ([SAMPLES.md](SAMPLES.md#samples-that-are-not-on-this-computer)). When you select it, the file is
  downloaded to its place and played.
- Library folders the other computer has are created here too (empty), so what arrives is part of the
  library like everything else.
- Stars, tags and collections from both computers are joined: a star on either is a star, and tags add up.
  Removing a tag on one computer does not remove it on the other.
- Nothing is ever deleted from the bucket, and nothing on disk is overwritten or deleted. A file you delete
  on one computer stays in the bucket and shows up as Not downloaded; remove it in your provider's console
  if you want it gone.

## Leaving a sample subscription and keeping your sounds

For Splice (checked against its terms and help pages in December 2026; read them yourself before relying
on this):

1. Spend the credits you have. Unused credits expire 28 days after the last billing period.
2. In the Splice desktop app, **Library > Sounds > Sync All** downloads everything you have licensed.
3. In Signalbox, **Library > Samples > Folders > Add your sounds from Splice**.
4. Set up Library sync, and wait for its log to say everything was sent.
5. For music you have released, download the licence certificates Splice offers for the sounds in it.
6. Cancel. Splice says the licence to sounds already in your library is permanent.

## For people writing extensions

The extension is about 400 lines with no dependencies and is meant to be copied:
[lib/s3.js](../extensions/library-sync/lib/s3.js) signs requests (AWS Signature Version 4),
[lib/sync.js](../extensions/library-sync/lib/sync.js) decides what one round has to do, and
[main.js](../extensions/library-sync/main.js) talks to Signalbox with `samples.search`,
`samples.addRemote`, the `samples.fetchRequested` event and `samples.arrived`. A provider for another kind
of store (a NAS, a sync service's API) needs only a different `Bucket`.
