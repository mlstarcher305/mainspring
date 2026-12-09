// ENTTEC DMX USB Pro (and compatible widgets) over a serial device.
// SPDX-License-Identifier: MIT
//
// The widget speaks framed messages: 0x7E, label, length (LSB, MSB), data,
// 0xE7. Label 6 sends a DMX packet; its data is the start code (0) and up to
// 512 channels. The widget does the DMX timing itself, so the serial port's
// baud rate does not matter, but the port must be raw (no line editing).
import { execFileSync } from 'node:child_process';
import { closeSync, openSync, writeSync } from 'node:fs';

export function usbProPacket(data, label = 6) {
  const payload = data.length + 1;
  const p = Buffer.alloc(payload + 5);
  p[0] = 0x7e;
  p[1] = label;
  p[2] = payload & 0xff;
  p[3] = payload >> 8;
  p[4] = 0;  // DMX start code
  Buffer.from(data.buffer, data.byteOffset, data.length).copy(p, 5);
  p[p.length - 1] = 0xe7;
  return p;
}

export class UsbProOutput {
  /** device: e.g. /dev/cu.usbserial-EN123456 on a Mac. universe: the Signalbox universe it plays. */
  constructor({ device, universe = 1 }) {
    this.device = device;
    this.universe = universe;
    const flag = process.platform === 'darwin' ? '-f' : '-F';
    try {
      execFileSync('stty', [flag, device, 'raw', '-echo', '57600']);
    } catch (e) {
      console.warn(`Could not set ${device} to raw mode (${e.message.split('\n')[0]}); trying anyway.`);
    }
    this.fd = openSync(device, 'w');
    this.ready = Promise.resolve();
  }

  get name() {
    return `DMX USB Pro on ${this.device}`;
  }

  send(universe, data) {
    if (universe !== this.universe) return;
    try {
      writeSync(this.fd, usbProPacket(data));
    } catch (e) {
      console.error(`${this.device}: ${e.message}`);
    }
  }

  close() {
    try {
      closeSync(this.fd);
    } catch {}
  }
}
