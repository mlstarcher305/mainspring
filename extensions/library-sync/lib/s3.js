// A small S3 client: enough to keep files in a bucket (put, get, head, list),
// signed with AWS Signature Version 4 and nothing but Node's own modules.
// Works with anything that speaks S3: Cloudflare R2, Backblaze B2, Google
// Cloud Storage (its XML API with HMAC keys), Amazon S3, MinIO.
// SPDX-License-Identifier: MIT
import { createHash, createHmac } from 'node:crypto';

const sha256 = (data) => createHash('sha256').update(data).digest('hex');
const hmac = (key, data) => createHmac('sha256', key).update(data).digest();

/** Percent-encodes as S3 wants: everything but A-Z a-z 0-9 - _ . ~ (and / in a path). */
export function encodePath(text, keepSlash = true) {
  let out = '';
  for (const byte of Buffer.from(text, 'utf8')) {
    const c = String.fromCharCode(byte);
    if (/[A-Za-z0-9\-_.~]/.test(c) || (keepSlash && c === '/')) out += c;
    else out += '%' + byte.toString(16).toUpperCase().padStart(2, '0');
  }
  return out;
}

/**
 * Signs one request. Returns the headers to send (the given ones plus
 * x-amz-date, x-amz-content-sha256 and authorization).
 *   method, host, path (already encoded, starts with /), query (object),
 *   headers (object), body (Buffer or ''), date (Date)
 */
export function sign({ method, host, path, query = {}, headers = {}, body = '', accessKeyId, secretAccessKey, region = 'auto', service = 's3', date = new Date() }) {
  const amzDate = date.toISOString().replace(/[-:]/g, '').replace(/\.\d{3}/, '');
  const day = amzDate.slice(0, 8);
  const payloadHash = sha256(body);
  const all = { ...Object.fromEntries(Object.entries(headers).map(([k, v]) => [k.toLowerCase(), String(v).trim()])), host, 'x-amz-content-sha256': payloadHash, 'x-amz-date': amzDate };
  const names = Object.keys(all).sort();
  const canonicalQuery = Object.keys(query).sort().map((k) => `${encodePath(k, false)}=${encodePath(String(query[k]), false)}`).join('&');
  const canonical = [method, path, canonicalQuery, names.map((n) => `${n}:${all[n]}\n`).join(''), names.join(';'), payloadHash].join('\n');
  const scope = `${day}/${region}/${service}/aws4_request`;
  const toSign = ['AWS4-HMAC-SHA256', amzDate, scope, sha256(canonical)].join('\n');
  const key = hmac(hmac(hmac(hmac('AWS4' + secretAccessKey, day), region), service), 'aws4_request');
  const signature = createHmac('sha256', key).update(toSign).digest('hex');
  const out = { ...all, authorization: `AWS4-HMAC-SHA256 Credential=${accessKeyId}/${scope}, SignedHeaders=${names.join(';')}, Signature=${signature}` };
  delete out.host;  // fetch sets it
  return out;
}

export class Bucket {
  /** endpoint: https://host[:port]; the bucket is named in the path (path-style), which every S3 service accepts. */
  constructor({ endpoint, bucket, region = 'auto', accessKeyId, secretAccessKey, fetch: fetchFn = fetch }) {
    this.url = new URL(endpoint);
    this.bucket = bucket;
    this.region = region;
    this.accessKeyId = accessKeyId;
    this.secretAccessKey = secretAccessKey;
    this.fetch = fetchFn;
  }

  async request(method, key, { query = {}, headers = {}, body = '' } = {}) {
    const base = this.url.pathname.replace(/\/$/, '');
    const path = `${base}/${encodePath(this.bucket)}${key === null ? '' : '/' + encodePath(key)}`;
    const signed = sign({ method, host: this.url.host, path, query, headers, body, accessKeyId: this.accessKeyId, secretAccessKey: this.secretAccessKey, region: this.region });
    const qs = Object.keys(query).sort().map((k) => `${encodePath(k, false)}=${encodePath(String(query[k]), false)}`).join('&');
    const res = await this.fetch(`${this.url.origin}${path}${qs ? '?' + qs : ''}`, { method, headers: signed, body: method === 'PUT' ? body : undefined });
    return res;
  }

  static async fail(res, what) {
    let text = '';
    try { text = (await res.text()).slice(0, 300); } catch { /* nothing to add */ }
    const code = /<Code>([^<]+)<\/Code>/.exec(text)?.[1];
    const message = /<Message>([^<]+)<\/Message>/.exec(text)?.[1];
    const err = new Error(`${what}: ${res.status}${code ? ' ' + code : ''}${message ? ' (' + message + ')' : ''}`);
    err.status = res.status;
    return err;
  }

  async put(key, body, contentType = 'application/octet-stream') {
    const res = await this.request('PUT', key, { headers: { 'content-type': contentType }, body });
    if (!res.ok) throw await Bucket.fail(res, `could not store ${key}`);
    await res.arrayBuffer();
  }

  /** The object's bytes, or null when there is none. */
  async get(key) {
    const res = await this.request('GET', key);
    if (res.status === 404) { await res.arrayBuffer(); return null; }
    if (!res.ok) throw await Bucket.fail(res, `could not read ${key}`);
    return Buffer.from(await res.arrayBuffer());
  }

  /** {bytes} or null. */
  async head(key) {
    const res = await this.request('HEAD', key);
    if (res.status === 404) return null;
    if (!res.ok) throw await Bucket.fail(res, `could not look at ${key}`);
    return { bytes: Number(res.headers.get('content-length') ?? 0) };
  }

  /** Every key under prefix, with its size. */
  async list(prefix = '') {
    const out = [];
    let token;
    do {
      const query = { 'list-type': '2', prefix };
      if (token) query['continuation-token'] = token;
      const res = await this.request('GET', null, { query });
      if (!res.ok) throw await Bucket.fail(res, 'could not list the bucket');
      const xml = await res.text();
      for (const m of xml.matchAll(/<Contents>([\s\S]*?)<\/Contents>/g)) {
        const key = /<Key>([\s\S]*?)<\/Key>/.exec(m[1])?.[1];
        const size = Number(/<Size>(\d+)<\/Size>/.exec(m[1])?.[1] ?? 0);
        if (key) out.push({ key: unescapeXml(key), bytes: size });
      }
      token = /<IsTruncated>true<\/IsTruncated>/.test(xml) ? unescapeXml(/<NextContinuationToken>([\s\S]*?)<\/NextContinuationToken>/.exec(xml)?.[1] ?? '') : undefined;
    } while (token);
    return out;
  }
}

function unescapeXml(s) {
  return s.replaceAll('&lt;', '<').replaceAll('&gt;', '>').replaceAll('&quot;', '"').replaceAll('&apos;', "'").replaceAll('&amp;', '&');
}
