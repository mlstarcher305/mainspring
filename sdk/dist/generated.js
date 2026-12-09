// Generated from api/mainspring.openrpc.json by tools/apigen (gen-sdk.mjs). Do not edit: change the schema and run npm run generate.
// SPDX-License-Identifier: MIT
/** The API version this SDK was generated for. */
export const API_VERSION = "0.1.0";
export const METHOD_NAMES = ["session.hello", "transport.play", "transport.stop", "transport.get", "clocks.list", "clocks.get", "clocks.setTempo", "clocks.setMeter", "clocks.link", "clocks.unlink", "tracks.list", "tracks.update", "events.subscribe", "events.unsubscribe"];
export const EVENT_NAMES = ["transport.changed", "clocks.tick", "clocks.changed", "tracks.changed"];
// ---------------------------------------------------------------- typed facade
/** Typed methods, grouped by namespace: `api.clocks.setTempo({ clock: "a", bpm: 140 })`. */
export class GeneratedApi {
    caller;
    session = {
        /**
         * Identify the server and list what it can do.
         * Call this first. It reports the app and API versions, the engine's sample rate, and optional capabilities such as 'faust' (live-coded Faust modules).
         */
        hello: (params) => this.caller.call("session.hello", params ?? {}),
    };
    transport = {
        /**
         * Start playback.
         * Starts every clock from its current position. Calling it while already playing does nothing.
         */
        play: () => this.caller.call("transport.play", {}),
        /**
         * Stop playback and return to the start.
         * Stops the transport, silences held notes and moves every clock back to quarter 0.
         */
        stop: () => this.caller.call("transport.stop", {}),
        /**
         * Read the transport state.
         */
        get: () => this.caller.call("transport.get", {}),
    };
    clocks = {
        /**
         * List every clock with its tempo, meter, link and position.
         */
        list: () => this.caller.call("clocks.list", {}),
        /**
         * Read one clock.
         * Errors: NotFound.
         */
        get: (params) => this.caller.call("clocks.get", params ?? {}),
        /**
         * Change a clock's tempo.
         * The change applies within one audio block and keeps the clock's position continuous. Setting the tempo of a linked clock unlinks it first. Clocks linked to this one follow the new tempo.
         * Errors: NotFound.
         */
        setTempo: (params) => this.caller.call("clocks.setTempo", params ?? {}),
        /**
         * Change a clock's meter.
         * Applies within one audio block. Metronome tracks on the clock follow the new meter.
         * Errors: NotFound.
         */
        setMeter: (params) => this.caller.call("clocks.setMeter", params ?? {}),
        /**
         * Make a clock follow another clock's tempo at a ratio.
         * From the parent's next bar line, this clock's tempo is the parent's tempo times the ratio, and it stays in a fixed phase with the parent. At that moment this clock jumps forward to its own next bar line so both start a bar together. The result describes the clock as it is now; the link shows once it has taken effect (use clocks.changed or clocks.get to see it).
         * Errors: NotFound, InvalidLink.
         */
        link: (params) => this.caller.call("clocks.link", params ?? {}),
        /**
         * Stop following another clock.
         * The clock keeps its current tempo and position and becomes free. Unlinking a free clock does nothing.
         * Errors: NotFound.
         */
        unlink: (params) => this.caller.call("clocks.unlink", params ?? {}),
    };
    tracks = {
        /**
         * List every track.
         */
        list: () => this.caller.call("tracks.list", {}),
        /**
         * Change a track's gain, pan or mute.
         * Only the properties you pass change.
         * Errors: NotFound.
         */
        update: (params) => this.caller.call("tracks.update", params ?? {}),
    };
    events = {
        /**
         * Start receiving events.
         * Adds the named events to this connection's subscriptions. The server then sends a notification whose method is the event name each time the event happens. Over OSC this method is not available.
         */
        subscribe: (params) => this.caller.call("events.subscribe", params ?? {}),
        /**
         * Stop receiving events.
         */
        unsubscribe: (params) => this.caller.call("events.unsubscribe", params ?? {}),
    };
    constructor(caller) {
        this.caller = caller;
    }
}
