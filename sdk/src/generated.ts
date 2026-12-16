// Generated from api/signalbox.openrpc.json by tools/apigen (gen-sdk.mjs). Do not edit: change the schema and run npm run generate.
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

export type EventName = "transport.changed" | "clocks.tick" | "clocks.changed" | "tracks.changed" | "track.changed" | "clips.changed" | "slot.changed" | "mixer.changed" | "export.progress" | "tracks.listening" | "project.changed" | "recording.finished" | "session.error" | "extensions.changed" | "extensions.log" | "ports.frame" | "show.changed" | "bus.message" | "theme.changed" | "layout.changed" | "markers.changed" | "performance.dropout" | "samples.changed" | "samples.fetchRequested" | "cues.changed" | "cues.state" | "drums.pads";

export interface Hello {
  app: "Signalbox";
  appVersion: string;
  /** This schema's info.version. */
  apiVersion: string;
  /** The engine's sample rate in Hz. */
  sampleRate: number;
  /** Optional features this server has: "faust" (live-coded Faust in slots) and "plugins" (VST3, Audio Unit and scanned CLAP plugins, in the desktop app), "wasm" (WebAssembly modules) and "clap" (CLAP plugins by file path). */
  capabilities: string[];
  /** True when you connected from the same computer, so file methods (project.save, project.open, clips.addAudio, Faust from a path) are allowed. */
  local: boolean;
  /** The extension this connection belongs to, or null. */
  extension: null | ExtensionId;
  /** What this connection may call, or null for everything. */
  permissions: null | Permission[];
}

export interface TransportState {
  playing: boolean;
  recording: boolean;
  sampleRate: number;
  /** The playhead, in samples from the start of the timeline. */
  positionSamples: number;
  positionSeconds: number;
  loop: {
    enabled: boolean;
    startSeconds: number;
    endSeconds: number;
  };
  quantize?: LaunchQuantize;
  /** A quantized locate or stop waiting for its moment; null when none. */
  pending?: {
    kind: "locate" | "stop";
    /** When it happens (timeline seconds). */
    atSeconds: number;
    /** Where a locate goes. */
    targetSeconds: number | null;
  } | null;
  /** Punch in and out: with it on, Record only records between the two points. */
  punch?: {
    enabled: boolean;
    inSeconds: number;
    outSeconds: number;
  };
  /** Bars clicked before a recording that starts from stopped; 0 for none. */
  countInBars?: number;
  /** A click on every beat of a clock while playing (outputs 1-2 and the first clock unless `click` says otherwise; never exported). */
  metronome?: boolean;
  /** Record was pressed and has not started yet: it is counting in, or playing up to the punch-in point. */
  recordWaiting?: boolean;
  /** Seconds of count-in left; 0 when not counting in. */
  countInLeftSeconds?: number;
  /** Where the metronome and the count-in click, when it is not outputs 1-2 at full level on the first clock. */
  click?: {
    /** The left output of the pair the click goes to: 1 is outputs 1-2, 3 is outputs 3-4. */
    output: number;
    /** The click's level in dB. */
    levelDb: number;
    /** The clock the metronome follows. Left out: the first clock. */
    clock?: ClockId;
  };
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
  /** null for a free clock. A new link shows here once it takes effect, at the parent's next bar line. */
  link: null | ClockLink;
  /** Position in quarters from the clock's start. */
  quarter: number;
  /** Bar number, counted from 1 in the current meter. */
  bar: number;
  /** Beat within the bar, counted from 1 in the meter's beat unit. */
  beat: number;
  /** Present when the tempo changes along the clock: every tempo, the base first. */
  tempos?: TempoChange[];
  /** Present when the meter changes along the clock: every meter, the base first. */
  meters?: MeterChange[];
  /** Present when the clock has a key. */
  key?: ClockKey;
  /** Present when the clock has chords along it: every chord, in order. */
  chords?: ChordChange[];
  /** Key changes after the start, in order. Present only when there are any. */
  keyChanges?: KeyChange[];
  /** Present when the clock has a tuning other than twelve equal steps at A = 440 Hz. */
  tuning?: ClockTuning;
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

export interface Subscriptions {
  /** Every event this connection is now subscribed to. */
  events: EventName[];
}

/** A clip's id, unique within the project. */
export type ClipId = string;

/** A track kind's id (letters, digits and . - _ /). Bundled: audio (records and plays audio), midi (notes into an instrument) and signal (curve and cue lanes for an output port such as lights). Kind packages and extensions add more. */
export type TrackKind = string;

/** When a track's input is heard: never, while armed, or always. */
export type MonitorMode = "off" | "auto" | "on";

/** How a track plays audio clips that follow the tempo. stretch keeps their pitch while the tempo moves (the time stretcher). varispeed plays them faster or slower like tape, so pitch follows speed; on a varispeed track new audio clips follow the tempo from the start. Clips at their own speed play the same either way. */
export type ClipPlayer = "stretch" | "varispeed";

export type SlotKind = "" | "builtin" | "faust" | "plugin" | "wasm" | "clap" | "drums" | "rack";

export interface TrackSummary {
  id: TrackId;
  name: string;
  kind: TrackKind;
  clock: ClockId;
  gain: number;
  pan: number;
  muted: boolean;
  solo: boolean;
  armed: boolean;
  /** The track's own colour, one of the theme's six (the ones clocks, groups and markers use). Left out when the track has its kind's colour. */
  colour?: number;
}

export interface Track {
  id: TrackId;
  name: string;
  kind: TrackKind;
  clock: ClockId;
  gain: number;
  pan: number;
  muted: boolean;
  solo: boolean;
  armed: boolean;
  /** The track's own colour, one of the theme's six (the ones clocks, groups and markers use). Left out when the track has its kind's colour. */
  colour?: number;
  monitor: MonitorMode;
  player?: ClipPlayer;
  input: {
    /** Audio input channel from 0, -1 for none. */
    left: number;
    /** Second channel, -1 for mono. */
    right: number;
    /** Takes notes from the MIDI inputs. */
    midi: boolean;
  };
  clips: Clip[];
  /** The instrument slot, then the inserts. 5 slots unless the chain was grown or shrunk; there can be up to 128. */
  slots: SlotState[];
  signal?: SignalTrack;
  /** How front ends show it, from its kind (or worked out from what it holds when the kind is not installed). */
  look?: {
    kindName: string;
    holds: string[];
    editor: string;
    lane: string;
    colour: string;
  };
  freeze?: TrackFreeze;
  /** Swing on the track's MIDI (see tracks.update). Present only when the track swings. */
  swing?: number;
  /** The step swing works on, in quarters (0.5 or 0.25). Present only when the track swings. */
  swingGrid?: number;
  midiOutput?: MidiOutput;
  /** The MIDI-effect chain in front of the instrument. Present when the track's kind offers one (kinds that hold MIDI do, unless they say "midiEffects": false). */
  midiEffects?: MidiEffect[];
  /** MPE bend range in semitones (see tracks.update). Present only when it is not 48. */
  mpeBendRange?: number;
}

export interface SlotState {
  index: number;
  kind: SlotKind;
  name: string;
  /** The name of the processor now running, empty while loading or empty. */
  loaded: string;
  loading: boolean;
  /** Why the last load failed, or empty. */
  error: string;
  /** True when the processor ran too slowly and is bypassed until it is replaced. */
  bypassedForCpu: boolean;
  /** The track, in slot.changed events. */
  track?: TrackId;
  /** A plugin running in its own process (see slots.set). */
  sandbox?: boolean;
}

export interface Note {
  /** Quarters from the clip start. */
  start: number;
  /** Quarters. */
  length: number;
  /** MIDI note number; 60 is middle C. */
  pitch: number;
  /** 0 to 1. Default 0.8. */
  velocity?: number;
  /** How likely the note is to play each time it comes round (drum machine probability). Default 1, always. */
  chance?: number;
  /** The note's own expression (MPE): values move in a straight line between points of the same type and hold after the last. A clip with any plays every note on a MIDI channel of its own (2 to 16), so each bends by itself. Left out for a plain note. */
  expression?: NoteExpressionPoint[];
}

export interface Clip {
  id: ClipId;
  type: "midi" | "audio";
  name: string;
  /** A muted clip stays on the track but isn't heard: an unused take. */
  muted?: boolean;
  /** The row front ends draw it in, 0 the first. Clips on different lanes may overlap; recording over a clip puts the new take on a lane of its own. */
  lane?: number;
  /** The clip's own colour, one of the theme's six (the ones clocks, groups and markers use). Left out when the clip is drawn in its track's colour. */
  colour?: number;
  /** Quarters on the track's clock. */
  start: number;
  /** Quarters. For audio clips, the length at the clock's current tempo. */
  length: number;
  /** Empty for audio clips. */
  notes: Note[];
  /** Audio clips: the source file. */
  file?: string;
  /** MIDI clips: controller points (CC, pitch bend, pressure), by time. Left out when there are none. */
  controls?: ControllerPoint[];
  /** MIDI clips and audio clips that follow the tempo: the content quarter heard at the clip start. Left out when 0. */
  offset?: number;
  /** MIDI clips and audio clips that follow the tempo: content [0, loop) repeats for the clip's length. Left out when off. */
  loop?: number;
  /** Audio clips: linear gain. */
  gain?: number;
  /** Audio clips: fade-in in seconds. Left out when 0. */
  fadeIn?: number;
  /** Audio clips: fade-out in seconds. Left out when 0. */
  fadeOut?: number;
  /** Audio clips that follow the track's tempo (time-stretched). Left out when the clip plays at the source's own speed. */
  followTempo?: {
    /** The tempo the source was played at. */
    bpm: number;
  };
  /** Audio clips: the gain envelope, by source time. Left out when flat. */
  envelope?: GainPoint[];
  source?: ClipSource;
  /** Audio clips: seconds of crossfade into the clip that follows on the lane (clips.crossfade). Left out when 0. */
  crossfade?: number;
  /** Tempo-following audio clips: warp markers (clips.setWarp), in order. Left out when there are none. */
  warp?: WarpMarker[];
  /** Clips with the same link share their content (see clips.link): notes, controller points and loop length for MIDI clips, gain and gain envelope for audio clips. Left out for a clip on its own. */
  link?: string;
  /** Set on a MIDI clip written as a text pattern (see clips.setPattern): its notes come from the text. Left out for a clip whose notes were drawn, recorded or edited by hand. */
  pattern?: ClipPattern;
}

export interface ProjectState {
  /** The project folder, empty if never saved. */
  path: string;
  /** True when there are unsaved changes. */
  dirty: boolean;
  sampleRate: number;
  /** The project document, when asked for. */
  document?: Record<string, unknown>;
}

export interface TrackList {
  tracks: TrackSummary[];
}

/** Reverse-domain id such as org.example.my-extension: lowercase letters, digits, dots and hyphens. */
export type ExtensionId = string;

/** A namespace of methods an extension may call. session.* and events.* are always allowed; project includes file access only for extensions, which run on this computer. */
export type Permission = "transport" | "clocks" | "tracks" | "clips" | "slots" | "mixer" | "export" | "project" | "extensions" | "signals" | "show" | "theme" | "layout" | "samples";

export interface Extension {
  id: ExtensionId;
  name: string;
  version: string;
  description: string;
  /** The folder it was installed from. */
  path: string;
  enabled: boolean;
  /** waiting: it crashed and will be restarted after a delay. */
  state: "starting" | "running" | "stopped" | "crashed" | "waiting";
  /** Restarts since it was installed or enabled. */
  restarts: number;
  /** What its manifest asks for. */
  permissions: Permission[];
  /** Asked for by the manifest since the install and not allowed yet (see extensions.grant). The extension runs without them. */
  pendingPermissions?: Permission[];
  /** What it has done with its permissions: the permissions it has called on at least once since it was installed. One that never shows up here is one it asks for and has not needed so far. Kept across restarts; a permission the manifest stops asking for is dropped. */
  usedPermissions?: Permission[];
  /** What it has done with its permissions: calls refused with 1009 because the permission was not allowed, counted by permission and method since the extension was last allowed something or the app started. At most 24 different ones are kept. */
  refusedCalls?: RefusedCall[];
  /** URL path of its panel page, or empty if it has none. */
  panel: string;
  /** Pages of its panel that the app shows as views in its side rails, bottom dock or a floating panel (manifest "views"). */
  views: ExtensionView[];
  /** Why it last failed, or empty. */
  error: string;
  /** Devices it works with, from its manifest ("ENTTEC DMX USB Pro"). */
  hardware?: string[];
  /** How to use it, in a few plain sentences (manifest "usage"), or empty. */
  usage?: string;
  /** The last thing it printed since it last started, else the host's latest line about it, else null. */
  lastLine?: ExtensionLogLine | null;
}

export interface ExtensionView {
  /** The view's id in the app: <extension id>/<view id>. Layouts place it by this id. */
  id: string;
  title: string;
  /** Where it opens until a layout or the user moves it. */
  region: "left" | "right" | "bottom" | "floating";
  /** URL path of the page, under the extension's panel. */
  url: string;
  /** Its icon on the rails' icon strips: a built-in icon name (mixer, devices, editor, library, log, settings, phone, show, ...). Empty draws the first letter of the title. */
  icon?: string;
}

/** A group with its own audio (a sum group): "main" in new projects, b1.. in old ones, g1.. for groups added since. "master" still names the main group (the first one going straight to the mix outputs). */
export type BusId = string;

/** A track id or a group id. "master" names the main group. */
export type StripId = string;

export interface BusSlot {
  index: number;
  kind: SlotKind;
  name: string;
  /** The name of what is running in the slot, or empty. */
  loaded: string;
  error: string;
}

/** The audio side of a sum group. */
export interface Bus {
  id: BusId;
  name: string;
  /** Linear gain, 1 for unity. */
  gain: number;
  pan: number;
  muted: boolean;
  /** The clock its automation and tempo-synced effects follow. */
  clock: string;
  /** Recent peak level of its output, linear. */
  peak?: number;
  /** Four insert effects, in order. */
  slots: BusSlot[];
  output: Output;
}

export interface MixerState {
  /** Samples between the timeline and the outputs, added by delay compensation. Every output pair is lined up with the others. */
  latency: number;
  /** The groups that sum audio (mode sum), in order. */
  buses: Bus[];
  /** The output pair that is "the mix": the loudness meter measures it and export renders it as the mix. Default out:1-2. */
  mixTarget: string;
  /** Every group, parents before their children. */
  groups: Group[];
  /** Whether moving or duplicating a clip takes the automation under it along. Default true. */
  automationFollowsClips?: boolean;
  /** Whether any strip has a lane overridden by hand (see mixer.reenableAutomation). */
  automationOverridden?: boolean;
}

export interface Send {
  index: number;
  /** The bus it feeds, or empty when the send is off. */
  bus: string;
  level: number;
  /** True to send before the track's gain, pan and mute. */
  preFader: boolean;
}

export interface AutomationPoint {
  /** Where, in quarter notes on the strip's clock. */
  quarter: number;
  /** Gain is linear (0 to 4), pan -1 to 1, mute 0 or 1, send level 0 to 4, parameters in their own range; intensity, mix and bypass 0 to 1; values and ports in their control's range. */
  value: number;
  /** True to hold this value until the next point instead of ramping to it. Default false. */
  step?: boolean;
  /** Bend of the ramp to the next point: 0 (the default) is a straight line, above 0 starts slowly and speeds up, below 0 starts fast and eases in. */
  curve?: number;
}

/** What a lane moves: gain, pan, mute, send:N (a send's level), param:SLOT:ID (a parameter of the processor in a slot, by its id; see mixer.parameters), played with the audio; or intensity (groups), mix:SLOT, bypass:SLOT, midifx:INDEX:ID (a parameter of a MIDI effect in a track's chain, by its place and the parameter's id; see midifx.list), mod:ID:SETTING (a setting of one of the strip's own modulators, such as mod:m1:rate; see mixer.modulators), port:PORT:NAME or value:NAME (any control a strip shows, see mixer.controls), set as the playhead moves (about 50 times a second). */
export type AutomationTarget = string;

export interface AutomationLane {
  target: AutomationTarget;
  points: AutomationPoint[];
}

export interface Strip {
  strip: StripId;
  output: Output;
  /** Four sends on tracks; none on groups. */
  sends: Send[];
  /** False when the mode is off (its automation is ignored). */
  automationEnabled: boolean;
  automation: AutomationLane[];
  /** Samples of delay its own effects add. */
  latency: number;
  /** Per slot (a track's slot 0 is its instrument): bypassed. A bypassed effect passes audio through; a bypassed instrument is silent. */
  slotBypass?: boolean[];
  /** Per slot: wet/dry mix, 0 dry to 1 wet (the default). */
  slotMix?: number[];
  /** Per slot: the id of the track whose signal the device listens to (its sidechain key), "" for none. See mixer.setSlotSidechain. */
  slotSidechain?: string[];
  /** Per slot: true when the device loaded there listens to a sidechain key (a Faust effect with more than two inputs, a plugin with a sidechain bus, a rack holding one). */
  slotTakesSidechain?: boolean[];
  automationMode?: AutomationMode;
  /** Targets whose lane was overridden by moving the control by hand; they hold the hand-set value until mixer.reenableAutomation. */
  overridden?: string[];
  /** Targets recording now (touch, latch or write while playing). */
  recording?: string[];
}

export interface Parameter {
  slot: number;
  /** Stable between loads of the same instrument or effect. */
  id: string;
  name: string;
  min: number;
  max: number;
  default: number;
  value: number;
  /** For a parameter that picks one of a few things: the names of values 0, 1, 2 ... Show it as a list, not a knob. */
  choices?: string[];
  /** What the number is in (Hz, dB, ms ...), when the module says. The value is already in this unit: -18 with unit dB is -18 dB. */
  unit?: string;
  /** The value to put at the middle of a knob, for a range heard as ratios (a frequency from 20 to 20000 Hz has 632 here). Left out when steps are even. */
  mid?: number;
  /** The value in the device's own words, when it has them: a hosted plugin's own text for the value ("-6.0 dB", "1/8 dotted"). Only from mixer.parameters. */
  text?: string;
}

/** WAV at 16 or 24 bit or 32-bit float, or FLAC at 16 or 24 bit. 16-bit output is dithered. */
export type ExportFormat = "wav16" | "wav24" | "wav32f" | "flac16" | "flac24";

export interface ExportStatus {
  running: boolean;
  /** The last export ended, successfully or not. */
  finished: boolean;
  progress: number;
  /** Why the last export failed, or empty. */
  error: string;
  /** The files written, the mix first. */
  files: string[];
  /** Length of the audio being written. */
  seconds: number;
  /** What normalize or loudness turned every file up (or down) by, in dB, once the export has finished. 0 without them. */
  gainDb: number;
  /** The mix's integrated loudness in LUFS (ITU-R BS.1770) as written, after any normalize or loudness gain, once the export or the measurement has finished; null before that and for a silent mix. */
  lufs: number | null;
  /** The mix's highest sample in dBFS as written, once the export or the measurement has finished; null before that and for a silent mix. */
  peakDb: number | null;
}

/** Which clocks send and follow outside clocks, and the timecode sent for the timeline. These are studio settings: they stay when another project opens and are not saved in projects. */
export interface SyncState {
  /** Clock whose MIDI clock (24 ticks per quarter, Start, Stop, Song Position) goes to the MIDI clock output device chosen in the app; "" for none. */
  midiClockOut: string;
  /** Clock that follows MIDI clock arriving on any enabled MIDI input (tempo, phase and transport); "" for none. */
  midiClockIn: string;
  /** Clock that follows the Ableton Link session (tempo, phase within its bar, start and stop); "" when not on Link. */
  link: string;
  /** Whether this host has Ableton Link (the desktop app does; the headless signalboxd does not). */
  linkAvailable: boolean;
  /** Other apps in the Link session. */
  linkPeers: number;
  /** Tempo of the MIDI clock arriving now; 0 when none arrives. */
  midiClockInBpm: number;
  /** MIDI timecode (MTC) sent for the timeline to the same output device as MIDI clock: frames a second, or 0 when off. No drop frame. */
  timecodeFps: 0 | 24 | 25 | 30;
  /** The time of day at the start of the timeline, in seconds: 3600 makes the timeline start at 01:00:00:00. */
  timecodeOffsetSeconds: number;
  /** The transport follows MIDI timecode arriving on any MIDI input: it plays from where the sender is, jumps when it is more than two frames away, pauses when the timecode stops and goes where a full-frame message says. timecodeOffsetSeconds is the time of day at the start of the timeline for both directions. */
  timecodeIn: boolean;
  /** The hardware audio input on which timecode as audio (LTC) is followed, 1 for the first; 0 when off. The transport follows it the way it follows MIDI timecode: it plays once two frames in a row agree, jumps when more than two frames away and pauses when the timecode stops. Any rate (24, 25, 29.97 drop, 30) is read from the signal. See docs/SYNC.md. */
  ltcInput: number;
  /** The timecode last heard while following (MIDI timecode or LTC), as hh:mm:ss:ff (hh:mm:ss;ff for drop frame). Null when none has arrived or following is off. */
  timecodeInHeard: string | null;
  /** The rate of the timecode heard: 24, 25, 29.97 (drop frame) or 30. 0 when none. */
  timecodeInFps: number;
}

export interface SignalPoint {
  /** Position in quarter notes on the track's clock (within the loop, if the track loops). */
  quarter: number;
  value: number;
  /** Hold this value until the next point instead of ramping to it. */
  step?: boolean;
}

export interface SignalCue {
  quarter: number;
  name: string;
  /** Anything; passed to the port with the cue. */
  data?: unknown;
}

/** One lane of a signal track: a curve (a value over time) or cues (moments). The core does not interpret address; the port does. */
export interface SignalLane {
  id: string;
  name?: string;
  kind?: "curve" | "cues";
  min?: number;
  max?: number;
  default?: number;
  /** Where the port sends this lane, e.g. "1/12" for DMX universe 1, channel 12. */
  address?: string;
  points?: SignalPoint[];
  cues?: SignalCue[];
  /** A level, such as a dimmer: the intensity of the groups the track sits in scales it toward min. Default false. */
  level?: boolean;
}

export interface SignalTrack {
  /** The track type it was made from; "" for a plain signal track. */
  type: string;
  /** Output port id; "" for none. */
  port: string;
  /** Lanes repeat every this many quarters; 0 plays once. */
  loop: number;
  lanes: SignalLane[];
  /** The track type's mixer controls, kept as declared. */
  controls?: unknown[];
}

export interface Port {
  id: string;
  name: string;
  /** Frames per second. */
  rateHz: number;
  /** How long the device takes to show a frame; frames say to send this much earlier. */
  latencyMs: number;
  /** How far ahead frames are computed and delivered. */
  leadMs: number;
  /** Another port whose tracks this one also receives (a preview or a logger); "" for none. */
  mirror: string;
}

export interface TrackType {
  id: string;
  name: string;
  port: string;
  loop: number;
  lanes: SignalLane[];
  /** Mixer controls for tracks of this type (see the mixer docs). */
  controls?: unknown[];
}

export interface PortFrame {
  port: string;
  /** Unix time in ms when the frame should be seen or heard (Date.now() clock). */
  atMs: number;
  /** atMs minus the port's latency: when to send it to the device. */
  sendAtMs: number;
  playing: boolean;
  values: {
    track: string;
    lane: string;
    address: string;
    value: number;
  }[];
  cues: {
    track: string;
    lane: string;
    address: string;
    name: string;
    quarter: number;
    data?: unknown;
  }[];
}

/** The next project, read ahead of time by project.preload. */
export interface PreloadState {
  /** The project folder (or file). */
  path: string;
  /** Every Faust module and plugin has loaded (or failed). */
  ready: boolean;
  /** Modules and plugins that load in the background. */
  slots: number;
  slotsReady: number;
  /** Audio clips read into memory. */
  audioFiles: number;
  /** Slots that could not load; they will be tried again when the project opens. */
  errors: string[];
}

/** Performance mode: show-safe and the preloaded next project. */
export interface ShowState {
  /** Structural edits are refused (error 1010) so nothing can be changed by accident during a show. Transport, tempo, mixing and opening projects still work. */
  safe: boolean;
  /** The preloaded next project, or null. */
  preload: PreloadState | null;
}

/** A message on the message bus. */
export interface BusMessage {
  /** Usually an extension id, so a panel and its process can talk. */
  topic: string;
  /** Anything JSON. */
  data: unknown;
}

/** A theme id: dark, light, flare, a user theme's id, or <extension id>/<theme id>. */
export type ThemeId = string;

/** A theme with every token filled in. Colours are #RRGGBBAA. */
export interface Theme {
  id: ThemeId;
  name: string;
  /** built-in, user, or extension:<id>. */
  source: string;
  /** True for dark themes (light text on dark panels). */
  dark: boolean;
  author?: string;
  description?: string;
  colors: Record<string, unknown>;
  fonts: Record<string, unknown>;
  metrics: Record<string, unknown>;
}

/** A theme as written in a file: only the tokens it changes. See theme.tokens for every token, and docs/THEMES.md. */
export interface ThemeFile {
  /** Lower-case letters, digits and dashes. */
  id: string;
  name?: string;
  /** The theme it starts from (default dark). */
  base?: string;
  dark?: boolean;
  author?: string;
  description?: string;
  colors?: Record<string, unknown>;
  fonts?: Record<string, unknown>;
  metrics?: Record<string, unknown>;
}

export interface ThemeSummary {
  id: ThemeId;
  name: string;
  source: string;
  active: boolean;
  dark: boolean;
  /** Why the theme can't be used (a broken file). */
  error?: string;
}

/** A control to add to a strip. Only target is needed for a parameter or a readout: range and label come from it. */
export interface ControlSpec {
  /** Unique on the strip; default the target. */
  id?: string;
  label?: string;
  /** meter is for a readout:SLOT:ID target and is set for you: it shows a value and cannot be moved. A meter's value is in the readout's own unit (its dB is already dB, not a gain). */
  kind?: "fader" | "knob" | "toggle" | "meter";
  /** dB (the value is a linear gain, shown in dB, unless plain is true), %, Hz, rpm, ... or empty. */
  unit?: string;
  /** With unit dB: the value already is the number of dB (a compressor's threshold), not a linear gain. Set for you when a pinned parameter is in dB. */
  plain?: boolean;
  min?: number;
  max?: number;
  default?: number;
  /** The value at the middle of the travel, for skewed ranges. */
  mid?: number;
  /** What it moves: gain, pan, mute, solo, send:N, param:SLOT:ID, midifx:INDEX:ID (a parameter of the MIDI effect at that place in the track's chain; it follows the effect when the chain changes), mod:ID:SETTING (a setting of one of the strip's own modulators, such as an LFO's rate: mod:m1:rate; it goes when the modulator is removed), bypass:SLOT, mix:SLOT, port:PORT:NAME (an extension's output port) or value:NAME (a value kept for the strip). readout:SLOT:ID shows one of the readouts of the device in that slot (see mixer.readouts) as a meter on the strip, for example a compressor's gain reduction; label, unit and range come from the readout. */
  target: string;
  /** The strip's main fader. */
  main?: boolean;
}

/** A fader, knob, toggle or meter on a mixer strip. A meter shows what a device reads; mixer.setControl refuses it. */
export interface Control {
  id: string;
  label: string;
  kind: "fader" | "knob" | "toggle" | "meter";
  unit: string;
  min: number;
  max: number;
  default: number;
  mid?: number;
  target: string;
  main: boolean;
  /** Now, after automation. */
  value: number;
  /** Automation is moving it. */
  automated: boolean;
  source: "built-in" | "pinned" | "declared" | "kind";
  /** The MIDI control that moves it (ch1 cc7), or empty. */
  learned: string;
}

export interface StripControls {
  strip: StripId;
  controls: Control[];
}

/** A group id: "main", g1, g2, ... (b1.. for buses of old projects). "master" names the main group. */
export type GroupId = string;

/** A group holds tracks and other groups; groups nest and the tree is the routing: a track or group sits in the group its output goes to. There is no required master: new projects start with one group, Main, going to out:1-2, and any group or track can go to its own outputs. kind sum runs the children's audio through the group's effects and fader; kind vca has no audio of its own, its fader scales the children and their audio goes on to where the group goes. link moves the children's faders (by the same dB), mutes and solos together. Groups holding signal tracks (lights) have an intensity that scales their level lanes; mute sends their defaults. */
export interface Group {
  id: GroupId;
  name: string;
  kind: "sum" | "vca";
  /** Its children, tracks then groups. */
  members: StripId[];
  /** Linear, 1 for unity. A sum group's fader, or a vca group's scale on its children. */
  gain: number;
  muted: boolean;
  /** Which of the theme's six clock colours marks it. */
  colour: number;
  link: boolean;
  output: Output;
  /** Signal port used by signal tracks inside that have none of their own. Empty for none. */
  port: string;
  pan: number;
  /** Scales the level lanes (dimmers) of signal tracks inside. */
  intensity: number;
  /** Something inside makes sound. */
  holdsAudio: boolean;
  /** Something inside is a signal track. */
  holdsSignal: boolean;
  /** The clock its automation and tempo-synced effects follow. */
  clock: string;
}

export interface Meters {
  strips: {
    strip: StripId;
    /** Left and right peak in dBFS, held and falling (-144: silence). */
    peak: number[];
    /** Left and right RMS over about 300 ms, dBFS. */
    rms: number[];
    /** Went over 0 dBFS since mixer.resetMeters. */
    clipped: boolean;
    loudness?: LoudnessMeter;
  }[];
  loudness: LoudnessMeter;
}

/** One controller message in a MIDI clip. The value holds until the next point for the same controller. */
export interface ControllerPoint {
  /** Quarters from the clip start. */
  start: number;
  /** 0 to 127: a MIDI control change (1 is the mod wheel, 64 sustain, 74 brightness). 128: pitch bend. 129: channel pressure. */
  cc: number;
  /** 0 to 1. For pitch bend 0.5 is the middle (no bend). */
  value: number;
}

/** A point of an audio clip's gain envelope. The gain moves in a straight line between points; before the first and after the last point the nearest one holds. */
export interface GainPoint {
  /** Seconds into the source audio (not the clip), so the envelope stays with the sound when the clip is trimmed, split or stretched. */
  at: number;
  /** Linear gain: 1 leaves the sound as it is, 0.5 is about -6 dB, 0 is silent. */
  gain: number;
}

/** Where an audio clip's sound comes from in its file. */
export interface ClipSource {
  /** The first source frame the clip plays. */
  offset: number;
  /** Frames played, for clips at the source's own speed. */
  frames: number;
  /** Frames in the whole source. */
  length: number;
  sampleRate: number;
  channels: number;
}

export interface TrackKindSlot {
  /** 0 the instrument slot, 1 and up the inserts. */
  slot: number;
  /** builtin, faust, wasm or plugin, as slots.set. */
  kind: string;
  name?: string;
  /** A file; relative paths are inside the kind's folder. */
  path?: string;
  code?: string;
  pluginId?: string;
}

/** A track kind as written in a package's signalbox-kind.json. Unknown keys are ignored. A kind is for a new sort of content or a new editor; an instrument, an effect or a MIDI effect is a module that loads on any track, and a kind that only adds one to a bundled kind is refused (docs/EXTENDING.md). */
export interface TrackKindPackage {
  id: TrackKind;
  /** Display name, also the base of new tracks' names ("Motor axis 1"). */
  name?: string;
  /** One sentence for menus. */
  description?: string;
  /** What its tracks hold: audio and midi clips, or signal lanes (not both). */
  holds?: Array<"audio" | "midi" | "signal">;
  inputs?: {
    /** New tracks listen to the first audio input. */
    audio?: boolean;
    /** New tracks take notes from every MIDI input. */
    midi?: boolean;
  };
  monitor?: MonitorMode;
  /** Starting fader, linear (default 0.8). */
  gain?: number;
  player?: ClipPlayer;
  /** What new tracks start with in their slots. Starting slots alone do not make a kind: the instrument or effect itself is a module. */
  slots?: TrackKindSlot[];
  /** For kinds that hold signal: the lanes, port and loop new tracks start with. */
  signal?: SignalTrack | null;
  /** What opens on a clip or lane: piano-roll, audio, signal-lanes, none, or panel:<extension id>. */
  editor?: string;
  /** How the arrange lane is drawn: notes, waveform, signal or blocks. */
  lane?: string;
  /** #rrggbb, or empty for the theme's colour. */
  colour?: string;
  /** The mixer strip's controls, as mixer.declareControls takes them; empty for the standard set. */
  controls?: unknown[];
  /** Whether its tracks have a MIDI-effect chain (true or false), or the MIDI effects new tracks start with, in order (which also turns the chain on). Defaults to on for kinds that hold MIDI. */
  midiEffects?: boolean | TrackKindSlotFx[];
}

export interface TrackKindInfo {
  id: TrackKind;
  /** Display name, also the base of new tracks' names ("Tape 1"). */
  name: string;
  /** One sentence for menus. */
  description: string;
  /** What its tracks hold: audio and midi clips, or signal lanes (not both). */
  holds: Array<"audio" | "midi" | "signal">;
  inputs: {
    /** New tracks listen to the first audio input. */
    audio?: boolean;
    /** New tracks take notes from every MIDI input. */
    midi?: boolean;
  };
  monitor: MonitorMode;
  /** Starting fader, linear (default 0.8). */
  gain: number;
  player: ClipPlayer;
  /** What new tracks start with in their slots. */
  slots: TrackKindSlot[];
  /** For kinds that hold signal: the lanes, port and loop new tracks start with. */
  signal: SignalTrack | null;
  /** What opens on a clip or lane: piano-roll, audio, signal-lanes, none, or panel:<extension id>. */
  editor: string;
  /** How the arrange lane is drawn: notes, waveform, signal or blocks. */
  lane: string;
  /** #rrggbb, or empty for the theme's colour. */
  colour: string;
  /** The mixer strip's controls, as mixer.declareControls takes them; empty for the standard set. */
  controls: unknown[];
  /** bundled, folder, client (registered over the API) or the extension's id. */
  owner: string;
  /** The package folder, or empty. */
  folder: string;
  /** Offered by Add track and tracks.add. Tracks of a kind that is off keep working. */
  enabled: boolean;
  /** It covers another kind with the same id (such as a bundled one), which comes back when it goes. */
  replaces: boolean;
  /** Whether its tracks have a MIDI-effect chain (true or false), or the MIDI effects new tracks start with, in order (which also turns the chain on). Defaults to on for kinds that hold MIDI. */
  midiEffects?: boolean | TrackKindSlotFx[];
}

/** Where a strip goes: a group id, a pair of outputs ("out:1-2", "out:3-4", ... up to out:31-32), or "none". "master" names the main group. */
export type Output = string;

/** A layout id: default, mixing, studio, stage, compact, headers-right, tall, a user layout's id, or <extension id>/<layout id>. */
export type LayoutId = string;

export interface LayoutSummary {
  id: LayoutId;
  name: string;
  description: string;
  /** built-in, user or extension:<id>. */
  source: string;
  /** Why the layout can't be used (a broken file). */
  error?: string;
}

/** Where the window's views go and how track headers look. See docs/LAYOUTS.md. */
export interface Layout {
  id: string;
  name?: string;
  description?: string;
  /** left, right and bottom: {open, size, views, active}. */
  regions: Record<string, unknown>;
  /** Floating views: {view, open, x, y, w, h}. */
  floating: Record<string, unknown>[];
  /** Track headers: {header, width, height, elements}. */
  tracks: Record<string, unknown>;
}

/** <type>:<id>, as library.list gives it: extension:org.signalbox.dmx, kind:audio, signal-type:dmx-rgb, module:built-in/effects/reverb.dsp, theme:dark, layout:studio. */
export type LibraryItemId = string;

/** One thing an item adds to Signalbox. */
export interface LibraryAdd {
  /** track kind, track type, instrument, effect, mixer controls, panel, view, output, hardware, theme or layout. */
  type: string;
  name: string;
  /** A few words more, or empty. */
  detail: string;
}

/** One thing installed on this computer, described for people who don't write code. */
export interface LibraryItem {
  id: LibraryItemId;
  /** extension: a program that adds features; kind: a kind of track; signal-type: a ready-made signal track (lights, motors) an extension offers; module: a Faust or WebAssembly instrument or effect; theme: colours and fonts; layout: an arrangement of the window. */
  type: "extension" | "kind" | "signal-type" | "module" | "theme" | "layout";
  name: string;
  /** One plain sentence on what it is. */
  description: string;
  /** For a sound module that names one (`declare category "Dynamics";` in a Faust file): the kind of effect or instrument it is. Menus and the Library group and find modules by it. */
  category?: string;
  /** Extensions only; empty otherwise. */
  version: string;
  /** Where it came from: it ships with Signalbox, it is in one of the user's folders (or an installed extension), an extension registered it, or another API client registered it. */
  source: "built-in" | "user" | "extension" | "client";
  /** The extension it came with, or empty. */
  from: string;
  /** That extension's name, or empty. */
  fromName: string;
  /** Its folder or file on this computer, or empty when it has none (built-ins, registered ones). */
  path: string;
  enabled: boolean;
  /** Themes and layouts: the one in use. */
  active: boolean;
  /** on, off, in use, error, or an extension's state (running, starting, waiting, crashed, stopped). */
  status: string;
  /** What is wrong, or empty. */
  problem: string;
  /** How many tracks (kinds) or slots (modules) of the open project use it. */
  inUse: number;
  /** What can be done with it: library.setEnabled, library.reload, show its folder, library.remove, and switch to it (theme.set / layout.set). */
  can: {
    toggle: boolean;
    reload: boolean;
    reveal: boolean;
    remove: boolean;
    use: boolean;
  };
  adds: LibraryAdd[];
  /** Extensions: what it may do. */
  permissions: Permission[];
  /** Extensions: permissions asked for since the install and not allowed yet (see extensions.grant). */
  pendingPermissions?: Permission[];
  /** Extensions: the permissions it has called on at least once since it was installed. One that never shows up here is one it asks for and has not needed so far. Kept across restarts; a permission the manifest stops asking for is dropped. */
  usedPermissions?: Permission[];
  /** Extensions: calls refused with 1009 because the permission was not allowed, counted by permission and method since the extension was last allowed something or the app started. At most 24 different ones are kept. */
  refusedCalls?: RefusedCall[];
  /** Devices it works with: an extension's, from its manifest, and the same list on the track types and kinds it registered. */
  hardware: string[];
  /** Extensions: how to use it, from its manifest. */
  usage?: string;
  /** Extensions: the last thing it printed since it last started, else the host's latest line about it. */
  lastLine?: ExtensionLogLine | null;
}

/** A marker's id, such as m1. */
export type MarkerId = string;

/** A named place on the timeline, in seconds from the start (the same on every clock). It can have an end marker that closes its section; without one, its section runs to the next marker. */
export interface Marker {
  id: MarkerId;
  name: string;
  seconds: number;
  /** Index into the theme's clock colours; null for the default. */
  colour: number | null;
  /** Its end marker, in seconds: its section and cue end here instead of at the next marker. Null for none (a classic marker that runs to the next one). */
  end: number | null;
}

export interface MarkerList {
  markers: Marker[];
}

/** How hard the audio callback is working. Loads are fractions of the time one block of audio lasts: 0.25 means a quarter of it, and above 1 the audio can't keep up. */
export interface Performance {
  sampleRate: number;
  /** Frames in the last audio callback. */
  blockSize: number;
  /** Whole callback, smoothed over about a tenth of a second. */
  load: number;
  /** The worst single callback since the last reset. */
  peakLoad: number;
  /** Callbacks since the last reset. */
  blocks: number;
  /** Callbacks that took longer than the audio they made: each one can be heard as a click. */
  lateBlocks: number;
  /** Dropouts the audio device reported since the last reset, -1 when it doesn't report them (or no device is open). */
  dropouts: number;
  /** Each track's own work (clips, instrument and inserts), heaviest first. */
  tracks: {
    track: TrackId;
    /** Smoothed. */
    load: number;
    /** Worst block since the last reset. */
    peakLoad: number;
  }[];
}

/** Present when the track is frozen or rendering. A frozen track plays a render of itself in place of its instrument and inserts, which stay loaded so unfreezing is instant. */
export interface TrackFreeze {
  /** The track plays its render. */
  frozen: boolean;
  /** Its clips or slots changed since it was frozen: freeze it again to hear them. */
  stale: boolean;
  /** Progress of a freeze or bounce being rendered, or null. */
  rendering: number | null;
}

/** A tempo from a quarter on. With ramp, the tempo moves in a straight line (per quarter) to the next change's tempo. */
export interface TempoChange {
  /** Quarter on the clock where this tempo starts. */
  at: number;
  bpm: number;
  ramp?: boolean;
}

/** A meter from the start of a bar on. */
export interface MeterChange {
  /** Bar where this meter starts, counted from 1. */
  bar: number;
  numerator: number;
  denominator: 1 | 2 | 4 | 8 | 16 | 32;
}

/** A sample file's absolute path on the computer running Signalbox. */
export type SamplePath = string;

/** A loop repeats in time with a tempo; a one-shot is a single sound (a hit, a note, an effect). */
export type SampleType = "loop" | "one-shot";

/** A sample in the library: what analysis found, with the user's corrections, tags and favorites applied. */
export interface Sample {
  path: SamplePath;
  /** File name without the extension. */
  name: string;
  /** wav, aiff, flac, ogg or mp3. */
  format: string;
  /** The library folder it was found under; empty for a file tagged from elsewhere. */
  root: string;
  /** Folders between the library folder and the file, separated by /. */
  folder: string;
  seconds: number;
  sampleRate: number;
  channels: number;
  /** Tempo, null when it has none (most one-shots). */
  bpm: number | null;
  /** Where the tempo came from: the file or folder name, listening to it, or the user. */
  bpmFrom: "name" | "audio" | "user" | "";
  /** Musical key such as C, F#m (sharps, m for minor); null when unknown. */
  key: string | null;
  keyFrom: "name" | "audio" | "user" | "";
  type: SampleType;
  /** kick, snare, clap, hihat, cymbal, tom, percussion, drums, bass, vocal, fx, pad, guitar, keys, strings, brass, synth, or empty. */
  category: string;
  /** Highest sample, 1 = full scale. */
  peak: number;
  /** RMS of the loudest 400 ms, 1 = full scale. */
  loudness: number;
  /** The waveform's outline: 96 peaks from start to end, 255 = full scale. */
  overview: number[];
  favorite: boolean;
  tags: string[];
  collections: string[];
  /** How often it was dragged into a project or loaded into a sampler. */
  uses: number;
  /** When it was last used, seconds since 1970; 0 = never. */
  lastUsed: number;
  /** Why it could not be read, or empty. */
  error: string;
  /** The sample pack it came in: the folder after one named packs, which is how Splice lays out its downloads. Empty when there is none. A pack is also listed in collections. */
  pack: string;
  /** True when the file is not on this computer yet: it is kept in a store an extension mirrors the library to. samples.fetch (or samples.preview) brings it down. */
  away: boolean;
  /** True between samples.fetch and the file's arrival. */
  fetching: boolean;
  /** For an away sample, who can fetch it: an extension's id. Empty otherwise. */
  provider: string;
  /** The file's size. */
  bytes: number;
}

export interface SampleScan {
  scanning: boolean;
  /** The library folder being scanned now. */
  folder: string;
  /** Files looked at in this scan. */
  seen: number;
  /** Of those, the new or changed ones that were analysed. */
  analysed: number;
  /** Samples in the library. */
  samples: number;
}

export interface SampleRoots {
  roots: {
    path: string;
    name: string;
    samples: number;
    /** False when the folder is gone (an unplugged drive). */
    exists: boolean;
  }[];
  scan: SampleScan;
}

export interface SamplePreview {
  playing: boolean;
  path: string;
  /** Where it is in the sample. */
  seconds: number;
  length: number;
  /** 1 = the sample's own tempo; tempo sync stretches it to the project's. */
  speed: number;
  loop: boolean;
  /** True when the sample asked for is away and is being fetched; it plays when it arrives. */
  fetching: boolean;
}

/** Where a track also sends its MIDI: its clip notes and controllers and the live input it monitors. */
export interface MidiOutput {
  /** The MIDI output's name, as the computer shows it (for example "IAC Driver Bus 1"). */
  device: string;
  /** 1-16 puts every message on that channel; 0 keeps each message's own. */
  channel: number;
}

export interface ExtensionLogLine {
  stream: "stdout" | "stderr" | "host";
  line: string;
  /** When the line arrived, in milliseconds since the Unix epoch. */
  atMs: number;
}

/** A rack: chains of devices side by side in one slot (slot kind "rack", its spec in the slot's code). An audio rack gives every chain the slot's input and adds their outputs; an instrument rack sends each note to the chains whose key and velocity zones take it. Everything playable is a parameter of the slot: macro1..macroN (0..1), select (chain selector 0..127), <chain>.vol (0..2), <chain>.pan, <chain>.on, <device>.on, <device>.<param id> and <modulator>.<setting>, so mixer.setParameter, automation and MIDI learn work on them. Modulators (LFO, random, steps, envelope, follower, signal) move macros by themselves on top of where the knobs sit. */
export interface Rack {
  type: "audio" | "instrument";
  /** Next free number for new chain (c), device (d) and modulator (m) ids. */
  nextId?: number;
  chains: {
    /** Like c1. Stays the same for the chain's life. */
    id: string;
    name?: string;
    /** Lowest and highest note this chain plays (instrument racks). Default [0, 127]. */
    keys?: number[];
    /** Velocities this chain plays (instrument racks). Default [1, 127]. */
    velocities?: number[];
    /** Chain selector values that turn this chain on. Default [0, 127]. */
    select?: number[];
    devices?: {
      /** Like d2. Stays the same for the device's life; devices keep running while ids stay. */
      id: string;
      /** What to load, as for slots.set: kind (builtin, faust, wasm, plugin), name, code, path, pluginId, sandbox, state. */
      spec: {
        kind: string;
      };
    }[];
  }[];
  macros: {
    name?: string;
    maps?: {
      device: string;
      param: string;
      /** The parameter's value at macro 0. */
      min?: number;
      /** The parameter's value at macro 1. */
      max?: number;
    }[];
  }[];
  /** Modulators that move macros by themselves. Each adds its output times amount to the macros it targets. Their settings are parameters <id>.<setting> (all: on, depth; lfo: shape, sync, rate, division, phase; random: sync, rate, division, smooth; steps: division, glide, s1..sN; envelope: attack, decay, sustain, release in ms; follower: attack, release, gain; signal: value, smooth). A signal modulator's value is a plain 0..1 input, so automation, signal lanes, MIDI learn, OSC and extensions can all drive macros through it. */
  modulators?: Array<{
    /** Like m1. Stays the same for the modulator's life. */
    id: string;
    /** lfo: a wave, free in Hz or locked to the track's own clock. random: sample and hold, smoothable. steps: a step sequencer on the clock. envelope: opens on the notes the rack hears. follower: follows the audio level. signal: a 0..1 input anything can set. */
    type: "lfo" | "random" | "steps" | "envelope" | "follower" | "signal";
    name?: string;
    /** Steps: how many (default 8). */
    steps?: number;
    targets?: {
      /** Which macro, 1 for macro1. */
      macro: number;
      /** How far it moves the macro: output times amount (default 0.5). */
      amount?: number;
    }[];
  }>;
  /** Devices that failed to load, by id, with why. Read only. */
  errors?: Record<string, unknown>;
  /** Read only: where each macro is now with its modulation (0..1), and each modulator's output (lfo and random -1..1, the others 0..1). */
  now?: {
    macros?: number[];
    modulators?: number[];
  };
}

export interface MidiEffectParam {
  /** Stable between loads of the same effect. */
  id: string;
  name: string;
  min: number;
  max: number;
  default: number;
  value: number;
  /** For list parameters (an arpeggiator's pattern): the names of values 0, 1, 2 ... */
  choices?: string[];
  /** What the number is in (ms, %, st ...), when the effect says. The value is already in this unit. */
  unit?: string;
  /** The value to put at the middle of a knob, when the effect asks for one. Left out when steps are even. */
  mid?: number;
}

/** One effect in a track's MIDI-effect chain, which changes notes on their way to the instrument (clips, live playing and the pattern alike). Index 0 is the first the notes meet. */
export interface MidiEffect {
  index: number;
  kind: SlotKind;
  name: string;
  /** The name of the effect now running, empty while loading. */
  loaded: string;
  loading: boolean;
  /** Why the last load failed (or why it is not a MIDI effect), or empty. The place stays and passes notes through. */
  error: string;
  /** Notes pass through untouched. */
  bypass: boolean;
  params: MidiEffectParam[];
  /** A plugin running in its own process. */
  sandbox?: boolean;
}

export interface MidiEffectList {
  effects: MidiEffect[];
}

/** Something that can go in a MIDI-effect chain: pass kind, name and path to midifx.add. */
export interface MidiEffectChoice {
  kind: "builtin" | "wasm";
  /** For builtin, the name midifx.add takes; for wasm, the module's name. */
  name: string;
  title: string;
  description: string;
  source: "built-in" | "user" | "extension";
  /** The module file (wasm), else empty. */
  path: string;
  /** The extension it came with, or empty. */
  from: string;
}

export interface TrackKindSlotFx {
  /** builtin, wasm or plugin, as midifx.add. */
  kind: string;
  name?: string;
  /** A file; relative paths are inside the kind's folder. */
  path?: string;
  code?: string;
  pluginId?: string;
}

/** How a strip uses its automation. off: lanes are kept but ignored. read: lanes play; moving an automated control by hand overrides its lane until mixer.reenableAutomation. touch: while playing, a control moved by hand records over its lane until let go (mixer.touchControl, or half a second without a change), then glides back. latch: like touch but keeps recording the last value until stop. write: records every automated control from play to stop, then switches to latch. Show-safe never records. */
export type AutomationMode = "off" | "read" | "touch" | "latch" | "write";

/** A cue's id, such as "q1". */
export type CueId = string;

/** What happens when a cue's end is reached: next plays the next cue in the list (straight on when it starts there, otherwise a jump on the exact sample); stop stops, ready at the next cue; wait stops, then plays the next cue after the cue's wait; loop plays the cue again until Go or a jump (a vamp), or with loopFrom and loopTo only those bars of it. */
export type CueFollow = "next" | "stop" | "wait" | "loop";

/** A cue in the cue list: it plays from its marker to its end, then does its follow action. The list's order is the play order. Markers and cues are one thing: every marker has at least one cue (markers.add adds it, in time order), and more cues for one marker play its section again. */
export interface Cue {
  id: CueId;
  marker: MarkerId;
  /** The marker it ends at; null for the next marker in time. */
  end: string | null;
  /** Its own name; null to use the marker's. */
  name: string | null;
  /** What to show: its own name, or else its marker's. */
  title: string;
  follow: CueFollow;
  /** Seconds to wait before playing the next cue, for follow wait. */
  wait: number;
  /** Skipped: it stays in the list, but Go and follow actions pass over it. */
  skip: boolean;
  /** For follow loop: the first bar to vamp, counted from 1 (the bar its marker is in) on the first clock; null loops the whole cue. */
  loopFrom: number | null;
  /** For follow loop: the last bar to vamp (included). The cue plays from its start to the end of this bar, then repeats loopFrom..loopTo until Go. */
  loopTo: number | null;
  /** Where it starts; null when its marker is gone. */
  startSeconds: number | null;
  /** Where it ends; null when nothing comes after it (it plays on). */
  endSeconds: number | null;
}

/** Where the playhead is in the cue list. */
export interface CueState {
  /** The cue playing, or ready to play when stopped; null outside every cue. */
  current: string | null;
  /** A cue waiting to be jumped to. */
  queued: string | null;
  /** When the queued jump happens: at the next bar or at the end of the current cue. */
  queuedWhen: "bar" | "end" | null;
  /** Seconds until a wait plays the next cue; null when not waiting. */
  waitLeft: number | null;
  playing: boolean;
  positionSeconds: number;
  /** The current cue's start. */
  startSeconds: number | null;
  /** The current cue's end; null when it has none. */
  endSeconds: number | null;
}

export interface CueList {
  cues: Cue[];
  state: CueState;
}

/** Launch quantize: while playing, a locate (a click in the ruler), Stop and a cue jump "now" wait for the next line of this grid on the first clock (a quarter note, a half note, or 1, 2, 4 or 8 bars), or for the end of the cue or loop pass playing if that comes first. A locate's target is pulled back to the start of its grid step so playback stays in time. A second Stop while one waits stops at once; starting from stopped is never delayed. */
export type LaunchQuantize = "none" | "1/4" | "1/2" | "1bar" | "2bars" | "4bars" | "8bars";

/** One pad of a drum rack. Pads are laid out 4 by 4 in banks of 16, like a hardware drum machine: pad 0 bottom-left, 3 bottom-right, 12 top-left. The sound values (tune ... start) are the slot's parameters p<N>.<name>, N = index + 1, so they automate and MIDI-learn like any parameter. */
export interface DrumPad {
  /** The pad's number from 0: 16 to a bank, bank A first. */
  index: number;
  /** Its bank, 0 for A. */
  bank: number;
  /** Its row in the 4 by 4 grid, 0 at the bottom (as on hardware pads). */
  row: number;
  /** Its column, 0 on the left. */
  column: number;
  /** What to show on it: its name, or the voice's or file's. */
  label: string;
  /** The colour to show: its colour, or one that suits the voice. */
  shade: string;
  /** The MIDI note that plays the pad. */
  note: number;
  /** Its name; empty shows the voice's or file's name. */
  name?: string;
  /** #rrggbb; empty picks the voice's colour. */
  colour?: string;
  /** What the pad plays. */
  source: "empty" | "synth" | "sample";
  /** Synth pads: the drum voice (see drums.catalog). */
  model?: string;
  /** Synth pads: the voice's flavour, modeled on classic machines. analog: deep, boomy early-80s analog; punch: harder, brighter late-80s analog; tight: a small snappy analog box; digital: early sampled drums with an 8-bit edge; vintage: a 1970s preset rhythm box. */
  character?: "analog" | "punch" | "tight" | "digital" | "vintage";
  /** Sample pads: a WAV file on this computer. */
  path?: string;
  /** Choke group: pads in the same group (1-16) cut each other off, like open and closed hats. 0 for none. */
  choke?: number;
  /** oneshot rings out; gate stops at note off (samples). */
  mode?: "oneshot" | "gate";
  /** A muted pad does not play. */
  mute?: boolean;
  /** Semitones up or down. For noisy drums it moves the filters. */
  tune?: number;
  /** How long it rings. Synth voices: 0.5 is the voice's own length, 0 very short, 1 about four times longer. Samples: 1 plays to the end, lower fades out sooner. */
  decay?: number;
  /** Dark (0) to bright (1). Samples: a low-pass below 0.5, a high-pass above. */
  tone?: number;
  /** The attack: a kick's click, a snare's crack. Samples: above 0.5 a louder transient, below a softer attack. */
  snap?: number;
  /** Noise mixed into the sound (snares: more snares, less drum). */
  noise?: number;
  /** Saturation, from clean to crunchy. */
  drive?: number;
  /** -1 left, 0 centre, 1 right. */
  pan?: number;
  /** Level in dB. */
  level?: number;
  /** How much how hard a pad is hit counts: 0 always full, 1 fully by velocity. */
  velocity?: number;
  /** Samples: where playing starts, as a fraction of the file. */
  start?: number;
  /** Why its sample does not play, or which of its effects did not load and why; empty when fine. */
  error?: string;
  /** The pad's state for a light on a pad controller: empty (off), ready (dim in its colour), playing (bright), muted, error. */
  light: "empty" | "ready" | "playing" | "muted" | "error";
  /** Counts every hit since the rack loaded: a change means it was hit. */
  hits: number;
  /** Sounds of this pad ringing now. */
  playing: number;
  /** Effects only this pad's sound goes through, in order, before it joins the other pads. Left out when it has none. The parameters of effect K (from 1) on pad N (from 1) are the slot's parameters "pN.fxK.<id>": read them with mixer.parameters, set them with mixer.setParameter. */
  effects?: PadEffect[];
}

/** A drum rack: the instrument of drum machine and drum rack tracks (slot kind drums). Its kit is saved with the project; files of it (format signalbox-drums) are presets. */
export interface DrumKit {
  track: TrackId;
  slot: number;
  name: string;
  /** Banks of 16 pads. */
  banks: number;
  /** The rack's volume in dB. */
  volume: number;
  pads: DrumPad[];
}

/** Pad settings to change; leave out what stays. */
export interface DrumPadChange {
  /** The MIDI note that plays the pad. */
  note?: number;
  /** Its name; empty shows the voice's or file's name. */
  name?: string;
  /** #rrggbb; empty picks the voice's colour. */
  colour?: string;
  /** What the pad plays. */
  source?: "empty" | "synth" | "sample";
  /** Synth pads: the drum voice (see drums.catalog). */
  model?: string;
  /** Synth pads: the voice's flavour, modeled on classic machines. analog: deep, boomy early-80s analog; punch: harder, brighter late-80s analog; tight: a small snappy analog box; digital: early sampled drums with an 8-bit edge; vintage: a 1970s preset rhythm box. */
  character?: "analog" | "punch" | "tight" | "digital" | "vintage";
  /** Sample pads: a WAV file on this computer. */
  path?: string;
  /** Choke group: pads in the same group (1-16) cut each other off, like open and closed hats. 0 for none. */
  choke?: number;
  /** oneshot rings out; gate stops at note off (samples). */
  mode?: "oneshot" | "gate";
  /** A muted pad does not play. */
  mute?: boolean;
  /** Semitones up or down. For noisy drums it moves the filters. */
  tune?: number;
  /** How long it rings. Synth voices: 0.5 is the voice's own length, 0 very short, 1 about four times longer. Samples: 1 plays to the end, lower fades out sooner. */
  decay?: number;
  /** Dark (0) to bright (1). Samples: a low-pass below 0.5, a high-pass above. */
  tone?: number;
  /** The attack: a kick's click, a snare's crack. Samples: above 0.5 a louder transient, below a softer attack. */
  snap?: number;
  /** Noise mixed into the sound (snares: more snares, less drum). */
  noise?: number;
  /** Saturation, from clean to crunchy. */
  drive?: number;
  /** -1 left, 0 centre, 1 right. */
  pan?: number;
  /** Level in dB. */
  level?: number;
  /** How much how hard a pad is hit counts: 0 always full, 1 fully by velocity. */
  velocity?: number;
  /** Samples: where playing starts, as a fraction of the file. */
  start?: number;
  /** The pad's own effects, in order; this list replaces the one it has ([] takes them all away). An effect that stays in the list is kept loaded with its values. See docs/DRUMS.md. */
  effects?: PadEffect[];
}

export interface DrumPadLight {
  /** The pad's number from 0: 16 to a bank, bank A first. */
  index: number;
  /** The pad's state for a light on a pad controller: empty (off), ready (dim in its colour), playing (bright), muted, error. */
  light: "empty" | "ready" | "playing" | "muted" | "error";
  /** Counts every hit since the rack loaded: a change means it was hit. */
  hits: number;
  /** Sounds of this pad ringing now. */
  playing: number;
  /** The colour to show: its colour, or one that suits the voice. */
  shade: string;
}

/** EBU R128 loudness, true peak and stereo image of the mix outputs or of a sum group. LUFS and dB values are -144 until there is a measurement. */
export interface LoudnessMeter {
  /** Loudness over the last 400 ms, LUFS. */
  momentary: number;
  /** Loudness over the last 3 s, LUFS. */
  shortTerm: number;
  /** Gated loudness since the reset (BS.1770-4), LUFS. */
  integrated: number;
  /** Highest momentary loudness since the reset, LUFS. */
  maxMomentary: number;
  /** Highest short-term loudness since the reset, LUFS. */
  maxShortTerm: number;
  /** Loudness range (LRA, EBU Tech 3342) since the reset, LU. */
  range: number;
  /** Highest sample peak since the reset, dBFS. */
  maxPeak: number;
  /** True peak now, held and falling about 20 dB a second, dBTP. */
  truePeak: number;
  /** Highest true peak since the reset (4x oversampled below 96 kHz), dBTP. */
  maxTruePeak: number;
  /** Phase correlation over 400 ms: 1 the same on both sides, 0 unrelated, -1 opposite (0 when silent). */
  correlation: number;
  /** Share of the energy that is side rather than mid: 0 mono, 0.5 unrelated sides, 1 opposite phase. */
  width: number;
  /** Left level minus right level over 400 ms, dB. */
  balance: number;
}

/** A warp marker: pins a moment of an audio file to a content quarter of a tempo-following clip. */
export interface WarpMarker {
  /** Content quarter the moment plays at (quarter 0 of the content is the clip's start when its offset is 0). */
  quarter: number;
  /** The moment, in seconds into the audio file. */
  time: number;
}

/** The undo history: the name of each step ("Move clip", "Quantize" ...). Up to 200 steps are kept. */
export interface History {
  /** The steps that can be undone, oldest first. The last one is what project.undo takes back. */
  undo: string[];
  /** What was undone, the next step to redo first. */
  redo: string[];
  /** After project.undo or project.redo: how many steps were done. */
  done?: number;
}

/** A project template: a project to start a new one from. */
export interface Template {
  /** What project.new takes. */
  id: string;
  name: string;
  /** One line on what it holds. Built-in templates have one. */
  description?: string;
  /** True for the ones that come with Signalbox; false for the person's own, which are project folders in the templates folder. */
  builtin: boolean;
}

export interface ModulatorRoute {
  /** What it moves: "gain", "pan", "send:N" (N 0 to 3, tracks only), "param:SLOT:ID" (a parameter of the device in a slot, as in mixer.parameters) or "intensity:GROUP" (the intensity of a group of lights or other signal tracks, from a modulator on any track or sum group: sound-reactive lights). */
  target: string;
  /** How far, -1 to 1. Gain and sends are scaled by 1 + output x amount; pan is shifted by output x amount; a parameter is shifted by output x amount x its range. */
  amount: number;
}

/** A modulator on a track or group: a slow signal that moves controls by itself, on top of where each control sits or its automation. */
export interface Modulator {
  /** "m1", "m2", ...; never reused on the strip. Leave it out of mixer.setModulators for a new modulator. */
  id: string;
  /** lfo: a repeating shape. random: a new value every cycle. steps: a step sequencer on the strip's clock. envelope: attack, decay, sustain, release from the track's notes. follower: the level of a track or group. signal: a 0 to 1 input, set by hand or following a signal track's curve lane. */
  type: "lfo" | "random" | "steps" | "envelope" | "follower" | "signal";
  /** Shown in place of the type and number. */
  name?: string;
  /** steps: how many. */
  steps?: number;
  /** Settings that differ from their defaults, by id; mixer.modulatorTypes lists each type's settings with ranges and defaults. Every type has on (0 or 1) and depth (0 to 1). */
  settings: Record<string, unknown>;
  /** follower: the id of the track or group it listens to ("" or left out: its own strip). signal: "TRACK:LANE", a curve lane of a signal track to follow (left out: the value setting). */
  source?: string;
  /** What it moves. One route per target. */
  routes: ModulatorRoute[];
  /** Its output now: lfo and random -1 to 1, the others 0 to 1. */
  now?: number;
}

export interface Modulators {
  strip: StripId;
  modulators: Modulator[];
  /** mixer.addModulator: the id of the new modulator. */
  id?: string;
}

export interface ModulatorType {
  type: string;
  name: string;
  settings: {
    id: string;
    name: string;
    min: number;
    max: number;
    default: number;
    /** For a setting that picks one of a few things: their names, for values 0, 1, 2... */
    choices?: string[];
    /** What the number is in (Hz, ms), when it has a unit. */
    unit?: string;
    /** The value to put at the middle of a knob, for a setting heard as ratios (a rate, a time). Left out when steps are even. */
    mid?: number;
  }[];
}

/** A scale Signalbox knows by name. */
export type ScaleId = "major" | "minor" | "dorian" | "phrygian" | "lydian" | "mixolydian" | "harmonicMinor" | "majorPentatonic" | "minorPentatonic" | "blues" | "wholeTone" | "chromatic" | "melodicMinor" | "locrian";

export interface ClockKey {
  /** The root note: 0 is C, 11 is B. */
  root: number;
  scale: ScaleId;
  /** The key as people say it, for example "D Minor". */
  name: string;
}

/** A chord by name. `none` is a stretch with no chord. */
export type ChordType = "maj" | "min" | "dim" | "aug" | "sus2" | "sus4" | "6" | "m6" | "7" | "maj7" | "m7" | "m7b5" | "dim7" | "9" | "maj9" | "m9" | "add9" | "7sus4" | "11" | "m11" | "13" | "69" | "7b9" | "7#9" | "7#11" | "7b13" | "7b5" | "7#5" | "none";

export interface ChordChange {
  /** Where the chord starts, in quarters from the clock's start. It lasts until the next one. */
  at: number;
  /** The root note: 0 is C, 11 is B. */
  root: number;
  type: ChordType;
  /** The chord as written on a chart, for example "F#m7" or "C/E". Given in results; ignored in requests. */
  name?: string;
  /** For a slash chord, the note under the chord when it is not the root: 0 is C, 11 is B ("C/E" has 4). It counts as a chord tone. Left out, or -1, for none. */
  bass?: number;
}

export interface NoteExpressionPoint {
  /** Quarters from the note's start. */
  at: number;
  /** `bend` is the note's pitch bend, `pressure` how hard it is pressed, `timbre` its brightness (MIDI CC 74). */
  type: "bend" | "pressure" | "timbre";
  /** Bend: semitones, -48 to 48. Pressure: 0 to 1. Timbre: 0 to 1, 0.5 in the middle. */
  value: number;
}

export interface ClipPattern {
  /** The pattern as written, in mini-notation (see docs/PATTERNS.md). */
  text: string;
  /** Quarters one cycle of the pattern lasts. */
  cycle: number;
}

/** A value a device shows: a meter or a position. */
export interface Readout {
  slot: number;
  /** Stable between loads of the same device, for example "gain reduction". */
  id: string;
  name: string;
  min: number;
  max: number;
  /** What it reads now. */
  value: number;
  /** "dB", "s" and so on; left out when the value has no unit. */
  unit?: string;
  /** For a readout that says one of a list of things (the Tuner's note): the text for the value now, such as "A4", or "-" for none. Left out for plain numbers. */
  text?: string;
}

/** A method an extension called without the permission it needs. */
export interface RefusedCall {
  permission: Permission;
  /** The API method it called. */
  method: string;
  /** How many times. */
  calls: number;
}

/** A change of key along a clock: from `at` on, this key holds until the next change. */
export interface KeyChange {
  /** Where it takes over, in quarters from the clock's start. */
  at: number;
  /** The root note: 0 is C up to 11 for B. Left out when there is no key from here. */
  root?: number;
  scale?: ScaleId;
  /** The key as people say it, such as "D Major". In results only. */
  name?: string;
}

/** The tuning notes on a clock play in. */
export interface ClockTuning {
  /** The preset's id, when the tuning is one of clocks.tunings. */
  id?: string;
  /** The preset's name, a Scala file's description, or the name given with the cents. */
  name: string;
  /** The key that keeps its usual pitch. */
  root: number;
  /** The steps of one period above the root; the last is the period. Empty when only concert pitch is changed. */
  cents: number[];
  /** Concert pitch: what the A above middle C sounds at, in Hz (440 unless changed). */
  a4: number;
  /** The keyboard map, when the tuning has one: the note of the scale each key of a round plays, from the root, with -1 for a silent key. */
  keys?: number[];
  /** How many notes of the scale higher each round of `keys` starts. Present with `keys`. */
  keysOctave?: number;
  /** The lowest key that plays. Present with `lastKey` when the tuning leaves keys at either end silent. */
  firstKey?: number;
  /** The highest key that plays. */
  lastKey?: number;
}

/** An audio effect on one drum pad: what slots.set would load into an insert slot. */
export interface PadEffect {
  /** As for slots.set. Only audio effects go on a pad. */
  kind: "builtin" | "faust" | "plugin" | "wasm" | "clap" | "rack";
  /** Built-in name, or a display name for Faust code or a WebAssembly module. */
  name?: string;
  /** Faust source code, a WebAssembly module in base64, or a rack's JSON. */
  code?: string;
  /** A .dsp, .wasm or .clap file. Only from programs on this computer. */
  path?: string;
  /** The plugin's identifier, for kind plugin or clap. */
  pluginId?: string;
  /** For plugins: run it in its own process. */
  sandbox?: boolean;
}

/** A named set of parameter values for a sound module. */
export interface Preset {
  /** The preset's name, as shown in menus. */
  name: string;
  /** "module": it came with the module (the NAME.presets.json file beside it). "user": someone saved it on this computer. */
  source: "module" | "user";
  /** Only from mixer.presets, and only when true: the slot's parameters are where this preset puts them, so this is the preset the sound is on. Turning any knob clears it. */
  current?: boolean;
}

/** A sample kept somewhere else, with what is known about it, so it can be listed and searched before its file is on this computer. */
export interface RemoteSample {
  path: SamplePath;
  bytes?: number;
  seconds?: number;
  sampleRate?: number;
  channels?: number;
  bpm?: number | null;
  key?: string | null;
  type?: SampleType;
  category?: string;
  peak?: number;
  loudness?: number;
  /** The waveform, as samples.get returns it. */
  overview?: number[];
}

/** Where a listen for levels stands (`tracks.levelByListening`). */
export interface ListenStatus {
  running: boolean;
  /** The last listen ended, with levels or an error. */
  finished: boolean;
  progress: number;
  /** Empty unless the listen ended without a balance. */
  error: string;
  /** Filled when finished: every track that was heard, in track order. */
  tracks: Array<{
    id: TrackId;
    role: "drums" | "bass" | "lead" | "support";
    /** How loud the track is before its fader while it plays, in dB (RMS). */
    loudness: number;
    /** Where its fader was put, after any `trim`. */
    gain: number;
    /** Whether that moved the fader. */
    changed: boolean;
  }>;
  /** How far every fader came down, in dB, so that the parts together stay under -1 dB at their loudest moment. 0 when there was room already. */
  trim?: number;
  /** The mix's loudest moment at the new faders, in dB, estimated from each track's peaks block by block (sounds that do not move together add by the root of the sum of their squares). -144 until a listen has measured something. */
  peak?: number;
}

// ---------------------------------------------------------------- methods

/** Parameters of session.hello. */
export interface SessionHelloParams {
  /** A short name for your program, shown in Signalbox's log. */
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

/** Parameters of transport.record. */
export interface TransportRecordParams {
  /** True to record into every armed track, false to stop recording and keep playing. */
  on: boolean;
}

/** Result of transport.record. */
export type TransportRecordResult = TransportState;

/** Parameters of transport.locate. */
export interface TransportLocateParams {
  /** Where to go, in seconds from the start of the timeline. */
  seconds: number;
}

/** Result of transport.locate. */
export type TransportLocateResult = TransportState;

/** Parameters of transport.setLoop. */
export interface TransportSetLoopParams {
  /** True to loop. */
  enabled: boolean;
  /** Loop start in seconds. Defaults to the current loop start. */
  startSeconds?: number;
  /** Loop end in seconds; must be after the start. Defaults to the current loop end. */
  endSeconds?: number;
}

/** Result of transport.setLoop. */
export type TransportSetLoopResult = TransportState;

/** Parameters of transport.setPunch. */
export interface TransportSetPunchParams {
  /** True to punch. */
  enabled: boolean;
  /** Where recording starts, in seconds. Defaults to the current punch-in point. */
  inSeconds?: number;
  /** Where recording ends, in seconds; must be after inSeconds. Defaults to the current punch-out point. */
  outSeconds?: number;
}

/** Result of transport.setPunch. */
export type TransportSetPunchResult = TransportState;

/** Parameters of transport.setCountIn. */
export interface TransportSetCountInParams {
  /** Bars to count, 0 to 8; 0 turns the count-in off. */
  bars: number;
}

/** Result of transport.setCountIn. */
export type TransportSetCountInResult = TransportState;

/** Parameters of transport.setMetronome. */
export interface TransportSetMetronomeParams {
  /** True to click. */
  on: boolean;
  /** The left output of the pair to click on: 1, 3, 5 and so on. */
  output?: number;
  /** The click's level in dB, -60 to 12. 0 is the usual level. */
  levelDb?: number;
  /** The clock the metronome follows. */
  clock?: ClockId;
}

/** Result of transport.setMetronome. */
export type TransportSetMetronomeResult = TransportState;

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

/** Parameters of clocks.add. */
export interface ClocksAddParams {
  /** Starting tempo. Default 120. */
  bpm?: Bpm;
  /** Beats per bar. Default 4. */
  numerator?: number;
  /** Beat unit. Default 4. */
  denominator?: 1 | 2 | 4 | 8 | 16 | 32;
  /** The id you want. If it is taken or left out, Signalbox picks one. */
  id?: ClockId;
}

/** Result of clocks.add. */
export type ClocksAddResult = ClockState;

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

/** Parameters of clocks.setKey. */
export interface ClocksSetKeyParams {
  /** The clock's id. */
  clock: ClockId;
  /** The root note: 0 is C, 1 is C sharp, up to 11 for B. Ignored when the key is cleared. */
  root?: number;
  /** The scale. Without it the clock has no key. */
  scale?: ScaleId;
}

/** Result of clocks.setKey. */
export type ClocksSetKeyResult = ClockState;

/** Parameters of clocks.keyChords. */
export interface ClocksKeyChordsParams {
  /** The clock's id. */
  clock: ClockId;
  /** The quarter of the clock whose key is meant, for a clock with key changes. Default 0. */
  at?: number;
  /** Four-note chords in place of triads. Default false. */
  sevenths?: boolean;
}

/** Result of clocks.keyChords. */
export type ClocksKeyChordsResult = {
  clock: ClockId;
  key: {
    root: number;
    scale: string;
  };
  chords: {
    /** The step of the scale the chord stands on, from 1. */
    step: number;
    /** 0 is C. */
    root: number;
    /** A chord type id, as in `clocks.setChords`. */
    type: string;
    /** As written on a chart. */
    name: string;
  }[];
};

/** Parameters of clocks.progressions. */
export interface ClocksProgressionsParams {
  /** The clock's id. */
  clock: ClockId;
  /** The quarter of the clock whose key is meant, for a clock with key changes. Default 0. */
  at?: number;
}

/** Result of clocks.progressions. */
export type ClocksProgressionsResult = {
  clock: ClockId;
  key: {
    root: number;
    scale: string;
  };
  progressions: {
    /** Its name, or empty for one known by its chords. */
    name: string;
    /** The steps of the scale, one a bar. */
    steps: number[];
    /** The chords in this key, as `clocks.writeChords` reads them. */
    text: string;
    bars: number;
  }[];
};

/** Parameters of clocks.chordNumerals. */
export interface ClocksChordNumeralsParams {
  /** The clock's id. */
  clock: ClockId;
}

/** Result of clocks.chordNumerals. */
export type ClocksChordNumeralsResult = {
  clock: ClockId;
  chords: Array<{
    /** The quarter of the clock the chord starts at. */
    at: number;
    name: string;
    numeral: string | null;
    inKey: boolean | null;
    key: {
      root: number;
      scale: string;
    } | null;
  }>;
  text: string;
};

/** Parameters of clocks.chordChart. */
export interface ClocksChordChartParams {
  /** The clock's id. */
  clock: ClockId;
  /** Write each chord by its place in the key instead of by name. Default false. */
  numerals?: boolean;
}

/** Result of clocks.chordChart. */
export type ClocksChordChartResult = {
  clock: ClockId;
  /** The chart, a line of text per row. */
  text: string;
};

/** Parameters of clocks.writeChart. */
export interface ClocksWriteChartParams {
  /** The clock's id. */
  clock: ClockId;
  /** The chart, a row or a section name per line. */
  text: string;
  /** The quarter of the clock where the first bar starts. Default 0. */
  at?: number;
}

/** Result of clocks.writeChart. */
export type ClocksWriteChartResult = {
  clock: ClockState;
  /** The markers made for the named sections, in order. Empty when the chart names none. */
  markers: Marker[];
  /** The quarter of the clock where the chart ends. */
  end: number;
};

/** Parameters of clocks.setTuning. */
export interface ClocksSetTuningParams {
  /** The clock's id. */
  clock: ClockId;
  /** The id of a tuning from clocks.tunings, such as just, meantone, 19equal or bohlen-pierce. */
  preset?: string;
  /** The steps of one period above the root, in cents, rising; the last is the period. [100, 200, ... 1200] is twelve equal steps. */
  cents?: number[];
  /** The text of a Scala scale file (.scl). */
  scala?: string;
  /** The key that keeps its usual pitch; the tuning is laid out from it in both directions. 60 is middle C, 69 is the A at 440 Hz. */
  root?: number;
  /** Concert pitch: what the A above middle C sounds at, in Hz. Every key moves with it. */
  a4?: number;
  /** The text of a Scala keyboard mapping (.kbm), to go with the scale: the key it starts on becomes `root`, its reference key and frequency set `a4`, its first and last key become `firstKey` and `lastKey`, and a map that skips or reorders keys becomes `keys` and `keysOctave`. */
  kbm?: string;
  /** A keyboard map: for each key of a round starting at `root`, the note of the scale it plays (0 is the root's own note), or -1 for a key that stays silent. After the last entry the map starts again `keysOctave` notes higher. Not together with `kbm`. */
  keys?: number[];
  /** How many notes of the scale higher each round of `keys` starts. Left out, one period of the scale (12 without a scale). */
  keysOctave?: number;
  /** The lowest key that plays; the keys below it stay silent. */
  firstKey?: number;
  /** The highest key that plays; the keys above it stay silent. */
  lastKey?: number;
  /** A name to show for `cents`. A preset is shown by its own name and a Scala file by its description. */
  name?: string;
}

/** Result of clocks.setTuning. */
export type ClocksSetTuningResult = ClockState;

/** Result of clocks.tunings. */
export type ClocksTuningsResult = {
  tunings: {
    id: string;
    name: string;
    cents: number[];
  }[];
};

/** Parameters of clocks.setKeyChanges. */
export interface ClocksSetKeyChangesParams {
  /** The clock's id. */
  clock: ClockId;
  /** The key changes, in any order. */
  changes: KeyChange[];
}

/** Result of clocks.setKeyChanges. */
export type ClocksSetKeyChangesResult = ClockState;

/** Parameters of clocks.setChords. */
export interface ClocksSetChordsParams {
  /** The clock's id. */
  clock: ClockId;
  /** Every chord along the clock. */
  chords: ChordChange[];
}

/** Result of clocks.setChords. */
export type ClocksSetChordsResult = ClockState;

/** Parameters of clocks.colourChords. */
export interface ClocksColourChordsParams {
  /** The clock's id. */
  clock: ClockId;
  /** `triads`, `sevenths` (the default) or `ninths`. */
  colour?: "triads" | "sevenths" | "ninths";
  /** The quarter the change starts at. Default 0. */
  from?: number;
  /** The quarter it stops before. Default: the end. */
  to?: number;
}

/** Result of clocks.colourChords. */
export type ClocksColourChordsResult = ClockState;

/** Parameters of clocks.stepBass. */
export interface ClocksStepBassParams {
  /** The clock's id. */
  clock: ClockId;
  /** True to take the bass notes away instead. Default false. */
  roots?: boolean;
  /** The quarter the change starts at. Default 0. */
  from?: number;
  /** The quarter it stops before. Default: the end. */
  to?: number;
}

/** Result of clocks.stepBass. */
export type ClocksStepBassResult = ClockState;

/** Parameters of clocks.fitParts. */
export interface ClocksFitPartsParams {
  /** The clock whose chords and tracks are meant. */
  clock: ClockId;
  /** Only clips that overlap the stretch from here, in quarters of the clock. Default: every clip. */
  from?: number;
  /** The end of that stretch. */
  to?: number;
}

/** Result of clocks.fitParts. */
export type ClocksFitPartsResult = {
  clock: ClockId;
  /** How many clips had notes moved. */
  clips: number;
  /** How many notes moved. */
  notes: number;
};

/** Parameters of clocks.paceChords. */
export interface ClocksPaceChordsParams {
  /** The clock's id. */
  clock: ClockId;
  /** The quarter the chords are spread from. Default 0. */
  from?: number;
  /** How many times as long each chord lasts. */
  factor: number;
}

/** Result of clocks.paceChords. */
export type ClocksPaceChordsResult = ClockState;

/** Parameters of clocks.pushChords. */
export interface ClocksPushChordsParams {
  /** The clock's id. */
  clock: ClockId;
  /** Chords after this quarter move. Default: every chord but one at the very start. */
  from?: number;
  /** Chords before this quarter move. Default: to the end. */
  to?: number;
  /** How early. Default `eighth`. */
  by?: "eighth" | "sixteenth" | "none";
}

/** Result of clocks.pushChords. */
export type ClocksPushChordsResult = ClockState;

/** Parameters of clocks.repeatChords. */
export interface ClocksRepeatChordsParams {
  /** The clock's id. */
  clock: ClockId;
  /** Where the stretch to repeat starts, in quarters. */
  from: number;
  /** Where it ends and the copies start. */
  to: number;
  /** Where the copies stop. */
  until: number;
}

/** Result of clocks.repeatChords. */
export type ClocksRepeatChordsResult = ClockState;

/** Parameters of clocks.writeChords. */
export interface ClocksWriteChordsParams {
  /** The clock's id. */
  clock: ClockId;
  /** The chords, for example `Dm7 G7 | Cmaj7`, or in a key `ii7 V7 | Imaj7`. */
  text: string;
  /** The quarter of the clock where the first bar starts. Default 0. */
  at?: number;
}

/** Result of clocks.writeChords. */
export type ClocksWriteChordsResult = ClockState;

/** Parameters of clocks.chordsFromClip. */
export interface ClocksChordsFromClipParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
}

/** Result of clocks.chordsFromClip. */
export type ClocksChordsFromClipResult = ClockState;

/** Parameters of clocks.chordsFromParts. */
export interface ClocksChordsFromPartsParams {
  /** The clock's id. */
  clock: ClockId;
}

/** Result of clocks.chordsFromParts. */
export type ClocksChordsFromPartsResult = ClockState;

/** Parameters of clocks.keyFromParts. */
export interface ClocksKeyFromPartsParams {
  /** The clock's id. */
  clock: ClockId;
}

/** Result of clocks.keyFromParts. */
export type ClocksKeyFromPartsResult = ClockState;

/** Parameters of clocks.keyFromChords. */
export interface ClocksKeyFromChordsParams {
  /** The clock's id. */
  clock: ClockId;
}

/** Result of clocks.keyFromChords. */
export type ClocksKeyFromChordsResult = ClockState;

/** Parameters of clocks.keyFromClip. */
export interface ClocksKeyFromClipParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
}

/** Result of clocks.keyFromClip. */
export type ClocksKeyFromClipResult = ClockState;

/** Parameters of clocks.tempoFromClip. */
export interface ClocksTempoFromClipParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** How many bars the clip is. Default 1. */
  bars?: number;
}

/** Result of clocks.tempoFromClip. */
export type ClocksTempoFromClipResult = ClockState;

/** Parameters of clocks.setTempoChanges. */
export interface ClocksSetTempoChangesParams {
  /** The clock's id. */
  clock: ClockId;
  /** Every tempo, the first at quarter 0. */
  tempos: TempoChange[];
}

/** Result of clocks.setTempoChanges. */
export type ClocksSetTempoChangesResult = ClockState;

/** Parameters of clocks.slowEnding. */
export interface ClocksSlowEndingParams {
  /** The clock's id. */
  clock: ClockId;
  /** How many bars the slowing takes, counted back from the end of the last clip. Default 2. */
  bars?: number;
  /** The tempo at the very end, as a percentage of the tempo where the slowing starts. Default 70. */
  to?: number;
}

/** Result of clocks.slowEnding. */
export type ClocksSlowEndingResult = ClockState;

/** Parameters of clocks.setMeterChanges. */
export interface ClocksSetMeterChangesParams {
  /** The clock's id. */
  clock: ClockId;
  /** Every meter, the first at bar 1. */
  meters: MeterChange[];
}

/** Result of clocks.setMeterChanges. */
export type ClocksSetMeterChangesResult = ClockState;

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
  tracks: TrackSummary[];
};

/** Parameters of tracks.get. */
export interface TracksGetParams {
  /** The track's id. */
  track: TrackId;
}

/** Result of tracks.get. */
export type TracksGetResult = Track;

/** Parameters of tracks.add. */
export interface TracksAddParams {
  /** The track kind: audio for recording and playing audio, midi for notes into an instrument, signal for lanes sent to a port, or any installed kind's id. An unknown kind is NotFound; a kind that is turned off is InvalidValue. */
  kind: TrackKind;
  /** A display name. Default "Audio N" or "MIDI N". */
  name?: string;
  /** The clock to follow. Default: the first clock. */
  clock?: ClockId;
  /** For kind signal: the track type to start from. */
  type?: string;
}

/** Result of tracks.add. */
export type TracksAddResult = Track;

/** Parameters of tracks.duplicate. */
export interface TracksDuplicateParams {
  /** The track to copy. */
  track: TrackId;
  /** False to copy the track without its clips. Default true. */
  clips?: boolean;
  /** Semitones to move every note of the copy by, to double a part an octave or another interval away. Needs the clips. */
  transpose?: number;
}

/** Result of tracks.duplicate. */
export type TracksDuplicateResult = Track;

/** Parameters of tracks.transpose. */
export interface TracksTransposeParams {
  /** The track whose notes to move. */
  track: TrackId;
  /** How far, up (positive) or down. 12 is an octave. */
  semitones: number;
}

/** Result of tracks.transpose. */
export type TracksTransposeResult = {
  /** How many clips moved (linked ones count once). */
  clips: number;
  track: Track;
};

/** Parameters of tracks.swapClips. */
export interface TracksSwapClipsParams {
  /** One of the two tracks. */
  track: TrackId;
  /** The other track. */
  with: TrackId;
}

/** Result of tracks.swapClips. */
export type TracksSwapClipsResult = {
  /** How many clips changed tracks. */
  clips: number;
  /** The two tracks as they are now, in the order given. */
  tracks: Track[];
};

/** Parameters of tracks.remove. */
export interface TracksRemoveParams {
  /** The track's id. */
  track: TrackId;
}

/** Result of tracks.remove. */
export type TracksRemoveResult = {
  removed: TrackId;
};

/** Result of tracks.removeEmpty. */
export type TracksRemoveEmptyResult = {
  /** The tracks that were removed. */
  removed: TrackId[];
};

/** Parameters of tracks.move. */
export interface TracksMoveParams {
  /** The track's id. */
  track: TrackId;
  /** The new position, from 0. */
  index: number;
}

/** Result of tracks.move. */
export type TracksMoveResult = {
  tracks: TrackSummary[];
};

/** Parameters of tracks.freeze. */
export interface TracksFreezeParams {
  /** The track's id. */
  track: TrackId;
  /** Seconds rendered past the end of the last clip, for reverb and release tails. Default 2. */
  tail?: number;
  /** Render this many seconds from the start instead (for a track without clips, such as a drone). */
  seconds?: number;
}

/** Result of tracks.freeze. */
export type TracksFreezeResult = {
  track: TrackId;
  rendering: true;
};

/** Parameters of tracks.bounce. */
export interface TracksBounceParams {
  /** The track's id. */
  track: TrackId;
  /** Seconds rendered past the end of the last clip, for reverb and release tails. Default 2. */
  tail?: number;
  /** Render this many seconds from the start instead (for a track without clips, such as a drone). */
  seconds?: number;
}

/** Result of tracks.bounce. */
export type TracksBounceResult = {
  track: TrackId;
  rendering: true;
};

/** Parameters of tracks.bounceRange. */
export interface TracksBounceRangeParams {
  /** The track's id. */
  track: TrackId;
  /** Range start in seconds from the start of the timeline. With `to`; leave both out to use the clips' extent. */
  from?: number;
  /** Range end in seconds. */
  to?: number;
  /** Only these clips play in the render and are muted, kept or deleted after it. Default: every clip. */
  clips?: ClipId[];
  /** Where the render goes: a new audio track (`new`) or this track (`same`). */
  target?: "new" | "same";
  /** What happens to the source inside the range. `keep` is refused with target `same`, which would play it twice. */
  source?: "mute" | "keep" | "delete";
  /** Seconds rendered past the range, for reverb and release tails. Default 0. */
  tail?: number;
}

/** Result of tracks.bounceRange. */
export type TracksBounceRangeResult = {
  track: TrackId;
  rendering: true;
};

/** Parameters of tracks.unfreeze. */
export interface TracksUnfreezeParams {
  /** The track's id. */
  track: TrackId;
}

/** Result of tracks.unfreeze. */
export type TracksUnfreezeResult = {
  track: TrackId;
  frozen: false;
};

/** Parameters of tracks.update. */
export interface TracksUpdateParams {
  /** The track's id. */
  track: TrackId;
  /** Display name. */
  name?: string;
  /** The clock to follow. */
  clock?: ClockId;
  /** Linear gain, 1 for unity. */
  gain?: number;
  /** -1 for left, 0 for centre, 1 for right. */
  pan?: number;
  /** True to silence the track. */
  muted?: boolean;
  /** True to solo the track. */
  solo?: boolean;
  /** True to record into this track when recording starts. */
  armed?: boolean;
  /** When to hear the track's input: off, auto (while armed) or on. */
  monitor?: MonitorMode;
  /** How the track plays audio clips that follow the tempo: stretch (pitch kept) or varispeed (pitch follows speed, like tape). */
  player?: ClipPlayer;
  /** Swing on the track's MIDI clips: every second step of swingGrid plays late. 0 is straight, 0.333 puts the late step on the triplet, 0.75 is the most. */
  swing?: number;
  /** The step swing works on, in quarters: 0.5 (eighths, the default) or 0.25 (sixteenths). */
  swingGrid?: 0.5 | 0.25;
  /** MPE: how many semitones a full pitch bend is on the channels of notes with their own expression (2 to 16). 48 is the MPE default; set it to what the instrument or controller uses. The track tells the instrument (RPN 0 on those channels) when it changes and when play starts. */
  mpeBendRange?: number;
  /** The track's own colour: 0 to 5, one of the theme's six, or -1 to go back to its kind's colour. Tints the track's bar and its clips. */
  colour?: number;
}

/** Result of tracks.update. */
export type TracksUpdateResult = Track;

/** Parameters of tracks.spreadPans. */
export interface TracksSpreadPansParams {
  /** The tracks to place. Default: every track. */
  tracks?: TrackId[];
  /** How far out the outermost tracks go: 1 is hard left and right. Default 0.6. */
  width?: number;
}

/** Result of tracks.spreadPans. */
export type TracksSpreadPansResult = {
  /** The tracks whose pan changed. */
  tracks: {
    id: TrackId;
    pan: number;
  }[];
};

/** Parameters of tracks.instrumentsByName. */
export interface TracksInstrumentsByNameParams {
  /** The tracks to look at. Default: every track. */
  tracks?: TrackId[];
  /** Also change tracks whose instrument is not the default one. */
  replace?: boolean;
  /** False only looks: the result lists what would be chosen and nothing changes. */
  apply?: boolean;
}

/** Result of tracks.instrumentsByName. */
export type TracksInstrumentsByNameResult = {
  /** The tracks that got an instrument. */
  tracks: {
    id: TrackId;
    /** The instrument's name. */
    instrument: string;
    /** The slot kind it was loaded as (`faust`, `wasm`, `drums`). */
    kind: string;
    /** The module's file; empty for the Drum Machine. */
    path: string;
  }[];
};

/** Parameters of tracks.effectsByName. */
export interface TracksEffectsByNameParams {
  /** The tracks to look at. Default: every track. */
  tracks?: TrackId[];
  /** False only looks: the result lists what would be chosen and nothing changes. */
  apply?: boolean;
}

/** Result of tracks.effectsByName. */
export type TracksEffectsByNameResult = {
  /** The tracks that got a chain. */
  tracks: {
    id: TrackId;
    /** The rack preset's name, as `racks.presets` lists it. */
    preset: string;
    /** The slot the rack went into. */
    slot: number;
  }[];
};

/** Parameters of tracks.roughLevels. */
export interface TracksRoughLevelsParams {
  /** The tracks to balance. Default: every track. */
  tracks?: TrackId[];
}

/** Result of tracks.roughLevels. */
export type TracksRoughLevelsResult = {
  /** The tracks whose gain changed. */
  tracks: Array<{
    id: TrackId;
    role: "drums" | "bass" | "lead" | "support";
    gain: number;
  }>;
};

/** Parameters of tracks.levelByListening. */
export interface TracksLevelByListeningParams {
  /** The tracks to balance against each other. Default: every track. */
  tracks?: TrackId[];
  /** Listen to this marker's section only (to its end marker, the next marker or the end of the song). The tracks with clips there are balanced as they sound in it. Default: the whole song. */
  marker?: MarkerId;
}

/** Result of tracks.levelByListening. */
export type TracksLevelByListeningResult = ListenStatus;

/** Result of tracks.listening. */
export type TracksListeningResult = ListenStatus;

/** Parameters of tracks.setInput. */
export interface TracksSetInputParams {
  /** The track's id. */
  track: TrackId;
  /** Audio input channel from 0, or -1 for none. */
  left: number;
  /** Second channel for a stereo input, or -1 for mono. Default -1. */
  right?: number;
  /** True to take notes from the MIDI inputs. Default false. */
  midi?: boolean;
}

/** Result of tracks.setInput. */
export type TracksSetInputResult = Track;

/** Parameters of slots.set. */
export interface SlotsSetParams {
  /** The track's id. */
  track: TrackId;
  /** 0 is the instrument slot; 1 and up are the insert effects, in order. A slot past the end of the chain grows it (to at most 127), with empty slots between. */
  slot: number;
  /** What to load: "builtin" (by name: the instruments synth, sampler, click and tone, and the effect looper, see docs/LOOPER.md), "faust" (Faust code), "wasm" (a WebAssembly module, see docs/WASM.md), "plugin" (a VST3, Audio Unit or CLAP plugin the app's scan found, by pluginId, desktop app only), "clap" (a CLAP plugin by the path of its .clap file, see docs/PLUGINS.md), "rack" (chains of devices side by side; name "audio" or "instrument" for a new one, code for a saved one, see racks.get), or "" to empty the slot. */
  kind: SlotKind;
  /** Built-in name (synth, sampler, click, tone, looper, ltc, tuner), or a display name for Faust code or a WebAssembly module. */
  name?: string;
  /** Faust source code, for kind faust; or the module's bytes in base64, for kind wasm. */
  code?: string;
  /** A .dsp file (kind faust), a .wasm file (kind wasm), a .clap file (kind clap), or for the built-in sampler a WAV file (played at the pitch of each note) or a folder of WAV files (a kit, one file per note from 36 up; a name starting with a note number or name such as "38 snare" or "D2 snare" picks the note). Faust and WebAssembly files are reloaded when they change. Only from programs on this computer. */
  path?: string;
  /** The plugin's identifier, for kind plugin. For kind clap, the plugin's CLAP id (such as com.example.reverb); left out, the file's first plugin is loaded. */
  pluginId?: string;
  /** For plugins: run it in its own process, so a crash or a hang there cannot take Signalbox down (the slot goes silent, or passes audio through for an effect, until it is loaded again). Adds no latency, a little CPU per block. Desktop app on macOS and Linux. */
  sandbox?: boolean;
}

/** Result of slots.set. */
export type SlotsSetResult = SlotState;

/** Parameters of clips.addMidi. */
export interface ClipsAddMidiParams {
  /** The track's id. */
  track: TrackId;
  /** Where the clip starts, in quarters on the track's clock. */
  start: number;
  /** Clip length in quarters. */
  length: number;
  /** The notes. Default none. */
  notes?: Note[];
}

/** Result of clips.addMidi. */
export type ClipsAddMidiResult = Clip;

/** Parameters of clips.addAudio. */
export interface ClipsAddAudioParams {
  /** The track's id. */
  track: TrackId;
  /** Path to a WAV file on this computer. Only from programs on this computer. */
  file: string;
  /** Where the clip starts, in quarters on the track's clock. */
  start: number;
}

/** Result of clips.addAudio. */
export type ClipsAddAudioResult = Clip;

/** Parameters of clips.setNotes. */
export interface ClipsSetNotesParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** The new notes. */
  notes: Note[];
}

/** Result of clips.setNotes. */
export type ClipsSetNotesResult = Clip;

/** Parameters of clips.quantize. */
export interface ClipsQuantizeParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** Quarters between grid lines: 1 is quarter notes, 0.5 eighths, 0.25 sixteenths, 0.3333 eighth triplets. */
  grid?: number;
  /** How far each note moves toward its line: 1 lands on it, 0.5 goes halfway. */
  strength?: number;
  /** Every second grid line sits this share of a step late. 0 is straight; 0.3333 puts it on the triplet. */
  swing?: number;
  /** Also move note ends to the grid. A note is never made shorter than one step. */
  ends?: boolean;
  /** Indices into the clip's notes to glide. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.quantize. */
export type ClipsQuantizeResult = {
  /** How many notes moved or changed length. */
  changed: number;
  clip: Clip;
};

/** Parameters of clips.glide. */
export interface ClipsGlideParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** How long the slide takes, in quarters, at the end of each note. */
  glide?: number;
  /** Indices into the clip's notes to strum; only these count as chords. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.glide. */
export type ClipsGlideResult = {
  /** How many notes got a new bend. */
  changed: number;
  clip: Clip;
};

/** Parameters of clips.legato. */
export interface ClipsLegatoParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** Indices into the clip's notes to work on; only these count as the line. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.legato. */
export type ClipsLegatoResult = {
  /** How many notes changed length. */
  changed: number;
  clip: Clip;
};

/** Parameters of clips.fromChords. */
export interface ClipsFromChordsParams {
  /** A track that holds MIDI clips. The chords are those of its clock. */
  track: TrackId;
  /** What to write. Default chords. `afterbeats` plays the chord short on every beat of the bar but the first, the answer to a bass on the one (a waltz's chords). */
  part?: "chords" | "bass" | "arpeggio" | "stabs" | "offbeat" | "bassEighths" | "bassFifths" | "bassWalk" | "melody" | "line" | "bassKick" | "pedal" | "bassOctaves" | "strum" | "answer" | "harmony" | "afterbeats";
  /** Where the clip starts, in quarters of the track's clock. Default: the first chord. */
  from?: number;
  /** Where it ends. Default: the end of the bar the last chord starts in. */
  to?: number;
  /** For the `melody` part: which of eight tunes to write over the same chords. 0 is the first; the others start from another note, order the bars' rhythms differently or turn the phrases the other way. For the `arpeggio` part: the shape, 0 up (the default), 1 down, 2 up and down, 3 broken (low, top, middle, top), 4 up in sixteenths, 5 up over two octaves; 6 and 7 are 0 and 1 again. Other parts ignore it. */
  variation?: number;
}

/** Result of clips.fromChords. */
export type ClipsFromChordsResult = Clip;

/** Parameters of clips.partsFromChords. */
export interface ClipsPartsFromChordsParams {
  /** The clock whose chords to write. Default: the first clock. */
  clock?: ClockId;
  /** Where the clips start, in quarters of the clock. Default: the first chord. */
  from?: number;
  /** Where they end. Default: the end of the bar the last chord starts in. */
  to?: number;
  /** The stock beat for the drum track, by name in any case: Four on the floor, Backbeat, Half-time, Boom bap, Shuffle, Breakbeat, Trap, Bossa nova, One drop, Disco, Dembow, Motown, Two-step, Twelve-eight or Ride swing. Default: Backbeat. An unknown name is refused and the error lists the names. */
  beat?: string;
  /** A feel for the whole band: it picks the beat (unless `beat` names one), what the chord player does and how the bass moves. `rock` (the default) is a backbeat, held chords and a bass on roots and fifths; `ballad` a half-time beat, held chords and held roots (`bass`); `disco` the disco beat, chords on the offbeats (`offbeat`) and a bass in octaves (`bassOctaves`); `reggae` a one drop, offbeat chords and held roots; `bossa` a bossa nova beat, a chord on every beat (`stabs`) and roots and fifths; `swing` the ride swing beat, a chord on every beat and a walking bass (`bassWalk`). Four more pair a beat that was already there with parts that suit it: `house` (four on the floor, offbeat chords, a bass in octaves), `hiphop` (boom bap, held chords, held roots), `shuffle` (the shuffle beat, a chord on every beat, a walking bass) and `motown` (the Motown beat, a chord on every beat, roots and fifths). Three more: `funk` (a Funk beat with sixteenth hats, a chord on every beat, a bass in octaves), `reggaeton` (the Dembow beat, offbeat chords, held roots) and `trap` (the Trap beat, held chords, held roots). `waltz` is the one style in three: the Waltz beat, the chord on beats two and three (`afterbeats`) and the root on one. `sixeight` is the style for 6/8: the Six eight beat (kick on one, snare on four), the chord rolled in eighths (`arpeggio`) and the root on one. `twelveeight` is the slow blues in 12/8: the Slow blues beat, the chord rolled in eighths and the root on one. `fivefour` is for 5/4: the Five four beat (three beats and two), the chord short on every beat (`stabs`) and the root on one. `seveneight` is for 7/8: the Seven eight beat (two, two and three eighths), the chord rolled in eighths and the root on one. All five are refused on a clock in another meter, and the other styles are refused in theirs. It is for a clock in 3/4 and is refused elsewhere. The other parts (arpeggio, melody, strum, line) are the same in every style. */
  style?: "rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight";
}

/** Result of clips.partsFromChords. */
export type ClipsPartsFromChordsResult = {
  clock: ClockId;
  /** What was written, one entry per track. */
  clips: Array<{
    track: TrackId;
    part: "chords" | "arpeggio" | "melody" | "strum" | "line" | "bassFifths" | "beat" | "offbeat" | "stabs" | "bass" | "bassOctaves" | "bassWalk" | "afterbeats";
    clip: Clip;
  }>;
};

/** Parameters of clips.addEnding. */
export interface ClipsAddEndingParams {
  /** The clock whose tracks get the ending. Default: the first clock. */
  clock?: ClockId;
  /** How long the last chord is held. Default 2. */
  bars?: number;
}

/** Result of clips.addEnding. */
export type ClipsAddEndingResult = {
  clock: ClockId;
  /** What was written, one entry per track. */
  clips: Array<{
    track: TrackId;
    part: "chord" | "bass" | "hit";
    clip: Clip;
  }>;
  /** Where the ending starts, in quarters of the clock. */
  from: number;
};

/** Parameters of clips.addCountIn. */
export interface ClipsAddCountInParams {
  /** The clock whose drum track counts in. Default: the first clock. */
  clock?: ClockId;
  /** 1 (the default) or 2 bars. */
  bars?: 1 | 2;
}

/** Result of clips.addCountIn. */
export type ClipsAddCountInResult = {
  clock: ClockId;
  /** The drum track that counts in. */
  track: TrackId;
  clip: Clip;
};

/** Parameters of clips.transpose. */
export interface ClipsTransposeParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** How far: semitones, or steps of the key with inKey. 12 is an octave up, -12 an octave down (7 and -7 with inKey in a seven-note scale). */
  steps: number;
  /** True to move by steps of the clock's key where the clip starts. InvalidValue when the clock has no key there. Default false. */
  inKey?: boolean;
  /** Indices into the clip's notes to work on. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.transpose. */
export type ClipsTransposeResult = {
  /** How many notes moved. */
  changed: number;
  clip: Clip;
};

/** Parameters of clips.mirror. */
export interface ClipsMirrorParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** `time` to reverse, `pitch` to invert. */
  axis: "time" | "pitch";
  /** Indices into the clip's notes to work on. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.mirror. */
export type ClipsMirrorResult = {
  /** How many notes changed. */
  changed: number;
  clip: Clip;
};

/** Parameters of clips.divideNotes. */
export interface ClipsDivideNotesParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** How many notes each becomes. 2 when left out. */
  parts?: number;
  /** Indices into the clip's notes to work on. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.divideNotes. */
export type ClipsDivideNotesResult = {
  /** How many notes were divided. */
  divided: number;
  clip: Clip;
};

/** Parameters of clips.joinNotes. */
export interface ClipsJoinNotesParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** Indices into the clip's notes to work on. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.joinNotes. */
export type ClipsJoinNotesResult = {
  /** How many notes went away. */
  joined: number;
  clip: Clip;
};

/** Parameters of clips.keepLine. */
export interface ClipsKeepLineParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** Which line stays. Default `top`. */
  line?: "top" | "bottom";
  /** Indices into the clip's notes to work on. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.keepLine. */
export type ClipsKeepLineResult = {
  /** How many notes went away. */
  removed: number;
  clip: Clip;
};

/** Parameters of clips.thin. */
export interface ClipsThinParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** What stays. Default `everyOther`. */
  keep?: "everyOther" | "onBeats" | "oddBars" | "evenBars";
  /** Indices into the clip's notes to work on. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.thin. */
export type ClipsThinResult = {
  /** How many notes went away. */
  removed: number;
  clip: Clip;
};

/** Parameters of clips.foldNotes. */
export interface ClipsFoldNotesParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** The lowest pitch of the range, as a MIDI note number. */
  low: number;
  /** The highest pitch of the range, 11 or more above `low`. */
  high: number;
  /** Indices into the clip's notes to work on. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.foldNotes. */
export type ClipsFoldNotesResult = {
  /** How many notes moved. */
  changed: number;
  clip: Clip;
};

/** Parameters of clips.applyRhythm. */
export interface ClipsApplyRhythmParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** The clip whose rhythm to take. */
  rhythm: {
    track: TrackId;
    clip: ClipId;
  };
}

/** Result of clips.applyRhythm. */
export type ClipsApplyRhythmResult = {
  /** How many notes the clip holds now. */
  notes: number;
  clip: Clip;
};

/** Parameters of clips.describe. */
export interface ClipsDescribeParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
}

/** Result of clips.describe. */
export type ClipsDescribeResult = {
  notes: number;
  bars: number;
  /** The lowest pitch as a MIDI note number; null without notes. */
  low: number | null;
  high: number | null;
  /** The most notes sounding at once. */
  voices: number;
  /** In quarters: 0.25 is sixteenths. */
  grid: number | null;
  drums: boolean;
  chords: string[];
  /** Such as `A minor`. */
  key: string | null;
  outsideKey: number | null;
  text: string;
};

/** Parameters of clips.rotate. */
export interface ClipsRotateParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** Quarters to turn the notes by: positive is later, negative earlier. */
  by: number;
  /** Indices into the clip's notes to work on. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.rotate. */
export type ClipsRotateResult = {
  /** How many notes moved. */
  moved: number;
  clip: Clip;
};

/** Parameters of clips.fitToChords. */
export interface ClipsFitToChordsParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** Indices into the clip's notes to work on. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.fitToChords. */
export type ClipsFitToChordsResult = {
  /** How many notes moved. */
  changed: number;
  clip: Clip;
};

/** Parameters of clips.turnChords. */
export interface ClipsTurnChordsParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** `up`, `down`, `smooth`, `open` or `close`. Default `up`. */
  direction?: "up" | "down" | "smooth" | "open" | "close";
  /** Indices into the clip's notes to work on. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.turnChords. */
export type ClipsTurnChordsResult = {
  /** How many notes moved: one for each chord with `up` and `down`. */
  changed: number;
  clip: Clip;
};

/** Parameters of clips.arpeggiate. */
export interface ClipsArpeggiateParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** Quarters from one note to the next. Default 0.5, an eighth note. */
  step?: number;
  /** `up`, `down` or `upDown`. Default `up`. */
  order?: "up" | "down" | "upDown";
  /** Indices into the clip's notes to work on. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.arpeggiate. */
export type ClipsArpeggiateResult = {
  /** How many chords were arpeggiated. */
  changed: number;
  clip: Clip;
};

/** Parameters of clips.harmonize. */
export interface ClipsHarmonizeParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** Default thirdAbove. */
  interval?: "thirdAbove" | "thirdBelow" | "sixthAbove" | "sixthBelow" | "octaveAbove" | "octaveBelow";
  /** Indices into the clip's notes to work on. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.harmonize. */
export type ClipsHarmonizeResult = {
  /** How many notes were added. */
  added: number;
  clip: Clip;
};

/** Parameters of clips.echo. */
export interface ClipsEchoParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** Quarters between a note and its echo, and between echoes. Default 0.5, an eighth. */
  step?: number;
  /** How many echoes each note gets. Default 3. */
  repeats?: number;
  /** Each echo's loudness as a share of the one before. Default 0.6. */
  decay?: number;
  /** Indices into the clip's notes to work on. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.echo. */
export type ClipsEchoResult = {
  /** How many notes were added. */
  added: number;
  clip: Clip;
};

/** Parameters of clips.setNoteLengths. */
export interface ClipsSetNoteLengthsParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** How many times as long each note becomes. */
  scale?: number;
  /** The length for every note, in quarters. */
  length?: number;
  /** Indices into the clip's notes to work on. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.setNoteLengths. */
export type ClipsSetNoteLengthsResult = {
  /** How many notes changed. */
  changed: number;
  clip: Clip;
};

/** Parameters of clips.setVelocities. */
export interface ClipsSetVelocitiesParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** Multiply each velocity by this. Default 1. */
  scale?: number;
  /** Then add this. Default 0. */
  offset?: number;
  /** The velocity of the first note, for a ramp. Needs to. */
  from?: number;
  /** The velocity of the last note, for a ramp. Needs from. */
  to?: number;
  /** How much louder the notes on the beat become (0 to 1 of full velocity); every other note gets half of this softer. Applied after the scale, offset or ramp. */
  accent?: number;
  /** Which notes `accent` lifts: those on each `beat` (a quarter of the track's clock, the default) or only those on the first beat of each `bar`. */
  accentOn?: "beat" | "bar";
  /** Indices into the clip's notes to work on. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.setVelocities. */
export type ClipsSetVelocitiesResult = {
  /** How many notes changed. */
  changed: number;
  clip: Clip;
};

/** Parameters of clips.scaleNotes. */
export interface ClipsScaleNotesParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** How many times as long: 2 for half speed, 0.5 for double speed. From 1/16 to 16. */
  factor: number;
  /** Indices into the clip's notes to work on. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.scaleNotes. */
export type ClipsScaleNotesResult = {
  /** How many notes changed. */
  changed: number;
  clip: Clip;
};

/** Parameters of clips.double. */
export interface ClipsDoubleParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
}

/** Result of clips.double. */
export type ClipsDoubleResult = {
  /** How many notes were added. */
  added: number;
  clip: Clip;
};

/** Parameters of clips.humanize. */
export interface ClipsHumanizeParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** The furthest a start moves, in quarters, either way. 0.02 is about ten milliseconds at 120 bpm. */
  timing?: number;
  /** The furthest a velocity moves, either way. */
  velocity?: number;
  /** A number that fixes the chance: the same seed on the same notes gives the same result. */
  seed?: number;
  /** Indices into the clip's notes to humanize. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.humanize. */
export type ClipsHumanizeResult = {
  /** How many notes changed. */
  changed: number;
  clip: Clip;
};

/** Parameters of clips.strum. */
export interface ClipsStrumParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** Quarters between one note of a chord and the next: 0.0625 is a sixty-fourth note. */
  step?: number;
  /** Strum from the highest note down. */
  down?: boolean;
  /** Indices into the clip's notes to strum; only these count as chords. Leave out for every note. */
  notes?: number[];
}

/** Result of clips.strum. */
export type ClipsStrumResult = {
  /** How many notes now start later. */
  changed: number;
  clip: Clip;
};

/** Parameters of clips.move. */
export interface ClipsMoveParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** New start in quarters on the track's clock. */
  start: number;
}

/** Result of clips.move. */
export type ClipsMoveResult = Clip;

/** Parameters of clips.setLength. */
export interface ClipsSetLengthParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** New length in quarters. */
  length: number;
}

/** Result of clips.setLength. */
export type ClipsSetLengthResult = Clip;

/** Parameters of clips.remove. */
export interface ClipsRemoveParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
}

/** Result of clips.remove. */
export type ClipsRemoveResult = {
  removed: ClipId;
};

/** Result of mixer.get. */
export type MixerGetResult = MixerState;

/** Parameters of mixer.addBus. */
export interface MixerAddBusParams {
  /** Display name. */
  name?: string;
}

/** Result of mixer.addBus. */
export type MixerAddBusResult = Bus;

/** Parameters of mixer.removeBus. */
export interface MixerRemoveBusParams {
  /** The bus. */
  bus: BusId;
}

/** Result of mixer.removeBus. */
export type MixerRemoveBusResult = MixerState;

/** Parameters of mixer.updateBus. */
export interface MixerUpdateBusParams {
  /** The bus. */
  bus: BusId;
  /** Display name. */
  name?: string;
  /** Linear gain, 1 for unity. */
  gain?: number;
  /** -1 for left, 0 for centre, 1 for right. */
  pan?: number;
  /** True to silence it. */
  muted?: boolean;
  /** The clock its automation follows. */
  clock?: ClockId;
}

/** Result of mixer.updateBus. */
export type MixerUpdateBusResult = Bus;

/** Parameters of mixer.setBusSlot. */
export interface MixerSetBusSlotParams {
  /** The bus. */
  bus: BusId;
  /** 0 and up, in order. A slot past the end of the chain grows it (to at most 127). */
  slot: number;
  /** "faust", "plugin", "builtin", or "" to empty the slot. */
  kind: SlotKind;
  /** A display name, or the built-in name. */
  name?: string;
  /** Faust source code, for kind faust. */
  code?: string;
  /** A .dsp file on this computer, for kind faust. Only from programs on this computer. */
  path?: string;
  /** The plugin's identifier, for kind plugin. For kind clap, the plugin's CLAP id (such as com.example.reverb); left out, the file's first plugin is loaded. */
  pluginId?: string;
}

/** Result of mixer.setBusSlot. */
export type MixerSetBusSlotResult = Bus;

/** Parameters of mixer.strip. */
export interface MixerStripParams {
  /** A track id, a bus id or "master". */
  strip: StripId;
}

/** Result of mixer.strip. */
export type MixerStripResult = Strip;

/** Parameters of mixer.setOutput. */
export interface MixerSetOutputParams {
  /** The track or group. (Called track for older clients; any strip id works.) */
  track: StripId;
  /** Where it goes: a group id, out:1-2, out:3-4, ..., or none. (Called bus for older clients.) */
  bus: Output;
}

/** Result of mixer.setOutput. */
export type MixerSetOutputResult = Strip;

/** Parameters of mixer.setMixTarget. */
export interface MixerSetMixTargetParams {
  /** out:1-2, out:3-4, ... */
  output: string;
}

/** Result of mixer.setMixTarget. */
export type MixerSetMixTargetResult = MixerState;

/** Parameters of mixer.setSend. */
export interface MixerSetSendParams {
  /** The track's id. */
  track: TrackId;
  /** 0 to 3. */
  index: number;
  /** A sum group, or empty to turn the send off. */
  bus: string;
  /** Linear level, 1 for unity. */
  level?: number;
  /** True to send before the track's gain, pan and mute. Default false. */
  preFader?: boolean;
}

/** Result of mixer.setSend. */
export type MixerSetSendResult = Strip;

/** Parameters of mixer.setAutomation. */
export interface MixerSetAutomationParams {
  /** A track id, a bus id or "master". */
  strip: StripId;
  /** What the lane moves. */
  target: AutomationTarget;
  /** The points, in any order. An empty list removes the lane. */
  points: AutomationPoint[];
}

/** Result of mixer.setAutomation. */
export type MixerSetAutomationResult = Strip;

/** Parameters of mixer.setAutomationEnabled. */
export interface MixerSetAutomationEnabledParams {
  /** A track id, a bus id or "master". */
  strip: StripId;
  /** False to ignore the automation. */
  enabled: boolean;
}

/** Result of mixer.setAutomationEnabled. */
export type MixerSetAutomationEnabledResult = Strip;

/** Parameters of mixer.parameters. */
export interface MixerParametersParams {
  /** A track id, a bus id or "master". */
  strip: StripId;
  /** The slot: 0 (instrument) and up on tracks, 0 and up on buses. */
  slot: number;
}

/** Result of mixer.parameters. */
export type MixerParametersResult = {
  parameters: Parameter[];
};

/** Parameters of mixer.readouts. */
export interface MixerReadoutsParams {
  /** A track id, a bus id or "master". */
  strip: StripId;
  /** The slot: 0 (instrument) and up on tracks, 0 and up on buses. */
  slot: number;
}

/** Result of mixer.readouts. */
export type MixerReadoutsResult = {
  readouts: Readout[];
};

/** Parameters of mixer.setParameter. */
export interface MixerSetParameterParams {
  /** A track id, a bus id or "master". */
  strip: StripId;
  /** The slot: 0 (instrument) and up on tracks, 0 and up on buses. */
  slot: number;
  /** The parameter's id, from mixer.parameters. */
  id: string;
  /** The new value, in the parameter's range. */
  value: number;
}

/** Result of mixer.setParameter. */
export type MixerSetParameterResult = Parameter;

/** Parameters of mixer.resetParameters. */
export interface MixerResetParametersParams {
  /** A track id, a bus id or "master". */
  strip: StripId;
  /** The slot: 0 (instrument) and up on tracks, 0 and up on buses. */
  slot: number;
}

/** Result of mixer.resetParameters. */
export type MixerResetParametersResult = {
  parameters: Parameter[];
};

/** Parameters of mixer.varyParameters. */
export interface MixerVaryParametersParams {
  /** A track id, a bus id or "master". */
  strip: StripId;
  /** The slot: 0 (instrument) and up on tracks, 0 and up on buses. */
  slot: number;
  /** How far a knob may move, as a part of its travel. Default 0.15. */
  amount?: number;
  /** Give one to get the same moves again; left out, every call differs. */
  seed?: number;
}

/** Result of mixer.varyParameters. */
export type MixerVaryParametersResult = {
  /** How many parameters moved. */
  changed: number;
  parameters: Parameter[];
};

/** Parameters of mixer.presets. */
export interface MixerPresetsParams {
  /** A track id, a bus id or "master". */
  strip: StripId;
  /** The slot: 0 (instrument) and up on tracks, 0 and up on buses. */
  slot: number;
}

/** Result of mixer.presets. */
export type MixerPresetsResult = {
  presets: Preset[];
  /** Whether mixer.savePreset works for this slot. */
  canSave: boolean;
};

/** Parameters of mixer.applyPreset. */
export interface MixerApplyPresetParams {
  /** A track id, a bus id or "master". */
  strip: StripId;
  /** The slot: 0 (instrument) and up on tracks, 0 and up on buses. */
  slot: number;
  /** The preset's name, from mixer.presets. */
  name: string;
  /** How far to go, 0 to 1. Left out or 1: the preset itself. Less: every knob moves that part of its travel from where it is towards the preset (0.5 is halfway between the two sounds), and switches and lists change over from a half up. */
  amount?: number;
}

/** Result of mixer.applyPreset. */
export type MixerApplyPresetResult = {
  name: string;
  source: "module" | "user";
  /** How many of the preset's values the module took. */
  set: number;
};

/** Parameters of mixer.stepPreset. */
export interface MixerStepPresetParams {
  /** A track id, a bus id or "master". */
  strip: StripId;
  /** The slot: 0 (instrument) and up on tracks, 0 and up on buses. */
  slot: number;
  /** 1 or left out: the next preset. -1: the previous one. Larger numbers skip that many. */
  by?: number;
}

/** Result of mixer.stepPreset. */
export type MixerStepPresetResult = {
  name: string;
  source: "module" | "user";
  /** How many of the preset's values the module took. */
  set: number;
};

/** Parameters of mixer.savePreset. */
export interface MixerSavePresetParams {
  /** A track id, a bus id or "master". */
  strip: StripId;
  /** The slot: 0 (instrument) and up on tracks, 0 and up on buses. */
  slot: number;
  /** What to call the preset. */
  name: string;
}

/** Result of mixer.savePreset. */
export type MixerSavePresetResult = {
  name: string;
  source: "user";
  /** The file it was written to. */
  path: string;
};

/** Parameters of mixer.removePreset. */
export interface MixerRemovePresetParams {
  /** A track id, a bus id or "master". */
  strip: StripId;
  /** The slot: 0 (instrument) and up on tracks, 0 and up on buses. */
  slot: number;
  /** The preset's name, from mixer.presets. */
  name: string;
}

/** Result of mixer.removePreset. */
export type MixerRemovePresetResult = {
  /** The name of the preset that was removed. */
  removed: string;
  /** Where its file is now. */
  movedTo: string;
};

/** Parameters of export.start. */
export interface ExportStartParams {
  /** Where the files go; created if needed. */
  folder: string;
  /** File name for the mix, without extension. Default "mix". Stems are named after it and the track or group. */
  name?: string;
  /** Default wav24. */
  format?: ExportFormat;
  /** Write the mix outputs (mixer.setMixTarget, default out:1-2). Default true. */
  mix?: boolean;
  /** Write one file per track and group, lined up with the mix. A group that is the only thing reaching the mix outputs is the mix, so it gets no stem. Default false. */
  stems?: boolean;
  /** Groups to bounce, one file each, with or without stems. */
  groups?: GroupId[];
  /** Where to start. Default 0. */
  startSeconds?: number;
  /** Where to stop. Default: the end of the last clip plus the tail. */
  endSeconds?: number;
  /** Extra time after the last clip, for reverb and delay tails. Default 2. */
  tailSeconds?: number;
  /** Peak for the mix in dBFS, 0 or lower (-1 is usual). One gain is worked out from the mix and used for every file, so stems still add up to it; the result's gainDb says what it was. Leave out to write the levels as they are. */
  normalize?: number;
  /** Integrated loudness for the mix in LUFS (-14 suits most streaming services, -16 podcasts, -23 broadcast). The mix is measured whole (ITU-R BS.1770) and one gain is used for every file, held back where it would lift the mix's highest sample over -1 dBFS, or over `normalize` when that is given too; the result's gainDb says what it was and lufs where the mix ended up. Leave out to write the levels as they are. */
  loudness?: number;
}

/** Result of export.start. */
export type ExportStartResult = ExportStatus;

/** Parameters of export.measure. */
export interface ExportMeasureParams {
  /** Where to start. Default 0. */
  startSeconds?: number;
  /** Where to stop. Default: the end of the last clip plus the tail. */
  endSeconds?: number;
  /** Extra time after the last clip, for reverb and delay tails. Default 2. */
  tailSeconds?: number;
}

/** Result of export.measure. */
export type ExportMeasureResult = ExportStatus;

/** Result of export.get. */
export type ExportGetResult = ExportStatus;

/** Result of export.cancel. */
export type ExportCancelResult = ExportStatus;

/** Result of project.history. */
export type ProjectHistoryResult = History;

/** Parameters of project.undo. */
export interface ProjectUndoParams {
  /** How many steps. More than there are does them all. */
  steps?: number;
}

/** Result of project.undo. */
export type ProjectUndoResult = History;

/** Parameters of project.redo. */
export interface ProjectRedoParams {
  /** How many steps. More than there are does them all. */
  steps?: number;
}

/** Result of project.redo. */
export type ProjectRedoResult = History;

/** Parameters of project.insertTime. */
export interface ProjectInsertTimeParams {
  /** Where the gap opens. */
  at: number;
  /** How long the gap is, in seconds. */
  length: number;
}

/** Result of project.insertTime. */
export type ProjectInsertTimeResult = {
  /** Where the edit starts, in seconds. */
  from: number;
  /** How many seconds were put in, taken out or repeated. */
  length: number;
};

/** Parameters of project.deleteTime. */
export interface ProjectDeleteTimeParams {
  /** Where the stretch starts. */
  from: number;
  /** Where it ends. After from. */
  to: number;
}

/** Result of project.deleteTime. */
export type ProjectDeleteTimeResult = {
  /** Where the edit starts, in seconds. */
  from: number;
  /** How many seconds were put in, taken out or repeated. */
  length: number;
};

/** Parameters of project.duplicateTime. */
export interface ProjectDuplicateTimeParams {
  /** Where the stretch starts. */
  from: number;
  /** Where it ends. After from. */
  to: number;
}

/** Result of project.duplicateTime. */
export type ProjectDuplicateTimeResult = {
  /** Where the edit starts, in seconds. */
  from: number;
  /** How many seconds were put in, taken out or repeated. */
  length: number;
};

/** Parameters of project.transpose. */
export interface ProjectTransposeParams {
  /** How far to move, up (positive) or down. Not 0. */
  semitones: number;
  /** Move the notes on these tracks only. Default: every MIDI track without a drum rack. */
  tracks?: TrackId[];
}

/** Result of project.transpose. */
export type ProjectTransposeResult = {
  semitones: number;
  /** How many clips changed. */
  clips: number;
};

/** Parameters of project.humanize. */
export interface ProjectHumanizeParams {
  /** The furthest a start moves, in quarters, either way. 0.02 is about ten milliseconds at 120 bpm. */
  timing?: number;
  /** The furthest a velocity moves, either way. */
  velocity?: number;
  /** A number that fixes the chance: the same seed on the same notes gives the same result. */
  seed?: number;
  /** Loosen the clips on these tracks only. Default: every track. */
  tracks?: TrackId[];
}

/** Result of project.humanize. */
export type ProjectHumanizeResult = {
  /** How many clips changed. */
  clips: number;
  /** How many notes changed. */
  notes: number;
};

/** Parameters of project.swing. */
export interface ProjectSwingParams {
  /** How late every second step plays, as a share of a step. 0 is straight. */
  swing: number;
  /** The step, in quarters: 0.5 for eighths, 0.25 for sixteenths. */
  grid?: 0.5 | 0.25;
  /** Set the swing on these tracks only. Default: every MIDI and trigger track. */
  tracks?: TrackId[];
}

/** Result of project.swing. */
export type ProjectSwingResult = {
  swing: number;
  grid: number;
  /** How many tracks changed. */
  tracks: number;
};

/** Parameters of project.get. */
export interface ProjectGetParams {
  /** True to include the full project document (the same JSON as project.json on disk). Default false. */
  document?: boolean;
}

/** Result of project.get. */
export type ProjectGetResult = ProjectState;

/** Result of project.describe. */
export type ProjectDescribeResult = {
  text: string;
  clocks: number;
  tracks: number;
  clips: number;
  /** Sections on the first clock. */
  sections: number;
  /** The song's length in bars of the first clock; 0 with no clips. */
  bars: number;
  seconds: number;
};

/** Result of project.review. */
export type ProjectReviewResult = {
  findings: Array<{
    kind: "noInstrument" | "mutedTrack" | "emptyTracks" | "sameSound" | "noKey" | "noChords" | "outOfKey" | "noBass" | "lowClash" | "noTune" | "flatDynamics" | "noSections" | "emptySection" | "sameThroughout" | "noFills" | "abruptEnd" | "abruptStart" | "sameVerses" | "sameChords" | "noBridge" | "evenSections" | "evenFaders" | "allCentre" | "mixOver" | "beatOffMeter";
    text: string;
    /** The method that usually deals with it. */
    method: string | null;
    track?: TrackId;
    tracks?: TrackId[];
    clock?: ClockId;
    marker?: string | null;
    percent?: number;
    /** With `mixOver`: the mix's highest true peak since the meter was reset, dBTP. */
    peak?: number;
    /** The clip a finding is about (`beatOffMeter`). */
    clip?: string;
  }>;
  text: string;
};

/** Parameters of project.finish. */
export interface ProjectFinishParams {
  /** Set the levels by ear instead of by name: `tracks.levelByListening` starts when the other steps are in. Default false. */
  listen?: boolean;
}

/** Result of project.finish. */
export type ProjectFinishResult = {
  /** What was done, in order. */
  steps: Array<{
    step: "sounds" | "effects" | "setApart" | "fills" | "crashes" | "ending" | "dynamics" | "pans" | "levels";
    /** The method that does this step on its own. */
    method: string;
    /** How much it changed, as that method counts. */
    count: number;
  }>;
  findings: Array<{
    kind: "noInstrument" | "mutedTrack" | "emptyTracks" | "noKey" | "noChords" | "outOfKey" | "noBass" | "lowClash" | "noTune" | "flatDynamics" | "noSections" | "emptySection" | "sameThroughout" | "noFills" | "abruptEnd" | "abruptStart" | "sameVerses" | "sameChords" | "noBridge" | "evenSections" | "evenFaders" | "allCentre" | "sameSound" | "mixOver" | "beatOffMeter";
    text: string;
    /** The method that usually deals with it. */
    method: string | null;
    track?: TrackId;
    tracks?: TrackId[];
    clock?: ClockId;
    marker?: string | null;
    percent?: number;
    /** With `mixOver`: the mix's highest true peak since the meter was reset, dBTP. */
    peak?: number;
    /** The clip a finding is about (`beatOffMeter`). */
    clip?: string;
  }>;
  text: string;
  /** A listen for the levels was started (`listen`): ask `tracks.listening` until it has finished. */
  listening: boolean;
};

/** Parameters of project.fromChart. */
export interface ProjectFromChartParams {
  /** The chart, a row or a section name per line. A first line with the key, the tempo in BPM and the meter is honoured. */
  text: string;
  /** The clock whose chords to write. Default: the first clock. */
  clock?: ClockId;
  /** Set the levels by ear instead of by name: `tracks.levelByListening` starts when the other steps are in. Default false. */
  listen?: boolean;
  /** Bring the players too: when fewer than three tracks on the clock hold MIDI clips, tracks named Drums, Bass, Piano, Strings and Lead are added (those no track is named for already) and given instruments by name (`tracks.instrumentsByName`) and, where a name asks for one, a first effect chain (`tracks.effectsByName`; `effects` lists them), all inside the same undo step. With three or more such tracks nothing is added. Default false. */
  band?: boolean;
  /** The feel of the sketch: the beat, what the chord player does and how the bass moves (`clips.partsFromChords` takes the same). Left out, it is the style the chart's meter asks for: `waltz` when its first line says 3/4, `sixeight` for 6/8, `twelveeight` for 12/8, `fivefour` for 5/4, `seveneight` for 7/8, and `rock` for any other meter or none (the result's `style` says which). `rock` is a backbeat, held chords and a bass on roots and fifths; `ballad` a half-time beat, held chords and held roots (`bass`); `disco` the disco beat, chords on the offbeats (`offbeat`) and a bass in octaves (`bassOctaves`); `reggae` a one drop, offbeat chords and held roots; `bossa` a bossa nova beat, a chord on every beat (`stabs`) and roots and fifths; `swing` the ride swing beat, a chord on every beat and a walking bass (`bassWalk`). Four more pair a beat that was already there with parts that suit it: `house` (four on the floor, offbeat chords, a bass in octaves), `hiphop` (boom bap, held chords, held roots), `shuffle` (the shuffle beat, a chord on every beat, a walking bass) and `motown` (the Motown beat, a chord on every beat, roots and fifths). Three more: `funk` (a Funk beat with sixteenth hats, a chord on every beat, a bass in octaves), `reggaeton` (the Dembow beat, offbeat chords, held roots) and `trap` (the Trap beat, held chords, held roots). `waltz` is the one style in three (the Waltz beat, the chord on beats two and three, the root on one): a chart whose first line names no meter is read in 3/4, which the clock is set to. `sixeight` is the same for 6/8: the Six eight beat, the chord rolled in eighths and the root on one; `twelveeight` (the Slow blues beat) is the same for 12/8, `fivefour` (the Five four beat, chords short on every beat) for 5/4 and `seveneight` (the Seven eight beat, the chord rolled in eighths) for 7/8. With `swing` and `shuffle` the pitched tracks also get swung eighths (`project.swing`, a third of the way), since those beats already play them that way. */
  style?: "rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight";
}

/** Result of project.fromChart. */
export type ProjectFromChartResult = {
  clock: ClockId;
  /** The markers made for the named sections, in order. Empty when the chart names none. */
  markers: Marker[];
  /** The part each track got. */
  parts: Array<{
    track: TrackId;
    part: "chords" | "arpeggio" | "melody" | "strum" | "line" | "bassFifths" | "beat" | "offbeat" | "stabs" | "bass" | "bassOctaves" | "bassWalk" | "afterbeats";
  }>;
  /** The quarter of the clock where the chart ends. */
  end: number;
  /** What was done, in order. */
  steps: Array<{
    step: "sounds" | "effects" | "setApart" | "fills" | "crashes" | "ending" | "dynamics" | "pans" | "levels";
    /** The method that does this step on its own. */
    method: string;
    /** How much it changed, as that method counts. */
    count: number;
  }>;
  findings: Array<{
    kind: "noInstrument" | "mutedTrack" | "emptyTracks" | "noKey" | "noChords" | "outOfKey" | "noBass" | "lowClash" | "noTune" | "flatDynamics" | "noSections" | "emptySection" | "sameThroughout" | "noFills" | "abruptEnd" | "abruptStart" | "sameVerses" | "sameChords" | "noBridge" | "evenSections" | "evenFaders" | "allCentre" | "sameSound" | "mixOver" | "beatOffMeter";
    text: string;
    /** The method that usually deals with it. */
    method: string | null;
    track?: TrackId;
    tracks?: TrackId[];
    clock?: ClockId;
    marker?: string | null;
    percent?: number;
    /** With `mixOver`: the mix's highest true peak since the meter was reset, dBTP. */
    peak?: number;
    /** The clip a finding is about (`beatOffMeter`). */
    clip?: string;
  }>;
  text: string;
  /** A listen for the levels was started (`listen`): ask `tracks.listening` until it has finished. */
  listening: boolean;
  /** The tracks `band` added, in order. Empty without it. */
  added?: TrackId[];
  /** The added tracks that also got a first effect chain by their names (`tracks.effectsByName`): the rack preset and its slot. Empty without `band`, and in a build without Faust. */
  effects?: {
    id: TrackId;
    preset: string;
    slot: number;
  }[];
  /** The style the song was sketched in: the one given, or the one the chart's meter asked for. */
  style: "rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight";
};

/** Parameters of project.stockChart. */
export interface ProjectStockChartParams {
  /** The style whose progression and tempo to use. Default `rock`. */
  style?: "rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight";
  /** The key's first note, 0 (C) to 11 (B). Left out: C for a style in a major key, A for one in a minor key. */
  root?: number;
  /** Which of the style's progressions, counted from 0. Past the last (`variations` in the result) it wraps. */
  variation?: number;
  /** Add a Bridge and a third Chorus before the Outro; a twelve-bar blues (shuffle, twelveeight) gets a Solo over the verse's bars in the bridge's place. Default false. */
  bridge?: boolean;
}

/** Result of project.stockChart. */
export type ProjectStockChartResult = {
  style: "rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight";
  /** The chart: a first line with key, tempo and meter, then a section name or a row of four bars per line. */
  text: string;
  /** The progression given, counted from 0. */
  variation: number;
  /** How many progressions the style has. */
  variations: number;
};

/** Result of project.styles. */
export type ProjectStylesResult = {
  styles: Array<{
    id: "rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight";
    /** The stock drum beat's name. */
    beat: string;
    /** The part the chord player gets, as `clips.fromChords` names it. */
    chords: string;
    /** The bass part, as `clips.fromChords` names it. */
    bass: string;
    swung: boolean;
    beats: 3 | 4 | 5 | 6 | 7 | 12;
    /** The tempo of the style's stock chart. */
    bpm: number;
    /** The meter of the style's stock chart, like `4/4`. */
    meter: string;
    /** The stock chart is in a minor key. */
    minor: boolean;
    /** How many progressions `project.stockChart` has for the style. */
    charts: number;
  }>;
};

/** Parameters of project.restyle. */
export interface ProjectRestyleParams {
  /** The style to play the song in, as on `clips.partsFromChords`. */
  style: "rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight";
  /** The clock whose song to change. Default: the first clock. */
  clock?: ClockId;
  /** Also set the clock to the tempo of the style's stock chart. Default false. */
  tempo?: boolean;
}

/** Result of project.restyle. */
export type ProjectRestyleResult = {
  clock: ClockId;
  /** The style the song plays in now. */
  style: "rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight";
  /** The style the drums played before, or null. */
  was: "rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | null;
  /** The clips written again, with the part each now plays. */
  clips: Array<{
    track: TrackId;
    part: "beat" | "chords" | "offbeat" | "stabs" | "bass" | "bassFifths" | "bassOctaves" | "bassWalk" | "afterbeats";
    clip: ClipId;
  }>;
  /** With `tempo`: the clock's tempo after the call. */
  bpm?: number;
};

/** Parameters of project.new. */
export interface ProjectNewParams {
  /** A template's id from project.templates. Leave out for an empty project. */
  template?: string;
}

/** Result of project.new. */
export type ProjectNewResult = ProjectState;

/** Result of project.templates. */
export type ProjectTemplatesResult = {
  templates: Template[];
};

/** Parameters of project.saveTemplate. */
export interface ProjectSaveTemplateParams {
  /** The template's name. Letters, digits, spaces, - and _ are kept; anything else becomes _. */
  name: string;
  /** Overwrite a template of the same name. */
  replace?: boolean;
}

/** Result of project.saveTemplate. */
export type ProjectSaveTemplateResult = Template;

/** Parameters of project.save. */
export interface ProjectSaveParams {
  /** The project folder; created if needed. Holds project.json and an audio folder. */
  folder: string;
}

/** Result of project.save. */
export type ProjectSaveResult = ProjectState;

/** Parameters of project.open. */
export interface ProjectOpenParams {
  /** The folder or file. */
  path: string;
}

/** Result of project.open. */
export type ProjectOpenResult = ProjectState;

/** Result of theme.list. */
export type ThemeListResult = {
  themes: ThemeSummary[];
  active: ThemeId;
};

/** Parameters of theme.get. */
export interface ThemeGetParams {
  /** The theme; default the one in use. */
  id?: ThemeId;
}

/** Result of theme.get. */
export type ThemeGetResult = Theme;

/** Parameters of theme.set. */
export interface ThemeSetParams {
  /** The theme. */
  id: ThemeId;
}

/** Result of theme.set. */
export type ThemeSetResult = Theme;

/** Parameters of theme.save. */
export interface ThemeSaveParams {
  /** The theme, as in a theme file. */
  theme: ThemeFile;
  /** Also switch to it. */
  activate?: boolean;
}

/** Result of theme.save. */
export type ThemeSaveResult = Theme;

/** Parameters of theme.remove. */
export interface ThemeRemoveParams {
  /** The theme. */
  id: ThemeId;
}

/** Result of theme.remove. */
export type ThemeRemoveResult = {
  removed: boolean;
};

/** Result of theme.tokens. */
export type ThemeTokensResult = {
  tokens: Array<{
    group: "colors" | "fonts" | "metrics";
    name: string;
    default: string | number;
    description: string;
  }>;
};

/** Parameters of theme.check. */
export interface ThemeCheckParams {
  /** The theme, as in a theme file. */
  theme: Record<string, unknown>;
}

/** Result of theme.check. */
export type ThemeCheckResult = {
  ok: boolean;
  problems: string[];
};

/** Result of layout.list. */
export type LayoutListResult = {
  layouts: LayoutSummary[];
  active: LayoutId;
  modified: boolean;
};

/** Parameters of layout.get. */
export interface LayoutGetParams {
  /** The layout; default the one in use. */
  id?: LayoutId;
}

/** Result of layout.get. */
export type LayoutGetResult = Layout;

/** Parameters of layout.set. */
export interface LayoutSetParams {
  /** The layout. */
  id: LayoutId;
}

/** Result of layout.set. */
export type LayoutSetResult = Layout;

/** Parameters of layout.save. */
export interface LayoutSaveParams {
  /** The layout, as in a layout file. */
  layout: Record<string, unknown>;
  /** Also switch to it. */
  activate?: boolean;
}

/** Result of layout.save. */
export type LayoutSaveResult = Layout;

/** Parameters of layout.remove. */
export interface LayoutRemoveParams {
  /** The layout. */
  id: LayoutId;
}

/** Result of layout.remove. */
export type LayoutRemoveResult = {
  removed: boolean;
};

/** Parameters of layout.check. */
export interface LayoutCheckParams {
  /** The layout, as in a layout file. */
  layout: Record<string, unknown>;
}

/** Result of layout.check. */
export type LayoutCheckResult = {
  ok: boolean;
  problems: string[];
};

/** Result of extensions.list. */
export type ExtensionsListResult = {
  extensions: Extension[];
};

/** Parameters of extensions.install. */
export interface ExtensionsInstallParams {
  /** The extension's folder, holding signalbox-extension.json. */
  path: string;
}

/** Result of extensions.install. */
export type ExtensionsInstallResult = Extension;

/** Parameters of extensions.uninstall. */
export interface ExtensionsUninstallParams {
  /** The extension's id. */
  extension: ExtensionId;
}

/** Result of extensions.uninstall. */
export type ExtensionsUninstallResult = {
  removed: ExtensionId;
};

/** Parameters of extensions.setEnabled. */
export interface ExtensionsSetEnabledParams {
  /** The extension's id. */
  extension: ExtensionId;
  /** True to run it. */
  enabled: boolean;
}

/** Result of extensions.setEnabled. */
export type ExtensionsSetEnabledResult = Extension;

/** Parameters of extensions.restart. */
export interface ExtensionsRestartParams {
  /** The extension's id. */
  extension: ExtensionId;
}

/** Result of extensions.restart. */
export type ExtensionsRestartResult = Extension;

/** Parameters of extensions.grant. */
export interface ExtensionsGrantParams {
  /** The extension's id. */
  extension: ExtensionId;
  /** Which waiting permissions to allow. Left out: all of them. */
  permissions?: Permission[];
}

/** Result of extensions.grant. */
export type ExtensionsGrantResult = Extension;

/** Parameters of extensions.logs. */
export interface ExtensionsLogsParams {
  /** The extension's id. */
  extension: ExtensionId;
  /** How many of the most recent lines to return (default 100). */
  lines?: number;
}

/** Result of extensions.logs. */
export type ExtensionsLogsResult = {
  extension: ExtensionId;
  lines: ExtensionLogLine[];
};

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

/** Result of sync.get. */
export type SyncGetResult = SyncState;

/** Parameters of sync.set. */
export interface SyncSetParams {
  /** Clock to send as MIDI clock. */
  midiClockOut?: string;
  /** Clock to follow incoming MIDI clock. */
  midiClockIn?: string;
  /** Clock to follow Ableton Link. */
  link?: string;
  /** Send MIDI timecode for the timeline at this many frames a second; 0 turns it off. */
  timecodeFps?: 0 | 24 | 25 | 30;
  /** The time of day at the start of the timeline, in seconds (3600 for 01:00:00:00). */
  timecodeOffsetSeconds?: number;
  /** Follow incoming MIDI timecode with the transport. */
  timecodeIn?: boolean;
  /** Follow timecode arriving as audio (LTC) on this hardware input, 1 for the first; 0 turns it off. */
  ltcInput?: number;
}

/** Result of sync.set. */
export type SyncSetResult = SyncState;

/** Parameters of clips.trim. */
export interface ClipsTrimParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** The new start, in quarters on the track's clock. */
  start: number;
  /** The new end, in quarters on the track's clock. */
  end: number;
}

/** Result of clips.trim. */
export type ClipsTrimResult = Clip;

/** Parameters of clips.split. */
export interface ClipsSplitParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** Where to cut, in quarters on the track's clock. Must be inside the clip. */
  at: number;
}

/** Result of clips.split. */
export type ClipsSplitResult = {
  /** The pieces, left to right. */
  clips: Clip[];
};

/** Parameters of clips.arrange. */
export interface ClipsArrangeParams {
  /** The track's id. */
  track: TrackId;
  /** The clips, in the order they should play. */
  clips: ClipId[];
}

/** Result of clips.arrange. */
export type ClipsArrangeResult = {
  /** The clips as they are now, in the new order. */
  clips: Clip[];
};

/** Parameters of clips.splitAt. */
export interface ClipsSplitAtParams {
  /** Where to cut, in seconds from the start of the timeline. Times outside a clip leave it alone. */
  at: number[];
  /** The clips to cut. */
  clips?: {
    track: TrackId;
    clip: ClipId;
  }[];
  /** Cut every clip on these tracks. */
  tracks?: TrackId[];
}

/** Result of clips.splitAt. */
export type ClipsSplitAtResult = {
  /** The new right-hand pieces, one per cut. */
  pieces: {
    track: TrackId;
    clip: ClipId;
  }[];
};

/** Parameters of clips.crop. */
export interface ClipsCropParams {
  /** Where the stretch starts, in seconds from the start of the timeline. */
  from: number;
  /** Where it ends, in seconds. After `from`. */
  to: number;
  /** The clips to crop. */
  clips?: {
    track: TrackId;
    clip: ClipId;
  }[];
  /** Crop every clip on these tracks. */
  tracks?: TrackId[];
}

/** Result of clips.crop. */
export type ClipsCropResult = {
  /** The clips that were trimmed, as they are now. */
  clips: Clip[];
};

/** Parameters of clips.clear. */
export interface ClipsClearParams {
  /** Where the stretch starts, in seconds from the start of the timeline. */
  from: number;
  /** Where it ends, in seconds. After `from`. */
  to: number;
  /** Clear these tracks only. Default: every track. */
  tracks?: TrackId[];
}

/** Result of clips.clear. */
export type ClipsClearResult = {
  /** How many clips or pieces of clips were removed. */
  removed: number;
};

/** Parameters of clips.link. */
export interface ClipsLinkParams {
  /** Two or more MIDI clips, or two or more audio clips of one file. The first one's content becomes everyone's. */
  clips: {
    track: TrackId;
    clip: ClipId;
  }[];
}

/** Result of clips.link. */
export type ClipsLinkResult = {
  /** The id the linked clips now share. */
  link: string;
  /** Every clip in the link, including ones that were in it before. */
  clips: {
    track: TrackId;
    clip: ClipId;
  }[];
};

/** Parameters of clips.unlink. */
export interface ClipsUnlinkParams {
  /** The clips to unlink. */
  clips: {
    track: TrackId;
    clip: ClipId;
  }[];
}

/** Result of clips.unlink. */
export type ClipsUnlinkResult = {
  /** How many of the listed clips were linked. */
  unlinked: number;
};

/** Parameters of clips.capture. */
export interface ClipsCaptureParams {
  /** The track to capture on. Left out: every track that heard something. */
  track?: TrackId;
}

/** Result of clips.capture. */
export type ClipsCaptureResult = {
  /** The clips made, one a track. */
  clips: {
    track: TrackId;
    clip: ClipId;
  }[];
};

/** Parameters of clips.join. */
export interface ClipsJoinParams {
  /** The track's id. */
  track: TrackId;
  /** The clips to join, at least two. */
  clips: ClipId[];
}

/** Result of clips.join. */
export type ClipsJoinResult = Clip;

/** Parameters of clips.duplicate. */
export interface ClipsDuplicateParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** Where the copy starts, in quarters on the track's clock. */
  start: number;
}

/** Result of clips.duplicate. */
export type ClipsDuplicateResult = Clip;

/** Parameters of clips.repeat. */
export interface ClipsRepeatParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** How many copies. 1 when `until` and `toEnd` are left out too. */
  times?: number;
  /** Fill up to this time, in seconds from the timeline start. */
  until?: number;
  /** Fill up to where the last clip of the project ends. */
  toEnd?: boolean;
}

/** Result of clips.repeat. */
export type ClipsRepeatResult = {
  /** The copies, in order. */
  clips: Clip[];
};

/** Parameters of clips.setLoop. */
export interface ClipsSetLoopParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** Loop length in quarters; 0 turns looping off. */
  loop: number;
}

/** Result of clips.setLoop. */
export type ClipsSetLoopResult = Clip;

/** Parameters of clips.setPattern. */
export interface ClipsSetPatternParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** The pattern text; empty to make the clip an ordinary one again. */
  pattern: string;
  /** Quarters one cycle lasts. Left out: what the clip had before, or one bar of the track's clock. */
  cycle?: number;
}

/** Result of clips.setPattern. */
export type ClipsSetPatternResult = Clip;

/** Parameters of clips.setFades. */
export interface ClipsSetFadesParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** Fade-in in seconds. */
  fadeIn?: number;
  /** Fade-out in seconds. */
  fadeOut?: number;
}

/** Result of clips.setFades. */
export type ClipsSetFadesResult = Clip;

/** Parameters of clips.crossfade. */
export interface ClipsCrossfadeParams {
  /** The track's id. */
  track: TrackId;
  /** The earlier clip's id. */
  clip: ClipId;
  /** Crossfade length in seconds. 0 removes it. */
  seconds?: number;
}

/** Result of clips.crossfade. */
export type ClipsCrossfadeResult = Clip;

/** Parameters of clips.setWarp. */
export interface ClipsSetWarpParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** The markers, in any order. */
  markers: WarpMarker[];
}

/** Result of clips.setWarp. */
export type ClipsSetWarpResult = Clip;

/** Parameters of clips.warpToGrid. */
export interface ClipsWarpToGridParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** Quarters between grid lines (0.25 = sixteenths). */
  grid?: number;
  /** How far each hit moves toward its line, 0 to 1. */
  strength?: number;
  /** 0 finds only strong hits, 1 soft attacks too. */
  sensitivity?: number;
}

/** Result of clips.warpToGrid. */
export type ClipsWarpToGridResult = {
  /** How many hits moved. */
  moved: number;
  clip: Clip;
};

/** Parameters of clips.setGain. */
export interface ClipsSetGainParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** Linear gain, 0 to 8 (1 leaves the sound as it is). */
  gain: number;
}

/** Result of clips.setGain. */
export type ClipsSetGainResult = Clip;

/** Parameters of clips.setFollowTempo. */
export interface ClipsSetFollowTempoParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** true to follow the tempo, false for the source's own speed. */
  on: boolean;
  /** The tempo the source was played at. Left out: the tempo at the clip now, so nothing changes until the tempo does. */
  bpm?: number;
}

/** Result of clips.setFollowTempo. */
export type ClipsSetFollowTempoResult = Clip;

/** Parameters of clips.rename. */
export interface ClipsRenameParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** The new name. */
  name: string;
}

/** Result of clips.rename. */
export type ClipsRenameResult = Clip;

/** Parameters of clips.setMuted. */
export interface ClipsSetMutedParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** True to silence the clip. */
  muted: boolean;
}

/** Result of clips.setMuted. */
export type ClipsSetMutedResult = Clip;

/** Parameters of clips.setColour. */
export interface ClipsSetColourParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** 0 to 5 for one of the theme's six colours, -1 for the track's colour again. */
  colour: number;
}

/** Result of clips.setColour. */
export type ClipsSetColourResult = Clip;

/** Parameters of clips.setLane. */
export interface ClipsSetLaneParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** 0 for the first lane. */
  lane: number;
}

/** Result of clips.setLane. */
export type ClipsSetLaneResult = Clip;

/** Parameters of clips.comp. */
export interface ClipsCompParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** Quarters on the track's clock. Left out: the clip's start. */
  start?: number;
  /** Quarters on the track's clock. Left out: the clip's end. */
  end?: number;
}

/** Result of clips.comp. */
export type ClipsCompResult = {
  /** The piece of the chosen clip now heard over the range. */
  clip: Clip;
  /** Every clip on the track after the edit. */
  clips: Clip[];
};

/** Parameters of clips.setEnvelope. */
export interface ClipsSetEnvelopeParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** The new points, in any order. */
  envelope: GainPoint[];
}

/** Result of clips.setEnvelope. */
export type ClipsSetEnvelopeResult = Clip;

/** Parameters of clips.reverse. */
export interface ClipsReverseParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
}

/** Result of clips.reverse. */
export type ClipsReverseResult = Clip;

/** Parameters of clips.normalize. */
export interface ClipsNormalizeParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** The level to reach, in dBFS. */
  peak?: number;
}

/** Result of clips.normalize. */
export type ClipsNormalizeResult = Clip;

/** Parameters of clips.transients. */
export interface ClipsTransientsParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** 0 finds only strong hits, 1 soft attacks too. */
  sensitivity?: number;
}

/** Result of clips.transients. */
export type ClipsTransientsResult = {
  /** Quarters on the track's clock, in order. */
  transients: number[];
};

/** Parameters of clips.toMidi. */
export interface ClipsToMidiParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** melody (one note at a time), expressive (melody with each note's pitch movement as its own bend) or drums. */
  mode?: "melody" | "expressive" | "drums";
  /** A track that holds notes, to put the clip on. Left out: a new track. */
  toTrack?: TrackId;
  /** 0 keeps only clear, loud notes and strong hits; 1 takes quiet ones too. */
  sensitivity?: number;
}

/** Result of clips.toMidi. */
export type ClipsToMidiResult = {
  /** The track the MIDI clip is on. */
  track: TrackId;
  clip: Clip;
  /** How many notes were written. */
  notes: number;
};

/** Parameters of clips.toTracksByPitch. */
export interface ClipsToTracksByPitchParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
}

/** Result of clips.toTracksByPitch. */
export type ClipsToTracksByPitchResult = {
  /** The new tracks, from the top: the highest pitch first. */
  tracks: TrackId[];
};

/** Parameters of clips.callAndAnswer. */
export interface ClipsCallAndAnswerParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** How long each phrase is: 1 (the default), 2 or 4 bars. */
  bars?: 1 | 2 | 4;
}

/** Result of clips.callAndAnswer. */
export type ClipsCallAndAnswerResult = {
  /** The new track, which plays the answers. */
  track: TrackId;
  /** Its clip. */
  clip: Clip;
};

/** Parameters of clips.fromLooper. */
export interface ClipsFromLooperParams {
  /** The track's id. */
  track: TrackId;
  /** The slot the Looper is in (1 and up). */
  slot: number;
  /** An audio track to put the clip on. Left out: the looper's track if it is an audio track, else a new audio track. */
  toTrack?: TrackId;
  /** Where the clip starts, in quarters on the track's clock. Left out: the bar line at or before the playhead. */
  start?: number;
}

/** Result of clips.fromLooper. */
export type ClipsFromLooperResult = {
  /** The track the clip is on. */
  track: TrackId;
  clip: Clip;
};

/** Parameters of clips.slice. */
export interface ClipsSliceParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** Where to cut, in quarters on the track's clock. Positions outside the clip are skipped. */
  at?: number[];
  /** True to cut at every bar line inside the clip. */
  bars?: boolean;
  /** Cut every so many quarters, on the grid. */
  every?: number;
  /** Without `at`: how readily transients are found, 0 to 1. */
  sensitivity?: number;
}

/** Result of clips.slice. */
export type ClipsSliceResult = {
  /** The pieces, left to right. */
  clips: Clip[];
};

/** Parameters of clips.peaks. */
export interface ClipsPeaksParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** How many pieces. */
  points?: number;
  /** First source frame. Default: the start of the source. */
  from?: number;
  /** Source frame to stop before. Default: the end of the source. */
  to?: number;
}

/** Result of clips.peaks. */
export type ClipsPeaksResult = {
  from: number;
  to: number;
  min: number[];
  max: number[];
};

/** Parameters of ports.register. */
export interface PortsRegisterParams {
  /** The port's id, unique in this session. */
  id: string;
  /** A display name. Default: the id. */
  name?: string;
  /** Default 40. */
  rateHz?: number;
  /** Default 0. */
  latencyMs?: number;
  /** Default 120. */
  leadMs?: number;
  /** Receive the frames of the tracks routed to this other port as well, e.g. a visualizer next to a driver. */
  mirror?: string;
}

/** Result of ports.register. */
export type PortsRegisterResult = Port;

/** Parameters of ports.unregister. */
export interface PortsUnregisterParams {
  /** The port's id. */
  id: string;
}

/** Result of ports.unregister. */
export type PortsUnregisterResult = {
  removed: string;
};

/** Result of ports.list. */
export type PortsListResult = {
  ports: Port[];
};

/** Parameters of signals.registerType. */
export interface SignalsRegisterTypeParams {
  /** The type's id; use your extension id as a prefix, e.g. org.example.dmx/light. */
  id: string;
  /** A display name, also the base of new tracks' names. */
  name: string;
  /** Port for new tracks. */
  port?: string;
  /** Loop length for new tracks in quarters; 0 for none. */
  loop?: number;
  /** Template lanes for new tracks. */
  lanes: SignalLane[];
  /** Mixer controls for tracks of this type, kept as declared. */
  controls?: unknown[];
}

/** Result of signals.registerType. */
export type SignalsRegisterTypeResult = TrackType;

/** Result of signals.listTypes. */
export type SignalsListTypesResult = {
  types: TrackType[];
};

/** Parameters of signals.get. */
export interface SignalsGetParams {
  /** A signal track's id. */
  track: TrackId;
}

/** Result of signals.get. */
export type SignalsGetResult = SignalTrack;

/** Parameters of signals.set. */
export interface SignalsSetParams {
  /** A signal track's id. */
  track: TrackId;
  /** Output port id; "" for none. */
  port?: string;
  /** Repeat every this many quarters; 0 plays once. */
  loop?: number;
  /** Every lane, replacing the current ones. */
  lanes?: SignalLane[];
}

/** Result of signals.set. */
export type SignalsSetResult = SignalTrack;

/** Parameters of signals.setLane. */
export interface SignalsSetLaneParams {
  /** A signal track's id. */
  track: TrackId;
  /** The lane; an existing lane with the same id is replaced. */
  lane: SignalLane;
}

/** Result of signals.setLane. */
export type SignalsSetLaneResult = SignalLane;

/** Parameters of project.preload. */
export interface ProjectPreloadParams {
  /** The folder or file, as for project.open. */
  path: string;
}

/** Result of project.preload. */
export type ProjectPreloadResult = PreloadState;

/** Result of show.get. */
export type ShowGetResult = ShowState;

/** Parameters of show.set. */
export interface ShowSetParams {
  /** True to lock structural edits. */
  safe: boolean;
}

/** Result of show.set. */
export type ShowSetResult = ShowState;

/** Parameters of bus.post. */
export interface BusPostParams {
  /** What the message is about; use your extension id, or id/something. */
  topic: string;
  /** Anything JSON. */
  data?: unknown;
}

/** Result of bus.post. */
export type BusPostResult = {
  /** How many connections it went to. */
  delivered: number;
};

/** Parameters of clips.setControls. */
export interface ClipsSetControlsParams {
  /** The track's id. */
  track: TrackId;
  /** The clip's id. */
  clip: ClipId;
  /** The new points, in any order. */
  controls: ControllerPoint[];
}

/** Result of clips.setControls. */
export type ClipsSetControlsResult = Clip;

/** Result of markers.list. */
export type MarkersListResult = MarkerList;

/** Parameters of markers.add. */
export interface MarkersAddParams {
  /** Seconds from the start. */
  seconds: number;
  /** Shown in the markers lane. */
  name?: string;
  /** Index into the theme's clock colours; null or left out for the default. */
  colour?: number | null;
  /** Its end marker, in seconds, after the marker (its section and cue end there); left out for none. */
  end?: number | null;
}

/** Result of markers.add. */
export type MarkersAddResult = Marker;

/** Parameters of markers.writeForm. */
export interface MarkersWriteFormParams {
  /** The sections, for example `Intro 4 | Verse 8 | Chorus 8`. */
  text: string;
  /** The clock whose bars are counted. The first clock when left out. */
  clock?: ClockId;
  /** Seconds from the start where the form begins; it starts on the bar line at or after this. Default 0. */
  at?: number;
  /** `true` also removes the markers after the end of the form, so a changed form replaces the old one whole. Default `false`: only markers inside the stretch the form covers go. */
  replace?: boolean;
}

/** Result of markers.writeForm. */
export type MarkersWriteFormResult = {
  clock: ClockId;
  /** The new markers in order, the End marker last. */
  markers: Marker[];
};

/** Parameters of markers.fromClips. */
export interface MarkersFromClipsParams {
  /** The clock whose bars are counted. The first clock when left out. */
  clock?: ClockId;
}

/** Result of markers.fromClips. */
export type MarkersFromClipsResult = {
  clock: ClockId;
  /** The new markers in order. */
  markers: Marker[];
};

/** Parameters of markers.nameByParts. */
export interface MarkersNameByPartsParams {
  /** The clock whose bars are counted. The first clock when left out. */
  clock?: ClockId;
}

/** Result of markers.nameByParts. */
export type MarkersNameByPartsResult = {
  clock: ClockId;
  /** The markers that were renamed, in order. */
  markers: Marker[];
};

/** Parameters of markers.form. */
export interface MarkersFormParams {
  /** The clock whose bars are counted. The first clock when left out. */
  clock?: ClockId;
}

/** Result of markers.form. */
export type MarkersFormResult = {
  clock: ClockId;
  /** The form, sections separated by ` | `. */
  text: string;
  /** Where the first marker is, in seconds; 0 when there are none. */
  at: number;
};

/** Parameters of markers.outline. */
export interface MarkersOutlineParams {
  /** The clock whose bars and chords to read. Default: the first clock. */
  clock?: ClockId;
}

/** Result of markers.outline. */
export type MarkersOutlineResult = {
  clock: ClockId;
  sections: Array<{
    /** The marker the section starts at; null for what lies before the first marker. */
    marker: MarkerId | null;
    /** The marker's name; empty without a marker. */
    name: string;
    /** Where it starts, in seconds. */
    from: number;
    /** Where it ends, in seconds. */
    to: number;
    /** Its first bar, counted from 1. */
    bar: number;
    /** How many bars it touches. */
    bars: number;
    /** The chords in it, bar by bar. */
    chords: string;
    /** The tracks that sound in it. */
    tracks: TrackId[];
    /** How hard it is played: the mean velocity of the notes that start in it, to three places. Left out when no note does. Compare the sections to see whether the verses sit under the choruses (`markers.dynamicsByName`). */
    level?: number;
  }>;
  /** The outline as text, one line a section. */
  text: string;
  /** The style the song is played in, told by its drums: the one whose stock beat names a drum clip on the clock (see `clips.partsFromChords`). Left out when no drum clip is named for a style's beat. `project.restyle` changes it. */
  style?: "rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight";
};

/** Parameters of markers.update. */
export interface MarkersUpdateParams {
  /** The marker. */
  id: MarkerId;
  /** New name. */
  name?: string;
  /** New time, seconds from the start. */
  seconds?: number;
  /** Index into the theme's clock colours; null for the default. */
  colour?: number | null;
  /** Its end marker, in seconds, after the marker; null removes it. Left out on update, the end moves with the marker. */
  end?: number | null;
}

/** Result of markers.update. */
export type MarkersUpdateResult = Marker;

/** Parameters of markers.remove. */
export interface MarkersRemoveParams {
  /** The marker. */
  id: MarkerId;
}

/** Result of markers.remove. */
export type MarkersRemoveResult = {
  removed: MarkerId;
};

/** Parameters of markers.duplicateSection. */
export interface MarkersDuplicateSectionParams {
  /** The marker the section starts at. */
  id: MarkerId;
}

/** Result of markers.duplicateSection. */
export type MarkersDuplicateSectionResult = {
  marker: Marker;
  /** Where the section starts, in seconds. */
  from: number;
  /** How long the section is, in seconds. */
  length: number;
};

/** Parameters of markers.fillSections. */
export interface MarkersFillSectionsParams {
  /** The marker the section starts at. */
  id: MarkerId;
}

/** Result of markers.fillSections. */
export type MarkersFillSectionsResult = {
  /** How many other sections were filled. */
  sections: number;
  marker: Marker;
};

/** Parameters of markers.transposeSection. */
export interface MarkersTransposeSectionParams {
  /** The marker the section starts at. */
  id: MarkerId;
  /** How far to move, -24 to 24, not 0. */
  semitones: number;
  /** Move the key too over the section, on every clock that has one: a key change at the section's start and one back at its end (the clock's own key when the section starts the song). The app's menu does. Default false. */
  key?: boolean;
  /** Move everything from the marker to the end of the song, not only its section. Default false. */
  toEnd?: boolean;
  /** Move only these tracks' notes, and leave the chords and keys alone. Left out: every pitched MIDI track, and the chords. */
  tracks?: TrackId[];
}

/** Result of markers.transposeSection. */
export type MarkersTransposeSectionResult = {
  /** How many clips had notes moved. */
  clips: number;
  marker: Marker;
};

/** Parameters of markers.fadeSection. */
export interface MarkersFadeSectionParams {
  /** The marker the section starts at. */
  id: MarkerId;
  /** Default out. */
  direction?: "out" | "in";
}

/** Result of markers.fadeSection. */
export type MarkersFadeSectionResult = {
  /** How many groups and tracks got the fade. */
  strips: number;
  marker: Marker;
};

/** Result of markers.fadeOutEnding. */
export type MarkersFadeOutEndingResult = {
  /** How many groups and tracks got the fade. */
  strips: number;
  marker: Marker;
};

/** Parameters of markers.repeatLifted. */
export interface MarkersRepeatLiftedParams {
  /** The marker of the section to repeat. Left out: the last section named Chorus, Refrain or Hook. */
  id?: MarkerId;
  /** How far up the repeat and what follows go. Default 2, a whole tone. */
  semitones?: number;
}

/** Result of markers.repeatLifted. */
export type MarkersRepeatLiftedResult = {
  /** How many clips were transposed. */
  clips: number;
  /** The repeat's marker. */
  marker: Marker;
};

/** Parameters of markers.addIntro. */
export interface MarkersAddIntroParams {
  /** How many bars the intro takes. Default 4. */
  bars?: number;
}

/** Result of markers.addIntro. */
export type MarkersAddIntroResult = {
  marker: Marker;
  /** The tracks that rest in the intro. */
  out: TrackId[];
};

/** Parameters of markers.addBridge. */
export interface MarkersAddBridgeParams {
  /** The marker the bridge leads into. Left out: the last marker named Chorus, Refrain or Hook. */
  before?: MarkerId;
  /** How long the bridge is. Default 8. */
  bars?: 4 | 8 | 16;
  /** The feel the bridge's parts are played in, as on `clips.partsFromChords`. Left out, the bridge is played the way the song's drums already play: a song sketched as a swing tune (`project.fromChart` with `style: swing`) has a drum clip named Ride swing, so its bridge gets the ride, a chord on every beat and a walking bass too. A song whose drum clips carry no stock beat's name gets `rock`. */
  style?: "rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight";
}

/** Result of markers.addBridge. */
export type MarkersAddBridgeResult = {
  /** The bridge's marker. */
  marker: Marker;
  /** The chords written, bar by bar, by their places in the key. */
  chords: string;
  /** What was written, one entry per track. */
  clips: Array<{
    track: TrackId;
    part: "chords" | "arpeggio" | "melody" | "strum" | "line" | "bassFifths" | "beat" | "offbeat" | "stabs" | "bass" | "bassOctaves" | "bassWalk" | "afterbeats";
    clip: Clip;
  }>;
};

/** Parameters of markers.addPreChorus. */
export interface MarkersAddPreChorusParams {
  /** How long each pre-chorus is. Default 4. */
  bars?: 2 | 4;
  /** The feel the parts are played in, as on `markers.addBridge`. Left out, the style the song's drums already play, else `rock`. */
  style?: "rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight";
}

/** Result of markers.addPreChorus. */
export type MarkersAddPreChorusResult = {
  /** The chords of the first pre-chorus, bar by bar, by their places in the key. */
  chords: string;
  /** What was written, one entry per track. */
  clips: Array<{
    track: TrackId;
    part: "chords" | "arpeggio" | "melody" | "strum" | "line" | "bassFifths" | "beat" | "offbeat" | "stabs" | "bass" | "bassOctaves" | "bassWalk" | "afterbeats";
    clip: Clip;
  }>;
  /** The new markers, in song order. */
  markers: Marker[];
};

/** Parameters of markers.addSolo. */
export interface MarkersAddSoloParams {
  /** The marker the solo leads into. Left out: the last marker named Chorus, Refrain or Hook. */
  before?: MarkerId;
  /** The feel the solo's parts are played in, as on `markers.addBridge`. Left out, the style the song's drums already play, else `rock`. */
  style?: "rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight";
}

/** Result of markers.addSolo. */
export type MarkersAddSoloResult = {
  /** The solo's marker. */
  marker: Marker;
  /** The chords written, bar by bar, by name. */
  chords: string;
  /** What was written, one entry per track. */
  clips: Array<{
    track: TrackId;
    part: "chords" | "arpeggio" | "melody" | "strum" | "line" | "bassFifths" | "beat" | "offbeat" | "stabs" | "bass" | "bassOctaves" | "bassWalk" | "afterbeats";
    clip: Clip;
  }>;
};

/** Parameters of markers.solo. */
export interface MarkersSoloParams {
  /** The marker the section starts at. */
  id: MarkerId;
  /** The track that plays the solo. Left out: the track named for the tune, else the highest part in the section. */
  track?: TrackId;
  /** Which of the eight tunes, 0 to 7. 5 when left out (the melody sketch uses 0). */
  variation?: number;
}

/** Result of markers.solo. */
export type MarkersSoloResult = {
  /** The track that got the solo. */
  track: TrackId;
  clip: Clip;
  marker: Marker;
  /** The tracks that were carrying a tune in the section and rest there now. */
  rests: TrackId[];
};

/** Parameters of markers.muteTrack. */
export interface MarkersMuteTrackParams {
  /** The marker the section starts at. */
  id: MarkerId;
  /** The track to silence in the section. */
  track: TrackId;
  /** false brings the track back in the section. Default true. */
  muted?: boolean;
}

/** Result of markers.muteTrack. */
export type MarkersMuteTrackResult = {
  /** How many clips were muted or unmuted. */
  clips: number;
  marker: Marker;
};

/** Parameters of markers.breakDown. */
export interface MarkersBreakDownParams {
  /** The marker the section starts at. */
  id: MarkerId;
  /** Which parts go on playing. */
  keep: "drums" | "rhythm" | "noDrums" | "all";
}

/** Result of markers.breakDown. */
export type MarkersBreakDownResult = {
  /** How many clips were muted or unmuted. */
  clips: number;
  marker: Marker;
};

/** Parameters of markers.stagger. */
export interface MarkersStaggerParams {
  /** The marker the section starts at. */
  id: MarkerId;
  /** `in` (the default) or `out`. */
  direction?: "in" | "out";
}

/** Result of markers.stagger. */
export type MarkersStaggerResult = {
  /** How many pieces were muted. */
  clips: number;
  marker: Marker;
};

/** Parameters of markers.drumFeel. */
export interface MarkersDrumFeelParams {
  /** The marker the section starts at. */
  id: MarkerId;
  /** `half` (the default), `double`, `simple` or `ride`. */
  feel?: "half" | "double" | "simple" | "ride";
}

/** Result of markers.drumFeel. */
export type MarkersDrumFeelResult = {
  /** How many drum clips were changed. */
  clips: number;
  marker: Marker;
};

/** Parameters of markers.removeSection. */
export interface MarkersRemoveSectionParams {
  /** The marker the section starts at. */
  id: MarkerId;
}

/** Result of markers.removeSection. */
export type MarkersRemoveSectionResult = {
  removed: MarkerId;
  /** Where the section started, in seconds. */
  from: number;
  /** How long the section was, in seconds. */
  length: number;
};

/** Parameters of markers.moveSection. */
export interface MarkersMoveSectionParams {
  /** The marker the section starts at. */
  id: MarkerId;
  /** Which neighbour to swap with. Default `later`. */
  direction?: "later" | "earlier";
}

/** Result of markers.moveSection. */
export type MarkersMoveSectionResult = {
  /** The marker, where its section starts now. */
  marker: Marker;
};

/** Parameters of markers.resizeSection. */
export interface MarkersResizeSectionParams {
  /** The marker the section starts at. */
  id: MarkerId;
  /** `double` (the default) or `half`. */
  length?: "double" | "half";
}

/** Result of markers.resizeSection. */
export type MarkersResizeSectionResult = {
  /** The section's marker. */
  marker: Marker;
  /** Where the section starts, in seconds. */
  from: number;
  /** How long the section is now, in seconds. */
  length: number;
};

/** Parameters of markers.insertSection. */
export interface MarkersInsertSectionParams {
  /** The marker the new section goes in front of. */
  before: MarkerId;
  /** How long the new section is. Default 4. */
  bars?: number;
  /** The new marker's name. Default `Section`. */
  name?: string;
}

/** Result of markers.insertSection. */
export type MarkersInsertSectionResult = {
  /** The new marker. */
  marker: Marker;
  /** Where the section starts, in seconds. */
  from: number;
  /** How long the new section is, in seconds. */
  length: number;
};

/** Parameters of markers.breakBefore. */
export interface MarkersBreakBeforeParams {
  /** The marker the break leads into. */
  id: MarkerId;
  /** How much goes silent: the last `bar`, the last `beat`, or with `stop` the last bar after its first beat. Default bar. */
  length?: "beat" | "bar" | "stop";
  /** What stops. Default all. */
  tracks?: "all" | "drums" | "others";
}

/** Result of markers.breakBefore. */
export type MarkersBreakBeforeResult = {
  removed: number;
  marker: Marker;
};

/** Parameters of markers.fillBefore. */
export interface MarkersFillBeforeParams {
  /** The marker the fill leads into. Left out: every marker after the start. */
  id?: MarkerId;
  /** The drum track. Left out: the first trigger track or track with the Drum Machine. */
  track?: TrackId;
  /** Which fill. Left out: they take turns in this order. */
  fill?: "snareRoll" | "tomRun" | "buildUp" | "lastBeat";
}

/** Result of markers.fillBefore. */
export type MarkersFillBeforeResult = {
  /** The drum track the fills went on. */
  track: TrackId;
  /** The fills, one pattern clip each, in order. */
  clips: Clip[];
};

/** Parameters of markers.crash. */
export interface MarkersCrashParams {
  /** The marker whose section starts with the crash. Left out: every marker where the drums play on the first beat. */
  id?: MarkerId;
  /** The drum track. Left out: the first trigger track or track with the Drum Machine. */
  track?: TrackId;
}

/** Result of markers.crash. */
export type MarkersCrashResult = {
  /** The drum track the crashes went on; null when none was written. */
  track: string | null;
  /** The one-beat clips written, in order. */
  clips: Clip[];
};

/** Parameters of markers.turnaround. */
export interface MarkersTurnaroundParams {
  /** The marker the section starts at. */
  id: MarkerId;
  /** Move the notes the parts play in that bar onto the new chord. Default true. */
  fit?: boolean;
}

/** Result of markers.turnaround. */
export type MarkersTurnaroundResult = {
  /** The chord written, by name. */
  chord: string;
  /** Where it starts, in quarters of the clock. */
  at: number;
  /** How many notes were moved onto it. */
  notes: number;
  marker: Marker;
};

/** Parameters of markers.setChords. */
export interface MarkersSetChordsParams {
  /** The marker the section starts at. */
  id: MarkerId;
  /** The progression, bar by bar. It repeats until the section is full. */
  chords: string;
  /** Move the notes the pitched parts play in the section onto the new chords. Default true. */
  fit?: boolean;
}

/** Result of markers.setChords. */
export type MarkersSetChordsResult = {
  /** Every bar of the section as written. */
  chords: string;
  /** How many notes were moved onto the new chords. */
  notes: number;
  marker: Marker;
};

/** Parameters of markers.pickup. */
export interface MarkersPickupParams {
  /** The marker the section starts at. */
  id: MarkerId;
  /** The pitched MIDI track that plays the pickup. */
  track: TrackId;
}

/** Result of markers.pickup. */
export type MarkersPickupResult = {
  track: TrackId;
  /** The new clip with the three notes. */
  clip: Clip;
  marker: Marker;
};

/** Parameters of markers.buildInto. */
export interface MarkersBuildIntoParams {
  /** The marker the build leads into. */
  id: MarkerId;
  /** How many bars the build takes. Default 1. */
  bars?: number;
}

/** Result of markers.buildInto. */
export type MarkersBuildIntoResult = {
  notes: number;
  marker: Marker;
};

/** Parameters of markers.scaleVelocities. */
export interface MarkersScaleVelocitiesParams {
  /** The marker the section starts at. */
  id: MarkerId;
  /** What each velocity is multiplied by: under 1 softer, over 1 louder. */
  factor: number;
}

/** Result of markers.scaleVelocities. */
export type MarkersScaleVelocitiesResult = {
  notes: number;
  marker: Marker;
};

/** Parameters of markers.doubleOctave. */
export interface MarkersDoubleOctaveParams {
  /** The marker the section starts at. */
  id: MarkerId;
  /** Only these tracks are doubled. Left out, every pitched MIDI track whose notes in the section average C3 (48) or higher, so the bass stays single. */
  tracks?: TrackId[];
}

/** Result of markers.doubleOctave. */
export type MarkersDoubleOctaveResult = {
  /** How many notes were added. */
  notes: number;
  marker: Marker;
};

/** Parameters of markers.swapParts. */
export interface MarkersSwapPartsParams {
  /** The marker the section starts at. */
  id: MarkerId;
  /** One of the two tracks. */
  track: TrackId;
  /** The track it trades with. */
  with: TrackId;
}

/** Result of markers.swapParts. */
export type MarkersSwapPartsResult = {
  /** How many clips changed tracks. */
  clips: number;
  marker: Marker;
};

/** Parameters of markers.turnChords. */
export interface MarkersTurnChordsParams {
  /** The marker the section starts at. */
  id: MarkerId;
  /** `up`, `down`, `smooth`, `open` or `close`. Default `up`. */
  direction?: "up" | "down" | "smooth" | "open" | "close";
  /** Only these tracks. Left out, every pitched MIDI track. */
  tracks?: TrackId[];
}

/** Result of markers.turnChords. */
export type MarkersTurnChordsResult = {
  /** How many notes moved. */
  notes: number;
  marker: Marker;
};

/** Parameters of markers.sketchSong. */
export interface MarkersSketchSongParams {
  /** The marker the section starts at. */
  id: MarkerId;
  /** The layout of the song. Default song. */
  form?: "song" | "long" | "dance";
  /** A layout of your own in place of `form`: the names of the sections in order, 2 to 24 of them. Parts sit out by the word each name starts with, as `markers.arrangeByName` reads them. */
  sections?: string[];
}

/** Result of markers.sketchSong. */
export type MarkersSketchSongResult = {
  /** The sections' markers, in order. */
  markers: Marker[];
};

/** Result of markers.arrangeByName. */
export type MarkersArrangeByNameResult = {
  /** How many clips or pieces were muted. */
  clips: number;
  /** The sections that changed, in song order. */
  sections: {
    marker: MarkerId;
    name: string;
    /** The tracks that now sit out in the section. */
    out: TrackId[];
  }[];
};

/** Result of markers.dynamicsByName. */
export type MarkersDynamicsByNameResult = {
  /** How many notes changed. */
  notes: number;
  /** The sections that changed, in song order. */
  sections: {
    marker: MarkerId;
    name: string;
    /** What the section's velocities were multiplied by. */
    gain: number;
  }[];
};

/** Result of markers.varyByName. */
export type MarkersVaryByNameResult = {
  /** The changes made, one row each. */
  sections: Array<{
    marker: MarkerId;
    /** The section's name. */
    name: string;
    change: "simpleDrums" | "turnedChords" | "rideCymbal" | "stop" | "doubled";
  }>;
};

/** Parameters of mixer.controls. */
export interface MixerControlsParams {
  /** The strip. */
  strip: StripId;
}

/** Result of mixer.controls. */
export type MixerControlsResult = StripControls;

/** Parameters of mixer.setControl. */
export interface MixerSetControlParams {
  /** The strip. */
  strip: StripId;
  /** The control's id, from mixer.controls. */
  control: string;
  /** The new value, in the control's range (toggles: min or max). */
  value: number;
}

/** Result of mixer.setControl. */
export type MixerSetControlResult = StripControls;

/** Parameters of mixer.pinControl. */
export interface MixerPinControlParams {
  /** The strip. */
  strip: StripId;
  /** The control. */
  control: ControlSpec;
}

/** Result of mixer.pinControl. */
export type MixerPinControlResult = StripControls;

/** Parameters of mixer.unpinControl. */
export interface MixerUnpinControlParams {
  /** The strip. */
  strip: StripId;
  /** The control's id, from mixer.controls. */
  control: string;
}

/** Result of mixer.unpinControl. */
export type MixerUnpinControlResult = StripControls;

/** Parameters of mixer.declareControls. */
export interface MixerDeclareControlsParams {
  /** The strip. */
  strip: StripId;
  /** The controls, first fader is the main one unless one says main. */
  controls: ControlSpec[];
}

/** Result of mixer.declareControls. */
export type MixerDeclareControlsResult = StripControls;

/** Result of mixer.groups. */
export type MixerGroupsResult = {
  groups: Group[];
};

/** Parameters of mixer.addGroup. */
export interface MixerAddGroupParams {
  /** Shown on its strip. */
  name?: string;
  /** sum (default): the children's audio runs through the group's effects and fader. vca: no audio of its own; its fader scales the children. link: a vca group with link on, so the children move together. */
  kind?: "sum" | "vca" | "link";
  /** Tracks and groups to put in it. */
  members?: StripId[];
}

/** Result of mixer.addGroup. */
export type MixerAddGroupResult = Group;

/** Parameters of mixer.updateGroup. */
export interface MixerUpdateGroupParams {
  /** The group. */
  group: GroupId;
  /** New name. */
  name?: string;
  /** Its children: listed strips move in, others move out to where the group goes. */
  members?: StripId[];
  /** Fader, linear 0 to 4. */
  gain?: number;
  /** Mute the group (and so everything inside). */
  muted?: boolean;
  /** 0 to 5. */
  colour?: number;
  /** sum or vca. */
  kind?: "sum" | "vca";
  /** Children move together. */
  link?: boolean;
  /** Where it goes. */
  output?: Output;
  /** Signal port for signal tracks inside that have none; empty for none. */
  port?: string;
  /** -1 to 1 (sum groups). */
  pan?: number;
  /** 0 to 1: scales the level lanes of signal tracks inside. */
  intensity?: number;
}

/** Result of mixer.updateGroup. */
export type MixerUpdateGroupResult = Group;

/** Parameters of mixer.duplicateGroup. */
export interface MixerDuplicateGroupParams {
  /** The group. */
  group: GroupId;
  /** False for the same tracks with no clips. Default true. */
  clips?: boolean;
}

/** Result of mixer.duplicateGroup. */
export type MixerDuplicateGroupResult = Group;

/** Parameters of mixer.removeGroup. */
export interface MixerRemoveGroupParams {
  /** The group. */
  group: GroupId;
}

/** Result of mixer.removeGroup. */
export type MixerRemoveGroupResult = {
  removed: boolean;
};

/** Parameters of mixer.learn. */
export interface MixerLearnParams {
  /** The strip; leave out to cancel learning. */
  strip?: StripId;
  /** The control's id, from mixer.controls. */
  control?: string;
}

/** Result of mixer.learn. */
export type MixerLearnResult = {
  learning: boolean;
  strip?: StripId;
  control?: string;
};

/** Parameters of mixer.oscControl. */
export interface MixerOscControlParams {
  /** The OSC address, starting with a slash. */
  address: string;
  /** Where the fader is, from 0 to 1. A button sends 1 for down and 0 for up. */
  value?: number;
}

/** Result of mixer.oscControl. */
export type MixerOscControlResult = {
  address: string;
  /** A control was waiting and now follows this address. */
  learned: boolean;
  /** A control that follows this address moved. */
  moved: boolean;
};

/** Parameters of mixer.unlearn. */
export interface MixerUnlearnParams {
  /** The strip. */
  strip: StripId;
  /** The control's id, from mixer.controls. */
  control: string;
}

/** Result of mixer.unlearn. */
export type MixerUnlearnResult = StripControls;

/** Result of mixer.meters. */
export type MixerMetersResult = Meters;

/** Parameters of mixer.resetMeters. */
export interface MixerResetMetersParams {
  /** Only this one: "mix" for the mix outputs, or a sum group's id. Leave out for every meter. */
  strip?: StripId;
}

/** Result of mixer.resetMeters. */
export type MixerResetMetersResult = {
  reset: boolean;
};

/** Parameters of mixer.loudness. */
export interface MixerLoudnessParams {
  /** "mix" (the default) for the mix outputs, or a sum group's id ("master" is the main group). */
  strip?: StripId;
}

/** Result of mixer.loudness. */
export type MixerLoudnessResult = {
  /** "mix" or the group's id. */
  strip: string;
  loudness: LoudnessMeter;
};

/** Parameters of mixer.spectrum. */
export interface MixerSpectrumParams {
  /** "mix" (the default) for the mix outputs, a sum group's id or a track's id. */
  strip?: StripId;
  /** How many bands, 8 to 256 (other values are brought into that range). */
  bands?: number;
}

/** Result of mixer.spectrum. */
export type MixerSpectrumResult = {
  /** "mix" or the group's id. */
  strip: string;
  /** The engine's sample rate, Hz. */
  sampleRate: number;
  /** The centre of each band, Hz, low to high. */
  frequencies: number[];
  /** The level of each band, dBFS (-120 for nothing). */
  levels: number[];
};

/** Parameters of mixer.setSlotBypass. */
export interface MixerSetSlotBypassParams {
  /** The track, bus or "master". */
  strip: StripId;
  /** Track slots 0 (instrument) and up, bus slots 0 and up. */
  slot: number;
  /** True to bypass. */
  bypass: boolean;
}

/** Result of mixer.setSlotBypass. */
export type MixerSetSlotBypassResult = Strip;

/** Parameters of mixer.setSlotMix. */
export interface MixerSetSlotMixParams {
  /** The track, bus or "master". */
  strip: StripId;
  /** Track slots 0 (instrument) and up, bus slots 0 and up. */
  slot: number;
  /** 0 (dry: the effect's input) to 1 (wet: its output, the default). */
  mix: number;
}

/** Result of mixer.setSlotMix. */
export type MixerSetSlotMixResult = Strip;

/** Parameters of mixer.setSlotSidechain. */
export interface MixerSetSlotSidechainParams {
  /** The track, bus or "master". */
  strip: StripId;
  /** Track slots 0 (instrument) and up, bus slots 0 and up. */
  slot: number;
  /** The id of the track to listen to, "in:N" for audio input N, or "" for none. */
  source: string;
}

/** Result of mixer.setSlotSidechain. */
export type MixerSetSlotSidechainResult = Strip;

/** Parameters of mixer.moveSlot. */
export interface MixerMoveSlotParams {
  /** The track, bus or "master". */
  strip: StripId;
  /** The slot to move. */
  from: number;
  /** Where it goes; the slots between shift over. */
  to: number;
}

/** Result of mixer.moveSlot. */
export type MixerMoveSlotResult = Strip;

/** Parameters of mixer.removeSlot. */
export interface MixerRemoveSlotParams {
  /** The track, bus or "master". */
  strip: StripId;
  /** The slot to take out: 1 and up on tracks, 0 and up on buses. */
  slot: number;
}

/** Result of mixer.removeSlot. */
export type MixerRemoveSlotResult = Strip;

/** Result of mixer.modulatorTypes. */
export type MixerModulatorTypesResult = {
  types: ModulatorType[];
};

/** Parameters of mixer.modulators. */
export interface MixerModulatorsParams {
  /** The track or group. */
  strip: StripId;
}

/** Result of mixer.modulators. */
export type MixerModulatorsResult = Modulators;

/** Parameters of mixer.setModulators. */
export interface MixerSetModulatorsParams {
  /** The track or group. */
  strip: StripId;
  /** The modulators, in order. */
  modulators: Array<{
    /** "m1", "m2", ...; never reused on the strip. Leave it out of mixer.setModulators for a new modulator. */
    id?: string;
    /** lfo: a repeating shape. random: a new value every cycle. steps: a step sequencer on the strip's clock. envelope: attack, decay, sustain, release from the track's notes. follower: the level of a track or group. signal: a 0 to 1 input, set by hand or following a signal track's curve lane. */
    type: "lfo" | "random" | "steps" | "envelope" | "follower" | "signal";
    /** Shown in place of the type and number. */
    name?: string;
    /** steps: how many. */
    steps?: number;
    /** Settings that differ from their defaults, by id; mixer.modulatorTypes lists each type's settings with ranges and defaults. Every type has on (0 or 1) and depth (0 to 1). */
    settings?: Record<string, unknown>;
    /** follower: the id of the track or group it listens to ("" or left out: its own strip). signal: "TRACK:LANE", a curve lane of a signal track to follow (left out: the value setting). */
    source?: string;
    /** What it moves. One route per target. */
    routes?: ModulatorRoute[];
  }>;
}

/** Result of mixer.setModulators. */
export type MixerSetModulatorsResult = Modulators;

/** Parameters of mixer.addModulator. */
export interface MixerAddModulatorParams {
  /** The track or group. */
  strip: StripId;
  /** lfo, random, steps, envelope, follower or signal. */
  type: string;
  /** A name to show. */
  name?: string;
  /** follower: the track or group to listen to. signal: "TRACK:LANE" to follow. */
  source?: string;
}

/** Result of mixer.addModulator. */
export type MixerAddModulatorResult = Modulators;

/** Parameters of mixer.removeModulator. */
export interface MixerRemoveModulatorParams {
  /** The track or group. */
  strip: StripId;
  /** The modulator's id, as in mixer.modulators. */
  id: string;
}

/** Result of mixer.removeModulator. */
export type MixerRemoveModulatorResult = Modulators;

/** Parameters of mixer.setModulatorSetting. */
export interface MixerSetModulatorSettingParams {
  /** The track or group. */
  strip: StripId;
  /** The modulator's id, as in mixer.modulators. */
  id: string;
  /** The setting's id: on, depth, rate, division, shape, s1... */
  setting: string;
  /** Kept within the setting's range. */
  value: number;
}

/** Result of mixer.setModulatorSetting. */
export type MixerSetModulatorSettingResult = Modulators;

/** Parameters of mixer.routeModulator. */
export interface MixerRouteModulatorParams {
  /** The track or group. */
  strip: StripId;
  /** The modulator's id, as in mixer.modulators. */
  id: string;
  /** gain, pan, send:N, param:SLOT:ID or intensity:GROUP. */
  target: string;
  /** -1 to 1; 0 removes the route. */
  amount: number;
}

/** Result of mixer.routeModulator. */
export type MixerRouteModulatorResult = Modulators;

/** Result of kinds.list. */
export type KindsListResult = {
  kinds: TrackKindInfo[];
};

/** Parameters of kinds.get. */
export interface KindsGetParams {
  /** The kind's id. */
  kind: TrackKind;
}

/** Result of kinds.get. */
export type KindsGetResult = TrackKindInfo;

/** Parameters of kinds.register. */
export interface KindsRegisterParams {
  /** The kind, as in a package's signalbox-kind.json. */
  kind: TrackKindPackage;
}

/** Result of kinds.register. */
export type KindsRegisterResult = TrackKindInfo;

/** Parameters of kinds.unregister. */
export interface KindsUnregisterParams {
  /** The kind's id. */
  kind: TrackKind;
}

/** Result of kinds.unregister. */
export type KindsUnregisterResult = {
  removed: string;
};

/** Parameters of kinds.setEnabled. */
export interface KindsSetEnabledParams {
  /** The kind's id. */
  kind: TrackKind;
  /** True to offer it. */
  enabled: boolean;
}

/** Result of kinds.setEnabled. */
export type KindsSetEnabledResult = TrackKindInfo;

/** Result of kinds.reload. */
export type KindsReloadResult = {
  /** The folder read, empty when there is none. */
  folder: string;
  kinds: TrackKindInfo[];
  /** Packages that could not be read, and why. */
  errors: string[];
};

/** Parameters of library.list. */
export interface LibraryListParams {
  /** Only items of this type. */
  type?: "extension" | "kind" | "signal-type" | "module" | "theme" | "layout";
}

/** Result of library.list. */
export type LibraryListResult = {
  items: LibraryItem[];
  /** The user's folders for each, empty when there is none. */
  folders: {
    kinds: string;
    modules: string;
    themes: string;
    layouts: string;
  };
};

/** Parameters of library.setEnabled. */
export interface LibrarySetEnabledParams {
  /** The item's id from library.list. */
  item: LibraryItemId;
  /** True to turn it on. */
  enabled: boolean;
}

/** Result of library.setEnabled. */
export type LibrarySetEnabledResult = {
  item: LibraryItem | null;
};

/** Parameters of library.reload. */
export interface LibraryReloadParams {
  /** The item's id from library.list; leave out for every folder. */
  item?: LibraryItemId;
}

/** Result of library.reload. */
export type LibraryReloadResult = {
  item: LibraryItem | null;
  /** Packages that could not be read, and why. */
  errors: string[];
};

/** Parameters of library.remove. */
export interface LibraryRemoveParams {
  /** The item's id from library.list. */
  item: LibraryItemId;
}

/** Result of library.remove. */
export type LibraryRemoveResult = {
  removed: LibraryItemId;
  /** Where the files went, or empty. */
  movedTo: string;
};

/** Result of performance.get. */
export type PerformanceGetResult = Performance;

/** Result of performance.reset. */
export type PerformanceResetResult = Performance;

/** Result of samples.roots. */
export type SamplesRootsResult = SampleRoots;

/** Parameters of samples.addRoot. */
export interface SamplesAddRootParams {
  /** The folder. */
  path: string;
}

/** Result of samples.addRoot. */
export type SamplesAddRootResult = SampleRoots;

/** Parameters of samples.removeRoot. */
export interface SamplesRemoveRootParams {
  /** The folder, as samples.roots lists it. */
  path: string;
}

/** Result of samples.removeRoot. */
export type SamplesRemoveRootResult = SampleRoots;

/** Parameters of samples.scan. */
export interface SamplesScanParams {
  /** One library folder; left out, all of them. */
  path?: string;
}

/** Result of samples.scan. */
export type SamplesScanResult = SampleScan;

/** Result of samples.sources. */
export type SamplesSourcesResult = {
  sources: {
    /** splice or splice-ableton. */
    id: string;
    name: string;
    path: string;
    /** The folder is there. */
    exists: boolean;
    /** It is in the library already (itself or a folder above it). */
    added: boolean;
  }[];
};

/** Parameters of samples.addRemote. */
export interface SamplesAddRemoteParams {
  /** Up to 2000 per call. */
  samples: RemoteSample[];
  /** Who fetches them, when the caller is not an extension. */
  provider?: string;
}

/** Result of samples.addRemote. */
export type SamplesAddRemoteResult = {
  /** How many are now listed as away. */
  listed: number;
};

/** Parameters of samples.removeRemote. */
export interface SamplesRemoveRemoteParams {
  /** Which; left out, all of them. */
  paths?: SamplePath[];
  /** Whose, when the caller is not an extension. */
  provider?: string;
}

/** Result of samples.removeRemote. */
export type SamplesRemoveRemoteResult = {
  removed: number;
};

/** Parameters of samples.fetch. */
export interface SamplesFetchParams {
  /** An away sample. */
  path: SamplePath;
}

/** Result of samples.fetch. */
export type SamplesFetchResult = Sample;

/** Parameters of samples.arrived. */
export interface SamplesArrivedParams {
  /** The file. */
  path: SamplePath;
  /** Why the fetch failed, in words for a person. */
  error?: string;
}

/** Result of samples.arrived. */
export type SamplesArrivedResult = Sample;

/** Parameters of samples.search. */
export interface SamplesSearchParams {
  /** Words to look for. */
  text?: string;
  /** Only loops or only one-shots. */
  type?: "loop" | "one-shot" | "";
  /** Only this category (see Sample.category). */
  category?: string;
  /** Slowest tempo. */
  bpmMin?: number;
  /** Fastest tempo. */
  bpmMax?: number;
  /** Only this key (C, F#m, Bb minor ...). */
  key?: string;
  /** Also the relative major or minor (Am with C). */
  keyRelative?: boolean;
  /** Only favorites. */
  favorites?: boolean;
  /** Only samples with this tag. */
  tag?: string;
  /** Only samples in this collection. */
  collection?: string;
  /** Only under this library folder. */
  root?: string;
  /** here: only files on this computer; away: only samples not downloaded yet. Left out, both. */
  where?: "here" | "away";
  /** Only samples this short or shorter. */
  maxSeconds?: number;
  /** Order: name (default), bpm, key, length, recent (last used first), added (newest file first). */
  sort?: "name" | "bpm" | "key" | "length" | "recent" | "added";
  /** Skip this many (paging). */
  offset?: number;
  /** At most this many (default 100). */
  limit?: number;
}

/** Result of samples.search. */
export type SamplesSearchResult = {
  /** How many match, before offset and limit. */
  total: number;
  samples: Sample[];
};

/** Parameters of samples.get. */
export interface SamplesGetParams {
  /** The file. */
  path: SamplePath;
}

/** Result of samples.get. */
export type SamplesGetResult = Sample;

/** Parameters of samples.update. */
export interface SamplesUpdateParams {
  /** The file. */
  path: SamplePath;
  /** Star it. */
  favorite?: boolean;
  /** Its tags, all of them. */
  tags?: string[];
  /** The collections it is in, all of them. */
  collections?: string[];
  /** Its tempo; 0 for none; null: back to the detected one. */
  bpm?: number | null;
  /** Its key; empty for none; null: back to the detected one. */
  key?: string | null;
  /** Loop or one-shot; null: back to the detected one. */
  type?: SampleType | null;
  /** Its category; null: back to the detected one. */
  category?: string | null;
}

/** Result of samples.update. */
export type SamplesUpdateResult = Sample;

/** Result of samples.facets. */
export type SamplesFacetsResult = {
  total: number;
  loops: number;
  oneShots: number;
  favorites: number;
  categories: {
    name: string;
    count: number;
  }[];
  keys: {
    name: string;
    count: number;
  }[];
  tags: {
    name: string;
    count: number;
  }[];
  collections: {
    name: string;
    count: number;
  }[];
  /** Samples not on this computer yet. */
  away: number;
};

/** Parameters of samples.renameCollection. */
export interface SamplesRenameCollectionParams {
  /** The collection. */
  from: string;
  /** Its new name; empty removes it. */
  to: string;
}

/** Result of samples.renameCollection. */
export type SamplesRenameCollectionResult = {
  /** Samples changed. */
  changed: number;
};

/** Parameters of samples.preview. */
export interface SamplesPreviewParams {
  /** Any audio file on this computer. */
  path: SamplePath;
  /** Follow the project tempo. */
  sync?: boolean;
  /** Repeat until stopped. */
  loop?: boolean;
  /** Level, default 0.7. */
  gain?: number;
  /** Start this many seconds in. */
  start?: number;
}

/** Result of samples.preview. */
export type SamplesPreviewResult = SamplePreview;

/** Result of samples.stopPreview. */
export type SamplesStopPreviewResult = SamplePreview;

/** Result of samples.previewState. */
export type SamplesPreviewStateResult = SamplePreview;

/** Result of samples.missing. */
export type SamplesMissingResult = {
  files: {
    file: string;
    clips: {
      track: TrackId;
      clip: ClipId;
    }[];
    /** Library files with the same name, the likeliest first. */
    candidates: string[];
  }[];
};

/** Parameters of samples.relink. */
export interface SamplesRelinkParams {
  /** The file the clips use now. */
  from: string;
  /** The WAV file to use instead. */
  to: string;
}

/** Result of samples.relink. */
export type SamplesRelinkResult = {
  /** Clips changed. */
  clips: number;
};

/** Result of samples.relinkFound. */
export type SamplesRelinkFoundResult = {
  /** Files relinked. */
  relinked: number;
  /** Files still missing. */
  remaining: number;
};

/** Parameters of tracks.setMidiOutput. */
export interface TracksSetMidiOutputParams {
  /** The track's id. */
  track: TrackId;
  /** The MIDI output's name, or null to stop sending. */
  device: string | null;
  /** 1-16 to put everything on one channel; 0 (the default) keeps each message's own. */
  channel?: number;
}

/** Result of tracks.setMidiOutput. */
export type TracksSetMidiOutputResult = Track;

/** Parameters of tracks.playNote. */
export interface TracksPlayNoteParams {
  /** The track's id. */
  track: TrackId;
  /** MIDI note number; 60 is middle C. */
  note: number;
  /** How hard, 0 to 1. 0 releases the note. Default 0.8. */
  velocity?: number;
  /** MIDI channel, 1 to 16. Default 1. */
  channel?: number;
}

/** Result of tracks.playNote. */
export type TracksPlayNoteResult = {
  /** The note played. */
  note: number;
  /** True when pressed, false when released. */
  on: boolean;
};

/** Parameters of racks.get. */
export interface RacksGetParams {
  /** The track or group. */
  strip: StripId;
  /** The slot that holds the rack. */
  slot: number;
}

/** Result of racks.get. */
export type RacksGetResult = Rack;

/** Parameters of racks.set. */
export interface RacksSetParams {
  /** The track or group. */
  strip: StripId;
  /** The slot that holds the rack. */
  slot: number;
  /** The rack as racks.get gives it (errors and now are ignored). */
  rack: Rack;
}

/** Result of racks.set. */
export type RacksSetResult = Rack;

/** Parameters of racks.group. */
export interface RacksGroupParams {
  /** The track or group. */
  strip: StripId;
  /** The slot that holds the rack. */
  slot: number;
}

/** Result of racks.group. */
export type RacksGroupResult = Rack;

/** Parameters of racks.presets. */
export interface RacksPresetsParams {
  /** Only presets of this type. Default: both. */
  type?: "audio" | "instrument";
}

/** Result of racks.presets. */
export type RacksPresetsResult = {
  presets: Array<{
    name: string;
    description: string;
    type: "audio" | "instrument";
    rack: Rack;
  }>;
};

/** Parameters of midifx.list. */
export interface MidifxListParams {
  /** The track's id. */
  track: TrackId;
}

/** Result of midifx.list. */
export type MidifxListResult = MidiEffectList;

/** Parameters of midifx.add. */
export interface MidifxAddParams {
  /** The track's id. */
  track: TrackId;
  /** Where in the chain, from 0; leave it out to add at the end. */
  index?: number;
  /** What to load: "builtin" (arpeggiator, chord, scale or note-length), "wasm" (a WebAssembly module whose meta says "midiEffect": true, see docs/WASM.md) or "plugin" (an AU MIDI FX or a VST3 that plays MIDI, desktop app only). */
  kind: "builtin" | "wasm" | "plugin";
  /** Built-in effect name, or a display name for a WebAssembly module. */
  name?: string;
  /** The module's bytes in base64, for kind wasm. */
  code?: string;
  /** A .wasm file on this computer. Reloaded when the file changes. Only from programs on this computer. */
  path?: string;
  /** The plugin's identifier, for kind plugin. For kind clap, the plugin's CLAP id (such as com.example.reverb); left out, the file's first plugin is loaded. */
  pluginId?: string;
  /** For plugins: run it in its own process (see slots.set). */
  sandbox?: boolean;
}

/** Result of midifx.add. */
export type MidifxAddResult = MidiEffect;

/** Parameters of midifx.set. */
export interface MidifxSetParams {
  /** The track's id. */
  track: TrackId;
  /** The effect's place in the chain, from 0. */
  index: number;
  /** What to load: "builtin" (arpeggiator, chord, scale or note-length), "wasm" (a WebAssembly module whose meta says "midiEffect": true, see docs/WASM.md) or "plugin" (an AU MIDI FX or a VST3 that plays MIDI, desktop app only). */
  kind: "builtin" | "wasm" | "plugin";
  /** Built-in effect name, or a display name for a WebAssembly module. */
  name?: string;
  /** The module's bytes in base64, for kind wasm. */
  code?: string;
  /** A .wasm file on this computer. Reloaded when the file changes. Only from programs on this computer. */
  path?: string;
  /** The plugin's identifier, for kind plugin. For kind clap, the plugin's CLAP id (such as com.example.reverb); left out, the file's first plugin is loaded. */
  pluginId?: string;
  /** For plugins: run it in its own process (see slots.set). */
  sandbox?: boolean;
}

/** Result of midifx.set. */
export type MidifxSetResult = MidiEffect;

/** Parameters of midifx.remove. */
export interface MidifxRemoveParams {
  /** The track's id. */
  track: TrackId;
  /** The effect's place in the chain, from 0. */
  index: number;
}

/** Result of midifx.remove. */
export type MidifxRemoveResult = MidiEffectList;

/** Parameters of midifx.move. */
export interface MidifxMoveParams {
  /** The track's id. */
  track: TrackId;
  /** Its place now. */
  from: number;
  /** Its new place. */
  to: number;
}

/** Result of midifx.move. */
export type MidifxMoveResult = MidiEffectList;

/** Parameters of midifx.setBypass. */
export interface MidifxSetBypassParams {
  /** The track's id. */
  track: TrackId;
  /** The effect's place in the chain, from 0. */
  index: number;
  /** True passes notes through untouched. */
  bypass: boolean;
}

/** Result of midifx.setBypass. */
export type MidifxSetBypassResult = MidiEffect;

/** Parameters of midifx.setParameter. */
export interface MidifxSetParameterParams {
  /** The track's id. */
  track: TrackId;
  /** The effect's place in the chain, from 0. */
  index: number;
  /** The parameter's id, from midifx.list. */
  id: string;
  /** The new value, in the parameter's range. */
  value: number;
}

/** Result of midifx.setParameter. */
export type MidifxSetParameterResult = MidiEffect;

/** Parameters of midifx.presets. */
export interface MidifxPresetsParams {
  /** The track's id. */
  track: TrackId;
  /** The effect's place in the chain, from 0. */
  index: number;
}

/** Result of midifx.presets. */
export type MidifxPresetsResult = {
  presets: Preset[];
  /** Whether midifx.savePreset works for this effect. */
  canSave: boolean;
};

/** Parameters of midifx.applyPreset. */
export interface MidifxApplyPresetParams {
  /** The track's id. */
  track: TrackId;
  /** The effect's place in the chain, from 0. */
  index: number;
  /** The preset's name, from midifx.presets. */
  name: string;
}

/** Result of midifx.applyPreset. */
export type MidifxApplyPresetResult = {
  name: string;
  source: "module" | "user";
  /** How many of the preset's values the module took. */
  set: number;
};

/** Parameters of midifx.savePreset. */
export interface MidifxSavePresetParams {
  /** The track's id. */
  track: TrackId;
  /** The effect's place in the chain, from 0. */
  index: number;
  /** What to call the preset. */
  name: string;
}

/** Result of midifx.savePreset. */
export type MidifxSavePresetResult = {
  name: string;
  source: "user";
  /** The file it was written to. */
  path: string;
};

/** Parameters of midifx.removePreset. */
export interface MidifxRemovePresetParams {
  /** The track's id. */
  track: TrackId;
  /** The effect's place in the chain, from 0. */
  index: number;
  /** The preset's name, from midifx.presets. */
  name: string;
}

/** Result of midifx.removePreset. */
export type MidifxRemovePresetResult = {
  /** The name of the preset that was removed. */
  removed: string;
  /** Where its file is now. */
  movedTo: string;
};

/** Result of midifx.catalog. */
export type MidifxCatalogResult = {
  effects: MidiEffectChoice[];
};

/** Parameters of mixer.setAutomationMode. */
export interface MixerSetAutomationModeParams {
  /** A track id, a group id or "master". */
  strip: StripId;
  /** The mode. */
  mode: AutomationMode;
}

/** Result of mixer.setAutomationMode. */
export type MixerSetAutomationModeResult = Strip;

/** Parameters of mixer.reenableAutomation. */
export interface MixerReenableAutomationParams {
  /** A track id, a group id or "master". Leave out for every strip. */
  strip?: StripId;
  /** One lane's target. Leave out for every lane of the strip. */
  target?: AutomationTarget;
}

/** Result of mixer.reenableAutomation. */
export type MixerReenableAutomationResult = {
  /** False when nothing was overridden. */
  reenabled: boolean;
};

/** Parameters of mixer.touchControl. */
export interface MixerTouchControlParams {
  /** A track id, a group id or "master". */
  strip: StripId;
  /** The control's target. */
  target: AutomationTarget;
  /** True when grabbed, false when let go. */
  down: boolean;
}

/** Result of mixer.touchControl. */
export type MixerTouchControlResult = Strip;

/** Parameters of mixer.shiftAutomation. */
export interface MixerShiftAutomationParams {
  /** A track id, a group id or "master". */
  strip: StripId;
  /** Start of the range, in quarters. */
  from: number;
  /** End of the range, in quarters (after from). */
  to: number;
  /** Quarters to move by (negative: earlier). */
  delta: number;
  /** True to keep the originals. Default false. */
  copy?: boolean;
}

/** Result of mixer.shiftAutomation. */
export type MixerShiftAutomationResult = Strip;

/** Parameters of mixer.setAutomationFollowsClips. */
export interface MixerSetAutomationFollowsClipsParams {
  /** True to move automation with clips. */
  on: boolean;
}

/** Result of mixer.setAutomationFollowsClips. */
export type MixerSetAutomationFollowsClipsResult = MixerState;

/** Parameters of transport.setQuantize. */
export interface TransportSetQuantizeParams {
  /** none, 1/4, 1/2, 1bar, 2bars, 4bars or 8bars. */
  quantize: LaunchQuantize;
}

/** Result of transport.setQuantize. */
export type TransportSetQuantizeResult = TransportState;

/** Result of cues.list. */
export type CuesListResult = CueList;

/** Parameters of cues.add. */
export interface CuesAddParams {
  /** The marker it starts at. */
  marker: MarkerId;
  /** Where in the list (0 is first); left out to add it at the end. */
  index?: number;
  /** What happens at its end. */
  follow?: CueFollow;
  /** Seconds before the next cue plays, for follow wait (up to an hour). */
  wait?: number;
  /** The marker it ends at; null or left out for the next marker in time. */
  end?: string | null;
  /** Its own name; null or left out to use the marker's. */
  name?: string | null;
  /** Skip it: it stays in the list, but Go and follow actions pass over it. */
  skip?: boolean;
  /** For follow loop: the first bar to vamp, counted from 1 (the bar its marker is in) on the first clock. Give loopTo with it; null or 0 with loopTo null or 0 loops the whole cue. */
  loopFrom?: number | null;
  /** For follow loop: the last bar to vamp, included; at or after loopFrom. */
  loopTo?: number | null;
}

/** Result of cues.add. */
export type CuesAddResult = Cue;

/** Parameters of cues.update. */
export interface CuesUpdateParams {
  /** The cue. */
  id: CueId;
  /** The marker it starts at. */
  marker?: MarkerId;
  /** What happens at its end. */
  follow?: CueFollow;
  /** Seconds before the next cue plays, for follow wait (up to an hour). */
  wait?: number;
  /** The marker it ends at; null or left out for the next marker in time. */
  end?: string | null;
  /** Its own name; null or left out to use the marker's. */
  name?: string | null;
  /** Skip it: it stays in the list, but Go and follow actions pass over it. */
  skip?: boolean;
  /** For follow loop: the first bar to vamp, counted from 1 (the bar its marker is in) on the first clock. Give loopTo with it; null or 0 with loopTo null or 0 loops the whole cue. */
  loopFrom?: number | null;
  /** For follow loop: the last bar to vamp, included; at or after loopFrom. */
  loopTo?: number | null;
}

/** Result of cues.update. */
export type CuesUpdateResult = Cue;

/** Parameters of cues.remove. */
export interface CuesRemoveParams {
  /** The cue. */
  id: CueId;
}

/** Result of cues.remove. */
export type CuesRemoveResult = {
  removed: CueId;
};

/** Parameters of cues.move. */
export interface CuesMoveParams {
  /** The cue. */
  id: CueId;
  /** Its new place (0 is first). */
  index: number;
}

/** Result of cues.move. */
export type CuesMoveResult = CueList;

/** Result of cues.fromMarkers. */
export type CuesFromMarkersResult = CueList;

/** Result of cues.get. */
export type CuesGetResult = CueState;

/** Result of cues.go. */
export type CuesGoResult = CueState;

/** Parameters of cues.jump. */
export interface CuesJumpParams {
  /** The cue. */
  cue: CueId;
  /** now (the default), bar (the next bar line of the first clock) or end (of the cue playing). */
  when?: "now" | "bar" | "end";
  /** Start playing when stopped (default true). */
  play?: boolean;
}

/** Result of cues.jump. */
export type CuesJumpResult = CueState;

/** Result of cues.cancel. */
export type CuesCancelResult = CueState;

/** Parameters of drums.get. */
export interface DrumsGetParams {
  /** The track's id. */
  track: TrackId;
  /** The slot holding the drum rack; leave out for the track's first. */
  slot?: number;
}

/** Result of drums.get. */
export type DrumsGetResult = DrumKit;

/** Parameters of drums.set. */
export interface DrumsSetParams {
  /** The track's id. */
  track: TrackId;
  /** The slot holding the drum rack; leave out for the track's first. */
  slot?: number;
  /** A built-in kit's id. */
  preset?: string;
  /** A folder of WAV files on this computer (local only). */
  folder?: string;
  /** The kit: name, banks (1-8), volume and pads. */
  kit?: {
    name?: string;
    banks?: number;
    volume?: number;
    pads?: DrumPadChange[];
  };
  /** Drop sound values set by hand, so the kit's own play. */
  reset?: boolean;
}

/** Result of drums.set. */
export type DrumsSetResult = DrumKit;

/** Parameters of drums.setPad. */
export interface DrumsSetPadParams {
  /** The track's id. */
  track: TrackId;
  /** The slot holding the drum rack; leave out for the track's first. */
  slot?: number;
  /** The pad's index from 0. */
  pad: number;
  /** What to change. */
  change: DrumPadChange;
}

/** Result of drums.setPad. */
export type DrumsSetPadResult = DrumPad;

/** Parameters of drums.hit. */
export interface DrumsHitParams {
  /** The track's id. */
  track: TrackId;
  /** The pad's index from 0. */
  pad?: number;
  /** How hard, 0 to 1 (default 0.8); 0 releases. */
  velocity?: number;
  /** Play the pad on this note instead of naming the pad. */
  note?: number;
  /** The slot holding the drum rack; leave out for the track's first. */
  slot?: number;
}

/** Result of drums.hit. */
export type DrumsHitResult = {
  /** The pad played. */
  pad: number;
};

/** Parameters of drums.lights. */
export interface DrumsLightsParams {
  /** The track's id. */
  track: TrackId;
  /** The slot holding the drum rack; leave out for the track's first. */
  slot?: number;
}

/** Result of drums.lights. */
export type DrumsLightsResult = {
  track: TrackId;
  slot: number;
  pads: DrumPadLight[];
};

/** Result of drums.catalog. */
export type DrumsCatalogResult = {
  voices: {
    id: string;
    name: string;
    note: number;
    colour: string;
  }[];
  characters: string[];
  kits: {
    id: string;
    name: string;
    description: string;
  }[];
};

/** Every method, by name: its parameters and its result. */
export interface Methods {
  "session.hello": { params: SessionHelloParams; result: SessionHelloResult };
  "transport.play": { params: Record<string, never>; result: TransportPlayResult };
  "transport.stop": { params: Record<string, never>; result: TransportStopResult };
  "transport.get": { params: Record<string, never>; result: TransportGetResult };
  "transport.record": { params: TransportRecordParams; result: TransportRecordResult };
  "transport.locate": { params: TransportLocateParams; result: TransportLocateResult };
  "transport.setLoop": { params: TransportSetLoopParams; result: TransportSetLoopResult };
  "transport.setPunch": { params: TransportSetPunchParams; result: TransportSetPunchResult };
  "transport.setCountIn": { params: TransportSetCountInParams; result: TransportSetCountInResult };
  "transport.setMetronome": { params: TransportSetMetronomeParams; result: TransportSetMetronomeResult };
  "clocks.list": { params: Record<string, never>; result: ClocksListResult };
  "clocks.get": { params: ClocksGetParams; result: ClocksGetResult };
  "clocks.add": { params: ClocksAddParams; result: ClocksAddResult };
  "clocks.setTempo": { params: ClocksSetTempoParams; result: ClocksSetTempoResult };
  "clocks.setMeter": { params: ClocksSetMeterParams; result: ClocksSetMeterResult };
  "clocks.setKey": { params: ClocksSetKeyParams; result: ClocksSetKeyResult };
  "clocks.keyChords": { params: ClocksKeyChordsParams; result: ClocksKeyChordsResult };
  "clocks.progressions": { params: ClocksProgressionsParams; result: ClocksProgressionsResult };
  "clocks.chordNumerals": { params: ClocksChordNumeralsParams; result: ClocksChordNumeralsResult };
  "clocks.chordChart": { params: ClocksChordChartParams; result: ClocksChordChartResult };
  "clocks.writeChart": { params: ClocksWriteChartParams; result: ClocksWriteChartResult };
  "clocks.setTuning": { params: ClocksSetTuningParams; result: ClocksSetTuningResult };
  "clocks.tunings": { params: Record<string, never>; result: ClocksTuningsResult };
  "clocks.setKeyChanges": { params: ClocksSetKeyChangesParams; result: ClocksSetKeyChangesResult };
  "clocks.setChords": { params: ClocksSetChordsParams; result: ClocksSetChordsResult };
  "clocks.colourChords": { params: ClocksColourChordsParams; result: ClocksColourChordsResult };
  "clocks.stepBass": { params: ClocksStepBassParams; result: ClocksStepBassResult };
  "clocks.fitParts": { params: ClocksFitPartsParams; result: ClocksFitPartsResult };
  "clocks.paceChords": { params: ClocksPaceChordsParams; result: ClocksPaceChordsResult };
  "clocks.pushChords": { params: ClocksPushChordsParams; result: ClocksPushChordsResult };
  "clocks.repeatChords": { params: ClocksRepeatChordsParams; result: ClocksRepeatChordsResult };
  "clocks.writeChords": { params: ClocksWriteChordsParams; result: ClocksWriteChordsResult };
  "clocks.chordsFromClip": { params: ClocksChordsFromClipParams; result: ClocksChordsFromClipResult };
  "clocks.chordsFromParts": { params: ClocksChordsFromPartsParams; result: ClocksChordsFromPartsResult };
  "clocks.keyFromParts": { params: ClocksKeyFromPartsParams; result: ClocksKeyFromPartsResult };
  "clocks.keyFromChords": { params: ClocksKeyFromChordsParams; result: ClocksKeyFromChordsResult };
  "clocks.keyFromClip": { params: ClocksKeyFromClipParams; result: ClocksKeyFromClipResult };
  "clocks.tempoFromClip": { params: ClocksTempoFromClipParams; result: ClocksTempoFromClipResult };
  "clocks.setTempoChanges": { params: ClocksSetTempoChangesParams; result: ClocksSetTempoChangesResult };
  "clocks.slowEnding": { params: ClocksSlowEndingParams; result: ClocksSlowEndingResult };
  "clocks.setMeterChanges": { params: ClocksSetMeterChangesParams; result: ClocksSetMeterChangesResult };
  "clocks.link": { params: ClocksLinkParams; result: ClocksLinkResult };
  "clocks.unlink": { params: ClocksUnlinkParams; result: ClocksUnlinkResult };
  "tracks.list": { params: Record<string, never>; result: TracksListResult };
  "tracks.get": { params: TracksGetParams; result: TracksGetResult };
  "tracks.add": { params: TracksAddParams; result: TracksAddResult };
  "tracks.duplicate": { params: TracksDuplicateParams; result: TracksDuplicateResult };
  "tracks.transpose": { params: TracksTransposeParams; result: TracksTransposeResult };
  "tracks.swapClips": { params: TracksSwapClipsParams; result: TracksSwapClipsResult };
  "tracks.remove": { params: TracksRemoveParams; result: TracksRemoveResult };
  "tracks.removeEmpty": { params: Record<string, never>; result: TracksRemoveEmptyResult };
  "tracks.move": { params: TracksMoveParams; result: TracksMoveResult };
  "tracks.freeze": { params: TracksFreezeParams; result: TracksFreezeResult };
  "tracks.bounce": { params: TracksBounceParams; result: TracksBounceResult };
  "tracks.bounceRange": { params: TracksBounceRangeParams; result: TracksBounceRangeResult };
  "tracks.unfreeze": { params: TracksUnfreezeParams; result: TracksUnfreezeResult };
  "tracks.update": { params: TracksUpdateParams; result: TracksUpdateResult };
  "tracks.spreadPans": { params: TracksSpreadPansParams; result: TracksSpreadPansResult };
  "tracks.instrumentsByName": { params: TracksInstrumentsByNameParams; result: TracksInstrumentsByNameResult };
  "tracks.effectsByName": { params: TracksEffectsByNameParams; result: TracksEffectsByNameResult };
  "tracks.roughLevels": { params: TracksRoughLevelsParams; result: TracksRoughLevelsResult };
  "tracks.levelByListening": { params: TracksLevelByListeningParams; result: TracksLevelByListeningResult };
  "tracks.listening": { params: Record<string, never>; result: TracksListeningResult };
  "tracks.setInput": { params: TracksSetInputParams; result: TracksSetInputResult };
  "slots.set": { params: SlotsSetParams; result: SlotsSetResult };
  "clips.addMidi": { params: ClipsAddMidiParams; result: ClipsAddMidiResult };
  "clips.addAudio": { params: ClipsAddAudioParams; result: ClipsAddAudioResult };
  "clips.setNotes": { params: ClipsSetNotesParams; result: ClipsSetNotesResult };
  "clips.quantize": { params: ClipsQuantizeParams; result: ClipsQuantizeResult };
  "clips.glide": { params: ClipsGlideParams; result: ClipsGlideResult };
  "clips.legato": { params: ClipsLegatoParams; result: ClipsLegatoResult };
  "clips.fromChords": { params: ClipsFromChordsParams; result: ClipsFromChordsResult };
  "clips.partsFromChords": { params: ClipsPartsFromChordsParams; result: ClipsPartsFromChordsResult };
  "clips.addEnding": { params: ClipsAddEndingParams; result: ClipsAddEndingResult };
  "clips.addCountIn": { params: ClipsAddCountInParams; result: ClipsAddCountInResult };
  "clips.transpose": { params: ClipsTransposeParams; result: ClipsTransposeResult };
  "clips.mirror": { params: ClipsMirrorParams; result: ClipsMirrorResult };
  "clips.divideNotes": { params: ClipsDivideNotesParams; result: ClipsDivideNotesResult };
  "clips.joinNotes": { params: ClipsJoinNotesParams; result: ClipsJoinNotesResult };
  "clips.keepLine": { params: ClipsKeepLineParams; result: ClipsKeepLineResult };
  "clips.thin": { params: ClipsThinParams; result: ClipsThinResult };
  "clips.foldNotes": { params: ClipsFoldNotesParams; result: ClipsFoldNotesResult };
  "clips.applyRhythm": { params: ClipsApplyRhythmParams; result: ClipsApplyRhythmResult };
  "clips.describe": { params: ClipsDescribeParams; result: ClipsDescribeResult };
  "clips.rotate": { params: ClipsRotateParams; result: ClipsRotateResult };
  "clips.fitToChords": { params: ClipsFitToChordsParams; result: ClipsFitToChordsResult };
  "clips.turnChords": { params: ClipsTurnChordsParams; result: ClipsTurnChordsResult };
  "clips.arpeggiate": { params: ClipsArpeggiateParams; result: ClipsArpeggiateResult };
  "clips.harmonize": { params: ClipsHarmonizeParams; result: ClipsHarmonizeResult };
  "clips.echo": { params: ClipsEchoParams; result: ClipsEchoResult };
  "clips.setNoteLengths": { params: ClipsSetNoteLengthsParams; result: ClipsSetNoteLengthsResult };
  "clips.setVelocities": { params: ClipsSetVelocitiesParams; result: ClipsSetVelocitiesResult };
  "clips.scaleNotes": { params: ClipsScaleNotesParams; result: ClipsScaleNotesResult };
  "clips.double": { params: ClipsDoubleParams; result: ClipsDoubleResult };
  "clips.humanize": { params: ClipsHumanizeParams; result: ClipsHumanizeResult };
  "clips.strum": { params: ClipsStrumParams; result: ClipsStrumResult };
  "clips.move": { params: ClipsMoveParams; result: ClipsMoveResult };
  "clips.setLength": { params: ClipsSetLengthParams; result: ClipsSetLengthResult };
  "clips.remove": { params: ClipsRemoveParams; result: ClipsRemoveResult };
  "mixer.get": { params: Record<string, never>; result: MixerGetResult };
  "mixer.addBus": { params: MixerAddBusParams; result: MixerAddBusResult };
  "mixer.removeBus": { params: MixerRemoveBusParams; result: MixerRemoveBusResult };
  "mixer.updateBus": { params: MixerUpdateBusParams; result: MixerUpdateBusResult };
  "mixer.setBusSlot": { params: MixerSetBusSlotParams; result: MixerSetBusSlotResult };
  "mixer.strip": { params: MixerStripParams; result: MixerStripResult };
  "mixer.setOutput": { params: MixerSetOutputParams; result: MixerSetOutputResult };
  "mixer.setMixTarget": { params: MixerSetMixTargetParams; result: MixerSetMixTargetResult };
  "mixer.setSend": { params: MixerSetSendParams; result: MixerSetSendResult };
  "mixer.setAutomation": { params: MixerSetAutomationParams; result: MixerSetAutomationResult };
  "mixer.setAutomationEnabled": { params: MixerSetAutomationEnabledParams; result: MixerSetAutomationEnabledResult };
  "mixer.parameters": { params: MixerParametersParams; result: MixerParametersResult };
  "mixer.readouts": { params: MixerReadoutsParams; result: MixerReadoutsResult };
  "mixer.setParameter": { params: MixerSetParameterParams; result: MixerSetParameterResult };
  "mixer.resetParameters": { params: MixerResetParametersParams; result: MixerResetParametersResult };
  "mixer.varyParameters": { params: MixerVaryParametersParams; result: MixerVaryParametersResult };
  "mixer.presets": { params: MixerPresetsParams; result: MixerPresetsResult };
  "mixer.applyPreset": { params: MixerApplyPresetParams; result: MixerApplyPresetResult };
  "mixer.stepPreset": { params: MixerStepPresetParams; result: MixerStepPresetResult };
  "mixer.savePreset": { params: MixerSavePresetParams; result: MixerSavePresetResult };
  "mixer.removePreset": { params: MixerRemovePresetParams; result: MixerRemovePresetResult };
  "export.start": { params: ExportStartParams; result: ExportStartResult };
  "export.measure": { params: ExportMeasureParams; result: ExportMeasureResult };
  "export.get": { params: Record<string, never>; result: ExportGetResult };
  "export.cancel": { params: Record<string, never>; result: ExportCancelResult };
  "project.history": { params: Record<string, never>; result: ProjectHistoryResult };
  "project.undo": { params: ProjectUndoParams; result: ProjectUndoResult };
  "project.redo": { params: ProjectRedoParams; result: ProjectRedoResult };
  "project.insertTime": { params: ProjectInsertTimeParams; result: ProjectInsertTimeResult };
  "project.deleteTime": { params: ProjectDeleteTimeParams; result: ProjectDeleteTimeResult };
  "project.duplicateTime": { params: ProjectDuplicateTimeParams; result: ProjectDuplicateTimeResult };
  "project.transpose": { params: ProjectTransposeParams; result: ProjectTransposeResult };
  "project.humanize": { params: ProjectHumanizeParams; result: ProjectHumanizeResult };
  "project.swing": { params: ProjectSwingParams; result: ProjectSwingResult };
  "project.get": { params: ProjectGetParams; result: ProjectGetResult };
  "project.describe": { params: Record<string, never>; result: ProjectDescribeResult };
  "project.review": { params: Record<string, never>; result: ProjectReviewResult };
  "project.finish": { params: ProjectFinishParams; result: ProjectFinishResult };
  "project.fromChart": { params: ProjectFromChartParams; result: ProjectFromChartResult };
  "project.stockChart": { params: ProjectStockChartParams; result: ProjectStockChartResult };
  "project.styles": { params: Record<string, never>; result: ProjectStylesResult };
  "project.restyle": { params: ProjectRestyleParams; result: ProjectRestyleResult };
  "project.new": { params: ProjectNewParams; result: ProjectNewResult };
  "project.templates": { params: Record<string, never>; result: ProjectTemplatesResult };
  "project.saveTemplate": { params: ProjectSaveTemplateParams; result: ProjectSaveTemplateResult };
  "project.save": { params: ProjectSaveParams; result: ProjectSaveResult };
  "project.open": { params: ProjectOpenParams; result: ProjectOpenResult };
  "theme.list": { params: Record<string, never>; result: ThemeListResult };
  "theme.get": { params: ThemeGetParams; result: ThemeGetResult };
  "theme.set": { params: ThemeSetParams; result: ThemeSetResult };
  "theme.save": { params: ThemeSaveParams; result: ThemeSaveResult };
  "theme.remove": { params: ThemeRemoveParams; result: ThemeRemoveResult };
  "theme.tokens": { params: Record<string, never>; result: ThemeTokensResult };
  "theme.check": { params: ThemeCheckParams; result: ThemeCheckResult };
  "layout.list": { params: Record<string, never>; result: LayoutListResult };
  "layout.get": { params: LayoutGetParams; result: LayoutGetResult };
  "layout.set": { params: LayoutSetParams; result: LayoutSetResult };
  "layout.save": { params: LayoutSaveParams; result: LayoutSaveResult };
  "layout.remove": { params: LayoutRemoveParams; result: LayoutRemoveResult };
  "layout.check": { params: LayoutCheckParams; result: LayoutCheckResult };
  "extensions.list": { params: Record<string, never>; result: ExtensionsListResult };
  "extensions.install": { params: ExtensionsInstallParams; result: ExtensionsInstallResult };
  "extensions.uninstall": { params: ExtensionsUninstallParams; result: ExtensionsUninstallResult };
  "extensions.setEnabled": { params: ExtensionsSetEnabledParams; result: ExtensionsSetEnabledResult };
  "extensions.restart": { params: ExtensionsRestartParams; result: ExtensionsRestartResult };
  "extensions.grant": { params: ExtensionsGrantParams; result: ExtensionsGrantResult };
  "extensions.logs": { params: ExtensionsLogsParams; result: ExtensionsLogsResult };
  "events.subscribe": { params: EventsSubscribeParams; result: EventsSubscribeResult };
  "events.unsubscribe": { params: EventsUnsubscribeParams; result: EventsUnsubscribeResult };
  "sync.get": { params: Record<string, never>; result: SyncGetResult };
  "sync.set": { params: SyncSetParams; result: SyncSetResult };
  "clips.trim": { params: ClipsTrimParams; result: ClipsTrimResult };
  "clips.split": { params: ClipsSplitParams; result: ClipsSplitResult };
  "clips.arrange": { params: ClipsArrangeParams; result: ClipsArrangeResult };
  "clips.splitAt": { params: ClipsSplitAtParams; result: ClipsSplitAtResult };
  "clips.crop": { params: ClipsCropParams; result: ClipsCropResult };
  "clips.clear": { params: ClipsClearParams; result: ClipsClearResult };
  "clips.link": { params: ClipsLinkParams; result: ClipsLinkResult };
  "clips.unlink": { params: ClipsUnlinkParams; result: ClipsUnlinkResult };
  "clips.capture": { params: ClipsCaptureParams; result: ClipsCaptureResult };
  "clips.join": { params: ClipsJoinParams; result: ClipsJoinResult };
  "clips.duplicate": { params: ClipsDuplicateParams; result: ClipsDuplicateResult };
  "clips.repeat": { params: ClipsRepeatParams; result: ClipsRepeatResult };
  "clips.setLoop": { params: ClipsSetLoopParams; result: ClipsSetLoopResult };
  "clips.setPattern": { params: ClipsSetPatternParams; result: ClipsSetPatternResult };
  "clips.setFades": { params: ClipsSetFadesParams; result: ClipsSetFadesResult };
  "clips.crossfade": { params: ClipsCrossfadeParams; result: ClipsCrossfadeResult };
  "clips.setWarp": { params: ClipsSetWarpParams; result: ClipsSetWarpResult };
  "clips.warpToGrid": { params: ClipsWarpToGridParams; result: ClipsWarpToGridResult };
  "clips.setGain": { params: ClipsSetGainParams; result: ClipsSetGainResult };
  "clips.setFollowTempo": { params: ClipsSetFollowTempoParams; result: ClipsSetFollowTempoResult };
  "clips.rename": { params: ClipsRenameParams; result: ClipsRenameResult };
  "clips.setMuted": { params: ClipsSetMutedParams; result: ClipsSetMutedResult };
  "clips.setColour": { params: ClipsSetColourParams; result: ClipsSetColourResult };
  "clips.setLane": { params: ClipsSetLaneParams; result: ClipsSetLaneResult };
  "clips.comp": { params: ClipsCompParams; result: ClipsCompResult };
  "clips.setEnvelope": { params: ClipsSetEnvelopeParams; result: ClipsSetEnvelopeResult };
  "clips.reverse": { params: ClipsReverseParams; result: ClipsReverseResult };
  "clips.normalize": { params: ClipsNormalizeParams; result: ClipsNormalizeResult };
  "clips.transients": { params: ClipsTransientsParams; result: ClipsTransientsResult };
  "clips.toMidi": { params: ClipsToMidiParams; result: ClipsToMidiResult };
  "clips.toTracksByPitch": { params: ClipsToTracksByPitchParams; result: ClipsToTracksByPitchResult };
  "clips.callAndAnswer": { params: ClipsCallAndAnswerParams; result: ClipsCallAndAnswerResult };
  "clips.fromLooper": { params: ClipsFromLooperParams; result: ClipsFromLooperResult };
  "clips.slice": { params: ClipsSliceParams; result: ClipsSliceResult };
  "clips.peaks": { params: ClipsPeaksParams; result: ClipsPeaksResult };
  "ports.register": { params: PortsRegisterParams; result: PortsRegisterResult };
  "ports.unregister": { params: PortsUnregisterParams; result: PortsUnregisterResult };
  "ports.list": { params: Record<string, never>; result: PortsListResult };
  "signals.registerType": { params: SignalsRegisterTypeParams; result: SignalsRegisterTypeResult };
  "signals.listTypes": { params: Record<string, never>; result: SignalsListTypesResult };
  "signals.get": { params: SignalsGetParams; result: SignalsGetResult };
  "signals.set": { params: SignalsSetParams; result: SignalsSetResult };
  "signals.setLane": { params: SignalsSetLaneParams; result: SignalsSetLaneResult };
  "project.preload": { params: ProjectPreloadParams; result: ProjectPreloadResult };
  "show.get": { params: Record<string, never>; result: ShowGetResult };
  "show.set": { params: ShowSetParams; result: ShowSetResult };
  "bus.post": { params: BusPostParams; result: BusPostResult };
  "clips.setControls": { params: ClipsSetControlsParams; result: ClipsSetControlsResult };
  "markers.list": { params: Record<string, never>; result: MarkersListResult };
  "markers.add": { params: MarkersAddParams; result: MarkersAddResult };
  "markers.writeForm": { params: MarkersWriteFormParams; result: MarkersWriteFormResult };
  "markers.fromClips": { params: MarkersFromClipsParams; result: MarkersFromClipsResult };
  "markers.nameByParts": { params: MarkersNameByPartsParams; result: MarkersNameByPartsResult };
  "markers.form": { params: MarkersFormParams; result: MarkersFormResult };
  "markers.outline": { params: MarkersOutlineParams; result: MarkersOutlineResult };
  "markers.update": { params: MarkersUpdateParams; result: MarkersUpdateResult };
  "markers.remove": { params: MarkersRemoveParams; result: MarkersRemoveResult };
  "markers.duplicateSection": { params: MarkersDuplicateSectionParams; result: MarkersDuplicateSectionResult };
  "markers.fillSections": { params: MarkersFillSectionsParams; result: MarkersFillSectionsResult };
  "markers.transposeSection": { params: MarkersTransposeSectionParams; result: MarkersTransposeSectionResult };
  "markers.fadeSection": { params: MarkersFadeSectionParams; result: MarkersFadeSectionResult };
  "markers.fadeOutEnding": { params: Record<string, never>; result: MarkersFadeOutEndingResult };
  "markers.repeatLifted": { params: MarkersRepeatLiftedParams; result: MarkersRepeatLiftedResult };
  "markers.addIntro": { params: MarkersAddIntroParams; result: MarkersAddIntroResult };
  "markers.addBridge": { params: MarkersAddBridgeParams; result: MarkersAddBridgeResult };
  "markers.addPreChorus": { params: MarkersAddPreChorusParams; result: MarkersAddPreChorusResult };
  "markers.addSolo": { params: MarkersAddSoloParams; result: MarkersAddSoloResult };
  "markers.solo": { params: MarkersSoloParams; result: MarkersSoloResult };
  "markers.muteTrack": { params: MarkersMuteTrackParams; result: MarkersMuteTrackResult };
  "markers.breakDown": { params: MarkersBreakDownParams; result: MarkersBreakDownResult };
  "markers.stagger": { params: MarkersStaggerParams; result: MarkersStaggerResult };
  "markers.drumFeel": { params: MarkersDrumFeelParams; result: MarkersDrumFeelResult };
  "markers.removeSection": { params: MarkersRemoveSectionParams; result: MarkersRemoveSectionResult };
  "markers.moveSection": { params: MarkersMoveSectionParams; result: MarkersMoveSectionResult };
  "markers.resizeSection": { params: MarkersResizeSectionParams; result: MarkersResizeSectionResult };
  "markers.insertSection": { params: MarkersInsertSectionParams; result: MarkersInsertSectionResult };
  "markers.breakBefore": { params: MarkersBreakBeforeParams; result: MarkersBreakBeforeResult };
  "markers.fillBefore": { params: MarkersFillBeforeParams; result: MarkersFillBeforeResult };
  "markers.crash": { params: MarkersCrashParams; result: MarkersCrashResult };
  "markers.turnaround": { params: MarkersTurnaroundParams; result: MarkersTurnaroundResult };
  "markers.setChords": { params: MarkersSetChordsParams; result: MarkersSetChordsResult };
  "markers.pickup": { params: MarkersPickupParams; result: MarkersPickupResult };
  "markers.buildInto": { params: MarkersBuildIntoParams; result: MarkersBuildIntoResult };
  "markers.scaleVelocities": { params: MarkersScaleVelocitiesParams; result: MarkersScaleVelocitiesResult };
  "markers.doubleOctave": { params: MarkersDoubleOctaveParams; result: MarkersDoubleOctaveResult };
  "markers.swapParts": { params: MarkersSwapPartsParams; result: MarkersSwapPartsResult };
  "markers.turnChords": { params: MarkersTurnChordsParams; result: MarkersTurnChordsResult };
  "markers.sketchSong": { params: MarkersSketchSongParams; result: MarkersSketchSongResult };
  "markers.arrangeByName": { params: Record<string, never>; result: MarkersArrangeByNameResult };
  "markers.dynamicsByName": { params: Record<string, never>; result: MarkersDynamicsByNameResult };
  "markers.varyByName": { params: Record<string, never>; result: MarkersVaryByNameResult };
  "mixer.controls": { params: MixerControlsParams; result: MixerControlsResult };
  "mixer.setControl": { params: MixerSetControlParams; result: MixerSetControlResult };
  "mixer.pinControl": { params: MixerPinControlParams; result: MixerPinControlResult };
  "mixer.unpinControl": { params: MixerUnpinControlParams; result: MixerUnpinControlResult };
  "mixer.declareControls": { params: MixerDeclareControlsParams; result: MixerDeclareControlsResult };
  "mixer.groups": { params: Record<string, never>; result: MixerGroupsResult };
  "mixer.addGroup": { params: MixerAddGroupParams; result: MixerAddGroupResult };
  "mixer.updateGroup": { params: MixerUpdateGroupParams; result: MixerUpdateGroupResult };
  "mixer.duplicateGroup": { params: MixerDuplicateGroupParams; result: MixerDuplicateGroupResult };
  "mixer.removeGroup": { params: MixerRemoveGroupParams; result: MixerRemoveGroupResult };
  "mixer.learn": { params: MixerLearnParams; result: MixerLearnResult };
  "mixer.oscControl": { params: MixerOscControlParams; result: MixerOscControlResult };
  "mixer.unlearn": { params: MixerUnlearnParams; result: MixerUnlearnResult };
  "mixer.meters": { params: Record<string, never>; result: MixerMetersResult };
  "mixer.resetMeters": { params: MixerResetMetersParams; result: MixerResetMetersResult };
  "mixer.loudness": { params: MixerLoudnessParams; result: MixerLoudnessResult };
  "mixer.spectrum": { params: MixerSpectrumParams; result: MixerSpectrumResult };
  "mixer.setSlotBypass": { params: MixerSetSlotBypassParams; result: MixerSetSlotBypassResult };
  "mixer.setSlotMix": { params: MixerSetSlotMixParams; result: MixerSetSlotMixResult };
  "mixer.setSlotSidechain": { params: MixerSetSlotSidechainParams; result: MixerSetSlotSidechainResult };
  "mixer.moveSlot": { params: MixerMoveSlotParams; result: MixerMoveSlotResult };
  "mixer.removeSlot": { params: MixerRemoveSlotParams; result: MixerRemoveSlotResult };
  "mixer.modulatorTypes": { params: Record<string, never>; result: MixerModulatorTypesResult };
  "mixer.modulators": { params: MixerModulatorsParams; result: MixerModulatorsResult };
  "mixer.setModulators": { params: MixerSetModulatorsParams; result: MixerSetModulatorsResult };
  "mixer.addModulator": { params: MixerAddModulatorParams; result: MixerAddModulatorResult };
  "mixer.removeModulator": { params: MixerRemoveModulatorParams; result: MixerRemoveModulatorResult };
  "mixer.setModulatorSetting": { params: MixerSetModulatorSettingParams; result: MixerSetModulatorSettingResult };
  "mixer.routeModulator": { params: MixerRouteModulatorParams; result: MixerRouteModulatorResult };
  "kinds.list": { params: Record<string, never>; result: KindsListResult };
  "kinds.get": { params: KindsGetParams; result: KindsGetResult };
  "kinds.register": { params: KindsRegisterParams; result: KindsRegisterResult };
  "kinds.unregister": { params: KindsUnregisterParams; result: KindsUnregisterResult };
  "kinds.setEnabled": { params: KindsSetEnabledParams; result: KindsSetEnabledResult };
  "kinds.reload": { params: Record<string, never>; result: KindsReloadResult };
  "library.list": { params: LibraryListParams; result: LibraryListResult };
  "library.setEnabled": { params: LibrarySetEnabledParams; result: LibrarySetEnabledResult };
  "library.reload": { params: LibraryReloadParams; result: LibraryReloadResult };
  "library.remove": { params: LibraryRemoveParams; result: LibraryRemoveResult };
  "performance.get": { params: Record<string, never>; result: PerformanceGetResult };
  "performance.reset": { params: Record<string, never>; result: PerformanceResetResult };
  "samples.roots": { params: Record<string, never>; result: SamplesRootsResult };
  "samples.addRoot": { params: SamplesAddRootParams; result: SamplesAddRootResult };
  "samples.removeRoot": { params: SamplesRemoveRootParams; result: SamplesRemoveRootResult };
  "samples.scan": { params: SamplesScanParams; result: SamplesScanResult };
  "samples.sources": { params: Record<string, never>; result: SamplesSourcesResult };
  "samples.addRemote": { params: SamplesAddRemoteParams; result: SamplesAddRemoteResult };
  "samples.removeRemote": { params: SamplesRemoveRemoteParams; result: SamplesRemoveRemoteResult };
  "samples.fetch": { params: SamplesFetchParams; result: SamplesFetchResult };
  "samples.arrived": { params: SamplesArrivedParams; result: SamplesArrivedResult };
  "samples.search": { params: SamplesSearchParams; result: SamplesSearchResult };
  "samples.get": { params: SamplesGetParams; result: SamplesGetResult };
  "samples.update": { params: SamplesUpdateParams; result: SamplesUpdateResult };
  "samples.facets": { params: Record<string, never>; result: SamplesFacetsResult };
  "samples.renameCollection": { params: SamplesRenameCollectionParams; result: SamplesRenameCollectionResult };
  "samples.preview": { params: SamplesPreviewParams; result: SamplesPreviewResult };
  "samples.stopPreview": { params: Record<string, never>; result: SamplesStopPreviewResult };
  "samples.previewState": { params: Record<string, never>; result: SamplesPreviewStateResult };
  "samples.missing": { params: Record<string, never>; result: SamplesMissingResult };
  "samples.relink": { params: SamplesRelinkParams; result: SamplesRelinkResult };
  "samples.relinkFound": { params: Record<string, never>; result: SamplesRelinkFoundResult };
  "tracks.setMidiOutput": { params: TracksSetMidiOutputParams; result: TracksSetMidiOutputResult };
  "tracks.playNote": { params: TracksPlayNoteParams; result: TracksPlayNoteResult };
  "racks.get": { params: RacksGetParams; result: RacksGetResult };
  "racks.set": { params: RacksSetParams; result: RacksSetResult };
  "racks.group": { params: RacksGroupParams; result: RacksGroupResult };
  "racks.presets": { params: RacksPresetsParams; result: RacksPresetsResult };
  "midifx.list": { params: MidifxListParams; result: MidifxListResult };
  "midifx.add": { params: MidifxAddParams; result: MidifxAddResult };
  "midifx.set": { params: MidifxSetParams; result: MidifxSetResult };
  "midifx.remove": { params: MidifxRemoveParams; result: MidifxRemoveResult };
  "midifx.move": { params: MidifxMoveParams; result: MidifxMoveResult };
  "midifx.setBypass": { params: MidifxSetBypassParams; result: MidifxSetBypassResult };
  "midifx.setParameter": { params: MidifxSetParameterParams; result: MidifxSetParameterResult };
  "midifx.presets": { params: MidifxPresetsParams; result: MidifxPresetsResult };
  "midifx.applyPreset": { params: MidifxApplyPresetParams; result: MidifxApplyPresetResult };
  "midifx.savePreset": { params: MidifxSavePresetParams; result: MidifxSavePresetResult };
  "midifx.removePreset": { params: MidifxRemovePresetParams; result: MidifxRemovePresetResult };
  "midifx.catalog": { params: Record<string, never>; result: MidifxCatalogResult };
  "mixer.setAutomationMode": { params: MixerSetAutomationModeParams; result: MixerSetAutomationModeResult };
  "mixer.reenableAutomation": { params: MixerReenableAutomationParams; result: MixerReenableAutomationResult };
  "mixer.touchControl": { params: MixerTouchControlParams; result: MixerTouchControlResult };
  "mixer.shiftAutomation": { params: MixerShiftAutomationParams; result: MixerShiftAutomationResult };
  "mixer.setAutomationFollowsClips": { params: MixerSetAutomationFollowsClipsParams; result: MixerSetAutomationFollowsClipsResult };
  "transport.setQuantize": { params: TransportSetQuantizeParams; result: TransportSetQuantizeResult };
  "cues.list": { params: Record<string, never>; result: CuesListResult };
  "cues.add": { params: CuesAddParams; result: CuesAddResult };
  "cues.update": { params: CuesUpdateParams; result: CuesUpdateResult };
  "cues.remove": { params: CuesRemoveParams; result: CuesRemoveResult };
  "cues.move": { params: CuesMoveParams; result: CuesMoveResult };
  "cues.fromMarkers": { params: Record<string, never>; result: CuesFromMarkersResult };
  "cues.get": { params: Record<string, never>; result: CuesGetResult };
  "cues.go": { params: Record<string, never>; result: CuesGoResult };
  "cues.jump": { params: CuesJumpParams; result: CuesJumpResult };
  "cues.cancel": { params: Record<string, never>; result: CuesCancelResult };
  "drums.get": { params: DrumsGetParams; result: DrumsGetResult };
  "drums.set": { params: DrumsSetParams; result: DrumsSetResult };
  "drums.setPad": { params: DrumsSetPadParams; result: DrumsSetPadResult };
  "drums.hit": { params: DrumsHitParams; result: DrumsHitResult };
  "drums.lights": { params: DrumsLightsParams; result: DrumsLightsResult };
  "drums.catalog": { params: Record<string, never>; result: DrumsCatalogResult };
}

/** Every event, by name: the data it carries. */
export interface Events {
  /** The transport started, stopped, started or stopped recording, moved, or its loop changed. */
  "transport.changed": TransportState;
  /** Where every clock is now. About 20 times a second while playing, and once on stop. */
  "clocks.tick": ClockTick;
  /** A clock's tempo, meter or link changed, from the API or the app. */
  "clocks.changed": ClockState;
  /** Tracks were added, removed or reordered. */
  "tracks.changed": TrackList;
  /** A track's settings changed, from the API or the app. */
  "track.changed": Track;
  /** A track's clips changed. */
  "clips.changed": {
  track: TrackId;
  clips: Clip[];
};
  /** A slot finished loading, was emptied, or was bypassed for CPU. */
  "slot.changed": SlotState;
  /** A group, a strip's routing, automation or controls, or a parameter changed, from the API or the app. When the mix outputs change, strip is "mix". */
  "mixer.changed": {
  /** The track or group that changed, or "mix" for the mix outputs. */
  strip: string;
  /** True when a group was removed. */
  removed?: boolean;
  bus?: Bus;
  routing?: Strip;
  group?: Group;
};
  /** An export started, moved on (about 10 times a second), finished, failed or was cancelled. */
  "export.progress": ExportStatus;
  /** A listen for levels (`tracks.levelByListening`) started or ended; when it ended, `tracks` says what was heard and where each fader went. */
  "tracks.listening": ListenStatus;
  /** A project was opened, created or saved, or got unsaved changes. */
  "project.changed": ProjectState;
  /** A recording pass ended and its clips are on their tracks. */
  "recording.finished": {
  tracks: TrackId[];
};
  /** Something failed in the background, such as a slot that could not load. */
  "session.error": {
  message: string;
  track?: TrackId;
  slot?: number;
};
  /** An extension was installed, removed, started, stopped, crashed or restarted. */
  "extensions.changed": Extension;
  /** A line an extension printed (stdout or stderr), or a note from Signalbox about it (host). */
  "extensions.log": {
  extension: ExtensionId;
  /** host: a line from Signalbox about the extension (started, reloaded, exited). */
  stream: "stdout" | "stderr" | "host";
  line: string;
};
  /** What an output port should show at atMs: every lane routed to it and the cues since the last frame. Sent only to the connection that registered the port, without subscribing. */
  "ports.frame": PortFrame;
  /** Show-safe was turned on or off, or the preloaded project changed or finished loading. */
  "show.changed": ShowState;
  /** A message someone sent with bus.post. */
  "bus.message": BusMessage;
  /** The theme in use changed: switched, or its file was edited. Also sent when themes were added or removed. */
  "theme.changed": {
  active: ThemeId;
};
  /** The window layout in use changed: switched, saved, removed, or rearranged by the user. */
  "layout.changed": {
  active: LayoutId;
};
  /** Markers were added, removed, renamed or moved, from the API, the app or an undo. */
  "markers.changed": MarkerList;
  /** The audio ran late or the device dropped out. Sent at most once a second while it keeps happening. */
  "performance.dropout": Performance;
  /** The sample library changed: a scan made progress or finished, or a sample was tagged, starred or corrected. At most a few times a second. */
  "samples.changed": SampleScan;
  /** Someone asked for an away sample (samples.fetch, or a preview of it). The extension named in provider downloads the file to path and calls samples.arrived. */
  "samples.fetchRequested": {
  path: string;
  provider: string;
};
  /** The cue list changed: a cue was added, removed, moved or changed, or a marker it uses moved. */
  "cues.changed": CueList;
  /** The current cue, a queued jump or a wait changed: a cue started, stopped, or is counting down. */
  "cues.state": CueState;
  /** Pads of a drum rack started or stopped sounding: for lights on pad controllers. Sent at most about 20 times a second, only to subscribers. */
  "drums.pads": {
  track: TrackId;
  slot: number;
  /** Only the pads that changed. */
  pads: DrumPadLight[];
};
}

export type MethodName = keyof Methods;

export const METHOD_NAMES: MethodName[] = ["session.hello","transport.play","transport.stop","transport.get","transport.record","transport.locate","transport.setLoop","transport.setPunch","transport.setCountIn","transport.setMetronome","clocks.list","clocks.get","clocks.add","clocks.setTempo","clocks.setMeter","clocks.setKey","clocks.keyChords","clocks.progressions","clocks.chordNumerals","clocks.chordChart","clocks.writeChart","clocks.setTuning","clocks.tunings","clocks.setKeyChanges","clocks.setChords","clocks.colourChords","clocks.stepBass","clocks.fitParts","clocks.paceChords","clocks.pushChords","clocks.repeatChords","clocks.writeChords","clocks.chordsFromClip","clocks.chordsFromParts","clocks.keyFromParts","clocks.keyFromChords","clocks.keyFromClip","clocks.tempoFromClip","clocks.setTempoChanges","clocks.slowEnding","clocks.setMeterChanges","clocks.link","clocks.unlink","tracks.list","tracks.get","tracks.add","tracks.duplicate","tracks.transpose","tracks.swapClips","tracks.remove","tracks.removeEmpty","tracks.move","tracks.freeze","tracks.bounce","tracks.bounceRange","tracks.unfreeze","tracks.update","tracks.spreadPans","tracks.instrumentsByName","tracks.effectsByName","tracks.roughLevels","tracks.levelByListening","tracks.listening","tracks.setInput","slots.set","clips.addMidi","clips.addAudio","clips.setNotes","clips.quantize","clips.glide","clips.legato","clips.fromChords","clips.partsFromChords","clips.addEnding","clips.addCountIn","clips.transpose","clips.mirror","clips.divideNotes","clips.joinNotes","clips.keepLine","clips.thin","clips.foldNotes","clips.applyRhythm","clips.describe","clips.rotate","clips.fitToChords","clips.turnChords","clips.arpeggiate","clips.harmonize","clips.echo","clips.setNoteLengths","clips.setVelocities","clips.scaleNotes","clips.double","clips.humanize","clips.strum","clips.move","clips.setLength","clips.remove","mixer.get","mixer.addBus","mixer.removeBus","mixer.updateBus","mixer.setBusSlot","mixer.strip","mixer.setOutput","mixer.setMixTarget","mixer.setSend","mixer.setAutomation","mixer.setAutomationEnabled","mixer.parameters","mixer.readouts","mixer.setParameter","mixer.resetParameters","mixer.varyParameters","mixer.presets","mixer.applyPreset","mixer.stepPreset","mixer.savePreset","mixer.removePreset","export.start","export.measure","export.get","export.cancel","project.history","project.undo","project.redo","project.insertTime","project.deleteTime","project.duplicateTime","project.transpose","project.humanize","project.swing","project.get","project.describe","project.review","project.finish","project.fromChart","project.stockChart","project.styles","project.restyle","project.new","project.templates","project.saveTemplate","project.save","project.open","theme.list","theme.get","theme.set","theme.save","theme.remove","theme.tokens","theme.check","layout.list","layout.get","layout.set","layout.save","layout.remove","layout.check","extensions.list","extensions.install","extensions.uninstall","extensions.setEnabled","extensions.restart","extensions.grant","extensions.logs","events.subscribe","events.unsubscribe","sync.get","sync.set","clips.trim","clips.split","clips.arrange","clips.splitAt","clips.crop","clips.clear","clips.link","clips.unlink","clips.capture","clips.join","clips.duplicate","clips.repeat","clips.setLoop","clips.setPattern","clips.setFades","clips.crossfade","clips.setWarp","clips.warpToGrid","clips.setGain","clips.setFollowTempo","clips.rename","clips.setMuted","clips.setColour","clips.setLane","clips.comp","clips.setEnvelope","clips.reverse","clips.normalize","clips.transients","clips.toMidi","clips.toTracksByPitch","clips.callAndAnswer","clips.fromLooper","clips.slice","clips.peaks","ports.register","ports.unregister","ports.list","signals.registerType","signals.listTypes","signals.get","signals.set","signals.setLane","project.preload","show.get","show.set","bus.post","clips.setControls","markers.list","markers.add","markers.writeForm","markers.fromClips","markers.nameByParts","markers.form","markers.outline","markers.update","markers.remove","markers.duplicateSection","markers.fillSections","markers.transposeSection","markers.fadeSection","markers.fadeOutEnding","markers.repeatLifted","markers.addIntro","markers.addBridge","markers.addPreChorus","markers.addSolo","markers.solo","markers.muteTrack","markers.breakDown","markers.stagger","markers.drumFeel","markers.removeSection","markers.moveSection","markers.resizeSection","markers.insertSection","markers.breakBefore","markers.fillBefore","markers.crash","markers.turnaround","markers.setChords","markers.pickup","markers.buildInto","markers.scaleVelocities","markers.doubleOctave","markers.swapParts","markers.turnChords","markers.sketchSong","markers.arrangeByName","markers.dynamicsByName","markers.varyByName","mixer.controls","mixer.setControl","mixer.pinControl","mixer.unpinControl","mixer.declareControls","mixer.groups","mixer.addGroup","mixer.updateGroup","mixer.duplicateGroup","mixer.removeGroup","mixer.learn","mixer.oscControl","mixer.unlearn","mixer.meters","mixer.resetMeters","mixer.loudness","mixer.spectrum","mixer.setSlotBypass","mixer.setSlotMix","mixer.setSlotSidechain","mixer.moveSlot","mixer.removeSlot","mixer.modulatorTypes","mixer.modulators","mixer.setModulators","mixer.addModulator","mixer.removeModulator","mixer.setModulatorSetting","mixer.routeModulator","kinds.list","kinds.get","kinds.register","kinds.unregister","kinds.setEnabled","kinds.reload","library.list","library.setEnabled","library.reload","library.remove","performance.get","performance.reset","samples.roots","samples.addRoot","samples.removeRoot","samples.scan","samples.sources","samples.addRemote","samples.removeRemote","samples.fetch","samples.arrived","samples.search","samples.get","samples.update","samples.facets","samples.renameCollection","samples.preview","samples.stopPreview","samples.previewState","samples.missing","samples.relink","samples.relinkFound","tracks.setMidiOutput","tracks.playNote","racks.get","racks.set","racks.group","racks.presets","midifx.list","midifx.add","midifx.set","midifx.remove","midifx.move","midifx.setBypass","midifx.setParameter","midifx.presets","midifx.applyPreset","midifx.savePreset","midifx.removePreset","midifx.catalog","mixer.setAutomationMode","mixer.reenableAutomation","mixer.touchControl","mixer.shiftAutomation","mixer.setAutomationFollowsClips","transport.setQuantize","cues.list","cues.add","cues.update","cues.remove","cues.move","cues.fromMarkers","cues.get","cues.go","cues.jump","cues.cancel","drums.get","drums.set","drums.setPad","drums.hit","drums.lights","drums.catalog"];
export const EVENT_NAMES: EventName[] = ["transport.changed","clocks.tick","clocks.changed","tracks.changed","track.changed","clips.changed","slot.changed","mixer.changed","export.progress","tracks.listening","project.changed","recording.finished","session.error","extensions.changed","extensions.log","ports.frame","show.changed","bus.message","theme.changed","layout.changed","markers.changed","performance.dropout","samples.changed","samples.fetchRequested","cues.changed","cues.state","drums.pads"];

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
     * Stops the transport (and recording), silences held notes and moves every clock back to quarter 0.
     */
    stop: (): Promise<TransportStopResult> => this.caller.call("transport.stop", {}),
    /**
     * Read the transport state.
     */
    get: (): Promise<TransportGetResult> => this.caller.call("transport.get", {}),
    /**
     * Start or stop recording.
     * Recording starts playback if it is stopped. Each armed track gets a new clip when recording stops; recording.finished reports it.
     */
    record: (params: TransportRecordParams): Promise<TransportRecordResult> => this.caller.call("transport.record", params ?? {}),
    /**
     * Move the playhead.
     * Every clock jumps to where it would be at that moment. Works while playing or stopped. While playing with launch quantize on, it waits for the next grid line (see transport.setQuantize).
     */
    locate: (params: TransportLocateParams): Promise<TransportLocateResult> => this.caller.call("transport.locate", params ?? {}),
    /**
     * Turn the loop on or off and set its range.
     * Errors: InvalidValue.
     */
    setLoop: (params: TransportSetLoopParams): Promise<TransportSetLoopResult> => this.caller.call("transport.setLoop", params ?? {}),
    /**
     * Turn punch in/out on or off and set its range.
     * With punch on, transport.record only records between inSeconds and outSeconds. Pressed before the punch-in point, Record plays and drops into record there on the exact sample (TransportState.recordWaiting is true until then); at the punch-out point recording ends and playback carries on. Pressed past the punch-out point, Record records as if punch were off. Saved with the project. Undoable.
     * Errors: InvalidValue.
     */
    setPunch: (params: TransportSetPunchParams): Promise<TransportSetPunchResult> => this.caller.call("transport.setPunch", params ?? {}),
    /**
     * Set how many bars are counted in before recording.
     * When Record is pressed while stopped, the engine first clicks this many bars of the first clock, at the tempo and meter under the playhead, while the playhead stands still; recording then starts on the sample the last bar ends. TransportState.recordWaiting is true and countInLeftSeconds counts down meanwhile. Play, Stop or record off during the count cancels it. No count-in happens when Record is pressed while already playing. Saved with the project.
     * Errors: InvalidValue.
     */
    setCountIn: (params: TransportSetCountInParams): Promise<TransportSetCountInResult> => this.caller.call("transport.setCountIn", params ?? {}),
    /**
     * Turn the metronome on or off, and say where it clicks.
     * A click on every beat of a clock while playing, higher on the bar line. It is never part of an export, a bounce or a freeze. By default it goes to outputs 1-2 at full level and follows the first clock. `output` sends it (and the count-in) to another pair, such as 3 for outputs 3-4 feeding in-ears, so the audience does not hear it; a pair the audio device does not have stays silent. `levelDb` sets how loud, `clock` which clock it follows. What is left out stays as it was. Saved with the project.
     * Errors: NotFound, InvalidValue.
     */
    setMetronome: (params: TransportSetMetronomeParams): Promise<TransportSetMetronomeResult> => this.caller.call("transport.setMetronome", params ?? {}),
    /**
     * Set launch quantize: when locates, Stop and cue jumps happen while playing.
     * Saved with the project. See LaunchQuantize.
     */
    setQuantize: (params: TransportSetQuantizeParams): Promise<TransportSetQuantizeResult> => this.caller.call("transport.setQuantize", params ?? {}),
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
     * Add a clock.
     * The new clock starts at the current position of the timeline. Up to 64 clocks.
     * Errors: Limit, ShowLocked.
     */
    add: (params?: ClocksAddParams): Promise<ClocksAddResult> => this.caller.call("clocks.add", params ?? {}),
    /**
     * Change a clock's tempo.
     * The change applies within one audio block and keeps the clock's position continuous. Setting the tempo of a linked clock unlinks it first. Clocks linked to this one follow the new tempo.
     * Errors: NotFound.
     */
    setTempo: (params: ClocksSetTempoParams): Promise<ClocksSetTempoResult> => this.caller.call("clocks.setTempo", params ?? {}),
    /**
     * Change a clock's meter.
     * Applies within one audio block. Metronome tracks on the clock follow the new meter.
     * Errors: NotFound, ShowLocked.
     */
    setMeter: (params: ClocksSetMeterParams): Promise<ClocksSetMeterResult> => this.caller.call("clocks.setMeter", params ?? {}),
    /**
     * Set or clear the key of a clock.
     * A clock's key is the root note and scale of everything that follows it. Scale MIDI effects whose Key is set to Clock move notes into it, and the piano roll shades the notes outside it. It changes no notes by itself, except in pattern clips written in steps of the key (`s1 s3 s5`), which are read again in the new key. Leave out scale to clear the key. It is one undo step and is saved with the project.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setKey: (params: ClocksSetKeyParams): Promise<ClocksSetKeyResult> => this.caller.call("clocks.setKey", params ?? {}),
    /**
     * List the chords a clock's key offers: one on each step of its scale.
     * The chords built in thirds on each step of the key in force on the clock (C major gives C, Dm, Em, F, G, Am, Bdim; with `sevenths`, Cmaj7, Dm7, Em7, Fmaj7, G7, Am7, Bm7b5). Use them to write a progression that fits: `clocks.setChords` or `clocks.writeChords` takes them from here. Only scales of seven notes have them; a step whose stack of thirds is no chord in the list is left out. Changes nothing. Refused when the clock has no key at that place.
     * Errors: NotFound, InvalidValue.
     */
    keyChords: (params: ClocksKeyChordsParams): Promise<ClocksKeyChordsResult> => this.caller.call("clocks.keyChords", params ?? {}),
    /**
     * List stock chord progressions spelled in a clock's key.
     * The progressions the chord menu's Write a progression from here offers, in the key of the clock: each as the steps of the scale its chords stand on and as chord text, a bar a chord, ready for `clocks.writeChords` (`C | G | Am | F`). Some have a name (Canon, Twelve-bar blues); the others are known by their chords. A scale without seven notes offers no chords and so no progressions. To make each chord last two bars or half a bar afterwards, use `clocks.paceChords`. Changes nothing.
     * Errors: NotFound, InvalidValue.
     */
    progressions: (params: ClocksProgressionsParams): Promise<ClocksProgressionsResult> => this.caller.call("clocks.progressions", params ?? {}),
    /**
     * Read a clock's chords as Roman numerals in its key.
     * What each chord on the chord lane is in the key at its place: G7 in C major is `V7`, A minor `vi`, Bb `bVII`. Numerals say how a progression works whatever key it is in, which is what an agent needs to compare it with another, continue it or explain it. The numeral counts the steps of the key's own scale when it has seven notes (in A minor, C is `III`) and of the major scale otherwise; small letters mean a minor third; `°` is diminished and `ø` half diminished. `inKey` says whether every tone of the chord is a note of the scale. A chord where the clock has no key has `numeral`, `inKey` and `key` null. `text` is the numerals in order, one space apart. Read-only.
     * Errors: NotFound.
     */
    chordNumerals: (params: ClocksChordNumeralsParams): Promise<ClocksChordNumeralsResult> => this.caller.call("clocks.chordNumerals", params ?? {}),
    /**
     * Read the song's chords as a chart: sections, bars and bar lines.
     * The chord lane written out the way a player reads it. The first line has the key at the start, the tempo and the meter. Then comes each section of the song (the stretch from one marker to the next, as `markers.outline` finds them; what lies before the first marker is called Start) with its name and length, and its bars four to a line between bar lines: `| Dm9 | G13 | Cmaj9 | A7b13 |`. Chords that share a bar stand side by side, and a bar that repeats the single chord of the bar before is written `%`. With `numerals` the chords are written by their place in the key at each chord (`ii9`, `V13`), which reads the same in any key and goes back in through `clocks.writeChords`; a chord where the clock has no key keeps its name. A song without markers or clips is charted as one stretch to the end of its last chord's bar. Refused with 1004 when the clock has no chords. Read-only.
     * Errors: NotFound, InvalidValue.
     */
    chordChart: (params: ClocksChordChartParams): Promise<ClocksChordChartResult> => this.caller.call("clocks.chordChart", params ?? {}),
    /**
     * Write a whole chord chart: rows of chords and the names of the sections.
     * A song's harmony and form in one text, the way charts are passed around. Each line is a row of chords as `clocks.writeChords` reads them (`| C | % | F G | G7 |`, or without bar lines a bar for each chord; numerals and numbers where the clock has a key at `at`), or the name of the section that starts with the next row. A line is a name when it is not chords, and always when it ends in `:`, stands in `[brackets]` or carries a note in parentheses such as `(8 bars)`, which is how to name a section `A` or `B`. Blank lines are skipped, and so is a first line that tells the tempo, so what `clocks.chordChart` returns can be written back as it is. The chords are written from `at` on as by `clocks.writeChords`, and each named section gets a marker where its first row starts, the same name in the same colour; when the chart names any section, markers that were inside the stretch it covers are replaced. One undo step. Fails with 1004 and changes nothing when the chart has no chords or a word in a row of chords is not a chord.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    writeChart: (params: ClocksWriteChartParams): Promise<ClocksWriteChartResult> => this.caller.call("clocks.writeChart", params ?? {}),
    /**
     * Set or clear the tuning of a clock.
     * A clock's tuning says where each key sounds when it is not the usual twelve equal steps to the octave. Every note the clock's tracks play (from clips, from their MIDI effects and from a keyboard played live) then sounds at the nearest key to its tuned pitch, on a MIDI channel of its own with a pitch bend for the rest, the way notes with expression do (MPE): the built-in synth, MPE instruments and MPE hardware play it as written. Clips and MIDI effects keep working with the notes as written; the tuning is applied last, just before the instrument. Give one of `preset` (an id from clocks.tunings), `cents` (the steps of one period above the root, rising, the last one the period: 1200 for an octave) or `scala` (the text of a Scala .scl file). With none of them the clock goes back to twelve equal steps. `a4` is concert pitch, with or without one of those: what the A above middle C sounds at in Hz (432, say), which moves every key by the same amount; left out, it is 440. A tuning with N steps repeats every N keys, so with 19 equal steps an octave is 19 keys. `keys` is a keyboard map for when the keys should not simply take the notes one after another: one entry for each key of a round starting at the root, each the note of the scale that key plays (0 is the root's own) or -1 for a key that stays silent; a seven-note scale on the white keys is [0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6]. It is one undo step and is saved with the project.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setTuning: (params: ClocksSetTuningParams): Promise<ClocksSetTuningResult> => this.caller.call("clocks.setTuning", params ?? {}),
    /**
     * List the tunings that come with Signalbox.
     * The presets clocks.setTuning takes by id: just intonation, historical temperaments, equal divisions of the octave and Bohlen-Pierce. Each comes with its steps in cents, so a program can show or change them and send the result as `cents`.
     */
    tunings: (): Promise<ClocksTuningsResult> => this.caller.call("clocks.tunings", {}),
    /**
     * Set the key changes along a clock.
     * The key from `clocks.setKey` holds from the clock's start. Each change here takes over from its place on: Scale MIDI effects whose Key is set to Clock follow the key in force at each note. A change with no scale is a stretch with no key. The list replaces the one before and an empty list clears it; two changes at one place keep the later one, and a change that repeats the key before it is dropped. It is one undo step and is saved with the project.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setKeyChanges: (params: ClocksSetKeyChangesParams): Promise<ClocksSetKeyChangesResult> => this.caller.call("clocks.setKeyChanges", params ?? {}),
    /**
     * Set the chords along a clock.
     * A clock can carry a chord progression: each chord holds from its quarter until the next one. Scale MIDI effects whose Key is set to Chord move notes onto the tones of the chord playing at that moment, the arrangement shows the chords above the ruler, and programs read them from `state.get` to write parts that fit. The list replaces the one before; an empty list clears it. A chord of type `none` marks a stretch with no chord. It is one undo step and is saved with the project.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setChords: (params: ClocksSetChordsParams): Promise<ClocksSetChordsResult> => this.caller.call("clocks.setChords", params ?? {}),
    /**
     * Make a clock's chords plainer or richer: triads, sevenths or ninths.
     * The chords that start from `from` up to `to` (all of them when both are left out) become their plain triads, or gain a seventh or a ninth. When the clock has a key at `from` the sevenths and ninths are the key's own: in C major C becomes Cmaj7, G becomes G7, and E minor stays a seventh when ninths are asked for, its ninth lying outside the key. Without a key a major chord gets a major seventh and a minor chord a minor seventh, and a chord that already has a seventh keeps its kind. Suspended and augmented chords and `none` are left alone; a bass note stays. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    colourChords: (params: ClocksColourChordsParams): Promise<ClocksColourChordsResult> => this.caller.call("clocks.colourChords", params ?? {}),
    /**
     * Put thirds and fifths in the bass where that makes the bass line move by step.
     * Among the chords that start in the stretch, one whose root leaps from the bass note before it gets its third or its fifth in the bass when that note lies a step (one or two semitones) from the bass note before and from the bass note after: C G Am becomes C G/B Am. Chords that already connect by step, chords that have a bass note of their own, and those no inversion helps are left alone, as are the first and last chord of the lane. With `roots` every bass note in the stretch is taken away instead, so the roots are back in the bass. The parts written from the chords (`clips.fromChords` with a bass part) and the Scale effect follow the bass notes. One undo step; nothing changes and no step is taken when no chord qualifies.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    stepBass: (params: ClocksStepBassParams): Promise<ClocksStepBassResult> => this.caller.call("clocks.stepBass", params ?? {}),
    /**
     * Fit every part to the clock's chords, after the chords changed.
     * Clips do not follow the chord lane by themselves: change a chord and the parts written earlier still play the old one. This moves the notes of every MIDI clip on the clock's tracks that play notes (drum tracks are left alone) onto the chords as they are now, the way `clips.fitToChords` does for one clip: each note goes to the nearest tone of the chord in force where it starts. With `from` and `to` only clips that overlap that stretch are done. Linked clips are done once. Notes that step between chord tones land on chord tones too, so a melody comes out plainer; a clip that loops is fitted to the chords under its first pass. One undo step, and none when every note already fits.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    fitParts: (params: ClocksFitPartsParams): Promise<ClocksFitPartsResult> => this.caller.call("clocks.fitParts", params ?? {}),
    /**
     * Spread a clock's chords out or pull them together.
     * Every chord after `from` moves so that it lies `factor` times as far from `from`: with 2 each chord lasts twice as long, with 0.5 half as long. Chords at or before `from` stay. Use it for a progression that should change every two bars, or twice a bar. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    paceChords: (params: ClocksPaceChordsParams): Promise<ClocksPaceChordsResult> => this.caller.call("clocks.paceChords", params ?? {}),
    /**
     * Bring a clock's chord changes in an eighth early, or put them back on the beat.
     * Pushed chords, the way a band anticipates a change: every chord that starts on a whole quarter after `from` and before `to` comes in an eighth early (`by: "sixteenth"` for a sixteenth). The chord at `from` itself stays, and so does a chord already off the beat, so calling it twice changes nothing more. Parts written from the chords afterwards (`clips.fromChords`, `clips.partsFromChords`) and the tools that follow the chords take the pushed places. `by: "none"` goes the other way: chords in the stretch that are off the beat move to the next whole quarter. One undo step; nothing changes and no step is taken when no chord moves.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    pushChords: (params: ClocksPushChordsParams): Promise<ClocksPushChordsResult> => this.caller.call("clocks.pushChords", params ?? {}),
    /**
     * Write a stretch of a clock's chords again and again after it.
     * The chords sounding from `from` up to `to` are written again from `to` on, pass after pass, until `until` (all in quarters), over what was there. The chord sounding at `from` opens each pass, and the chord that sounded at `until` is put back there. Use it to fill a song with a progression written once. Refused when no chord sounds in the stretch. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    repeatChords: (params: ClocksRepeatChordsParams): Promise<ClocksRepeatChordsResult> => this.caller.call("clocks.repeatChords", params ?? {}),
    /**
     * Write chords along a clock by name.
     * Chords as people write them: `C Am | Fmaj7 G7`. Bars are separated by `|` and the chords inside a bar share it evenly; without any `|` each chord gets a bar of its own. `%` holds the chord before it and `N.C.` is a stretch with no chord. A chord is a root (a letter, with `#` or `b`) and a type as in ChordType, with the usual other spellings understood (`min`, `-`, `M7`, `+`, `sus`). A slash chord names the note underneath after a `/` (`C/E`, `Dm7/G`). The text starts at `at` and its bars are as long as the clock's meter makes them there. Chords already inside the stretch the text covers are replaced and the rest stay; when chords follow further along, a chord the stretch cuts into picks up again where the text ends (typed past the last chord, the last typed chord holds). Where the clock has a key, a chord may also be written as its place in the key: Roman numerals (`I vi | IV V7`, small letters for minor, `bVII`, `vii°`, `iiø7`) or numbers (`1 6m | 4 5`), read in the key at `at` and stored as the chords they name, so the same line gives the progression in any key. Names and numerals mix freely; a numeral where there is no key fails with 1004. A word that is not a chord fails with 1004 and changes nothing. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    writeChords: (params: ClocksWriteChordsParams): Promise<ClocksWriteChordsResult> => this.caller.call("clocks.writeChords", params ?? {}),
    /**
     * Read the chords a MIDI clip plays and write them along its track's clock.
     * The reverse of `clips.fromChords`: play or draw the chords, then have them named. A chord is read at each place in the clip where notes start and three or more notes of different names then sound together (starts within an eighth of a quarter count as one place, so a strummed chord is one chord). The lowest note is the root when a chord fits that way, and the bass of a slash chord when it does not; a chord may be played without its fifth, and notes that fit no known chord are passed over. The clip is read as it is heard, loops unrolled. The chords go on the clock the track follows, over the clip's stretch and in place of the chords that were there; chords before and after the clip stay, and a chord that held where the clip ends takes over again there. One undo step. Refused when the clip holds no chords.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    chordsFromClip: (params: ClocksChordsFromClipParams): Promise<ClocksChordsFromClipResult> => this.caller.call("clocks.chordsFromClip", params ?? {}),
    /**
     * Write a clock's chords from what its parts play together.
     * For a song whose parts were played or drawn before any chord was written. Reads the notes of every pitched part on the clock together (MIDI clips that are not muted, on MIDI tracks without a drum rack, as they are heard with loops unrolled) and writes a chart by the bar: in each bar the chord that covers most of what sounds, so a bass line and a pad two tracks apart make their chord and passing notes or a walking bass do not write chords of their own. A bar gets two chords when its halves plainly differ, and a bar with fewer than three note names keeps the chord before it. The chart is as good as what is played: a voicing without its root is named from the notes that are there. The chords replace those over the bars the parts cover; chords before and after stay. One undo step. With the chords on the lane, every chord tool works on the song: `clips.fromChords`, `clocks.chordNumerals`, `clocks.fitParts`. For the chords of one clip exactly as played, use `clocks.chordsFromClip`.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    chordsFromParts: (params: ClocksChordsFromPartsParams): Promise<ClocksChordsFromPartsResult> => this.caller.call("clocks.chordsFromParts", params ?? {}),
    /**
     * Guess a clock's key from what its parts play together and set it.
     * The guess of `clocks.keyFromClip` made from every pitched part on the clock at once (MIDI clips that are not muted, on MIDI tracks without a drum rack, as they are heard with loops unrolled): how long each note name sounds across the parts is weighed against the usual weight of notes in every major and minor key, and the best fit becomes the clock's key, as `clocks.setKey` would set it. One part alone often says too little (a bass line on two notes, a riff on three); together the parts usually name the key. A relative major and minor share their notes, so check the guess by ear and set the other with `clocks.setKey` when it is wrong. One undo step. Refused when the parts hold notes of fewer than three different names. A good first call on a song that came in as MIDI without a key, before `clocks.chordsFromParts` and `clocks.chordNumerals`.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    keyFromParts: (params: ClocksKeyFromPartsParams): Promise<ClocksKeyFromPartsResult> => this.caller.call("clocks.keyFromParts", params ?? {}),
    /**
     * Guess a clock's key from its chords and set it.
     * The guess of `clocks.keyFromParts` made from the chord lane, for a song that has a chart and no notes yet: every chord's tones count for as long as the chord lasts, its root twice and the first and last chord twice again, and the best fit among the major and minor keys becomes the clock's key, as `clocks.setKey` would set it. A relative major and minor share their notes; of those two the one the song opens on wins (a chart that starts on Am reads as A minor, one that starts on C as C major). One undo step. Refused when the chords name fewer than three different notes. `project.fromChart` does this by itself for a chart whose first line gives no key, before the parts are written, so the melody and the review have a key to go by.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    keyFromChords: (params: ClocksKeyFromChordsParams): Promise<ClocksKeyFromChordsResult> => this.caller.call("clocks.keyFromChords", params ?? {}),
    /**
     * Guess the key of a MIDI clip from its notes and make it the key of its track's clock.
     * Weighs how long each note name sounds in the clip (as it is heard, loops unrolled) against the usual weight of notes in every major and minor key, and sets the best fit as the key of the clock the track follows, as `clocks.setKey` would. A relative major and minor share their notes, so the guess between those two leans on which notes are held longest: check it by ear and set the other with `clocks.setKey` when it is wrong. One undo step. Refused when the clip holds notes of fewer than three different names.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    keyFromClip: (params: ClocksKeyFromClipParams): Promise<ClocksKeyFromClipResult> => this.caller.call("clocks.keyFromClip", params ?? {}),
    /**
     * Set a clock's tempo so that an audio clip lasts a number of bars.
     * The way to start a song from a loop: say how many bars the audio clip is, and the clock its track follows gets the tempo at which that is true (bars of the meter where the clip starts). A clip that follows the tempo is given the new tempo as its source tempo too, so it plays at its own speed and fills the bars exactly. Refused for a clock with tempo changes or a linked clock, and when the tempo would fall outside 20 to 400 BPM. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    tempoFromClip: (params: ClocksTempoFromClipParams): Promise<ClocksTempoFromClipResult> => this.caller.call("clocks.tempoFromClip", params ?? {}),
    /**
     * Set every tempo along a clock: speed-ups, slow-downs and ramps.
     * The list is complete and starts at quarter 0 with the clock's base tempo; send one entry to remove all changes. Clips stay on their quarters, so they move in time with the tempo. A linked clock takes its tempo from its parent, so it is refused until unlinked. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setTempoChanges: (params: ClocksSetTempoChangesParams): Promise<ClocksSetTempoChangesResult> => this.caller.call("clocks.setTempoChanges", params ?? {}),
    /**
     * Slow the tempo down over the last bars of the song.
     * A ritardando for the ending: over the last `bars` bars before the end of the clock's last clip the tempo falls in a straight line to `to` percent of what it is where the slowing starts. It is written as two tempo changes (a ramp), to see and edit with `clocks.setTempoChanges`; clips stay on their quarters and take longer to play. It goes well after `clips.addEnding`, so the held chord arrives late and stays. Refused for a linked clock, for a clock nothing plays on, and when the tempo already changes in or after those bars (take those changes out first, which is also how to undo a slowing by hand). Markers are placed in seconds, so one that lies after the start of the slowing no longer sits on its bar. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    slowEnding: (params: ClocksSlowEndingParams): Promise<ClocksSlowEndingResult> => this.caller.call("clocks.slowEnding", params ?? {}),
    /**
     * Set every meter along a clock, for odd bars and changing time signatures.
     * The list is complete and starts at bar 1 with the clock's base meter; send one entry to remove all changes. Metronome tracks and bar numbers follow it. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setMeterChanges: (params: ClocksSetMeterChangesParams): Promise<ClocksSetMeterChangesResult> => this.caller.call("clocks.setMeterChanges", params ?? {}),
    /**
     * Make a clock follow another clock's tempo at a ratio.
     * From the parent's next bar line, this clock's tempo is the parent's tempo times the ratio, and it stays in a fixed phase with the parent. At that moment this clock jumps forward to its own next bar line so both start a bar together. The result shows the new link straight away; clocks.get and clocks.tick show the new tempo once the link has taken effect.
     * Errors: NotFound, InvalidLink, ShowLocked.
     */
    link: (params: ClocksLinkParams): Promise<ClocksLinkResult> => this.caller.call("clocks.link", params ?? {}),
    /**
     * Stop following another clock.
     * The clock keeps its current tempo and position and becomes free. Unlinking a free clock does nothing.
     * Errors: NotFound, ShowLocked.
     */
    unlink: (params: ClocksUnlinkParams): Promise<ClocksUnlinkResult> => this.caller.call("clocks.unlink", params ?? {}),
  };
  readonly tracks = {
    /**
     * List every track in order, without clips and slots.
     */
    list: (): Promise<TracksListResult> => this.caller.call("tracks.list", {}),
    /**
     * Read one track, with its clips and slots.
     * Errors: NotFound.
     */
    get: (params: TracksGetParams): Promise<TracksGetResult> => this.caller.call("tracks.get", params ?? {}),
    /**
     * Add a track.
     * The new track goes at the end of the list. It can be added while playing. A track starts with what its kind gives it. The instrument is a plugin in slot 0, not part of the kind: a new MIDI track starts with the default instrument (the built-in synth); replace it with slots.set. A signal track starts from a track type (see signals.registerType) or, with no type, with one curve lane called value.
     * Errors: NotFound, ShowLocked.
     */
    add: (params: TracksAddParams): Promise<TracksAddResult> => this.caller.call("tracks.add", params ?? {}),
    /**
     * Copy a track, with its sounds, settings and clips, right below it.
     * The copy has the same kind, clock, instrument, effects and MIDI effects with their settings, the same level, pan, output, sends, automation and modulators, and (unless clips is false) copies of the clips, with ids of their own. Linked clips stay linked to the ones they were copied from. It is named after the track with the next free number ("Bass" gives "Bass 2"), is not armed and not frozen, and takes one undo step. Its sounds load in the background like any slot: watch slots[].loading. MIDI learn and OSC learn mappings are not copied. With `transpose`, the copy is a double of a part: every note in its clips is moved by that many semitones (12 for an octave up), the copied clips are unlinked from the ones they came from so the two tracks can differ, and the track is named for the move ("Lead +12"). Only a track that plays notes can be doubled this way, not a drum track or an audio track.
     * Errors: NotFound, ShowLocked, InvalidValue.
     */
    duplicate: (params: TracksDuplicateParams): Promise<TracksDuplicateResult> => this.caller.call("tracks.duplicate", params ?? {}),
    /**
     * Move every note on a track up or down.
     * A whole part in another register: every note in the track's MIDI clips moves by `semitones` (-12 for an octave down), in one undo step. The key, the chords and the other tracks stay as they are; to move the whole song use `project.transpose`, and for one clip `clips.transpose`. Linked clips on the track move once and stay linked to each other; a clip linked to one on another track is unlinked first, so the other track does not move. Notes that would leave the MIDI range stay where they are. Only a track that plays notes can be transposed, not a drum track or an audio track, and a track without notes is refused.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    transpose: (params: TracksTransposeParams): Promise<TracksTransposeResult> => this.caller.call("tracks.transpose", params ?? {}),
    /**
     * Two tracks trade their parts.
     * Every clip of one track goes to the other and the other's come back, each in the same place, so the bass line can be heard on the keys or the arpeggio on another instrument without copying anything by hand. Sounds, effects, mix strips and automation stay with their tracks; the clips keep their ids, links and names. Both tracks must follow the same clock and be of one sort (two tracks that play notes, or two drum tracks) and hold MIDI clips only. One undo step; calling it again trades them back.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    swapClips: (params: TracksSwapClipsParams): Promise<TracksSwapClipsResult> => this.caller.call("tracks.swapClips", params ?? {}),
    /**
     * Remove a track and its clips.
     * Errors: NotFound, ShowLocked.
     */
    remove: (params: TracksRemoveParams): Promise<TracksRemoveResult> => this.caller.call("tracks.remove", params ?? {}),
    /**
     * Remove every track that has no clip.
     * Tidies up after a template or a sketch: every track with no clip and no recorded take is removed, with its sounds and its mixer strip, in one undo step. Refused when no track is empty, and when every track is (then nothing is on the timeline yet and the tracks are what the project has). Tracks kept empty on purpose, such as a live input or an instrument played by hand, go too, so read `tracks.list` first when in doubt; `project.undo` brings them all back.
     * Errors: InvalidValue, ShowLocked.
     */
    removeEmpty: (): Promise<TracksRemoveEmptyResult> => this.caller.call("tracks.removeEmpty", {}),
    /**
     * Move a track to a new position in the list.
     * Errors: NotFound, ShowLocked.
     */
    move: (params: TracksMoveParams): Promise<TracksMoveResult> => this.caller.call("tracks.move", params ?? {}),
    /**
     * Freeze a track: play a render of it in place of its instrument and inserts.
     * Renders the track offline from its start, before its fader and pan, in the background (watch the track's freeze.rendering). When done the track plays the render and its instrument and inserts stop using CPU; its clips and slots are kept, and freeze.stale says when they have changed since. Signal tracks make no audio and cannot be frozen. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    freeze: (params: TracksFreezeParams): Promise<TracksFreezeResult> => this.caller.call("tracks.freeze", params ?? {}),
    /**
     * Bounce a track in place: render it onto a new audio track and mute this one.
     * Renders like tracks.freeze, then adds an audio track right after this one holding the render, with this track's fader, pan and output, and mutes this track. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    bounce: (params: TracksBounceParams): Promise<TracksBounceResult> => this.caller.call("tracks.bounce", params ?? {}),
    /**
     * Bounce part of a track in place: a time range or some clips, rendered to audio.
     * Renders the track as it sounds (instrument, MIDI effects and inserts, before the fader) over a time range, or over the extent of the named clips with only those clips playing, in the background like tracks.bounce. When done, in one undo step: the render goes on a new audio track after this one (same fader, pan and output), or on this track, rendered without its inserts since it then plays through them; and the source inside the range is cut out at the range's edges and muted (default), kept, or deleted. On the same track muted source moves to a lane of its own, like an old take.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    bounceRange: (params: TracksBounceRangeParams): Promise<TracksBounceRangeResult> => this.caller.call("tracks.bounceRange", params ?? {}),
    /**
     * Unfreeze a track, or stop a freeze or bounce that is rendering.
     * The track plays its own clips through its instrument and inserts again. The render's file stays in the project's audio folder, so undo can bring it back. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    unfreeze: (params: TracksUnfreezeParams): Promise<TracksUnfreezeResult> => this.caller.call("tracks.unfreeze", params ?? {}),
    /**
     * Change a track's settings.
     * Only the settings you pass change.
     * Errors: NotFound.
     */
    update: (params: TracksUpdateParams): Promise<TracksUpdateResult> => this.caller.call("tracks.update", params ?? {}),
    /**
     * Pan the tracks apart for a first stereo picture.
     * A sketch with every part in the middle sounds crowded. This puts the tracks named (every track when `tracks` is left out) left and right turn about, the first ones nearest the middle (with an odd number the first stays in it) and the last at `width`, and brings the parts that belong in the middle back to it: drum tracks, the bass (a track named for one, or a MIDI track whose notes lie low), and tracks named Kick, Snare, Lead, Vox, Vocal or Voice. Signal tracks are passed over. It sets each track's `pan`, as `tracks.update` does, in one undo step, and returns the tracks whose pan changed; an empty list means they were already there. It is a starting point to adjust by ear, not a mix.
     * Errors: NotFound, InvalidValue.
     */
    spreadPans: (params?: TracksSpreadPansParams): Promise<TracksSpreadPansResult> => this.caller.call("tracks.spreadPans", params ?? {}),
    /**
     * Give each track that still plays the default instrument one that fits its name
     * Looks at the name of every track that holds MIDI and still plays the instrument a new track starts with (or has an empty instrument slot), and loads an installed instrument that fits it: Bass gets the bass guitar, Upright bass the upright, Piano the piano, Keys or Rhodes the electric piano, Organ, Guitar, Strings or Pad, Cello, Flute, Sax, Brass or Horns, Choir, Lead or Melody, Bells, Marimba or Vibes and so on; a track named after any installed instrument gets that one, and one named Drums, Kit or Beat gets the Drum Machine. Whole words count, in any case. Only instruments this build can load are picked. Tracks whose instrument somebody already chose are left alone unless `replace` is true; tracks whose name says nothing are left alone always. One undo step ("Instruments by name"), none when nothing changes. Useful after importing a MIDI file, or before `project.fromChart` on tracks just added and named.
     * Errors: NotFound, InvalidValue.
     */
    instrumentsByName: (params?: TracksInstrumentsByNameParams): Promise<TracksInstrumentsByNameResult> => this.caller.call("tracks.instrumentsByName", params ?? {}),
    /**
     * Give each track without effects a first effect chain that fits its name
     * Looks at the name of every track that holds MIDI and has no effect after its instrument yet, and loads one of the rack presets that come with Signalbox (`racks.presets`) into the slot after the instrument: a track named Drums, Kit or Beat gets Glue (a compressor and an EQ), Lead, Melody, Solo, Vocal, Flute, Sax, Bells or Kalimba gets Space (an echo into a reverb), Pad, Strings, Choir, Organ, Keys or Synth gets Wide beside dry (a chorused copy with its own reverb beside the sound), Electric guitar or Lead guitar gets Crunch, Bass or Sub gets Low end (a compressor into a bass enhancer), and Piano, Guitar, Acoustic or Harp gets Room (a short reverb). The first of these that fits wins, so a bass guitar gets Low end. Tracks whose name says nothing stay dry. Whole words count, in any case. Each chain arrives with its macros, so one or two knobs (its macros, in `racks.get`) take it further or pull it back. A track that already has an effect is left alone. One undo step ("Effects by name"), none when nothing changes; `slot.changed` follows for each track that got a chain. The presets are built from Faust effects: a build without Faust picks nothing. Useful after `tracks.instrumentsByName`, when a sketch has its sounds and is still dry.
     * Errors: NotFound, InvalidValue.
     */
    effectsByName: (params?: TracksEffectsByNameParams): Promise<TracksEffectsByNameResult> => this.caller.call("tracks.effectsByName", params ?? {}),
    /**
     * Set a first balance of the tracks by what each part is.
     * A sketch whose faders nobody has touched has every part equally loud. This sets each track's `gain`, as `tracks.update` does, by its `role`: drum tracks (a trigger track, a track with the Drum Machine, or one named Kick, Snare, Drums, Kit, Perc or Beat) at 0.8, the `bass` (a track named Bass or Sub, or a MIDI track whose notes lie low) and the `lead` (a track named Lead, Vox, Vocal, Voice, Melody or Solo) at 0.7, and every other track with clips, the `support`, at 0.5. Tracks named in `tracks` only, or every track; signal tracks and tracks without clips are passed over. One undo step. It returns the tracks whose gain changed; an empty list means they were already there. It goes by names and notes and does not listen: it is a place to start mixing from, not a mix. `tracks.spreadPans` is its companion for left and right. In the app it is Set rough levels by part on a track header's menu. Refused when fewer than two tracks have clips.
     * Errors: NotFound, InvalidValue.
     */
    roughLevels: (params?: TracksRoughLevelsParams): Promise<TracksRoughLevelsResult> => this.caller.call("tracks.roughLevels", params ?? {}),
    /**
     * Set the balance of the tracks by listening to the song.
     * `tracks.roughLevels` guesses a balance from names and notes; this one hears it. The song is rendered in the background, faster than it plays and without a sound, and each track's loudness is measured before its fader over the stretches where it plays. When the render ends the faders (`gain`, as `tracks.update` sets it) are put so the parts sit as the rough levels mean them to, whatever each instrument's own loudness: drums in front, the `bass` and the `lead` just under them, the `support` further back, in the ratios 0.8, 0.7 and 0.5. The track that needs the most fader ends at 0.8 and the others come down under it. Tracks named in `tracks` only, or every track; muted tracks, tracks that stay silent, signal tracks and tracks without clips are left alone, and solo is ignored. The call returns at once with `running` true: wait for the `tracks.listening` event that says `finished`, or ask `tracks.listening` until it does, which then lists what was heard and where each fader went. The faders move in one undo step ("Levels by listening") and `track.changed` is sent for each when the listen ends; a second listen of the same song moves nothing. With `marker` only that section is heard, which is quicker and balances the tracks as they sound there (a chorus, where everyone plays, says more than a whole song with a long quiet intro); tracks without a clip in the section keep their faders. In the app it is Set levels by listening on a track header's menu, and Set levels by listening to this section on a marker's. Refused when fewer than two tracks have clips, and while an export or another listen runs.
     * Errors: NotFound, InvalidValue.
     */
    levelByListening: (params?: TracksLevelByListeningParams): Promise<TracksLevelByListeningResult> => this.caller.call("tracks.levelByListening", params ?? {}),
    /**
     * Get the progress and the result of the current or last listen for levels.
     * What `tracks.levelByListening` is doing or did: `running` with its `progress` while the song is rendered, then `finished` with the `tracks` that were heard, each with its `role`, its `loudness` before the fader, the `gain` its fader was put at and whether that `changed` it. `error` says why a listen ended without a balance (fewer than two tracks made a sound).
     */
    listening: (): Promise<TracksListeningResult> => this.caller.call("tracks.listening", {}),
    /**
     * Choose a track's inputs.
     * Errors: NotFound, ShowLocked.
     */
    setInput: (params: TracksSetInputParams): Promise<TracksSetInputResult> => this.caller.call("tracks.setInput", params ?? {}),
    /**
     * Send a track's MIDI to an external synth or another program.
     * The track's notes and controllers (from its clips and the live input it monitors) go to the named MIDI output as well as to its instrument, sample-accurate within each audio block. Empty its instrument slot to hear only the external synth. A note-off goes out only for a note that was sent, and changing or clearing the output ends notes left sounding on the old one. The host opens the output by name; when no output has that name nothing is sent. One undo step.
     * Errors: NotFound, ShowLocked.
     */
    setMidiOutput: (params: TracksSetMidiOutputParams): Promise<TracksSetMidiOutputResult> => this.caller.call("tracks.setMidiOutput", params ?? {}),
    /**
     * Play a note into a track now, as a keyboard would: for screen keyboards, phones, panels and agents.
     * The note goes to the track's MIDI effects and instrument at once, whether or not the track is armed. Velocity 0 releases it, so send one call to press and one to let go. While the transport is recording on an armed track the note goes into the take; otherwise it is remembered and clips.capture can make a clip of it afterwards. For pads of a drum rack by pad number, see drums.hit.
     * Errors: NotFound, InvalidValue.
     */
    playNote: (params: TracksPlayNoteParams): Promise<TracksPlayNoteResult> => this.caller.call("tracks.playNote", params ?? {}),
  };
  readonly slots = {
    /**
     * Put an instrument or effect in a track's slot, or empty it.
     * Loading happens in the background while audio keeps playing; the old processor crossfades into the new one. The result says loading is under way; slot.changed reports when it is done, and session.error if it failed. Faust needs the "faust" capability, plugins the "plugins" capability (see session.hello). This is how every instrument (slot 0) and audio effect (slot 1 and up) is used, on any track: a new sound is a module for a slot, never a new track kind.
     * Errors: NotFound, Unavailable, LocalOnly, ShowLocked.
     */
    set: (params: SlotsSetParams): Promise<SlotsSetResult> => this.caller.call("slots.set", params ?? {}),
  };
  readonly clips = {
    /**
     * Add a MIDI clip to a track.
     * Errors: NotFound, ShowLocked.
     */
    addMidi: (params: ClipsAddMidiParams): Promise<ClipsAddMidiResult> => this.caller.call("clips.addMidi", params ?? {}),
    /**
     * Add an audio file to a track as a clip.
     * The file is read into memory and copied into the project folder when the project is saved.
     * Errors: NotFound, InvalidValue, LocalOnly, ShowLocked.
     */
    addAudio: (params: ClipsAddAudioParams): Promise<ClipsAddAudioResult> => this.caller.call("clips.addAudio", params ?? {}),
    /**
     * Replace a MIDI clip's notes.
     * Errors: NotFound, ShowLocked.
     */
    setNotes: (params: ClipsSetNotesParams): Promise<ClipsSetNotesResult> => this.caller.call("clips.setNotes", params ?? {}),
    /**
     * Pull a MIDI clip's notes toward the grid.
     * Moves note starts (and ends, when asked) toward the nearest grid line. Grid lines count from quarter 0 of the track's clock, so a clip that starts off the grid still lands on the timeline's grid. One undo step ("Quantize"); nothing is recorded when no note moves. This edits the notes; a track's swing (tracks.update) only changes how they play.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    quantize: (params: ClipsQuantizeParams): Promise<ClipsQuantizeResult> => this.caller.call("clips.quantize", params ?? {}),
    /**
     * Slide each note of a MIDI clip into the note after it.
     * Gives each note a bend of its own (note expression, MPE) over its last `glide` quarters, at most its second half, that lands on the pitch of the note that follows, the way a singer or a fretless bass joins two notes. The note that follows is the next to start among the chosen notes, as this one ends or up to a sixteenth after; of several starting together, the nearest in pitch. A note's earlier bend is replaced; notes with nothing to slide to are left alone. One undo step ("Glide"); nothing is recorded when no note changes.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    glide: (params: ClipsGlideParams): Promise<ClipsGlideResult> => this.caller.call("clips.glide", params ?? {}),
    /**
     * Make each note of a MIDI clip last until the next one starts.
     * Sets each note's length so it ends where the next note starts (the next start after its own among the notes looked at), so a line has no gaps and no overlaps. Notes of a chord all reach the next start; the last notes keep their length. One undo step ("Legato"); nothing is recorded when no note changes.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    legato: (params: ClipsLegatoParams): Promise<ClipsLegatoResult> => this.caller.call("clips.legato", params ?? {}),
    /**
     * Write the chords along a track's clock into a new MIDI clip on the track.
     * Turns the chord lane into something to hear and edit. `part` picks what is written: `chords` plays every tone of each chord in one register (F3 up to E4), so one chord leads to the next with little movement; `bass` plays the root, or the bass note of a slash chord, low; `arpeggio` plays the tones from middle C up, one after another in eighths. Five more give the part a rhythm, counted from where each chord starts: `stabs` plays the chord short on every quarter, `offbeat` on the eighth between quarters, `strum` strums it like a rhythm guitar (down on beats 1, 2 and 4 of each four quarters counted from the bar line, up on the eighths between: down, down up, up down up; the up strokes are softer and take the top three notes, and each stroke is spread a little from note to note), `bassEighths` the bass note in eighths, `bassFifths` the bass note and the fifth above it turn about, in quarters, `bassOctaves` the bass note in eighths, low on each quarter and an octave up on the eighth after it, and `bassWalk` walks up the chord in quarters (root, third, fifth, then its seventh or sixth) and steps to a semitone from the next chord's bass note on the last quarter before it. In 6/8, 9/8 and 12/8, where the beat is a dotted quarter, these parts count in those beats: `stabs`, `bassFifths` and `bassWalk` land on each beat, `offbeat` and the upper octave of `bassOctaves` on the two eighths after it, and `strum` goes down on each beat and up on its last eighth; the `melody` uses rhythms of dotted beats. `melody` sketches a tune above the chords in four-bar phrases: long notes on tones of the chord, short ones stepping between them through the clock's key (through the chord when there is no key), and each phrase ending on its chord's root; the same chords always give the same tune, so treat it as a first draft to edit. `bassKick` locks the bass to the kick drum: a bass note of the chord in force on every kick (note 36 or 35) that the drum tracks on the same clock play in the stretch, each held until the next kick or for a quarter; it is refused when no kick plays there. `pedal` holds one low note under every chord, the note a bass or an organ keeps while the harmony moves above it: the first note of the clock's key, or the root of the first chord when the clock has no key, struck again where each chord starts. `line` writes one long note a chord, the slow inner line a string or pad voice plays: the chord's third or its seventh (the sixth or the fifth when it has no seventh), whichever is nearest the note before, so it moves by a step or holds a shared tone (Dm7 G7 Cmaj7 gives F, F, E). `answer` writes an answering line: wherever the highest other pitched part on the clock rests for a quarter or more after its first note, or holds one note for close to two quarters or longer (then from an eighth after that note starts), a short phrase of up to four eighth notes climbs the chord in force from G3 and holds its last note, leaving an eighth free before that part comes back in; it is refused when no other part plays in the stretch or when that part never rests for a beat or holds a long note. `harmony` writes a second voice under that same highest part: a note for each of its notes, with the same start and length, on the nearest tone of the chord in force a minor third to a major sixth below, a little softer; it is refused when no other part plays in the stretch. A chord that lasts longer than a bar is played again at each bar, and a stretch with no chord stays empty. The clip is named after the part and takes one undo step. The notes are ordinary notes: change them, or run the other note tools on them.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    fromChords: (params: ClipsFromChordsParams): Promise<ClipsFromChordsResult> => this.caller.call("clips.fromChords", params ?? {}),
    /**
     * Write a part from a clock's chords on every empty track that follows it.
     * A chord chart to a playable sketch in one call, and one undo step. Among the tracks that follow the clock and hold MIDI clips, each one with no clip in the stretch gets a part: the track with `bass` in its name a bass line of roots and fifths (`bassFifths`), the other pitched tracks a part each by name (Keys, Piano or Chords block `chords`, or a Pad, Organ, Strings or Choir when no such track is there; Arp, Pluck, Harp or Kalimba an `arpeggio`; Lead, Melody, Flute or Voice a `melody` sketch; Guitar, Strum, Ukulele or Banjo strummed chords (`strum`); a Pad, Organ, Strings or Choir beside a chord track a slow `line`), and up to three tracks whose names say nothing the chords, arpeggio and melody still free, in track order, and the first drum track (a trigger track, a MIDI track with the Drum Machine, or one with Drum, Kit, Perc or Beat in its name) a stock beat as a pattern clip (`beat`; the Backbeat unless `beat` names another). A track that already has a clip in the stretch is left alone, so calling it again fills only what is still empty. The parts are those of `clips.fromChords`; the clips are ordinary clips to edit afterwards.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    partsFromChords: (params?: ClipsPartsFromChordsParams): Promise<ClipsPartsFromChordsResult> => this.caller.call("clips.partsFromChords", params ?? {}),
    /**
     * End the song: one last held chord on every track that plays.
     * A sketch that just stops sounds unfinished. This writes an ending at the bar line after the last MIDI clip on the clock: every track that follows the clock and has MIDI clips gets one more clip, `bars` long. Pitched tracks strike the home chord once and hold it (`chord`), a part whose notes lie low holds the chord's root (`bass`), and drum tracks (trigger tracks, tracks with the Drum Machine, and tracks with Drum, Kit, Perc or Beat in their name) play one kick with a crash on the downbeat (`hit`, a pattern clip one bar long). The home chord is the tonic chord of the clock's key at that place; without a key it is the first chord on the chord lane. One undo step. The clips are named Ending and are ordinary clips to edit.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    addEnding: (params?: ClipsAddEndingParams): Promise<ClipsAddEndingResult> => this.caller.call("clips.addEnding", params ?? {}),
    /**
     * Start the song with a count-in on the drum track.
     * One or two bars of the clock's first meter are inserted at the very start, so every clip, marker, chord, key change and automation point of the project moves later by that much, and the first drum track on the clock (a trigger track, a MIDI track with the Drum Machine, or one with Drum, Kit, Perc or Beat in its name) gets a clip named `Count-in` there, written as a pattern: rim clicks on every beat, or over two bars on every other beat and then on every beat ("one, two, one two three four"). The beats are the meter's own: three in 3/4, seven eighths in 7/8, the dotted beats of 9/8 and 12/8; in 6/8 one bar counts the six eighths and two bars the two dotted beats, then the eighths. It is an ordinary pattern clip to edit or mute afterwards. Refused when the clock has no drum track. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    addCountIn: (params?: ClipsAddCountInParams): Promise<ClipsAddCountInResult> => this.caller.call("clips.addCountIn", params ?? {}),
    /**
     * Move the notes of a MIDI clip up or down.
     * Moves each note steps up (down when negative). A step is a semitone, or with inKey the next note of the key the track's clock is in where the clip starts (clocks.setKey); a note outside the key then counts from the key's nearest note, so a line moved in key stays in key. A note that would leave the 128 MIDI notes stays where it is. One undo step ("Transpose"); nothing is recorded when no note changes.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    transpose: (params: ClipsTransposeParams): Promise<ClipsTransposeResult> => this.caller.call("clips.transpose", params ?? {}),
    /**
     * Play a MIDI clip's notes backwards, or turn them upside down.
     * With axis `time` the notes play backwards within the stretch they cover, from the first start to the last end; each keeps its length, and a note's own expression runs backwards with it. With axis `pitch` the line turns upside down around the middle of its lowest and highest notes, so it stays in the same range. One undo step ("Reverse" or "Invert"). Returns how many notes changed and the clip.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    mirror: (params: ClipsMirrorParams): Promise<ClipsMirrorResult> => this.caller.call("clips.mirror", params ?? {}),
    /**
     * Divide a MIDI clip's notes into equal parts.
     * Each note becomes `parts` notes of equal length filling the same time, so a held hi-hat becomes a roll and a long chord becomes a pulse. The pieces keep the note's pitch, velocity and chance; a note's own expression is dropped. A note whose pieces would be shorter than 1/64 of a quarter is left whole. Indices of notes change afterwards: read them from the returned clip. One undo step ("Divide notes").
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    divideNotes: (params: ClipsDivideNotesParams): Promise<ClipsDivideNotesResult> => this.caller.call("clips.divideNotes", params ?? {}),
    /**
     * Join a MIDI clip's touching notes of the same pitch into one.
     * Notes of one pitch that touch or overlap become a single note from the first start to the last end, with the first one's velocity, chance and expression. It undoes `clips.divideNotes` and clears doubled notes left by recording over a part. Indices of notes change afterwards: read them from the returned clip. One undo step ("Join notes").
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    joinNotes: (params: ClipsJoinNotesParams): Promise<ClipsJoinNotesResult> => this.caller.call("clips.joinNotes", params ?? {}),
    /**
     * Keep only the top or the bottom line of a MIDI clip's notes.
     * Takes one line out of a part played in chords: the top line is the melody, the bottom line the bass. A note goes when another of the notes worked on sounds together with it and is higher (`top`) or lower (`bottom`); notes sounding alone stay. Duplicate the clip to another track first to give the line an instrument of its own and keep the chords. Indices of notes change afterwards: read them from the returned clip. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    keepLine: (params: ClipsKeepLineParams): Promise<ClipsKeepLineResult> => this.caller.call("clips.keepLine", params ?? {}),
    /**
     * Thin a MIDI clip's notes out: every other one, or only those on the beat.
     * `everyOther` takes the notes (or `notes`) place by place, where notes starting within 1/64 of a quarter of each other are one place so a chord stays whole, and removes every second place; the first stays. `onBeats` removes every note that does not start within 1/32 of a whole quarter of the track's clock. `oddBars` keeps the notes that start in the first, third, fifth bar counted from the clip's start (in bars of the meter there) and `evenBars` those in the bars between: two copies of a part thinned the two ways, on two tracks, answer each other. Use it for a sparser copy of a busy part: a breakdown, a half-time hat. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    thin: (params: ClipsThinParams): Promise<ClipsThinResult> => this.caller.call("clips.thin", params ?? {}),
    /**
     * Bring a MIDI clip's notes into a range of pitches by octaves.
     * Each note (or each of `notes`) below `low` goes up by octaves until it is in the range, and each above `high` comes down; notes inside it stay. The note names do not change, so a part written for one instrument fits another: a bass line folded into 28 to 43 (E1 to G2), a tune folded into a kalimba's two octaves. The range has to span 11 semitones or more so every note name has a place. One undo step. Middle C is 60.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    foldNotes: (params: ClipsFoldNotesParams): Promise<ClipsFoldNotesResult> => this.caller.call("clips.foldNotes", params ?? {}),
    /**
     * Play a MIDI clip in the rhythm of another clip.
     * The clip keeps its pitches where they sound and takes its note starts, lengths and velocities from the clip named in `rhythm`: these chords in that groove. The rhythm clip is read as it is heard (loops unrolled) and repeated end to end over this clip's length; its notes that start together count as one place, with the longest length and the loudest velocity among them. At each place the pitches sounding in this clip there are played; in a gap, those that started last before it. The rhythm clip can be on any track, so a drum clip gives its hits and a bass line its pushes, and it is not changed. One undo step. Refused when either clip has no notes or both names are the same clip.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    applyRhythm: (params: ClipsApplyRhythmParams): Promise<ClipsApplyRhythmResult> => this.caller.call("clips.applyRhythm", params ?? {}),
    /**
     * Say what a MIDI clip plays in a few facts: range, voices, grid, chords, key.
     * For a script or an agent that wants to know what a clip plays without reading every note. It looks at the notes as they are heard (a looped clip unrolled over its length) and returns how many there are, how many bars the clip lasts, the lowest and highest pitch, how many notes sound together at most (`voices`: 1 is a single line), and `grid`: the coarsest of 4, 2, 1, 0.5, 0.25 and 0.125 quarters that every note starts on, or null when the notes fit none of them (played freely, swung or in triplets). For a pitched part it adds the chords the clip plays in order (as `clocks.chordsFromClip` would write them), the key its notes point to (null when they are too few to tell) and `outsideKey`: the percent of its note time outside the key of the track's clock at the clip's start, null when the clock has no key. A clip on a drum track has `drums` true and leaves those three out (empty, null, null). `text` says the same in a sentence or two. Read-only; it never changes anything.
     * Errors: NotFound, InvalidValue.
     */
    describe: (params: ClipsDescribeParams): Promise<ClipsDescribeResult> => this.caller.call("clips.describe", params ?? {}),
    /**
     * Rotate a MIDI clip's notes: all start later or earlier, and those pushed off one end come round to the other.
     * Every note (or each of `notes`) starts `by` quarters later, or earlier when `by` is negative, and a note pushed past the end of the clip's content (its loop, when it loops) comes round to the front. The pattern keeps its length and its notes while its downbeat moves: a hat pattern turned by a sixteenth, a riff that starts on its second beat. A note that would pass the end is cut there. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    rotate: (params: ClipsRotateParams): Promise<ClipsRotateResult> => this.caller.call("clips.rotate", params ?? {}),
    /**
     * Fit a MIDI clip's notes to the chords along its track's clock.
     * Each note moves to the nearest tone of the chord in force where the note starts, on the clock the clip's track follows (ties go down; a slash chord's bass note counts as a tone). A melody or a bass line written over one progression is made to fit another this way. Notes before the first chord and under `N.C.` stay. The Scale MIDI effect does the same to notes as they are played; this writes it into the clip. One undo step. Refused when the clock has no chords.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    fitToChords: (params: ClipsFitToChordsParams): Promise<ClipsFitToChordsResult> => this.caller.call("clips.fitToChords", params ?? {}),
    /**
     * Chord inversion: turn the chords of a MIDI clip into their next shape up or down.
     * In each chord (notes that start within an eighth of a quarter of one another, two or more of them), `up` lifts the lowest note by octaves until it sits on top, and `down` drops the highest note under the rest: the same chord in another shape, a little higher or lower. Call it again for the next inversion. `smooth` leads one chord into the next: each note of a chord goes to the octave nearest the middle of the chord before it (the first chord stays), so the chords sit close together. `open` spreads each chord of three or more pitches by dropping the second note from the top an octave (a drop 2 voicing), and `close` gathers each chord into the octave above its lowest note; neither moves a note onto a pitch the chord already holds. Single notes stay, and so does a note that would leave the MIDI range. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    turnChords: (params: ClipsTurnChordsParams): Promise<ClipsTurnChordsResult> => this.caller.call("clips.turnChords", params ?? {}),
    /**
     * Arpeggiate: play the chords of a MIDI clip one note at a time.
     * Each chord (notes that start within an eighth of a quarter of one another, two or more pitches) is replaced by single notes, one every `step` quarters from the chord's start to where its longest note ends, going round the chord's pitches `up`, `down`, or up and back (`upDown`, the top and bottom not repeated). Each note takes the velocity of the chord's note of that pitch; note expression on the chord is dropped. Single notes stay, and so does a chord too short for two steps. The notes that stay come first in the clip's list, then the new ones in time order, so indices into the notes change. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    arpeggiate: (params: ClipsArpeggiateParams): Promise<ClipsArpeggiateResult> => this.caller.call("clips.arpeggiate", params ?? {}),
    /**
     * Add a harmony: a second note with each note of a MIDI clip, a third, a sixth or an octave away.
     * For each note a new note is added that starts and ends with it, a little softer. Thirds and sixths are counted in the key of the track's clock where the clip starts, so they are major or minor as the key asks and a note outside the key counts from the scale note nearest to it; they are refused when the clock has no key there. Octaves need no key. A note whose harmony would leave the MIDI range, or that already has a note there, gets none. The new notes follow the old ones in the clip's list, so indices of the old notes hold. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    harmonize: (params: ClipsHarmonizeParams): Promise<ClipsHarmonizeResult> => this.caller.call("clips.harmonize", params ?? {}),
    /**
     * Echo a MIDI clip's notes: each one again and again, softer every time.
     * After each note (or each of `notes`) come `repeats` copies, `step` quarters apart, each `decay` times as loud as the one before, like a delay written into the notes so each echo can be moved or removed. A copy that would start at or after the end of the clip's content (the loop, when the clip loops) is left out, and so is one that would start where a note of its pitch already starts. The new notes follow the old ones in the list. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    echo: (params: ClipsEchoParams): Promise<ClipsEchoResult> => this.caller.call("clips.echo", params ?? {}),
    /**
     * Make a MIDI clip's notes shorter or longer, or all one length.
     * Give `scale` to multiply each note's length (0.5 is staccato, 2 twice as long) or `length` to give every note that many quarters; exactly one of them. Starts stay where they are. Lengths are kept from 1/64 of a quarter up. One undo step ("Note lengths").
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setNoteLengths: (params: ClipsSetNoteLengthsParams): Promise<ClipsSetNoteLengthsResult> => this.caller.call("clips.setNoteLengths", params ?? {}),
    /**
     * Make a MIDI clip's notes louder or softer, or shape them into a crescendo.
     * Without `from` and `to`, each note's velocity becomes velocity x `scale` + `offset`. With both, the notes go in a straight line from `from` at the first note to `to` at the last: a crescendo, its opposite, or one level for all when the two are equal. Velocities stay from 0.01 to 1. One undo step ("Velocity"). Returns how many notes changed and the clip. With `accent` the notes on the beat (or on the first beat of each bar, with `accentOn` `bar`) get louder and the rest a little softer, which gives a flat part a pulse.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setVelocities: (params: ClipsSetVelocitiesParams): Promise<ClipsSetVelocitiesResult> => this.caller.call("clips.setVelocities", params ?? {}),
    /**
     * Play a MIDI clip's notes at half speed, double speed or anything between.
     * Makes notes last factor times as long and sit factor times as far apart: 2 is half speed, 0.5 double speed. Without notes the whole clip is stretched (its notes, controller points, length, loop and offset), so it plays the same music in factor times the time; clips after it on the lane are not moved. With notes only those move, measured from the earliest of them, and the clip grows to the next quarter that holds them if they pass its end. One undo step ("Change speed").
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    scaleNotes: (params: ClipsScaleNotesParams): Promise<ClipsScaleNotesResult> => this.caller.call("clips.scaleNotes", params ?? {}),
    /**
     * Make a MIDI clip twice as long by writing what it plays a second time.
     * Copies the clip's notes and controller points one content length later and doubles the clip, so it sounds the same as before, twice, and the second half is there to vary: a one-bar beat becomes a two-bar beat with a different ending. The content is the clip's loop when it loops (the loop doubles; the clip grows only when it showed exactly one pass), else the part the clip shows (the clip doubles). A clip after it on the lane is pushed along. A pattern clip is refused: double its text instead. One undo step ("Double clip").
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    double: (params: ClipsDoubleParams): Promise<ClipsDoubleResult> => this.caller.call("clips.double", params ?? {}),
    /**
     * Loosen the timing and velocity of a MIDI clip's notes.
     * Moves each note's start a little earlier or later and its velocity a little up or down, by chance, so a line drawn on the grid sounds played. Starts never go below 0 and velocities stay from 0.05 to 1. Give `seed` to get the same result every time; without it every call differs. One undo step ("Humanize").
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    humanize: (params: ClipsHumanizeParams): Promise<ClipsHumanizeResult> => this.caller.call("clips.humanize", params ?? {}),
    /**
     * Strum the chords of a MIDI clip.
     * Where two or more notes start together, each starts `step` quarters after the one below it (above it with `down`), the way a hand crosses the strings. The notes still end where they ended, and none is made shorter than `step`. Single notes are left alone. One undo step ("Strum"); nothing is recorded when there are no chords.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    strum: (params: ClipsStrumParams): Promise<ClipsStrumResult> => this.caller.call("clips.strum", params ?? {}),
    /**
     * Move a clip.
     * A clip dropped inside an earlier clip on its lane lands at that clip's end. Clips on one lane never overlap: if the edit would make them, the clip that starts later moves later and the ones after it ripple along, in the same undo step. Undoable.
     * Errors: NotFound, ShowLocked.
     */
    move: (params: ClipsMoveParams): Promise<ClipsMoveResult> => this.caller.call("clips.move", params ?? {}),
    /**
     * Change a MIDI clip's length.
     * Clips on one lane never overlap: if the edit would make them, the clip that starts later moves later and the ones after it ripple along, in the same undo step. Undoable.
     * Errors: NotFound, ShowLocked.
     */
    setLength: (params: ClipsSetLengthParams): Promise<ClipsSetLengthResult> => this.caller.call("clips.setLength", params ?? {}),
    /**
     * Remove a clip.
     * Errors: NotFound, ShowLocked.
     */
    remove: (params: ClipsRemoveParams): Promise<ClipsRemoveResult> => this.caller.call("clips.remove", params ?? {}),
    /**
     * Trim a clip to a new start and end.
     * Positions are quarters on the track's clock. The sound stays where it was in time: trimming the front cuts it away instead of sliding it. A start moved earlier stops at the end of the clip before it on the lane. Clips on one lane never overlap: if the edit would make them, the clip that starts later moves later and the ones after it ripple along, in the same undo step. Undoable.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    trim: (params: ClipsTrimParams): Promise<ClipsTrimResult> => this.caller.call("clips.trim", params ?? {}),
    /**
     * Split a clip in two.
     * The left piece keeps the clip's id. Undoable.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    split: (params: ClipsSplitParams): Promise<ClipsSplitResult> => this.caller.call("clips.split", params ?? {}),
    /**
     * Put clips of one track in a new order.
     * The clips play in the order they are named, across the stretch they occupy now: the first starts where the earliest of them starts, each follows the one before, and the gaps between them stay where they were. Use it after `clips.slice` to rearrange a part bar by bar. The clips must be on one lane with no other clip of that lane among them. Automation does not move. One undo step; nothing is recorded when they are already in that order.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    arrange: (params: ClipsArrangeParams): Promise<ClipsArrangeResult> => this.caller.call("clips.arrange", params ?? {}),
    /**
     * Split clips at moments in time, across tracks.
     * Cuts each clip at each time (seconds from the start of the timeline) that falls inside it, so clips on tracks with different clocks are cut at the same moment. Name the clips, or tracks to cut every clip on them. The left piece of each cut keeps the clip's id. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    splitAt: (params: ClipsSplitAtParams): Promise<ClipsSplitAtResult> => this.caller.call("clips.splitAt", params ?? {}),
    /**
     * Crop clips to a stretch of time, across tracks.
     * Trims each clip to the part of it between two times (seconds from the start of the timeline), so clips on tracks with different clocks are cropped to the same stretch. What is left stays where it was. A clip wholly outside the stretch, or wholly inside it, is left alone. Name the clips, or tracks to crop every clip on them. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    crop: (params: ClipsCropParams): Promise<ClipsCropResult> => this.caller.call("clips.crop", params ?? {}),
    /**
     * Empty a stretch of time on some tracks or on all of them, leaving a gap.
     * Clips are cut at the edges of the stretch and the pieces inside are removed. Nothing moves, so what comes after stays in time: use it to drop the drums for two bars or to make a break. It is the opposite of `clips.crop`, and unlike `project.deleteTime` it closes no gap and leaves automation, markers and chords alone. With no `tracks`, every track is cleared. One undo step; nothing is recorded when the stretch is already empty.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    clear: (params: ClipsClearParams): Promise<ClipsClearResult> => this.caller.call("clips.clear", params ?? {}),
    /**
     * Link clips so they share their content.
     * Linked MIDI clips hold one set of notes, controller points and loop length between them: an edit to any of them, by any method, is an edit to all, on any track. Each keeps its own place, length, offset, name and mute. Audio clips that play the same file link too: they share their gain and gain envelope, and each keeps its own trim, fades, speed and warp markers. A link holds MIDI clips or audio clips, not both. The first clip listed gives its content to the others. If one of the clips is already linked, the rest join its link. Copies and split pieces of a linked clip stay linked; an audio clip that is reversed leaves its link. Linked clips carry the same `link` id in `state.get`. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    link: (params: ClipsLinkParams): Promise<ClipsLinkResult> => this.caller.call("clips.link", params ?? {}),
    /**
     * Unlink clips so each keeps its own content.
     * Each listed clip leaves its link with the notes (or, for an audio clip, the gain and envelope) it has now and is edited on its own from here on. When that leaves one clip in a link, it is unlinked too. Clips that are not linked are left alone. One undo step.
     * Errors: NotFound, ShowLocked.
     */
    unlink: (params: ClipsUnlinkParams): Promise<ClipsUnlinkResult> => this.caller.call("clips.unlink", params ?? {}),
    /**
     * Make a clip of what was just played, without having recorded it.
     * Every MIDI track remembers what it heard while it was not recording: its MIDI input while it is monitored, and notes played with tracks.playNote. This makes a MIDI clip of the last phrase (everything since the last silence of ten seconds, locate, or start or stop of the transport) on one track, or on every track that heard something, and forgets it. Played while the transport ran, the notes land where they sounded and the clip starts on the bar line before them. Played with the transport stopped, the first note starts the clip at the bar the playhead is in and the rest follow at the clock's tempo. Controllers and each note's own expression (MPE) come along. The clip goes on a lane of its own where it would cover another. One undo step. Error 1004 when nothing was played.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    capture: (params?: ClipsCaptureParams): Promise<ClipsCaptureResult> => this.caller.call("clips.capture", params ?? {}),
    /**
     * Join clips on a track into one.
     * Makes one clip from the first start to the last end that sounds like the clips did. MIDI clips merge their notes and controllers as heard (windows, loops and cut notes applied). Audio clips are rendered, with their gain, envelopes and fades, to a new file; gaps become silence and overlaps mix. The clips must be of one type; muted takes are refused. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    join: (params: ClipsJoinParams): Promise<ClipsJoinResult> => this.caller.call("clips.join", params ?? {}),
    /**
     * Copy a clip to another place on its track.
     * Undoable.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    duplicate: (params: ClipsDuplicateParams): Promise<ClipsDuplicateResult> => this.caller.call("clips.duplicate", params ?? {}),
    /**
     * Repeat a clip: copies one after another from its end, a number of them or up to a time.
     * Puts copies of the clip on its track, the first starting where the clip ends and each next one where the last ends, like Duplicate after done several times. With `times`, that many copies; a clip already there is pushed along, as with any clip put on top of another. With `until` or `toEnd`, as many copies as it takes to reach that time (256 at most), the last one cut short to end there; the next clip on the clip's lane is a wall, and the copies stop at it. Give at most one of `times`, `until` and `toEnd`. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    repeat: (params: ClipsRepeatParams): Promise<ClipsRepeatResult> => this.caller.call("clips.repeat", params ?? {}),
    /**
     * Loop the start of a clip's content.
     * Content [0, loop) repeats for as long as the clip lasts. MIDI clips and audio clips that follow the tempo. Undoable.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setLoop: (params: ClipsSetLoopParams): Promise<ClipsSetLoopResult> => this.caller.call("clips.setLoop", params ?? {}),
    /**
     * Write a MIDI clip as a text pattern.
     * Turns a line of mini-notation, as live coders write it, into the clip's notes: `bd*2 [~ sn] hh*4`, `c4 e4 <g4 b4>`, `[c4,e4,g4] ~ c4'min7`, `bd(3,8) hh?`, `{bd sn hh}%4`. The text describes one cycle and its steps share the cycle equally. Words are drum names (bd, sn, hh, oh, cp, rim, lt, mt, ht, cr, rd, cb), note names (c4 is note 60; no octave means 4) note numbers, or steps of the clock's key (`s1 s3 s5`; `s1'` is the key's own chord on that step, `s5'7` its seventh; C major with no key). Patterns in steps are read again when the key changes. `~` is a rest, `[a b]` fits several steps into one, `a,b` plays together, `<a b>` takes turns each cycle, `a|b` takes one of them each cycle by chance (fixed when the text is read; eight cycles are written), `a*2` plays twice as fast, `a/2` half as fast, `a(3,8)` spreads 3 hits over 8 steps, `a?` plays half the time, `a^` is an accent and `a^0.4` a velocity, `a@3` lasts three steps, `a!3` repeats, `_` holds the step before. The clip's notes are replaced and it loops over as many cycles as the pattern needs to come round (at most 64). The clip keeps the text until its notes are edited another way. An empty pattern turns it back into an ordinary clip and keeps the notes. Runs when called, as an edit: nothing is evaluated while audio plays. Undoable. A pattern that cannot be read is error 1004 with `data.at`, the character it went wrong at.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setPattern: (params: ClipsSetPatternParams): Promise<ClipsSetPatternResult> => this.caller.call("clips.setPattern", params ?? {}),
    /**
     * Set an audio clip's fade-in and fade-out.
     * Equal-power fades, in seconds. Undoable.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setFades: (params: ClipsSetFadesParams): Promise<ClipsSetFadesResult> => this.caller.call("clips.setFades", params ?? {}),
    /**
     * Crossfade an audio clip into the clip that follows it.
     * For an audio clip that plays at its own speed, with another audio clip starting exactly where it ends on the same lane (the two halves of a split, for example). The clip plays `seconds` more of its source past its end while it fades out, and the next clip fades in over the same time, both equal power, so the level holds across the join. The length is shortened to the source left after the clip's end and to the next clip's length. 0 removes the crossfade. It goes away by itself when an edit parts the two clips. Clips that follow the tempo are refused for now. Undoable.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    crossfade: (params: ClipsCrossfadeParams): Promise<ClipsCrossfadeResult> => this.caller.call("clips.crossfade", params ?? {}),
    /**
     * Set an audio clip's warp markers.
     * Replaces all of the clip's warp markers; an empty list removes them. Each marker pins a moment of the audio file to a content quarter, and the audio between two markers is stretched evenly, so a late hit can be pulled onto the beat without cutting the clip. Before the first marker and after the last the clip runs at its source tempo. A clip playing at its own speed starts following the tempo (sounding the same at today's tempo). Refused when two markers cross, lie outside the file, or stretch the audio by more than 8 times. Undoable.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setWarp: (params: ClipsSetWarpParams): Promise<ClipsSetWarpResult> => this.caller.call("clips.setWarp", params ?? {}),
    /**
     * Quantize audio: pull the hits of an audio clip onto the grid.
     * Finds where sounds start in the clip (as clips.transients does), puts a warp marker on each, and moves each toward the nearest grid line of the timeline. The clip's ends stay where they are. Replaces the clip's warp markers; a clip at its own speed starts following the tempo. Hits that would need an extreme stretch are left alone. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    warpToGrid: (params: ClipsWarpToGridParams): Promise<ClipsWarpToGridResult> => this.caller.call("clips.warpToGrid", params ?? {}),
    /**
     * Set a clip's gain.
     * Audio clips. Undoable.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setGain: (params: ClipsSetGainParams): Promise<ClipsSetGainResult> => this.caller.call("clips.setGain", params ?? {}),
    /**
     * Make an audio clip follow the track's tempo, or play at its own speed.
     * Following the tempo time-stretches the sound (pitch stays). The clip then has a length, offset and loop in quarters like a MIDI clip. Undoable.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setFollowTempo: (params: ClipsSetFollowTempoParams): Promise<ClipsSetFollowTempoResult> => this.caller.call("clips.setFollowTempo", params ?? {}),
    /**
     * Rename a clip.
     * Undoable.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    rename: (params: ClipsRenameParams): Promise<ClipsRenameResult> => this.caller.call("clips.rename", params ?? {}),
    /**
     * Mute or unmute a clip.
     * A muted clip stays where it is but isn't heard, like an unused take. Undoable.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setMuted: (params: ClipsSetMutedParams): Promise<ClipsSetMutedResult> => this.caller.call("clips.setMuted", params ?? {}),
    /**
     * Give a clip a colour of its own.
     * A clip is drawn in its track's colour until it has one of its own: one of the theme's six, 0 to 5, the ones clocks, groups and markers use. -1 takes it away. Handy for marking sections or takes. Copies and pieces split from the clip keep it. Undoable.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setColour: (params: ClipsSetColourParams): Promise<ClipsSetColourResult> => this.caller.call("clips.setColour", params ?? {}),
    /**
     * Move a clip to another lane.
     * Lanes are rows within one track, so takes can sit above each other. Muting decides what is heard. Clips on one lane never overlap: if the edit would make them, the clip that starts later moves later and the ones after it ripple along, in the same undo step. Undoable.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setLane: (params: ClipsSetLaneParams): Promise<ClipsSetLaneResult> => this.caller.call("clips.setLane", params ?? {}),
    /**
     * Choose which take is heard over a range (comping).
     * Makes the clip the one heard from start to end. Other clips of the same type (audio or MIDI) that overlap the range are split at its edges and their pieces inside are muted; the chosen clip is split the same way and its piece inside is unmuted. Leave out start and end for the whole clip. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    comp: (params: ClipsCompParams): Promise<ClipsCompResult> => this.caller.call("clips.comp", params ?? {}),
    /**
     * Replace an audio clip's gain envelope.
     * Points are placed by source time, so the shape stays on the sound when the clip is trimmed, split or stretched. An empty list makes the clip flat again. Undoable.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setEnvelope: (params: ClipsSetEnvelopeParams): Promise<ClipsSetEnvelopeResult> => this.caller.call("clips.setEnvelope", params ?? {}),
    /**
     * Play an audio clip backwards.
     * Writes a reversed copy of the source next to the project's audio and points the clip at it; the same stretch of sound plays in the same place, back to front. The envelope is mirrored with it. Undoable.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    reverse: (params: ClipsReverseParams): Promise<ClipsReverseResult> => this.caller.call("clips.reverse", params ?? {}),
    /**
     * Set an audio clip's gain so its loudest moment reaches a level.
     * Measures the loudest sample the clip plays (after its envelope) and sets the clip gain. The audio file is not changed. Undoable.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    normalize: (params: ClipsNormalizeParams): Promise<ClipsNormalizeResult> => this.caller.call("clips.normalize", params ?? {}),
    /**
     * Find where sounds start inside an audio clip.
     * Drum hits, plucks and note attacks, as quarters on the track's clock, at least 50 ms apart. Nothing within 10 ms of the clip start is listed. Nothing changes; use clips.slice to cut there.
     * Errors: NotFound, InvalidValue.
     */
    transients: (params: ClipsTransientsParams): Promise<ClipsTransientsResult> => this.caller.call("clips.transients", params ?? {}),
    /**
     * Write the notes heard in an audio clip as a MIDI clip.
     * Listens to an audio clip and adds a MIDI clip with what it hears, at the same place and of the same length. Mode melody follows one note at a time (a voice, a bass, a lead; about 40 Hz to 1500 Hz; chords are not understood). Mode expressive is melody that also gives each note the pitch movement heard inside it (vibrato, a scoop, drift) as the note's own bend, as an MPE controller would have played it, and joins two notes connected by a slide into one bent note. Mode drums turns each hit into a kick (note 36), snare (38) or closed hi-hat (42) by where its energy sits, an open hi-hat (46) or crash cymbal (49) when a bright hit rings on, or a low, mid or high tom (45, 47, 50) when it rings at a clear pitch. The notes go on toTrack, or on a new track when it is left out: a MIDI track for a melody (expressive too), a trigger track with the Drum Machine for drums. The audio clip stays as it is. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    toMidi: (params: ClipsToMidiParams): Promise<ClipsToMidiResult> => this.caller.call("clips.toMidi", params ?? {}),
    /**
     * Put each pitch of a MIDI clip on a track of its own.
     * For every pitch in the clip a copy of the clip's track is made right below it, with its sounds, settings and mix strip and without its clips, named after the track and the note (`Drums C1`), the highest pitch on top. Each gets a clip in the same place holding that pitch's notes as they are heard (loops unrolled). The clip itself stays where it is, so mute or remove it once the new tracks play. Use it to give the kick, the snare and the hats of one drum clip their own tracks and strips. Refused when the clip's notes are all of one pitch or of more than 16. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    toTracksByPitch: (params: ClipsToTracksByPitchParams): Promise<ClipsToTracksByPitchResult> => this.caller.call("clips.toTracksByPitch", params ?? {}),
    /**
     * Split a part into a call and an answer on two tracks.
     * A copy of the clip's track is made right below it, with its sounds, settings and mix strip and without its clips, named after the track (`Lead answer`). The two then trade phrases of `bars` bars, counted from the clip's start: the clip keeps what it plays in the first, third and fifth phrase, and the new track gets a clip in the same place with the phrases between. Both hold the notes as they were heard (loops unrolled; a linked clip is unlinked and a clip written as a pattern becomes plain notes). Give the new track another instrument, an octave (`tracks.transpose`) or a place in the stereo field and one line becomes a conversation. Refused when `bars` is not 1, 2 or 4 or when one side would be left with no notes. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    callAndAnswer: (params: ClipsCallAndAnswerParams): Promise<ClipsCallAndAnswerResult> => this.caller.call("clips.callAndAnswer", params ?? {}),
    /**
     * Keep a Looper's loop as an audio clip.
     * Writes what the built-in Looper in a track's slot holds to a WAV file in the project's audio folder and adds it as an audio clip: on toTrack, or on the looper's own track when that is an audio track, or else on a new audio track beside it. The clip starts at start, or at the bar line at or before the playhead, is as long as the loop and follows the tempo from the tempo it was looped at. The looper keeps its loop and goes on playing; stop or clear it yourself (its mode and clear parameters). Refused while the loop's first pass is still being recorded. One undo step. See docs/LOOPER.md.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    fromLooper: (params: ClipsFromLooperParams): Promise<ClipsFromLooperResult> => this.caller.call("clips.fromLooper", params ?? {}),
    /**
     * Cut a clip into pieces.
     * Splits at each position in `at` that is inside the clip. With `bars`, at each bar line inside it, following meter changes. With `every`, every so many quarters, counted from the bar line before the clip so the cuts sit on the grid (`1` is quarter notes, `0.5` eighths). With none of them, at the transients clips.transients finds. Give at most one of `at`, `bars` and `every`. The pieces come back left to right and the first keeps the clip's id. One undo step for the whole slice. Use the grid to rearrange a part bar by bar or to chop a loop into steps.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    slice: (params: ClipsSliceParams): Promise<ClipsSliceResult> => this.caller.call("clips.slice", params ?? {}),
    /**
     * Read an audio clip's waveform for drawing.
     * The lowest and highest sample of each of `points` equal pieces of the source (all channels together). Nothing changes.
     * Errors: NotFound, InvalidValue.
     */
    peaks: (params: ClipsPeaksParams): Promise<ClipsPeaksResult> => this.caller.call("clips.peaks", params ?? {}),
    /**
     * Replace a MIDI clip's controller points: CCs, pitch bend and pressure.
     * Each point sends one MIDI message when the clip plays it (at the same moment, before any note that starts there). Loops and offsets apply as for notes. Undoable.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setControls: (params: ClipsSetControlsParams): Promise<ClipsSetControlsResult> => this.caller.call("clips.setControls", params ?? {}),
  };
  readonly mixer = {
    /**
     * Get the groups, the mix outputs and the delay the mix adds.
     */
    get: (): Promise<MixerGetResult> => this.caller.call("mixer.get", {}),
    /**
     * Add a group with no children (a return for sends): it sums whatever is routed or sent to it and goes to the main group. Same as mixer.addGroup with kind sum.
     * Errors: Limit, ShowLocked.
     */
    addBus: (params?: MixerAddBusParams): Promise<MixerAddBusResult> => this.caller.call("mixer.addBus", params ?? {}),
    /**
     * Remove a group (same as mixer.removeGroup): its children move to where it went; sends to it turn off.
     * Errors: NotFound, ShowLocked.
     */
    removeBus: (params: MixerRemoveBusParams): Promise<MixerRemoveBusResult> => this.caller.call("mixer.removeBus", params ?? {}),
    /**
     * Change a bus's settings. Only the settings you pass change.
     * Errors: NotFound.
     */
    updateBus: (params: MixerUpdateBusParams): Promise<MixerUpdateBusResult> => this.caller.call("mixer.updateBus", params ?? {}),
    /**
     * Put an effect in one of a bus's insert slots, or empty it.
     * Unlike track slots, bus effects load before the call returns. Faust needs the "faust" capability, plugins the "plugins" capability.
     * Errors: NotFound, InvalidValue, Unavailable, LocalOnly, ShowLocked.
     */
    setBusSlot: (params: MixerSetBusSlotParams): Promise<MixerSetBusSlotResult> => this.caller.call("mixer.setBusSlot", params ?? {}),
    /**
     * Get the routing, sends and automation of a track, a bus or the master bus.
     * Errors: NotFound.
     */
    strip: (params: MixerStripParams): Promise<MixerStripResult> => this.caller.call("mixer.strip", params ?? {}),
    /**
     * Send a track or group somewhere: into a group, to a pair of outputs, or nowhere. This is how strips move between groups.
     * A group cannot go into itself or into a group inside it.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setOutput: (params: MixerSetOutputParams): Promise<MixerSetOutputResult> => this.caller.call("mixer.setOutput", params ?? {}),
    /**
     * Choose which pair of outputs is "the mix": what the loudness meter measures and what export renders as the mix.
     * Errors: InvalidValue, ShowLocked.
     */
    setMixTarget: (params: MixerSetMixTargetParams): Promise<MixerSetMixTargetResult> => this.caller.call("mixer.setMixTarget", params ?? {}),
    /**
     * Set one of a track's four sends: a copy of its audio at some level to a bus.
     * Errors: NotFound.
     */
    setSend: (params: MixerSetSendParams): Promise<MixerSetSendResult> => this.caller.call("mixer.setSend", params ?? {}),
    /**
     * Replace one automation lane of a track, a bus or the master bus.
     * Values between points ramp (bent by a point's curve) unless a point has step true. Before the first point the lane holds the first value, after the last the last value. Positions are quarters on the strip's clock (a track's own clock, or the group's clock). Any control a strip shows can have a lane (see AutomationTarget).
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setAutomation: (params: MixerSetAutomationParams): Promise<MixerSetAutomationResult> => this.caller.call("mixer.setAutomation", params ?? {}),
    /**
     * Turn a strip's automation on or off.
     * Errors: NotFound.
     */
    setAutomationEnabled: (params: MixerSetAutomationEnabledParams): Promise<MixerSetAutomationEnabledResult> => this.caller.call("mixer.setAutomationEnabled", params ?? {}),
    /**
     * List the parameters of the instrument or effect in a slot, with their values.
     * Built-in instruments, Faust modules (their sliders, knobs and buttons) and plugins have parameters. An empty slot has none.
     * Errors: NotFound.
     */
    parameters: (params: MixerParametersParams): Promise<MixerParametersResult> => this.caller.call("mixer.parameters", params ?? {}),
    /**
     * Read what the instrument or effect in a slot shows: its meters and positions, now.
     * Some devices show values that nobody sets: the Compressor's gain reduction, the Looper's place in its loop and the loop's length, the Tuner's note, cents and frequency. A Faust module gets one for every `hbargraph` or `vbargraph` it declares (a `[unit:dB]` in the label becomes the unit). Read it a few times a second to draw a meter. A device with nothing to show, and an empty slot, give an empty list. Plugins (AU, VST3, CLAP) have none.
     * Errors: NotFound.
     */
    readouts: (params: MixerReadoutsParams): Promise<MixerReadoutsResult> => this.caller.call("mixer.readouts", params ?? {}),
    /**
     * Set a parameter of the instrument or effect in a slot.
     * The value is kept with the project and set again when the slot reloads. An automation lane for the same parameter overrides it while automation is on.
     * Errors: NotFound.
     */
    setParameter: (params: MixerSetParameterParams): Promise<MixerSetParameterResult> => this.caller.call("mixer.setParameter", params ?? {}),
    /**
     * Put every parameter of the instrument or effect in a slot back to its default.
     * All of the device's parameters return to the values it starts with, as one undo step. Automation lanes and pinned controls stay; a lane still overrides its parameter while automation is on. Returns the parameters as they now stand.
     * Errors: NotFound.
     */
    resetParameters: (params: MixerResetParametersParams): Promise<MixerResetParametersResult> => this.caller.call("mixer.resetParameters", params ?? {}),
    /**
     * Move the knobs of the instrument or effect in a slot a random way from where they are.
     * Each parameter moves by at most amount of its knob's travel, up or down, as one undo step: a small amount gives a variation of the sound, 1 a new one. Left alone: parameters that pick one of a few things (switches and lists), and the ones that set how loud the device is or how much of it is heard (volume, level, gain, output, mix), so the level never jumps. With a seed the same call moves them the same way. Returns how many moved and the parameters as they now stand.
     * Errors: NotFound.
     */
    varyParameters: (params: MixerVaryParametersParams): Promise<MixerVaryParametersResult> => this.caller.call("mixer.varyParameters", params ?? {}),
    /**
     * List the presets of the sound module in a slot.
     * Presets are named sets of parameter values for a Faust or WebAssembly module. A module brings its own in a NAME.presets.json file beside it, and people save more with mixer.savePreset. A slot that holds something else (a built-in, a plugin, an empty slot) has none, and canSave is false for it. Sorted by name; a saved preset hides a module's preset of the same name.
     * Errors: NotFound.
     */
    presets: (params: MixerPresetsParams): Promise<MixerPresetsResult> => this.caller.call("mixer.presets", params ?? {}),
    /**
     * Set a slot's parameters from one of its presets.
     * Every parameter the preset names is set, and every other parameter of the module goes back to where the module starts, so a preset always gives the same sound. Values the module does not have are skipped. The whole change is one undo step. Read the new values with mixer.parameters. It can be called straight after slots.set, while the module is still loading: the values are kept with the slot and are there when the module arrives (`set` then counts the values kept). With amount under 1 the knobs go only part of the way, which makes a sound between the one you have and the preset; set then counts every parameter that was placed.
     * Errors: NotFound.
     */
    applyPreset: (params: MixerApplyPresetParams): Promise<MixerApplyPresetResult> => this.caller.call("mixer.applyPreset", params ?? {}),
    /**
     * Move a slot to the next or the previous of its presets.
     * Applies the preset after the one the sound is on (see `current` in mixer.presets), or the one before it with by -1, going round at the ends of the list. With the knobs somewhere of their own it starts at the first preset, or at the last with by -1. One undo step, like mixer.applyPreset. Made for a button on a controller or a key: stepping through the presets of a sound while it plays. A slot without presets is not found.
     * Errors: NotFound.
     */
    stepPreset: (params: MixerStepPresetParams): Promise<MixerStepPresetResult> => this.caller.call("mixer.stepPreset", params ?? {}),
    /**
     * Save a slot's parameter values as a preset.
     * Writes the current value of every parameter to a file in the presets folder of this computer (~/.signalbox/presets/MODULE/NAME.json), where every project finds it. Saving under a name that exists replaces that preset; a module's own presets are never changed, a saved one of the same name is shown instead. The name is also the file's name, so it cannot hold / \ : * ? " < > |.
     * Errors: NotFound, InvalidValue, Unavailable, Failed.
     */
    savePreset: (params: MixerSavePresetParams): Promise<MixerSavePresetResult> => this.caller.call("mixer.savePreset", params ?? {}),
    /**
     * Remove a preset someone saved.
     * Moves the preset's file to ~/.signalbox/removed, so a slip can be undone by moving it back. Presets that came with a module stay; if a saved preset was hiding one of those, the module's own shows again.
     * Errors: NotFound, InvalidValue.
     */
    removePreset: (params: MixerRemovePresetParams): Promise<MixerRemovePresetResult> => this.caller.call("mixer.removePreset", params ?? {}),
    /**
     * List a strip's controls: its faders, knobs and toggles, with their units and values.
     * Audio and MIDI tracks have gain (dB), pan, mute, solo and a knob per send in use; buses and master gain, pan and mute; VCA groups gain and mute. An extension's track kind declares its own list, and any parameter can be pinned.
     * Errors: NotFound.
     */
    controls: (params: MixerControlsParams): Promise<MixerControlsResult> => this.caller.call("mixer.controls", params ?? {}),
    /**
     * Move a control. Follows link groups; undoable; values outside the range are clamped.
     * Errors: NotFound, InvalidValue.
     */
    setControl: (params: MixerSetControlParams): Promise<MixerSetControlResult> => this.caller.call("mixer.setControl", params ?? {}),
    /**
     * Add a control to a strip: a knob for any parameter of its instruments and effects, or any target.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    pinControl: (params: MixerPinControlParams): Promise<MixerPinControlResult> => this.caller.call("mixer.pinControl", params ?? {}),
    /**
     * Remove a pinned control.
     * Errors: NotFound, ShowLocked.
     */
    unpinControl: (params: MixerUnpinControlParams): Promise<MixerUnpinControlResult> => this.caller.call("mixer.unpinControl", params ?? {}),
    /**
     * Give a track its own controls, replacing the built-in ones: what an extension's track kind uses.
     * Values of port: and value: targets are kept with the project and handed to the extension that owns the port. Not undoable; the declaring extension sets them again when it starts.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    declareControls: (params: MixerDeclareControlsParams): Promise<MixerDeclareControlsResult> => this.caller.call("mixer.declareControls", params ?? {}),
    /**
     * List every group, parents before their children.
     */
    groups: (): Promise<MixerGroupsResult> => this.caller.call("mixer.groups", {}),
    /**
     * Group tracks and groups: a new group goes where its members went (if they agree, else into the main group) and they move into it.
     * Errors: InvalidValue, ShowLocked.
     */
    addGroup: (params?: MixerAddGroupParams): Promise<MixerAddGroupResult> => this.caller.call("mixer.addGroup", params ?? {}),
    /**
     * Change a group: name, kind, link, members, where it goes, its port, fader, pan, mute, intensity and colour.
     * Members not listed move out to where the group goes; listed ones move in.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    updateGroup: (params: MixerUpdateGroupParams): Promise<MixerUpdateGroupResult> => this.caller.call("mixer.updateGroup", params ?? {}),
    /**
     * Make a second copy of a group with everything inside it.
     * The copy holds a copy of every track in the group, with its clips, sounds, settings, sends and automation, and of every group nested in it. It goes where the original goes. Names get the next free number (`Drums 2`), and the copied tracks sit after the group's last track. Clips are copies with ids of their own. One undo step. Use it to try another arrangement of a whole section of the band, or to layer a second set of the same parts.
     * Errors: NotFound, Limit, ShowLocked.
     */
    duplicateGroup: (params: MixerDuplicateGroupParams): Promise<MixerDuplicateGroupResult> => this.caller.call("mixer.duplicateGroup", params ?? {}),
    /**
     * Remove a group: its children move to where it went; sends to it turn off.
     * Errors: NotFound, ShowLocked.
     */
    removeGroup: (params: MixerRemoveGroupParams): Promise<MixerRemoveGroupResult> => this.caller.call("mixer.removeGroup", params ?? {}),
    /**
     * Learn: the next MIDI control change or OSC message Signalbox receives will move this control. No strip cancels.
     * Errors: NotFound, ShowLocked.
     */
    learn: (params?: MixerLearnParams): Promise<MixerLearnResult> => this.caller.call("mixer.learn", params ?? {}),
    /**
     * Move the control that has learned an OSC address, or teach the address to the control that is waiting to learn.
     * OSC learn. Any OSC message Signalbox receives at an address that is not one of its own (so not under `/signalbox/`) arrives here with its first number as the value: a fader on a phone or tablet layout sends `/1/fader1 0.5`, say. While a control is waiting to learn (`mixer.learn`, or MIDI learn in the app) the address becomes its source, in place of any MIDI controller it had. After that a value from 0 to 1 moves the control over its whole range, and a toggle is on from 0.5 up. Learned addresses are saved with the project, show as `osc /1/fader1` in `mixer.controls`, and `mixer.unlearn` forgets them. Call this method directly to move learned controls from an extension.
     */
    oscControl: (params: MixerOscControlParams): Promise<MixerOscControlResult> => this.caller.call("mixer.oscControl", params ?? {}),
    /**
     * Forget the MIDI control learned for a control.
     * Errors: NotFound, ShowLocked.
     */
    unlearn: (params: MixerUnlearnParams): Promise<MixerUnlearnResult> => this.caller.call("mixer.unlearn", params ?? {}),
    /**
     * Read every strip's meters, each sum group's loudness and the mix outputs' loudness.
     * Poll it 10 to 30 times a second for a live display. Levels are dBFS; loudness is LUFS. Sum groups carry a loudness object (vca groups have no audio of their own); loudness is the mix outputs'.
     */
    meters: (): Promise<MixerMetersResult> => this.caller.call("mixer.meters", {}),
    /**
     * Clear the clip lights and start the loudness measurements again: every one, or one strip's.
     * Errors: NotFound.
     */
    resetMeters: (params?: MixerResetMetersParams): Promise<MixerResetMetersResult> => this.caller.call("mixer.resetMeters", params ?? {}),
    /**
     * Read the full loudness meter of the mix outputs or of a sum group.
     * Integrated loudness, loudness range and the maxima count from the last mixer.resetMeters for that strip (or for every strip). Tracks and vca groups have no loudness meter.
     * Errors: NotFound.
     */
    loudness: (params?: MixerLoudnessParams): Promise<MixerLoudnessResult> => this.caller.call("mixer.loudness", params ?? {}),
    /**
     * Read the spectrum of the mix outputs, a sum group or a track, now.
     * How much of each pitch range is in the signal over the last 4096 samples (85 ms at 48 kHz): one level per band, in dBFS, with the bands spaced evenly in pitch from 20 Hz to 20 kHz. Each band reads its strongest frequency, so a full-scale sine reads 0 and silence -120. Read it a few times a second to draw an analyzer. A track's spectrum is taken after its effects and before its fader, so it does not move with the volume. Vca groups have no spectrum.
     * Errors: NotFound.
     */
    spectrum: (params?: MixerSpectrumParams): Promise<MixerSpectrumResult> => this.caller.call("mixer.spectrum", params ?? {}),
    /**
     * Bypass a slot, or bring it back.
     * A bypassed effect passes its input through and is not run; a bypassed instrument goes silent. The change glides over about 10 ms. Undoable.
     * Errors: NotFound, InvalidValue.
     */
    setSlotBypass: (params: MixerSetSlotBypassParams): Promise<MixerSetSlotBypassResult> => this.caller.call("mixer.setSlotBypass", params ?? {}),
    /**
     * Set how much of a slot's effect to hear (wet/dry).
     * Glides over about 10 ms. Has no effect on an instrument slot. Undoable.
     * Errors: NotFound, InvalidValue.
     */
    setSlotMix: (params: MixerSetSlotMixParams): Promise<MixerSetSlotMixResult> => this.caller.call("mixer.setSlotMix", params ?? {}),
    /**
     * Make a slot's effect listen to another track or to an audio input (sidechain).
     * Connects the key input of the device in a slot (a compressor, a gate, any effect that takes a key) to a track: the device then reacts to that track's signal instead of its own, so a bass can duck under a kick or music under a voice. The key is the source track after its own effects and before its fader, so a muted track still works as a key. An empty source disconnects it. Strip.slotTakesSidechain says which slots hold a device that listens to a key; the setting is kept on any slot. A source is a track, a group that sums its tracks, or a hardware audio input written `in:1` up to `in:32`. A group keys with everything inside it after the group's own effects and before its fader (all the drums at once); a track hears a group one audio block late, a few milliseconds. What comes in on an input keys the device directly, with no track needed, so a talk microphone can duck the music (an input the audio device does not have is silence). A VCA group has no audio and is refused; removing a group disconnects what listened to it. A track cannot listen to itself, and a loop of tracks listening to each other is refused. Undoable.
     * Errors: NotFound, InvalidValue.
     */
    setSlotSidechain: (params: MixerSetSlotSidechainParams): Promise<MixerSetSlotSidechainResult> => this.caller.call("mixer.setSlotSidechain", params ?? {}),
    /**
     * Move an effect to another position in a strip's chain.
     * Track inserts are slots 1 and up (the instrument in slot 0 stays put); bus and master slots are 0 and up. Bypass, mix, parameter values, automation and pinned controls move with their effect. The effects that move are reloaded. Undoable.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    moveSlot: (params: MixerMoveSlotParams): Promise<MixerMoveSlotResult> => this.caller.call("mixer.moveSlot", params ?? {}),
    /**
     * Take a slot out of a strip's effect chain.
     * The slots after it shift down one, with their bypass, mix, parameter values, automation and pinned controls; automation and controls of the removed effect go with it. Those effects keep running without a reload. A chain never gets shorter than the default (track slots 0 to 4, bus slots 0 to 3): an empty slot is added at the end instead. The instrument (track slot 0) can only be emptied with slots.set. Undoable.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    removeSlot: (params: MixerRemoveSlotParams): Promise<MixerRemoveSlotResult> => this.caller.call("mixer.removeSlot", params ?? {}),
    /**
     * List the modulator types and the settings each has.
     * The same types run inside racks (racks.set) and on strips (mixer.setModulators).
     */
    modulatorTypes: (): Promise<MixerModulatorTypesResult> => this.caller.call("mixer.modulatorTypes", {}),
    /**
     * Read the modulators of a track or group.
     * Modulators move a strip's gain, pan, sends and any parameter of its devices by themselves: an LFO on a filter cutoff, an envelope from the notes on a plugin's drive, a follower that ducks one track under another, a light show's curve lane opening a reverb send. They run with the audio, once per block, and add to the hand-set or automated value without changing it. See docs/MODULATION.md.
     * Errors: NotFound.
     */
    modulators: (params: MixerModulatorsParams): Promise<MixerModulatorsResult> => this.caller.call("mixer.modulators", params ?? {}),
    /**
     * Replace the modulators of a track or group.
     * Sets the whole list (at most 16). A modulator without an id is new and gets one. Settings a type does not have are dropped and the rest kept in range; routes with amount 0 are dropped. Undoable.
     * Errors: NotFound, InvalidValue.
     */
    setModulators: (params: MixerSetModulatorsParams): Promise<MixerSetModulatorsResult> => this.caller.call("mixer.setModulators", params ?? {}),
    /**
     * Add a modulator to a track or group.
     * Adds one with default settings and no routes; point it at something with mixer.routeModulator. The result's id is the new modulator's. Undoable.
     * Errors: NotFound, InvalidValue.
     */
    addModulator: (params: MixerAddModulatorParams): Promise<MixerAddModulatorResult> => this.caller.call("mixer.addModulator", params ?? {}),
    /**
     * Remove a modulator.
     * What it moved goes back to where each control sits. Undoable.
     * Errors: NotFound, InvalidValue.
     */
    removeModulator: (params: MixerRemoveModulatorParams): Promise<MixerRemoveModulatorResult> => this.caller.call("mixer.removeModulator", params ?? {}),
    /**
     * Change one setting of a modulator.
     * Like turning a device's knob: takes effect at once and is not an undo step of its own. mixer.modulatorTypes lists the settings.
     * Errors: NotFound, InvalidValue.
     */
    setModulatorSetting: (params: MixerSetModulatorSettingParams): Promise<MixerSetModulatorSettingResult> => this.caller.call("mixer.setModulatorSetting", params ?? {}),
    /**
     * Point a modulator at a control, or change how far it moves it.
     * Adds or changes the route from a modulator to a target with an amount from -1 to 1; amount 0 takes the route away. A parameter target must exist on the strip now. Undoable.
     * Errors: NotFound, InvalidValue.
     */
    routeModulator: (params: MixerRouteModulatorParams): Promise<MixerRouteModulatorResult> => this.caller.call("mixer.routeModulator", params ?? {}),
    /**
     * Choose how a strip uses its automation: off, read, touch, latch or write.
     * Recordings in progress on the strip end where they are. Undoable.
     * Errors: NotFound.
     */
    setAutomationMode: (params: MixerSetAutomationModeParams): Promise<MixerSetAutomationModeResult> => this.caller.call("mixer.setAutomationMode", params ?? {}),
    /**
     * Let lanes overridden by hand play again.
     * One lane (strip and target), every lane of a strip (strip only) or every lane of every strip (no params).
     * Errors: NotFound.
     */
    reenableAutomation: (params?: MixerReenableAutomationParams): Promise<MixerReenableAutomationResult> => this.caller.call("mixer.reenableAutomation", params ?? {}),
    /**
     * Hold or let go of a control, for touch and latch recording.
     * A surface with touch-sensitive faders calls this when a fader is grabbed (down true) and released (false). Without it a control counts as held while it keeps moving and as let go after half a second without a change.
     * Errors: NotFound.
     */
    touchControl: (params: MixerTouchControlParams): Promise<MixerTouchControlResult> => this.caller.call("mixer.touchControl", params ?? {}),
    /**
     * Move or copy every lane's points in a range of a strip.
     * Points from `from` up to `to` (quarters on the strip's clock) move by `delta` quarters, replacing what was at the destination; with copy true the originals stay. Lanes with no point in the range are left alone. One undo step. clips.move and clips.duplicate do this themselves when automationFollowsClips is on.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    shiftAutomation: (params: MixerShiftAutomationParams): Promise<MixerShiftAutomationResult> => this.caller.call("mixer.shiftAutomation", params ?? {}),
    /**
     * Choose whether moving or duplicating a clip takes the automation under it along.
     * Saved with the project. On by default.
     */
    setAutomationFollowsClips: (params: MixerSetAutomationFollowsClipsParams): Promise<MixerSetAutomationFollowsClipsResult> => this.caller.call("mixer.setAutomationFollowsClips", params ?? {}),
  };
  readonly export = {
    /**
     * Render the project to audio files: the mix, and optionally stems and chosen groups.
     * Rendering happens offline, in the background, faster than real time, while you keep playing. It renders a copy of the project as it is when you call. export.progress reports progress and the files when it is done. Only from programs on this computer.
     * Errors: InvalidValue, LocalOnly, ShowLocked.
     */
    start: (params: ExportStartParams): Promise<ExportStartResult> => this.caller.call("export.start", params ?? {}),
    /**
     * Render the mix and say how loud it is, without writing a file.
     * How loud is the song? The project is rendered offline, in the background, as `export.start` renders it, the mix is measured whole and nothing is kept: when it has finished, `export.get` (and the last `export.progress` event) has `lufs`, the integrated loudness, and `peakDb`, the highest sample, with no `files`. Streaming services play music at about -14 LUFS and turn louder songs down, so a mix far under that has room and one far over it gains nothing. `export.start` reports the same two numbers for the file it writes, and its `loudness` sets the level by them. One job at a time: refused while an export, a measurement or a listen for levels is running. `export.cancel` stops it.
     * Errors: InvalidValue, ShowLocked.
     */
    measure: (params?: ExportMeasureParams): Promise<ExportMeasureResult> => this.caller.call("export.measure", params ?? {}),
    /**
     * Get the progress of the current or last export.
     */
    get: (): Promise<ExportGetResult> => this.caller.call("export.get", {}),
    /**
     * Stop the export that is running. Nothing is written.
     */
    cancel: (): Promise<ExportCancelResult> => this.caller.call("export.cancel", {}),
  };
  readonly project = {
    /**
     * List the undo history.
     * Every edit made through the app, the API or a script is a named step. Opening or starting a project empties the history.
     */
    history: (): Promise<ProjectHistoryResult> => this.caller.call("project.history", {}),
    /**
     * Undo the last step, or several.
     * Takes back the newest steps of the history. Returns the history afterwards with `done`, the number of steps undone (0 when there was nothing to undo).
     * Errors: ShowLocked.
     */
    undo: (params?: ProjectUndoParams): Promise<ProjectUndoResult> => this.caller.call("project.undo", params ?? {}),
    /**
     * Redo what was undone, one step or several.
     * Returns the history afterwards with `done`, the number of steps redone. A new edit after an undo empties the redo list.
     * Errors: ShowLocked.
     */
    redo: (params?: ProjectRedoParams): Promise<ProjectRedoResult> => this.caller.call("project.redo", params ?? {}),
    /**
     * Open a gap in the whole arrangement: everything from a moment on moves later.
     * Makes room for a new section. Times are seconds from the start of the timeline, so tracks on different clocks move together. A clip that an edge of the edit falls inside is cut there first. What moves: clips on every track, automation on every track and group, markers, the points and cues of signal tracks that do not loop, chords, key changes and the loop. Tempo and meter changes stay where they are, so with tempo changes after the edit a clip counted in beats can last a different time than before. One undo step. Automation holds its value across the gap, and a loop that the moment falls inside grows by the length.
     * Errors: InvalidValue, ShowLocked.
     */
    insertTime: (params: ProjectInsertTimeParams): Promise<ProjectInsertTimeResult> => this.caller.call("project.insertTime", params ?? {}),
    /**
     * Cut a stretch of time out of the whole arrangement and close the gap.
     * Removes a section. Times are seconds from the start of the timeline, so tracks on different clocks move together. A clip that an edge of the edit falls inside is cut there first. What moves: clips on every track, automation on every track and group, markers, the points and cues of signal tracks that do not loop, chords, key changes and the loop. Tempo and meter changes stay where they are, so with tempo changes after the edit a clip counted in beats can last a different time than before. One undo step. Clips, points, chords and key changes inside the stretch go, and so do markers inside it, with the cues that start at them. The chord and key that held at the end of the stretch hold from the cut on. A loop that lay inside the stretch is switched off.
     * Errors: InvalidValue, ShowLocked.
     */
    deleteTime: (params: ProjectDeleteTimeParams): Promise<ProjectDeleteTimeResult> => this.caller.call("project.deleteTime", params ?? {}),
    /**
     * Repeat a stretch of time right after itself, on every track.
     * Plays a section twice. Everything after the stretch moves later by its length, then the stretch is copied into the room: clips (with ids of their own; linked clips stay linked), automation, signal points, chords and key changes. Markers are not copied, and a loop around the stretch stays on the original. Times are seconds from the start of the timeline, so tracks on different clocks move together. A clip that an edge of the edit falls inside is cut there first. What moves: clips on every track, automation on every track and group, markers, the points and cues of signal tracks that do not loop, chords, key changes and the loop. Tempo and meter changes stay where they are, so with tempo changes after the edit a clip counted in beats can last a different time than before. One undo step.
     * Errors: InvalidValue, ShowLocked.
     */
    duplicateTime: (params: ProjectDuplicateTimeParams): Promise<ProjectDuplicateTimeResult> => this.caller.call("project.duplicateTime", params ?? {}),
    /**
     * Move the whole song to another key.
     * Every clock's key, key changes and chords move by `semitones`, and so do the notes of every MIDI clip on the tracks that play pitches: MIDI tracks with no drum rack in their slots. Name `tracks` to choose the tracks yourself. A pattern clip written in steps of the key (`s1 s3 s5`) follows the key; any other pattern clip becomes plain notes. A note that would leave the 128 MIDI notes stays where it is. Audio clips do not change. One undo step.
     * Errors: InvalidValue, ShowLocked.
     */
    transpose: (params: ProjectTransposeParams): Promise<ProjectTransposeResult> => this.caller.call("project.transpose", params ?? {}),
    /**
     * Loosen the timing and velocities of every part, so a sketch sounds less like a machine.
     * Parts written from the chords or drawn on the grid start exactly on time at the same few velocities. This moves the start of every note in every MIDI clip up to `timing` quarters early or late and its velocity up to `velocity` up or down, by chance, as `clips.humanize` does for one clip. Each clip gets its own chances, so parts written alike do not stay locked together; the same `seed` on the same song gives the same result. Linked clips share their notes, so one of each link is changed and the others follow; clips written as a pattern stay as written; audio clips do not change. Name `tracks` to loosen only some. One undo step; with no notes to change it returns zeros and takes none.
     * Errors: InvalidValue, ShowLocked.
     */
    humanize: (params?: ProjectHumanizeParams): Promise<ProjectHumanizeResult> => this.caller.call("project.humanize", params ?? {}),
    /**
     * Give every MIDI track the same swing, or make the whole song straight again.
     * Swing only sounds right when the parts agree on it. This sets the swing of every MIDI and trigger track at once, as `tracks.update {swing, swingGrid}` does for one: every second step of `grid` quarters (0.5 eighths, 0.25 sixteenths) plays `swing` of a step late. 0 is straight, a third is triplet swing, 0.75 the most. Swing changes how the notes play, not the notes, so it can be changed or taken off again at any time. Name `tracks` to set only some (of any kind). One undo step; `tracks` in the result is how many changed, and when all were there already it is 0 and no undo step is taken.
     * Errors: InvalidValue, ShowLocked.
     */
    swing: (params: ProjectSwingParams): Promise<ProjectSwingResult> => this.caller.call("project.swing", params ?? {}),
    /**
     * Read the project: where it is saved, whether it has unsaved changes, and optionally the whole project document.
     */
    get: (params?: ProjectGetParams): Promise<ProjectGetResult> => this.caller.call("project.get", params ?? {}),
    /**
     * Describe the whole project in a few lines of text.
     * The first call for a script or an agent that has just connected and needs to know what it is looking at. `text` says, in plain lines: each clock with its tempo, meter and key; each track with its id, kind, instrument, effects and how many clips it holds; the song's sections on the first clock with their bars, chords and the tracks that play in each (as `markers.outline` gives them); and how long the song is. The numbers beside it are the counts and the length, for a quick check without reading the text. Read-only; it never changes anything. For the details behind a line use `tracks.get`, `clocks.get`, `markers.outline` and `clocks.chordNumerals`.
     */
    describe: (): Promise<ProjectDescribeResult> => this.caller.call("project.describe", {}),
    /**
     * List what stands out in the project: silent parts, missing key or chords, notes outside the key.
     * A second pair of ears for a script or an agent between edits. Each finding has a `kind`, a line of `text`, the ids it is about and the `method` that usually deals with it (null when there is none): `noInstrument` (a track has notes and nothing in its first slot), `mutedTrack` (a muted track holds clips), `emptyTracks` (tracks without clips beside tracks with them), `sameSound` (three or more tracks with notes still play the instrument every new track starts with; `tracks` names them and `tracks.instrumentsByName` gives each one that fits its name), `noKey` and `noChords` (a clock's pitched parts play and it has no key, or no chord, written), `outOfKey` (a pitched track spends a fifth or more of its notes' time outside the clock's key; `percent` says how much; not reported on clocks with key changes), `noBass` and `lowClash` (on a clock with three or more pitched parts, none of them plays mostly below C3, or two or more do; `tracks` names the ones that crowd the low end and `clips.foldNotes` moves one up), `noTune` (a clock with chords and three or more pitched parts has no part above the bass that moves one note at a time, and no audio clip that might be the singer; `clips.fromChords` with the part `melody` sketches one), `flatDynamics` (a track's sixteen or more notes, outside clips written as a pattern, all have one velocity; `clips.humanize` or `clips.setVelocities` gives them life), `noSections` (eight bars or more and no marker; `markers.fromClips` finds the sections where the tracks change and `markers.writeForm` writes them from text), `emptySection` (nothing plays in a section that is not the last) and `sameThroughout` (three or more sections with the same two or more tracks playing in each), which `markers.arrangeByName` deals with when a section is called Intro, Verse, Bridge, Outro or the like, and `markers.breakDown` section by section otherwise. `noFills` names a drum `track` that plays straight into two or more sections with no fill before any of them (no short clip ending on a marker, no beat with a fill written in); `markers.fillBefore` writes them. `abruptEnd` says a song of eight bars or more stops with two or more tracks playing to the last moment and nothing closing it (no clip named Ending, no fade to silence, no tempo change); `clips.addEnding` writes a held last chord, `markers.fadeOutEnding` a repeat that fades and `clocks.slowEnding` slows into the end. `abruptStart` says a song of sixteen bars or more with two or more sections opens with every part it has, three or more, and its first section is not called an intro; `markers.addIntro` puts the opening bars before it with the drums and the bass resting. `sameVerses` names the `marker` of a later section called Verse whose pitched parts play note for note what the first Verse plays; `markers.varyByName` turns its chords and sets the verses and the last chorus apart. `sameChords` names the `marker` of the first section called Chorus (or Refrain, or Hook) when it has, bar for bar, the chords of the first Verse and those chords move; `markers.setChords` gives that section a progression of its own and moves its parts onto it. `noBridge` says a song in a key has two or more sections called Verse and two or more called Chorus (or Refrain, or Hook) and none called a bridge, middle, break, solo, interlude or instrumental; it names the `marker` of the last chorus, and `markers.addBridge` puts a bridge before it. `evenSections` says three or more sections play equally hard although their names tell a verse or an intro from a chorus; `markers.dynamicsByName` sets them by name. `evenFaders` and `allCentre` say the mix has not been started: four or more tracks have clips and every fader is at one level, or every pan is in the middle; `tracks.roughLevels` and `tracks.spreadPans` give a first balance and a first stereo picture. `mixOver` says the mix went over full scale the last time it played: the mix meter's highest true peak since its reset (`peak`, dBTP, as `mixer.loudness` reports it) is above 0, so an export would clip; `tracks.levelByListening` sets the faders with room at the top, and `mixer.resetMeters` or a new project clears the reading. It is the one finding that depends on the song having been played. `beatOffMeter` names a drum `track` and the first `clip` on it that plays a stock beat counted another way than its bar (a beat in four in a bar of 6/8 or 3/4, the Waltz in a bar of four), which happens when a clock's meter is changed under a song; `clips.setPattern` writes a beat that fits (Waltz for 3/4, Five four for 5/4, Six eight for 6/8, Seven eight for 7/8, Slow blues for 12/8). `text` is the findings as a list, or "Nothing stands out.". They are things to look at, not errors: a blues is out of its key on purpose. Read-only; it never changes anything. See `project.describe` for what the project holds.
     */
    review: (): Promise<ProjectReviewResult> => this.caller.call("project.review", {}),
    /**
     * Give a sketched song its finishing touches in one step.
     * Does what `project.review` would send a script to do, for the findings that have one plain answer, as a single undo step ("Finishing touches"). In this order, and each only when it is still to do: three or more parts that still play the instrument a new track starts with (`sameSound`) get instruments by their tracks' names (`tracks.instrumentsByName`, step `sounds`); when three or more tracks have clips and no track has an effect yet, the tracks whose names ask for one get a first effect chain (`tracks.effectsByName`, step `effects`); the verses and the last chorus are set apart (`markers.varyByName`); when the drums play straight into every section (`noFills`) a fill is written before each section and a crash where the drums start one (`markers.fillBefore`, `markers.crash`); a song that just stops (`abruptEnd`) gets a held last chord of two bars (`clips.addEnding`); the sections are levelled by their names (`markers.dynamicsByName`); and a mix nobody has started gets a first stereo picture and a first balance (`allCentre`: `tracks.spreadPans`; `evenFaders`: `tracks.roughLevels`). `steps` lists what was done, each with the method it stands for and a `count` (changes, clips, notes or tracks, as that method counts them); it is empty, and no undo step is taken, when there was nothing to do, so a second call changes nothing. `findings` and `text` are the review afterwards: what is left is for a person to decide (a tune to write, an empty track, notes that are all hit equally hard). It goes by names, notes and settings, not by listening. With `listen` the last step, the levels, is done by ear when it is needed: the other steps are made first, then `tracks.levelByListening` starts and `listening` is true; its faders arrive when the render ends, as an undo step of their own ("Levels by listening"), so `findings` may still name `evenFaders` until then. Without it, or while an export or another listen runs, the levels are the rough ones by name.
     * Errors: ShowLocked.
     */
    finish: (params?: ProjectFinishParams): Promise<ProjectFinishResult> => this.caller.call("project.finish", params ?? {}),
    /**
     * Sketch a whole song from a chord chart, on the tracks that are there.
     * One call from a chart to something to listen to, as a single undo step ("Song from a chart"). The chart is written from the start of the clock with a marker for each section it names (`clocks.writeChart`: rows of chords, four bars to a line or with bar lines, and lines such as `Verse:` between them); every track gets a part from the chords, picked by the track's name, the drum track a beat (`clips.partsFromChords`); the parts sit out by section name, so the intro and the verses are thinner than the choruses (`markers.arrangeByName`); and the song gets its finishing touches (`project.finish`). `markers` are the sections, `parts` says which part each track got, `steps` what the finishing touches did, and `findings` and `text` are the review of the result: what is left is for a person, as a rule the tune. A first line such as `A Minor, 90 BPM, 3/4` (what `clocks.chordChart` writes at the top) sets the clock's key, tempo and meter as part of the same step, each only when the line gives it; without one, set the tempo and the key first (`clocks.setKey`; a chart written in Roman numerals needs a key). It is for a project whose tracks are still empty, such as a template just opened: refused when a track on the clock already has a clip, when no track there holds MIDI, or when the chart cannot be read. With `listen` the last step, the levels, is done by ear when it is needed: the other steps are made first, then `tracks.levelByListening` starts and `listening` is true; its faders arrive when the render ends, as an undo step of their own ("Levels by listening"), so `findings` may still name `evenFaders` until then. Without it, or while an export or another listen runs, the levels are the rough ones by name. With `band` an empty project needs no tracks of its own: when fewer than three tracks on the clock hold MIDI, Drums, Bass, Piano, Strings and Lead are added first (see the parameter) and `added` names them; undoing the song takes them away again. A chart whose first line gives no key, on a clock that has none, gets the key its chords point to (`clocks.keyFromChords`) before the parts are written.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    fromChart: (params: ProjectFromChartParams): Promise<ProjectFromChartResult> => this.caller.call("project.fromChart", params ?? {}),
    /**
     * A chord chart to start a song from, in a style and a key.
     * For the blank page: a chart with a progression the style is known for, ready to hand to `project.fromChart` (with the same `style`, and `band: true` on a new project) or `clocks.writeChart`. The first line gives the key, a tempo that suits the style and the meter (4/4, 3/4 for `waltz`, 6/8 for `sixeight`, 12/8 for `twelveeight`, 5/4 for `fivefour`, 7/8 for `seveneight`); then come Intro (four bars), Verse, Chorus, Verse, Chorus (eight bars each) and a two-bar Outro on the home chord. With `bridge` an eight-bar Bridge (vi IV ii V, or VI VII iv V in a minor key) and a third Chorus come before the Outro, as the app's Sketch a song from scratch has it; the twelve-bar blues styles have no bridge. `rock` is I V vi IV with a chorus on IV I V V, `ballad` I vi IV V, `reggae` I IV I V, `bossa` and `swing` turn through seventh chords (I vi7 ii7 V7), `motown` is I vi IV V, `shuffle` is a twelve-bar blues on seventh chords (so its verses and choruses are twelve bars), and `disco`, `house`, `hiphop`, `funk`, `reggaeton` and `trap` are in a minor key. `waltz` is I vi IV V in 3/4. `sixeight` is I iii IV V in 6/8. `twelveeight` is a slow twelve-bar blues in 12/8. `fivefour` is a minor vamp in 5/4 (i v7 i v7). `seveneight` is I IV V IV in 7/8. Each style has three progressions: `variation` 0 (the default) is the one named here, 1 and 2 are others in the same key, tempo and meter, and a number past the last starts over. Nothing in the project changes: the call only returns text, to use as it is or to edit first. The app has this on the timeline's menu of a project without clips as Sketch a song from scratch, which writes the chart in the key the clock has (or the style's own) and sketches the song from it; asking for the same feel again (after an undo) brings the style's next progression.
     * Errors: InvalidValue.
     */
    stockChart: (params?: ProjectStockChartParams): Promise<ProjectStockChartResult> => this.caller.call("project.stockChart", params ?? {}),
    /**
     * The song styles, with what each one plays.
     * Lists the styles that `project.fromChart`, `clips.partsFromChords`, `project.restyle`, `project.stockChart` and `markers.addBridge` take, in the order of the app's menus. Each row names the stock drum beat the style plays (`beat`), the part the chord player gets (`chords`) and the bass (`bass`), whether its eighths swing, how many beats its bar has (`beats`: 3 only fits a clock in 3/4, 5 only 5/4, 6 only 6/8, 7 only 7/8, 12 only 12/8, and 4 fits any other bar), and what the style's stock chart starts with: the tempo (`bpm`), the meter and whether it is in a minor key, with the number of progressions `project.stockChart` has for it (`charts`). Nothing in the project is read or changed.
     * Errors: InvalidValue.
     */
    styles: (): Promise<ProjectStylesResult> => this.caller.call("project.styles", {}),
    /**
     * Play a song that already exists in another style: the beat, the chords and the bass are written again where they stand.
     * A song sketched as a rock song can be heard as a swing tune or a bossa nova without starting over. On the clock's tracks, every drum clip named for a stock beat a style uses (Backbeat, Half-time, Disco, One drop, Bossa nova, Ride swing, Four on the floor, Boom bap, Shuffle, Motown, Funk, Dembow, Trap and the beats of the styles in three, 6/8 and 12/8) gets the new style's beat, every clip named Chords gets the style's chord part and every clip named Bass line its bass, each from the chords under it and in its own place, so the sections, the rests and the clips' lengths stay as they are. A drum clip that was thinned to its kick and snare, or had its hats moved to the ride, is thinned or moved the same way again. Everything else is left: the tune, a strum, an arpeggio, fills, crashes, and pitched clips that are looped, linked or written as a pattern. Notes changed by hand in a clip named Chords or Bass line are replaced, and so are their dynamics (`markers.dynamicsByName` puts those back). Going to `swing` or `shuffle` gives the clock's pitched MIDI tracks that play straight swung eighths, a third of the way; leaving them for a straight style straightens the tracks swung that way (those tracks then send `track.changed` as well). With `tempo` the clock also takes the tempo the style's stock chart has (72 for a ballad, 140 for a trap beat; `project.styles` lists them), when the clock keeps one tempo of its own: a clock with tempo changes, a link or an outside sync keeps its tempo. The result then has `bpm`, the clock's tempo after the call, and `clocks.changed` is sent when it moved. One undo step ("Song style"), the tempo with it. `was` is the style the drums played before (null when no drum clip was named for a style's beat). Refused when the clock has no chords, when the style's meter is not the song's (`waltz` is for 3/4, `sixeight` for 6/8, `twelveeight` for 12/8, `fivefour` for 5/4, `seveneight` for 7/8, the rest for any other meter), when the song already plays in that style, or when it has nothing a style decides. The app has this on the timeline's menu as Play the song as.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    restyle: (params: ProjectRestyleParams): Promise<ProjectRestyleResult> => this.caller.call("project.restyle", params ?? {}),
    /**
     * Start a new project: empty, or from a template.
     * With no template: one clock, one audio track, one MIDI track. With `template`, a copy of that template (see project.templates); the new project is unsaved, so the template itself is never changed. Unsaved changes in the current project are lost.
     * Errors: NotFound, Failed, ShowLocked.
     */
    new: (params?: ProjectNewParams): Promise<ProjectNewResult> => this.caller.call("project.new", params ?? {}),
    /**
     * List the project templates.
     * The built-in templates first, then the person's own by name. A person's template with a built-in's id stands in for it.
     */
    templates: (): Promise<ProjectTemplatesResult> => this.caller.call("project.templates", {}),
    /**
     * Save the open project as a template.
     * Writes a copy of the project, audio included, into the templates folder (~/.signalbox/templates). The open project stays the project it was: its folder and its unsaved state do not change. Only from programs on this computer.
     * Errors: Failed, LocalOnly.
     */
    saveTemplate: (params: ProjectSaveTemplateParams): Promise<ProjectSaveTemplateResult> => this.caller.call("project.saveTemplate", params ?? {}),
    /**
     * Save the project to a folder on this computer.
     * Only from programs on this computer.
     * Errors: Failed, LocalOnly.
     */
    save: (params: ProjectSaveParams): Promise<ProjectSaveResult> => this.caller.call("project.save", params ?? {}),
    /**
     * Open a project folder, a project.json or a scene file from this computer.
     * Only from programs on this computer. Unsaved changes in the current project are lost.
     * Errors: Failed, LocalOnly.
     */
    open: (params: ProjectOpenParams): Promise<ProjectOpenResult> => this.caller.call("project.open", params ?? {}),
    /**
     * Read the next project ahead of time, while this one keeps playing, so project.open of the same path starts at once.
     * Reads the project file, its audio clips and its Faust modules and plugins (in the background; show.get says when they are ready). Only one project is preloaded at a time: preloading another replaces it, and opening a different project drops it. If the file changes before it opens, it is read again. Only from programs on this computer.
     * Errors: Failed, LocalOnly.
     */
    preload: (params: ProjectPreloadParams): Promise<ProjectPreloadResult> => this.caller.call("project.preload", params ?? {}),
  };
  readonly theme = {
    /**
     * List the themes there are and which one is in use.
     * Built-in themes first, then the user's themes folder (~/.signalbox/themes), then themes that extensions ship.
     */
    list: (): Promise<ThemeListResult> => this.caller.call("theme.list", {}),
    /**
     * Get a theme with every token filled in (the one in use when no id is given).
     * Errors: NotFound, InvalidValue.
     */
    get: (params?: ThemeGetParams): Promise<ThemeGetResult> => this.caller.call("theme.get", params ?? {}),
    /**
     * Switch to a theme. The app redraws at once and remembers the choice.
     * Errors: NotFound, InvalidValue.
     */
    set: (params: ThemeSetParams): Promise<ThemeSetResult> => this.caller.call("theme.set", params ?? {}),
    /**
     * Save a theme to the user's themes folder, replacing one with the same id.
     * The theme lists only the tokens it changes; the rest come from its base. Built-in and extension themes cannot be replaced: save under another id.
     * Errors: InvalidValue, Unavailable.
     */
    save: (params: ThemeSaveParams): Promise<ThemeSaveResult> => this.caller.call("theme.save", params ?? {}),
    /**
     * Remove a theme from the user's themes folder.
     * Errors: NotFound, InvalidValue.
     */
    remove: (params: ThemeRemoveParams): Promise<ThemeRemoveResult> => this.caller.call("theme.remove", params ?? {}),
    /**
     * List every token a theme can set, with its default and what it colours or sizes.
     */
    tokens: (): Promise<ThemeTokensResult> => this.caller.call("theme.tokens", {}),
    /**
     * Check a theme without saving it.
     */
    check: (params: ThemeCheckParams): Promise<ThemeCheckResult> => this.caller.call("theme.check", params ?? {}),
  };
  readonly layout = {
    /**
     * List the window layouts there are and which one is in use.
     * Built-in layouts first, then the user's layouts folder (~/.signalbox/layouts), then layouts that extensions ship. modified is true when the layout in use has been changed since it was picked.
     */
    list: (): Promise<LayoutListResult> => this.caller.call("layout.list", {}),
    /**
     * Get a layout with every region and track setting filled in (the one in use, with its changes, when no id is given).
     * Errors: NotFound, InvalidValue.
     */
    get: (params?: LayoutGetParams): Promise<LayoutGetResult> => this.caller.call("layout.get", params ?? {}),
    /**
     * Switch to a layout. The window rearranges at once and remembers it.
     * Layouts don't change the project, so this works in show-safe mode too.
     * Errors: NotFound, InvalidValue.
     */
    set: (params: LayoutSetParams): Promise<LayoutSetResult> => this.caller.call("layout.set", params ?? {}),
    /**
     * Save a layout to the user's layouts folder, replacing one with the same id.
     * Regions and track settings a layout leaves out get their defaults. Built-in and extension layouts cannot be replaced: save under another id.
     * Errors: InvalidValue, Unavailable.
     */
    save: (params: LayoutSaveParams): Promise<LayoutSaveResult> => this.caller.call("layout.save", params ?? {}),
    /**
     * Remove a layout from the user's layouts folder.
     * Errors: NotFound, InvalidValue.
     */
    remove: (params: LayoutRemoveParams): Promise<LayoutRemoveResult> => this.caller.call("layout.remove", params ?? {}),
    /**
     * Check a layout without saving it.
     */
    check: (params: LayoutCheckParams): Promise<LayoutCheckResult> => this.caller.call("layout.check", params ?? {}),
  };
  readonly extensions = {
    /**
     * List installed extensions and whether each is running.
     */
    list: (): Promise<ExtensionsListResult> => this.caller.call("extensions.list", {}),
    /**
     * Install an extension from a folder on this computer and start it.
     * Signalbox keeps a reference to the folder (it does not copy it), checks the manifest, starts the extension in its own process with a token limited to the permissions the manifest asks for, and restarts it if it exits. Installing an id that is already installed replaces it. Only from programs on this computer.
     * Errors: InvalidExtension, LocalOnly, ShowLocked.
     */
    install: (params: ExtensionsInstallParams): Promise<ExtensionsInstallResult> => this.caller.call("extensions.install", params ?? {}),
    /**
     * Stop and forget an extension. Its folder is left alone.
     * Errors: NotFound, ShowLocked.
     */
    uninstall: (params: ExtensionsUninstallParams): Promise<ExtensionsUninstallResult> => this.caller.call("extensions.uninstall", params ?? {}),
    /**
     * Start or stop an extension, and remember the choice.
     * Errors: NotFound, ShowLocked.
     */
    setEnabled: (params: ExtensionsSetEnabledParams): Promise<ExtensionsSetEnabledResult> => this.caller.call("extensions.setEnabled", params ?? {}),
    /**
     * Restart an extension's process, picking up changed files.
     * Extensions are also restarted on their own when a file in their folder changes (hot reload), and when they exit unexpectedly (with a growing delay if they keep crashing).
     * Errors: NotFound.
     */
    restart: (params: ExtensionsRestartParams): Promise<ExtensionsRestartResult> => this.caller.call("extensions.restart", params ?? {}),
    /**
     * Allow the permissions an extension has asked for since it was installed.
     * Installing an extension allows what its manifest asks for at that moment. When a later version of the manifest asks for more, the extra permissions wait in Extension.pendingPermissions and the extension keeps running with what it had; calls that need a waiting permission fail with 1009. This allows them (all that wait, or only the ones listed) and restarts the extension. A permission the manifest stops asking for is forgotten, so asking again later waits again. It is a person's decision: a call from an extension is refused with 1009, whatever permissions it has. Only from this computer.
     * Errors: NotFound, InvalidValue, Forbidden, LocalOnly.
     */
    grant: (params: ExtensionsGrantParams): Promise<ExtensionsGrantResult> => this.caller.call("extensions.grant", params ?? {}),
    /**
     * Read the last lines an extension printed, and Signalbox's notes about it.
     * Signalbox keeps the last 500 lines for each installed extension (stdout, stderr and host notes such as started, reloaded or exited), oldest first, so you can see why an extension failed without having been subscribed to extensions.log at the time. The lines are kept in memory only and start empty when Signalbox starts.
     * Errors: NotFound.
     */
    logs: (params: ExtensionsLogsParams): Promise<ExtensionsLogsResult> => this.caller.call("extensions.logs", params ?? {}),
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
  readonly sync = {
    /**
     * Which clocks send MIDI clock, follow MIDI clock and follow Ableton Link, and whether MIDI timecode is sent.
     */
    get: (): Promise<SyncGetResult> => this.caller.call("sync.get", {}),
    /**
     * Choose which clocks send MIDI clock, follow MIDI clock and follow Ableton Link, and set MIDI timecode out. Leave a field out to keep it.
     * Errors: NotFound, InvalidValue.
     */
    set: (params?: SyncSetParams): Promise<SyncSetResult> => this.caller.call("sync.set", params ?? {}),
  };
  readonly ports = {
    /**
     * Register an output port: this connection then receives a ports.frame event for it about rateHz times a second, ahead of time.
     * For drivers such as DMX lighting. The port goes away when this connection closes. Registering an id again from the same connection updates it.
     * Errors: InvalidValue.
     */
    register: (params: PortsRegisterParams): Promise<PortsRegisterResult> => this.caller.call("ports.register", params ?? {}),
    /**
     * Remove an output port this connection registered.
     * Errors: NotFound.
     */
    unregister: (params: PortsUnregisterParams): Promise<PortsUnregisterResult> => this.caller.call("ports.unregister", params ?? {}),
    /**
     * List the output ports registered now.
     */
    list: (): Promise<PortsListResult> => this.caller.call("ports.list", {}),
  };
  readonly signals = {
    /**
     * Offer a kind of signal track (its lanes, port and mixer controls) that people can add from the app or tracks.add.
     * Goes away when this connection closes; tracks already made from it stay.
     * Errors: InvalidValue.
     */
    registerType: (params: SignalsRegisterTypeParams): Promise<SignalsRegisterTypeResult> => this.caller.call("signals.registerType", params ?? {}),
    /**
     * List the signal track types offered now.
     */
    listTypes: (): Promise<SignalsListTypesResult> => this.caller.call("signals.listTypes", {}),
    /**
     * A signal track's lanes, loop and port.
     * Errors: NotFound.
     */
    get: (params: SignalsGetParams): Promise<SignalsGetResult> => this.caller.call("signals.get", params ?? {}),
    /**
     * Change a signal track's port, loop or lanes (all lanes at once). Leave a field out to keep it. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    set: (params: SignalsSetParams): Promise<SignalsSetResult> => this.caller.call("signals.set", params ?? {}),
    /**
     * Add or replace one lane of a signal track (matched by id). One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setLane: (params: SignalsSetLaneParams): Promise<SignalsSetLaneResult> => this.caller.call("signals.setLane", params ?? {}),
  };
  readonly show = {
    /**
     * Performance mode: whether show-safe is on, and the preloaded next project.
     */
    get: (): Promise<ShowGetResult> => this.caller.call("show.get", {}),
    /**
     * Turn show-safe mode on or off.
     * While it is on, methods that change the project's structure (adding or removing tracks, clips, buses and slots, changing meters and links, installing extensions, starting an export) are refused with error 1010, from the API and in the app. Playing, stopping, tempo, mixing, muting and opening projects still work. It is not saved in the project.
     */
    set: (params: ShowSetParams): Promise<ShowSetResult> => this.caller.call("show.set", params ?? {}),
  };
  readonly bus = {
    /**
     * Send a message to every client listening for bus.message: a way for an extension's panel and its process (or two extensions) to talk.
     * Messages are not stored: only connections subscribed at the time get them, the sender included. Keep them small (64 KB at most).
     */
    post: (params: BusPostParams): Promise<BusPostResult> => this.caller.call("bus.post", params ?? {}),
  };
  readonly markers = {
    /**
     * List the markers, in time order.
     */
    list: (): Promise<MarkersListResult> => this.caller.call("markers.list", {}),
    /**
     * Add a marker at a time on the timeline.
     * Undoable. Without a name it gets the next free letter (A, B, ...). A marker is also a cue: it joins the cue list, after the cue of the marker before it in time.
     * Errors: ShowLocked.
     */
    add: (params: MarkersAddParams): Promise<MarkersAddResult> => this.caller.call("markers.add", params ?? {}),
    /**
     * Lay a song's form out as markers, written as text.
     * Takes the sections of a song with their lengths in bars, such as `Intro 4 | Verse 8 | Chorus 8 | Verse 8 | Chorus 8 | Outro 4`, and puts a marker at the start of each, counted in bars of the clock from the bar line at or after `at`, plus one named End where the last section ends. Sections are separated by `|`, commas or line breaks; a section with no number gets eight bars; `Verse x8` and `Verse: 8 bars` read the same as `Verse 8`. Sections of the same name share a colour. Markers that were inside the stretch go. The sections can then be selected, duplicated, moved and deleted by their markers (`markers.duplicateSection` and the others). One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    writeForm: (params: MarkersWriteFormParams): Promise<MarkersWriteFormResult> => this.caller.call("markers.writeForm", params ?? {}),
    /**
     * Mark the sections of a song arranged without markers, from where the playing tracks change.
     * For a song that was built by arranging clips and never given markers. Bar by bar of the clock, the tracks with a clip that is not muted are taken, and a marker goes on each bar line where that set of tracks differs from the bar before: where the drums come in, where the lead drops out. Stretches with the same tracks playing get the same letter and colour (A, B, A, C), so a returning verse shows as one; a stretch where nothing plays gets no marker. The letters are names to replace (`markers.update`, or `markers.writeForm` with `replace`), and from there every section tool works. One undo step. Refused when the song already has markers, when it holds no clips, or when the same tracks play from start to end.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    fromClips: (params?: MarkersFromClipsParams): Promise<MarkersFromClipsResult> => this.caller.call("markers.fromClips", params ?? {}),
    /**
     * Name sections that only have letters, from how many tracks play in each.
     * The step after `markers.fromClips`, or for markers dropped in without names: a section whose name is a single letter, `Section 3` or `Marker 2` gets a name from how full it is on the clock. The sections with the most tracks playing become `Chorus`, thinner ones `Verse`, a thinner first section `Intro`, a thinner last one `Outro`, and a section in the middle with half the tracks or fewer, after a chorus, `Breakdown`. A marker with a name somebody chose keeps it, and markers of one name share a colour. It is a first guess to correct with `markers.update`; the names then steer `markers.arrangeByName`, `markers.fillSections` and the chord chart. One undo step. Refused when there are fewer than two sections, when every section already has a name, or when as many tracks play in every section.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    nameByParts: (params?: MarkersNameByPartsParams): Promise<MarkersNameByPartsResult> => this.caller.call("markers.nameByParts", params ?? {}),
    /**
     * Read the song's sections back as text.
     * The markers as a form, `Intro 4 | Verse 8 | Chorus 8`: each marker's name and how many bars of the clock lie between it and the next marker (to the nearest bar, one at least). A last marker named `End` closes the form and is not a section; without one, the last section runs to the end of the last clip, and has no number when nothing follows its marker. Change the text and hand it to `markers.writeForm` with `at` to lay the song out again. Changes nothing. `text` is empty when the project has no markers.
     * Errors: NotFound, InvalidValue.
     */
    form: (params?: MarkersFormParams): Promise<MarkersFormResult> => this.caller.call("markers.form", params ?? {}),
    /**
     * Read the song as sections: where each is, its chords and which tracks play in it.
     * The whole arrangement in one read, for an agent (or a script) to take in before changing anything. Each marker starts a section that runs to the next marker, to its own end marker, or to the end of the last clip; what lies before the first marker is a section without a marker, and a song without markers is one section. Every section has its place in seconds, its first bar (counted from 1) and its length in bars of the clock, the chords sounding in it written bar by bar (`Am F | C G`, at most 64 bars; a bar without a new chord repeats the one still sounding; empty without chords) and the ids of the tracks that sound in it: those with a clip there that is not muted. `text` says the same in one line a section. Changes nothing. `style` names the feel the song is played in when its drums play one of the styles' stock beats, so a part added later (`markers.addBridge`, `clips.partsFromChords` with the same `style`) can match.
     * Errors: NotFound, InvalidValue.
     */
    outline: (params?: MarkersOutlineParams): Promise<MarkersOutlineResult> => this.caller.call("markers.outline", params ?? {}),
    /**
     * Rename, move or recolour a marker.
     * Undoable. Only the fields given change. Moving a marker moves its end marker with it, unless end is given too.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    update: (params: MarkersUpdateParams): Promise<MarkersUpdateResult> => this.caller.call("markers.update", params ?? {}),
    /**
     * Remove a marker.
     * Undoable.
     * Errors: NotFound, ShowLocked.
     */
    remove: (params: MarkersRemoveParams): Promise<MarkersRemoveResult> => this.caller.call("markers.remove", params ?? {}),
    /**
     * Play a section twice: the stretch from a marker to the next one.
     * A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The section is repeated right after itself on every track, as `project.duplicateTime` does over that stretch (see it for what moves), and the copy gets a marker of its own with the section's name and colour. One undo step. Refused when nothing comes after the marker.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    duplicateSection: (params: MarkersDuplicateSectionParams): Promise<MarkersDuplicateSectionResult> => this.caller.call("markers.duplicateSection", params ?? {}),
    /**
     * Copy a section's clips over every other section of the same name.
     * A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. Every other section whose marker has the same name is cleared and gets copies of this section's clips, each as far into its section as the original is into this one: write the verse once, then fill every Verse with it. A section shorter than this one gets as much as fits, the last clip cut at its end; a longer one is left empty after the copies. Clips that cross this section's edges are cut there first. Markers, chords, tempo and meter stay as they are, and automation is copied with the clips when automation follows clips. One undo step. Refused when the marker has no name or no other section carries it.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    fillSections: (params: MarkersFillSectionsParams): Promise<MarkersFillSectionsResult> => this.caller.call("markers.fillSections", params ?? {}),
    /**
     * Move one section up or down by semitones: its notes and its chords.
     * A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The notes of the MIDI clips in it move by `semitones` on every MIDI track without a drum machine, and so do the chords over it on every clock: the last chorus a tone higher in one call. Clips that cross the section's edges are cut there, a linked clip in the section becomes its own, and the chord lane gets a chord at each edge where one is needed so the chords outside read as before. Keys and key changes stay unless `key` is true; audio clips are not changed. One undo step. Refused when the marker starts no section. With `toEnd` the move does not stop at the section's end: every clip, chord and (with `key`) key change from the marker to the end of the song moves, and nothing is put back afterwards. That is the lift into a last chorus that stays up; in the app it is From here to the end on the same menu. With `tracks` only those tracks' notes move and the chords and keys stay where they are, whatever `key` says: one part an octave higher for the last chorus. A track with a drum machine is refused there.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    transposeSection: (params: MarkersTransposeSectionParams): Promise<MarkersTransposeSectionResult> => this.caller.call("markers.transposeSection", params ?? {}),
    /**
     * Fade the song out, or in, over a section.
     * A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The fade is written as volume automation on everything that reaches the mix outputs directly: the groups sent there and any track sent straight there. `out` falls from the level at the section's start to silence at its end; `in` rises from silence to the level at its end. The ramp falls fast and eases, which sounds even. Volume automation outside the section reads as before, except that a fade out of the last section stays silent after it, so reverb tails do not come back. The points are ordinary automation: edit them in the lanes or with mixer.setAutomation. One undo step. Refused when the marker starts no section.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    fadeSection: (params: MarkersFadeSectionParams): Promise<MarkersFadeSectionResult> => this.caller.call("markers.fadeSection", params ?? {}),
    /**
     * End the song the way records do: the last section once more, fading out.
     * Finds the last section that holds clips, plays it once more straight after itself (as `markers.duplicateSection` does, with a marker of the same name) and fades the repeat out on every strip that reaches the mix outputs (as `markers.fadeSection` does). One undo step. It returns the repeat's marker and how many strips got the fade. In the app it is End the song on a repeat that fades out on the timeline's menu. Refused when the song has no markers, when no section holds clips, or when nothing reaches the outputs.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    fadeOutEnding: (): Promise<MarkersFadeOutEndingResult> => this.caller.call("markers.fadeOutEnding", {}),
    /**
     * Play the last chorus once more, a step higher.
     * The oldest trick for a last chorus: play it again and take the song up. The section at `id` (left out: the last section whose name starts with Chorus, Refrain or Hook and that holds clips) is played once more right after itself, as `markers.duplicateSection` does, and everything from the repeat to the end of the song moves up by `semitones`: the notes on every pitched track, the chords, and the key where a clock has one, as `markers.transposeSection` does with `key` and `toEnd`. What follows the chorus, an outro for instance, moves later and stays in the new key. Drum tracks and audio clips are repeated but not transposed. One undo step. The app has this on the timeline's menu as Repeat the last chorus. Refused when no section is named for a chorus and no `id` is given, when the marker starts no section, or when the section holds no clips.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    repeatLifted: (params?: MarkersRepeatLiftedParams): Promise<MarkersRepeatLiftedResult> => this.caller.call("markers.repeatLifted", params ?? {}),
    /**
     * Add an intro made of the song's opening bars.
     * A song that starts at full strength gets a way in: its first `bars` (of the first clock) are played once more before it under a new marker named Intro, and in that copy the drum tracks and the lowest pitched part rest (their clips there are muted, as `markers.muteTrack` does), so the band comes in where the song used to start. Chords, key changes, automation and everything after move later with the song. The marker the song started with moves to where it now starts; a song without one gets a marker named Section there. Nothing is muted when that would leave the intro silent. One undo step. Refused when nothing plays in those bars or the song already starts with a section named Intro.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    addIntro: (params?: MarkersAddIntroParams): Promise<MarkersAddIntroResult> => this.caller.call("markers.addIntro", params ?? {}),
    /**
     * Add a bridge before the last chorus: new bars, chords of the key and a part on every track.
     * A song of verses and choruses wants to go somewhere else once before the end. This opens an empty section of `bars` bars named Bridge before the marker `before` (left out: the last marker whose name starts with Chorus, Refrain or Hook), as `markers.insertSection` does, so everything from there on moves later. It then writes four chords of the key over it on the first clock, each for a quarter of the bridge, that leave home and end on the chord that leads back: `vi | IV | ii | V` in a major key, `VI | VII | iv | V` in a minor one (`chords` returns them as written, to read or to change with `clocks.writeChords`). Last, every track gets a part from those chords, as `clips.partsFromChords` does, in the song's own style or the `style` asked for; `clips` lists them and is empty when no track could take one. One undo step. `markers.arrangeByName` afterwards lets the drums and the lead sit out of it, and `markers.dynamicsByName` brings it down. The app has this on the timeline's menu as Add a bridge before the last chorus. Refused when no section is named for a chorus and no `before` is given, when the first clock has no key at the marker, or when the key's scale has no such chords.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    addBridge: (params?: MarkersAddBridgeParams): Promise<MarkersAddBridgeResult> => this.caller.call("markers.addBridge", params ?? {}),
    /**
     * Add a pre-chorus before every chorus: new bars, chords that climb to the chorus and a part on every track.
     * A verse that runs straight into its chorus gives the chorus nothing to arrive from. This opens an empty section of `bars` bars named Pre-chorus before every marker whose name starts with Chorus, Refrain or Hook, as `markers.insertSection` does, so everything from each one on moves later. A chorus at the very start of the song, one that follows another chorus, and one that already has a section whose name starts with Pre before it are left alone. Each pre-chorus gets chords of the key on the first clock that climb to the chord leading into the chorus, one a bar: `ii | IV | V | V` in a major key and `iv | VI | VII | V` in a minor one, or `IV | V` and `VI | V` for two bars (`chords` returns them as written). Then every track gets a part from those chords, as `clips.partsFromChords` does, in the song's own style or the `style` asked for; `clips` lists them in song order. One undo step. `markers.buildInto` on a chorus afterwards makes the last bar swell. The app has this on the timeline's menu as Add a pre-chorus before each chorus. Refused when no section is named for a chorus, when none of them can take a pre-chorus, when the first clock has no key there, or when the key's scale has no such chords.
     * Errors: InvalidValue, ShowLocked.
     */
    addPreChorus: (params?: MarkersAddPreChorusParams): Promise<MarkersAddPreChorusResult> => this.caller.call("markers.addPreChorus", params ?? {}),
    /**
     * Add a solo before the last chorus: a verse's worth of bars over the verse's chords, with another tune on the lead.
     * An instrumental turn before the song's last chorus. This opens an empty section named Solo before the marker `before` (left out: the last marker whose name starts with Chorus, Refrain or Hook), as long as the first section whose name starts with Verse, as `markers.insertSection` does, so everything from there on moves later. It writes that verse's chords over it bar for bar (`chords` returns them by name), and every track gets a part from those chords, as `clips.partsFromChords` does, in the song's own style or the `style` asked for. The track that would play the verse's tune again gets another tune instead (the `melody` part's `variation` 5), in a clip named Solo, so the solo is new over harmony the listener already knows. `clips` lists what was written. One undo step. The app has this on the timeline's menu as Add a solo before the last chorus. Refused when no section is named for a verse, when none is named for a chorus and no `before` is given, or when the first verse has no chord at the start of one of its bars.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    addSolo: (params?: MarkersAddSoloParams): Promise<MarkersAddSoloResult> => this.caller.call("markers.addSolo", params ?? {}),
    /**
     * A track plays a solo in one section.
     * What the track plays in the section is cut out at the section's edges and replaced by a tune over the section's chords, busier than the melody sketch's and in eighth notes, in a clip named Solo; everything outside the section stays as it is. With no `track` the one whose name says it carries the tune (lead, melody, solo, flute, vocal, voice) is taken, else the track that sits highest in the section. `variation` picks among eight tunes, so another call with another number gives another solo. `markers.addSolo` opens a new section for one instead, and `project.fromChart` does this for every section a chart calls Solo. Another track that was carrying a tune in the section (a clip named Melody or Solo) rests there, its clips muted as `markers.muteTrack` does; `rests` lists those tracks. One undo step. Refused when the marker starts no section, when no track that plays notes is there to take it, when the track has a clip in the section that is not MIDI, or when no chord sounds in the section.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    solo: (params: MarkersSoloParams): Promise<MarkersSoloResult> => this.caller.call("markers.solo", params ?? {}),
    /**
     * Silence one track over a section, or bring it back: drop the drums in the intro.
     * A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The track's clips that cross the section's edges are cut there, and its clips inside the section are muted (or, with `muted: false`, unmuted). The rest of the track plays as before, and nothing is removed, so the part can come back. One undo step; none when the clips were already so. Refused when the marker starts no section.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    muteTrack: (params: MarkersMuteTrackParams): Promise<MarkersMuteTrackResult> => this.caller.call("markers.muteTrack", params ?? {}),
    /**
     * Thin a section to its drums, its drums and bass, or everything but the drums, in one step.
     * A breakdown, a drum intro or a verse without the kit, set up with one call instead of one `markers.muteTrack` a track. `keep` says which parts go on playing in the section: `drums` (trigger tracks and tracks with a Drum Machine), `rhythm` (the drums and the bass, which is the MIDI track with the lowest notes there, as `markers.sketchSong` tells it), `noDrums` (every part but the drums) or `all` (every track plays again). The other tracks' clips are cut at the section's edges and the pieces inside are muted; clips of the kept tracks that were muted there come back. Nothing is removed. One undo step; none when the section is already so. Refused when the marker starts no section, when `drums` or `rhythm` is asked and no drum track plays there, or when nothing would be left playing.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    breakDown: (params: MarkersBreakDownParams): Promise<MarkersBreakDownResult> => this.caller.call("markers.breakDown", params ?? {}),
    /**
     * Bring a section's tracks in one by one, or take them out one by one.
     * An intro or an outro in one call. The tracks playing in the section are put in order: the drums, then the bass (the MIDI track with the lowest notes there), then the rest from the top. The section's bars of the first clock are shared out evenly, a whole number of bars a step. With `in` the first track plays from the start and each next one is silent until its step; with `out` the last in that order leaves first and the first plays to the end. Clips are cut at those bar lines and the pieces are muted, as `markers.muteTrack` does; nothing is removed, so `markers.breakDown` with `all` brings every part back. One undo step. Refused when the marker starts no section, when fewer than two tracks play in it or when it is shorter than two bars.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    stagger: (params: MarkersStaggerParams): Promise<MarkersStaggerResult> => this.caller.call("markers.stagger", params ?? {}),
    /**
     * Put a section's drums in half time or double time, thin them to the kick and snare, or move the hats to the ride.
     * A half-time chorus or a double-time last verse without rewriting the beat. On each drum track (trigger tracks and tracks with a Drum Machine) the clips are cut at the section's edges, and what they play inside it is changed: `half` spreads it over twice the time, so the first half of each clip fills the clip and the backbeat lands half as often; `double` plays it twice, each time in half the time. A clip written as a pattern keeps its text and gets a cycle twice or half as long; other clips are unlinked and become plain notes. `simple` thins the drums instead: only the kick, rim, snare and clap (notes 35 to 40) and a crash (49, 57) stay, the hats, rides and toms go, and a clip written as a pattern becomes plain notes; a clip that would fall silent or has nothing to lose is left alone, and `clips` is 0 with no undo step when that is all of them. `ride` moves the closed and pedal hi-hats (notes 42 and 44) to the ride cymbal (51) and leaves the rest, which lifts a chorus the way a drummer's right hand does; `clips` is 0 with no undo step when no hi-hat plays there. Both pass over a fill (a clip of a bar or less that runs up to the section's end) and a clip named Crash, so fills and crashes written before stay as they are. The tempo, the other tracks and the drums outside the section stay as they are. One undo step. Refused when the marker starts no section or no drum clip plays in it.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    drumFeel: (params: MarkersDrumFeelParams): Promise<MarkersDrumFeelResult> => this.caller.call("markers.drumFeel", params ?? {}),
    /**
     * Take a section out: the stretch from a marker to the next one, with the marker.
     * A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The stretch is taken out on every track and what came after moves earlier, as `project.deleteTime` does over that stretch (see it for what moves). The section's marker goes with it. One undo step. Refused when nothing comes after the marker.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    removeSection: (params: MarkersRemoveSectionParams): Promise<MarkersRemoveSectionResult> => this.caller.call("markers.removeSection", params ?? {}),
    /**
     * Swap a section with the one after or before it.
     * A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The section changes places with the one after it (`later`) or before it (`earlier`), on every track, with its clips, automation, chords and key changes; what lies outside the two sections stays where it is. Both markers keep their ids; the clips of the section that ends up later are copies with new ids. One undo step. Refused when there is no section on that side.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    moveSection: (params: MarkersMoveSectionParams): Promise<MarkersMoveSectionResult> => this.caller.call("markers.moveSection", params ?? {}),
    /**
     * Make a section twice or half as long.
     * A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. `double` repeats everything in the section straight after it, on every track, with its clips, automation, chords and key changes, and the section's marker stays, so the section is twice as long. `half` takes the second half out; the cut sits on the bar line of the first clock nearest the middle. What comes after the section moves later or earlier. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    resizeSection: (params: MarkersResizeSectionParams): Promise<MarkersResizeSectionResult> => this.caller.call("markers.resizeSection", params ?? {}),
    /**
     * Open an empty section before a marker.
     * Everything from the marker on moves later by `bars` bars of the first clock, on every track, with clips, automation, chords, key changes and the markers after it, and a new marker starts the gap. Use it to make room for a bridge or a longer intro, then fill it. Tempo and meter changes stay where they are, as with `project.insertTime`. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    insertSection: (params: MarkersInsertSectionParams): Promise<MarkersInsertSectionResult> => this.caller.call("markers.insertSection", params ?? {}),
    /**
     * Silence the last beat or bar before a marker, so its section lands harder.
     * A break is the oldest trick for making a chorus hit: everything stops just before it. This clears the last bar (or, with `length` `beat`, the last beat) of the first clock before the marker. With `length` `stop` the last bar keeps its first beat and the rest of it is cleared, so everyone lands on beat one together and then leaves a gap (the undo step is then named "Stop before a section"). `tracks` picks what stops: `all` (the default), `drums` (only trigger tracks and tracks with the Drum Machine, so the band plays on without them) or `others` (everything but the drums, which play the bar alone). Clips are cut at the edges and what lies inside is removed, as `clips.clear` does, so reverb and delay tails still ring into the gap; automation and the marker stay. One undo step. `removed` is how many clips or pieces went: 0 when nothing played there, and then no undo step is taken.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    breakBefore: (params: MarkersBreakBeforeParams): Promise<MarkersBreakBeforeResult> => this.caller.call("markers.breakBefore", params ?? {}),
    /**
     * Write a drum fill into the bar before a marker, or before every marker.
     * The drummer's way of announcing a section: the bar that ends at the marker, on a drum track, is replaced by a one-bar fill written as a pattern clip, so it can be edited as text afterwards (`clips.setPattern`). With no `id` every marker that is not at the start gets one and the fills take turns, so no two sections in a row start alike. A break or a stop is left alone then: where the drums were cut off within the two bars before a marker and none of their clips reaches its last beat (`markers.breakBefore` leaves it so), no fill is written, and `clips` can be empty; name the marker to write one there anyway. `track` is a trigger track or one with the Drum Machine; left out, the first such track is taken. What the track held in that bar is cleared first, as `tracks.clearTime` does; other tracks are untouched. One undo step. The app has this on a marker's menu as Add a drum fill before this section. Refused when there is no drum track, when `track` is not one, or when no marker has a bar before it.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    fillBefore: (params?: MarkersFillBeforeParams): Promise<MarkersFillBeforeResult> => this.caller.call("markers.fillBefore", params ?? {}),
    /**
     * Put a crash cymbal on the first beat of a section, or of every section.
     * The other half of announcing a section: after the fill, the crash. On a drum track the first beat after the marker gets a crash cymbal (note 49), and what the drums already played in that beat stays under it, in a one-beat clip named Crash; the rest of the track is untouched. With no `id` every marker gets one where the drums come in on that beat, so an intro without drums stays quiet, and a section that already starts with a crash is left alone: `clips` is then empty, `track` null and nothing changes. `track` is a trigger track or one with the Drum Machine; left out, the first such track is taken. One undo step. The app has this on a marker's menu as A crash cymbal on. Refused when there is no drum track, when `track` is not one, or when the one section named by `id` already starts with a crash. `markers.fillBefore` writes the fill that leads into it.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    crash: (params?: MarkersCrashParams): Promise<MarkersCrashResult> => this.caller.call("markers.crash", params ?? {}),
    /**
     * Turn the bar before a section to the chord that pulls into it.
     * The harmony's way of setting a section up. The last bar of the first clock before the marker gets the dominant seventh of the chord the section starts on (the chord sounding at the marker, or on a clock without chords the tonic of the key there): G7 before a chorus that starts on C. Chords that were written inside that bar are replaced, the section's first chord is written at the marker when none starts there, and with `fit` (the default) the pitched parts playing in that bar have their notes moved onto the new chord, as `clocks.fitParts` does. One undo step. Refused when the marker is at the start, when the clock has neither chords nor a key, or when the bar already holds that dominant in any colour (G13 or G7b9 before C is left as it is).
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    turnaround: (params: MarkersTurnaroundParams): Promise<MarkersTurnaroundResult> => this.caller.call("markers.turnaround", params ?? {}),
    /**
     * Give one section other chords, and move its parts onto them.
     * Try a different progression under a chorus without touching the rest of the song. `chords` is written bar by bar, separated by `|`, by name (`C G | Am | F`) or by their place in the key at the marker (`I | V | vi | IV`, as `clocks.writeChords` reads them). It is repeated to fill the section's bars on the first clock and cut where the section ends, replacing the chords that were there; the chords before and after stay. With `fit` (the default) the notes the pitched parts play in the section are moved onto the new chords, as `clocks.fitParts` does, so the bass, the chords and the tune follow; drums are left. One undo step ("Section chords"). `chords` in the result is every bar as written. The app has this on a marker's menu as Other chords for this section, with progressions of the key to pick from. Refused when the marker starts no section, the section is shorter than a bar, or the text is not chords (places in a key need a key).
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    setChords: (params: MarkersSetChordsParams): Promise<MarkersSetChordsResult> => this.caller.call("markers.setChords", params ?? {}),
    /**
     * Lead one track into a section: three notes that walk up to its first note there.
     * A pickup is the few notes a player adds before the bar line so a section does not start cold. The track gets three eighth notes in the last beat and a half before the marker, walking up the scale into the first note it plays in the section (the top note when it starts on a chord; the note must start within the section's first bar). The scale is the key at the marker, or on a clock without a key the major or minor scale of the chord sounding there. What the track played in that beat and a half is cut away, and the notes go in a new clip named "Pickup", a little softer than the note they lead to. One undo step. Refused for a track that is not a pitched MIDI track, when the track plays nothing in the section's first bar, when there is no room before the marker, and when the clock has neither a key nor chords.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    pickup: (params: MarkersPickupParams): Promise<MarkersPickupResult> => this.caller.call("markers.pickup", params ?? {}),
    /**
     * Make the bars before a marker grow louder, so its section arrives on a build.
     * The opposite of a break: the music swells into the section. The notes in the last `bars` bars (1 to 4, default 1) of the first clock before the marker get louder as the marker comes closer, from 55 percent of their velocity at the start of the stretch to 110 percent just before the marker. MIDI clips there are cut at the stretch's edges and a linked piece is unlinked, so the same clip elsewhere stays as it was; clips written as a pattern and audio clips are left alone. One undo step. `notes` is how many notes changed: 0 when no notes play there, and then no undo step is taken. Calling it again deepens the build.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    buildInto: (params: MarkersBuildIntoParams): Promise<MarkersBuildIntoResult> => this.caller.call("markers.buildInto", params ?? {}),
    /**
     * Make a whole section play softer or louder.
     * Dynamics by section: a verse that sits under its chorus, a last chorus that lifts. Every note in the section (from the marker to the next one, or to the end of the last clip) has its velocity multiplied by `factor`, kept between 0.02 and 1: 0.8 is a little softer, 0.6 much softer, 1.25 louder. MIDI clips are cut at the section's edges and a linked piece is unlinked, so the same clip in another section stays as it was; clips written as a pattern and audio clips are left alone (for those, use `markers.fadeSection` or a gain lane). One undo step. `notes` is how many notes changed: 0 when no notes play there, and then no undo step is taken. For a swell over a bar or two, see `markers.buildInto`.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    scaleVelocities: (params: MarkersScaleVelocitiesParams): Promise<MarkersScaleVelocitiesResult> => this.caller.call("markers.scaleVelocities", params ?? {}),
    /**
     * Double a section's parts an octave up.
     * A chorus that should sound bigger than the verse before it, without adding a track: every note the chosen parts play in the section gets a copy an octave above, at four fifths of its velocity. A note that already has its octave above at the same moment, or is itself the upper note of such a pair, is left alone, so calling again adds nothing. Clips are cut at the section's edges and unlinked; clips written as a pattern and looped clips stay as they are. One undo step. `notes` is how many were added: 0 when there was nothing to double, and then no undo step is taken. Refused when the marker starts no section or a named track is a drum track or holds no MIDI.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    doubleOctave: (params: MarkersDoubleOctaveParams): Promise<MarkersDoubleOctaveResult> => this.caller.call("markers.doubleOctave", params ?? {}),
    /**
     * Two tracks trade what they play in one section.
     * The keys take the guitar's line for the bridge and the guitar takes the keys' part: both tracks' clips are cut at the section's edges and the pieces inside change tracks, while everything outside the section stays where it is. A track with nothing in the section simply receives the other one's part. `tracks.swapClips` does the same over the whole song. One undo step. `clips` is how many clips changed tracks. Refused when the marker starts no section, when the tracks do not hold MIDI or follow different clocks, when one is a drum track and the other plays notes, or when neither has a clip in the section.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    swapParts: (params: MarkersSwapPartsParams): Promise<MarkersSwapPartsResult> => this.caller.call("markers.swapParts", params ?? {}),
    /**
     * Play a section's chords in another shape.
     * A second verse that should not sound like the first, with the harmony unchanged: the chords the chosen parts play in the section are turned as `clips.turnChords` does. `up` and `down` move each chord one inversion (the lowest note goes up an octave, or the highest comes down), `open` spreads each chord by dropping its second note from the top an octave, `close` brings each back within an octave, and `smooth` moves each chord the least from the one before it. Single notes are not chords and stay, so a bass line or a melody is untouched. Clips are cut at the section's edges and unlinked; clips written as a pattern and looped clips stay as they are. One undo step. `notes` is how many moved: 0 when no chord plays in the section, and then no undo step is taken. Refused when the marker starts no section or a named track is a drum track or holds no MIDI.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    turnChords: (params: MarkersTurnChordsParams): Promise<MarkersTurnChordsResult> => this.caller.call("markers.turnChords", params ?? {}),
    /**
     * Turn one section into the sketch of a whole song.
     * Start from a loop with every part playing, marked as a section. Five copies follow it and the six sections are named Intro, Verse, Chorus, Breakdown, Chorus and Outro, with parts sitting out: no drums and no bass in the intro, no lead in the verse, no drums and no lead in the breakdown, no drums in the outro. A part sits out by having its clips in that section muted, the way `markers.muteTrack` does it, so `markers.muteTrack` brings it back or sends another out. Drums are trigger tracks and tracks with a Drum Machine; the bass is the MIDI track with the lowest notes and the lead the one with the highest, when enough other parts remain. A section is never left silent. That is the form `song`. `long` gives eight sections (Intro, Verse, Chorus, Verse, Chorus, Bridge, Chorus, Outro; the bridge plays without drums or lead) and `dance` seven (Intro, Build, Drop, Break, Build, Drop, Outro), where the bass waits for each drop, the lead joins in the builds and the break has no drums. What came after the section moves later. Refused when fewer than two tracks have clips in the section. One undo step. With `sections` the layout is your own: one copy of the section per name, in order (`["Intro", "Verse", "Pre-chorus", "Chorus", "Solo", "Chorus", "Outro"]`), with parts sitting out by the word each name starts with (Intro, Verse, Breakdown, Bridge, Break, Build, Pre, Outro, Ending, as `markers.arrangeByName` reads them); any other name, such as Chorus or Solo, keeps every part, and sections of one name share a colour. When the clock has a key and the section has chords, a section named Pre-chorus takes chords that climb to the one leading home (ii, IV, V, V in a major key) and a Bridge the bridge's (vi, IV, ii, V), with the parts moved onto them as `markers.setChords` does, and in a section named Solo the lead plays a tune of its own as `markers.solo` writes it; the stock forms follow the same rule. In the app this is A form of your own on the same menu.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    sketchSong: (params: MarkersSketchSongParams): Promise<MarkersSketchSongResult> => this.caller.call("markers.sketchSong", params ?? {}),
    /**
     * Let parts sit out in each section by what the section is called.
     * For a song whose parts all play from start to end (a chart written with `clocks.writeChart` and a part on every track from `clips.partsFromChords`): the sections' names say who sits out where, as `markers.sketchSong` arranges its sections. A section whose marker's name starts with one of these words, in any case, loses parts: Intro has no drums and no bass; Verse has no lead; Breakdown, Bridge and Break have no drums and no lead; Build and Pre (as in Pre-chorus) have no bass; Outro and Ending have no drums. Chorus, Hook, Drop, Refrain and names it does not know keep everything. The parts are told over the whole song: the drum tracks, the pitched MIDI track with the lowest notes (a mean under C3) as the bass, and the one with the highest as the lead, when a third pitched part is left to carry a verse. A part's clips are cut at the section's edges and muted there, as `markers.muteTrack` does, so nothing is removed. Parts are only taken out, never brought back, and a section is never left silent, so calling it again changes nothing. One undo step; none when nothing changes. Refused with 1004 when no marker with a name starts a section or fewer than two tracks play.
     * Errors: InvalidValue, ShowLocked.
     */
    arrangeByName: (): Promise<MarkersArrangeByNameResult> => this.caller.call("markers.arrangeByName", {}),
    /**
     * Set how hard each section plays by what the section is called.
     * A song whose every section is played at one strength sounds flat however it is arranged. This reads the section names (the word each starts with, in any case) and sets the note velocities to match: the choruses are the measure, as is any section whose name says nothing (a Chorus, Refrain, Hook or Drop is never changed), a Pre-chorus or Build plays at 0.9 of them, a Verse at 0.82, a Bridge at 0.78, an Intro, Outro or Ending at 0.75 and a Breakdown or Break at 0.72. Each such section's notes are scaled by one `gain`, so the accents inside it keep their shape, as `markers.scaleVelocities` does for one section. A section already within a few percent of its level is left alone, so calling it again changes nothing: `notes` is then 0 and no undo step is made. Only plain notes move: clips written as a pattern stay as they are, and so do audio clips. One undo step. The app has this on the timeline's menu as Play the sections softer or louder by their names. Refused when no section name has a level below the chorus's, or when no section at full level holds notes to measure against. `markers.arrangeByName` is the companion that lets parts sit out.
     * Errors: InvalidValue, ShowLocked.
     */
    dynamicsByName: (): Promise<MarkersDynamicsByNameResult> => this.caller.call("markers.dynamicsByName", {}),
    /**
     * Set the verses and the last chorus apart by their names.
     * Parts written from a chart play every verse alike and every chorus alike. This uses the section tools in one step, going by the names of the markers: every section named Verse has its drums thinned to the kick and snare (`simpleDrums`, as `markers.drumFeel` with `simple`); a later Verse whose pitched parts play note for note what the first Verse plays has its chords turned an inversion higher (`turnedChords`, as `markers.turnChords`); every section named Chorus, Refrain or Hook has its hi-hats moved to the ride cymbal (`rideCymbal`, as `markers.drumFeel` with `ride`); and when two or more sections are so named, the last of them gets a stop in the bar before it (`stop`, as `markers.breakBefore` with `stop`) and its parts doubled an octave up (`doubled`, as `markers.doubleOctave`). `sections` lists each change made, in order. Calling it again finds nothing left to do: `sections` is then empty and no undo step is taken. One undo step otherwise. Refused when no section is named for a verse or a chorus.
     * Errors: InvalidValue, ShowLocked.
     */
    varyByName: (): Promise<MarkersVaryByNameResult> => this.caller.call("markers.varyByName", {}),
  };
  readonly kinds = {
    /**
     * List the track kinds: bundled ones (audio, midi, signal, trigger), packages from the kinds folder and ones registered by extensions.
     * A kind says what a track holds and how it is edited; it is not the place for a sound (see kinds.register). Turned-off kinds are listed with enabled false.
     */
    list: (): Promise<KindsListResult> => this.caller.call("kinds.list", {}),
    /**
     * One track kind.
     * Errors: NotFound.
     */
    get: (params: KindsGetParams): Promise<KindsGetResult> => this.caller.call("kinds.get", params ?? {}),
    /**
     * Offer a track kind, or replace one with the same id while this connection is open.
     * Only for a new sort of content or a new way to edit it (a motor axis, a lighting fixture, clips with their own editor). A kind that holds what a bundled kind holds and opens the same editor is refused with error 1004 and a message saying what it is instead: a sound that shapes audio is an audio effect, a sound played by notes is an instrument and something that changes notes is a MIDI effect; each is a Faust or WebAssembly module that loads on any track (slots.set, midifx.add). docs/EXTENDING.md has the whole decision guide. Goes away when this connection closes; tracks already made from it stay, with everything they hold. A kind with an id that is taken (even audio or midi) covers it until then. Slot files must be absolute paths and follow slots.set's rules; a kind folder (~/.signalbox/kinds) is the way to ship files with a kind.
     * Errors: InvalidValue, LocalOnly, ShowLocked.
     */
    register: (params: KindsRegisterParams): Promise<KindsRegisterResult> => this.caller.call("kinds.register", params ?? {}),
    /**
     * Take back a track kind this connection registered.
     * Errors: NotFound, ShowLocked.
     */
    unregister: (params: KindsUnregisterParams): Promise<KindsUnregisterResult> => this.caller.call("kinds.unregister", params ?? {}),
    /**
     * Turn a track kind on or off, and remember the choice.
     * A kind that is off is not offered by Add track or tracks.add. Tracks that already use it keep working. Bundled kinds can be turned off too.
     * Errors: NotFound, ShowLocked.
     */
    setEnabled: (params: KindsSetEnabledParams): Promise<KindsSetEnabledResult> => this.caller.call("kinds.setEnabled", params ?? {}),
    /**
     * Read the kinds folder again (~/.signalbox/kinds), after adding, changing or removing a package.
     * Packages that could not be read, and packages that are not a track kind at all (a bundled kind with an effect or instrument loaded), are listed in errors with what to do instead.
     * Errors: LocalOnly.
     */
    reload: (): Promise<KindsReloadResult> => this.caller.call("kinds.reload", {}),
  };
  readonly library = {
    /**
     * List everything installed on this computer: extensions, track kinds, signal track types, sound modules, themes and layouts.
     * One list for Settings > Extensions, with what each item adds, where it came from, whether it is on and what can be done with it. Extensions come first, then the rest; things an extension registered (track types, outputs, themes) appear both under the extension's adds and as items of their own with from set.
     * Errors: LocalOnly.
     */
    list: (params?: LibraryListParams): Promise<LibraryListResult> => this.caller.call("library.list", params ?? {}),
    /**
     * Turn an extension, track kind or sound module on or off, and remember the choice.
     * Extensions start or stop; kinds and modules stop being offered in menus. Tracks and slots that already use them keep working. Things an extension registered go with the extension: turn the extension off instead. Turning an extension on or off, or restarting it, sends extensions.changed instead.
     * Errors: NotFound, InvalidValue, ShowLocked, LocalOnly.
     */
    setEnabled: (params: LibrarySetEnabledParams): Promise<LibrarySetEnabledResult> => this.caller.call("library.setEnabled", params ?? {}),
    /**
     * Read an item's files again: restart an extension, or read the kinds folder again.
     * Without item, reads the user's folders again (track kinds; themes, layouts and modules are read again on every look anyway). Turning an extension on or off, or restarting it, sends extensions.changed instead.
     * Errors: NotFound, InvalidValue, LocalOnly.
     */
    reload: (params?: LibraryReloadParams): Promise<LibraryReloadResult> => this.caller.call("library.reload", params ?? {}),
    /**
     * Remove something installed: forget an extension, or move a theme, layout, kind package or module out of the user's folders.
     * Extensions are stopped and forgotten; their folder stays. Kind packages and module files move to ~/.signalbox/removed (movedTo says where), so they can be put back. Built-in items and things an extension registered can't be removed; turn them or the extension off instead.
     * Errors: NotFound, InvalidValue, ShowLocked, LocalOnly.
     */
    remove: (params: LibraryRemoveParams): Promise<LibraryRemoveResult> => this.caller.call("library.remove", params ?? {}),
  };
  readonly performance = {
    /**
     * Read the CPU load, late audio callbacks and dropouts, overall and per track.
     * Find what is heavy before it clicks: each track's share of the audio callback, the worst moment since the last reset, and how many callbacks ran late. Poll it once or twice a second for a meter, or wait for performance.dropout.
     */
    get: (): Promise<PerformanceGetResult> => this.caller.call("performance.get", {}),
    /**
     * Start the peaks and the late and dropout counts again.
     */
    reset: (): Promise<PerformanceResetResult> => this.caller.call("performance.reset", {}),
  };
  readonly samples = {
    /**
     * List the library folders and how the scan is going.
     * Library folders are the user's sample folders; everything under them is indexed in the background.
     */
    roots: (): Promise<SamplesRootsResult> => this.caller.call("samples.roots", {}),
    /**
     * Add a sample folder to the library and scan it.
     * Scanning runs in the background (samples.changed reports progress). A folder inside one already in the library is refused; a parent of folders in the library takes their place.
     * Errors: InvalidValue, LocalOnly.
     */
    addRoot: (params: SamplesAddRootParams): Promise<SamplesAddRootResult> => this.caller.call("samples.addRoot", params ?? {}),
    /**
     * Take a folder out of the library.
     * Its samples leave the index; tags and favorites are kept and come back if the folder is added again. No files are touched.
     * Errors: NotFound, LocalOnly.
     */
    removeRoot: (params: SamplesRemoveRootParams): Promise<SamplesRemoveRootResult> => this.caller.call("samples.removeRoot", params ?? {}),
    /**
     * Look for new, changed and deleted files in the library folders.
     * Returns at once; only new or changed files are analysed again.
     */
    scan: (params?: SamplesScanParams): Promise<SamplesScanResult> => this.caller.call("samples.scan", params ?? {}),
    /**
     * Folders where sample apps keep their downloads, found on this computer or not.
     * Today this knows where Splice puts sounds (its desktop app and plugin, and its Ableton Live integration). Add one with samples.addRoot: files are indexed where they are, and each pack shows up as a collection.
     */
    sources: (): Promise<SamplesSourcesResult> => this.caller.call("samples.sources", {}),
    /**
     * List samples that are kept somewhere else and not on this computer yet.
     * For extensions that mirror the library to a store (see extensions/library-sync). Each sample is listed and searched like any other, marked away, until samples.fetch brings its file to path. Paths that already have a file, or are in the library from a scan, are left alone. Called by an extension, the samples belong to it; otherwise to provider.
     * Errors: InvalidValue.
     */
    addRemote: (params: SamplesAddRemoteParams): Promise<SamplesAddRemoteResult> => this.caller.call("samples.addRemote", params ?? {}),
    /**
     * Forget away samples.
     * Only samples that are still away, and only the caller's own (an extension's, or provider's). Files that have arrived stay.
     */
    removeRemote: (params?: SamplesRemoveRemoteParams): Promise<SamplesRemoveRemoteResult> => this.caller.call("samples.removeRemote", params ?? {}),
    /**
     * Ask for an away sample's file.
     * Returns at once. Whoever listed the sample hears samples.fetchRequested, downloads the file to its path and calls samples.arrived; samples.changed follows and the sample is no longer away.
     * Errors: NotFound.
     */
    fetch: (params: SamplesFetchParams): Promise<SamplesFetchResult> => this.caller.call("samples.fetch", params ?? {}),
    /**
     * Say that a file is now at its path (or could not be fetched).
     * The file is analysed at once and becomes an ordinary sample; a preview that was waiting for it starts. With error, the sample stays away and shows the reason. Also takes in any new sample file without waiting for a scan.
     * Errors: NotFound, LocalOnly.
     */
    arrived: (params: SamplesArrivedParams): Promise<SamplesArrivedResult> => this.caller.call("samples.arrived", params ?? {}),
    /**
     * Find samples by words, type, tempo, key, tags and more.
     * Every word must appear in the name, folders, category, tags, collections or key; a word starting with - must not. With a tempo range, samples without a tempo are left out.
     * Errors: InvalidValue.
     */
    search: (params?: SamplesSearchParams): Promise<SamplesSearchResult> => this.caller.call("samples.search", params ?? {}),
    /**
     * One sample's details.
     * Errors: NotFound.
     */
    get: (params: SamplesGetParams): Promise<SamplesGetResult> => this.caller.call("samples.get", params ?? {}),
    /**
     * Favorite, tag or file a sample, or correct its tempo, key, type or category.
     * Only the fields given change. tags and collections replace the lists. null puts tempo, key, type or category back to what analysis found. A file outside the library can be tagged from this computer too; it is analysed on the spot.
     * Errors: NotFound, LocalOnly.
     */
    update: (params: SamplesUpdateParams): Promise<SamplesUpdateResult> => this.caller.call("samples.update", params ?? {}),
    /**
     * What the library holds: counts by category, key, tag and collection.
     * Useful for filter menus.
     */
    facets: (): Promise<SamplesFacetsResult> => this.caller.call("samples.facets", {}),
    /**
     * Rename a collection, or remove it (empty name) from every sample.
     */
    renameCollection: (params: SamplesRenameCollectionParams): Promise<SamplesRenameCollectionResult> => this.caller.call("samples.renameCollection", params ?? {}),
    /**
     * Audition a sample on the main outputs, transport running or not.
     * Starting another sample replaces the one playing. With sync, a sample with a tempo is stretched to the project tempo (pitch kept) and, when the transport runs, starts in time with the beat. An away sample is fetched first (fetching is true in the reply) and plays when it arrives.
     * Errors: NotFound, InvalidValue, LocalOnly.
     */
    preview: (params: SamplesPreviewParams): Promise<SamplesPreviewResult> => this.caller.call("samples.preview", params ?? {}),
    /**
     * Stop auditioning.
     */
    stopPreview: (): Promise<SamplesStopPreviewResult> => this.caller.call("samples.stopPreview", {}),
    /**
     * What is being auditioned, and where it is.
     */
    previewState: (): Promise<SamplesPreviewStateResult> => this.caller.call("samples.previewState", {}),
    /**
     * Audio files the open project uses that can't be found, with library files of the same name.
     * Clips whose file is missing play silence until relinked; saving keeps the path they expect.
     */
    missing: (): Promise<SamplesMissingResult> => this.caller.call("samples.missing", {}),
    /**
     * Point every clip that uses a missing (or any) file at another WAV file.
     * Each clip keeps where it starts and which part of the source it plays. Undoable.
     * Errors: InvalidValue, LocalOnly, ShowLocked.
     */
    relink: (params: SamplesRelinkParams): Promise<SamplesRelinkResult> => this.caller.call("samples.relink", params ?? {}),
    /**
     * Relink every missing file that the library has a likely match for.
     * A match is a library file with the same name (the same size wins). Undoable, one step per file. Each relinked track sends track.changed.
     * Errors: ShowLocked.
     */
    relinkFound: (): Promise<SamplesRelinkFoundResult> => this.caller.call("samples.relinkFound", {}),
  };
  readonly racks = {
    /**
     * Read the rack in a slot: its chains, devices, zones and macros.
     * Load a new rack with slots.set kind "rack" (name "audio" or "instrument"), or wrap what a slot holds with racks.group. Its knobs are ordinary parameters of the slot: see mixer.parameters.
     * Errors: NotFound.
     */
    get: (params: RacksGetParams): Promise<RacksGetResult> => this.caller.call("racks.get", params ?? {}),
    /**
     * Change a rack: add or remove chains and devices, set zones, map macros, add modulators.
     * Send the whole rack back with your changes. Devices whose id and source stay the same keep running (with their sound and settings); new ones load now, removed ones stop. Give new chains, devices and modulators new ids (c, d and m followed by a number, see nextId). A macro moves each mapped device parameter from min (macro at 0) to max (macro at 1). One undo step. Modulators move macros by themselves; their settings are parameters (see Rack).
     * Errors: NotFound, InvalidValue, Unavailable, LocalOnly, ShowLocked.
     */
    set: (params: RacksSetParams): Promise<RacksSetResult> => this.caller.call("racks.set", params ?? {}),
    /**
     * Put what a slot holds into a new rack, as its first chain.
     * The device keeps its settings, parameter values, automation and controls (their targets move from param:SLOT:ID to param:SLOT:dN.ID). An instrument slot becomes an instrument rack, an effect an audio rack. One undo step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    group: (params: RacksGroupParams): Promise<RacksGroupResult> => this.caller.call("racks.group", params ?? {}),
    /**
     * List the rack presets that come with Signalbox.
     * Ready-made racks with their macros named and mapped: audio effect racks Space (an echo into a reverb), Glue (a compressor and an EQ for a group or the mix), Crunch (an amp into a bit crusher), Low end (a compressor into a bass enhancer for a bass part), Room (a short reverb for a piano or a guitar) and Wide beside dry (the sound as it is beside a chorused copy), and instrument racks Piano and strings (two layers), Bass under keys (an upright bass below middle C, an electric piano above) and Choir and bells (two layers). Each has its `name`, a `description` of what the macros do, its `type` and the whole `rack`. To load one, make a rack with `slots.set` (kind `rack`, name `audio` or `instrument` to match the `type`) and send the preset's `rack` to `racks.set`; the macros are then the slot's parameters `macro1`, `macro2` and so on (`mixer.parameters`). In the app they are at the top of the rack presets in the slot menus, above the ones saved with Save rack as preset. A preset whose devices are not installed is left out of the list.
     */
    presets: (params?: RacksPresetsParams): Promise<RacksPresetsResult> => this.caller.call("racks.presets", params ?? {}),
  };
  readonly midifx = {
    /**
     * The MIDI effects on a track, in the order notes meet them.
     * MIDI effects sit in front of the instrument and change notes as they pass: clip notes, live playing and the track's pattern alike. What comes out of the last one is what the instrument, the inserts and the track's MIDI output get. Recordings keep what was played in, before the effects.
     * Errors: NotFound, InvalidValue.
     */
    list: (params: MidifxListParams): Promise<MidifxListResult> => this.caller.call("midifx.list", params ?? {}),
    /**
     * Add a MIDI effect to a track: an arpeggiator, a chord, a scale, a Wasm MIDI effect or a plugin's MIDI effect.
     * Built-ins load at once; modules and plugins load in the background (loading is true until they are ready; track.changed says when). Something that is not a MIDI effect stays in its place with an error and passes notes through. Use midifx.catalog for what is installed.
     * Errors: NotFound, InvalidValue, LocalOnly, Unavailable, ShowLocked.
     */
    add: (params: MidifxAddParams): Promise<MidifxAddResult> => this.caller.call("midifx.add", params ?? {}),
    /**
     * Replace the MIDI effect in one place of a track's chain.
     * Keeps its place and bypass; parameter values start again from the new effect's defaults.
     * Errors: NotFound, InvalidValue, LocalOnly, Unavailable, ShowLocked.
     */
    set: (params: MidifxSetParams): Promise<MidifxSetResult> => this.caller.call("midifx.set", params ?? {}),
    /**
     * Take a MIDI effect out of a track's chain.
     * Notes it was playing stop.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    remove: (params: MidifxRemoveParams): Promise<MidifxRemoveResult> => this.caller.call("midifx.remove", params ?? {}),
    /**
     * Move a MIDI effect to another place in the chain.
     * The effects between shift over. Order matters: a scale before an arpeggiator corrects the held notes, after it corrects each step.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    move: (params: MidifxMoveParams): Promise<MidifxMoveResult> => this.caller.call("midifx.move", params ?? {}),
    /**
     * Turn a MIDI effect off (notes pass through) or back on.
     * Safe during a show. Notes it was playing stop when it changes.
     * Errors: NotFound, InvalidValue.
     */
    setBypass: (params: MidifxSetBypassParams): Promise<MidifxSetBypassResult> => this.caller.call("midifx.setBypass", params ?? {}),
    /**
     * Set a parameter of a MIDI effect.
     * The value is clamped to the parameter's range (list parameters round to a whole number) and kept with the project. Safe during a show.
     * Errors: NotFound, InvalidValue.
     */
    setParameter: (params: MidifxSetParameterParams): Promise<MidifxSetParameterResult> => this.caller.call("midifx.setParameter", params ?? {}),
    /**
     * List the presets of a MIDI effect.
     * Presets are named sets of parameter values. A WebAssembly MIDI effect brings its own in a NAME.presets.json file beside it, the built-in effects (arpeggiator, chord, scale, note-length) come with theirs, and people save more with midifx.savePreset. A plugin has none here, and canSave is false for it. Sorted by name; a saved preset hides an effect's own preset of the same name. `current` marks the preset the effect's parameters sit on.
     * Errors: NotFound.
     */
    presets: (params: MidifxPresetsParams): Promise<MidifxPresetsResult> => this.caller.call("midifx.presets", params ?? {}),
    /**
     * Set a MIDI effect's parameters to a preset.
     * Every parameter the preset names goes to its value and the others go back to how they start, in one undo step. A value for a parameter the effect does not have is skipped; `set` counts the ones that were set.
     * Errors: NotFound.
     */
    applyPreset: (params: MidifxApplyPresetParams): Promise<MidifxApplyPresetResult> => this.caller.call("midifx.applyPreset", params ?? {}),
    /**
     * Save a MIDI effect's parameter values as a preset.
     * Writes the current value of every parameter to a file in the presets folder of this computer (~/.signalbox/presets/midi-effects/EFFECT/NAME.json), where every project finds it. Saving under a name that exists replaces that preset; an effect's own presets are never changed, a saved one of the same name is shown instead. The name is also the file's name, so it cannot hold / \ : * ? " < > |. Plugins keep their own presets and cannot be saved here.
     * Errors: NotFound, InvalidValue, Unavailable, Failed.
     */
    savePreset: (params: MidifxSavePresetParams): Promise<MidifxSavePresetResult> => this.caller.call("midifx.savePreset", params ?? {}),
    /**
     * Remove a MIDI effect preset someone saved.
     * Moves the preset's file to ~/.signalbox/removed, so a slip can be undone by moving it back. Presets that came with an effect stay; if a saved preset was hiding one of those, the effect's own shows again.
     * Errors: NotFound, InvalidValue.
     */
    removePreset: (params: MidifxRemovePresetParams): Promise<MidifxRemovePresetResult> => this.caller.call("midifx.removePreset", params ?? {}),
    /**
     * What can go in a MIDI-effect chain on this computer.
     * The built-in effects, then the WebAssembly MIDI effects that are turned on in Settings > Extensions (from the modules folders and from extensions such as the MIDI effects pack). Plugins are listed by the desktop app's plugin browser.
     */
    catalog: (): Promise<MidifxCatalogResult> => this.caller.call("midifx.catalog", {}),
  };
  readonly cues = {
    /**
     * The cue list, in play order, and where the playhead is in it.
     */
    list: (): Promise<CuesListResult> => this.caller.call("cues.list", {}),
    /**
     * Add another cue for a marker (to play its section again).
     * Undoable. Every marker already has a cue of its own (adding a marker adds it), so this adds a repeat. It ends at the next marker in time unless given an end, and goes on to the next cue unless given another follow action.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    add: (params: CuesAddParams): Promise<CuesAddResult> => this.caller.call("cues.add", params ?? {}),
    /**
     * Change a cue's marker, end, name, follow action, wait or skip.
     * Undoable. Only the fields given change. A marker left with no cue gets a fresh one, after the cue of the marker before it in time.
     * Errors: NotFound, InvalidValue, ShowLocked.
     */
    update: (params: CuesUpdateParams): Promise<CuesUpdateResult> => this.caller.call("cues.update", params ?? {}),
    /**
     * Remove a cue (its marker stays).
     * Undoable. Removing a marker's last cue removes the marker too, since a marker and its cue are one thing; use skip to leave a section out without removing it.
     * Errors: NotFound, ShowLocked.
     */
    remove: (params: CuesRemoveParams): Promise<CuesRemoveResult> => this.caller.call("cues.remove", params ?? {}),
    /**
     * Move a cue to another place in the play order.
     * Undoable.
     * Errors: NotFound, ShowLocked.
     */
    move: (params: CuesMoveParams): Promise<CuesMoveResult> => this.caller.call("cues.move", params ?? {}),
    /**
     * Put the cue list in timeline order.
     * Undoable. One cue per marker in time order, each keeping the follow action, wait and skip of that marker's first cue; repeats are dropped.
     * Errors: ShowLocked.
     */
    fromMarkers: (): Promise<CuesFromMarkersResult> => this.caller.call("cues.fromMarkers", {}),
    /**
     * Where the playhead is in the cue list.
     */
    get: (): Promise<CuesGetResult> => this.caller.call("cues.get", {}),
    /**
     * Go: the one button for playing a cue list.
     * Stopped, it plays the current cue (or the first). While a wait counts down, it plays the next cue now. While playing, it queues the next cue for the end of this one, which also ends a loop and skips a stop.
     * Errors: InvalidValue.
     */
    go: (): Promise<CuesGoResult> => this.caller.call("cues.go", {}),
    /**
     * Go to a cue: now, at the next bar, or at the end of the cue playing.
     * While stopped it goes there at once, and plays if play is true (otherwise it stands ready there for Go). A queued jump can be dropped with cues.cancel.
     * Errors: NotFound, InvalidValue.
     */
    jump: (params: CuesJumpParams): Promise<CuesJumpResult> => this.caller.call("cues.jump", params ?? {}),
    /**
     * Drop a queued jump and stop a wait from playing.
     */
    cancel: (): Promise<CuesCancelResult> => this.caller.call("cues.cancel", {}),
  };
  readonly drums = {
    /**
     * A drum rack's kit: its pads, what each plays, how it sounds and what it is doing.
     * Drum machine tracks hold a drum rack with synthesized drums, drum rack tracks one with pads for samples; any track can hold one (slots.set kind drums). Each pad has a note, a name, a colour, a source and its sound values. light, hits and playing say what it is doing now, for pad controller lights.
     * Errors: NotFound, InvalidValue.
     */
    get: (params: DrumsGetParams): Promise<DrumsGetResult> => this.caller.call("drums.get", params ?? {}),
    /**
     * Give a drum rack a whole kit: a built-in kit, a folder of samples or a kit of your own.
     * Give one of preset (a kit from drums.catalog), folder (a folder of WAV files: one per pad, by the note in its name such as "36 kick.wav", else in name order) or kit (pads as drums.get gives them). A drum rack already in the slot stays loaded, so sounds ringing go on; with none there, one is put in. Sound values set by hand stay unless reset is true (presets and folders always start fresh). One undo step.
     * Errors: NotFound, InvalidValue.
     */
    set: (params: DrumsSetParams): Promise<DrumsSetResult> => this.caller.call("drums.set", params ?? {}),
    /**
     * Change one pad: what it plays, its note, name, colour, choke group or sound.
     * Leave out what stays. Sound values (tune ... start) are the slot's parameters, so they change like mixer.setParameter (and stop automation of them from playing until re-enabled, as any hand move does). Giving a source of sample with a path, or of synth with a model, starts the pad from that voice's own sound unless sound values are given too. A path is local only. effects replaces the pad's own effect chain; each effect passes the same checks as slots.set.
     * Errors: NotFound, InvalidValue.
     */
    setPad: (params: DrumsSetPadParams): Promise<DrumsSetPadResult> => this.caller.call("drums.setPad", params ?? {}),
    /**
     * Play a pad now, as if it was struck: for pad controllers, phones and panels.
     * Give pad (its index) or note. Velocity 0 releases a gate pad. Hits play at once and are not recorded; to record, send notes to the track's MIDI input instead.
     * Errors: NotFound, InvalidValue.
     */
    hit: (params: DrumsHitParams): Promise<DrumsHitResult> => this.caller.call("drums.hit", params ?? {}),
    /**
     * What every pad of a drum rack is doing, small enough to poll for controller lights.
     * The same as drums.pads events, for one rack, on demand.
     * Errors: NotFound, InvalidValue.
     */
    lights: (params: DrumsLightsParams): Promise<DrumsLightsResult> => this.caller.call("drums.lights", params ?? {}),
    /**
     * The drum voices, characters and built-in kits a drum rack offers.
     * Voices are synthesized: each has a General MIDI note it starts on and a colour.
     */
    catalog: (): Promise<DrumsCatalogResult> => this.caller.call("drums.catalog", {}),
  };

  constructor(protected readonly caller: Caller) {}
}
