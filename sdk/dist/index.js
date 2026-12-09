// Signalbox SDK for TypeScript and JavaScript.
// SPDX-License-Identifier: MIT
//
//   import { connect } from '@signalbox/sdk';
//   const ms = await connect();
//   await ms.transport.play();
//   await ms.clocks.setTempo({ clock: 'a', bpm: 140 });
//   ms.on('clocks.tick', (tick) => console.log(tick.clocks));
import { Connection } from './client.js';
import { GeneratedApi } from './generated.js';
export * from './generated.js';
export { Connection, SignalboxError } from './client.js';
/** A connection to Signalbox with every API method on it, grouped by namespace. */
export class Signalbox extends GeneratedApi {
    connection;
    constructor(connection) {
        super(connection);
        this.connection = connection;
    }
    /** Listens for an event; see Connection.on. */
    on = (event, listener) => this.connection.on(event, listener);
    /** Called when the connection opens or closes. */
    onState = (l) => this.connection.onState(l);
    close() {
        this.connection.close();
    }
}
/** Connects to Signalbox and says hello. */
export async function connect(options = {}) {
    const connection = new Connection(options);
    await connection.open();
    const ms = new Signalbox(connection);
    await ms.session.hello(options.client ? { client: options.client } : {});
    return ms;
}
