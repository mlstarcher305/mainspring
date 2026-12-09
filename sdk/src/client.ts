// Signalbox SDK: the connection. Handwritten; the typed methods are generated.
// SPDX-License-Identifier: MIT

import type { EventName, Events, MethodName, Methods } from './generated.js';

/** An error answer from Signalbox. `code` follows JSON-RPC; Signalbox's own codes start at 1000. */
export class SignalboxError extends Error {
  constructor(
    readonly code: number,
    message: string,
    readonly data?: unknown,
  ) {
    super(message);
    this.name = 'SignalboxError';
  }
}

export interface ConnectOptions {
  /** WebSocket URL. Default: $SIGNALBOX_URL under Node, the page's own host when loaded from Signalbox, else ws://127.0.0.1:7400/api. */
  url?: string;
  /** Pairing token, needed from other devices and from web pages Signalbox did not serve. Default: $SIGNALBOX_TOKEN under Node. */
  token?: string;
  /** A short name for your program, shown in Signalbox's log. */
  client?: string;
  /** Reconnect after the connection drops. Default true. */
  reconnect?: boolean;
  /** Milliseconds to wait for a reply. Default 10000. */
  timeoutMs?: number;
  /** A WebSocket constructor, for runtimes without a global one. */
  WebSocket?: typeof WebSocket;
}

export type ConnectionState = 'connecting' | 'open' | 'closed';

/** Anything that can make a call. */
export interface Caller {
  call<M extends MethodName>(method: M, params: Methods[M]['params']): Promise<Methods[M]['result']>;
}

type Listener = (data: never) => void;

interface Pending {
  resolve: (v: unknown) => void;
  reject: (e: unknown) => void;
  timer: ReturnType<typeof setTimeout>;
}

/** Environment variables, when running under Node (extensions get theirs from Signalbox). */
function env(name: string): string | undefined {
  const proc = (globalThis as { process?: { env?: Record<string, string | undefined> } }).process;
  return proc?.env?.[name] || undefined;
}

function defaultUrl(): string {
  const fromEnv = env('SIGNALBOX_URL');
  if (fromEnv) return fromEnv;
  const loc = (globalThis as { location?: Location }).location;
  if (loc && (loc.protocol === 'http:' || loc.protocol === 'https:')) {
    return `${loc.protocol === 'https:' ? 'wss' : 'ws'}://${loc.host}/api`;
  }
  return 'ws://127.0.0.1:7400/api';
}

/**
 * A JSON-RPC 2.0 connection to Signalbox over WebSocket. Reconnects on its
 * own and re-subscribes to events after a reconnect.
 */
export class Connection implements Caller {
  private ws?: WebSocket;
  private nextId = 1;
  private pending = new Map<number, Pending>();
  private listeners = new Map<string, Set<Listener>>();
  private stateListeners = new Set<(s: ConnectionState) => void>();
  private closedByUser = false;
  private retryMs = 250;
  private opened?: Promise<void>;
  state: ConnectionState = 'closed';

  constructor(private readonly options: ConnectOptions = {}) {}

  /** Opens the connection. Resolves once it is open. */
  open(): Promise<void> {
    this.closedByUser = false;
    if (this.opened && this.state !== 'closed') return this.opened;
    this.opened = new Promise<void>((resolve, reject) => {
      const WS = this.options.WebSocket ?? globalThis.WebSocket;
      if (!WS) throw new Error('No WebSocket available: pass options.WebSocket');
      let url = this.options.url ?? defaultUrl();
      const token = this.options.token ?? env('SIGNALBOX_TOKEN');
      if (token) url += (url.includes('?') ? '&' : '?') + 'token=' + encodeURIComponent(token);
      this.setState('connecting');
      const ws = new WS(url);
      this.ws = ws;
      let wasOpen = false;
      ws.onopen = () => {
        wasOpen = true;
        this.retryMs = 250;
        this.setState('open');
        const events = [...this.listeners.keys()].filter((k) => this.listeners.get(k)!.size);
        if (events.length) this.send('events.subscribe', { events }).catch(() => {});
        resolve();
      };
      ws.onmessage = (ev) => this.receive(String(ev.data));
      // Node's WebSocket reports a refused connection with an error event
      // and no close event, so a failed connect is handled from either.
      let closed = false;
      const onClosed = () => {
        if (closed) return;
        closed = true;
        this.setState('closed');
        for (const [, p] of this.pending) {
          clearTimeout(p.timer);
          p.reject(new SignalboxError(-32000, 'Connection closed'));
        }
        this.pending.clear();
        if (!wasOpen) reject(new SignalboxError(-32000, `Could not connect to ${url.replace(/token=[^&]*/, 'token=…')}`));
        if (!this.closedByUser && this.options.reconnect !== false && wasOpen) {
          setTimeout(() => this.open().catch(() => this.retryLater()), this.retryMs);
        }
      };
      ws.onclose = onClosed;
      ws.onerror = () => {
        if (!wasOpen) onClosed();
      };
    });
    return this.opened;
  }

  private retryLater() {
    if (this.closedByUser) return;
    this.retryMs = Math.min(this.retryMs * 2, 5000);
    setTimeout(() => this.open().catch(() => this.retryLater()), this.retryMs);
  }

  /** Closes the connection and stops reconnecting. */
  close(): void {
    this.closedByUser = true;
    this.ws?.close();
  }

  /** Calls a method by name. Prefer the typed methods, such as `ms.clocks.setTempo(...)`. */
  call<M extends MethodName>(method: M, params: Methods[M]['params']): Promise<Methods[M]['result']> {
    return this.send(method, params) as Promise<Methods[M]['result']>;
  }

  private send(method: string, params: unknown): Promise<unknown> {
    if (!this.ws || this.state !== 'open') return Promise.reject(new SignalboxError(-32000, 'Not connected'));
    const id = this.nextId++;
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => {
        this.pending.delete(id);
        reject(new SignalboxError(-32000, `No reply to ${method}`));
      }, this.options.timeoutMs ?? 10000);
      this.pending.set(id, { resolve, reject, timer });
      this.ws!.send(JSON.stringify({ jsonrpc: '2.0', id, method, params }));
    });
  }

  private receive(text: string) {
    let msg: { id?: number; result?: unknown; error?: { code: number; message: string; data?: unknown }; method?: string; params?: unknown };
    try {
      msg = JSON.parse(text);
    } catch {
      return;
    }
    if (msg.id !== undefined && msg.id !== null) {
      const p = this.pending.get(msg.id);
      if (!p) return;
      this.pending.delete(msg.id);
      clearTimeout(p.timer);
      if (msg.error) p.reject(new SignalboxError(msg.error.code, msg.error.message, msg.error.data));
      else p.resolve(msg.result);
      return;
    }
    if (msg.method) for (const l of this.listeners.get(msg.method) ?? []) (l as (d: unknown) => void)(msg.params);
  }

  /** Listens for an event. Subscribes on the server when the first listener is added. Returns a function that removes the listener. */
  on<E extends EventName>(event: E, listener: (data: Events[E]) => void): () => void {
    let set = this.listeners.get(event);
    if (!set) this.listeners.set(event, (set = new Set()));
    const first = set.size === 0;
    set.add(listener as Listener);
    if (first && this.state === 'open') this.send('events.subscribe', { events: [event] }).catch(() => {});
    return () => {
      set!.delete(listener as Listener);
      if (set!.size === 0 && this.state === 'open') this.send('events.unsubscribe', { events: [event] }).catch(() => {});
    };
  }

  /** Called whenever the connection opens or closes. */
  onState(listener: (s: ConnectionState) => void): () => void {
    this.stateListeners.add(listener);
    return () => this.stateListeners.delete(listener);
  }

  private setState(s: ConnectionState) {
    this.state = s;
    for (const l of this.stateListeners) l(s);
  }
}
