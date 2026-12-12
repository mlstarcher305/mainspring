// Comparing and merging Signalbox projects (project.json) in musical terms:
// things with an id (clocks, tracks, clips, groups) are matched by id, notes
// are counted, and a three-way merge keeps both people's changes when they
// touched different things. No connection to Signalbox is needed.
// SPDX-License-Identifier: MIT
import { existsSync, readFileSync, statSync } from 'node:fs';
import { join } from 'node:path';

/** Reads a project from a .signalbox folder or a project.json / scene file. */
export function readProject(path) {
  if (!existsSync(path)) throw new Error(`no such file or folder: ${path}`);
  const file = statSync(path).isDirectory() ? join(path, 'project.json') : path;
  if (!existsSync(file)) throw new Error(`${path} has no project.json`);
  let doc;
  try {
    doc = JSON.parse(readFileSync(file, 'utf8'));
  } catch (err) {
    throw new Error(`${file} is not JSON: ${err.message}`);
  }
  if (!doc || typeof doc !== 'object' || Array.isArray(doc)) throw new Error(`${file} is not a project`);
  return doc;
}

const isObject = (v) => v !== null && typeof v === 'object' && !Array.isArray(v);
const same = (a, b) => canonical(a) === canonical(b);

/** JSON with keys sorted, so two values compare whatever order their keys were saved in. */
export function canonical(v) {
  if (Array.isArray(v)) return '[' + v.map(canonical).join(',') + ']';
  if (isObject(v)) return '{' + Object.keys(v).sort().map((k) => JSON.stringify(k) + ':' + canonical(v[k])).join(',') + '}';
  return JSON.stringify(v);
}

// How a list is matched. "id": by each item's id. "slot": by its slot number.
// "set": as a bag of items, any order (notes, points). Anything else is one value.
function listKind(key, ...lists) {
  const items = lists.filter(Array.isArray).flat();
  if (!items.length) return 'value';
  if (!items.every(isObject)) return 'value';
  const unique = (field) => lists.every((l) => !Array.isArray(l) || new Set(l.map((x) => x[field])).size === l.length);
  if (items.every((x) => typeof x.id === 'string' || typeof x.id === 'number') && unique('id')) return 'id';
  if (key === 'slots' && items.every((x) => Number.isInteger(x.slot)) && unique('slot')) return 'slot';
  if (key === 'notes' || items.every((x) => 'at' in x || 'quarter' in x || 'bar' in x)) return 'set';
  return 'value';
}

const SINGULAR = { tracks: 'track', clips: 'clip', clocks: 'clock', groups: 'group', slots: 'slot', lanes: 'lane', markers: 'marker', cues: 'cue', buses: 'bus', midiEffects: 'MIDI effect', modulators: 'modulator' };

function label(key, item, kind) {
  const what = SINGULAR[key] ?? key.replace(/s$/, '');
  if (kind === 'slot') return `${what} ${item.slot}${item.name ? ` (${item.name})` : ''}`;
  return typeof item.name === 'string' && item.name ? `${what} "${item.name}"` : `${what} ${item.id}`;
}

function brief(v) {
  if (Array.isArray(v)) return v.length > 4 || v.some((x) => typeof x === 'object' && x !== null) ? `${v.length} item${v.length === 1 ? '' : 's'}` : JSON.stringify(v);
  if (isObject(v)) return typeof v.name === 'string' ? `"${v.name}"` : `{${Object.keys(v).join(', ')}}`;
  if (typeof v === 'string' && v.length > 60) return JSON.stringify(v.slice(0, 57) + '...');
  return JSON.stringify(v);
}

function describeItem(key, item) {
  const parts = [];
  if (key === 'clips') {
    if (item.type) parts.push(item.type);
    if (typeof item.start === 'number') parts.push(`at quarter ${item.start}`);
    if (Array.isArray(item.notes)) parts.push(`${item.notes.length} notes`);
  } else if (key === 'tracks') {
    if (item.kind) parts.push(item.kind);
    if (Array.isArray(item.clips)) parts.push(`${item.clips.length} clip${item.clips.length === 1 ? '' : 's'}`);
  } else if (key === 'clocks') {
    if (item.bpm !== undefined) parts.push(`${item.bpm} bpm`);
    if (Array.isArray(item.meter)) parts.push(item.meter.join('/'));
  } else if (key === 'slots' && item.kind) parts.push(item.kind);
  return parts.join(', ');
}

/**
 * What changed from project a to project b.
 * Returns a list of { where: [..path], change: 'added'|'removed'|'changed'|'moved', text, from?, to? }.
 */
export function diffProjects(a, b) {
  const out = [];
  walk(a, b, [], '', out);
  return out;
}

function walk(a, b, where, key, out) {
  if (same(a, b)) return;
  if (isObject(a) && isObject(b)) {
    for (const k of new Set([...Object.keys(a), ...Object.keys(b)])) {
      if (!(k in a)) out.push({ where: [...where, k], change: 'added', text: `${k} added: ${brief(b[k])}`, to: b[k] });
      else if (!(k in b)) out.push({ where: [...where, k], change: 'removed', text: `${k} removed (was ${brief(a[k])})`, from: a[k] });
      else walk(a[k], b[k], [...where, k], k, out);
    }
    return;
  }
  if (Array.isArray(a) && Array.isArray(b)) {
    const kind = listKind(key, a, b);
    // `where` already ends with the list's key; items replace it with their label.
    const base = where.slice(0, -1);
    if (kind === 'id' || kind === 'slot') {
      const field = kind === 'id' ? 'id' : 'slot';
      const inB = new Map(b.map((x) => [x[field], x]));
      const inA = new Map(a.map((x) => [x[field], x]));
      for (const x of a) {
        const y = inB.get(x[field]);
        const name = label(key, x, kind);
        if (!y) out.push({ where: [...base, name], change: 'removed', text: `${name} removed`, from: x });
        else walk(x, y, [...base, label(key, y, kind)], '', out);
      }
      for (const y of b) {
        if (inA.has(y[field])) continue;
        const name = label(key, y, kind);
        const more = describeItem(key, y);
        out.push({ where: [...base, name], change: 'added', text: `${name} added${more ? ` (${more})` : ''}`, to: y });
      }
      const order = (list, other) => list.map((x) => x[field]).filter((id) => other.has(id)).join('\n');
      if (order(a, inB) !== order(b, inA)) out.push({ where, change: 'moved', text: `${key} are in a different order` });
      return;
    }
    if (kind === 'set') {
      const count = (list) => {
        const m = new Map();
        for (const x of list) m.set(canonical(x), (m.get(canonical(x)) ?? 0) + 1);
        return m;
      };
      const ca = count(a);
      const cb = count(b);
      let added = 0;
      let removed = 0;
      for (const [k, n] of cb) added += Math.max(0, n - (ca.get(k) ?? 0));
      for (const [k, n] of ca) removed += Math.max(0, n - (cb.get(k) ?? 0));
      const what = key === 'notes' ? 'note' : (SINGULAR[key] ?? key.replace(/s$/, '')) || 'item';
      const bits = [];
      // A note that moved or changed length counts as one removed and one added.
      if (added) bits.push(`${added} ${what}${added === 1 ? '' : 's'} added`);
      if (removed) bits.push(added ? `${removed} removed` : `${removed} ${what}${removed === 1 ? "" : "s"} removed`);
      if (!bits.length) bits.push('same items in a different order');
      out.push({ where, change: 'changed', text: `${key}: ${bits.join(', ')} (${a.length} before, ${b.length} now)`, added, removed });
      return;
    }
  }
  const name = key || where[where.length - 1] || 'project';
  out.push({ where, change: 'changed', text: `${name}: ${brief(a)} is now ${brief(b)}`, from: a, to: b });
}

/** One line per change, grouped under where it happened. */
export function diffText(changes) {
  if (!changes.length) return 'No differences.';
  const lines = [];
  let last = null;
  for (const c of changes) {
    // The last path part is the thing itself (for added/removed items) or the field.
    const parent = c.where.slice(0, -1).join(' > ') || 'Project';
    if (parent !== last) lines.push(`${parent}`);
    last = parent;
    lines.push(`  ${c.text}`);
  }
  return lines.join('\n');
}

/**
 * Three-way merge: what `ours` and `theirs` each changed since `base`.
 * Different things changed on each side are both kept. When both changed the
 * same thing in different ways, ours is kept and the place is listed.
 * Returns { project, conflicts: [{ where, text }] }.
 */
export function mergeProjects(base, ours, theirs) {
  const conflicts = [];
  const project = merge3(base, ours, theirs, [], '', conflicts);
  return { project, conflicts };
}

const MISSING = Symbol('missing');

function merge3(base, ours, theirs, where, key, conflicts) {
  if (same(ours, theirs)) return ours;
  if (base !== MISSING && same(base, ours)) return theirs;
  if (base !== MISSING && same(base, theirs)) return ours;
  // Both sides differ from the base and from each other.
  if (isObject(ours) && isObject(theirs)) {
    const b = isObject(base) ? base : {};
    const out = {};
    for (const k of new Set([...Object.keys(ours), ...Object.keys(theirs)])) {
      const v = mergeMember(k in b ? b[k] : MISSING, k in ours ? ours[k] : MISSING, k in theirs ? theirs[k] : MISSING, [...where, k], k, conflicts);
      if (v !== MISSING) out[k] = v;
    }
    return out;
  }
  if (Array.isArray(ours) && Array.isArray(theirs)) {
    const b = Array.isArray(base) ? base : [];
    const kind = listKind(key, b, ours, theirs);
    const parent = where.slice(0, -1);
    if (kind === 'id' || kind === 'slot') {
      const field = kind === 'id' ? 'id' : 'slot';
      const index = (list) => new Map(list.map((x) => [x[field], x]));
      const [mb, mo, mt] = [index(b), index(ours), index(theirs)];
      const out = [];
      // Our order, then what they added.
      for (const id of [...mo.keys(), ...[...mt.keys()].filter((id) => !mo.has(id))]) {
        const pick = (m) => (m.has(id) ? m.get(id) : MISSING);
        const name = label(key, mo.get(id) ?? mt.get(id), kind);
        const v = mergeMember(pick(mb), pick(mo), pick(mt), [...parent, name], '', conflicts);
        if (v !== MISSING) out.push(v);
      }
      return kind === 'slot' ? out.sort((x, y) => x.slot - y.slot) : out;
    }
    if (kind === 'set') {
      // Added by either side stays, removed by either side goes.
      const keys = (list) => new Set(list.map(canonical));
      const [kb, ko, kt] = [keys(b), keys(ours), keys(theirs)];
      const out = ours.filter((x) => !(kb.has(canonical(x)) && !kt.has(canonical(x))));
      for (const x of theirs) if (!kb.has(canonical(x)) && !ko.has(canonical(x))) out.push(x);
      const at = (x) => x.at ?? x.quarter ?? x.bar ?? 0;
      return out.sort((x, y) => at(x) - at(y));
    }
  }
  const name = key || where[where.length - 1] || 'project';
  conflicts.push({ where, text: `${where.join(' > ') || name}: ours is ${brief(ours)}, theirs is ${brief(theirs)}; kept ours`, ours, theirs });
  return ours;
}

// A member of an object or an id list, where any of the three may be missing.
function mergeMember(base, ours, theirs, where, key, conflicts) {
  if (ours === MISSING && theirs === MISSING) return MISSING;
  if (base === MISSING) {
    if (ours === MISSING) return theirs; // they added it
    if (theirs === MISSING) return ours; // we added it
    return merge3(MISSING, ours, theirs, where, key, conflicts); // both added it
  }
  if (ours === MISSING) {
    if (same(base, theirs)) return MISSING; // we removed it, they left it alone
    conflicts.push({ where, text: `${where.join(' > ')}: removed in ours, changed in theirs; kept theirs`, theirs });
    return theirs;
  }
  if (theirs === MISSING) {
    if (same(base, ours)) return MISSING; // they removed it, we left it alone
    conflicts.push({ where, text: `${where.join(' > ')}: changed in ours, removed in theirs; kept ours`, ours });
    return ours;
  }
  return merge3(base, ours, theirs, where, key, conflicts);
}
