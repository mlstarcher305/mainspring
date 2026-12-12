// Shared by the driver (main.js) and the panel: addresses, light types and
// the pattern generators. Plain ES module with no imports, so the browser and
// Node both load it.
// SPDX-License-Identifier: MIT

export const PORT_ID = 'dmx';
export const TYPE_PREFIX = 'org.signalbox.dmx/';

/** Light types offered in Add track > Signal track. Lane order is channel order. */
export const LIGHT_TYPES = [
  { id: 'dimmer', name: 'Dimmer (1 channel)', lanes: [['level', 'Level']] },
  { id: 'rgb', name: 'RGB light (3 channels)', lanes: [['r', 'Red'], ['g', 'Green'], ['b', 'Blue']] },
  { id: 'rgbw', name: 'RGBW light (4 channels)', lanes: [['r', 'Red'], ['g', 'Green'], ['b', 'Blue'], ['w', 'White']] },
  { id: 'dim-rgb', name: 'Dimmer + RGB (4 channels)', lanes: [['dim', 'Dimmer'], ['r', 'Red'], ['g', 'Green'], ['b', 'Blue']] },
  { id: 'dim-rgb-strobe', name: 'Dimmer + RGB + strobe (5 channels)', lanes: [['dim', 'Dimmer'], ['r', 'Red'], ['g', 'Green'], ['b', 'Blue'], ['strobe', 'Strobe']] },
  { id: 'rgbaw-uv', name: 'RGBAW + UV light (6 channels)', lanes: [['r', 'Red'], ['g', 'Green'], ['b', 'Blue'], ['a', 'Amber'], ['w', 'White'], ['uv', 'UV']] },
];

const DIMMER = /^(dim|dimmer|level|intensity|master)$/i;
const CENTRED = /^(pan|tilt)$/i;

/**
 * A fixture someone described in the settings, as a light type:
 *   { "id": "spot", "name": "Mini spot", "channels": ["Pan", "Tilt", "Dimmer", {"name": "Gobo", "default": 0}] }
 * Channels are in DMX order. A channel is a name, or {name, id, default, level}.
 * Throws with a plain reason when it cannot be used.
 */
export function fixtureType(def) {
  const id = String(def?.id ?? '').trim().toLowerCase();
  if (!/^[a-z0-9][a-z0-9-]{0,39}$/.test(id)) throw new Error(`a fixture id is letters, digits and dashes (got "${def?.id ?? ''}")`);
  if (LIGHT_TYPES.some((t) => t.id === id)) throw new Error(`"${id}" is a built-in light type; pick another id`);
  const channels = Array.isArray(def.channels) ? def.channels : [];
  if (channels.length < 1 || channels.length > 64) throw new Error(`fixture "${id}" needs 1 to 64 channels`);
  const seen = new Set();
  const lanes = channels.map((c, i) => {
    const name = String(typeof c === 'string' ? c : c?.name ?? '').trim();
    if (!name) throw new Error(`fixture "${id}": channel ${i + 1} has no name`);
    let lane = String((typeof c === 'object' && c.id) || name).toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '') || `ch${i + 1}`;
    while (seen.has(lane)) lane += '-2';
    seen.add(lane);
    const extra = {};
    const def0 = typeof c === 'object' && Number.isFinite(c.default) ? c.default : CENTRED.test(name) ? 128 : 0;
    if (def0) extra.default = Math.max(0, Math.min(255, Math.round(def0)));
    if (typeof c === 'object' && typeof c.level === 'boolean') extra.level = c.level;
    return [lane, name, extra];
  });
  const name = String(def.name ?? '').trim() || id;
  return { id, name: `${name} (${lanes.length} channel${lanes.length === 1 ? '' : 's'})`, lanes, custom: true };
}

/** The built-in types and the usable fixtures from the settings; problems go to `complain`. */
export function allTypes(fixtures, complain = () => {}) {
  const types = [...LIGHT_TYPES];
  for (const def of Array.isArray(fixtures) ? fixtures : []) {
    try {
      const t = fixtureType(def);
      if (types.some((x) => x.id === t.id)) throw new Error(`fixture "${t.id}" is listed twice`);
      types.push(t);
    } catch (e) {
      complain(e.message);
    }
  }
  return types;
}

/** "U/C" with universe 1.. and channel 1..512; returns null for anything else. */
export function parseAddress(address) {
  const m = /^\s*(\d+)\s*\/\s*(\d+)\s*$/.exec(address ?? '');
  if (!m) return null;
  const universe = Number(m[1]);
  const channel = Number(m[2]);
  if (universe < 1 || universe > 32768 || channel < 1 || channel > 512) return null;
  return { universe, channel };
}

export function formatAddress(universe, channel) {
  return `${universe}/${channel}`;
}

/** The lanes for a light type (its id, or a type from allTypes) patched at universe/start channel. */
export function lanesFor(type, universe = 1, start = 1) {
  const t = typeof type === 'string' ? LIGHT_TYPES.find((x) => x.id === type) : type;
  if (!t) throw new Error(`unknown light type ${type}`);
  // Lanes marked level follow a signal group's intensity: the dimmer channel when the
  // light has one, otherwise every colour channel (they carry the brightness). Channels
  // that move or pick something (pan, a gobo wheel) never do.
  const hasDimmer = t.lanes.some(([id, name]) => DIMMER.test(id) || DIMMER.test(name));
  return t.lanes.map(([id, name, extra = {}], i) => ({
    id, name, kind: 'curve', min: 0, max: 255, default: extra.default ?? 0,
    level: extra.level ?? (hasDimmer ? DIMMER.test(id) || DIMMER.test(name) : !t.custom || /^(r|g|b|a|w|uv|red|green|blue|amber|white|lime|cyan|magenta|yellow)$/i.test(id)),
    address: formatAddress(universe, Math.min(512, start + i)), points: [],
  }));
}

/** Gives every curve lane of a track the next channel from start, in lane order. Other lanes keep theirs. */
export function repatch(lanes, universe, start) {
  let ch = start;
  return lanes.map((l) => (l.kind === 'cues' ? l : { ...l, address: formatAddress(universe, Math.min(512, ch++)) }));
}

/** Channel count a track uses (its curve lanes). */
export function channelCount(lanes) {
  return lanes.filter((l) => l.kind !== 'cues').length;
}

/** Writes frame values into universe buffers (Map universe -> Uint8Array(512)). Returns the universes touched. */
export function applyValues(universes, values) {
  const touched = new Set();
  for (const v of values) {
    const a = parseAddress(v.address);
    if (!a) continue;
    let buf = universes.get(a.universe);
    if (!buf) universes.set(a.universe, (buf = new Uint8Array(512)));
    buf[a.channel - 1] = Math.max(0, Math.min(255, Math.round(v.value)));
    touched.add(a.universe);
  }
  return touched;
}

/** Quarters in one bar of a meter like {numerator: 7, denominator: 8}. */
export function barQuarters(meter) {
  return (meter.numerator * 4) / meter.denominator;
}

/**
 * Chase: lights take turns, one step each. steps is how many steps fill one bar
 * (the meter's numerator by default, so a 7/8 bar is a seven-step chase).
 * Returns {loop, points}: points[i] is the curve for light i. The loop is
 * as long as it takes the pattern to line up with the bar again. width is how
 * much of a step stays lit (0..1).
 */
export function chase({ lights, meter, steps, value = 255, width = 1 }) {
  const n = lights;
  const bar = barQuarters(meter);
  const count = steps ?? meter.numerator;
  const stepLen = bar / count;
  // The pattern lines up again after lcm(lights, steps) steps, so loop that.
  const total = lcm(n, count);
  const loop = total * stepLen;
  const result = [];
  for (let light = 0; light < n; light++) {
    const pts = [{ quarter: 0, value: 0, step: true }];
    for (let s = 0; s < total; s++) {
      if (s % n !== light) continue;
      const on = s * stepLen;
      const off = on + stepLen * Math.max(0.05, Math.min(1, width));
      if (on === 0) pts[0] = { quarter: 0, value, step: true };
      else pts.push({ quarter: round(on), value, step: true });
      if (off < loop - 1e-9) pts.push({ quarter: round(off), value: 0, step: true });
    }
    result.push(dedupe(pts));
  }
  return { loop: round(loop), points: result };
}

/**
 * Downbeat flash: full at the start of every bar, fading out over `decay`
 * quarters. One bar long; the track loops it.
 */
export function downbeatFlash({ meter, value = 255, decay = 0.5 }) {
  const bar = barQuarters(meter);
  const d = Math.min(decay, bar);
  const pts = [{ quarter: 0, value }, { quarter: round(d), value: 0 }];
  return { loop: round(bar), points: dedupe(pts) };
}

function gcd(a, b) {
  return b ? gcd(b, a % b) : a;
}

function lcm(a, b) {
  return (a / gcd(a, b)) * b;
}

function round(q) {
  return Math.round(q * 1e6) / 1e6;
}

function dedupe(pts) {
  const out = [];
  for (const p of pts.sort((a, b) => a.quarter - b.quarter)) {
    if (out.length && out[out.length - 1].quarter === p.quarter) out[out.length - 1] = p;
    else out.push(p);
  }
  return out;
}

/** Linear value of a curve at q (matches the engine: ramps unless step, holds before the first and after the last point). */
export function valueAt(lane, q) {
  const pts = lane.points ?? [];
  if (!pts.length) return lane.default ?? 0;
  if (q <= pts[0].quarter) return pts[0].value;
  for (let i = 1; i < pts.length; i++) {
    const a = pts[i - 1];
    const b = pts[i];
    if (q < b.quarter) {
      if (a.step || b.quarter === a.quarter) return a.value;
      return a.value + ((b.value - a.value) * (q - a.quarter)) / (b.quarter - a.quarter);
    }
  }
  return pts[pts.length - 1].value;
}
