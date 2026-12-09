// Keeps how late frames went out, so the log can show the timing holds.
// SPDX-License-Identifier: MIT

export class TimingStats {
  constructor() {
    this.reset();
  }

  reset() {
    this.samples = [];
    this.dropped = 0;
    this.sent = 0;
  }

  /** lateMs: actual send time minus the frame's sendAtMs (negative is early). */
  add(lateMs) {
    this.sent++;
    if (this.samples.length < 10000) this.samples.push(lateMs);
  }

  summary() {
    const s = [...this.samples].sort((a, b) => a - b);
    const at = (p) => (s.length ? s[Math.min(s.length - 1, Math.floor(p * s.length))] : 0);
    const worst = s.length ? Math.max(Math.abs(s[0]), Math.abs(s[s.length - 1])) : 0;
    return { frames: this.sent, dropped: this.dropped, p50: at(0.5), p95: at(0.95), worst };
  }

  line() {
    const r = this.summary();
    return `${r.frames} frames, ${r.dropped} replaced before sending; send error p50 ${r.p50.toFixed(1)} ms, p95 ${r.p95.toFixed(1)} ms, worst ${r.worst.toFixed(1)} ms`;
  }
}
