// Serial out: what goes down the wire, and the device that takes it.
// SPDX-License-Identifier: MIT
//
// One line per message, ending in "\n":
//   text (the default)   name value            servo 0.25
//                        name word word ...    scene go 3
//   json                 {"name":"servo","value":0.25}
//                        {"name":"scene","cue":"go","data":{"scene":3}}
// A name is the lane's address. Text names are one word (letters, digits and
// . _ - /), so a sketch can split a line on spaces.
import { execFileSync } from 'node:child_process';
import { closeSync, openSync, statSync, writeSync } from 'node:fs';

export function validName(name) {
  return typeof name === 'string' && /^[A-Za-z0-9._\/-]{1,64}$/.test(name);
}

/** A number as short text: at most `decimals` places, no trailing zeros. */
export function formatNumber(v, decimals = 3) {
  if (!Number.isFinite(v)) return '0';
  const d = Math.max(0, Math.min(6, Math.floor(decimals)));
  const s = v.toFixed(d);
  const t = d > 0 ? s.replace(/\.?0+$/, '') : s;
  return t === '-0' ? '0' : t;
}

// One word of a text line: spaces and line ends cannot be part of it.
function word(x, decimals) {
  if (typeof x === 'number') return formatNumber(x, decimals);
  if (typeof x === 'boolean') return x ? '1' : '0';
  return String(x).replace(/\s+/g, '_');
}

function cueWords(cue) {
  const d = cue.data;
  if (Array.isArray(d)) return d;
  if (d && typeof d === 'object') return Object.values(d);
  if (d !== undefined && d !== null) return [d];
  return [];
}

export function valueLine(name, value, { format = 'text', decimals = 3 } = {}) {
  if (format === 'json') return JSON.stringify({ name, value: Number(formatNumber(value, decimals)) }) + '\n';
  return `${name} ${formatNumber(value, decimals)}\n`;
}

export function cueLine(name, cue, { format = 'text', decimals = 3 } = {}) {
  if (format === 'json') {
    const o = { name, cue: cue.name ?? '' };
    if (cue.data !== undefined && cue.data !== null) o.data = cue.data;
    return JSON.stringify(o) + '\n';
  }
  const words = [cue.name ?? '', ...cueWords(cue)].filter((w) => w !== '').map((w) => word(w, decimals));
  return `${[name, ...words].join(' ')}\n`;
}

const BAUDS = [300, 1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200, 230400, 250000, 460800, 500000, 921600, 1000000];

/**
 * A serial device, opened for writing. A device that is not there (or is
 * unplugged later) is tried again every `retryMs`, and lines sent meanwhile
 * are dropped: a late command to a motor is worse than none.
 */
export class SerialDevice {
  constructor({ path, baud = 115200, retryMs = 2000 }) {
    this.path = path;
    this.baud = BAUDS.includes(Number(baud)) ? Number(baud) : 115200;
    this.retryMs = retryMs;
    this.fd = null;
    this.nextTry = 0;
    this.said = '';
    this.open();
  }

  say(text) {
    if (text === this.said) return;
    this.said = text;
    console.log(`${this.path}: ${text}`);
  }

  open() {
    this.nextTry = Date.now() + this.retryMs;
    try {
      if (statSync(this.path).isCharacterDevice()) {
        const flag = process.platform === 'darwin' ? '-f' : '-F';
        try {
          execFileSync('stty', [flag, this.path, 'raw', '-echo', String(this.baud)], { stdio: 'ignore', timeout: 2000 });
        } catch {
          this.say(`could not set ${this.baud} baud; trying anyway`);
        }
      }
      this.fd = openSync(this.path, 'a');
      this.say(`open at ${this.baud} baud`);
      return true;
    } catch (e) {
      this.fd = null;
      this.say(e.code === 'ENOENT' ? 'not connected; waiting for it' : `could not open (${e.code ?? e.message})`);
      return false;
    }
  }

  get connected() {
    return this.fd !== null;
  }

  /** Returns whether the text was written. */
  write(text) {
    if (this.fd === null && (Date.now() < this.nextTry || !this.open())) return false;
    try {
      writeSync(this.fd, text);
      return true;
    } catch (e) {
      this.say(`write failed (${e.code ?? e.message}); waiting for it`);
      this.close();
      this.nextTry = Date.now() + this.retryMs;
      return false;
    }
  }

  close() {
    if (this.fd === null) return;
    try {
      closeSync(this.fd);
    } catch {}
    this.fd = null;
  }
}
