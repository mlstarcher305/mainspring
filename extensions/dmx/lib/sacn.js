// sACN (ANSI E1.31) data packets over UDP: the other common way to send DMX
// over a network. Multicast by default, so nodes find it without an address.
// SPDX-License-Identifier: MIT
import { createSocket } from 'node:dgram';
import { randomBytes } from 'node:crypto';

const ACN_ID = Buffer.from('ASC-E1.17\0\0\0', 'ascii');
export const SACN_PORT = 5568;

/** The multicast group of an sACN universe (1..63999). */
export function sacnGroup(universe) {
  return `239.255.${(universe >> 8) & 0xff}.${universe & 0xff}`;
}

/**
 * One E1.31 data packet for a universe of up to 512 slots.
 * cid: 16 bytes that name this sender for as long as it runs.
 */
export function sacnPacket(universe, data, sequence = 0, { cid, sourceName = 'Signalbox', priority = 100 } = {}) {
  const slots = Math.min(512, data.length);
  const p = Buffer.alloc(126 + slots);
  // Root layer
  p.writeUInt16BE(0x0010, 0);  // preamble size
  p.writeUInt16BE(0x0000, 2);  // postamble size
  ACN_ID.copy(p, 4);
  p.writeUInt16BE(0x7000 | (p.length - 16), 16);
  p.writeUInt32BE(0x00000004, 18);  // E1.31 data
  (cid ?? Buffer.alloc(16)).copy(p, 22, 0, 16);
  // Framing layer
  p.writeUInt16BE(0x7000 | (p.length - 38), 38);
  p.writeUInt32BE(0x00000002, 40);  // DMP inside
  p.write(String(sourceName).slice(0, 63), 44, 63, 'utf8');
  p[108] = Math.max(0, Math.min(200, priority));
  p.writeUInt16BE(0, 109);  // no synchronisation universe
  p[111] = sequence & 0xff;
  p[112] = 0;  // options
  p.writeUInt16BE(universe, 113);
  // DMP layer
  p.writeUInt16BE(0x7000 | (p.length - 115), 115);
  p[117] = 0x02;  // set property
  p[118] = 0xa1;
  p.writeUInt16BE(0, 119);
  p.writeUInt16BE(1, 121);
  p.writeUInt16BE(slots + 1, 123);
  p[125] = 0;  // DMX start code
  Buffer.from(data.buffer, data.byteOffset, slots).copy(p, 126);
  return p;
}

export class SacnOutput {
  /**
   * host: a node's address for unicast; leave it out to multicast each universe to its group.
   * universeBase: the sACN universe of Signalbox universe 1 (1 by default; sACN has no universe 0).
   */
  constructor({ host, port = SACN_PORT, universeBase = 1, priority = 100, sourceName = 'Signalbox', interface: iface } = {}) {
    this.host = host;
    this.port = port;
    this.universeBase = Math.max(1, universeBase);
    this.options = { cid: randomBytes(16), sourceName, priority };
    this.sequences = new Map();
    this.socket = createSocket({ type: 'udp4', reuseAddr: true });
    this.ready = new Promise((resolve, reject) => {
      this.socket.once('error', reject);
      this.socket.bind(0, () => {
        try {
          if (!host && iface) this.socket.setMulticastInterface(iface);
          if (!host) this.socket.setMulticastTTL(1);
        } catch (e) {
          console.error('sACN:', e.message);
        }
        this.socket.off('error', reject);
        this.socket.on('error', (e) => console.error('sACN:', e.message));
        resolve();
      });
    });
  }

  get name() {
    return this.host ? `sACN to ${this.host}:${this.port}` : `sACN multicast from universe ${this.universeBase}`;
  }

  /** Sends one universe (Signalbox numbering, 1-based). Each universe keeps its own sequence. */
  send(universe, data) {
    const u = this.universeBase + universe - 1;
    if (u < 1 || u > 63999) return;
    const seq = ((this.sequences.get(u) ?? -1) + 1) & 0xff;
    this.sequences.set(u, seq);
    this.socket.send(sacnPacket(u, data, seq, this.options), this.port, this.host ?? sacnGroup(u));
  }

  close() {
    try {
      this.socket.close();
    } catch {}
  }
}
