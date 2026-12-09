// Mainspring SDK for TypeScript and JavaScript.
// SPDX-License-Identifier: MIT
//
//   import { connect } from '@mainspring/sdk';
//   const ms = await connect();
//   await ms.transport.play();
//   await ms.clocks.setTempo({ clock: 'a', bpm: 140 });
//   ms.on('clocks.tick', (tick) => console.log(tick.clocks));

import { Connection, type ConnectOptions } from './client.js';
import { GeneratedApi } from './generated.js';

export * from './generated.js';
export { Connection, MainspringError, type ConnectOptions, type ConnectionState, type Caller } from './client.js';

/** A connection to Mainspring with every API method on it, grouped by namespace. */
export class Mainspring extends GeneratedApi {
  constructor(readonly connection: Connection) {
    super(connection);
  }
  /** Listens for an event; see Connection.on. */
  on: Connection['on'] = (event, listener) => this.connection.on(event, listener);
  /** Called when the connection opens or closes. */
  onState: Connection['onState'] = (l) => this.connection.onState(l);
  close(): void {
    this.connection.close();
  }
}

/** Connects to Mainspring and says hello. */
export async function connect(options: ConnectOptions = {}): Promise<Mainspring> {
  const connection = new Connection(options);
  await connection.open();
  const ms = new Mainspring(connection);
  await ms.session.hello(options.client ? { client: options.client } : {});
  return ms;
}
