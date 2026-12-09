import { Connection, type ConnectOptions } from './client.js';
import { GeneratedApi } from './generated.js';
export * from './generated.js';
export { Connection, SignalboxError, type ConnectOptions, type ConnectionState, type Caller } from './client.js';
/** A connection to Signalbox with every API method on it, grouped by namespace. */
export declare class Signalbox extends GeneratedApi {
    readonly connection: Connection;
    constructor(connection: Connection);
    /** Listens for an event; see Connection.on. */
    on: Connection['on'];
    /** Called when the connection opens or closes. */
    onState: Connection['onState'];
    close(): void;
}
/** Connects to Signalbox and says hello. */
export declare function connect(options?: ConnectOptions): Promise<Signalbox>;
