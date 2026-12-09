// Generated from api/mainspring.openrpc.json by tools/apigen (gen-sdk.mjs). Do not edit: change the schema and run npm run generate.
// SPDX-License-Identifier: MIT

import type { Caller } from './client.js';

/** The API version this SDK was generated for. */
export const API_VERSION = "0.1.0";

// ---------------------------------------------------------------- types

/** A clock's id, such as "a". */
export type ClockId = string;

/** A track's id, such as "drums". */
export type TrackId = string;

/** Tempo in quarter notes per minute. */
export type Bpm = number;

export type EventName = "transport.changed" | "clocks.tick" | "clocks.changed" | "tracks.changed";

export interface Hello {
  app: "Mainspring";
  appVersion: string;
  /** This schema's info.version. */
  apiVersion: string;
  /** The engine's sample rate in Hz. */
  sampleRate: number;
  /** Optional features this server has, such as "faust". */
  capabilities: string[];
}

export interface TransportState {
  playing: boolean;
  sampleRate: number;
  /** Samples since playback started. */
  positionSamples: number;
  positionSeconds: number;
}

export interface Meter {
  numerator: number;
  denominator: 1 | 2 | 4 | 8 | 16 | 32;
}

export interface ClockLink {
  parent: ClockId;
  ratio: number;
}

export interface ClockState {
  id: ClockId;
  /** The tempo in effect, following links. */
  bpm: number;
  meter: Meter;
  /** null for a free clock. */
  link: null | ClockLink;
  /** Position in quarters from the clock's start. */
  quarter: number;
  /** Bar number, counted from 1 in the current meter. */
  bar: number;
  /** Beat within the bar, counted from 1 in the meter's beat unit. */
  beat: number;
}

export interface ClockPosition {
  id: ClockId;
  bpm: number;
  quarter: number;
  bar: number;
  beat: number;
}

export interface ClockTick {
  positionSamples: number;
  clocks: ClockPosition[];
}

export interface TrackState {
  id: TrackId;
  /** The clock this track follows. */
  clock: ClockId;
  gain: number;
  pan: number;
  muted: boolean;
}

export interface Subscriptions {
  /** Every event this connection is now subscribed to. */
  events: EventName[];
}

// ---------------------------------------------------------------- methods

/** Parameters of session.hello. */
export interface SessionHelloParams {
  /** A short name for your program, shown in Mainspring's log. */
  client?: string;
}

/** Result of session.hello. */
export type SessionHelloResult = Hello;

/** Result of transport.play. */
export type TransportPlayResult = TransportState;

/** Result of transport.stop. */
export type TransportStopResult = TransportState;

/** Result of transport.get. */
export type TransportGetResult = TransportState;

/** Result of clocks.list. */
export type ClocksListResult = {
  clocks: ClockState[];
};

/** Parameters of clocks.get. */
export interface ClocksGetParams {
  /** The clock's id. */
  clock: ClockId;
}

/** Result of clocks.get. */
export type ClocksGetResult = ClockState;

/** Parameters of clocks.setTempo. */
export interface ClocksSetTempoParams {
  /** The clock's id. */
  clock: ClockId;
  /** Quarter notes per minute. */
  bpm: Bpm;
}

/** Result of clocks.setTempo. */
export type ClocksSetTempoResult = ClockState;

/** Parameters of clocks.setMeter. */
export interface ClocksSetMeterParams {
  /** The clock's id. */
  clock: ClockId;
  /** Beats per bar. */
  numerator: number;
  /** The note value of one beat: 4 for quarters, 8 for eighths. */
  denominator: 1 | 2 | 4 | 8 | 16 | 32;
}

/** Result of clocks.setMeter. */
export type ClocksSetMeterResult = ClockState;

/** Parameters of clocks.link. */
export interface ClocksLinkParams {
  /** The clock that will follow. */
  clock: ClockId;
  /** The clock to follow. It must not be the same clock or one that already follows this clock. */
  parent: ClockId;
  /** This clock's tempo divided by the parent's tempo, for example 1.5 for 3:2. */
  ratio: number;
}

/** Result of clocks.link. */
export type ClocksLinkResult = ClockState;

/** Parameters of clocks.unlink. */
export interface ClocksUnlinkParams {
  /** The clock's id. */
  clock: ClockId;
}

/** Result of clocks.unlink. */
export type ClocksUnlinkResult = ClockState;

/** Result of tracks.list. */
export type TracksListResult = {
  tracks: TrackState[];
};

/** Parameters of tracks.update. */
export interface TracksUpdateParams {
  /** The track's id. */
  track: TrackId;
  /** Linear gain, 1 for unity. */
  gain?: number;
  /** -1 for left, 0 for centre, 1 for right. */
  pan?: number;
  /** True to silence the track. */
  muted?: boolean;
}

/** Result of tracks.update. */
export type TracksUpdateResult = TrackState;

/** Parameters of events.subscribe. */
export interface EventsSubscribeParams {
  /** Event names, from the Events section. */
  events: EventName[];
}

/** Result of events.subscribe. */
export type EventsSubscribeResult = Subscriptions;

/** Parameters of events.unsubscribe. */
export interface EventsUnsubscribeParams {
  /** Event names to drop. */
  events: EventName[];
}

/** Result of events.unsubscribe. */
export type EventsUnsubscribeResult = Subscriptions;

/** Every method, by name: its parameters and its result. */
export interface Methods {
  "session.hello": { params: SessionHelloParams; result: SessionHelloResult };
  "transport.play": { params: Record<string, never>; result: TransportPlayResult };
  "transport.stop": { params: Record<string, never>; result: TransportStopResult };
  "transport.get": { params: Record<string, never>; result: TransportGetResult };
  "clocks.list": { params: Record<string, never>; result: ClocksListResult };
  "clocks.get": { params: ClocksGetParams; result: ClocksGetResult };
  "clocks.setTempo": { params: ClocksSetTempoParams; result: ClocksSetTempoResult };
  "clocks.setMeter": { params: ClocksSetMeterParams; result: ClocksSetMeterResult };
  "clocks.link": { params: ClocksLinkParams; result: ClocksLinkResult };
  "clocks.unlink": { params: ClocksUnlinkParams; result: ClocksUnlinkResult };
  "tracks.list": { params: Record<string, never>; result: TracksListResult };
  "tracks.update": { params: TracksUpdateParams; result: TracksUpdateResult };
  "events.subscribe": { params: EventsSubscribeParams; result: EventsSubscribeResult };
  "events.unsubscribe": { params: EventsUnsubscribeParams; result: EventsUnsubscribeResult };
}

/** Every event, by name: the data it carries. */
export interface Events {
  /** The transport started or stopped. */
  "transport.changed": TransportState;
  /** Where every clock is now. About 20 times a second while playing, and once on stop. */
  "clocks.tick": ClockTick;
  /** A clock's tempo, meter or link changed, from the API or the app. */
  "clocks.changed": ClockState;
  /** A track's properties changed, from the API or the app. */
  "tracks.changed": TrackState;
}

export type MethodName = keyof Methods;

export const METHOD_NAMES: MethodName[] = ["session.hello","transport.play","transport.stop","transport.get","clocks.list","clocks.get","clocks.setTempo","clocks.setMeter","clocks.link","clocks.unlink","tracks.list","tracks.update","events.subscribe","events.unsubscribe"];
export const EVENT_NAMES: EventName[] = ["transport.changed","clocks.tick","clocks.changed","tracks.changed"];

// ---------------------------------------------------------------- typed facade

/** Typed methods, grouped by namespace: `api.clocks.setTempo({ clock: "a", bpm: 140 })`. */
export class GeneratedApi {
  readonly session = {
    /**
     * Identify the server and list what it can do.
     * Call this first. It reports the app and API versions, the engine's sample rate, and optional capabilities such as 'faust' (live-coded Faust modules).
     */
    hello: (params?: SessionHelloParams): Promise<SessionHelloResult> => this.caller.call("session.hello", params ?? {}),
  };
  readonly transport = {
    /**
     * Start playback.
     * Starts every clock from its current position. Calling it while already playing does nothing.
     */
    play: (): Promise<TransportPlayResult> => this.caller.call("transport.play", {}),
    /**
     * Stop playback and return to the start.
     * Stops the transport, silences held notes and moves every clock back to quarter 0.
     */
    stop: (): Promise<TransportStopResult> => this.caller.call("transport.stop", {}),
    /**
     * Read the transport state.
     */
    get: (): Promise<TransportGetResult> => this.caller.call("transport.get", {}),
  };
  readonly clocks = {
    /**
     * List every clock with its tempo, meter, link and position.
     */
    list: (): Promise<ClocksListResult> => this.caller.call("clocks.list", {}),
    /**
     * Read one clock.
     * Errors: NotFound.
     */
    get: (params: ClocksGetParams): Promise<ClocksGetResult> => this.caller.call("clocks.get", params ?? {}),
    /**
     * Change a clock's tempo.
     * The change applies within one audio block and keeps the clock's position continuous. Setting the tempo of a linked clock unlinks it first. Clocks linked to this one follow the new tempo.
     * Errors: NotFound.
     */
    setTempo: (params: ClocksSetTempoParams): Promise<ClocksSetTempoResult> => this.caller.call("clocks.setTempo", params ?? {}),
    /**
     * Change a clock's meter.
     * Applies within one audio block. Metronome tracks on the clock follow the new meter.
     * Errors: NotFound.
     */
    setMeter: (params: ClocksSetMeterParams): Promise<ClocksSetMeterResult> => this.caller.call("clocks.setMeter", params ?? {}),
    /**
     * Make a clock follow another clock's tempo at a ratio.
     * From the parent's next bar line, this clock's tempo is the parent's tempo times the ratio, and it stays in a fixed phase with the parent. At that moment this clock jumps forward to its own next bar line so both start a bar together. The result describes the clock as it is now; the link shows once it has taken effect (use clocks.changed or clocks.get to see it).
     * Errors: NotFound, InvalidLink.
     */
    link: (params: ClocksLinkParams): Promise<ClocksLinkResult> => this.caller.call("clocks.link", params ?? {}),
    /**
     * Stop following another clock.
     * The clock keeps its current tempo and position and becomes free. Unlinking a free clock does nothing.
     * Errors: NotFound.
     */
    unlink: (params: ClocksUnlinkParams): Promise<ClocksUnlinkResult> => this.caller.call("clocks.unlink", params ?? {}),
  };
  readonly tracks = {
    /**
     * List every track.
     */
    list: (): Promise<TracksListResult> => this.caller.call("tracks.list", {}),
    /**
     * Change a track's gain, pan or mute.
     * Only the properties you pass change.
     * Errors: NotFound.
     */
    update: (params: TracksUpdateParams): Promise<TracksUpdateResult> => this.caller.call("tracks.update", params ?? {}),
  };
  readonly events = {
    /**
     * Start receiving events.
     * Adds the named events to this connection's subscriptions. The server then sends a notification whose method is the event name each time the event happens. Over OSC this method is not available.
     */
    subscribe: (params: EventsSubscribeParams): Promise<EventsSubscribeResult> => this.caller.call("events.subscribe", params ?? {}),
    /**
     * Stop receiving events.
     */
    unsubscribe: (params: EventsUnsubscribeParams): Promise<EventsUnsubscribeResult> => this.caller.call("events.unsubscribe", params ?? {}),
  };

  constructor(protected readonly caller: Caller) {}
}
