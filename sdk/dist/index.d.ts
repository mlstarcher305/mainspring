import { Connection, type ConnectOptions } from './client.js';
import { GeneratedApi } from './generated.js';
export * from './generated.js';
export { Connection, MainspringError, type ConnectOptions, type ConnectionState, type Caller } from './client.js';
/** A connection to Mainspring with every API method on it, grouped by namespace. */
export declare class Mainspring extends GeneratedApi {
    readonly connection: Connection;
    constructor(connection: Connection);
    /** Listens for an event; see Connection.on. */
    on: Connection['on'];
    /** Called when the connection opens or closes. */
    onState: Connection['onState'];
    close(): void;
}
/** Connects to Mainspring and says hello. */
export declare function connect(options?: ConnectOptions): Promise<Mainspring>;
