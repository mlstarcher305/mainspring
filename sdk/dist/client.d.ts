import type { EventName, Events, MethodName, Methods } from './generated.js';
/** An error answer from Mainspring. `code` follows JSON-RPC; Mainspring's own codes start at 1000. */
export declare class MainspringError extends Error {
    readonly code: number;
    readonly data?: unknown;
    constructor(code: number, message: string, data?: unknown);
}
export interface ConnectOptions {
    /** WebSocket URL. Default: $MAINSPRING_URL under Node, the page's own host when loaded from Mainspring, else ws://127.0.0.1:7400/api. */
    url?: string;
    /** Pairing token, needed from other devices and from web pages Mainspring did not serve. Default: $MAINSPRING_TOKEN under Node. */
    token?: string;
    /** A short name for your program, shown in Mainspring's log. */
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
/**
 * A JSON-RPC 2.0 connection to Mainspring over WebSocket. Reconnects on its
 * own and re-subscribes to events after a reconnect.
 */
export declare class Connection implements Caller {
    private readonly options;
    private ws?;
    private nextId;
    private pending;
    private listeners;
    private stateListeners;
    private closedByUser;
    private retryMs;
    private opened?;
    state: ConnectionState;
    constructor(options?: ConnectOptions);
    /** Opens the connection. Resolves once it is open. */
    open(): Promise<void>;
    private retryLater;
    /** Closes the connection and stops reconnecting. */
    close(): void;
    /** Calls a method by name. Prefer the typed methods, such as `ms.clocks.setTempo(...)`. */
    call<M extends MethodName>(method: M, params: Methods[M]['params']): Promise<Methods[M]['result']>;
    private send;
    private receive;
    /** Listens for an event. Subscribes on the server when the first listener is added. Returns a function that removes the listener. */
    on<E extends EventName>(event: E, listener: (data: Events[E]) => void): () => void;
    /** Called whenever the connection opens or closes. */
    onState(listener: (s: ConnectionState) => void): () => void;
    private setState;
}
