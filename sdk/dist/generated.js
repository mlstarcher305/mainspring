// Generated from api/signalbox.openrpc.json by tools/apigen (gen-sdk.mjs). Do not edit: change the schema and run npm run generate.
// SPDX-License-Identifier: MIT
/** The API version this SDK was generated for. */
export const API_VERSION = "0.1.0";
export const METHOD_NAMES = ["session.hello", "transport.play", "transport.stop", "transport.get", "transport.record", "transport.locate", "transport.setLoop", "clocks.list", "clocks.get", "clocks.add", "clocks.setTempo", "clocks.setMeter", "clocks.link", "clocks.unlink", "sync.get", "sync.set", "tracks.list", "tracks.get", "tracks.add", "tracks.remove", "tracks.move", "tracks.update", "tracks.setInput", "slots.set", "clips.addMidi", "clips.addAudio", "clips.setNotes", "clips.move", "clips.setLength", "clips.remove", "ports.register", "ports.unregister", "ports.list", "signals.registerType", "signals.listTypes", "signals.get", "signals.set", "signals.setLane", "mixer.get", "mixer.addBus", "mixer.removeBus", "mixer.updateBus", "mixer.setBusSlot", "mixer.strip", "mixer.setOutput", "mixer.setSend", "mixer.setAutomation", "mixer.setAutomationEnabled", "mixer.parameters", "mixer.setParameter", "export.start", "export.get", "export.cancel", "project.get", "project.new", "project.save", "project.open", "project.preload", "show.get", "show.set", "bus.post", "extensions.list", "extensions.install", "extensions.uninstall", "extensions.setEnabled", "extensions.restart", "events.subscribe", "events.unsubscribe", "theme.list", "theme.get", "theme.set", "theme.save", "theme.remove", "theme.tokens", "theme.check"];
export const EVENT_NAMES = ["transport.changed", "clocks.tick", "clocks.changed", "tracks.changed", "track.changed", "clips.changed", "slot.changed", "mixer.changed", "export.progress", "project.changed", "recording.finished", "session.error", "extensions.changed", "extensions.log", "ports.frame", "show.changed", "bus.message", "theme.changed"];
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
         * Stops the transport (and recording), silences held notes and moves every clock back to quarter 0.
         */
        stop: () => this.caller.call("transport.stop", {}),
        /**
         * Read the transport state.
         */
        get: () => this.caller.call("transport.get", {}),
        /**
         * Start or stop recording.
         * Recording starts playback if it is stopped. Each armed track gets a new clip when recording stops; recording.finished reports it.
         */
        record: (params) => this.caller.call("transport.record", params ?? {}),
        /**
         * Move the playhead.
         * Every clock jumps to where it would be at that moment. Works while playing or stopped.
         */
        locate: (params) => this.caller.call("transport.locate", params ?? {}),
        /**
         * Turn the loop on or off and set its range.
         * Errors: InvalidValue.
         */
        setLoop: (params) => this.caller.call("transport.setLoop", params ?? {}),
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
         * Add a clock.
         * The new clock starts at the current position of the timeline. Up to 64 clocks.
         * Errors: Limit, ShowLocked.
         */
        add: (params) => this.caller.call("clocks.add", params ?? {}),
        /**
         * Change a clock's tempo.
         * The change applies within one audio block and keeps the clock's position continuous. Setting the tempo of a linked clock unlinks it first. Clocks linked to this one follow the new tempo.
         * Errors: NotFound.
         */
        setTempo: (params) => this.caller.call("clocks.setTempo", params ?? {}),
        /**
         * Change a clock's meter.
         * Applies within one audio block. Metronome tracks on the clock follow the new meter.
         * Errors: NotFound, ShowLocked.
         */
        setMeter: (params) => this.caller.call("clocks.setMeter", params ?? {}),
        /**
         * Make a clock follow another clock's tempo at a ratio.
         * From the parent's next bar line, this clock's tempo is the parent's tempo times the ratio, and it stays in a fixed phase with the parent. At that moment this clock jumps forward to its own next bar line so both start a bar together. The result shows the new link straight away; clocks.get and clocks.tick show the new tempo once the link has taken effect.
         * Errors: NotFound, InvalidLink, ShowLocked.
         */
        link: (params) => this.caller.call("clocks.link", params ?? {}),
        /**
         * Stop following another clock.
         * The clock keeps its current tempo and position and becomes free. Unlinking a free clock does nothing.
         * Errors: NotFound, ShowLocked.
         */
        unlink: (params) => this.caller.call("clocks.unlink", params ?? {}),
    };
    sync = {
        /**
         * Which clocks send MIDI clock, follow MIDI clock and follow Ableton Link.
         */
        get: () => this.caller.call("sync.get", {}),
        /**
         * Choose which clocks send MIDI clock, follow MIDI clock and follow Ableton Link. Leave a field out to keep it.
         * Errors: NotFound.
         */
        set: (params) => this.caller.call("sync.set", params ?? {}),
    };
    tracks = {
        /**
         * List every track in order, without clips and slots.
         */
        list: () => this.caller.call("tracks.list", {}),
        /**
         * Read one track, with its clips and slots.
         * Errors: NotFound.
         */
        get: (params) => this.caller.call("tracks.get", params ?? {}),
        /**
         * Add a track.
         * The new track goes at the end of the list. It can be added while playing. A MIDI track starts with the built-in synth in slot 0; replace it with slots.set. A signal track starts from a track type (see signals.registerType) or, with no type, with one curve lane called value.
         * Errors: NotFound, ShowLocked.
         */
        add: (params) => this.caller.call("tracks.add", params ?? {}),
        /**
         * Remove a track and its clips.
         * Errors: NotFound, ShowLocked.
         */
        remove: (params) => this.caller.call("tracks.remove", params ?? {}),
        /**
         * Move a track to a new position in the list.
         * Errors: NotFound, ShowLocked.
         */
        move: (params) => this.caller.call("tracks.move", params ?? {}),
        /**
         * Change a track's settings.
         * Only the settings you pass change.
         * Errors: NotFound.
         */
        update: (params) => this.caller.call("tracks.update", params ?? {}),
        /**
         * Choose a track's inputs.
         * Errors: NotFound, ShowLocked.
         */
        setInput: (params) => this.caller.call("tracks.setInput", params ?? {}),
    };
    slots = {
        /**
         * Put an instrument or effect in a track's slot, or empty it.
         * Loading happens in the background while audio keeps playing; the old processor crossfades into the new one. The result says loading is under way; slot.changed reports when it is done, and session.error if it failed. Faust needs the "faust" capability, plugins the "plugins" capability (see session.hello).
         * Errors: NotFound, Unavailable, LocalOnly, ShowLocked.
         */
        set: (params) => this.caller.call("slots.set", params ?? {}),
    };
    clips = {
        /**
         * Add a MIDI clip to a track.
         * Errors: NotFound, ShowLocked.
         */
        addMidi: (params) => this.caller.call("clips.addMidi", params ?? {}),
        /**
         * Add an audio file to a track as a clip.
         * The file is read into memory and copied into the project folder when the project is saved.
         * Errors: NotFound, InvalidValue, LocalOnly, ShowLocked.
         */
        addAudio: (params) => this.caller.call("clips.addAudio", params ?? {}),
        /**
         * Replace a MIDI clip's notes.
         * Errors: NotFound, ShowLocked.
         */
        setNotes: (params) => this.caller.call("clips.setNotes", params ?? {}),
        /**
         * Move a clip.
         * Errors: NotFound, ShowLocked.
         */
        move: (params) => this.caller.call("clips.move", params ?? {}),
        /**
         * Change a MIDI clip's length.
         * Errors: NotFound, ShowLocked.
         */
        setLength: (params) => this.caller.call("clips.setLength", params ?? {}),
        /**
         * Remove a clip.
         * Errors: NotFound, ShowLocked.
         */
        remove: (params) => this.caller.call("clips.remove", params ?? {}),
    };
    ports = {
        /**
         * Register an output port: this connection then receives a ports.frame event for it about rateHz times a second, ahead of time.
         * For drivers such as DMX lighting. The port goes away when this connection closes. Registering an id again from the same connection updates it.
         * Errors: InvalidValue.
         */
        register: (params) => this.caller.call("ports.register", params ?? {}),
        /**
         * Remove an output port this connection registered.
         * Errors: NotFound.
         */
        unregister: (params) => this.caller.call("ports.unregister", params ?? {}),
        /**
         * List the output ports registered now.
         */
        list: () => this.caller.call("ports.list", {}),
    };
    signals = {
        /**
         * Offer a kind of signal track (its lanes, port and mixer controls) that people can add from the app or tracks.add.
         * Goes away when this connection closes; tracks already made from it stay.
         * Errors: InvalidValue.
         */
        registerType: (params) => this.caller.call("signals.registerType", params ?? {}),
        /**
         * List the signal track types offered now.
         */
        listTypes: () => this.caller.call("signals.listTypes", {}),
        /**
         * A signal track's lanes, loop and port.
         * Errors: NotFound.
         */
        get: (params) => this.caller.call("signals.get", params ?? {}),
        /**
         * Change a signal track's port, loop or lanes (all lanes at once). Leave a field out to keep it. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        set: (params) => this.caller.call("signals.set", params ?? {}),
        /**
         * Add or replace one lane of a signal track (matched by id). One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setLane: (params) => this.caller.call("signals.setLane", params ?? {}),
    };
    mixer = {
        /**
         * Get the buses and the delay the mix adds.
         */
        get: () => this.caller.call("mixer.get", {}),
        /**
         * Add a bus: a mix of tracks with its own effects that feeds the master bus.
         * Errors: Limit, ShowLocked.
         */
        addBus: (params) => this.caller.call("mixer.addBus", params ?? {}),
        /**
         * Remove a bus. Tracks that went to it go to the master bus; sends to it turn off.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        removeBus: (params) => this.caller.call("mixer.removeBus", params ?? {}),
        /**
         * Change a bus's settings. Only the settings you pass change.
         * Errors: NotFound.
         */
        updateBus: (params) => this.caller.call("mixer.updateBus", params ?? {}),
        /**
         * Put an effect in one of a bus's four insert slots, or empty it.
         * Unlike track slots, bus effects load before the call returns. Faust needs the "faust" capability, plugins the "plugins" capability.
         * Errors: NotFound, InvalidValue, Unavailable, LocalOnly, ShowLocked.
         */
        setBusSlot: (params) => this.caller.call("mixer.setBusSlot", params ?? {}),
        /**
         * Get the routing, sends and automation of a track, a bus or the master bus.
         * Errors: NotFound.
         */
        strip: (params) => this.caller.call("mixer.strip", params ?? {}),
        /**
         * Send a track's output to the master bus or to a bus.
         * Errors: NotFound, ShowLocked.
         */
        setOutput: (params) => this.caller.call("mixer.setOutput", params ?? {}),
        /**
         * Set one of a track's four sends: a copy of its audio at some level to a bus.
         * Errors: NotFound.
         */
        setSend: (params) => this.caller.call("mixer.setSend", params ?? {}),
        /**
         * Replace one automation lane of a track, a bus or the master bus.
         * Values between points ramp in a straight line unless a point has step true. Before the first point the lane holds the first value, after the last the last value. Positions are quarters on the strip's clock (a track's own clock, or the bus's clock).
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setAutomation: (params) => this.caller.call("mixer.setAutomation", params ?? {}),
        /**
         * Turn a strip's automation on or off.
         * Errors: NotFound.
         */
        setAutomationEnabled: (params) => this.caller.call("mixer.setAutomationEnabled", params ?? {}),
        /**
         * List the parameters of the instrument or effect in a slot, with their values.
         * Built-in instruments, Faust modules (their sliders, knobs and buttons) and plugins have parameters. An empty slot has none.
         * Errors: NotFound.
         */
        parameters: (params) => this.caller.call("mixer.parameters", params ?? {}),
        /**
         * Set a parameter of the instrument or effect in a slot.
         * The value is kept with the project and set again when the slot reloads. An automation lane for the same parameter overrides it while automation is on.
         * Errors: NotFound.
         */
        setParameter: (params) => this.caller.call("mixer.setParameter", params ?? {}),
    };
    export = {
        /**
         * Render the project to audio files: the mix, and optionally one stem per track and bus.
         * Rendering happens offline, in the background, faster than real time, while you keep playing. It renders a copy of the project as it is when you call. export.progress reports progress and the files when it is done. Only from programs on this computer.
         * Errors: InvalidValue, LocalOnly, ShowLocked.
         */
        start: (params) => this.caller.call("export.start", params ?? {}),
        /**
         * Get the progress of the current or last export.
         */
        get: () => this.caller.call("export.get", {}),
        /**
         * Stop the export that is running. Nothing is written.
         */
        cancel: () => this.caller.call("export.cancel", {}),
    };
    project = {
        /**
         * Read the project: where it is saved, whether it has unsaved changes, and optionally the whole project document.
         */
        get: (params) => this.caller.call("project.get", params ?? {}),
        /**
         * Start a new, empty project: one clock, one audio track, one MIDI track.
         * Unsaved changes in the current project are lost.
         * Errors: ShowLocked.
         */
        new: () => this.caller.call("project.new", {}),
        /**
         * Save the project to a folder on this computer.
         * Only from programs on this computer.
         * Errors: Failed, LocalOnly.
         */
        save: (params) => this.caller.call("project.save", params ?? {}),
        /**
         * Open a project folder, a project.json or a scene file from this computer.
         * Only from programs on this computer. Unsaved changes in the current project are lost.
         * Errors: Failed, LocalOnly.
         */
        open: (params) => this.caller.call("project.open", params ?? {}),
        /**
         * Read the next project ahead of time, while this one keeps playing, so project.open of the same path starts at once.
         * Reads the project file, its audio clips and its Faust modules and plugins (in the background; show.get says when they are ready). Only one project is preloaded at a time: preloading another replaces it, and opening a different project drops it. If the file changes before it opens, it is read again. Only from programs on this computer.
         * Errors: Failed, LocalOnly.
         */
        preload: (params) => this.caller.call("project.preload", params ?? {}),
    };
    show = {
        /**
         * Performance mode: whether show-safe is on, and the preloaded next project.
         */
        get: () => this.caller.call("show.get", {}),
        /**
         * Turn show-safe mode on or off.
         * While it is on, methods that change the project's structure (adding or removing tracks, clips, buses and slots, changing meters and links, installing extensions, starting an export) are refused with error 1010, from the API and in the app. Playing, stopping, tempo, mixing, muting and opening projects still work. It is not saved in the project.
         */
        set: (params) => this.caller.call("show.set", params ?? {}),
    };
    bus = {
        /**
         * Send a message to every client listening for bus.message: a way for an extension's panel and its process (or two extensions) to talk.
         * Messages are not stored: only connections subscribed at the time get them, the sender included. Keep them small (64 KB at most).
         */
        post: (params) => this.caller.call("bus.post", params ?? {}),
    };
    extensions = {
        /**
         * List installed extensions and whether each is running.
         */
        list: () => this.caller.call("extensions.list", {}),
        /**
         * Install an extension from a folder on this computer and start it.
         * Signalbox keeps a reference to the folder (it does not copy it), checks the manifest, starts the extension in its own process with a token limited to the permissions the manifest asks for, and restarts it if it exits. Installing an id that is already installed replaces it. Only from programs on this computer.
         * Errors: InvalidExtension, LocalOnly, ShowLocked.
         */
        install: (params) => this.caller.call("extensions.install", params ?? {}),
        /**
         * Stop and forget an extension. Its folder is left alone.
         * Errors: NotFound, ShowLocked.
         */
        uninstall: (params) => this.caller.call("extensions.uninstall", params ?? {}),
        /**
         * Start or stop an extension, and remember the choice.
         * Errors: NotFound, ShowLocked.
         */
        setEnabled: (params) => this.caller.call("extensions.setEnabled", params ?? {}),
        /**
         * Restart an extension's process, picking up changed files.
         * Extensions are also restarted on their own when a file in their folder changes (hot reload), and when they exit unexpectedly (with a growing delay if they keep crashing).
         * Errors: NotFound.
         */
        restart: (params) => this.caller.call("extensions.restart", params ?? {}),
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
    theme = {
        /**
         * List the themes there are and which one is in use.
         * Built-in themes first, then the user's themes folder (~/.signalbox/themes), then themes that extensions ship.
         */
        list: () => this.caller.call("theme.list", {}),
        /**
         * Get a theme with every token filled in (the one in use when no id is given).
         * Errors: NotFound, InvalidValue.
         */
        get: (params) => this.caller.call("theme.get", params ?? {}),
        /**
         * Switch to a theme. The app redraws at once and remembers the choice.
         * Errors: NotFound, InvalidValue.
         */
        set: (params) => this.caller.call("theme.set", params ?? {}),
        /**
         * Save a theme to the user's themes folder, replacing one with the same id.
         * The theme lists only the tokens it changes; the rest come from its base. Built-in and extension themes cannot be replaced: save under another id.
         * Errors: InvalidValue, Unavailable.
         */
        save: (params) => this.caller.call("theme.save", params ?? {}),
        /**
         * Remove a theme from the user's themes folder.
         * Errors: NotFound, InvalidValue.
         */
        remove: (params) => this.caller.call("theme.remove", params ?? {}),
        /**
         * List every token a theme can set, with its default and what it colours or sizes.
         */
        tokens: () => this.caller.call("theme.tokens", {}),
        /**
         * Check a theme without saving it.
         */
        check: (params) => this.caller.call("theme.check", params ?? {}),
    };
    constructor(caller) {
        this.caller = caller;
    }
}
