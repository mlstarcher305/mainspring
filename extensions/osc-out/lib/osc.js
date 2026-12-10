// A small OSC 1.0 message encoder and decoder: no dependencies.
// SPDX-License-Identifier: MIT

function pad(n) {
  return (n + 3) & ~3;
}

function str(s) {
  const b = Buffer.from(String(s), 'utf8');
  const out = Buffer.alloc(pad(b.length + 1));
  b.copy(out);
  return out;
}

/**
 * One OSC message. Numbers become floats ('f') unless they are whole and
 * `ints` is set; booleans are T/F; anything else is sent as a string.
 */
export function encodeMessage(address, args = [], { ints = false } = {}) {
  let tags = ',';
  const parts = [];
  for (const a of args) {
    if (typeof a === 'boolean') {
      tags += a ? 'T' : 'F';
    } else if (typeof a === 'number' && Number.isFinite(a)) {
      if (ints && Number.isInteger(a) && a >= -2147483648 && a <= 2147483647) {
        tags += 'i';
        const b = Buffer.alloc(4);
        b.writeInt32BE(a);
        parts.push(b);
      } else {
        tags += 'f';
        const b = Buffer.alloc(4);
        b.writeFloatBE(a);
        parts.push(b);
      }
    } else if (a !== null && a !== undefined) {
      tags += 's';
      parts.push(str(typeof a === 'object' ? JSON.stringify(a) : a));
    }
  }
  return Buffer.concat([str(address), str(tags), ...parts]);
}

/** Decodes one message (for tests and debugging): {address, args}. */
export function decodeMessage(buf) {
  let at = 0;
  const readStr = () => {
    const end = buf.indexOf(0, at);
    const s = buf.toString('utf8', at, end);
    at = pad(end + 1);
    return s;
  };
  const address = readStr();
  const tags = readStr();
  const args = [];
  for (const t of tags.slice(1)) {
    if (t === 'f') {
      args.push(buf.readFloatBE(at));
      at += 4;
    } else if (t === 'i') {
      args.push(buf.readInt32BE(at));
      at += 4;
    } else if (t === 's') {
      args.push(readStr());
    } else if (t === 'T') args.push(true);
    else if (t === 'F') args.push(false);
  }
  return { address, args };
}

/** OSC addresses start with / and have no spaces or #*,?[]{} in them. */
export function validAddress(a) {
  return typeof a === 'string' && /^\/[^\s#*,?[\]{}]*$/.test(a);
}

/** What a cue sends: its data's values in order when data is an object or array, else its name. */
export function cueArgs(cue) {
  const d = cue.data;
  if (Array.isArray(d)) return d;
  if (d && typeof d === 'object') return Object.values(d);
  if (d !== undefined && d !== null) return [d];
  return [cue.name];
}
