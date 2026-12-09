// Art-Net 4 ArtDmx output over UDP.
// SPDX-License-Identifier: MIT
import { createSocket } from 'node:dgram';

const HEADER = Buffer.from('Art-Net\0', 'ascii');

/**
 * One ArtDmx packet. portAddress is the 15-bit Art-Net port address
 * (net << 8 | subnet << 4 | universe); sequence 1..255 (0 turns reordering off).
 */
export function artDmxPacket(portAddress, data, sequence = 0) {
  const len = Math.max(2, data.length + (data.length & 1));  // even, at least 2
  const p = Buffer.alloc(18 + len);
  HEADER.copy(p, 0);
  p.writeUInt16LE(0x5000, 8);  // OpDmx
  p.writeUInt16BE(14, 10);     // protocol version
  p[12] = sequence & 0xff;
  p[13] = 0;                   // physical
  p.writeUInt16LE(portAddress & 0x7fff, 14);
  p.writeUInt16BE(len, 16);
  Buffer.from(data.buffer, data.byteOffset, data.length).copy(p, 18);
  return p;
}

export class ArtNetOutput {
  /** host: a node or broadcast address. universeBase: the Art-Net port address of Signalbox universe 1. */
  constructor({ host = '255.255.255.255', port = 6454, universeBase = 0 } = {}) {
    this.host = host;
    this.port = port;
    this.universeBase = universeBase;
    this.sequence = 0;
    this.socket = createSocket({ type: 'udp4', reuseAddr: true });
    this.ready = new Promise((resolve, reject) => {
      this.socket.once('error', reject);
      this.socket.bind(0, () => {
        this.socket.setBroadcast(true);
        this.socket.off('error', reject);
        this.socket.on('error', (e) => console.error('Art-Net:', e.message));
        resolve();
      });
    });
  }

  get name() {
    return `Art-Net to ${this.host}:${this.port}`;
  }

  /** Sends one universe (Signalbox numbering, 1-based). */
  send(universe, data) {
    this.sequence = (this.sequence % 255) + 1;
    const packet = artDmxPacket(this.universeBase + universe - 1, data, this.sequence);
    this.socket.send(packet, this.port, this.host);
  }

  close() {
    try {
      this.socket.close();
    } catch {}
  }
}
