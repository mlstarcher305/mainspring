// Generated from api/signalbox.openrpc.json by tools/apigen (gen-sdk.mjs). Do not edit: change the schema and run npm run generate.
// SPDX-License-Identifier: MIT
/** The API version this SDK was generated for. */
export const API_VERSION = "0.1.0";
export const METHOD_NAMES = ["session.hello", "transport.play", "transport.stop", "transport.get", "transport.record", "transport.locate", "transport.setLoop", "transport.setPunch", "transport.setCountIn", "transport.setMetronome", "clocks.list", "clocks.get", "clocks.add", "clocks.setTempo", "clocks.setMeter", "clocks.setKey", "clocks.keyChords", "clocks.progressions", "clocks.chordNumerals", "clocks.chordChart", "clocks.writeChart", "clocks.setTuning", "clocks.tunings", "clocks.setKeyChanges", "clocks.setChords", "clocks.colourChords", "clocks.stepBass", "clocks.fitParts", "clocks.paceChords", "clocks.pushChords", "clocks.repeatChords", "clocks.writeChords", "clocks.chordsFromClip", "clocks.chordsFromParts", "clocks.keyFromParts", "clocks.keyFromChords", "clocks.keyFromClip", "clocks.tempoFromClip", "clocks.setTempoChanges", "clocks.slowEnding", "clocks.setMeterChanges", "clocks.link", "clocks.unlink", "tracks.list", "tracks.get", "tracks.add", "tracks.duplicate", "tracks.transpose", "tracks.swapClips", "tracks.remove", "tracks.removeEmpty", "tracks.move", "tracks.freeze", "tracks.bounce", "tracks.bounceRange", "tracks.unfreeze", "tracks.update", "tracks.spreadPans", "tracks.instrumentsByName", "tracks.effectsByName", "tracks.roughLevels", "tracks.levelByListening", "tracks.listening", "tracks.setInput", "slots.set", "clips.addMidi", "clips.addAudio", "clips.setNotes", "clips.quantize", "clips.glide", "clips.legato", "clips.fromChords", "clips.partsFromChords", "clips.addEnding", "clips.addCountIn", "clips.transpose", "clips.mirror", "clips.divideNotes", "clips.joinNotes", "clips.keepLine", "clips.thin", "clips.foldNotes", "clips.applyRhythm", "clips.describe", "clips.rotate", "clips.fitToChords", "clips.turnChords", "clips.arpeggiate", "clips.harmonize", "clips.echo", "clips.setNoteLengths", "clips.setVelocities", "clips.scaleNotes", "clips.double", "clips.humanize", "clips.strum", "clips.move", "clips.setLength", "clips.remove", "mixer.get", "mixer.addBus", "mixer.removeBus", "mixer.updateBus", "mixer.setBusSlot", "mixer.strip", "mixer.setOutput", "mixer.setMixTarget", "mixer.setSend", "mixer.setAutomation", "mixer.setAutomationEnabled", "mixer.parameters", "mixer.readouts", "mixer.setParameter", "mixer.resetParameters", "mixer.varyParameters", "mixer.presets", "mixer.applyPreset", "mixer.stepPreset", "mixer.savePreset", "mixer.removePreset", "export.start", "export.measure", "export.get", "export.cancel", "project.history", "project.undo", "project.redo", "project.insertTime", "project.deleteTime", "project.duplicateTime", "project.transpose", "project.humanize", "project.swing", "project.get", "project.describe", "project.review", "project.finish", "project.fromChart", "project.stockChart", "project.styles", "project.restyle", "project.new", "project.templates", "project.saveTemplate", "project.save", "project.open", "theme.list", "theme.get", "theme.set", "theme.save", "theme.remove", "theme.tokens", "theme.check", "layout.list", "layout.get", "layout.set", "layout.save", "layout.remove", "layout.check", "extensions.list", "extensions.install", "extensions.uninstall", "extensions.setEnabled", "extensions.restart", "extensions.grant", "extensions.logs", "events.subscribe", "events.unsubscribe", "sync.get", "sync.set", "clips.trim", "clips.split", "clips.arrange", "clips.splitAt", "clips.crop", "clips.clear", "clips.link", "clips.unlink", "clips.capture", "clips.join", "clips.duplicate", "clips.repeat", "clips.setLoop", "clips.setPattern", "clips.setFades", "clips.crossfade", "clips.setWarp", "clips.warpToGrid", "clips.setGain", "clips.setFollowTempo", "clips.rename", "clips.setMuted", "clips.setColour", "clips.setLane", "clips.comp", "clips.setEnvelope", "clips.reverse", "clips.normalize", "clips.transients", "clips.toMidi", "clips.toTracksByPitch", "clips.callAndAnswer", "clips.fromLooper", "clips.slice", "clips.peaks", "ports.register", "ports.unregister", "ports.list", "signals.registerType", "signals.listTypes", "signals.get", "signals.set", "signals.setLane", "project.preload", "show.get", "show.set", "bus.post", "clips.setControls", "markers.list", "markers.add", "markers.writeForm", "markers.fromClips", "markers.nameByParts", "markers.form", "markers.outline", "markers.update", "markers.remove", "markers.duplicateSection", "markers.fillSections", "markers.transposeSection", "markers.fadeSection", "markers.fadeOutEnding", "markers.repeatLifted", "markers.addIntro", "markers.addBridge", "markers.addPreChorus", "markers.addSolo", "markers.solo", "markers.muteTrack", "markers.breakDown", "markers.stagger", "markers.drumFeel", "markers.removeSection", "markers.moveSection", "markers.resizeSection", "markers.insertSection", "markers.breakBefore", "markers.fillBefore", "markers.crash", "markers.turnaround", "markers.setChords", "markers.pickup", "markers.buildInto", "markers.scaleVelocities", "markers.doubleOctave", "markers.swapParts", "markers.turnChords", "markers.sketchSong", "markers.arrangeByName", "markers.dynamicsByName", "markers.varyByName", "mixer.controls", "mixer.setControl", "mixer.pinControl", "mixer.unpinControl", "mixer.declareControls", "mixer.groups", "mixer.addGroup", "mixer.updateGroup", "mixer.duplicateGroup", "mixer.removeGroup", "mixer.learn", "mixer.oscControl", "mixer.unlearn", "mixer.meters", "mixer.resetMeters", "mixer.loudness", "mixer.spectrum", "mixer.setSlotBypass", "mixer.setSlotMix", "mixer.setSlotSidechain", "mixer.moveSlot", "mixer.removeSlot", "mixer.modulatorTypes", "mixer.modulators", "mixer.setModulators", "mixer.addModulator", "mixer.removeModulator", "mixer.setModulatorSetting", "mixer.routeModulator", "kinds.list", "kinds.get", "kinds.register", "kinds.unregister", "kinds.setEnabled", "kinds.reload", "library.list", "library.setEnabled", "library.reload", "library.remove", "performance.get", "performance.reset", "samples.roots", "samples.addRoot", "samples.removeRoot", "samples.scan", "samples.sources", "samples.addRemote", "samples.removeRemote", "samples.fetch", "samples.arrived", "samples.search", "samples.get", "samples.update", "samples.facets", "samples.renameCollection", "samples.preview", "samples.stopPreview", "samples.previewState", "samples.missing", "samples.relink", "samples.relinkFound", "tracks.setMidiOutput", "tracks.playNote", "racks.get", "racks.set", "racks.group", "racks.presets", "midifx.list", "midifx.add", "midifx.set", "midifx.remove", "midifx.move", "midifx.setBypass", "midifx.setParameter", "midifx.presets", "midifx.applyPreset", "midifx.savePreset", "midifx.removePreset", "midifx.catalog", "mixer.setAutomationMode", "mixer.reenableAutomation", "mixer.touchControl", "mixer.shiftAutomation", "mixer.setAutomationFollowsClips", "transport.setQuantize", "cues.list", "cues.add", "cues.update", "cues.remove", "cues.move", "cues.fromMarkers", "cues.get", "cues.go", "cues.jump", "cues.cancel", "drums.get", "drums.set", "drums.setPad", "drums.hit", "drums.lights", "drums.catalog"];
export const EVENT_NAMES = ["transport.changed", "clocks.tick", "clocks.changed", "tracks.changed", "track.changed", "clips.changed", "slot.changed", "mixer.changed", "export.progress", "tracks.listening", "project.changed", "recording.finished", "session.error", "extensions.changed", "extensions.log", "ports.frame", "show.changed", "bus.message", "theme.changed", "layout.changed", "markers.changed", "performance.dropout", "samples.changed", "samples.fetchRequested", "cues.changed", "cues.state", "drums.pads"];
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
         * Every clock jumps to where it would be at that moment. Works while playing or stopped. While playing with launch quantize on, it waits for the next grid line (see transport.setQuantize).
         */
        locate: (params) => this.caller.call("transport.locate", params ?? {}),
        /**
         * Turn the loop on or off and set its range.
         * Errors: InvalidValue.
         */
        setLoop: (params) => this.caller.call("transport.setLoop", params ?? {}),
        /**
         * Turn punch in/out on or off and set its range.
         * With punch on, transport.record only records between inSeconds and outSeconds. Pressed before the punch-in point, Record plays and drops into record there on the exact sample (TransportState.recordWaiting is true until then); at the punch-out point recording ends and playback carries on. Pressed past the punch-out point, Record records as if punch were off. Saved with the project. Undoable.
         * Errors: InvalidValue.
         */
        setPunch: (params) => this.caller.call("transport.setPunch", params ?? {}),
        /**
         * Set how many bars are counted in before recording.
         * When Record is pressed while stopped, the engine first clicks this many bars of the first clock, at the tempo and meter under the playhead, while the playhead stands still; recording then starts on the sample the last bar ends. TransportState.recordWaiting is true and countInLeftSeconds counts down meanwhile. Play, Stop or record off during the count cancels it. No count-in happens when Record is pressed while already playing. Saved with the project.
         * Errors: InvalidValue.
         */
        setCountIn: (params) => this.caller.call("transport.setCountIn", params ?? {}),
        /**
         * Turn the metronome on or off, and say where it clicks.
         * A click on every beat of a clock while playing, higher on the bar line. It is never part of an export, a bounce or a freeze. By default it goes to outputs 1-2 at full level and follows the first clock. `output` sends it (and the count-in) to another pair, such as 3 for outputs 3-4 feeding in-ears, so the audience does not hear it; a pair the audio device does not have stays silent. `levelDb` sets how loud, `clock` which clock it follows. What is left out stays as it was. Saved with the project.
         * Errors: NotFound, InvalidValue.
         */
        setMetronome: (params) => this.caller.call("transport.setMetronome", params ?? {}),
        /**
         * Set launch quantize: when locates, Stop and cue jumps happen while playing.
         * Saved with the project. See LaunchQuantize.
         */
        setQuantize: (params) => this.caller.call("transport.setQuantize", params ?? {}),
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
         * Set or clear the key of a clock.
         * A clock's key is the root note and scale of everything that follows it. Scale MIDI effects whose Key is set to Clock move notes into it, and the piano roll shades the notes outside it. It changes no notes by itself, except in pattern clips written in steps of the key (`s1 s3 s5`), which are read again in the new key. Leave out scale to clear the key. It is one undo step and is saved with the project.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setKey: (params) => this.caller.call("clocks.setKey", params ?? {}),
        /**
         * List the chords a clock's key offers: one on each step of its scale.
         * The chords built in thirds on each step of the key in force on the clock (C major gives C, Dm, Em, F, G, Am, Bdim; with `sevenths`, Cmaj7, Dm7, Em7, Fmaj7, G7, Am7, Bm7b5). Use them to write a progression that fits: `clocks.setChords` or `clocks.writeChords` takes them from here. Only scales of seven notes have them; a step whose stack of thirds is no chord in the list is left out. Changes nothing. Refused when the clock has no key at that place.
         * Errors: NotFound, InvalidValue.
         */
        keyChords: (params) => this.caller.call("clocks.keyChords", params ?? {}),
        /**
         * List stock chord progressions spelled in a clock's key.
         * The progressions the chord menu's Write a progression from here offers, in the key of the clock: each as the steps of the scale its chords stand on and as chord text, a bar a chord, ready for `clocks.writeChords` (`C | G | Am | F`). Some have a name (Canon, Twelve-bar blues); the others are known by their chords. A scale without seven notes offers no chords and so no progressions. To make each chord last two bars or half a bar afterwards, use `clocks.paceChords`. Changes nothing.
         * Errors: NotFound, InvalidValue.
         */
        progressions: (params) => this.caller.call("clocks.progressions", params ?? {}),
        /**
         * Read a clock's chords as Roman numerals in its key.
         * What each chord on the chord lane is in the key at its place: G7 in C major is `V7`, A minor `vi`, Bb `bVII`. Numerals say how a progression works whatever key it is in, which is what an agent needs to compare it with another, continue it or explain it. The numeral counts the steps of the key's own scale when it has seven notes (in A minor, C is `III`) and of the major scale otherwise; small letters mean a minor third; `°` is diminished and `ø` half diminished. `inKey` says whether every tone of the chord is a note of the scale. A chord where the clock has no key has `numeral`, `inKey` and `key` null. `text` is the numerals in order, one space apart. Read-only.
         * Errors: NotFound.
         */
        chordNumerals: (params) => this.caller.call("clocks.chordNumerals", params ?? {}),
        /**
         * Read the song's chords as a chart: sections, bars and bar lines.
         * The chord lane written out the way a player reads it. The first line has the key at the start, the tempo and the meter. Then comes each section of the song (the stretch from one marker to the next, as `markers.outline` finds them; what lies before the first marker is called Start) with its name and length, and its bars four to a line between bar lines: `| Dm9 | G13 | Cmaj9 | A7b13 |`. Chords that share a bar stand side by side, and a bar that repeats the single chord of the bar before is written `%`. With `numerals` the chords are written by their place in the key at each chord (`ii9`, `V13`), which reads the same in any key and goes back in through `clocks.writeChords`; a chord where the clock has no key keeps its name. A song without markers or clips is charted as one stretch to the end of its last chord's bar. Refused with 1004 when the clock has no chords. Read-only.
         * Errors: NotFound, InvalidValue.
         */
        chordChart: (params) => this.caller.call("clocks.chordChart", params ?? {}),
        /**
         * Write a whole chord chart: rows of chords and the names of the sections.
         * A song's harmony and form in one text, the way charts are passed around. Each line is a row of chords as `clocks.writeChords` reads them (`| C | % | F G | G7 |`, or without bar lines a bar for each chord; numerals and numbers where the clock has a key at `at`), or the name of the section that starts with the next row. A line is a name when it is not chords, and always when it ends in `:`, stands in `[brackets]` or carries a note in parentheses such as `(8 bars)`, which is how to name a section `A` or `B`. Blank lines are skipped, and so is a first line that tells the tempo, so what `clocks.chordChart` returns can be written back as it is. The chords are written from `at` on as by `clocks.writeChords`, and each named section gets a marker where its first row starts, the same name in the same colour; when the chart names any section, markers that were inside the stretch it covers are replaced. One undo step. Fails with 1004 and changes nothing when the chart has no chords or a word in a row of chords is not a chord.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        writeChart: (params) => this.caller.call("clocks.writeChart", params ?? {}),
        /**
         * Set or clear the tuning of a clock.
         * A clock's tuning says where each key sounds when it is not the usual twelve equal steps to the octave. Every note the clock's tracks play (from clips, from their MIDI effects and from a keyboard played live) then sounds at the nearest key to its tuned pitch, on a MIDI channel of its own with a pitch bend for the rest, the way notes with expression do (MPE): the built-in synth, MPE instruments and MPE hardware play it as written. Clips and MIDI effects keep working with the notes as written; the tuning is applied last, just before the instrument. Give one of `preset` (an id from clocks.tunings), `cents` (the steps of one period above the root, rising, the last one the period: 1200 for an octave) or `scala` (the text of a Scala .scl file). With none of them the clock goes back to twelve equal steps. `a4` is concert pitch, with or without one of those: what the A above middle C sounds at in Hz (432, say), which moves every key by the same amount; left out, it is 440. A tuning with N steps repeats every N keys, so with 19 equal steps an octave is 19 keys. `keys` is a keyboard map for when the keys should not simply take the notes one after another: one entry for each key of a round starting at the root, each the note of the scale that key plays (0 is the root's own) or -1 for a key that stays silent; a seven-note scale on the white keys is [0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6]. It is one undo step and is saved with the project.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setTuning: (params) => this.caller.call("clocks.setTuning", params ?? {}),
        /**
         * List the tunings that come with Signalbox.
         * The presets clocks.setTuning takes by id: just intonation, historical temperaments, equal divisions of the octave and Bohlen-Pierce. Each comes with its steps in cents, so a program can show or change them and send the result as `cents`.
         */
        tunings: () => this.caller.call("clocks.tunings", {}),
        /**
         * Set the key changes along a clock.
         * The key from `clocks.setKey` holds from the clock's start. Each change here takes over from its place on: Scale MIDI effects whose Key is set to Clock follow the key in force at each note. A change with no scale is a stretch with no key. The list replaces the one before and an empty list clears it; two changes at one place keep the later one, and a change that repeats the key before it is dropped. It is one undo step and is saved with the project.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setKeyChanges: (params) => this.caller.call("clocks.setKeyChanges", params ?? {}),
        /**
         * Set the chords along a clock.
         * A clock can carry a chord progression: each chord holds from its quarter until the next one. Scale MIDI effects whose Key is set to Chord move notes onto the tones of the chord playing at that moment, the arrangement shows the chords above the ruler, and programs read them from `state.get` to write parts that fit. The list replaces the one before; an empty list clears it. A chord of type `none` marks a stretch with no chord. It is one undo step and is saved with the project.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setChords: (params) => this.caller.call("clocks.setChords", params ?? {}),
        /**
         * Make a clock's chords plainer or richer: triads, sevenths or ninths.
         * The chords that start from `from` up to `to` (all of them when both are left out) become their plain triads, or gain a seventh or a ninth. When the clock has a key at `from` the sevenths and ninths are the key's own: in C major C becomes Cmaj7, G becomes G7, and E minor stays a seventh when ninths are asked for, its ninth lying outside the key. Without a key a major chord gets a major seventh and a minor chord a minor seventh, and a chord that already has a seventh keeps its kind. Suspended and augmented chords and `none` are left alone; a bass note stays. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        colourChords: (params) => this.caller.call("clocks.colourChords", params ?? {}),
        /**
         * Put thirds and fifths in the bass where that makes the bass line move by step.
         * Among the chords that start in the stretch, one whose root leaps from the bass note before it gets its third or its fifth in the bass when that note lies a step (one or two semitones) from the bass note before and from the bass note after: C G Am becomes C G/B Am. Chords that already connect by step, chords that have a bass note of their own, and those no inversion helps are left alone, as are the first and last chord of the lane. With `roots` every bass note in the stretch is taken away instead, so the roots are back in the bass. The parts written from the chords (`clips.fromChords` with a bass part) and the Scale effect follow the bass notes. One undo step; nothing changes and no step is taken when no chord qualifies.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        stepBass: (params) => this.caller.call("clocks.stepBass", params ?? {}),
        /**
         * Fit every part to the clock's chords, after the chords changed.
         * Clips do not follow the chord lane by themselves: change a chord and the parts written earlier still play the old one. This moves the notes of every MIDI clip on the clock's tracks that play notes (drum tracks are left alone) onto the chords as they are now, the way `clips.fitToChords` does for one clip: each note goes to the nearest tone of the chord in force where it starts. With `from` and `to` only clips that overlap that stretch are done. Linked clips are done once. Notes that step between chord tones land on chord tones too, so a melody comes out plainer; a clip that loops is fitted to the chords under its first pass. One undo step, and none when every note already fits.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        fitParts: (params) => this.caller.call("clocks.fitParts", params ?? {}),
        /**
         * Spread a clock's chords out or pull them together.
         * Every chord after `from` moves so that it lies `factor` times as far from `from`: with 2 each chord lasts twice as long, with 0.5 half as long. Chords at or before `from` stay. Use it for a progression that should change every two bars, or twice a bar. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        paceChords: (params) => this.caller.call("clocks.paceChords", params ?? {}),
        /**
         * Bring a clock's chord changes in an eighth early, or put them back on the beat.
         * Pushed chords, the way a band anticipates a change: every chord that starts on a whole quarter after `from` and before `to` comes in an eighth early (`by: "sixteenth"` for a sixteenth). The chord at `from` itself stays, and so does a chord already off the beat, so calling it twice changes nothing more. Parts written from the chords afterwards (`clips.fromChords`, `clips.partsFromChords`) and the tools that follow the chords take the pushed places. `by: "none"` goes the other way: chords in the stretch that are off the beat move to the next whole quarter. One undo step; nothing changes and no step is taken when no chord moves.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        pushChords: (params) => this.caller.call("clocks.pushChords", params ?? {}),
        /**
         * Write a stretch of a clock's chords again and again after it.
         * The chords sounding from `from` up to `to` are written again from `to` on, pass after pass, until `until` (all in quarters), over what was there. The chord sounding at `from` opens each pass, and the chord that sounded at `until` is put back there. Use it to fill a song with a progression written once. Refused when no chord sounds in the stretch. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        repeatChords: (params) => this.caller.call("clocks.repeatChords", params ?? {}),
        /**
         * Write chords along a clock by name.
         * Chords as people write them: `C Am | Fmaj7 G7`. Bars are separated by `|` and the chords inside a bar share it evenly; without any `|` each chord gets a bar of its own. `%` holds the chord before it and `N.C.` is a stretch with no chord. A chord is a root (a letter, with `#` or `b`) and a type as in ChordType, with the usual other spellings understood (`min`, `-`, `M7`, `+`, `sus`). A slash chord names the note underneath after a `/` (`C/E`, `Dm7/G`). The text starts at `at` and its bars are as long as the clock's meter makes them there. Chords already inside the stretch the text covers are replaced and the rest stay; when chords follow further along, a chord the stretch cuts into picks up again where the text ends (typed past the last chord, the last typed chord holds). Where the clock has a key, a chord may also be written as its place in the key: Roman numerals (`I vi | IV V7`, small letters for minor, `bVII`, `vii°`, `iiø7`) or numbers (`1 6m | 4 5`), read in the key at `at` and stored as the chords they name, so the same line gives the progression in any key. Names and numerals mix freely; a numeral where there is no key fails with 1004. A word that is not a chord fails with 1004 and changes nothing. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        writeChords: (params) => this.caller.call("clocks.writeChords", params ?? {}),
        /**
         * Read the chords a MIDI clip plays and write them along its track's clock.
         * The reverse of `clips.fromChords`: play or draw the chords, then have them named. A chord is read at each place in the clip where notes start and three or more notes of different names then sound together (starts within an eighth of a quarter count as one place, so a strummed chord is one chord). The lowest note is the root when a chord fits that way, and the bass of a slash chord when it does not; a chord may be played without its fifth, and notes that fit no known chord are passed over. The clip is read as it is heard, loops unrolled. The chords go on the clock the track follows, over the clip's stretch and in place of the chords that were there; chords before and after the clip stay, and a chord that held where the clip ends takes over again there. One undo step. Refused when the clip holds no chords.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        chordsFromClip: (params) => this.caller.call("clocks.chordsFromClip", params ?? {}),
        /**
         * Write a clock's chords from what its parts play together.
         * For a song whose parts were played or drawn before any chord was written. Reads the notes of every pitched part on the clock together (MIDI clips that are not muted, on MIDI tracks without a drum rack, as they are heard with loops unrolled) and writes a chart by the bar: in each bar the chord that covers most of what sounds, so a bass line and a pad two tracks apart make their chord and passing notes or a walking bass do not write chords of their own. A bar gets two chords when its halves plainly differ, and a bar with fewer than three note names keeps the chord before it. The chart is as good as what is played: a voicing without its root is named from the notes that are there. The chords replace those over the bars the parts cover; chords before and after stay. One undo step. With the chords on the lane, every chord tool works on the song: `clips.fromChords`, `clocks.chordNumerals`, `clocks.fitParts`. For the chords of one clip exactly as played, use `clocks.chordsFromClip`.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        chordsFromParts: (params) => this.caller.call("clocks.chordsFromParts", params ?? {}),
        /**
         * Guess a clock's key from what its parts play together and set it.
         * The guess of `clocks.keyFromClip` made from every pitched part on the clock at once (MIDI clips that are not muted, on MIDI tracks without a drum rack, as they are heard with loops unrolled): how long each note name sounds across the parts is weighed against the usual weight of notes in every major and minor key, and the best fit becomes the clock's key, as `clocks.setKey` would set it. One part alone often says too little (a bass line on two notes, a riff on three); together the parts usually name the key. A relative major and minor share their notes, so check the guess by ear and set the other with `clocks.setKey` when it is wrong. One undo step. Refused when the parts hold notes of fewer than three different names. A good first call on a song that came in as MIDI without a key, before `clocks.chordsFromParts` and `clocks.chordNumerals`.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        keyFromParts: (params) => this.caller.call("clocks.keyFromParts", params ?? {}),
        /**
         * Guess a clock's key from its chords and set it.
         * The guess of `clocks.keyFromParts` made from the chord lane, for a song that has a chart and no notes yet: every chord's tones count for as long as the chord lasts, its root twice and the first and last chord twice again, and the best fit among the major and minor keys becomes the clock's key, as `clocks.setKey` would set it. A relative major and minor share their notes; of those two the one the song opens on wins (a chart that starts on Am reads as A minor, one that starts on C as C major). One undo step. Refused when the chords name fewer than three different notes. `project.fromChart` does this by itself for a chart whose first line gives no key, before the parts are written, so the melody and the review have a key to go by.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        keyFromChords: (params) => this.caller.call("clocks.keyFromChords", params ?? {}),
        /**
         * Guess the key of a MIDI clip from its notes and make it the key of its track's clock.
         * Weighs how long each note name sounds in the clip (as it is heard, loops unrolled) against the usual weight of notes in every major and minor key, and sets the best fit as the key of the clock the track follows, as `clocks.setKey` would. A relative major and minor share their notes, so the guess between those two leans on which notes are held longest: check it by ear and set the other with `clocks.setKey` when it is wrong. One undo step. Refused when the clip holds notes of fewer than three different names.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        keyFromClip: (params) => this.caller.call("clocks.keyFromClip", params ?? {}),
        /**
         * Set a clock's tempo so that an audio clip lasts a number of bars.
         * The way to start a song from a loop: say how many bars the audio clip is, and the clock its track follows gets the tempo at which that is true (bars of the meter where the clip starts). A clip that follows the tempo is given the new tempo as its source tempo too, so it plays at its own speed and fills the bars exactly. Refused for a clock with tempo changes or a linked clock, and when the tempo would fall outside 20 to 400 BPM. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        tempoFromClip: (params) => this.caller.call("clocks.tempoFromClip", params ?? {}),
        /**
         * Set every tempo along a clock: speed-ups, slow-downs and ramps.
         * The list is complete and starts at quarter 0 with the clock's base tempo; send one entry to remove all changes. Clips stay on their quarters, so they move in time with the tempo. A linked clock takes its tempo from its parent, so it is refused until unlinked. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setTempoChanges: (params) => this.caller.call("clocks.setTempoChanges", params ?? {}),
        /**
         * Slow the tempo down over the last bars of the song.
         * A ritardando for the ending: over the last `bars` bars before the end of the clock's last clip the tempo falls in a straight line to `to` percent of what it is where the slowing starts. It is written as two tempo changes (a ramp), to see and edit with `clocks.setTempoChanges`; clips stay on their quarters and take longer to play. It goes well after `clips.addEnding`, so the held chord arrives late and stays. Refused for a linked clock, for a clock nothing plays on, and when the tempo already changes in or after those bars (take those changes out first, which is also how to undo a slowing by hand). Markers are placed in seconds, so one that lies after the start of the slowing no longer sits on its bar. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        slowEnding: (params) => this.caller.call("clocks.slowEnding", params ?? {}),
        /**
         * Set every meter along a clock, for odd bars and changing time signatures.
         * The list is complete and starts at bar 1 with the clock's base meter; send one entry to remove all changes. Metronome tracks and bar numbers follow it. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setMeterChanges: (params) => this.caller.call("clocks.setMeterChanges", params ?? {}),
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
         * The new track goes at the end of the list. It can be added while playing. A track starts with what its kind gives it. The instrument is a plugin in slot 0, not part of the kind: a new MIDI track starts with the default instrument (the built-in synth); replace it with slots.set. A signal track starts from a track type (see signals.registerType) or, with no type, with one curve lane called value.
         * Errors: NotFound, ShowLocked.
         */
        add: (params) => this.caller.call("tracks.add", params ?? {}),
        /**
         * Copy a track, with its sounds, settings and clips, right below it.
         * The copy has the same kind, clock, instrument, effects and MIDI effects with their settings, the same level, pan, output, sends, automation and modulators, and (unless clips is false) copies of the clips, with ids of their own. Linked clips stay linked to the ones they were copied from. It is named after the track with the next free number ("Bass" gives "Bass 2"), is not armed and not frozen, and takes one undo step. Its sounds load in the background like any slot: watch slots[].loading. MIDI learn and OSC learn mappings are not copied. With `transpose`, the copy is a double of a part: every note in its clips is moved by that many semitones (12 for an octave up), the copied clips are unlinked from the ones they came from so the two tracks can differ, and the track is named for the move ("Lead +12"). Only a track that plays notes can be doubled this way, not a drum track or an audio track.
         * Errors: NotFound, ShowLocked, InvalidValue.
         */
        duplicate: (params) => this.caller.call("tracks.duplicate", params ?? {}),
        /**
         * Move every note on a track up or down.
         * A whole part in another register: every note in the track's MIDI clips moves by `semitones` (-12 for an octave down), in one undo step. The key, the chords and the other tracks stay as they are; to move the whole song use `project.transpose`, and for one clip `clips.transpose`. Linked clips on the track move once and stay linked to each other; a clip linked to one on another track is unlinked first, so the other track does not move. Notes that would leave the MIDI range stay where they are. Only a track that plays notes can be transposed, not a drum track or an audio track, and a track without notes is refused.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        transpose: (params) => this.caller.call("tracks.transpose", params ?? {}),
        /**
         * Two tracks trade their parts.
         * Every clip of one track goes to the other and the other's come back, each in the same place, so the bass line can be heard on the keys or the arpeggio on another instrument without copying anything by hand. Sounds, effects, mix strips and automation stay with their tracks; the clips keep their ids, links and names. Both tracks must follow the same clock and be of one sort (two tracks that play notes, or two drum tracks) and hold MIDI clips only. One undo step; calling it again trades them back.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        swapClips: (params) => this.caller.call("tracks.swapClips", params ?? {}),
        /**
         * Remove a track and its clips.
         * Errors: NotFound, ShowLocked.
         */
        remove: (params) => this.caller.call("tracks.remove", params ?? {}),
        /**
         * Remove every track that has no clip.
         * Tidies up after a template or a sketch: every track with no clip and no recorded take is removed, with its sounds and its mixer strip, in one undo step. Refused when no track is empty, and when every track is (then nothing is on the timeline yet and the tracks are what the project has). Tracks kept empty on purpose, such as a live input or an instrument played by hand, go too, so read `tracks.list` first when in doubt; `project.undo` brings them all back.
         * Errors: InvalidValue, ShowLocked.
         */
        removeEmpty: () => this.caller.call("tracks.removeEmpty", {}),
        /**
         * Move a track to a new position in the list.
         * Errors: NotFound, ShowLocked.
         */
        move: (params) => this.caller.call("tracks.move", params ?? {}),
        /**
         * Freeze a track: play a render of it in place of its instrument and inserts.
         * Renders the track offline from its start, before its fader and pan, in the background (watch the track's freeze.rendering). When done the track plays the render and its instrument and inserts stop using CPU; its clips and slots are kept, and freeze.stale says when they have changed since. Signal tracks make no audio and cannot be frozen. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        freeze: (params) => this.caller.call("tracks.freeze", params ?? {}),
        /**
         * Bounce a track in place: render it onto a new audio track and mute this one.
         * Renders like tracks.freeze, then adds an audio track right after this one holding the render, with this track's fader, pan and output, and mutes this track. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        bounce: (params) => this.caller.call("tracks.bounce", params ?? {}),
        /**
         * Bounce part of a track in place: a time range or some clips, rendered to audio.
         * Renders the track as it sounds (instrument, MIDI effects and inserts, before the fader) over a time range, or over the extent of the named clips with only those clips playing, in the background like tracks.bounce. When done, in one undo step: the render goes on a new audio track after this one (same fader, pan and output), or on this track, rendered without its inserts since it then plays through them; and the source inside the range is cut out at the range's edges and muted (default), kept, or deleted. On the same track muted source moves to a lane of its own, like an old take.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        bounceRange: (params) => this.caller.call("tracks.bounceRange", params ?? {}),
        /**
         * Unfreeze a track, or stop a freeze or bounce that is rendering.
         * The track plays its own clips through its instrument and inserts again. The render's file stays in the project's audio folder, so undo can bring it back. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        unfreeze: (params) => this.caller.call("tracks.unfreeze", params ?? {}),
        /**
         * Change a track's settings.
         * Only the settings you pass change.
         * Errors: NotFound.
         */
        update: (params) => this.caller.call("tracks.update", params ?? {}),
        /**
         * Pan the tracks apart for a first stereo picture.
         * A sketch with every part in the middle sounds crowded. This puts the tracks named (every track when `tracks` is left out) left and right turn about, the first ones nearest the middle (with an odd number the first stays in it) and the last at `width`, and brings the parts that belong in the middle back to it: drum tracks, the bass (a track named for one, or a MIDI track whose notes lie low), and tracks named Kick, Snare, Lead, Vox, Vocal or Voice. Signal tracks are passed over. It sets each track's `pan`, as `tracks.update` does, in one undo step, and returns the tracks whose pan changed; an empty list means they were already there. It is a starting point to adjust by ear, not a mix.
         * Errors: NotFound, InvalidValue.
         */
        spreadPans: (params) => this.caller.call("tracks.spreadPans", params ?? {}),
        /**
         * Give each track that still plays the default instrument one that fits its name
         * Looks at the name of every track that holds MIDI and still plays the instrument a new track starts with (or has an empty instrument slot), and loads an installed instrument that fits it: Bass gets the bass guitar, Upright bass the upright, Piano the piano, Keys or Rhodes the electric piano, Organ, Guitar, Strings or Pad, Cello, Flute, Sax, Brass or Horns, Choir, Lead or Melody, Bells, Marimba or Vibes and so on; a track named after any installed instrument gets that one, and one named Drums, Kit or Beat gets the Drum Machine. Whole words count, in any case. Only instruments this build can load are picked. Tracks whose instrument somebody already chose are left alone unless `replace` is true; tracks whose name says nothing are left alone always. One undo step ("Instruments by name"), none when nothing changes. Useful after importing a MIDI file, or before `project.fromChart` on tracks just added and named.
         * Errors: NotFound, InvalidValue.
         */
        instrumentsByName: (params) => this.caller.call("tracks.instrumentsByName", params ?? {}),
        /**
         * Give each track without effects a first effect chain that fits its name
         * Looks at the name of every track that holds MIDI and has no effect after its instrument yet, and loads one of the rack presets that come with Signalbox (`racks.presets`) into the slot after the instrument: a track named Drums, Kit or Beat gets Glue (a compressor and an EQ), Lead, Melody, Solo, Vocal, Flute, Sax, Bells or Kalimba gets Space (an echo into a reverb), Pad, Strings, Choir, Organ, Keys or Synth gets Wide beside dry (a chorused copy with its own reverb beside the sound), Electric guitar or Lead guitar gets Crunch, Bass or Sub gets Low end (a compressor into a bass enhancer), and Piano, Guitar, Acoustic or Harp gets Room (a short reverb). The first of these that fits wins, so a bass guitar gets Low end. Tracks whose name says nothing stay dry. Whole words count, in any case. Each chain arrives with its macros, so one or two knobs (its macros, in `racks.get`) take it further or pull it back. A track that already has an effect is left alone. One undo step ("Effects by name"), none when nothing changes; `slot.changed` follows for each track that got a chain. The presets are built from Faust effects: a build without Faust picks nothing. Useful after `tracks.instrumentsByName`, when a sketch has its sounds and is still dry.
         * Errors: NotFound, InvalidValue.
         */
        effectsByName: (params) => this.caller.call("tracks.effectsByName", params ?? {}),
        /**
         * Set a first balance of the tracks by what each part is.
         * A sketch whose faders nobody has touched has every part equally loud. This sets each track's `gain`, as `tracks.update` does, by its `role`: drum tracks (a trigger track, a track with the Drum Machine, or one named Kick, Snare, Drums, Kit, Perc or Beat) at 0.8, the `bass` (a track named Bass or Sub, or a MIDI track whose notes lie low) and the `lead` (a track named Lead, Vox, Vocal, Voice, Melody or Solo) at 0.7, and every other track with clips, the `support`, at 0.5. Tracks named in `tracks` only, or every track; signal tracks and tracks without clips are passed over. One undo step. It returns the tracks whose gain changed; an empty list means they were already there. It goes by names and notes and does not listen: it is a place to start mixing from, not a mix. `tracks.spreadPans` is its companion for left and right. In the app it is Set rough levels by part on a track header's menu. Refused when fewer than two tracks have clips.
         * Errors: NotFound, InvalidValue.
         */
        roughLevels: (params) => this.caller.call("tracks.roughLevels", params ?? {}),
        /**
         * Set the balance of the tracks by listening to the song.
         * `tracks.roughLevels` guesses a balance from names and notes; this one hears it. The song is rendered in the background, faster than it plays and without a sound, and each track's loudness is measured before its fader over the stretches where it plays. When the render ends the faders (`gain`, as `tracks.update` sets it) are put so the parts sit as the rough levels mean them to, whatever each instrument's own loudness: drums in front, the `bass` and the `lead` just under them, the `support` further back, in the ratios 0.8, 0.7 and 0.5. The track that needs the most fader ends at 0.8 and the others come down under it. Tracks named in `tracks` only, or every track; muted tracks, tracks that stay silent, signal tracks and tracks without clips are left alone, and solo is ignored. The call returns at once with `running` true: wait for the `tracks.listening` event that says `finished`, or ask `tracks.listening` until it does, which then lists what was heard and where each fader went. The faders move in one undo step ("Levels by listening") and `track.changed` is sent for each when the listen ends; a second listen of the same song moves nothing. With `marker` only that section is heard, which is quicker and balances the tracks as they sound there (a chorus, where everyone plays, says more than a whole song with a long quiet intro); tracks without a clip in the section keep their faders. In the app it is Set levels by listening on a track header's menu, and Set levels by listening to this section on a marker's. Refused when fewer than two tracks have clips, and while an export or another listen runs.
         * Errors: NotFound, InvalidValue.
         */
        levelByListening: (params) => this.caller.call("tracks.levelByListening", params ?? {}),
        /**
         * Get the progress and the result of the current or last listen for levels.
         * What `tracks.levelByListening` is doing or did: `running` with its `progress` while the song is rendered, then `finished` with the `tracks` that were heard, each with its `role`, its `loudness` before the fader, the `gain` its fader was put at and whether that `changed` it. `error` says why a listen ended without a balance (fewer than two tracks made a sound).
         */
        listening: () => this.caller.call("tracks.listening", {}),
        /**
         * Choose a track's inputs.
         * Errors: NotFound, ShowLocked.
         */
        setInput: (params) => this.caller.call("tracks.setInput", params ?? {}),
        /**
         * Send a track's MIDI to an external synth or another program.
         * The track's notes and controllers (from its clips and the live input it monitors) go to the named MIDI output as well as to its instrument, sample-accurate within each audio block. Empty its instrument slot to hear only the external synth. A note-off goes out only for a note that was sent, and changing or clearing the output ends notes left sounding on the old one. The host opens the output by name; when no output has that name nothing is sent. One undo step.
         * Errors: NotFound, ShowLocked.
         */
        setMidiOutput: (params) => this.caller.call("tracks.setMidiOutput", params ?? {}),
        /**
         * Play a note into a track now, as a keyboard would: for screen keyboards, phones, panels and agents.
         * The note goes to the track's MIDI effects and instrument at once, whether or not the track is armed. Velocity 0 releases it, so send one call to press and one to let go. While the transport is recording on an armed track the note goes into the take; otherwise it is remembered and clips.capture can make a clip of it afterwards. For pads of a drum rack by pad number, see drums.hit.
         * Errors: NotFound, InvalidValue.
         */
        playNote: (params) => this.caller.call("tracks.playNote", params ?? {}),
    };
    slots = {
        /**
         * Put an instrument or effect in a track's slot, or empty it.
         * Loading happens in the background while audio keeps playing; the old processor crossfades into the new one. The result says loading is under way; slot.changed reports when it is done, and session.error if it failed. Faust needs the "faust" capability, plugins the "plugins" capability (see session.hello). This is how every instrument (slot 0) and audio effect (slot 1 and up) is used, on any track: a new sound is a module for a slot, never a new track kind.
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
         * Pull a MIDI clip's notes toward the grid.
         * Moves note starts (and ends, when asked) toward the nearest grid line. Grid lines count from quarter 0 of the track's clock, so a clip that starts off the grid still lands on the timeline's grid. One undo step ("Quantize"); nothing is recorded when no note moves. This edits the notes; a track's swing (tracks.update) only changes how they play.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        quantize: (params) => this.caller.call("clips.quantize", params ?? {}),
        /**
         * Slide each note of a MIDI clip into the note after it.
         * Gives each note a bend of its own (note expression, MPE) over its last `glide` quarters, at most its second half, that lands on the pitch of the note that follows, the way a singer or a fretless bass joins two notes. The note that follows is the next to start among the chosen notes, as this one ends or up to a sixteenth after; of several starting together, the nearest in pitch. A note's earlier bend is replaced; notes with nothing to slide to are left alone. One undo step ("Glide"); nothing is recorded when no note changes.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        glide: (params) => this.caller.call("clips.glide", params ?? {}),
        /**
         * Make each note of a MIDI clip last until the next one starts.
         * Sets each note's length so it ends where the next note starts (the next start after its own among the notes looked at), so a line has no gaps and no overlaps. Notes of a chord all reach the next start; the last notes keep their length. One undo step ("Legato"); nothing is recorded when no note changes.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        legato: (params) => this.caller.call("clips.legato", params ?? {}),
        /**
         * Write the chords along a track's clock into a new MIDI clip on the track.
         * Turns the chord lane into something to hear and edit. `part` picks what is written: `chords` plays every tone of each chord in one register (F3 up to E4), so one chord leads to the next with little movement; `bass` plays the root, or the bass note of a slash chord, low; `arpeggio` plays the tones from middle C up, one after another in eighths. Five more give the part a rhythm, counted from where each chord starts: `stabs` plays the chord short on every quarter, `offbeat` on the eighth between quarters, `strum` strums it like a rhythm guitar (down on beats 1, 2 and 4 of each four quarters counted from the bar line, up on the eighths between: down, down up, up down up; the up strokes are softer and take the top three notes, and each stroke is spread a little from note to note), `bassEighths` the bass note in eighths, `bassFifths` the bass note and the fifth above it turn about, in quarters, `bassOctaves` the bass note in eighths, low on each quarter and an octave up on the eighth after it, and `bassWalk` walks up the chord in quarters (root, third, fifth, then its seventh or sixth) and steps to a semitone from the next chord's bass note on the last quarter before it. In 6/8, 9/8 and 12/8, where the beat is a dotted quarter, these parts count in those beats: `stabs`, `bassFifths` and `bassWalk` land on each beat, `offbeat` and the upper octave of `bassOctaves` on the two eighths after it, and `strum` goes down on each beat and up on its last eighth; the `melody` uses rhythms of dotted beats. `melody` sketches a tune above the chords in four-bar phrases: long notes on tones of the chord, short ones stepping between them through the clock's key (through the chord when there is no key), and each phrase ending on its chord's root; the same chords always give the same tune, so treat it as a first draft to edit. `bassKick` locks the bass to the kick drum: a bass note of the chord in force on every kick (note 36 or 35) that the drum tracks on the same clock play in the stretch, each held until the next kick or for a quarter; it is refused when no kick plays there. `pedal` holds one low note under every chord, the note a bass or an organ keeps while the harmony moves above it: the first note of the clock's key, or the root of the first chord when the clock has no key, struck again where each chord starts. `line` writes one long note a chord, the slow inner line a string or pad voice plays: the chord's third or its seventh (the sixth or the fifth when it has no seventh), whichever is nearest the note before, so it moves by a step or holds a shared tone (Dm7 G7 Cmaj7 gives F, F, E). `answer` writes an answering line: wherever the highest other pitched part on the clock rests for a quarter or more after its first note, or holds one note for close to two quarters or longer (then from an eighth after that note starts), a short phrase of up to four eighth notes climbs the chord in force from G3 and holds its last note, leaving an eighth free before that part comes back in; it is refused when no other part plays in the stretch or when that part never rests for a beat or holds a long note. `harmony` writes a second voice under that same highest part: a note for each of its notes, with the same start and length, on the nearest tone of the chord in force a minor third to a major sixth below, a little softer; it is refused when no other part plays in the stretch. A chord that lasts longer than a bar is played again at each bar, and a stretch with no chord stays empty. The clip is named after the part and takes one undo step. The notes are ordinary notes: change them, or run the other note tools on them.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        fromChords: (params) => this.caller.call("clips.fromChords", params ?? {}),
        /**
         * Write a part from a clock's chords on every empty track that follows it.
         * A chord chart to a playable sketch in one call, and one undo step. Among the tracks that follow the clock and hold MIDI clips, each one with no clip in the stretch gets a part: the track with `bass` in its name a bass line of roots and fifths (`bassFifths`), the other pitched tracks a part each by name (Keys, Piano or Chords block `chords`, or a Pad, Organ, Strings or Choir when no such track is there; Arp, Pluck, Harp or Kalimba an `arpeggio`; Lead, Melody, Flute or Voice a `melody` sketch; Guitar, Strum, Ukulele or Banjo strummed chords (`strum`); a Pad, Organ, Strings or Choir beside a chord track a slow `line`), and up to three tracks whose names say nothing the chords, arpeggio and melody still free, in track order, and the first drum track (a trigger track, a MIDI track with the Drum Machine, or one with Drum, Kit, Perc or Beat in its name) a stock beat as a pattern clip (`beat`; the Backbeat unless `beat` names another). A track that already has a clip in the stretch is left alone, so calling it again fills only what is still empty. The parts are those of `clips.fromChords`; the clips are ordinary clips to edit afterwards.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        partsFromChords: (params) => this.caller.call("clips.partsFromChords", params ?? {}),
        /**
         * End the song: one last held chord on every track that plays.
         * A sketch that just stops sounds unfinished. This writes an ending at the bar line after the last MIDI clip on the clock: every track that follows the clock and has MIDI clips gets one more clip, `bars` long. Pitched tracks strike the home chord once and hold it (`chord`), a part whose notes lie low holds the chord's root (`bass`), and drum tracks (trigger tracks, tracks with the Drum Machine, and tracks with Drum, Kit, Perc or Beat in their name) play one kick with a crash on the downbeat (`hit`, a pattern clip one bar long). The home chord is the tonic chord of the clock's key at that place; without a key it is the first chord on the chord lane. One undo step. The clips are named Ending and are ordinary clips to edit.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        addEnding: (params) => this.caller.call("clips.addEnding", params ?? {}),
        /**
         * Start the song with a count-in on the drum track.
         * One or two bars of the clock's first meter are inserted at the very start, so every clip, marker, chord, key change and automation point of the project moves later by that much, and the first drum track on the clock (a trigger track, a MIDI track with the Drum Machine, or one with Drum, Kit, Perc or Beat in its name) gets a clip named `Count-in` there, written as a pattern: rim clicks on every beat, or over two bars on every other beat and then on every beat ("one, two, one two three four"). The beats are the meter's own: three in 3/4, seven eighths in 7/8, the dotted beats of 9/8 and 12/8; in 6/8 one bar counts the six eighths and two bars the two dotted beats, then the eighths. It is an ordinary pattern clip to edit or mute afterwards. Refused when the clock has no drum track. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        addCountIn: (params) => this.caller.call("clips.addCountIn", params ?? {}),
        /**
         * Move the notes of a MIDI clip up or down.
         * Moves each note steps up (down when negative). A step is a semitone, or with inKey the next note of the key the track's clock is in where the clip starts (clocks.setKey); a note outside the key then counts from the key's nearest note, so a line moved in key stays in key. A note that would leave the 128 MIDI notes stays where it is. One undo step ("Transpose"); nothing is recorded when no note changes.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        transpose: (params) => this.caller.call("clips.transpose", params ?? {}),
        /**
         * Play a MIDI clip's notes backwards, or turn them upside down.
         * With axis `time` the notes play backwards within the stretch they cover, from the first start to the last end; each keeps its length, and a note's own expression runs backwards with it. With axis `pitch` the line turns upside down around the middle of its lowest and highest notes, so it stays in the same range. One undo step ("Reverse" or "Invert"). Returns how many notes changed and the clip.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        mirror: (params) => this.caller.call("clips.mirror", params ?? {}),
        /**
         * Divide a MIDI clip's notes into equal parts.
         * Each note becomes `parts` notes of equal length filling the same time, so a held hi-hat becomes a roll and a long chord becomes a pulse. The pieces keep the note's pitch, velocity and chance; a note's own expression is dropped. A note whose pieces would be shorter than 1/64 of a quarter is left whole. Indices of notes change afterwards: read them from the returned clip. One undo step ("Divide notes").
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        divideNotes: (params) => this.caller.call("clips.divideNotes", params ?? {}),
        /**
         * Join a MIDI clip's touching notes of the same pitch into one.
         * Notes of one pitch that touch or overlap become a single note from the first start to the last end, with the first one's velocity, chance and expression. It undoes `clips.divideNotes` and clears doubled notes left by recording over a part. Indices of notes change afterwards: read them from the returned clip. One undo step ("Join notes").
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        joinNotes: (params) => this.caller.call("clips.joinNotes", params ?? {}),
        /**
         * Keep only the top or the bottom line of a MIDI clip's notes.
         * Takes one line out of a part played in chords: the top line is the melody, the bottom line the bass. A note goes when another of the notes worked on sounds together with it and is higher (`top`) or lower (`bottom`); notes sounding alone stay. Duplicate the clip to another track first to give the line an instrument of its own and keep the chords. Indices of notes change afterwards: read them from the returned clip. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        keepLine: (params) => this.caller.call("clips.keepLine", params ?? {}),
        /**
         * Thin a MIDI clip's notes out: every other one, or only those on the beat.
         * `everyOther` takes the notes (or `notes`) place by place, where notes starting within 1/64 of a quarter of each other are one place so a chord stays whole, and removes every second place; the first stays. `onBeats` removes every note that does not start within 1/32 of a whole quarter of the track's clock. `oddBars` keeps the notes that start in the first, third, fifth bar counted from the clip's start (in bars of the meter there) and `evenBars` those in the bars between: two copies of a part thinned the two ways, on two tracks, answer each other. Use it for a sparser copy of a busy part: a breakdown, a half-time hat. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        thin: (params) => this.caller.call("clips.thin", params ?? {}),
        /**
         * Bring a MIDI clip's notes into a range of pitches by octaves.
         * Each note (or each of `notes`) below `low` goes up by octaves until it is in the range, and each above `high` comes down; notes inside it stay. The note names do not change, so a part written for one instrument fits another: a bass line folded into 28 to 43 (E1 to G2), a tune folded into a kalimba's two octaves. The range has to span 11 semitones or more so every note name has a place. One undo step. Middle C is 60.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        foldNotes: (params) => this.caller.call("clips.foldNotes", params ?? {}),
        /**
         * Play a MIDI clip in the rhythm of another clip.
         * The clip keeps its pitches where they sound and takes its note starts, lengths and velocities from the clip named in `rhythm`: these chords in that groove. The rhythm clip is read as it is heard (loops unrolled) and repeated end to end over this clip's length; its notes that start together count as one place, with the longest length and the loudest velocity among them. At each place the pitches sounding in this clip there are played; in a gap, those that started last before it. The rhythm clip can be on any track, so a drum clip gives its hits and a bass line its pushes, and it is not changed. One undo step. Refused when either clip has no notes or both names are the same clip.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        applyRhythm: (params) => this.caller.call("clips.applyRhythm", params ?? {}),
        /**
         * Say what a MIDI clip plays in a few facts: range, voices, grid, chords, key.
         * For a script or an agent that wants to know what a clip plays without reading every note. It looks at the notes as they are heard (a looped clip unrolled over its length) and returns how many there are, how many bars the clip lasts, the lowest and highest pitch, how many notes sound together at most (`voices`: 1 is a single line), and `grid`: the coarsest of 4, 2, 1, 0.5, 0.25 and 0.125 quarters that every note starts on, or null when the notes fit none of them (played freely, swung or in triplets). For a pitched part it adds the chords the clip plays in order (as `clocks.chordsFromClip` would write them), the key its notes point to (null when they are too few to tell) and `outsideKey`: the percent of its note time outside the key of the track's clock at the clip's start, null when the clock has no key. A clip on a drum track has `drums` true and leaves those three out (empty, null, null). `text` says the same in a sentence or two. Read-only; it never changes anything.
         * Errors: NotFound, InvalidValue.
         */
        describe: (params) => this.caller.call("clips.describe", params ?? {}),
        /**
         * Rotate a MIDI clip's notes: all start later or earlier, and those pushed off one end come round to the other.
         * Every note (or each of `notes`) starts `by` quarters later, or earlier when `by` is negative, and a note pushed past the end of the clip's content (its loop, when it loops) comes round to the front. The pattern keeps its length and its notes while its downbeat moves: a hat pattern turned by a sixteenth, a riff that starts on its second beat. A note that would pass the end is cut there. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        rotate: (params) => this.caller.call("clips.rotate", params ?? {}),
        /**
         * Fit a MIDI clip's notes to the chords along its track's clock.
         * Each note moves to the nearest tone of the chord in force where the note starts, on the clock the clip's track follows (ties go down; a slash chord's bass note counts as a tone). A melody or a bass line written over one progression is made to fit another this way. Notes before the first chord and under `N.C.` stay. The Scale MIDI effect does the same to notes as they are played; this writes it into the clip. One undo step. Refused when the clock has no chords.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        fitToChords: (params) => this.caller.call("clips.fitToChords", params ?? {}),
        /**
         * Chord inversion: turn the chords of a MIDI clip into their next shape up or down.
         * In each chord (notes that start within an eighth of a quarter of one another, two or more of them), `up` lifts the lowest note by octaves until it sits on top, and `down` drops the highest note under the rest: the same chord in another shape, a little higher or lower. Call it again for the next inversion. `smooth` leads one chord into the next: each note of a chord goes to the octave nearest the middle of the chord before it (the first chord stays), so the chords sit close together. `open` spreads each chord of three or more pitches by dropping the second note from the top an octave (a drop 2 voicing), and `close` gathers each chord into the octave above its lowest note; neither moves a note onto a pitch the chord already holds. Single notes stay, and so does a note that would leave the MIDI range. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        turnChords: (params) => this.caller.call("clips.turnChords", params ?? {}),
        /**
         * Arpeggiate: play the chords of a MIDI clip one note at a time.
         * Each chord (notes that start within an eighth of a quarter of one another, two or more pitches) is replaced by single notes, one every `step` quarters from the chord's start to where its longest note ends, going round the chord's pitches `up`, `down`, or up and back (`upDown`, the top and bottom not repeated). Each note takes the velocity of the chord's note of that pitch; note expression on the chord is dropped. Single notes stay, and so does a chord too short for two steps. The notes that stay come first in the clip's list, then the new ones in time order, so indices into the notes change. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        arpeggiate: (params) => this.caller.call("clips.arpeggiate", params ?? {}),
        /**
         * Add a harmony: a second note with each note of a MIDI clip, a third, a sixth or an octave away.
         * For each note a new note is added that starts and ends with it, a little softer. Thirds and sixths are counted in the key of the track's clock where the clip starts, so they are major or minor as the key asks and a note outside the key counts from the scale note nearest to it; they are refused when the clock has no key there. Octaves need no key. A note whose harmony would leave the MIDI range, or that already has a note there, gets none. The new notes follow the old ones in the clip's list, so indices of the old notes hold. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        harmonize: (params) => this.caller.call("clips.harmonize", params ?? {}),
        /**
         * Echo a MIDI clip's notes: each one again and again, softer every time.
         * After each note (or each of `notes`) come `repeats` copies, `step` quarters apart, each `decay` times as loud as the one before, like a delay written into the notes so each echo can be moved or removed. A copy that would start at or after the end of the clip's content (the loop, when the clip loops) is left out, and so is one that would start where a note of its pitch already starts. The new notes follow the old ones in the list. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        echo: (params) => this.caller.call("clips.echo", params ?? {}),
        /**
         * Make a MIDI clip's notes shorter or longer, or all one length.
         * Give `scale` to multiply each note's length (0.5 is staccato, 2 twice as long) or `length` to give every note that many quarters; exactly one of them. Starts stay where they are. Lengths are kept from 1/64 of a quarter up. One undo step ("Note lengths").
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setNoteLengths: (params) => this.caller.call("clips.setNoteLengths", params ?? {}),
        /**
         * Make a MIDI clip's notes louder or softer, or shape them into a crescendo.
         * Without `from` and `to`, each note's velocity becomes velocity x `scale` + `offset`. With both, the notes go in a straight line from `from` at the first note to `to` at the last: a crescendo, its opposite, or one level for all when the two are equal. Velocities stay from 0.01 to 1. One undo step ("Velocity"). Returns how many notes changed and the clip. With `accent` the notes on the beat (or on the first beat of each bar, with `accentOn` `bar`) get louder and the rest a little softer, which gives a flat part a pulse.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setVelocities: (params) => this.caller.call("clips.setVelocities", params ?? {}),
        /**
         * Play a MIDI clip's notes at half speed, double speed or anything between.
         * Makes notes last factor times as long and sit factor times as far apart: 2 is half speed, 0.5 double speed. Without notes the whole clip is stretched (its notes, controller points, length, loop and offset), so it plays the same music in factor times the time; clips after it on the lane are not moved. With notes only those move, measured from the earliest of them, and the clip grows to the next quarter that holds them if they pass its end. One undo step ("Change speed").
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        scaleNotes: (params) => this.caller.call("clips.scaleNotes", params ?? {}),
        /**
         * Make a MIDI clip twice as long by writing what it plays a second time.
         * Copies the clip's notes and controller points one content length later and doubles the clip, so it sounds the same as before, twice, and the second half is there to vary: a one-bar beat becomes a two-bar beat with a different ending. The content is the clip's loop when it loops (the loop doubles; the clip grows only when it showed exactly one pass), else the part the clip shows (the clip doubles). A clip after it on the lane is pushed along. A pattern clip is refused: double its text instead. One undo step ("Double clip").
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        double: (params) => this.caller.call("clips.double", params ?? {}),
        /**
         * Loosen the timing and velocity of a MIDI clip's notes.
         * Moves each note's start a little earlier or later and its velocity a little up or down, by chance, so a line drawn on the grid sounds played. Starts never go below 0 and velocities stay from 0.05 to 1. Give `seed` to get the same result every time; without it every call differs. One undo step ("Humanize").
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        humanize: (params) => this.caller.call("clips.humanize", params ?? {}),
        /**
         * Strum the chords of a MIDI clip.
         * Where two or more notes start together, each starts `step` quarters after the one below it (above it with `down`), the way a hand crosses the strings. The notes still end where they ended, and none is made shorter than `step`. Single notes are left alone. One undo step ("Strum"); nothing is recorded when there are no chords.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        strum: (params) => this.caller.call("clips.strum", params ?? {}),
        /**
         * Move a clip.
         * A clip dropped inside an earlier clip on its lane lands at that clip's end. Clips on one lane never overlap: if the edit would make them, the clip that starts later moves later and the ones after it ripple along, in the same undo step. Undoable.
         * Errors: NotFound, ShowLocked.
         */
        move: (params) => this.caller.call("clips.move", params ?? {}),
        /**
         * Change a MIDI clip's length.
         * Clips on one lane never overlap: if the edit would make them, the clip that starts later moves later and the ones after it ripple along, in the same undo step. Undoable.
         * Errors: NotFound, ShowLocked.
         */
        setLength: (params) => this.caller.call("clips.setLength", params ?? {}),
        /**
         * Remove a clip.
         * Errors: NotFound, ShowLocked.
         */
        remove: (params) => this.caller.call("clips.remove", params ?? {}),
        /**
         * Trim a clip to a new start and end.
         * Positions are quarters on the track's clock. The sound stays where it was in time: trimming the front cuts it away instead of sliding it. A start moved earlier stops at the end of the clip before it on the lane. Clips on one lane never overlap: if the edit would make them, the clip that starts later moves later and the ones after it ripple along, in the same undo step. Undoable.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        trim: (params) => this.caller.call("clips.trim", params ?? {}),
        /**
         * Split a clip in two.
         * The left piece keeps the clip's id. Undoable.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        split: (params) => this.caller.call("clips.split", params ?? {}),
        /**
         * Put clips of one track in a new order.
         * The clips play in the order they are named, across the stretch they occupy now: the first starts where the earliest of them starts, each follows the one before, and the gaps between them stay where they were. Use it after `clips.slice` to rearrange a part bar by bar. The clips must be on one lane with no other clip of that lane among them. Automation does not move. One undo step; nothing is recorded when they are already in that order.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        arrange: (params) => this.caller.call("clips.arrange", params ?? {}),
        /**
         * Split clips at moments in time, across tracks.
         * Cuts each clip at each time (seconds from the start of the timeline) that falls inside it, so clips on tracks with different clocks are cut at the same moment. Name the clips, or tracks to cut every clip on them. The left piece of each cut keeps the clip's id. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        splitAt: (params) => this.caller.call("clips.splitAt", params ?? {}),
        /**
         * Crop clips to a stretch of time, across tracks.
         * Trims each clip to the part of it between two times (seconds from the start of the timeline), so clips on tracks with different clocks are cropped to the same stretch. What is left stays where it was. A clip wholly outside the stretch, or wholly inside it, is left alone. Name the clips, or tracks to crop every clip on them. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        crop: (params) => this.caller.call("clips.crop", params ?? {}),
        /**
         * Empty a stretch of time on some tracks or on all of them, leaving a gap.
         * Clips are cut at the edges of the stretch and the pieces inside are removed. Nothing moves, so what comes after stays in time: use it to drop the drums for two bars or to make a break. It is the opposite of `clips.crop`, and unlike `project.deleteTime` it closes no gap and leaves automation, markers and chords alone. With no `tracks`, every track is cleared. One undo step; nothing is recorded when the stretch is already empty.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        clear: (params) => this.caller.call("clips.clear", params ?? {}),
        /**
         * Link clips so they share their content.
         * Linked MIDI clips hold one set of notes, controller points and loop length between them: an edit to any of them, by any method, is an edit to all, on any track. Each keeps its own place, length, offset, name and mute. Audio clips that play the same file link too: they share their gain and gain envelope, and each keeps its own trim, fades, speed and warp markers. A link holds MIDI clips or audio clips, not both. The first clip listed gives its content to the others. If one of the clips is already linked, the rest join its link. Copies and split pieces of a linked clip stay linked; an audio clip that is reversed leaves its link. Linked clips carry the same `link` id in `state.get`. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        link: (params) => this.caller.call("clips.link", params ?? {}),
        /**
         * Unlink clips so each keeps its own content.
         * Each listed clip leaves its link with the notes (or, for an audio clip, the gain and envelope) it has now and is edited on its own from here on. When that leaves one clip in a link, it is unlinked too. Clips that are not linked are left alone. One undo step.
         * Errors: NotFound, ShowLocked.
         */
        unlink: (params) => this.caller.call("clips.unlink", params ?? {}),
        /**
         * Make a clip of what was just played, without having recorded it.
         * Every MIDI track remembers what it heard while it was not recording: its MIDI input while it is monitored, and notes played with tracks.playNote. This makes a MIDI clip of the last phrase (everything since the last silence of ten seconds, locate, or start or stop of the transport) on one track, or on every track that heard something, and forgets it. Played while the transport ran, the notes land where they sounded and the clip starts on the bar line before them. Played with the transport stopped, the first note starts the clip at the bar the playhead is in and the rest follow at the clock's tempo. Controllers and each note's own expression (MPE) come along. The clip goes on a lane of its own where it would cover another. One undo step. Error 1004 when nothing was played.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        capture: (params) => this.caller.call("clips.capture", params ?? {}),
        /**
         * Join clips on a track into one.
         * Makes one clip from the first start to the last end that sounds like the clips did. MIDI clips merge their notes and controllers as heard (windows, loops and cut notes applied). Audio clips are rendered, with their gain, envelopes and fades, to a new file; gaps become silence and overlaps mix. The clips must be of one type; muted takes are refused. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        join: (params) => this.caller.call("clips.join", params ?? {}),
        /**
         * Copy a clip to another place on its track.
         * Undoable.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        duplicate: (params) => this.caller.call("clips.duplicate", params ?? {}),
        /**
         * Repeat a clip: copies one after another from its end, a number of them or up to a time.
         * Puts copies of the clip on its track, the first starting where the clip ends and each next one where the last ends, like Duplicate after done several times. With `times`, that many copies; a clip already there is pushed along, as with any clip put on top of another. With `until` or `toEnd`, as many copies as it takes to reach that time (256 at most), the last one cut short to end there; the next clip on the clip's lane is a wall, and the copies stop at it. Give at most one of `times`, `until` and `toEnd`. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        repeat: (params) => this.caller.call("clips.repeat", params ?? {}),
        /**
         * Loop the start of a clip's content.
         * Content [0, loop) repeats for as long as the clip lasts. MIDI clips and audio clips that follow the tempo. Undoable.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setLoop: (params) => this.caller.call("clips.setLoop", params ?? {}),
        /**
         * Write a MIDI clip as a text pattern.
         * Turns a line of mini-notation, as live coders write it, into the clip's notes: `bd*2 [~ sn] hh*4`, `c4 e4 <g4 b4>`, `[c4,e4,g4] ~ c4'min7`, `bd(3,8) hh?`, `{bd sn hh}%4`. The text describes one cycle and its steps share the cycle equally. Words are drum names (bd, sn, hh, oh, cp, rim, lt, mt, ht, cr, rd, cb), note names (c4 is note 60; no octave means 4) note numbers, or steps of the clock's key (`s1 s3 s5`; `s1'` is the key's own chord on that step, `s5'7` its seventh; C major with no key). Patterns in steps are read again when the key changes. `~` is a rest, `[a b]` fits several steps into one, `a,b` plays together, `<a b>` takes turns each cycle, `a|b` takes one of them each cycle by chance (fixed when the text is read; eight cycles are written), `a*2` plays twice as fast, `a/2` half as fast, `a(3,8)` spreads 3 hits over 8 steps, `a?` plays half the time, `a^` is an accent and `a^0.4` a velocity, `a@3` lasts three steps, `a!3` repeats, `_` holds the step before. The clip's notes are replaced and it loops over as many cycles as the pattern needs to come round (at most 64). The clip keeps the text until its notes are edited another way. An empty pattern turns it back into an ordinary clip and keeps the notes. Runs when called, as an edit: nothing is evaluated while audio plays. Undoable. A pattern that cannot be read is error 1004 with `data.at`, the character it went wrong at.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setPattern: (params) => this.caller.call("clips.setPattern", params ?? {}),
        /**
         * Set an audio clip's fade-in and fade-out.
         * Equal-power fades, in seconds. Undoable.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setFades: (params) => this.caller.call("clips.setFades", params ?? {}),
        /**
         * Crossfade an audio clip into the clip that follows it.
         * For an audio clip that plays at its own speed, with another audio clip starting exactly where it ends on the same lane (the two halves of a split, for example). The clip plays `seconds` more of its source past its end while it fades out, and the next clip fades in over the same time, both equal power, so the level holds across the join. The length is shortened to the source left after the clip's end and to the next clip's length. 0 removes the crossfade. It goes away by itself when an edit parts the two clips. Clips that follow the tempo are refused for now. Undoable.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        crossfade: (params) => this.caller.call("clips.crossfade", params ?? {}),
        /**
         * Set an audio clip's warp markers.
         * Replaces all of the clip's warp markers; an empty list removes them. Each marker pins a moment of the audio file to a content quarter, and the audio between two markers is stretched evenly, so a late hit can be pulled onto the beat without cutting the clip. Before the first marker and after the last the clip runs at its source tempo. A clip playing at its own speed starts following the tempo (sounding the same at today's tempo). Refused when two markers cross, lie outside the file, or stretch the audio by more than 8 times. Undoable.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setWarp: (params) => this.caller.call("clips.setWarp", params ?? {}),
        /**
         * Quantize audio: pull the hits of an audio clip onto the grid.
         * Finds where sounds start in the clip (as clips.transients does), puts a warp marker on each, and moves each toward the nearest grid line of the timeline. The clip's ends stay where they are. Replaces the clip's warp markers; a clip at its own speed starts following the tempo. Hits that would need an extreme stretch are left alone. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        warpToGrid: (params) => this.caller.call("clips.warpToGrid", params ?? {}),
        /**
         * Set a clip's gain.
         * Audio clips. Undoable.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setGain: (params) => this.caller.call("clips.setGain", params ?? {}),
        /**
         * Make an audio clip follow the track's tempo, or play at its own speed.
         * Following the tempo time-stretches the sound (pitch stays). The clip then has a length, offset and loop in quarters like a MIDI clip. Undoable.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setFollowTempo: (params) => this.caller.call("clips.setFollowTempo", params ?? {}),
        /**
         * Rename a clip.
         * Undoable.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        rename: (params) => this.caller.call("clips.rename", params ?? {}),
        /**
         * Mute or unmute a clip.
         * A muted clip stays where it is but isn't heard, like an unused take. Undoable.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setMuted: (params) => this.caller.call("clips.setMuted", params ?? {}),
        /**
         * Give a clip a colour of its own.
         * A clip is drawn in its track's colour until it has one of its own: one of the theme's six, 0 to 5, the ones clocks, groups and markers use. -1 takes it away. Handy for marking sections or takes. Copies and pieces split from the clip keep it. Undoable.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setColour: (params) => this.caller.call("clips.setColour", params ?? {}),
        /**
         * Move a clip to another lane.
         * Lanes are rows within one track, so takes can sit above each other. Muting decides what is heard. Clips on one lane never overlap: if the edit would make them, the clip that starts later moves later and the ones after it ripple along, in the same undo step. Undoable.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setLane: (params) => this.caller.call("clips.setLane", params ?? {}),
        /**
         * Choose which take is heard over a range (comping).
         * Makes the clip the one heard from start to end. Other clips of the same type (audio or MIDI) that overlap the range are split at its edges and their pieces inside are muted; the chosen clip is split the same way and its piece inside is unmuted. Leave out start and end for the whole clip. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        comp: (params) => this.caller.call("clips.comp", params ?? {}),
        /**
         * Replace an audio clip's gain envelope.
         * Points are placed by source time, so the shape stays on the sound when the clip is trimmed, split or stretched. An empty list makes the clip flat again. Undoable.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setEnvelope: (params) => this.caller.call("clips.setEnvelope", params ?? {}),
        /**
         * Play an audio clip backwards.
         * Writes a reversed copy of the source next to the project's audio and points the clip at it; the same stretch of sound plays in the same place, back to front. The envelope is mirrored with it. Undoable.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        reverse: (params) => this.caller.call("clips.reverse", params ?? {}),
        /**
         * Set an audio clip's gain so its loudest moment reaches a level.
         * Measures the loudest sample the clip plays (after its envelope) and sets the clip gain. The audio file is not changed. Undoable.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        normalize: (params) => this.caller.call("clips.normalize", params ?? {}),
        /**
         * Find where sounds start inside an audio clip.
         * Drum hits, plucks and note attacks, as quarters on the track's clock, at least 50 ms apart. Nothing within 10 ms of the clip start is listed. Nothing changes; use clips.slice to cut there.
         * Errors: NotFound, InvalidValue.
         */
        transients: (params) => this.caller.call("clips.transients", params ?? {}),
        /**
         * Write the notes heard in an audio clip as a MIDI clip.
         * Listens to an audio clip and adds a MIDI clip with what it hears, at the same place and of the same length. Mode melody follows one note at a time (a voice, a bass, a lead; about 40 Hz to 1500 Hz; chords are not understood). Mode expressive is melody that also gives each note the pitch movement heard inside it (vibrato, a scoop, drift) as the note's own bend, as an MPE controller would have played it, and joins two notes connected by a slide into one bent note. Mode drums turns each hit into a kick (note 36), snare (38) or closed hi-hat (42) by where its energy sits, an open hi-hat (46) or crash cymbal (49) when a bright hit rings on, or a low, mid or high tom (45, 47, 50) when it rings at a clear pitch. The notes go on toTrack, or on a new track when it is left out: a MIDI track for a melody (expressive too), a trigger track with the Drum Machine for drums. The audio clip stays as it is. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        toMidi: (params) => this.caller.call("clips.toMidi", params ?? {}),
        /**
         * Put each pitch of a MIDI clip on a track of its own.
         * For every pitch in the clip a copy of the clip's track is made right below it, with its sounds, settings and mix strip and without its clips, named after the track and the note (`Drums C1`), the highest pitch on top. Each gets a clip in the same place holding that pitch's notes as they are heard (loops unrolled). The clip itself stays where it is, so mute or remove it once the new tracks play. Use it to give the kick, the snare and the hats of one drum clip their own tracks and strips. Refused when the clip's notes are all of one pitch or of more than 16. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        toTracksByPitch: (params) => this.caller.call("clips.toTracksByPitch", params ?? {}),
        /**
         * Split a part into a call and an answer on two tracks.
         * A copy of the clip's track is made right below it, with its sounds, settings and mix strip and without its clips, named after the track (`Lead answer`). The two then trade phrases of `bars` bars, counted from the clip's start: the clip keeps what it plays in the first, third and fifth phrase, and the new track gets a clip in the same place with the phrases between. Both hold the notes as they were heard (loops unrolled; a linked clip is unlinked and a clip written as a pattern becomes plain notes). Give the new track another instrument, an octave (`tracks.transpose`) or a place in the stereo field and one line becomes a conversation. Refused when `bars` is not 1, 2 or 4 or when one side would be left with no notes. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        callAndAnswer: (params) => this.caller.call("clips.callAndAnswer", params ?? {}),
        /**
         * Keep a Looper's loop as an audio clip.
         * Writes what the built-in Looper in a track's slot holds to a WAV file in the project's audio folder and adds it as an audio clip: on toTrack, or on the looper's own track when that is an audio track, or else on a new audio track beside it. The clip starts at start, or at the bar line at or before the playhead, is as long as the loop and follows the tempo from the tempo it was looped at. The looper keeps its loop and goes on playing; stop or clear it yourself (its mode and clear parameters). Refused while the loop's first pass is still being recorded. One undo step. See docs/LOOPER.md.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        fromLooper: (params) => this.caller.call("clips.fromLooper", params ?? {}),
        /**
         * Cut a clip into pieces.
         * Splits at each position in `at` that is inside the clip. With `bars`, at each bar line inside it, following meter changes. With `every`, every so many quarters, counted from the bar line before the clip so the cuts sit on the grid (`1` is quarter notes, `0.5` eighths). With none of them, at the transients clips.transients finds. Give at most one of `at`, `bars` and `every`. The pieces come back left to right and the first keeps the clip's id. One undo step for the whole slice. Use the grid to rearrange a part bar by bar or to chop a loop into steps.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        slice: (params) => this.caller.call("clips.slice", params ?? {}),
        /**
         * Read an audio clip's waveform for drawing.
         * The lowest and highest sample of each of `points` equal pieces of the source (all channels together). Nothing changes.
         * Errors: NotFound, InvalidValue.
         */
        peaks: (params) => this.caller.call("clips.peaks", params ?? {}),
        /**
         * Replace a MIDI clip's controller points: CCs, pitch bend and pressure.
         * Each point sends one MIDI message when the clip plays it (at the same moment, before any note that starts there). Loops and offsets apply as for notes. Undoable.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setControls: (params) => this.caller.call("clips.setControls", params ?? {}),
    };
    mixer = {
        /**
         * Get the groups, the mix outputs and the delay the mix adds.
         */
        get: () => this.caller.call("mixer.get", {}),
        /**
         * Add a group with no children (a return for sends): it sums whatever is routed or sent to it and goes to the main group. Same as mixer.addGroup with kind sum.
         * Errors: Limit, ShowLocked.
         */
        addBus: (params) => this.caller.call("mixer.addBus", params ?? {}),
        /**
         * Remove a group (same as mixer.removeGroup): its children move to where it went; sends to it turn off.
         * Errors: NotFound, ShowLocked.
         */
        removeBus: (params) => this.caller.call("mixer.removeBus", params ?? {}),
        /**
         * Change a bus's settings. Only the settings you pass change.
         * Errors: NotFound.
         */
        updateBus: (params) => this.caller.call("mixer.updateBus", params ?? {}),
        /**
         * Put an effect in one of a bus's insert slots, or empty it.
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
         * Send a track or group somewhere: into a group, to a pair of outputs, or nowhere. This is how strips move between groups.
         * A group cannot go into itself or into a group inside it.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setOutput: (params) => this.caller.call("mixer.setOutput", params ?? {}),
        /**
         * Choose which pair of outputs is "the mix": what the loudness meter measures and what export renders as the mix.
         * Errors: InvalidValue, ShowLocked.
         */
        setMixTarget: (params) => this.caller.call("mixer.setMixTarget", params ?? {}),
        /**
         * Set one of a track's four sends: a copy of its audio at some level to a bus.
         * Errors: NotFound.
         */
        setSend: (params) => this.caller.call("mixer.setSend", params ?? {}),
        /**
         * Replace one automation lane of a track, a bus or the master bus.
         * Values between points ramp (bent by a point's curve) unless a point has step true. Before the first point the lane holds the first value, after the last the last value. Positions are quarters on the strip's clock (a track's own clock, or the group's clock). Any control a strip shows can have a lane (see AutomationTarget).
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
         * Read what the instrument or effect in a slot shows: its meters and positions, now.
         * Some devices show values that nobody sets: the Compressor's gain reduction, the Looper's place in its loop and the loop's length, the Tuner's note, cents and frequency. A Faust module gets one for every `hbargraph` or `vbargraph` it declares (a `[unit:dB]` in the label becomes the unit). Read it a few times a second to draw a meter. A device with nothing to show, and an empty slot, give an empty list. Plugins (AU, VST3, CLAP) have none.
         * Errors: NotFound.
         */
        readouts: (params) => this.caller.call("mixer.readouts", params ?? {}),
        /**
         * Set a parameter of the instrument or effect in a slot.
         * The value is kept with the project and set again when the slot reloads. An automation lane for the same parameter overrides it while automation is on.
         * Errors: NotFound.
         */
        setParameter: (params) => this.caller.call("mixer.setParameter", params ?? {}),
        /**
         * Put every parameter of the instrument or effect in a slot back to its default.
         * All of the device's parameters return to the values it starts with, as one undo step. Automation lanes and pinned controls stay; a lane still overrides its parameter while automation is on. Returns the parameters as they now stand.
         * Errors: NotFound.
         */
        resetParameters: (params) => this.caller.call("mixer.resetParameters", params ?? {}),
        /**
         * Move the knobs of the instrument or effect in a slot a random way from where they are.
         * Each parameter moves by at most amount of its knob's travel, up or down, as one undo step: a small amount gives a variation of the sound, 1 a new one. Left alone: parameters that pick one of a few things (switches and lists), and the ones that set how loud the device is or how much of it is heard (volume, level, gain, output, mix), so the level never jumps. With a seed the same call moves them the same way. Returns how many moved and the parameters as they now stand.
         * Errors: NotFound.
         */
        varyParameters: (params) => this.caller.call("mixer.varyParameters", params ?? {}),
        /**
         * List the presets of the sound module in a slot.
         * Presets are named sets of parameter values for a Faust or WebAssembly module. A module brings its own in a NAME.presets.json file beside it, and people save more with mixer.savePreset. A slot that holds something else (a built-in, a plugin, an empty slot) has none, and canSave is false for it. Sorted by name; a saved preset hides a module's preset of the same name.
         * Errors: NotFound.
         */
        presets: (params) => this.caller.call("mixer.presets", params ?? {}),
        /**
         * Set a slot's parameters from one of its presets.
         * Every parameter the preset names is set, and every other parameter of the module goes back to where the module starts, so a preset always gives the same sound. Values the module does not have are skipped. The whole change is one undo step. Read the new values with mixer.parameters. It can be called straight after slots.set, while the module is still loading: the values are kept with the slot and are there when the module arrives (`set` then counts the values kept). With amount under 1 the knobs go only part of the way, which makes a sound between the one you have and the preset; set then counts every parameter that was placed.
         * Errors: NotFound.
         */
        applyPreset: (params) => this.caller.call("mixer.applyPreset", params ?? {}),
        /**
         * Move a slot to the next or the previous of its presets.
         * Applies the preset after the one the sound is on (see `current` in mixer.presets), or the one before it with by -1, going round at the ends of the list. With the knobs somewhere of their own it starts at the first preset, or at the last with by -1. One undo step, like mixer.applyPreset. Made for a button on a controller or a key: stepping through the presets of a sound while it plays. A slot without presets is not found.
         * Errors: NotFound.
         */
        stepPreset: (params) => this.caller.call("mixer.stepPreset", params ?? {}),
        /**
         * Save a slot's parameter values as a preset.
         * Writes the current value of every parameter to a file in the presets folder of this computer (~/.signalbox/presets/MODULE/NAME.json), where every project finds it. Saving under a name that exists replaces that preset; a module's own presets are never changed, a saved one of the same name is shown instead. The name is also the file's name, so it cannot hold / \ : * ? " < > |.
         * Errors: NotFound, InvalidValue, Unavailable, Failed.
         */
        savePreset: (params) => this.caller.call("mixer.savePreset", params ?? {}),
        /**
         * Remove a preset someone saved.
         * Moves the preset's file to ~/.signalbox/removed, so a slip can be undone by moving it back. Presets that came with a module stay; if a saved preset was hiding one of those, the module's own shows again.
         * Errors: NotFound, InvalidValue.
         */
        removePreset: (params) => this.caller.call("mixer.removePreset", params ?? {}),
        /**
         * List a strip's controls: its faders, knobs and toggles, with their units and values.
         * Audio and MIDI tracks have gain (dB), pan, mute, solo and a knob per send in use; buses and master gain, pan and mute; VCA groups gain and mute. An extension's track kind declares its own list, and any parameter can be pinned.
         * Errors: NotFound.
         */
        controls: (params) => this.caller.call("mixer.controls", params ?? {}),
        /**
         * Move a control. Follows link groups; undoable; values outside the range are clamped.
         * Errors: NotFound, InvalidValue.
         */
        setControl: (params) => this.caller.call("mixer.setControl", params ?? {}),
        /**
         * Add a control to a strip: a knob for any parameter of its instruments and effects, or any target.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        pinControl: (params) => this.caller.call("mixer.pinControl", params ?? {}),
        /**
         * Remove a pinned control.
         * Errors: NotFound, ShowLocked.
         */
        unpinControl: (params) => this.caller.call("mixer.unpinControl", params ?? {}),
        /**
         * Give a track its own controls, replacing the built-in ones: what an extension's track kind uses.
         * Values of port: and value: targets are kept with the project and handed to the extension that owns the port. Not undoable; the declaring extension sets them again when it starts.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        declareControls: (params) => this.caller.call("mixer.declareControls", params ?? {}),
        /**
         * List every group, parents before their children.
         */
        groups: () => this.caller.call("mixer.groups", {}),
        /**
         * Group tracks and groups: a new group goes where its members went (if they agree, else into the main group) and they move into it.
         * Errors: InvalidValue, ShowLocked.
         */
        addGroup: (params) => this.caller.call("mixer.addGroup", params ?? {}),
        /**
         * Change a group: name, kind, link, members, where it goes, its port, fader, pan, mute, intensity and colour.
         * Members not listed move out to where the group goes; listed ones move in.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        updateGroup: (params) => this.caller.call("mixer.updateGroup", params ?? {}),
        /**
         * Make a second copy of a group with everything inside it.
         * The copy holds a copy of every track in the group, with its clips, sounds, settings, sends and automation, and of every group nested in it. It goes where the original goes. Names get the next free number (`Drums 2`), and the copied tracks sit after the group's last track. Clips are copies with ids of their own. One undo step. Use it to try another arrangement of a whole section of the band, or to layer a second set of the same parts.
         * Errors: NotFound, Limit, ShowLocked.
         */
        duplicateGroup: (params) => this.caller.call("mixer.duplicateGroup", params ?? {}),
        /**
         * Remove a group: its children move to where it went; sends to it turn off.
         * Errors: NotFound, ShowLocked.
         */
        removeGroup: (params) => this.caller.call("mixer.removeGroup", params ?? {}),
        /**
         * Learn: the next MIDI control change or OSC message Signalbox receives will move this control. No strip cancels.
         * Errors: NotFound, ShowLocked.
         */
        learn: (params) => this.caller.call("mixer.learn", params ?? {}),
        /**
         * Move the control that has learned an OSC address, or teach the address to the control that is waiting to learn.
         * OSC learn. Any OSC message Signalbox receives at an address that is not one of its own (so not under `/signalbox/`) arrives here with its first number as the value: a fader on a phone or tablet layout sends `/1/fader1 0.5`, say. While a control is waiting to learn (`mixer.learn`, or MIDI learn in the app) the address becomes its source, in place of any MIDI controller it had. After that a value from 0 to 1 moves the control over its whole range, and a toggle is on from 0.5 up. Learned addresses are saved with the project, show as `osc /1/fader1` in `mixer.controls`, and `mixer.unlearn` forgets them. Call this method directly to move learned controls from an extension.
         */
        oscControl: (params) => this.caller.call("mixer.oscControl", params ?? {}),
        /**
         * Forget the MIDI control learned for a control.
         * Errors: NotFound, ShowLocked.
         */
        unlearn: (params) => this.caller.call("mixer.unlearn", params ?? {}),
        /**
         * Read every strip's meters, each sum group's loudness and the mix outputs' loudness.
         * Poll it 10 to 30 times a second for a live display. Levels are dBFS; loudness is LUFS. Sum groups carry a loudness object (vca groups have no audio of their own); loudness is the mix outputs'.
         */
        meters: () => this.caller.call("mixer.meters", {}),
        /**
         * Clear the clip lights and start the loudness measurements again: every one, or one strip's.
         * Errors: NotFound.
         */
        resetMeters: (params) => this.caller.call("mixer.resetMeters", params ?? {}),
        /**
         * Read the full loudness meter of the mix outputs or of a sum group.
         * Integrated loudness, loudness range and the maxima count from the last mixer.resetMeters for that strip (or for every strip). Tracks and vca groups have no loudness meter.
         * Errors: NotFound.
         */
        loudness: (params) => this.caller.call("mixer.loudness", params ?? {}),
        /**
         * Read the spectrum of the mix outputs, a sum group or a track, now.
         * How much of each pitch range is in the signal over the last 4096 samples (85 ms at 48 kHz): one level per band, in dBFS, with the bands spaced evenly in pitch from 20 Hz to 20 kHz. Each band reads its strongest frequency, so a full-scale sine reads 0 and silence -120. Read it a few times a second to draw an analyzer. A track's spectrum is taken after its effects and before its fader, so it does not move with the volume. Vca groups have no spectrum.
         * Errors: NotFound.
         */
        spectrum: (params) => this.caller.call("mixer.spectrum", params ?? {}),
        /**
         * Bypass a slot, or bring it back.
         * A bypassed effect passes its input through and is not run; a bypassed instrument goes silent. The change glides over about 10 ms. Undoable.
         * Errors: NotFound, InvalidValue.
         */
        setSlotBypass: (params) => this.caller.call("mixer.setSlotBypass", params ?? {}),
        /**
         * Set how much of a slot's effect to hear (wet/dry).
         * Glides over about 10 ms. Has no effect on an instrument slot. Undoable.
         * Errors: NotFound, InvalidValue.
         */
        setSlotMix: (params) => this.caller.call("mixer.setSlotMix", params ?? {}),
        /**
         * Make a slot's effect listen to another track or to an audio input (sidechain).
         * Connects the key input of the device in a slot (a compressor, a gate, any effect that takes a key) to a track: the device then reacts to that track's signal instead of its own, so a bass can duck under a kick or music under a voice. The key is the source track after its own effects and before its fader, so a muted track still works as a key. An empty source disconnects it. Strip.slotTakesSidechain says which slots hold a device that listens to a key; the setting is kept on any slot. A source is a track, a group that sums its tracks, or a hardware audio input written `in:1` up to `in:32`. A group keys with everything inside it after the group's own effects and before its fader (all the drums at once); a track hears a group one audio block late, a few milliseconds. What comes in on an input keys the device directly, with no track needed, so a talk microphone can duck the music (an input the audio device does not have is silence). A VCA group has no audio and is refused; removing a group disconnects what listened to it. A track cannot listen to itself, and a loop of tracks listening to each other is refused. Undoable.
         * Errors: NotFound, InvalidValue.
         */
        setSlotSidechain: (params) => this.caller.call("mixer.setSlotSidechain", params ?? {}),
        /**
         * Move an effect to another position in a strip's chain.
         * Track inserts are slots 1 and up (the instrument in slot 0 stays put); bus and master slots are 0 and up. Bypass, mix, parameter values, automation and pinned controls move with their effect. The effects that move are reloaded. Undoable.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        moveSlot: (params) => this.caller.call("mixer.moveSlot", params ?? {}),
        /**
         * Take a slot out of a strip's effect chain.
         * The slots after it shift down one, with their bypass, mix, parameter values, automation and pinned controls; automation and controls of the removed effect go with it. Those effects keep running without a reload. A chain never gets shorter than the default (track slots 0 to 4, bus slots 0 to 3): an empty slot is added at the end instead. The instrument (track slot 0) can only be emptied with slots.set. Undoable.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        removeSlot: (params) => this.caller.call("mixer.removeSlot", params ?? {}),
        /**
         * List the modulator types and the settings each has.
         * The same types run inside racks (racks.set) and on strips (mixer.setModulators).
         */
        modulatorTypes: () => this.caller.call("mixer.modulatorTypes", {}),
        /**
         * Read the modulators of a track or group.
         * Modulators move a strip's gain, pan, sends and any parameter of its devices by themselves: an LFO on a filter cutoff, an envelope from the notes on a plugin's drive, a follower that ducks one track under another, a light show's curve lane opening a reverb send. They run with the audio, once per block, and add to the hand-set or automated value without changing it. See docs/MODULATION.md.
         * Errors: NotFound.
         */
        modulators: (params) => this.caller.call("mixer.modulators", params ?? {}),
        /**
         * Replace the modulators of a track or group.
         * Sets the whole list (at most 16). A modulator without an id is new and gets one. Settings a type does not have are dropped and the rest kept in range; routes with amount 0 are dropped. Undoable.
         * Errors: NotFound, InvalidValue.
         */
        setModulators: (params) => this.caller.call("mixer.setModulators", params ?? {}),
        /**
         * Add a modulator to a track or group.
         * Adds one with default settings and no routes; point it at something with mixer.routeModulator. The result's id is the new modulator's. Undoable.
         * Errors: NotFound, InvalidValue.
         */
        addModulator: (params) => this.caller.call("mixer.addModulator", params ?? {}),
        /**
         * Remove a modulator.
         * What it moved goes back to where each control sits. Undoable.
         * Errors: NotFound, InvalidValue.
         */
        removeModulator: (params) => this.caller.call("mixer.removeModulator", params ?? {}),
        /**
         * Change one setting of a modulator.
         * Like turning a device's knob: takes effect at once and is not an undo step of its own. mixer.modulatorTypes lists the settings.
         * Errors: NotFound, InvalidValue.
         */
        setModulatorSetting: (params) => this.caller.call("mixer.setModulatorSetting", params ?? {}),
        /**
         * Point a modulator at a control, or change how far it moves it.
         * Adds or changes the route from a modulator to a target with an amount from -1 to 1; amount 0 takes the route away. A parameter target must exist on the strip now. Undoable.
         * Errors: NotFound, InvalidValue.
         */
        routeModulator: (params) => this.caller.call("mixer.routeModulator", params ?? {}),
        /**
         * Choose how a strip uses its automation: off, read, touch, latch or write.
         * Recordings in progress on the strip end where they are. Undoable.
         * Errors: NotFound.
         */
        setAutomationMode: (params) => this.caller.call("mixer.setAutomationMode", params ?? {}),
        /**
         * Let lanes overridden by hand play again.
         * One lane (strip and target), every lane of a strip (strip only) or every lane of every strip (no params).
         * Errors: NotFound.
         */
        reenableAutomation: (params) => this.caller.call("mixer.reenableAutomation", params ?? {}),
        /**
         * Hold or let go of a control, for touch and latch recording.
         * A surface with touch-sensitive faders calls this when a fader is grabbed (down true) and released (false). Without it a control counts as held while it keeps moving and as let go after half a second without a change.
         * Errors: NotFound.
         */
        touchControl: (params) => this.caller.call("mixer.touchControl", params ?? {}),
        /**
         * Move or copy every lane's points in a range of a strip.
         * Points from `from` up to `to` (quarters on the strip's clock) move by `delta` quarters, replacing what was at the destination; with copy true the originals stay. Lanes with no point in the range are left alone. One undo step. clips.move and clips.duplicate do this themselves when automationFollowsClips is on.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        shiftAutomation: (params) => this.caller.call("mixer.shiftAutomation", params ?? {}),
        /**
         * Choose whether moving or duplicating a clip takes the automation under it along.
         * Saved with the project. On by default.
         */
        setAutomationFollowsClips: (params) => this.caller.call("mixer.setAutomationFollowsClips", params ?? {}),
    };
    export = {
        /**
         * Render the project to audio files: the mix, and optionally stems and chosen groups.
         * Rendering happens offline, in the background, faster than real time, while you keep playing. It renders a copy of the project as it is when you call. export.progress reports progress and the files when it is done. Only from programs on this computer.
         * Errors: InvalidValue, LocalOnly, ShowLocked.
         */
        start: (params) => this.caller.call("export.start", params ?? {}),
        /**
         * Render the mix and say how loud it is, without writing a file.
         * How loud is the song? The project is rendered offline, in the background, as `export.start` renders it, the mix is measured whole and nothing is kept: when it has finished, `export.get` (and the last `export.progress` event) has `lufs`, the integrated loudness, and `peakDb`, the highest sample, with no `files`. Streaming services play music at about -14 LUFS and turn louder songs down, so a mix far under that has room and one far over it gains nothing. `export.start` reports the same two numbers for the file it writes, and its `loudness` sets the level by them. One job at a time: refused while an export, a measurement or a listen for levels is running. `export.cancel` stops it.
         * Errors: InvalidValue, ShowLocked.
         */
        measure: (params) => this.caller.call("export.measure", params ?? {}),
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
         * List the undo history.
         * Every edit made through the app, the API or a script is a named step. Opening or starting a project empties the history.
         */
        history: () => this.caller.call("project.history", {}),
        /**
         * Undo the last step, or several.
         * Takes back the newest steps of the history. Returns the history afterwards with `done`, the number of steps undone (0 when there was nothing to undo).
         * Errors: ShowLocked.
         */
        undo: (params) => this.caller.call("project.undo", params ?? {}),
        /**
         * Redo what was undone, one step or several.
         * Returns the history afterwards with `done`, the number of steps redone. A new edit after an undo empties the redo list.
         * Errors: ShowLocked.
         */
        redo: (params) => this.caller.call("project.redo", params ?? {}),
        /**
         * Open a gap in the whole arrangement: everything from a moment on moves later.
         * Makes room for a new section. Times are seconds from the start of the timeline, so tracks on different clocks move together. A clip that an edge of the edit falls inside is cut there first. What moves: clips on every track, automation on every track and group, markers, the points and cues of signal tracks that do not loop, chords, key changes and the loop. Tempo and meter changes stay where they are, so with tempo changes after the edit a clip counted in beats can last a different time than before. One undo step. Automation holds its value across the gap, and a loop that the moment falls inside grows by the length.
         * Errors: InvalidValue, ShowLocked.
         */
        insertTime: (params) => this.caller.call("project.insertTime", params ?? {}),
        /**
         * Cut a stretch of time out of the whole arrangement and close the gap.
         * Removes a section. Times are seconds from the start of the timeline, so tracks on different clocks move together. A clip that an edge of the edit falls inside is cut there first. What moves: clips on every track, automation on every track and group, markers, the points and cues of signal tracks that do not loop, chords, key changes and the loop. Tempo and meter changes stay where they are, so with tempo changes after the edit a clip counted in beats can last a different time than before. One undo step. Clips, points, chords and key changes inside the stretch go, and so do markers inside it, with the cues that start at them. The chord and key that held at the end of the stretch hold from the cut on. A loop that lay inside the stretch is switched off.
         * Errors: InvalidValue, ShowLocked.
         */
        deleteTime: (params) => this.caller.call("project.deleteTime", params ?? {}),
        /**
         * Repeat a stretch of time right after itself, on every track.
         * Plays a section twice. Everything after the stretch moves later by its length, then the stretch is copied into the room: clips (with ids of their own; linked clips stay linked), automation, signal points, chords and key changes. Markers are not copied, and a loop around the stretch stays on the original. Times are seconds from the start of the timeline, so tracks on different clocks move together. A clip that an edge of the edit falls inside is cut there first. What moves: clips on every track, automation on every track and group, markers, the points and cues of signal tracks that do not loop, chords, key changes and the loop. Tempo and meter changes stay where they are, so with tempo changes after the edit a clip counted in beats can last a different time than before. One undo step.
         * Errors: InvalidValue, ShowLocked.
         */
        duplicateTime: (params) => this.caller.call("project.duplicateTime", params ?? {}),
        /**
         * Move the whole song to another key.
         * Every clock's key, key changes and chords move by `semitones`, and so do the notes of every MIDI clip on the tracks that play pitches: MIDI tracks with no drum rack in their slots. Name `tracks` to choose the tracks yourself. A pattern clip written in steps of the key (`s1 s3 s5`) follows the key; any other pattern clip becomes plain notes. A note that would leave the 128 MIDI notes stays where it is. Audio clips do not change. One undo step.
         * Errors: InvalidValue, ShowLocked.
         */
        transpose: (params) => this.caller.call("project.transpose", params ?? {}),
        /**
         * Loosen the timing and velocities of every part, so a sketch sounds less like a machine.
         * Parts written from the chords or drawn on the grid start exactly on time at the same few velocities. This moves the start of every note in every MIDI clip up to `timing` quarters early or late and its velocity up to `velocity` up or down, by chance, as `clips.humanize` does for one clip. Each clip gets its own chances, so parts written alike do not stay locked together; the same `seed` on the same song gives the same result. Linked clips share their notes, so one of each link is changed and the others follow; clips written as a pattern stay as written; audio clips do not change. Name `tracks` to loosen only some. One undo step; with no notes to change it returns zeros and takes none.
         * Errors: InvalidValue, ShowLocked.
         */
        humanize: (params) => this.caller.call("project.humanize", params ?? {}),
        /**
         * Give every MIDI track the same swing, or make the whole song straight again.
         * Swing only sounds right when the parts agree on it. This sets the swing of every MIDI and trigger track at once, as `tracks.update {swing, swingGrid}` does for one: every second step of `grid` quarters (0.5 eighths, 0.25 sixteenths) plays `swing` of a step late. 0 is straight, a third is triplet swing, 0.75 the most. Swing changes how the notes play, not the notes, so it can be changed or taken off again at any time. Name `tracks` to set only some (of any kind). One undo step; `tracks` in the result is how many changed, and when all were there already it is 0 and no undo step is taken.
         * Errors: InvalidValue, ShowLocked.
         */
        swing: (params) => this.caller.call("project.swing", params ?? {}),
        /**
         * Read the project: where it is saved, whether it has unsaved changes, and optionally the whole project document.
         */
        get: (params) => this.caller.call("project.get", params ?? {}),
        /**
         * Describe the whole project in a few lines of text.
         * The first call for a script or an agent that has just connected and needs to know what it is looking at. `text` says, in plain lines: each clock with its tempo, meter and key; each track with its id, kind, instrument, effects and how many clips it holds; the song's sections on the first clock with their bars, chords and the tracks that play in each (as `markers.outline` gives them); and how long the song is. The numbers beside it are the counts and the length, for a quick check without reading the text. Read-only; it never changes anything. For the details behind a line use `tracks.get`, `clocks.get`, `markers.outline` and `clocks.chordNumerals`.
         */
        describe: () => this.caller.call("project.describe", {}),
        /**
         * List what stands out in the project: silent parts, missing key or chords, notes outside the key.
         * A second pair of ears for a script or an agent between edits. Each finding has a `kind`, a line of `text`, the ids it is about and the `method` that usually deals with it (null when there is none): `noInstrument` (a track has notes and nothing in its first slot), `mutedTrack` (a muted track holds clips), `emptyTracks` (tracks without clips beside tracks with them), `sameSound` (three or more tracks with notes still play the instrument every new track starts with; `tracks` names them and `tracks.instrumentsByName` gives each one that fits its name), `noKey` and `noChords` (a clock's pitched parts play and it has no key, or no chord, written), `outOfKey` (a pitched track spends a fifth or more of its notes' time outside the clock's key; `percent` says how much; not reported on clocks with key changes), `noBass` and `lowClash` (on a clock with three or more pitched parts, none of them plays mostly below C3, or two or more do; `tracks` names the ones that crowd the low end and `clips.foldNotes` moves one up), `noTune` (a clock with chords and three or more pitched parts has no part above the bass that moves one note at a time, and no audio clip that might be the singer; `clips.fromChords` with the part `melody` sketches one), `flatDynamics` (a track's sixteen or more notes, outside clips written as a pattern, all have one velocity; `clips.humanize` or `clips.setVelocities` gives them life), `noSections` (eight bars or more and no marker; `markers.fromClips` finds the sections where the tracks change and `markers.writeForm` writes them from text), `emptySection` (nothing plays in a section that is not the last) and `sameThroughout` (three or more sections with the same two or more tracks playing in each), which `markers.arrangeByName` deals with when a section is called Intro, Verse, Bridge, Outro or the like, and `markers.breakDown` section by section otherwise. `noFills` names a drum `track` that plays straight into two or more sections with no fill before any of them (no short clip ending on a marker, no beat with a fill written in); `markers.fillBefore` writes them. `abruptEnd` says a song of eight bars or more stops with two or more tracks playing to the last moment and nothing closing it (no clip named Ending, no fade to silence, no tempo change); `clips.addEnding` writes a held last chord, `markers.fadeOutEnding` a repeat that fades and `clocks.slowEnding` slows into the end. `abruptStart` says a song of sixteen bars or more with two or more sections opens with every part it has, three or more, and its first section is not called an intro; `markers.addIntro` puts the opening bars before it with the drums and the bass resting. `sameVerses` names the `marker` of a later section called Verse whose pitched parts play note for note what the first Verse plays; `markers.varyByName` turns its chords and sets the verses and the last chorus apart. `sameChords` names the `marker` of the first section called Chorus (or Refrain, or Hook) when it has, bar for bar, the chords of the first Verse and those chords move; `markers.setChords` gives that section a progression of its own and moves its parts onto it. `noBridge` says a song in a key has two or more sections called Verse and two or more called Chorus (or Refrain, or Hook) and none called a bridge, middle, break, solo, interlude or instrumental; it names the `marker` of the last chorus, and `markers.addBridge` puts a bridge before it. `evenSections` says three or more sections play equally hard although their names tell a verse or an intro from a chorus; `markers.dynamicsByName` sets them by name. `evenFaders` and `allCentre` say the mix has not been started: four or more tracks have clips and every fader is at one level, or every pan is in the middle; `tracks.roughLevels` and `tracks.spreadPans` give a first balance and a first stereo picture. `mixOver` says the mix went over full scale the last time it played: the mix meter's highest true peak since its reset (`peak`, dBTP, as `mixer.loudness` reports it) is above 0, so an export would clip; `tracks.levelByListening` sets the faders with room at the top, and `mixer.resetMeters` or a new project clears the reading. It is the one finding that depends on the song having been played. `beatOffMeter` names a drum `track` and the first `clip` on it that plays a stock beat counted another way than its bar (a beat in four in a bar of 6/8 or 3/4, the Waltz in a bar of four), which happens when a clock's meter is changed under a song; `clips.setPattern` writes a beat that fits (Waltz for 3/4, Five four for 5/4, Six eight for 6/8, Seven eight for 7/8, Slow blues for 12/8). `text` is the findings as a list, or "Nothing stands out.". They are things to look at, not errors: a blues is out of its key on purpose. Read-only; it never changes anything. See `project.describe` for what the project holds.
         */
        review: () => this.caller.call("project.review", {}),
        /**
         * Give a sketched song its finishing touches in one step.
         * Does what `project.review` would send a script to do, for the findings that have one plain answer, as a single undo step ("Finishing touches"). In this order, and each only when it is still to do: three or more parts that still play the instrument a new track starts with (`sameSound`) get instruments by their tracks' names (`tracks.instrumentsByName`, step `sounds`); when three or more tracks have clips and no track has an effect yet, the tracks whose names ask for one get a first effect chain (`tracks.effectsByName`, step `effects`); the verses and the last chorus are set apart (`markers.varyByName`); when the drums play straight into every section (`noFills`) a fill is written before each section and a crash where the drums start one (`markers.fillBefore`, `markers.crash`); a song that just stops (`abruptEnd`) gets a held last chord of two bars (`clips.addEnding`); the sections are levelled by their names (`markers.dynamicsByName`); and a mix nobody has started gets a first stereo picture and a first balance (`allCentre`: `tracks.spreadPans`; `evenFaders`: `tracks.roughLevels`). `steps` lists what was done, each with the method it stands for and a `count` (changes, clips, notes or tracks, as that method counts them); it is empty, and no undo step is taken, when there was nothing to do, so a second call changes nothing. `findings` and `text` are the review afterwards: what is left is for a person to decide (a tune to write, an empty track, notes that are all hit equally hard). It goes by names, notes and settings, not by listening. With `listen` the last step, the levels, is done by ear when it is needed: the other steps are made first, then `tracks.levelByListening` starts and `listening` is true; its faders arrive when the render ends, as an undo step of their own ("Levels by listening"), so `findings` may still name `evenFaders` until then. Without it, or while an export or another listen runs, the levels are the rough ones by name.
         * Errors: ShowLocked.
         */
        finish: (params) => this.caller.call("project.finish", params ?? {}),
        /**
         * Sketch a whole song from a chord chart, on the tracks that are there.
         * One call from a chart to something to listen to, as a single undo step ("Song from a chart"). The chart is written from the start of the clock with a marker for each section it names (`clocks.writeChart`: rows of chords, four bars to a line or with bar lines, and lines such as `Verse:` between them); every track gets a part from the chords, picked by the track's name, the drum track a beat (`clips.partsFromChords`); the parts sit out by section name, so the intro and the verses are thinner than the choruses (`markers.arrangeByName`); and the song gets its finishing touches (`project.finish`). `markers` are the sections, `parts` says which part each track got, `steps` what the finishing touches did, and `findings` and `text` are the review of the result: what is left is for a person, as a rule the tune. A first line such as `A Minor, 90 BPM, 3/4` (what `clocks.chordChart` writes at the top) sets the clock's key, tempo and meter as part of the same step, each only when the line gives it; without one, set the tempo and the key first (`clocks.setKey`; a chart written in Roman numerals needs a key). It is for a project whose tracks are still empty, such as a template just opened: refused when a track on the clock already has a clip, when no track there holds MIDI, or when the chart cannot be read. With `listen` the last step, the levels, is done by ear when it is needed: the other steps are made first, then `tracks.levelByListening` starts and `listening` is true; its faders arrive when the render ends, as an undo step of their own ("Levels by listening"), so `findings` may still name `evenFaders` until then. Without it, or while an export or another listen runs, the levels are the rough ones by name. With `band` an empty project needs no tracks of its own: when fewer than three tracks on the clock hold MIDI, Drums, Bass, Piano, Strings and Lead are added first (see the parameter) and `added` names them; undoing the song takes them away again. A chart whose first line gives no key, on a clock that has none, gets the key its chords point to (`clocks.keyFromChords`) before the parts are written.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        fromChart: (params) => this.caller.call("project.fromChart", params ?? {}),
        /**
         * A chord chart to start a song from, in a style and a key.
         * For the blank page: a chart with a progression the style is known for, ready to hand to `project.fromChart` (with the same `style`, and `band: true` on a new project) or `clocks.writeChart`. The first line gives the key, a tempo that suits the style and the meter (4/4, 3/4 for `waltz`, 6/8 for `sixeight`, 12/8 for `twelveeight`, 5/4 for `fivefour`, 7/8 for `seveneight`); then come Intro (four bars), Verse, Chorus, Verse, Chorus (eight bars each) and a two-bar Outro on the home chord. With `bridge` an eight-bar Bridge (vi IV ii V, or VI VII iv V in a minor key) and a third Chorus come before the Outro, as the app's Sketch a song from scratch has it; the twelve-bar blues styles have no bridge. `rock` is I V vi IV with a chorus on IV I V V, `ballad` I vi IV V, `reggae` I IV I V, `bossa` and `swing` turn through seventh chords (I vi7 ii7 V7), `motown` is I vi IV V, `shuffle` is a twelve-bar blues on seventh chords (so its verses and choruses are twelve bars), and `disco`, `house`, `hiphop`, `funk`, `reggaeton` and `trap` are in a minor key. `waltz` is I vi IV V in 3/4. `sixeight` is I iii IV V in 6/8. `twelveeight` is a slow twelve-bar blues in 12/8. `fivefour` is a minor vamp in 5/4 (i v7 i v7). `seveneight` is I IV V IV in 7/8. Each style has three progressions: `variation` 0 (the default) is the one named here, 1 and 2 are others in the same key, tempo and meter, and a number past the last starts over. Nothing in the project changes: the call only returns text, to use as it is or to edit first. The app has this on the timeline's menu of a project without clips as Sketch a song from scratch, which writes the chart in the key the clock has (or the style's own) and sketches the song from it; asking for the same feel again (after an undo) brings the style's next progression.
         * Errors: InvalidValue.
         */
        stockChart: (params) => this.caller.call("project.stockChart", params ?? {}),
        /**
         * The song styles, with what each one plays.
         * Lists the styles that `project.fromChart`, `clips.partsFromChords`, `project.restyle`, `project.stockChart` and `markers.addBridge` take, in the order of the app's menus. Each row names the stock drum beat the style plays (`beat`), the part the chord player gets (`chords`) and the bass (`bass`), whether its eighths swing, how many beats its bar has (`beats`: 3 only fits a clock in 3/4, 5 only 5/4, 6 only 6/8, 7 only 7/8, 12 only 12/8, and 4 fits any other bar), and what the style's stock chart starts with: the tempo (`bpm`), the meter and whether it is in a minor key, with the number of progressions `project.stockChart` has for it (`charts`). Nothing in the project is read or changed.
         * Errors: InvalidValue.
         */
        styles: () => this.caller.call("project.styles", {}),
        /**
         * Play a song that already exists in another style: the beat, the chords and the bass are written again where they stand.
         * A song sketched as a rock song can be heard as a swing tune or a bossa nova without starting over. On the clock's tracks, every drum clip named for a stock beat a style uses (Backbeat, Half-time, Disco, One drop, Bossa nova, Ride swing, Four on the floor, Boom bap, Shuffle, Motown, Funk, Dembow, Trap and the beats of the styles in three, 6/8 and 12/8) gets the new style's beat, every clip named Chords gets the style's chord part and every clip named Bass line its bass, each from the chords under it and in its own place, so the sections, the rests and the clips' lengths stay as they are. A drum clip that was thinned to its kick and snare, or had its hats moved to the ride, is thinned or moved the same way again. Everything else is left: the tune, a strum, an arpeggio, fills, crashes, and pitched clips that are looped, linked or written as a pattern. Notes changed by hand in a clip named Chords or Bass line are replaced, and so are their dynamics (`markers.dynamicsByName` puts those back). Going to `swing` or `shuffle` gives the clock's pitched MIDI tracks that play straight swung eighths, a third of the way; leaving them for a straight style straightens the tracks swung that way (those tracks then send `track.changed` as well). With `tempo` the clock also takes the tempo the style's stock chart has (72 for a ballad, 140 for a trap beat; `project.styles` lists them), when the clock keeps one tempo of its own: a clock with tempo changes, a link or an outside sync keeps its tempo. The result then has `bpm`, the clock's tempo after the call, and `clocks.changed` is sent when it moved. One undo step ("Song style"), the tempo with it. `was` is the style the drums played before (null when no drum clip was named for a style's beat). Refused when the clock has no chords, when the style's meter is not the song's (`waltz` is for 3/4, `sixeight` for 6/8, `twelveeight` for 12/8, `fivefour` for 5/4, `seveneight` for 7/8, the rest for any other meter), when the song already plays in that style, or when it has nothing a style decides. The app has this on the timeline's menu as Play the song as.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        restyle: (params) => this.caller.call("project.restyle", params ?? {}),
        /**
         * Start a new project: empty, or from a template.
         * With no template: one clock, one audio track, one MIDI track. With `template`, a copy of that template (see project.templates); the new project is unsaved, so the template itself is never changed. Unsaved changes in the current project are lost.
         * Errors: NotFound, Failed, ShowLocked.
         */
        new: (params) => this.caller.call("project.new", params ?? {}),
        /**
         * List the project templates.
         * The built-in templates first, then the person's own by name. A person's template with a built-in's id stands in for it.
         */
        templates: () => this.caller.call("project.templates", {}),
        /**
         * Save the open project as a template.
         * Writes a copy of the project, audio included, into the templates folder (~/.signalbox/templates). The open project stays the project it was: its folder and its unsaved state do not change. Only from programs on this computer.
         * Errors: Failed, LocalOnly.
         */
        saveTemplate: (params) => this.caller.call("project.saveTemplate", params ?? {}),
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
    layout = {
        /**
         * List the window layouts there are and which one is in use.
         * Built-in layouts first, then the user's layouts folder (~/.signalbox/layouts), then layouts that extensions ship. modified is true when the layout in use has been changed since it was picked.
         */
        list: () => this.caller.call("layout.list", {}),
        /**
         * Get a layout with every region and track setting filled in (the one in use, with its changes, when no id is given).
         * Errors: NotFound, InvalidValue.
         */
        get: (params) => this.caller.call("layout.get", params ?? {}),
        /**
         * Switch to a layout. The window rearranges at once and remembers it.
         * Layouts don't change the project, so this works in show-safe mode too.
         * Errors: NotFound, InvalidValue.
         */
        set: (params) => this.caller.call("layout.set", params ?? {}),
        /**
         * Save a layout to the user's layouts folder, replacing one with the same id.
         * Regions and track settings a layout leaves out get their defaults. Built-in and extension layouts cannot be replaced: save under another id.
         * Errors: InvalidValue, Unavailable.
         */
        save: (params) => this.caller.call("layout.save", params ?? {}),
        /**
         * Remove a layout from the user's layouts folder.
         * Errors: NotFound, InvalidValue.
         */
        remove: (params) => this.caller.call("layout.remove", params ?? {}),
        /**
         * Check a layout without saving it.
         */
        check: (params) => this.caller.call("layout.check", params ?? {}),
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
        /**
         * Allow the permissions an extension has asked for since it was installed.
         * Installing an extension allows what its manifest asks for at that moment. When a later version of the manifest asks for more, the extra permissions wait in Extension.pendingPermissions and the extension keeps running with what it had; calls that need a waiting permission fail with 1009. This allows them (all that wait, or only the ones listed) and restarts the extension. A permission the manifest stops asking for is forgotten, so asking again later waits again. It is a person's decision: a call from an extension is refused with 1009, whatever permissions it has. Only from this computer.
         * Errors: NotFound, InvalidValue, Forbidden, LocalOnly.
         */
        grant: (params) => this.caller.call("extensions.grant", params ?? {}),
        /**
         * Read the last lines an extension printed, and Signalbox's notes about it.
         * Signalbox keeps the last 500 lines for each installed extension (stdout, stderr and host notes such as started, reloaded or exited), oldest first, so you can see why an extension failed without having been subscribed to extensions.log at the time. The lines are kept in memory only and start empty when Signalbox starts.
         * Errors: NotFound.
         */
        logs: (params) => this.caller.call("extensions.logs", params ?? {}),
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
    sync = {
        /**
         * Which clocks send MIDI clock, follow MIDI clock and follow Ableton Link, and whether MIDI timecode is sent.
         */
        get: () => this.caller.call("sync.get", {}),
        /**
         * Choose which clocks send MIDI clock, follow MIDI clock and follow Ableton Link, and set MIDI timecode out. Leave a field out to keep it.
         * Errors: NotFound, InvalidValue.
         */
        set: (params) => this.caller.call("sync.set", params ?? {}),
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
    markers = {
        /**
         * List the markers, in time order.
         */
        list: () => this.caller.call("markers.list", {}),
        /**
         * Add a marker at a time on the timeline.
         * Undoable. Without a name it gets the next free letter (A, B, ...). A marker is also a cue: it joins the cue list, after the cue of the marker before it in time.
         * Errors: ShowLocked.
         */
        add: (params) => this.caller.call("markers.add", params ?? {}),
        /**
         * Lay a song's form out as markers, written as text.
         * Takes the sections of a song with their lengths in bars, such as `Intro 4 | Verse 8 | Chorus 8 | Verse 8 | Chorus 8 | Outro 4`, and puts a marker at the start of each, counted in bars of the clock from the bar line at or after `at`, plus one named End where the last section ends. Sections are separated by `|`, commas or line breaks; a section with no number gets eight bars; `Verse x8` and `Verse: 8 bars` read the same as `Verse 8`. Sections of the same name share a colour. Markers that were inside the stretch go. The sections can then be selected, duplicated, moved and deleted by their markers (`markers.duplicateSection` and the others). One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        writeForm: (params) => this.caller.call("markers.writeForm", params ?? {}),
        /**
         * Mark the sections of a song arranged without markers, from where the playing tracks change.
         * For a song that was built by arranging clips and never given markers. Bar by bar of the clock, the tracks with a clip that is not muted are taken, and a marker goes on each bar line where that set of tracks differs from the bar before: where the drums come in, where the lead drops out. Stretches with the same tracks playing get the same letter and colour (A, B, A, C), so a returning verse shows as one; a stretch where nothing plays gets no marker. The letters are names to replace (`markers.update`, or `markers.writeForm` with `replace`), and from there every section tool works. One undo step. Refused when the song already has markers, when it holds no clips, or when the same tracks play from start to end.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        fromClips: (params) => this.caller.call("markers.fromClips", params ?? {}),
        /**
         * Name sections that only have letters, from how many tracks play in each.
         * The step after `markers.fromClips`, or for markers dropped in without names: a section whose name is a single letter, `Section 3` or `Marker 2` gets a name from how full it is on the clock. The sections with the most tracks playing become `Chorus`, thinner ones `Verse`, a thinner first section `Intro`, a thinner last one `Outro`, and a section in the middle with half the tracks or fewer, after a chorus, `Breakdown`. A marker with a name somebody chose keeps it, and markers of one name share a colour. It is a first guess to correct with `markers.update`; the names then steer `markers.arrangeByName`, `markers.fillSections` and the chord chart. One undo step. Refused when there are fewer than two sections, when every section already has a name, or when as many tracks play in every section.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        nameByParts: (params) => this.caller.call("markers.nameByParts", params ?? {}),
        /**
         * Read the song's sections back as text.
         * The markers as a form, `Intro 4 | Verse 8 | Chorus 8`: each marker's name and how many bars of the clock lie between it and the next marker (to the nearest bar, one at least). A last marker named `End` closes the form and is not a section; without one, the last section runs to the end of the last clip, and has no number when nothing follows its marker. Change the text and hand it to `markers.writeForm` with `at` to lay the song out again. Changes nothing. `text` is empty when the project has no markers.
         * Errors: NotFound, InvalidValue.
         */
        form: (params) => this.caller.call("markers.form", params ?? {}),
        /**
         * Read the song as sections: where each is, its chords and which tracks play in it.
         * The whole arrangement in one read, for an agent (or a script) to take in before changing anything. Each marker starts a section that runs to the next marker, to its own end marker, or to the end of the last clip; what lies before the first marker is a section without a marker, and a song without markers is one section. Every section has its place in seconds, its first bar (counted from 1) and its length in bars of the clock, the chords sounding in it written bar by bar (`Am F | C G`, at most 64 bars; a bar without a new chord repeats the one still sounding; empty without chords) and the ids of the tracks that sound in it: those with a clip there that is not muted. `text` says the same in one line a section. Changes nothing. `style` names the feel the song is played in when its drums play one of the styles' stock beats, so a part added later (`markers.addBridge`, `clips.partsFromChords` with the same `style`) can match.
         * Errors: NotFound, InvalidValue.
         */
        outline: (params) => this.caller.call("markers.outline", params ?? {}),
        /**
         * Rename, move or recolour a marker.
         * Undoable. Only the fields given change. Moving a marker moves its end marker with it, unless end is given too.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        update: (params) => this.caller.call("markers.update", params ?? {}),
        /**
         * Remove a marker.
         * Undoable.
         * Errors: NotFound, ShowLocked.
         */
        remove: (params) => this.caller.call("markers.remove", params ?? {}),
        /**
         * Play a section twice: the stretch from a marker to the next one.
         * A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The section is repeated right after itself on every track, as `project.duplicateTime` does over that stretch (see it for what moves), and the copy gets a marker of its own with the section's name and colour. One undo step. Refused when nothing comes after the marker.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        duplicateSection: (params) => this.caller.call("markers.duplicateSection", params ?? {}),
        /**
         * Copy a section's clips over every other section of the same name.
         * A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. Every other section whose marker has the same name is cleared and gets copies of this section's clips, each as far into its section as the original is into this one: write the verse once, then fill every Verse with it. A section shorter than this one gets as much as fits, the last clip cut at its end; a longer one is left empty after the copies. Clips that cross this section's edges are cut there first. Markers, chords, tempo and meter stay as they are, and automation is copied with the clips when automation follows clips. One undo step. Refused when the marker has no name or no other section carries it.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        fillSections: (params) => this.caller.call("markers.fillSections", params ?? {}),
        /**
         * Move one section up or down by semitones: its notes and its chords.
         * A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The notes of the MIDI clips in it move by `semitones` on every MIDI track without a drum machine, and so do the chords over it on every clock: the last chorus a tone higher in one call. Clips that cross the section's edges are cut there, a linked clip in the section becomes its own, and the chord lane gets a chord at each edge where one is needed so the chords outside read as before. Keys and key changes stay unless `key` is true; audio clips are not changed. One undo step. Refused when the marker starts no section. With `toEnd` the move does not stop at the section's end: every clip, chord and (with `key`) key change from the marker to the end of the song moves, and nothing is put back afterwards. That is the lift into a last chorus that stays up; in the app it is From here to the end on the same menu. With `tracks` only those tracks' notes move and the chords and keys stay where they are, whatever `key` says: one part an octave higher for the last chorus. A track with a drum machine is refused there.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        transposeSection: (params) => this.caller.call("markers.transposeSection", params ?? {}),
        /**
         * Fade the song out, or in, over a section.
         * A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The fade is written as volume automation on everything that reaches the mix outputs directly: the groups sent there and any track sent straight there. `out` falls from the level at the section's start to silence at its end; `in` rises from silence to the level at its end. The ramp falls fast and eases, which sounds even. Volume automation outside the section reads as before, except that a fade out of the last section stays silent after it, so reverb tails do not come back. The points are ordinary automation: edit them in the lanes or with mixer.setAutomation. One undo step. Refused when the marker starts no section.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        fadeSection: (params) => this.caller.call("markers.fadeSection", params ?? {}),
        /**
         * End the song the way records do: the last section once more, fading out.
         * Finds the last section that holds clips, plays it once more straight after itself (as `markers.duplicateSection` does, with a marker of the same name) and fades the repeat out on every strip that reaches the mix outputs (as `markers.fadeSection` does). One undo step. It returns the repeat's marker and how many strips got the fade. In the app it is End the song on a repeat that fades out on the timeline's menu. Refused when the song has no markers, when no section holds clips, or when nothing reaches the outputs.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        fadeOutEnding: () => this.caller.call("markers.fadeOutEnding", {}),
        /**
         * Play the last chorus once more, a step higher.
         * The oldest trick for a last chorus: play it again and take the song up. The section at `id` (left out: the last section whose name starts with Chorus, Refrain or Hook and that holds clips) is played once more right after itself, as `markers.duplicateSection` does, and everything from the repeat to the end of the song moves up by `semitones`: the notes on every pitched track, the chords, and the key where a clock has one, as `markers.transposeSection` does with `key` and `toEnd`. What follows the chorus, an outro for instance, moves later and stays in the new key. Drum tracks and audio clips are repeated but not transposed. One undo step. The app has this on the timeline's menu as Repeat the last chorus. Refused when no section is named for a chorus and no `id` is given, when the marker starts no section, or when the section holds no clips.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        repeatLifted: (params) => this.caller.call("markers.repeatLifted", params ?? {}),
        /**
         * Add an intro made of the song's opening bars.
         * A song that starts at full strength gets a way in: its first `bars` (of the first clock) are played once more before it under a new marker named Intro, and in that copy the drum tracks and the lowest pitched part rest (their clips there are muted, as `markers.muteTrack` does), so the band comes in where the song used to start. Chords, key changes, automation and everything after move later with the song. The marker the song started with moves to where it now starts; a song without one gets a marker named Section there. Nothing is muted when that would leave the intro silent. One undo step. Refused when nothing plays in those bars or the song already starts with a section named Intro.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        addIntro: (params) => this.caller.call("markers.addIntro", params ?? {}),
        /**
         * Add a bridge before the last chorus: new bars, chords of the key and a part on every track.
         * A song of verses and choruses wants to go somewhere else once before the end. This opens an empty section of `bars` bars named Bridge before the marker `before` (left out: the last marker whose name starts with Chorus, Refrain or Hook), as `markers.insertSection` does, so everything from there on moves later. It then writes four chords of the key over it on the first clock, each for a quarter of the bridge, that leave home and end on the chord that leads back: `vi | IV | ii | V` in a major key, `VI | VII | iv | V` in a minor one (`chords` returns them as written, to read or to change with `clocks.writeChords`). Last, every track gets a part from those chords, as `clips.partsFromChords` does, in the song's own style or the `style` asked for; `clips` lists them and is empty when no track could take one. One undo step. `markers.arrangeByName` afterwards lets the drums and the lead sit out of it, and `markers.dynamicsByName` brings it down. The app has this on the timeline's menu as Add a bridge before the last chorus. Refused when no section is named for a chorus and no `before` is given, when the first clock has no key at the marker, or when the key's scale has no such chords.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        addBridge: (params) => this.caller.call("markers.addBridge", params ?? {}),
        /**
         * Add a pre-chorus before every chorus: new bars, chords that climb to the chorus and a part on every track.
         * A verse that runs straight into its chorus gives the chorus nothing to arrive from. This opens an empty section of `bars` bars named Pre-chorus before every marker whose name starts with Chorus, Refrain or Hook, as `markers.insertSection` does, so everything from each one on moves later. A chorus at the very start of the song, one that follows another chorus, and one that already has a section whose name starts with Pre before it are left alone. Each pre-chorus gets chords of the key on the first clock that climb to the chord leading into the chorus, one a bar: `ii | IV | V | V` in a major key and `iv | VI | VII | V` in a minor one, or `IV | V` and `VI | V` for two bars (`chords` returns them as written). Then every track gets a part from those chords, as `clips.partsFromChords` does, in the song's own style or the `style` asked for; `clips` lists them in song order. One undo step. `markers.buildInto` on a chorus afterwards makes the last bar swell. The app has this on the timeline's menu as Add a pre-chorus before each chorus. Refused when no section is named for a chorus, when none of them can take a pre-chorus, when the first clock has no key there, or when the key's scale has no such chords.
         * Errors: InvalidValue, ShowLocked.
         */
        addPreChorus: (params) => this.caller.call("markers.addPreChorus", params ?? {}),
        /**
         * Add a solo before the last chorus: a verse's worth of bars over the verse's chords, with another tune on the lead.
         * An instrumental turn before the song's last chorus. This opens an empty section named Solo before the marker `before` (left out: the last marker whose name starts with Chorus, Refrain or Hook), as long as the first section whose name starts with Verse, as `markers.insertSection` does, so everything from there on moves later. It writes that verse's chords over it bar for bar (`chords` returns them by name), and every track gets a part from those chords, as `clips.partsFromChords` does, in the song's own style or the `style` asked for. The track that would play the verse's tune again gets another tune instead (the `melody` part's `variation` 5), in a clip named Solo, so the solo is new over harmony the listener already knows. `clips` lists what was written. One undo step. The app has this on the timeline's menu as Add a solo before the last chorus. Refused when no section is named for a verse, when none is named for a chorus and no `before` is given, or when the first verse has no chord at the start of one of its bars.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        addSolo: (params) => this.caller.call("markers.addSolo", params ?? {}),
        /**
         * A track plays a solo in one section.
         * What the track plays in the section is cut out at the section's edges and replaced by a tune over the section's chords, busier than the melody sketch's and in eighth notes, in a clip named Solo; everything outside the section stays as it is. With no `track` the one whose name says it carries the tune (lead, melody, solo, flute, vocal, voice) is taken, else the track that sits highest in the section. `variation` picks among eight tunes, so another call with another number gives another solo. `markers.addSolo` opens a new section for one instead, and `project.fromChart` does this for every section a chart calls Solo. Another track that was carrying a tune in the section (a clip named Melody or Solo) rests there, its clips muted as `markers.muteTrack` does; `rests` lists those tracks. One undo step. Refused when the marker starts no section, when no track that plays notes is there to take it, when the track has a clip in the section that is not MIDI, or when no chord sounds in the section.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        solo: (params) => this.caller.call("markers.solo", params ?? {}),
        /**
         * Silence one track over a section, or bring it back: drop the drums in the intro.
         * A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The track's clips that cross the section's edges are cut there, and its clips inside the section are muted (or, with `muted: false`, unmuted). The rest of the track plays as before, and nothing is removed, so the part can come back. One undo step; none when the clips were already so. Refused when the marker starts no section.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        muteTrack: (params) => this.caller.call("markers.muteTrack", params ?? {}),
        /**
         * Thin a section to its drums, its drums and bass, or everything but the drums, in one step.
         * A breakdown, a drum intro or a verse without the kit, set up with one call instead of one `markers.muteTrack` a track. `keep` says which parts go on playing in the section: `drums` (trigger tracks and tracks with a Drum Machine), `rhythm` (the drums and the bass, which is the MIDI track with the lowest notes there, as `markers.sketchSong` tells it), `noDrums` (every part but the drums) or `all` (every track plays again). The other tracks' clips are cut at the section's edges and the pieces inside are muted; clips of the kept tracks that were muted there come back. Nothing is removed. One undo step; none when the section is already so. Refused when the marker starts no section, when `drums` or `rhythm` is asked and no drum track plays there, or when nothing would be left playing.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        breakDown: (params) => this.caller.call("markers.breakDown", params ?? {}),
        /**
         * Bring a section's tracks in one by one, or take them out one by one.
         * An intro or an outro in one call. The tracks playing in the section are put in order: the drums, then the bass (the MIDI track with the lowest notes there), then the rest from the top. The section's bars of the first clock are shared out evenly, a whole number of bars a step. With `in` the first track plays from the start and each next one is silent until its step; with `out` the last in that order leaves first and the first plays to the end. Clips are cut at those bar lines and the pieces are muted, as `markers.muteTrack` does; nothing is removed, so `markers.breakDown` with `all` brings every part back. One undo step. Refused when the marker starts no section, when fewer than two tracks play in it or when it is shorter than two bars.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        stagger: (params) => this.caller.call("markers.stagger", params ?? {}),
        /**
         * Put a section's drums in half time or double time, thin them to the kick and snare, or move the hats to the ride.
         * A half-time chorus or a double-time last verse without rewriting the beat. On each drum track (trigger tracks and tracks with a Drum Machine) the clips are cut at the section's edges, and what they play inside it is changed: `half` spreads it over twice the time, so the first half of each clip fills the clip and the backbeat lands half as often; `double` plays it twice, each time in half the time. A clip written as a pattern keeps its text and gets a cycle twice or half as long; other clips are unlinked and become plain notes. `simple` thins the drums instead: only the kick, rim, snare and clap (notes 35 to 40) and a crash (49, 57) stay, the hats, rides and toms go, and a clip written as a pattern becomes plain notes; a clip that would fall silent or has nothing to lose is left alone, and `clips` is 0 with no undo step when that is all of them. `ride` moves the closed and pedal hi-hats (notes 42 and 44) to the ride cymbal (51) and leaves the rest, which lifts a chorus the way a drummer's right hand does; `clips` is 0 with no undo step when no hi-hat plays there. Both pass over a fill (a clip of a bar or less that runs up to the section's end) and a clip named Crash, so fills and crashes written before stay as they are. The tempo, the other tracks and the drums outside the section stay as they are. One undo step. Refused when the marker starts no section or no drum clip plays in it.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        drumFeel: (params) => this.caller.call("markers.drumFeel", params ?? {}),
        /**
         * Take a section out: the stretch from a marker to the next one, with the marker.
         * A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The stretch is taken out on every track and what came after moves earlier, as `project.deleteTime` does over that stretch (see it for what moves). The section's marker goes with it. One undo step. Refused when nothing comes after the marker.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        removeSection: (params) => this.caller.call("markers.removeSection", params ?? {}),
        /**
         * Swap a section with the one after or before it.
         * A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The section changes places with the one after it (`later`) or before it (`earlier`), on every track, with its clips, automation, chords and key changes; what lies outside the two sections stays where it is. Both markers keep their ids; the clips of the section that ends up later are copies with new ids. One undo step. Refused when there is no section on that side.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        moveSection: (params) => this.caller.call("markers.moveSection", params ?? {}),
        /**
         * Make a section twice or half as long.
         * A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. `double` repeats everything in the section straight after it, on every track, with its clips, automation, chords and key changes, and the section's marker stays, so the section is twice as long. `half` takes the second half out; the cut sits on the bar line of the first clock nearest the middle. What comes after the section moves later or earlier. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        resizeSection: (params) => this.caller.call("markers.resizeSection", params ?? {}),
        /**
         * Open an empty section before a marker.
         * Everything from the marker on moves later by `bars` bars of the first clock, on every track, with clips, automation, chords, key changes and the markers after it, and a new marker starts the gap. Use it to make room for a bridge or a longer intro, then fill it. Tempo and meter changes stay where they are, as with `project.insertTime`. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        insertSection: (params) => this.caller.call("markers.insertSection", params ?? {}),
        /**
         * Silence the last beat or bar before a marker, so its section lands harder.
         * A break is the oldest trick for making a chorus hit: everything stops just before it. This clears the last bar (or, with `length` `beat`, the last beat) of the first clock before the marker. With `length` `stop` the last bar keeps its first beat and the rest of it is cleared, so everyone lands on beat one together and then leaves a gap (the undo step is then named "Stop before a section"). `tracks` picks what stops: `all` (the default), `drums` (only trigger tracks and tracks with the Drum Machine, so the band plays on without them) or `others` (everything but the drums, which play the bar alone). Clips are cut at the edges and what lies inside is removed, as `clips.clear` does, so reverb and delay tails still ring into the gap; automation and the marker stay. One undo step. `removed` is how many clips or pieces went: 0 when nothing played there, and then no undo step is taken.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        breakBefore: (params) => this.caller.call("markers.breakBefore", params ?? {}),
        /**
         * Write a drum fill into the bar before a marker, or before every marker.
         * The drummer's way of announcing a section: the bar that ends at the marker, on a drum track, is replaced by a one-bar fill written as a pattern clip, so it can be edited as text afterwards (`clips.setPattern`). With no `id` every marker that is not at the start gets one and the fills take turns, so no two sections in a row start alike. A break or a stop is left alone then: where the drums were cut off within the two bars before a marker and none of their clips reaches its last beat (`markers.breakBefore` leaves it so), no fill is written, and `clips` can be empty; name the marker to write one there anyway. `track` is a trigger track or one with the Drum Machine; left out, the first such track is taken. What the track held in that bar is cleared first, as `tracks.clearTime` does; other tracks are untouched. One undo step. The app has this on a marker's menu as Add a drum fill before this section. Refused when there is no drum track, when `track` is not one, or when no marker has a bar before it.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        fillBefore: (params) => this.caller.call("markers.fillBefore", params ?? {}),
        /**
         * Put a crash cymbal on the first beat of a section, or of every section.
         * The other half of announcing a section: after the fill, the crash. On a drum track the first beat after the marker gets a crash cymbal (note 49), and what the drums already played in that beat stays under it, in a one-beat clip named Crash; the rest of the track is untouched. With no `id` every marker gets one where the drums come in on that beat, so an intro without drums stays quiet, and a section that already starts with a crash is left alone: `clips` is then empty, `track` null and nothing changes. `track` is a trigger track or one with the Drum Machine; left out, the first such track is taken. One undo step. The app has this on a marker's menu as A crash cymbal on. Refused when there is no drum track, when `track` is not one, or when the one section named by `id` already starts with a crash. `markers.fillBefore` writes the fill that leads into it.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        crash: (params) => this.caller.call("markers.crash", params ?? {}),
        /**
         * Turn the bar before a section to the chord that pulls into it.
         * The harmony's way of setting a section up. The last bar of the first clock before the marker gets the dominant seventh of the chord the section starts on (the chord sounding at the marker, or on a clock without chords the tonic of the key there): G7 before a chorus that starts on C. Chords that were written inside that bar are replaced, the section's first chord is written at the marker when none starts there, and with `fit` (the default) the pitched parts playing in that bar have their notes moved onto the new chord, as `clocks.fitParts` does. One undo step. Refused when the marker is at the start, when the clock has neither chords nor a key, or when the bar already holds that dominant in any colour (G13 or G7b9 before C is left as it is).
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        turnaround: (params) => this.caller.call("markers.turnaround", params ?? {}),
        /**
         * Give one section other chords, and move its parts onto them.
         * Try a different progression under a chorus without touching the rest of the song. `chords` is written bar by bar, separated by `|`, by name (`C G | Am | F`) or by their place in the key at the marker (`I | V | vi | IV`, as `clocks.writeChords` reads them). It is repeated to fill the section's bars on the first clock and cut where the section ends, replacing the chords that were there; the chords before and after stay. With `fit` (the default) the notes the pitched parts play in the section are moved onto the new chords, as `clocks.fitParts` does, so the bass, the chords and the tune follow; drums are left. One undo step ("Section chords"). `chords` in the result is every bar as written. The app has this on a marker's menu as Other chords for this section, with progressions of the key to pick from. Refused when the marker starts no section, the section is shorter than a bar, or the text is not chords (places in a key need a key).
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        setChords: (params) => this.caller.call("markers.setChords", params ?? {}),
        /**
         * Lead one track into a section: three notes that walk up to its first note there.
         * A pickup is the few notes a player adds before the bar line so a section does not start cold. The track gets three eighth notes in the last beat and a half before the marker, walking up the scale into the first note it plays in the section (the top note when it starts on a chord; the note must start within the section's first bar). The scale is the key at the marker, or on a clock without a key the major or minor scale of the chord sounding there. What the track played in that beat and a half is cut away, and the notes go in a new clip named "Pickup", a little softer than the note they lead to. One undo step. Refused for a track that is not a pitched MIDI track, when the track plays nothing in the section's first bar, when there is no room before the marker, and when the clock has neither a key nor chords.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        pickup: (params) => this.caller.call("markers.pickup", params ?? {}),
        /**
         * Make the bars before a marker grow louder, so its section arrives on a build.
         * The opposite of a break: the music swells into the section. The notes in the last `bars` bars (1 to 4, default 1) of the first clock before the marker get louder as the marker comes closer, from 55 percent of their velocity at the start of the stretch to 110 percent just before the marker. MIDI clips there are cut at the stretch's edges and a linked piece is unlinked, so the same clip elsewhere stays as it was; clips written as a pattern and audio clips are left alone. One undo step. `notes` is how many notes changed: 0 when no notes play there, and then no undo step is taken. Calling it again deepens the build.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        buildInto: (params) => this.caller.call("markers.buildInto", params ?? {}),
        /**
         * Make a whole section play softer or louder.
         * Dynamics by section: a verse that sits under its chorus, a last chorus that lifts. Every note in the section (from the marker to the next one, or to the end of the last clip) has its velocity multiplied by `factor`, kept between 0.02 and 1: 0.8 is a little softer, 0.6 much softer, 1.25 louder. MIDI clips are cut at the section's edges and a linked piece is unlinked, so the same clip in another section stays as it was; clips written as a pattern and audio clips are left alone (for those, use `markers.fadeSection` or a gain lane). One undo step. `notes` is how many notes changed: 0 when no notes play there, and then no undo step is taken. For a swell over a bar or two, see `markers.buildInto`.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        scaleVelocities: (params) => this.caller.call("markers.scaleVelocities", params ?? {}),
        /**
         * Double a section's parts an octave up.
         * A chorus that should sound bigger than the verse before it, without adding a track: every note the chosen parts play in the section gets a copy an octave above, at four fifths of its velocity. A note that already has its octave above at the same moment, or is itself the upper note of such a pair, is left alone, so calling again adds nothing. Clips are cut at the section's edges and unlinked; clips written as a pattern and looped clips stay as they are. One undo step. `notes` is how many were added: 0 when there was nothing to double, and then no undo step is taken. Refused when the marker starts no section or a named track is a drum track or holds no MIDI.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        doubleOctave: (params) => this.caller.call("markers.doubleOctave", params ?? {}),
        /**
         * Two tracks trade what they play in one section.
         * The keys take the guitar's line for the bridge and the guitar takes the keys' part: both tracks' clips are cut at the section's edges and the pieces inside change tracks, while everything outside the section stays where it is. A track with nothing in the section simply receives the other one's part. `tracks.swapClips` does the same over the whole song. One undo step. `clips` is how many clips changed tracks. Refused when the marker starts no section, when the tracks do not hold MIDI or follow different clocks, when one is a drum track and the other plays notes, or when neither has a clip in the section.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        swapParts: (params) => this.caller.call("markers.swapParts", params ?? {}),
        /**
         * Play a section's chords in another shape.
         * A second verse that should not sound like the first, with the harmony unchanged: the chords the chosen parts play in the section are turned as `clips.turnChords` does. `up` and `down` move each chord one inversion (the lowest note goes up an octave, or the highest comes down), `open` spreads each chord by dropping its second note from the top an octave, `close` brings each back within an octave, and `smooth` moves each chord the least from the one before it. Single notes are not chords and stay, so a bass line or a melody is untouched. Clips are cut at the section's edges and unlinked; clips written as a pattern and looped clips stay as they are. One undo step. `notes` is how many moved: 0 when no chord plays in the section, and then no undo step is taken. Refused when the marker starts no section or a named track is a drum track or holds no MIDI.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        turnChords: (params) => this.caller.call("markers.turnChords", params ?? {}),
        /**
         * Turn one section into the sketch of a whole song.
         * Start from a loop with every part playing, marked as a section. Five copies follow it and the six sections are named Intro, Verse, Chorus, Breakdown, Chorus and Outro, with parts sitting out: no drums and no bass in the intro, no lead in the verse, no drums and no lead in the breakdown, no drums in the outro. A part sits out by having its clips in that section muted, the way `markers.muteTrack` does it, so `markers.muteTrack` brings it back or sends another out. Drums are trigger tracks and tracks with a Drum Machine; the bass is the MIDI track with the lowest notes and the lead the one with the highest, when enough other parts remain. A section is never left silent. That is the form `song`. `long` gives eight sections (Intro, Verse, Chorus, Verse, Chorus, Bridge, Chorus, Outro; the bridge plays without drums or lead) and `dance` seven (Intro, Build, Drop, Break, Build, Drop, Outro), where the bass waits for each drop, the lead joins in the builds and the break has no drums. What came after the section moves later. Refused when fewer than two tracks have clips in the section. One undo step. With `sections` the layout is your own: one copy of the section per name, in order (`["Intro", "Verse", "Pre-chorus", "Chorus", "Solo", "Chorus", "Outro"]`), with parts sitting out by the word each name starts with (Intro, Verse, Breakdown, Bridge, Break, Build, Pre, Outro, Ending, as `markers.arrangeByName` reads them); any other name, such as Chorus or Solo, keeps every part, and sections of one name share a colour. When the clock has a key and the section has chords, a section named Pre-chorus takes chords that climb to the one leading home (ii, IV, V, V in a major key) and a Bridge the bridge's (vi, IV, ii, V), with the parts moved onto them as `markers.setChords` does, and in a section named Solo the lead plays a tune of its own as `markers.solo` writes it; the stock forms follow the same rule. In the app this is A form of your own on the same menu.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        sketchSong: (params) => this.caller.call("markers.sketchSong", params ?? {}),
        /**
         * Let parts sit out in each section by what the section is called.
         * For a song whose parts all play from start to end (a chart written with `clocks.writeChart` and a part on every track from `clips.partsFromChords`): the sections' names say who sits out where, as `markers.sketchSong` arranges its sections. A section whose marker's name starts with one of these words, in any case, loses parts: Intro has no drums and no bass; Verse has no lead; Breakdown, Bridge and Break have no drums and no lead; Build and Pre (as in Pre-chorus) have no bass; Outro and Ending have no drums. Chorus, Hook, Drop, Refrain and names it does not know keep everything. The parts are told over the whole song: the drum tracks, the pitched MIDI track with the lowest notes (a mean under C3) as the bass, and the one with the highest as the lead, when a third pitched part is left to carry a verse. A part's clips are cut at the section's edges and muted there, as `markers.muteTrack` does, so nothing is removed. Parts are only taken out, never brought back, and a section is never left silent, so calling it again changes nothing. One undo step; none when nothing changes. Refused with 1004 when no marker with a name starts a section or fewer than two tracks play.
         * Errors: InvalidValue, ShowLocked.
         */
        arrangeByName: () => this.caller.call("markers.arrangeByName", {}),
        /**
         * Set how hard each section plays by what the section is called.
         * A song whose every section is played at one strength sounds flat however it is arranged. This reads the section names (the word each starts with, in any case) and sets the note velocities to match: the choruses are the measure, as is any section whose name says nothing (a Chorus, Refrain, Hook or Drop is never changed), a Pre-chorus or Build plays at 0.9 of them, a Verse at 0.82, a Bridge at 0.78, an Intro, Outro or Ending at 0.75 and a Breakdown or Break at 0.72. Each such section's notes are scaled by one `gain`, so the accents inside it keep their shape, as `markers.scaleVelocities` does for one section. A section already within a few percent of its level is left alone, so calling it again changes nothing: `notes` is then 0 and no undo step is made. Only plain notes move: clips written as a pattern stay as they are, and so do audio clips. One undo step. The app has this on the timeline's menu as Play the sections softer or louder by their names. Refused when no section name has a level below the chorus's, or when no section at full level holds notes to measure against. `markers.arrangeByName` is the companion that lets parts sit out.
         * Errors: InvalidValue, ShowLocked.
         */
        dynamicsByName: () => this.caller.call("markers.dynamicsByName", {}),
        /**
         * Set the verses and the last chorus apart by their names.
         * Parts written from a chart play every verse alike and every chorus alike. This uses the section tools in one step, going by the names of the markers: every section named Verse has its drums thinned to the kick and snare (`simpleDrums`, as `markers.drumFeel` with `simple`); a later Verse whose pitched parts play note for note what the first Verse plays has its chords turned an inversion higher (`turnedChords`, as `markers.turnChords`); every section named Chorus, Refrain or Hook has its hi-hats moved to the ride cymbal (`rideCymbal`, as `markers.drumFeel` with `ride`); and when two or more sections are so named, the last of them gets a stop in the bar before it (`stop`, as `markers.breakBefore` with `stop`) and its parts doubled an octave up (`doubled`, as `markers.doubleOctave`). `sections` lists each change made, in order. Calling it again finds nothing left to do: `sections` is then empty and no undo step is taken. One undo step otherwise. Refused when no section is named for a verse or a chorus.
         * Errors: InvalidValue, ShowLocked.
         */
        varyByName: () => this.caller.call("markers.varyByName", {}),
    };
    kinds = {
        /**
         * List the track kinds: bundled ones (audio, midi, signal, trigger), packages from the kinds folder and ones registered by extensions.
         * A kind says what a track holds and how it is edited; it is not the place for a sound (see kinds.register). Turned-off kinds are listed with enabled false.
         */
        list: () => this.caller.call("kinds.list", {}),
        /**
         * One track kind.
         * Errors: NotFound.
         */
        get: (params) => this.caller.call("kinds.get", params ?? {}),
        /**
         * Offer a track kind, or replace one with the same id while this connection is open.
         * Only for a new sort of content or a new way to edit it (a motor axis, a lighting fixture, clips with their own editor). A kind that holds what a bundled kind holds and opens the same editor is refused with error 1004 and a message saying what it is instead: a sound that shapes audio is an audio effect, a sound played by notes is an instrument and something that changes notes is a MIDI effect; each is a Faust or WebAssembly module that loads on any track (slots.set, midifx.add). docs/EXTENDING.md has the whole decision guide. Goes away when this connection closes; tracks already made from it stay, with everything they hold. A kind with an id that is taken (even audio or midi) covers it until then. Slot files must be absolute paths and follow slots.set's rules; a kind folder (~/.signalbox/kinds) is the way to ship files with a kind.
         * Errors: InvalidValue, LocalOnly, ShowLocked.
         */
        register: (params) => this.caller.call("kinds.register", params ?? {}),
        /**
         * Take back a track kind this connection registered.
         * Errors: NotFound, ShowLocked.
         */
        unregister: (params) => this.caller.call("kinds.unregister", params ?? {}),
        /**
         * Turn a track kind on or off, and remember the choice.
         * A kind that is off is not offered by Add track or tracks.add. Tracks that already use it keep working. Bundled kinds can be turned off too.
         * Errors: NotFound, ShowLocked.
         */
        setEnabled: (params) => this.caller.call("kinds.setEnabled", params ?? {}),
        /**
         * Read the kinds folder again (~/.signalbox/kinds), after adding, changing or removing a package.
         * Packages that could not be read, and packages that are not a track kind at all (a bundled kind with an effect or instrument loaded), are listed in errors with what to do instead.
         * Errors: LocalOnly.
         */
        reload: () => this.caller.call("kinds.reload", {}),
    };
    library = {
        /**
         * List everything installed on this computer: extensions, track kinds, signal track types, sound modules, themes and layouts.
         * One list for Settings > Extensions, with what each item adds, where it came from, whether it is on and what can be done with it. Extensions come first, then the rest; things an extension registered (track types, outputs, themes) appear both under the extension's adds and as items of their own with from set.
         * Errors: LocalOnly.
         */
        list: (params) => this.caller.call("library.list", params ?? {}),
        /**
         * Turn an extension, track kind or sound module on or off, and remember the choice.
         * Extensions start or stop; kinds and modules stop being offered in menus. Tracks and slots that already use them keep working. Things an extension registered go with the extension: turn the extension off instead. Turning an extension on or off, or restarting it, sends extensions.changed instead.
         * Errors: NotFound, InvalidValue, ShowLocked, LocalOnly.
         */
        setEnabled: (params) => this.caller.call("library.setEnabled", params ?? {}),
        /**
         * Read an item's files again: restart an extension, or read the kinds folder again.
         * Without item, reads the user's folders again (track kinds; themes, layouts and modules are read again on every look anyway). Turning an extension on or off, or restarting it, sends extensions.changed instead.
         * Errors: NotFound, InvalidValue, LocalOnly.
         */
        reload: (params) => this.caller.call("library.reload", params ?? {}),
        /**
         * Remove something installed: forget an extension, or move a theme, layout, kind package or module out of the user's folders.
         * Extensions are stopped and forgotten; their folder stays. Kind packages and module files move to ~/.signalbox/removed (movedTo says where), so they can be put back. Built-in items and things an extension registered can't be removed; turn them or the extension off instead.
         * Errors: NotFound, InvalidValue, ShowLocked, LocalOnly.
         */
        remove: (params) => this.caller.call("library.remove", params ?? {}),
    };
    performance = {
        /**
         * Read the CPU load, late audio callbacks and dropouts, overall and per track.
         * Find what is heavy before it clicks: each track's share of the audio callback, the worst moment since the last reset, and how many callbacks ran late. Poll it once or twice a second for a meter, or wait for performance.dropout.
         */
        get: () => this.caller.call("performance.get", {}),
        /**
         * Start the peaks and the late and dropout counts again.
         */
        reset: () => this.caller.call("performance.reset", {}),
    };
    samples = {
        /**
         * List the library folders and how the scan is going.
         * Library folders are the user's sample folders; everything under them is indexed in the background.
         */
        roots: () => this.caller.call("samples.roots", {}),
        /**
         * Add a sample folder to the library and scan it.
         * Scanning runs in the background (samples.changed reports progress). A folder inside one already in the library is refused; a parent of folders in the library takes their place.
         * Errors: InvalidValue, LocalOnly.
         */
        addRoot: (params) => this.caller.call("samples.addRoot", params ?? {}),
        /**
         * Take a folder out of the library.
         * Its samples leave the index; tags and favorites are kept and come back if the folder is added again. No files are touched.
         * Errors: NotFound, LocalOnly.
         */
        removeRoot: (params) => this.caller.call("samples.removeRoot", params ?? {}),
        /**
         * Look for new, changed and deleted files in the library folders.
         * Returns at once; only new or changed files are analysed again.
         */
        scan: (params) => this.caller.call("samples.scan", params ?? {}),
        /**
         * Folders where sample apps keep their downloads, found on this computer or not.
         * Today this knows where Splice puts sounds (its desktop app and plugin, and its Ableton Live integration). Add one with samples.addRoot: files are indexed where they are, and each pack shows up as a collection.
         */
        sources: () => this.caller.call("samples.sources", {}),
        /**
         * List samples that are kept somewhere else and not on this computer yet.
         * For extensions that mirror the library to a store (see extensions/library-sync). Each sample is listed and searched like any other, marked away, until samples.fetch brings its file to path. Paths that already have a file, or are in the library from a scan, are left alone. Called by an extension, the samples belong to it; otherwise to provider.
         * Errors: InvalidValue.
         */
        addRemote: (params) => this.caller.call("samples.addRemote", params ?? {}),
        /**
         * Forget away samples.
         * Only samples that are still away, and only the caller's own (an extension's, or provider's). Files that have arrived stay.
         */
        removeRemote: (params) => this.caller.call("samples.removeRemote", params ?? {}),
        /**
         * Ask for an away sample's file.
         * Returns at once. Whoever listed the sample hears samples.fetchRequested, downloads the file to its path and calls samples.arrived; samples.changed follows and the sample is no longer away.
         * Errors: NotFound.
         */
        fetch: (params) => this.caller.call("samples.fetch", params ?? {}),
        /**
         * Say that a file is now at its path (or could not be fetched).
         * The file is analysed at once and becomes an ordinary sample; a preview that was waiting for it starts. With error, the sample stays away and shows the reason. Also takes in any new sample file without waiting for a scan.
         * Errors: NotFound, LocalOnly.
         */
        arrived: (params) => this.caller.call("samples.arrived", params ?? {}),
        /**
         * Find samples by words, type, tempo, key, tags and more.
         * Every word must appear in the name, folders, category, tags, collections or key; a word starting with - must not. With a tempo range, samples without a tempo are left out.
         * Errors: InvalidValue.
         */
        search: (params) => this.caller.call("samples.search", params ?? {}),
        /**
         * One sample's details.
         * Errors: NotFound.
         */
        get: (params) => this.caller.call("samples.get", params ?? {}),
        /**
         * Favorite, tag or file a sample, or correct its tempo, key, type or category.
         * Only the fields given change. tags and collections replace the lists. null puts tempo, key, type or category back to what analysis found. A file outside the library can be tagged from this computer too; it is analysed on the spot.
         * Errors: NotFound, LocalOnly.
         */
        update: (params) => this.caller.call("samples.update", params ?? {}),
        /**
         * What the library holds: counts by category, key, tag and collection.
         * Useful for filter menus.
         */
        facets: () => this.caller.call("samples.facets", {}),
        /**
         * Rename a collection, or remove it (empty name) from every sample.
         */
        renameCollection: (params) => this.caller.call("samples.renameCollection", params ?? {}),
        /**
         * Audition a sample on the main outputs, transport running or not.
         * Starting another sample replaces the one playing. With sync, a sample with a tempo is stretched to the project tempo (pitch kept) and, when the transport runs, starts in time with the beat. An away sample is fetched first (fetching is true in the reply) and plays when it arrives.
         * Errors: NotFound, InvalidValue, LocalOnly.
         */
        preview: (params) => this.caller.call("samples.preview", params ?? {}),
        /**
         * Stop auditioning.
         */
        stopPreview: () => this.caller.call("samples.stopPreview", {}),
        /**
         * What is being auditioned, and where it is.
         */
        previewState: () => this.caller.call("samples.previewState", {}),
        /**
         * Audio files the open project uses that can't be found, with library files of the same name.
         * Clips whose file is missing play silence until relinked; saving keeps the path they expect.
         */
        missing: () => this.caller.call("samples.missing", {}),
        /**
         * Point every clip that uses a missing (or any) file at another WAV file.
         * Each clip keeps where it starts and which part of the source it plays. Undoable.
         * Errors: InvalidValue, LocalOnly, ShowLocked.
         */
        relink: (params) => this.caller.call("samples.relink", params ?? {}),
        /**
         * Relink every missing file that the library has a likely match for.
         * A match is a library file with the same name (the same size wins). Undoable, one step per file. Each relinked track sends track.changed.
         * Errors: ShowLocked.
         */
        relinkFound: () => this.caller.call("samples.relinkFound", {}),
    };
    racks = {
        /**
         * Read the rack in a slot: its chains, devices, zones and macros.
         * Load a new rack with slots.set kind "rack" (name "audio" or "instrument"), or wrap what a slot holds with racks.group. Its knobs are ordinary parameters of the slot: see mixer.parameters.
         * Errors: NotFound.
         */
        get: (params) => this.caller.call("racks.get", params ?? {}),
        /**
         * Change a rack: add or remove chains and devices, set zones, map macros, add modulators.
         * Send the whole rack back with your changes. Devices whose id and source stay the same keep running (with their sound and settings); new ones load now, removed ones stop. Give new chains, devices and modulators new ids (c, d and m followed by a number, see nextId). A macro moves each mapped device parameter from min (macro at 0) to max (macro at 1). One undo step. Modulators move macros by themselves; their settings are parameters (see Rack).
         * Errors: NotFound, InvalidValue, Unavailable, LocalOnly, ShowLocked.
         */
        set: (params) => this.caller.call("racks.set", params ?? {}),
        /**
         * Put what a slot holds into a new rack, as its first chain.
         * The device keeps its settings, parameter values, automation and controls (their targets move from param:SLOT:ID to param:SLOT:dN.ID). An instrument slot becomes an instrument rack, an effect an audio rack. One undo step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        group: (params) => this.caller.call("racks.group", params ?? {}),
        /**
         * List the rack presets that come with Signalbox.
         * Ready-made racks with their macros named and mapped: audio effect racks Space (an echo into a reverb), Glue (a compressor and an EQ for a group or the mix), Crunch (an amp into a bit crusher), Low end (a compressor into a bass enhancer for a bass part), Room (a short reverb for a piano or a guitar) and Wide beside dry (the sound as it is beside a chorused copy), and instrument racks Piano and strings (two layers), Bass under keys (an upright bass below middle C, an electric piano above) and Choir and bells (two layers). Each has its `name`, a `description` of what the macros do, its `type` and the whole `rack`. To load one, make a rack with `slots.set` (kind `rack`, name `audio` or `instrument` to match the `type`) and send the preset's `rack` to `racks.set`; the macros are then the slot's parameters `macro1`, `macro2` and so on (`mixer.parameters`). In the app they are at the top of the rack presets in the slot menus, above the ones saved with Save rack as preset. A preset whose devices are not installed is left out of the list.
         */
        presets: (params) => this.caller.call("racks.presets", params ?? {}),
    };
    midifx = {
        /**
         * The MIDI effects on a track, in the order notes meet them.
         * MIDI effects sit in front of the instrument and change notes as they pass: clip notes, live playing and the track's pattern alike. What comes out of the last one is what the instrument, the inserts and the track's MIDI output get. Recordings keep what was played in, before the effects.
         * Errors: NotFound, InvalidValue.
         */
        list: (params) => this.caller.call("midifx.list", params ?? {}),
        /**
         * Add a MIDI effect to a track: an arpeggiator, a chord, a scale, a Wasm MIDI effect or a plugin's MIDI effect.
         * Built-ins load at once; modules and plugins load in the background (loading is true until they are ready; track.changed says when). Something that is not a MIDI effect stays in its place with an error and passes notes through. Use midifx.catalog for what is installed.
         * Errors: NotFound, InvalidValue, LocalOnly, Unavailable, ShowLocked.
         */
        add: (params) => this.caller.call("midifx.add", params ?? {}),
        /**
         * Replace the MIDI effect in one place of a track's chain.
         * Keeps its place and bypass; parameter values start again from the new effect's defaults.
         * Errors: NotFound, InvalidValue, LocalOnly, Unavailable, ShowLocked.
         */
        set: (params) => this.caller.call("midifx.set", params ?? {}),
        /**
         * Take a MIDI effect out of a track's chain.
         * Notes it was playing stop.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        remove: (params) => this.caller.call("midifx.remove", params ?? {}),
        /**
         * Move a MIDI effect to another place in the chain.
         * The effects between shift over. Order matters: a scale before an arpeggiator corrects the held notes, after it corrects each step.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        move: (params) => this.caller.call("midifx.move", params ?? {}),
        /**
         * Turn a MIDI effect off (notes pass through) or back on.
         * Safe during a show. Notes it was playing stop when it changes.
         * Errors: NotFound, InvalidValue.
         */
        setBypass: (params) => this.caller.call("midifx.setBypass", params ?? {}),
        /**
         * Set a parameter of a MIDI effect.
         * The value is clamped to the parameter's range (list parameters round to a whole number) and kept with the project. Safe during a show.
         * Errors: NotFound, InvalidValue.
         */
        setParameter: (params) => this.caller.call("midifx.setParameter", params ?? {}),
        /**
         * List the presets of a MIDI effect.
         * Presets are named sets of parameter values. A WebAssembly MIDI effect brings its own in a NAME.presets.json file beside it, the built-in effects (arpeggiator, chord, scale, note-length) come with theirs, and people save more with midifx.savePreset. A plugin has none here, and canSave is false for it. Sorted by name; a saved preset hides an effect's own preset of the same name. `current` marks the preset the effect's parameters sit on.
         * Errors: NotFound.
         */
        presets: (params) => this.caller.call("midifx.presets", params ?? {}),
        /**
         * Set a MIDI effect's parameters to a preset.
         * Every parameter the preset names goes to its value and the others go back to how they start, in one undo step. A value for a parameter the effect does not have is skipped; `set` counts the ones that were set.
         * Errors: NotFound.
         */
        applyPreset: (params) => this.caller.call("midifx.applyPreset", params ?? {}),
        /**
         * Save a MIDI effect's parameter values as a preset.
         * Writes the current value of every parameter to a file in the presets folder of this computer (~/.signalbox/presets/midi-effects/EFFECT/NAME.json), where every project finds it. Saving under a name that exists replaces that preset; an effect's own presets are never changed, a saved one of the same name is shown instead. The name is also the file's name, so it cannot hold / \ : * ? " < > |. Plugins keep their own presets and cannot be saved here.
         * Errors: NotFound, InvalidValue, Unavailable, Failed.
         */
        savePreset: (params) => this.caller.call("midifx.savePreset", params ?? {}),
        /**
         * Remove a MIDI effect preset someone saved.
         * Moves the preset's file to ~/.signalbox/removed, so a slip can be undone by moving it back. Presets that came with an effect stay; if a saved preset was hiding one of those, the effect's own shows again.
         * Errors: NotFound, InvalidValue.
         */
        removePreset: (params) => this.caller.call("midifx.removePreset", params ?? {}),
        /**
         * What can go in a MIDI-effect chain on this computer.
         * The built-in effects, then the WebAssembly MIDI effects that are turned on in Settings > Extensions (from the modules folders and from extensions such as the MIDI effects pack). Plugins are listed by the desktop app's plugin browser.
         */
        catalog: () => this.caller.call("midifx.catalog", {}),
    };
    cues = {
        /**
         * The cue list, in play order, and where the playhead is in it.
         */
        list: () => this.caller.call("cues.list", {}),
        /**
         * Add another cue for a marker (to play its section again).
         * Undoable. Every marker already has a cue of its own (adding a marker adds it), so this adds a repeat. It ends at the next marker in time unless given an end, and goes on to the next cue unless given another follow action.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        add: (params) => this.caller.call("cues.add", params ?? {}),
        /**
         * Change a cue's marker, end, name, follow action, wait or skip.
         * Undoable. Only the fields given change. A marker left with no cue gets a fresh one, after the cue of the marker before it in time.
         * Errors: NotFound, InvalidValue, ShowLocked.
         */
        update: (params) => this.caller.call("cues.update", params ?? {}),
        /**
         * Remove a cue (its marker stays).
         * Undoable. Removing a marker's last cue removes the marker too, since a marker and its cue are one thing; use skip to leave a section out without removing it.
         * Errors: NotFound, ShowLocked.
         */
        remove: (params) => this.caller.call("cues.remove", params ?? {}),
        /**
         * Move a cue to another place in the play order.
         * Undoable.
         * Errors: NotFound, ShowLocked.
         */
        move: (params) => this.caller.call("cues.move", params ?? {}),
        /**
         * Put the cue list in timeline order.
         * Undoable. One cue per marker in time order, each keeping the follow action, wait and skip of that marker's first cue; repeats are dropped.
         * Errors: ShowLocked.
         */
        fromMarkers: () => this.caller.call("cues.fromMarkers", {}),
        /**
         * Where the playhead is in the cue list.
         */
        get: () => this.caller.call("cues.get", {}),
        /**
         * Go: the one button for playing a cue list.
         * Stopped, it plays the current cue (or the first). While a wait counts down, it plays the next cue now. While playing, it queues the next cue for the end of this one, which also ends a loop and skips a stop.
         * Errors: InvalidValue.
         */
        go: () => this.caller.call("cues.go", {}),
        /**
         * Go to a cue: now, at the next bar, or at the end of the cue playing.
         * While stopped it goes there at once, and plays if play is true (otherwise it stands ready there for Go). A queued jump can be dropped with cues.cancel.
         * Errors: NotFound, InvalidValue.
         */
        jump: (params) => this.caller.call("cues.jump", params ?? {}),
        /**
         * Drop a queued jump and stop a wait from playing.
         */
        cancel: () => this.caller.call("cues.cancel", {}),
    };
    drums = {
        /**
         * A drum rack's kit: its pads, what each plays, how it sounds and what it is doing.
         * Drum machine tracks hold a drum rack with synthesized drums, drum rack tracks one with pads for samples; any track can hold one (slots.set kind drums). Each pad has a note, a name, a colour, a source and its sound values. light, hits and playing say what it is doing now, for pad controller lights.
         * Errors: NotFound, InvalidValue.
         */
        get: (params) => this.caller.call("drums.get", params ?? {}),
        /**
         * Give a drum rack a whole kit: a built-in kit, a folder of samples or a kit of your own.
         * Give one of preset (a kit from drums.catalog), folder (a folder of WAV files: one per pad, by the note in its name such as "36 kick.wav", else in name order) or kit (pads as drums.get gives them). A drum rack already in the slot stays loaded, so sounds ringing go on; with none there, one is put in. Sound values set by hand stay unless reset is true (presets and folders always start fresh). One undo step.
         * Errors: NotFound, InvalidValue.
         */
        set: (params) => this.caller.call("drums.set", params ?? {}),
        /**
         * Change one pad: what it plays, its note, name, colour, choke group or sound.
         * Leave out what stays. Sound values (tune ... start) are the slot's parameters, so they change like mixer.setParameter (and stop automation of them from playing until re-enabled, as any hand move does). Giving a source of sample with a path, or of synth with a model, starts the pad from that voice's own sound unless sound values are given too. A path is local only. effects replaces the pad's own effect chain; each effect passes the same checks as slots.set.
         * Errors: NotFound, InvalidValue.
         */
        setPad: (params) => this.caller.call("drums.setPad", params ?? {}),
        /**
         * Play a pad now, as if it was struck: for pad controllers, phones and panels.
         * Give pad (its index) or note. Velocity 0 releases a gate pad. Hits play at once and are not recorded; to record, send notes to the track's MIDI input instead.
         * Errors: NotFound, InvalidValue.
         */
        hit: (params) => this.caller.call("drums.hit", params ?? {}),
        /**
         * What every pad of a drum rack is doing, small enough to poll for controller lights.
         * The same as drums.pads events, for one rack, on demand.
         * Errors: NotFound, InvalidValue.
         */
        lights: (params) => this.caller.call("drums.lights", params ?? {}),
        /**
         * The drum voices, characters and built-in kits a drum rack offers.
         * Voices are synthesized: each has a General MIDI note it starts on and a colour.
         */
        catalog: () => this.caller.call("drums.catalog", {}),
    };
    constructor(caller) {
        this.caller = caller;
    }
}
