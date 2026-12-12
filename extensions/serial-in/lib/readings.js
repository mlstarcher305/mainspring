// Serial in: what comes up the wire, and what it is turned into.
// SPDX-License-Identifier: MIT
//
// One reading per line:
//   text    name value       knob 512
//           name             button            (a press: counts as value 1)
//   json    {"name":"knob","value":512}
// Names are one word (letters, digits and . _ - /). Anything else is ignored.
import { execFileSync } from 'node:child_process';
import { close, closeSync, open, read, statSync } from 'node:fs';

const NAME = /^[A-Za-z0-9._\/-]{1,64}$/;

/** { name, value } for a line, or null when it is not a reading. */
export function parseLine(line) {
  const text = line.trim();
  if (!text) return null;
  if (text[0] === '{') {
    try {
      const o = JSON.parse(text);
      const value = o.value === undefined ? 1 : typeof o.value === 'boolean' ? Number(o.value) : o.value;
      if (typeof o.name === 'string' && NAME.test(o.name) && typeof value === 'number' && Number.isFinite(value)) return { name: o.name, value };
    } catch {}
    return null;
  }
  const words = text.split(/[\s,=:]+/).filter(Boolean);
  if (words.length < 1 || words.length > 2 || !NAME.test(words[0])) return null;
  if (words.length === 1) return { name: words[0], value: 1 };
  const value = /^(true|on)$/i.test(words[1]) ? 1 : /^(false|off)$/i.test(words[1]) ? 0 : Number(words[1]);
  return Number.isFinite(value) ? { name: words[0], value } : null;
}

/** Maps v from the range `from` onto the range `to`, kept inside `to`. Either range may run backwards. */
export function scale(v, from = [0, 1], to = [0, 1]) {
  const [a, b] = from;
  const [c, d] = to;
  if (a === b) return c;
  const t = Math.min(1, Math.max(0, (v - a) / (b - a)));
  return c + t * (d - c);
}

/** Problems in a map entry, as text; '' when it is fine. */
export function entryProblem(e) {
  if (!e || typeof e !== 'object') return 'must be an object';
  if (typeof e.call !== 'string' || !/^[a-z][A-Za-z]*\.[a-z][A-Za-z]*$/.test(e.call)) return '"call" must be an API method such as tracks.update';
  if (e.params !== undefined && (typeof e.params !== 'object' || e.params === null || Array.isArray(e.params))) return '"params" must be an object';
  if (e.set !== undefined && typeof e.set !== 'string') return '"set" must name a parameter of the call';
  if (e.when !== undefined && !['change', 'rise', 'fall'].includes(e.when)) return '"when" is change, rise or fall';
  for (const k of ['from', 'to'])
    if (e[k] !== undefined && !(Array.isArray(e[k]) && e[k].length === 2 && e[k].every((x) => typeof x === 'number' && Number.isFinite(x)))) return `"${k}" must be two numbers`;
  return '';
}

/**
 * Turns readings into API calls.
 *  - An entry with "set" sends the scaled value in that parameter whenever it
 *    changes, at most `rateHz` times a second per name; the latest value wins.
 *  - An entry with "when": "rise" (or "fall") calls once each time the value
 *    crosses "above" (0.5 unless given) upwards (or downwards).
 *  - An entry with neither calls on every changed reading.
 * take() returns the calls due now; flush() the held-back ones that became due.
 */
export class Mapper {
  constructor(map = {}, rateHz = 30) {
    this.map = map;
    this.gapMs = 1000 / Math.max(1, Math.min(200, rateHz));
    this.state = new Map(); // name -> { value, sentAt, sent, pending }
  }

  call(entry, value) {
    const params = { ...(entry.params ?? {}) };
    if (entry.set) {
      let v = scale(value, entry.from, entry.to);
      if (entry.round) v = Math.round(v);
      params[entry.set] = v;
    }
    return { call: entry.call, params };
  }

  take(name, value, now) {
    const entry = this.map[name];
    if (!entry) return [];
    let s = this.state.get(name);
    if (!s) this.state.set(name, (s = { value: undefined, sentAt: -Infinity, sent: undefined, pending: false }));
    const before = s.value;
    s.value = value;
    const when = entry.when ?? 'change';
    if (when !== 'change') {
      const edge = entry.above ?? 0.5;
      // The first reading only fires when it is already past the edge on a rise (a bare "button" line).
      const was = before === undefined ? (when === 'rise' ? -Infinity : value) : before;
      const fired = when === 'rise' ? was <= edge && value > edge : was > edge && value <= edge;
      return fired ? [this.call(entry, value)] : [];
    }
    if (value === s.sent) {
      s.pending = false;
      return [];
    }
    if (now - s.sentAt < this.gapMs) {
      s.pending = true;
      return [];
    }
    return [this.send(name, s, now)];
  }

  send(name, s, now) {
    s.sentAt = now;
    s.sent = s.value;
    s.pending = false;
    return this.call(this.map[name], s.value);
  }

  flush(now) {
    const out = [];
    for (const [name, s] of this.state) if (s.pending && now - s.sentAt >= this.gapMs) out.push(this.send(name, s, now));
    return out;
  }
}

const BAUDS = [300, 1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200, 230400, 250000, 460800, 500000, 921600, 1000000];

/**
 * Reads lines from a serial device and hands each to onLine. A device that
 * is not there, or is unplugged, is tried again every retryMs. A plain file
 * is followed like `tail -f`, which is how the tests stand in for a device.
 */
export class SerialReader {
  constructor({ path, baud = 115200, retryMs = 2000 }, onLine) {
    this.path = path;
    this.baud = BAUDS.includes(Number(baud)) ? Number(baud) : 115200;
    this.retryMs = retryMs;
    this.onLine = onLine;
    this.fd = null;
    this.closed = false;
    this.said = '';
    this.rest = '';
    this.buffer = Buffer.alloc(4096);
    this.open();
  }

  say(text) {
    if (text === this.said) return;
    this.said = text;
    console.log(`${this.path}: ${text}`);
  }

  later(fn, ms) {
    if (!this.closed) this.timer = setTimeout(fn, ms);
  }

  open() {
    if (this.closed) return;
    let device = false;
    try {
      device = statSync(this.path).isCharacterDevice();
    } catch (e) {
      this.say(e.code === 'ENOENT' ? 'not connected; waiting for it' : `could not open (${e.code ?? e.message})`);
      return this.later(() => this.open(), this.retryMs);
    }
    if (device) {
      const flag = process.platform === 'darwin' ? '-f' : '-F';
      try {
        execFileSync('stty', [flag, this.path, 'raw', '-echo', String(this.baud)], { stdio: 'ignore', timeout: 2000 });
      } catch {
        this.say(`could not set ${this.baud} baud; trying anyway`);
      }
    }
    open(this.path, 'r', (err, fd) => {
      if (err) {
        this.say(`could not open (${err.code ?? err.message})`);
        return this.later(() => this.open(), this.retryMs);
      }
      if (this.closed) return closeSync(fd);
      this.fd = fd;
      this.rest = '';
      this.say(`listening at ${this.baud} baud`);
      this.readMore(device, 0);
    });
  }

  readMore(device, position) {
    if (this.closed || this.fd === null) return;
    read(this.fd, this.buffer, 0, this.buffer.length, device ? null : position, (err, n) => {
      if (this.closed) return;
      if (err || (n === 0 && device)) {
        // Unplugged.
        this.say('went away; waiting for it');
        const fd = this.fd;
        this.fd = null;
        close(fd, () => {});
        return this.later(() => this.open(), this.retryMs);
      }
      if (n === 0) return this.later(() => this.readMore(device, position), 30);
      this.rest += this.buffer.toString('utf8', 0, n);
      const lines = this.rest.split(/\r?\n/);
      this.rest = lines.pop().slice(-1024); // a line that never ends is not kept forever
      for (const line of lines) this.onLine(line);
      this.readMore(device, position + n);
    });
  }

  close() {
    this.closed = true;
    clearTimeout(this.timer);
    if (this.fd !== null) close(this.fd, () => {});
    this.fd = null;
  }
}
