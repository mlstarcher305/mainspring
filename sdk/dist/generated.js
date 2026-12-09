// Generated from api/mainspring.openrpc.json by tools/apigen (gen-sdk.mjs). Do not edit: change the schema and run npm run generate.
// SPDX-License-Identifier: MIT
/** The API version this SDK was generated for. */
export const API_VERSION = "0.1.0";
export const METHOD_NAMES = ["session.hello", "transport.play", "transport.stop", "transport.get", "transport.record", "transport.locate", "transport.setLoop", "clocks.list", "clocks.get", "clocks.add", "clocks.setTempo", "clocks.setMeter", "clocks.link", "clocks.unlink", "tracks.list", "tracks.get", "tracks.add", "tracks.remove", "tracks.move", "tracks.update", "tracks.setInput", "slots.set", "clips.addMidi", "clips.addAudio", "clips.setNotes", "clips.move", "clips.setLength", "clips.remove", "project.get", "project.new", "project.save", "project.open", "extensions.list", "extensions.install", "extensions.uninstall", "extensions.setEnabled", "extensions.restart", "events.subscribe", "events.unsubscribe"];
export const EVENT_NAMES = ["transport.changed", "clocks.tick", "clocks.changed", "tracks.changed", "track.changed", "clips.changed", "slot.changed", "project.changed", "recording.finished", "session.error", "extensions.changed", "extensions.log"];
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
         * Errors: Limit.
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
         * Errors: NotFound.
         */
        setMeter: (params) => this.caller.call("clocks.setMeter", params ?? {}),
        /**
         * Make a clock follow another clock's tempo at a ratio.
         * From the parent's next bar line, this clock's tempo is the parent's tempo times the ratio, and it stays in a fixed phase with the parent. At that moment this clock jumps forward to its own next bar line so both start a bar together. The result shows the new link straight away; clocks.get and clocks.tick show the new tempo once the link has taken effect.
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
         * The new track goes at the end of the list. It can be added while playing. A MIDI track starts with the built-in synth in slot 0; replace it with slots.set.
         * Errors: NotFound.
         */
        add: (params) => this.caller.call("tracks.add", params ?? {}),
        /**
         * Remove a track and its clips.
         * Errors: NotFound.
         */
        remove: (params) => this.caller.call("tracks.remove", params ?? {}),
        /**
         * Move a track to a new position in the list.
         * Errors: NotFound.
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
         * Errors: NotFound.
         */
        setInput: (params) => this.caller.call("tracks.setInput", params ?? {}),
    };
    slots = {
        /**
         * Put an instrument or effect in a track's slot, or empty it.
         * Loading happens in the background while audio keeps playing; the old processor crossfades into the new one. The result says loading is under way; slot.changed reports when it is done, and session.error if it failed. Faust needs the "faust" capability, plugins the "plugins" capability (see session.hello).
         * Errors: NotFound, Unavailable, LocalOnly.
         */
        set: (params) => this.caller.call("slots.set", params ?? {}),
    };
    clips = {
        /**
         * Add a MIDI clip to a track.
         * Errors: NotFound.
         */
        addMidi: (params) => this.caller.call("clips.addMidi", params ?? {}),
        /**
         * Add an audio file to a track as a clip.
         * The file is read into memory and copied into the project folder when the project is saved.
         * Errors: NotFound, InvalidValue, LocalOnly.
         */
        addAudio: (params) => this.caller.call("clips.addAudio", params ?? {}),
        /**
         * Replace a MIDI clip's notes.
         * Errors: NotFound.
         */
        setNotes: (params) => this.caller.call("clips.setNotes", params ?? {}),
        /**
         * Move a clip.
         * Errors: NotFound.
         */
        move: (params) => this.caller.call("clips.move", params ?? {}),
        /**
         * Change a MIDI clip's length.
         * Errors: NotFound.
         */
        setLength: (params) => this.caller.call("clips.setLength", params ?? {}),
        /**
         * Remove a clip.
         * Errors: NotFound.
         */
        remove: (params) => this.caller.call("clips.remove", params ?? {}),
    };
    project = {
        /**
         * Read the project: where it is saved, whether it has unsaved changes, and optionally the whole project document.
         */
        get: (params) => this.caller.call("project.get", params ?? {}),
        /**
         * Start a new, empty project: one clock, one audio track, one MIDI track.
         * Unsaved changes in the current project are lost.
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
    };
    extensions = {
        /**
         * List installed extensions and whether each is running.
         */
        list: () => this.caller.call("extensions.list", {}),
        /**
         * Install an extension from a folder on this computer and start it.
         * Mainspring keeps a reference to the folder (it does not copy it), checks the manifest, starts the extension in its own process with a token limited to the permissions the manifest asks for, and restarts it if it exits. Installing an id that is already installed replaces it. Only from programs on this computer.
         * Errors: InvalidExtension, LocalOnly.
         */
        install: (params) => this.caller.call("extensions.install", params ?? {}),
        /**
         * Stop and forget an extension. Its folder is left alone.
         * Errors: NotFound.
         */
        uninstall: (params) => this.caller.call("extensions.uninstall", params ?? {}),
        /**
         * Start or stop an extension, and remember the choice.
         * Errors: NotFound.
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
    constructor(caller) {
        this.caller = caller;
    }
}
